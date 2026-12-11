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
#include <atomic>
#include <utility>
#include <vector>

namespace caf_gaspi
{

void
sync_init ()
{
  gaspi_number_t max_notifications = 0;
  CAF_GASPI_CHECK (gaspi_notification_num (&max_notifications));
  if (max_notifications < state.nranks)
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

void
team_barrier (const team &t)
{
  if (&t == &initial_team ())
    barrier_all ();
  else
    {
      wait_all_queues ();
      team_allreduce_barrier (t);
    }
}

} // namespace caf_gaspi

using namespace caf_gaspi;

extern "C" void
_gfortran_caf_sync_all (int *stat, char *errmsg, size_t errmsg_len)
{
  std::atomic_thread_fence (std::memory_order_seq_cst);
  /* SYNC ALL synchronises the images of the current team.  */
  team_barrier (*current_team);
  set_success (stat, errmsg, errmsg_len);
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
  /* Every image counts the SYNC IMAGES it executed with each other
     image (sent) and the notifications it consumed from each other
     image (consumed).  A SYNC IMAGES with image J sends J a
     notification whose value is the new count, then waits until J's
     count for us exceeds what we consumed.  Notification values only
     grow, so a later one may stand for several.  */
  static std::vector<gaspi_notification_t> sent;
  static std::vector<gaspi_notification_t> seen;
  static std::vector<gaspi_notification_t> consumed;
  if (sent.empty ())
    {
      sent.assign (state.nranks, 0);
      seen.assign (state.nranks, 0);
      consumed.assign (state.nranks, 0);
    }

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

  /* Our earlier coindexed writes are complete (they are synchronous);
     make our own memory operations visible before notifying.  */
  std::atomic_thread_fence (std::memory_order_seq_cst);
  for (const gaspi_rank_t r : partners)
    CAF_GASPI_CHECK (gaspi_notify (
        sync_segment, r, static_cast<gaspi_notification_id_t> (state.rank),
        ++sent[r], main_queue, GASPI_BLOCK));
  CAF_GASPI_CHECK (gaspi_wait (main_queue, GASPI_BLOCK));

  for (const gaspi_rank_t r : partners)
    {
      const auto id = static_cast<gaspi_notification_id_t> (r);
      while (seen[r] <= consumed[r])
        {
          gaspi_notification_id_t got = 0;
          CAF_GASPI_CHECK (wait_with_backoff ([&] (gaspi_timeout_t t) {
            return gaspi_notify_waitsome (sync_segment, id, 1, &got, t);
          }));
          gaspi_notification_t value = 0;
          CAF_GASPI_CHECK (gaspi_notify_reset (sync_segment, got, &value));
          seen[r] = std::max (seen[r], value);
        }
      ++consumed[r];
    }
  std::atomic_thread_fence (std::memory_order_seq_cst);
  set_success (stat, errmsg, errmsg_len);
}
