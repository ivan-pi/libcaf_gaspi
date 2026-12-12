/* Image control: SYNC ALL, SYNC MEMORY, SYNC IMAGES.
   Copyright (C) 2026 The libcaf_gaspi authors.

This file is part of libcaf_gaspi, a GASPI implementation of the GNU
Fortran coarray runtime library.

libcaf_gaspi is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 3, or (at your option)
any later version.

libcaf_gaspi is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

Under Section 7 of GPL version 3, you are granted additional
permissions described in the GCC Runtime Library Exception, version
3.1, as published by the Free Software Foundation.

You should have received a copy of the GNU General Public License and
a copy of the GCC Runtime Library Exception along with this program;
see the files COPYING and COPYING.RUNTIME respectively.  If not, see
<http://www.gnu.org/licenses/>.  */

#include "caf_gaspi.h"

#include <GASPI_Ext.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <utility>
#include <vector>

namespace caf_gaspi
{

void
sync_init ()
{
  gaspi_number_t max_notifications = 0;
  CAF_GASPI_CHECK (gaspi_notification_num (&max_notifications));
  if (max_notifications < 3U * state.nranks)
    fatal ("GPI-2 supports only %u notifications, fewer than images",
           static_cast<unsigned> (max_notifications));
  CAF_GASPI_CHECK (gaspi_segment_create (sync_segment, 64, GASPI_GROUP_ALL,
                                         GASPI_BLOCK, GASPI_MEM_INITIALIZED));
}

void
wait_all_queues ()
{
  /* Only the application thread's queue: the progress thread completes
     its own queue before it replies.  */
  CAF_GASPI_CHECK (gaspi_wait (main_queue, GASPI_BLOCK));
}

void
barrier_all ()
{
  wait_all_queues ();
  CAF_GASPI_CHECK (wait_with_backoff (
      [] (gaspi_timeout_t t) { return gaspi_barrier (GASPI_GROUP_ALL, t); }));
}

/* Point-to-point synchronisation messages.  Every image counts, per
   partner and channel, the messages it sent and the ones it consumed.
   A message to J is a notification (id = our rank + channel * nranks)
   whose value is 4 * the new count + a status code (0 none, 1 an image
   was found stopped, 2 found failed); values only grow, so a later one
   may stand for several.  While waiting, a partner that has
   stopped or failed ends the wait with the corresponding status.
   Channels: 0 SYNC IMAGES, 1 unused, 2 barriers.  */
namespace
{

constexpr std::size_t num_channels = 3;

struct counters
{
  std::array<std::vector<gaspi_notification_t>, num_channels> sent;
  std::array<std::vector<gaspi_notification_t>, num_channels> seen;
  std::array<std::vector<gaspi_notification_t>, num_channels> consumed;

