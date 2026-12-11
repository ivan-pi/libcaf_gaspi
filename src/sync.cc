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
  if (max_notifications < 2U * state.nranks)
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

/* Pairwise synchronisation.  Every image counts, per partner and
   channel, the synchronisations it started (sent) and the
   notifications it consumed.  Synchronising with J sends J a
   notification (id = our rank + channel * nranks) whose value is the
   new count, then waits until J's count for us exceeds what we
   consumed.  Notification values only grow, so a later one may stand
   for several.  While waiting, a partner that has stopped or failed
   ends the wait with the corresponding status.  */
int
pairwise_sync (const std::vector<gaspi_rank_t> &partners, int channel)
{
  static std::array<std::vector<gaspi_notification_t>, 2> sent;
  static std::array<std::vector<gaspi_notification_t>, 2> seen;
  static std::array<std::vector<gaspi_notification_t>, 2> consumed;
  const auto ch = static_cast<std::size_t> (channel);
  if (sent[ch].empty ())
    {
      sent[ch].assign (state.nranks, 0);
      seen[ch].assign (state.nranks, 0);
      consumed[ch].assign (state.nranks, 0);
    }
  const auto id_base = static_cast<gaspi_notification_id_t> (
      static_cast<std::size_t> (state.nranks) * ch);

  /* Our coindexed writes are complete (they are synchronous); make our
     own memory operations visible before notifying.  */
  std::atomic_thread_fence (std::memory_order_seq_cst);
  wait_all_queues ();
  for (const gaspi_rank_t r : partners)
    {
      if (image_state (r) == CAF_STAT_FAILED_IMAGE)
        continue;
      /* A failing notify means the partner is gone.  */
      if (gaspi_notify (
              sync_segment, r,
              static_cast<gaspi_notification_id_t> (id_base + state.rank),
              ++sent[ch][r], main_queue, 1000)
          != GASPI_SUCCESS)
        (void)check_alive (r);
    }
  (void)gaspi_wait (main_queue, 1000);

  int result = 0;
  for (const gaspi_rank_t r : partners)
    {
      const auto id = static_cast<gaspi_notification_id_t> (id_base + r);
      auto last_check = std::chrono::steady_clock::now ();
      unsigned attempt = 0;
      while (seen[ch][r] <= consumed[ch][r])
        {
          gaspi_notification_id_t got = 0;
          if (gaspi_notify_waitsome (sync_segment, id, 1, &got, GASPI_TEST)
              == GASPI_SUCCESS)
            {
              gaspi_notification_t value = 0;
              CAF_GASPI_CHECK (gaspi_notify_reset (sync_segment, got, &value));
              seen[ch][r] = std::max (seen[ch][r], value);
              continue;
            }
          /* Not there yet: has the partner stopped or failed?  */
          const int st = image_state (r);
          if (st != 0)
            {
              result = std::max (result, st);
              break;
            }
          const auto now = std::chrono::steady_clock::now ();
          if (now - last_check > std::chrono::seconds (1))
            {
              last_check = now;
              if (!check_alive (r))
                {
                  result = CAF_STAT_FAILED_IMAGE;
                  break;
                }
            }
          if (++attempt > 64)
            {
              const timespec t{ .tv_sec = 0, .tv_nsec = 20000 };
              nanosleep (&t, nullptr);
            }
        }
      if (seen[ch][r] > consumed[ch][r])
        ++consumed[ch][r];
    }
  std::atomic_thread_fence (std::memory_order_seq_cst);
  return result;
}

void
team_barrier (const team &t)
{
  std::vector<gaspi_rank_t> partners;
  for (const gaspi_rank_t r : t.members)
    if (r != state.rank)
      partners.push_back (r);
  (void)pairwise_sync (partners, 1);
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
  /* SYNC ALL synchronises the images of the current team.  */
  std::vector<gaspi_rank_t> partners;
  for (const gaspi_rank_t r : current_team->members)
    if (r != state.rank)
      partners.push_back (r);
  finish_sync (pairwise_sync (partners, 1), "SYNC ALL", stat, errmsg,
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
  finish_sync (pairwise_sync (partners, 0), "SYNC IMAGES", stat, errmsg,
               errmsg_len);
}
