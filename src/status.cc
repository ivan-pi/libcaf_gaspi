/* Image status: stopped and failed images.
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

/* Every image keeps a status word for each image in segment
   status_segment: 0 running, CAF_STAT_STOPPED_IMAGE once that image has
   initiated normal termination, CAF_STAT_FAILED_IMAGE once it has
   failed.  An image that stops or executes FAIL IMAGE writes its own
   word on all other images with a GASPI compare-and-swap.  An image
   that dies without doing so (a crash, kill -9) is found by
   gaspi_proc_ping from images that wait for it, and marked failed
   locally.  */

#include "caf_gaspi.h"

#include <GASPI_Ext.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <vector>

namespace caf_gaspi
{

namespace
{

std::uint64_t *status_words = nullptr;

void
announce (std::uint64_t code)
{
  const gaspi_offset_t off = state.rank * sizeof (std::uint64_t);
  status_words[state.rank] = code;
  for (gaspi_rank_t r = 0; r < state.nranks; ++r)
    {
      if (r == state.rank)
        continue;
      gaspi_atomic_value_t old = 0;
      /* A short timeout: a dead image must not block us.  */
      (void)gaspi_atomic_compare_swap (status_segment, off, r, 0, code, &old,
                                       1000);
    }
}

} // namespace

void
status_init ()
{
  status_words = reinterpret_cast<std::uint64_t *> (
      create_segment (status_segment, state.nranks * sizeof (std::uint64_t),
                      GASPI_MEM_INITIALIZED));
}

int
image_state (gaspi_rank_t rank)
{
  if (status_words == nullptr)
    return 0;
  return static_cast<int> (
      std::atomic_ref<std::uint64_t> (status_words[rank]).load ());
}

bool
check_alive (gaspi_rank_t rank)
{
  if (image_state (rank) == CAF_STAT_FAILED_IMAGE)
    return false;
  /* Only repeated definite errors mean failure: a timeout, or a single
     error, may just be a busy (oversubscribed) machine.  */
  int errors = 0;
  for (int attempt = 0; attempt < 3; ++attempt)
    {
      const gaspi_return_t ret = gaspi_proc_ping (rank, 2000);
      if (ret == GASPI_SUCCESS || ret == GASPI_TIMEOUT
          || image_state (rank) == CAF_STAT_FAILED_IMAGE)
        break;
      ++errors;
      const timespec pause{ .tv_sec = 0, .tv_nsec = 100000000 };
      nanosleep (&pause, nullptr);
    }
  if (errors == 3)
    {
      std::atomic_ref<std::uint64_t> (status_words[rank])
          .store (CAF_STAT_FAILED_IMAGE);
      return false;
    }
  return true;
}

bool
unreachable_peer_failed ()
{
  std::vector<gaspi_state_t> states (state.nranks, GASPI_STATE_HEALTHY);
  if (gaspi_state_vec_get (states.data ()) != GASPI_SUCCESS)
    return false;
  bool failed = false;
  for (gaspi_rank_t r = 0; r < state.nranks; ++r)
    if (r != state.rank && states[r] == GASPI_STATE_CORRUPT
        && !check_alive (r))
      failed = true;
  return failed;
}

bool
any_failed ()
{
  for (gaspi_rank_t r = 0; r < state.nranks; ++r)
    if (image_state (r) == CAF_STAT_FAILED_IMAGE)
      return true;
  return false;
}

void
announce_stopped ()
{
  announce (CAF_STAT_STOPPED_IMAGE);
}

void
wait_all_terminated ()
{
  /* Normal termination: wait until every other image has initiated
     termination or failed.  */
  for (gaspi_rank_t r = 0; r < state.nranks; ++r)
    {
      if (r == state.rank)
        continue;
      liveness_probe probe (r);
      while (image_state (r) == 0)
        {
          const timespec t{ .tv_sec = 0, .tv_nsec = 200000 };
          nanosleep (&t, nullptr);
          (void)probe.alive ();
        }
    }
}

} // namespace caf_gaspi

using namespace caf_gaspi;