  void
  init ()
  {
    if (!sent[0].empty ())
      return;
    for (std::size_t c = 0; c < num_channels; ++c)
      {
        sent[c].assign (state.nranks, 0);
        seen[c].assign (state.nranks, 0);
        consumed[c].assign (state.nranks, 0);
      }
  }
} counts;

[[nodiscard]] gaspi_notification_id_t
sync_id (std::size_t ch, gaspi_rank_t r)
{
  return static_cast<gaspi_notification_id_t> (
      (static_cast<std::size_t> (state.nranks) * ch) + r);
}

[[nodiscard]] gaspi_notification_t
status_code (int status)
{
  if (status == CAF_STAT_FAILED_IMAGE)
    return 2;
  if (status == CAF_STAT_STOPPED_IMAGE)
    return 1;
  return 0;
}

[[nodiscard]] int
code_status (gaspi_notification_t code)
{
  if (code == 2)
    return CAF_STAT_FAILED_IMAGE;
  if (code == 1)
    return CAF_STAT_STOPPED_IMAGE;
  return 0;
}

void
notify_partner (gaspi_rank_t r, std::size_t ch, int status = 0)
{
  if (image_state (r) == CAF_STAT_FAILED_IMAGE)
    return;
  const gaspi_notification_t value
      = (++counts.sent[ch][r] << 2) | status_code (status);
  /* A failing notify means the partner is gone.  */
  if (gaspi_notify (sync_segment, r, sync_id (ch, state.rank), value,
                    main_queue, 1000)
      != GASPI_SUCCESS)
    (void)check_alive (r);
}

/* Wait for the next message from R.  Returns the status it carries, or
   R's stopped/failed status if R is gone.  */
[[nodiscard]] int
wait_partner (gaspi_rank_t r, std::size_t ch)
{
  auto &seen = counts.seen[ch][r];
  auto &consumed = counts.consumed[ch][r];
  auto last_check = std::chrono::steady_clock::now ();
  std::chrono::steady_clock::time_point gone_since{};
  for (unsigned attempt = 0; (seen >> 2) <= consumed; ++attempt)
    {
      gaspi_notification_id_t got = 0;
      if (gaspi_notify_waitsome (sync_segment, sync_id (ch, r), 1, &got,
                                 GASPI_TEST)
          == GASPI_SUCCESS)
        {
          gaspi_notification_t value = 0;
          CAF_GASPI_CHECK (gaspi_notify_reset (sync_segment, got, &value));
          seen = std::max (seen, value);
          continue;
        }
      if (const int st = image_state (r); st != 0)
        {
          /* R may have sent this message just before it stopped or
             failed, and its status update can overtake the message
             (they travel separately): keep looking for a while.  */
          const auto now = std::chrono::steady_clock::now ();
          if (gone_since == std::chrono::steady_clock::time_point{})
            gone_since = now;
          else if (now - gone_since > std::chrono::milliseconds (200))
            return st;
        }
      const auto now = std::chrono::steady_clock::now ();
      if (now - last_check > std::chrono::seconds (1))
        {
          last_check = now;
          if (!check_alive (r))
            return CAF_STAT_FAILED_IMAGE;
        }
      if (attempt > 2048)
        {
          const timespec t{ .tv_sec = 0, .tv_nsec = 20000 };
          nanosleep (&t, nullptr);
        }
      else if (attempt > 64)
        sched_yield ();
    }
  ++consumed;
  return code_status (seen & 3);
}

/* Drain the queue now and then: notifications are not waited for.  */
void
drain_queue ()
{
  gaspi_number_t used = 0;
  gaspi_number_t max = 0;
  if (gaspi_queue_size (main_queue, &used) == GASPI_SUCCESS
      && gaspi_queue_size_max (&max) == GASPI_SUCCESS && used > max / 2)
    (void)gaspi_wait (main_queue, 5000);
}

} // namespace

int
pairwise_sync (const std::vector<gaspi_rank_t> &partners, int channel)
{
  counts.init ();
  const auto ch = static_cast<std::size_t> (channel);
  /* Our coindexed writes are complete (they are synchronous); make our
     own memory operations visible before notifying.  */
  std::atomic_thread_fence (std::memory_order_seq_cst);
  wait_all_queues ();
  for (const gaspi_rank_t r : partners)
    notify_partner (r, ch);
  (void)gaspi_wait (main_queue, 1000);
  int result = 0;
  for (const gaspi_rank_t r : partners)
    result = std::max (result, wait_partner (r, ch));
  std::atomic_thread_fence (std::memory_order_seq_cst);
  return result;
}

int
team_sync (const team &t)
{
  /* Dissemination barrier: in round k every image notifies the image
     2^k places after it and waits for the one 2^k places before it;
     after ceil(log2 n) rounds everyone has heard, directly or not, from
     everyone.  */
  counts.init ();
  constexpr std::size_t ch = 2;
  const auto n = static_cast<std::size_t> (t.size ());
  const auto me = static_cast<std::size_t> (t.index);
  std::atomic_thread_fence (std::memory_order_seq_cst);
  wait_all_queues ();
  /* The status found so far travels with the messages: a gone image is
     found in round 0 by its successor, whose news reaches everyone by
     the last round.  */
  int result = 0;
  for (std::size_t d = 1; d < n; d <<= 1)
    {
      notify_partner (t.members[(me + d) % n], ch, result);
      result
          = std::max (result, wait_partner (t.members[(me + n - d) % n], ch));
    }
  drain_queue ();
  if (result != 0)
    {
      /* We may only have heard of it from others: wait (bounded) until
         we know which image, so that IMAGE_STATUS, FAILED_IMAGES and
         STOPPED_IMAGES agree with the status returned.  The image
         concerned is announcing it, or has died and fails a ping.  */
      const auto deadline
          = std::chrono::steady_clock::now () + std::chrono::seconds (10);
      for (;;)
        {
          bool known = false;
          for (const gaspi_rank_t r : t.members)
            known = known || (r != state.rank && image_state (r) == result);
          if (known || std::chrono::steady_clock::now () > deadline)
            break;
          const timespec pause{ .tv_sec = 0, .tv_nsec = 1000000 };
          nanosleep (&pause, nullptr);
          if (result == CAF_STAT_FAILED_IMAGE)
            for (const gaspi_rank_t r : t.members)
              if (r != state.rank && image_state (r) == 0
                  && gaspi_proc_ping (r, 100) != GASPI_SUCCESS)
                (void)check_alive (r);
        }
    }
  std::atomic_thread_fence (std::memory_order_seq_cst);
  return result;
}

void
team_barrier (const team &t)
{
  (void)team_sync (t);
}

void
finish_sync (int result, const char *what, int *stat, char *errmsg,
             size_t errmsg_len)
{
  if (result == 0)
    {
      set_success (stat, errmsg, errmsg_len);
      return;
    }
  std::array<char, 96> msg{};
  std::snprintf (msg.data (), msg.size (), "%s: %s image", what,
                 result == CAF_STAT_FAILED_IMAGE ? "failed" : "stopped");
  report_error (result, msg.data (), stat, errmsg, errmsg_len);
}

} // namespace caf_gaspi

