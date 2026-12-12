/* Memory and one-sided access for the prif module: the non-symmetric
   heap, the address table and contiguous get and put.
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

/* PRIF passes the target of a coindexed access either as a byte offset
   into a coarray (direct) or as an address in the target image's
   address space (indirect).  Coarrays live in the symmetric heap, where
   a coarray has the same offset on every image.  prif_allocate takes
   memory from a second, non-symmetric heap in its own segment.  Every
   image publishes the base addresses of both segments at start-up, so
   an address on any image translates into (segment, offset).

   Until the runtime is split into a compiler-neutral core (plan, P0),
   the non-symmetric heap is a separate segment of a quarter of
   CAF_GASPI_HEAP_SIZE; the plan is one segment shared by both heaps.

   Transfers go through a staging segment, since GASPI needs the local
   side in registered memory, and complete before returning: PRIF puts
   block on source completion and gets until the data has arrived.  */

#include "../caf_gaspi.h"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <map>
#include <mutex>
#include <vector>

namespace caf_gaspi
{

namespace
{

constexpr gaspi_segment_id_t local_heap_segment = 5;
constexpr gaspi_segment_id_t staging_segment = 6;
constexpr std::size_t staging_size = std::size_t{ 4 } << 20;
constexpr std::size_t local_heap_alignment = 64;

/* Default size of the symmetric heap, as in init.cc.  */
constexpr std::size_t default_heap_size = std::size_t{ 256 } << 20;

struct segment_bases
{
  std::uintptr_t heap = 0;  /* Symmetric heap.  */
  std::uintptr_t local = 0; /* Non-symmetric heap.  */
};

/* Base addresses of both heaps on every image, by rank.  */
std::vector<segment_bases> bases;
std::size_t heap_bytes = 0;
std::size_t local_bytes = 0;
char *local_base = nullptr;
char *staging = nullptr;

/* The non-symmetric heap: first fit over free blocks, coalesced.
   prif_allocate may be called from several threads.  */
std::mutex local_mutex;
/* One transfer at a time through the staging segment.  */
std::mutex staging_mutex;
std::map<std::size_t, std::size_t> local_free; /* Offset -> size.  */
std::map<std::size_t, std::size_t> local_used;

/* Where ADDR on RANK lives, as (segment, offset) for SIZE bytes.  */
[[nodiscard]] bool
translate (gaspi_rank_t rank, std::uintptr_t addr, std::size_t size,
           gaspi_segment_id_t *seg, gaspi_offset_t *off)
{
  const segment_bases &b = bases.at (rank);
  if (addr >= b.heap && addr - b.heap + size <= heap_bytes)
    {
      *seg = heap_segment;
      *off = addr - b.heap;
      return true;
    }
  if (addr >= b.local && addr - b.local + size <= local_bytes)
    {
      *seg = local_heap_segment;
      *off = addr - b.local;
      return true;
    }
  return false;
}

/* Wait for the transfers on the main queue.  Returns 0 or the state of
   RANK if it is no longer running.  */
[[nodiscard]] int
complete (gaspi_rank_t rank)
{
  const gaspi_return_t ret = wait_with_backoff (
      [] (gaspi_timeout_t t) { return gaspi_wait (main_queue, t); });
  if (ret == GASPI_SUCCESS)
    return 0;
  if (!check_alive (rank))
    return CAF_STAT_FAILED_IMAGE;
  check_gaspi (ret, "gaspi_wait");
  return 0;
}

/* Copy SIZE bytes between LOCAL and (SEG, OFF) on RANK, through the
   staging segment.  */
[[nodiscard]] int
transfer (bool put, gaspi_rank_t rank, gaspi_segment_id_t seg,
          gaspi_offset_t off, char *local, std::size_t size)
{
  if (const int s = image_state (rank); s != 0)
    return s;
  for (std::size_t done = 0; done < size;)
    {
      const std::size_t n = std::min (staging_size, size - done);
      if (put)
        {
          std::memcpy (staging, local + done, n);
          check_gaspi (gaspi_write (staging_segment, 0, rank, seg, off + done,
                                    n, main_queue, GASPI_BLOCK),
                       "gaspi_write");
        }
      else
        check_gaspi (gaspi_read (staging_segment, 0, rank, seg, off + done, n,
                                 main_queue, GASPI_BLOCK),
                     "gaspi_read");
      if (const int s = complete (rank); s != 0)
        return s;
      if (!put)
        std::memcpy (local + done, staging, n);
      done += n;
    }
  return 0;
}

} // namespace

} // namespace caf_gaspi

using namespace caf_gaspi;