namespace
{

/* Images of the team given by TEAM (or the current team).  */
const caf_gaspi::team &
team_of (const caf_team_t *team)
{
  if (team != nullptr && *team != nullptr)
    return *static_cast<const caf_gaspi::team *> (*team);
  return *current_team;
}

template <typename T>
void
fill (gfc_descriptor_t *array, const std::vector<int> &images)
{
  const std::size_t n = images.size ();
  array->base_addr = n > 0 ? std::malloc (n * sizeof (T)) : nullptr;
  for (std::size_t i = 0; i < n; ++i)
    static_cast<T *> (array->base_addr)[i] = static_cast<T> (images[i]);
}

void
images_with (gfc_descriptor_t *array, const caf_team_t *team, const int *kind,
             int code)
{
  const caf_gaspi::team &t = team_of (team);
  std::vector<int> found;
  for (std::size_t i = 0; i < t.members.size (); ++i)
    if (image_state (t.members[i]) == code)
      found.push_back (static_cast<int> (i) + 1);
  const int k = kind != nullptr ? *kind : 4;
  switch (k)
    {
    case 1:
      fill<std::int8_t> (array, found);
      break;
    case 2:
      fill<std::int16_t> (array, found);
      break;
    case 4:
      fill<std::int32_t> (array, found);
      break;
    case 8:
      fill<std::int64_t> (array, found);
      break;
    default:
      fatal ("FAILED_IMAGES/STOPPED_IMAGES: unsupported kind %d", k);
    }
  array->dtype.type = BT_INTEGER;
  array->dtype.elem_len = static_cast<size_t> (k);
  /* gfortran treats the result as zero-based: it computes the upper
     bound of the assigned array as ubound + 1.  */
  const index_type lb = 0;
  const index_type ub = static_cast<index_type> (found.size ()) - 1;
  set_contiguous (array, 1, &lb, &ub, static_cast<std::size_t> (k));
}

} // namespace

extern "C" void
_gfortran_caf_fail_image (void)
{
  std::fputs ("IMAGE FAILED!\n", stderr);
  std::fflush (stdout);
  std::fflush (stderr);
  /* Deliver what we already sent (e.g. barrier notifications) before
     disappearing.  */
  (void)gaspi_wait (main_queue, 2000);
  announce (CAF_STAT_FAILED_IMAGE);
  /* The image takes no further part (requests to it are refused by the
     callers), but the process stays until every other image has
     stopped or failed: GPI-2 1.8.0's TCP device can abort surviving
     processes (double free) when a peer's connections vanish.  Exit
     status 0 so that cafrun keeps the other images running.  An image
     that dies without announcing it is found by pinging, once a
     second.  */
  auto last_ping = std::chrono::steady_clock::now ();
  for (;;)
    {
      const auto now = std::chrono::steady_clock::now ();
      const bool ping = now - last_ping > std::chrono::seconds (1);
      if (ping)
        last_ping = now;
      bool others_running = false;
      for (gaspi_rank_t r = 0; r < state.nranks; ++r)
        if (r != state.rank && image_state (r) == 0)
          others_running = !ping || check_alive (r) || others_running;
      if (!others_running)
        break;
      const timespec pause{ .tv_sec = 0, .tv_nsec = 2000000 };
      nanosleep (&pause, nullptr);
    }
  _exit (0);
}

extern "C" int
_gfortran_caf_image_status (int image, caf_team_t *team)
{
  const caf_gaspi::team &t = team_of (team);
  gaspi_rank_t rank = 0;
  /* Like libcaf_shmem (and GCC's tests): an image index beyond the team
     is reported as stopped.  */
  if (!team_rank (t, image, &rank))
    return CAF_STAT_STOPPED_IMAGE;
  return rank == state.rank ? 0 : image_state (rank);
}

extern "C" void
_gfortran_caf_failed_images (gfc_descriptor_t *array, caf_team_t *team,
                             int *kind)
{
  images_with (array, team, kind, CAF_STAT_FAILED_IMAGE);
}

extern "C" void
_gfortran_caf_stopped_images (gfc_descriptor_t *array, caf_team_t *team,
                              int *kind)
{
  images_with (array, team, kind, CAF_STAT_STOPPED_IMAGE);
}