using namespace caf_gaspi;

extern "C" void
_gfortran_caf_sync_all (int *stat, char *errmsg, size_t errmsg_len)
{
  /* SYNC ALL synchronises the images of the current team: a tree
     barrier (log2 n rounds) that reports stopped and failed images.  */
  wait_all_queues ();
  std::atomic_thread_fence (std::memory_order_seq_cst);
  finish_sync (team_sync (*current_team), "SYNC ALL", stat, errmsg,
               errmsg_len);
  std::atomic_thread_fence (std::memory_order_seq_cst);
}

extern "C" void
_gfortran_caf_sync_memory (int *stat, char *errmsg, size_t errmsg_len)
{
  wait_all_queues ();
  std::atomic_thread_fence (std::memory_order_seq_cst);
  set_success (stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_sync_images (int count, int images[], int *stat, char *errmsg,
                           size_t errmsg_len)
{
  /* Image indices are those of the current team.  */
  const team &cur = *current_team;
  std::vector<gaspi_rank_t> partners;
  if (count < 0)
    {
      for (const gaspi_rank_t r : cur.members)
        if (r != state.rank)
          partners.push_back (r);
    }
  else
    {
      std::vector<bool> listed (state.nranks, false);
      for (int i = 0; i < count; ++i)
        {
          const int img = images[i];
          gaspi_rank_t r = 0;
          if (!team_rank (cur, img, &r))
            {
              report_error (1, "SYNC IMAGES: invalid image index", stat,
                            errmsg, errmsg_len);
              return;
            }
          if (listed[r])
            {
              report_error (1, "SYNC IMAGES: duplicate image index", stat,
                            errmsg, errmsg_len);
              return;
            }
          listed[r] = true;
          if (r != state.rank)
            partners.push_back (r);
        }
    }
  finish_sync (pairwise_sync (partners, 0), "SYNC IMAGES", stat, errmsg,
               errmsg_len);
}
