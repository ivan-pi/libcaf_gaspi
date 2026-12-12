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
#include <cstring>
#include <limits>
#include <map>
#include <mutex>
#include <vector>

namespace caf_gaspi
{

void
wait_all_queues ()
{
  /* Only the application thread's queue: the progress thread completes
     its own queue before it replies.  A request to an image that died
     completes with an error; gaspi_wait then returns early, so wait
     again for the rest.  */
  for (;;)
    {
      const gaspi_return_t ret = gaspi_wait (main_queue, GASPI_BLOCK);
      if (ret == GASPI_SUCCESS)
        return;
      if (ret != GASPI_ERROR || !unreachable_peer_failed ())
        check_gaspi (ret, "gaspi_wait (main_queue, GASPI_BLOCK)");
    }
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
   stopped or failed ends the wait with the corresponding status.  */
namespace
{

/* SYNC IMAGES and barriers count separately.  */
constexpr std::size_t images_channel = 0;
constexpr std::size_t barrier_channel = 1;
constexpr std::size_t num_channels = 2;

struct counters
{
  std::array<std::vector<gaspi_notification_t>, num_channels> sent;
  std::array<std::vector<gaspi_notification_t>, num_channels> seen;
  std::array<std::vector<gaspi_notification_t>, num_channels> consumed;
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
  if (post_request ([&] {
        return gaspi_notify (sync_segment, r, sync_id (ch, state.rank), value,
                             main_queue, 1000);
      })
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
  liveness_probe probe (r);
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
      if (!probe.alive ())
        return CAF_STAT_FAILED_IMAGE;
      backoff (attempt);
    }
  ++consumed;
  return code_status (seen & 3);
}

/* Drain the queue now and then: notifications are not waited for.  */
void
drain_queue ()
{
  /* Without the maximum, never drain here.  */
  static const gaspi_number_t max = [] {
    gaspi_number_t n = 0;
    return gaspi_queue_size_max (&n) == GASPI_SUCCESS
               ? n
               : std::numeric_limits<gaspi_number_t>::max ();
  }();
  gaspi_number_t used = 0;
  if (gaspi_queue_size (main_queue, &used) == GASPI_SUCCESS && used > max / 2)
    (void)gaspi_wait (main_queue, 5000);
}

/* Barriers entered, per set of images (a key computed from their
   ranks).  Barriers are collective, so all members of a set count the
   same ones, also over different teams with the same members.  The
   progress thread reads the counts for barrier_query requests: the map
   is guarded, the counts are atomic and never move.  */
std::mutex barriers_mutex;
std::map<std::uint64_t, std::atomic<std::uint64_t>> barriers_entered;

[[nodiscard]] std::uint64_t
members_key (const std::vector<gaspi_rank_t> &members)
{
  /* FNV-1a.  */
  std::uint64_t h = 0xcbf29ce484222325ULL;
  for (const gaspi_rank_t r : members)
    {
      h ^= r;
      h *= 0x100000001b3ULL;
    }
  return h;
}

[[nodiscard]] std::atomic<std::uint64_t> &
entered_counter (const team &t)
{
  if (t.barriers_entered == nullptr)
    {
      t.members_key = members_key (t.members);
      const std::lock_guard<std::mutex> lock (barriers_mutex);
      t.barriers_entered = &barriers_entered[t.members_key];
    }
  return *t.barriers_entered;
}

/* Wait until every image of T that has not stopped or failed has
   entered barrier NUMBER over T.  Needed when the barrier found a
   stopped or failed image: the messages of that image are missing, and
   with them what it would have passed on about the others.  Each other
   image is asked (its progress thread answers) how many barriers over
   these images it has entered.  */
void
wait_for_arrivals (const team &t, std::uint64_t number)
{
  am_buffer query (sizeof t.members_key);
  std::memcpy (query.data (), &t.members_key, sizeof t.members_key);
  for (const gaspi_rank_t r : t.members)
    for (unsigned attempt = 0; r != state.rank; ++attempt)
      {
        if (image_state (r) != 0)
          break;
        int status = 0;
        am_buffer request = query;
        const am_buffer reply
            = am_call (r, am_kind::barrier_query, request, &status);
        std::uint64_t entered = 0;
        if (status != 0 || reply.size () != sizeof entered)
          break;
        std::memcpy (&entered, reply.data (), sizeof entered);
        if (entered >= number)
          break;
        const timespec pause{ .tv_sec = 0,
                              .tv_nsec = attempt < 100 ? 100000 : 1000000 };
        nanosleep (&pause, nullptr);
      }
}

} // namespace

[[nodiscard]] am_buffer
handle_barrier_query (const char *payload, std::size_t size)
{
  std::uint64_t key = 0;
  if (size != sizeof key)
    fatal ("malformed barrier query");
  std::memcpy (&key, payload, sizeof key);
  std::uint64_t entered = 0;
  {
    const std::lock_guard<std::mutex> lock (barriers_mutex);
    if (const auto it = barriers_entered.find (key);
        it != barriers_entered.end ())
      entered = it->second.load ();
  }
  am_buffer reply (sizeof entered);
  std::memcpy (reply.data (), &entered, sizeof entered);
  return reply;
}

void
sync_init ()
{
  gaspi_number_t max_notifications = 0;
  CAF_GASPI_CHECK (gaspi_notification_num (&max_notifications));
  if (max_notifications < num_channels * state.nranks)
    fatal ("GPI-2 supports only %u notifications, fewer than images",
           static_cast<unsigned> (max_notifications));
  (void)create_segment (sync_segment, 64, GASPI_MEM_INITIALIZED);
  for (auto *per_channel : { &counts.sent, &counts.seen, &counts.consumed })
    for (auto &per_rank : *per_channel)
      per_rank.assign (state.nranks, 0);
}

int
pairwise_sync (const std::vector<gaspi_rank_t> &partners)
{
  constexpr std::size_t ch = images_channel;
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
  constexpr std::size_t ch = barrier_channel;
  const auto n = static_cast<std::size_t> (t.size ());
  const auto me = static_cast<std::size_t> (t.index);
  const std::uint64_t number = entered_counter (t).fetch_add (1) + 1;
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
      /* An image that is gone did not pass on what it knew: wait for
         the others directly (F2023 11.7.11: the remaining images still
         synchronise).  */
      wait_for_arrivals (t, number);
    }
  std::atomic_thread_fence (std::memory_order_seq_cst);
  return result;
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
  report_errorf (result, stat, errmsg, errmsg_len, "%s: %s image", what,
                 result == CAF_STAT_FAILED_IMAGE ? "failed" : "stopped");
}

} // namespace caf_gaspi

using namespace caf_gaspi;

extern "C" void
_gfortran_caf_sync_all (int *stat, char *errmsg, size_t errmsg_len)
{
  /* SYNC ALL synchronises the images of the current team; the barrier
     reports stopped and failed images.  */
  finish_sync (team_sync (*current_team), "SYNC ALL", stat, errmsg,
               errmsg_len);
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
  finish_sync (pairwise_sync (partners), "SYNC IMAGES", stat, errmsg,
               errmsg_len);
}