/* Called by prif_init after the runtime has started: collective.  */
extern "C" void
prif_gaspi_start ()
{
  heap_bytes = size_from_env ("CAF_GASPI_HEAP_SIZE", default_heap_size);
  heap_bytes = align_up (heap_bytes, 64);
  local_bytes = align_up (heap_bytes / 4, local_heap_alignment);
  local_base = create_segment (local_heap_segment, local_bytes,
                               GASPI_MEM_UNINITIALIZED);
  staging = create_segment (staging_segment, staging_size,
                            GASPI_MEM_UNINITIALIZED);
  local_free.emplace (0, local_bytes);

  /* Publish both base addresses: an element-wise sum in which each
     image fills only its own pair.  */
  const std::size_t n = state.nranks;
  std::vector<std::int64_t> v (2 * n, 0);
  v[2 * state.rank] = static_cast<std::int64_t> (
      reinterpret_cast<std::uintptr_t> (heap_address (0)));
  v[2 * state.rank + 1]
      = static_cast<std::int64_t> (reinterpret_cast<std::uintptr_t> (local_base));
  if (team_sum_i64 (initial_team (), v) != 0)
    fatal ("prif_init: an image failed during start-up");
  bases.resize (n);
  for (std::size_t r = 0; r < n; ++r)
    {
      bases[r].heap = static_cast<std::uintptr_t> (v[2 * r]);
      bases[r].local = static_cast<std::uintptr_t> (v[2 * r + 1]);
    }
}

/* Symmetric allocation: same offset on every image.  Returns the local
   address, or null when the heap is exhausted.  */
extern "C" void *
prif_gaspi_heap_alloc (std::size_t size, std::uint64_t *offset)
{
  gaspi_offset_t off = 0;
  if (!heap_alloc (size, &off))
    return nullptr;
  *offset = off;
  return heap_address (off);
}

extern "C" void
prif_gaspi_heap_free (std::uint64_t offset)
{
  heap_free (offset);
}

/* Non-symmetric allocation (prif_allocate).  */
extern "C" void *
prif_gaspi_local_alloc (std::size_t size)
{
  const std::size_t need
      = align_up (size == 0 ? 1 : size, local_heap_alignment);
  const std::lock_guard<std::mutex> lock (local_mutex);
  for (auto it = local_free.begin (); it != local_free.end (); ++it)
    {
      if (it->second < need)
        continue;
      const auto [off, avail] = *it;
      local_free.erase (it);
      if (avail > need)
        local_free.emplace (off + need, avail - need);
      local_used.emplace (off, need);
      return local_base + off;
    }
  return nullptr;
}

/* Returns nonzero if P was not allocated by prif_gaspi_local_alloc.  */
extern "C" int
prif_gaspi_local_free (void *p)
{
  const auto *c = static_cast<const char *> (p);
  if (c < local_base || c >= local_base + local_bytes)
    return 1;
  const std::lock_guard<std::mutex> lock (local_mutex);
  auto used = local_used.find (static_cast<std::size_t> (c - local_base));
  if (used == local_used.end ())
    return 1;
  std::size_t start = used->first;
  std::size_t size = used->second;
  local_used.erase (used);
  auto next = local_free.lower_bound (start);
  if (next != local_free.end () && start + size == next->first)
    {
      size += next->second;
      next = local_free.erase (next);
    }
  if (next != local_free.begin ())
    {
      auto prev = std::prev (next);
      if (prev->first + prev->second == start)
        {
          start = prev->first;
          size += prev->second;
          local_free.erase (prev);
        }
    }
  local_free.emplace (start, size);
  return 0;
}

/* Address of OFFSET in the symmetric heap of initial-team image
   IMAGE.  */
extern "C" std::intptr_t
prif_gaspi_heap_address (int image, std::uint64_t offset)
{
  return static_cast<std::intptr_t> (
      bases.at (static_cast<std::size_t> (image - 1)).heap + offset);
}

/* Copy SIZE bytes between the calling image's BUFFER and address
   REMOTE on initial-team image IMAGE.  Returns 0, a libcaf STAT value
   for a stopped or failed image, or -1 for an address outside the
   segments.  */
extern "C" int
prif_gaspi_transfer (int put, int image, std::intptr_t remote, void *buffer,
                     std::size_t size)
{
  if (size == 0)
    return 0;
  const auto rank = static_cast<gaspi_rank_t> (image - 1);
  if (rank == state.rank)
    {
      auto *r = reinterpret_cast<void *> (remote);
      if (put != 0)
        std::memcpy (r, buffer, size);
      else
        std::memcpy (buffer, r, size);
      return 0;
    }
  gaspi_segment_id_t seg = 0;
  gaspi_offset_t off = 0;
  if (!translate (rank, static_cast<std::uintptr_t> (remote), size, &seg,
                  &off))
    return -1;
  const std::lock_guard<std::mutex> lock (staging_mutex);
  return transfer (put != 0, rank, seg, off, static_cast<char *> (buffer),
                   size);
}
