/* LOCK, UNLOCK, CRITICAL and events.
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

/* Locks, CRITICAL constructs and events.  Each lock or event variable
   is a 64-bit word in the symmetric heap (see register.cc), changed
   only with GASPI atomics so that remote and local updates are
   consistent.  A lock word holds 0 when unlocked and the image index
   of the holder otherwise; an event word holds the event count.  */

#include "caf_gaspi.h"

#include <array>
#include <atomic>
#include <cstdio>
#include <utility>

namespace caf_gaspi
{

namespace
{

/* Rank of IMAGE_INDEX; 0 means this image.  */
bool
target_rank (int image_index, gaspi_rank_t *rank, const char *what, int *stat,
             char *errmsg, size_t errmsg_len)
{
  if (image_index == 0)
    {
      *rank = state.rank;
      return true;
    }
  if (image_index < 1 || std::cmp_greater (image_index, state.nranks))
    {
      std::array<char, 96> msg{};
      std::snprintf (msg.data (), msg.size (), "%s: invalid image index %d",
                     what, image_index);
      report_error (1, msg.data (), stat, errmsg, errmsg_len);
      return false;
    }
  *rank = static_cast<gaspi_rank_t> (image_index - 1);
  return true;
}

gaspi_offset_t
word_offset (caf_token_t token, size_t index)
{
  const token_data *t = to_token (token);
  if (t == nullptr || !t->in_heap)
    fatal ("lock or event variable outside the symmetric heap");
  return t->offset + (index * sizeof (gaspi_atomic_value_t));
}

gaspi_atomic_value_t
remote_fetch_add (gaspi_offset_t off, gaspi_rank_t rank,
                  gaspi_atomic_value_t add)
{
  gaspi_atomic_value_t old = 0;
  CAF_GASPI_CHECK (gaspi_atomic_fetch_add (heap_segment, off, rank, add, &old,
                                           GASPI_BLOCK));
  return old;
}

gaspi_atomic_value_t
remote_cas (gaspi_offset_t off, gaspi_rank_t rank, gaspi_atomic_value_t expect,
            gaspi_atomic_value_t desired)
{
  gaspi_atomic_value_t old = 0;
  CAF_GASPI_CHECK (gaspi_atomic_compare_swap (heap_segment, off, rank, expect,
                                              desired, &old, GASPI_BLOCK));
  return old;
}

/* Back off between polls of a remote word.  */
void
pause (unsigned attempt)
{
  if (attempt < 16)
    return;
  if (attempt < 256)
    sched_yield ();
  else
    {
      const timespec t{ .tv_sec = 0, .tv_nsec = 20000 };
      nanosleep (&t, nullptr);
    }
}

} // namespace

} // namespace caf_gaspi

using namespace caf_gaspi;

extern "C" void
_gfortran_caf_lock (caf_token_t token, size_t index, int image_index,
                    int *acquired_lock, int *stat, char *errmsg,
                    size_t errmsg_len)
{
  gaspi_rank_t rank = 0;
  if (!target_rank (image_index, &rank, "LOCK", stat, errmsg, errmsg_len))
    return;
  const gaspi_offset_t off = word_offset (token, index);
  const gaspi_atomic_value_t me = state.rank + 1;
  for (unsigned attempt = 0;; ++attempt)
    {
      const gaspi_atomic_value_t old = remote_cas (off, rank, 0, me);
      if (old == 0)
        {
          if (acquired_lock != nullptr)
            *acquired_lock = 1;
          break;
        }
      if (old == me)
        {
          report_error (CAF_STAT_LOCKED,
                        "LOCK: lock variable already locked by this image",
                        stat, errmsg, errmsg_len);
          return;
        }
      if (acquired_lock != nullptr)
        {
          *acquired_lock = 0;
          break;
        }
      pause (attempt);
    }
  /* LOCK is an image control statement: later accesses must not move
     before it.  */
  std::atomic_thread_fence (std::memory_order_seq_cst);
  set_success (stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_unlock (caf_token_t token, size_t index, int image_index,
                      int *stat, char *errmsg, size_t errmsg_len)
{
  gaspi_rank_t rank = 0;
  if (!target_rank (image_index, &rank, "UNLOCK", stat, errmsg, errmsg_len))
    return;
  std::atomic_thread_fence (std::memory_order_seq_cst);
  wait_all_queues ();
  const gaspi_offset_t off = word_offset (token, index);
  const gaspi_atomic_value_t me = state.rank + 1;
  const gaspi_atomic_value_t old = remote_cas (off, rank, me, 0);
  if (old == me)
    set_success (stat, errmsg, errmsg_len);
  else if (old == 0)
    report_error (CAF_STAT_UNLOCKED, "UNLOCK: lock variable is not locked",
                  stat, errmsg, errmsg_len);
  else
    report_error (CAF_STAT_LOCKED_OTHER_IMAGE,
                  "UNLOCK: lock variable is locked by another image", stat,
                  errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_event_post (caf_token_t token, size_t index, int image_index,
                          int *stat, char *errmsg, size_t errmsg_len)
{
  gaspi_rank_t rank = 0;
  if (!target_rank (image_index, &rank, "EVENT POST", stat, errmsg,
                    errmsg_len))
    return;
  /* Segment ordering: our earlier accesses happen before the post.  */
  std::atomic_thread_fence (std::memory_order_seq_cst);
  wait_all_queues ();
  (void)remote_fetch_add (word_offset (token, index), rank, 1);
  set_success (stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_event_wait (caf_token_t token, size_t index, int until_count,
                          int *stat, char *errmsg, size_t errmsg_len)
{
  const gaspi_offset_t off = word_offset (token, index);
  const auto need
      = static_cast<gaspi_atomic_value_t> (until_count > 0 ? until_count : 1);
  for (unsigned attempt = 0;; ++attempt)
    {
      const gaspi_atomic_value_t count = remote_fetch_add (off, state.rank, 0);
      if (count >= need)
        {
          /* Subtract NEED; only this image waits on its own events, so
             the count cannot drop below NEED meanwhile.  */
          (void)remote_fetch_add (off, state.rank, ~need + 1);
          break;
        }
      pause (attempt);
    }
  std::atomic_thread_fence (std::memory_order_seq_cst);
  set_success (stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_event_query (caf_token_t token, size_t index, int image_index,
                           int *count, int *stat)
{
  gaspi_rank_t rank = 0;
  if (!target_rank (image_index, &rank, "EVENT_QUERY", stat, nullptr, 0))
    return;
  *count = static_cast<int> (
      remote_fetch_add (word_offset (token, index), rank, 0));
  set_success (stat, nullptr, 0);
}
