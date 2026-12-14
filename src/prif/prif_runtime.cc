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

#include <GASPI_Ext.h>

#include <cstdint>
#include <cstdlib>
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
  if (image_state (rank) == CAF_STAT_FAILED_IMAGE)
    return CAF_STAT_FAILED_IMAGE;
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

/* Copy SIZE bytes between (LSEG, LOFF) on this image and (SEG, OFF) on
   RANK without staging, in pieces of at most the largest GASPI
   transfer.  */
[[nodiscard]] int
transfer_direct (bool put, gaspi_rank_t rank, gaspi_segment_id_t seg,
                 gaspi_offset_t off, gaspi_segment_id_t lseg,
                 gaspi_offset_t loff, std::size_t size)
{
  if (image_state (rank) == CAF_STAT_FAILED_IMAGE)
    return CAF_STAT_FAILED_IMAGE;
  static const std::size_t max_piece = [] {
    gaspi_size_t m = 0;
    CAF_GASPI_CHECK (gaspi_transfer_size_max (&m));
    return static_cast<std::size_t> (m);
  }();
  for (std::size_t done = 0; done < size;)
    {
      const std::size_t n = std::min (max_piece, size - done);
      if (put)
        check_gaspi (gaspi_write (lseg, loff + done, rank, seg, off + done, n,
                                  main_queue, GASPI_BLOCK),
                     "gaspi_write");
      else
        check_gaspi (gaspi_read (lseg, loff + done, rank, seg, off + done, n,
                                 main_queue, GASPI_BLOCK),
                     "gaspi_read");
      done += n;
    }
  return complete (rank);
}

} // namespace

} // namespace caf_gaspi

using namespace caf_gaspi;

/* Called by prif_init after the runtime has started: collective.  */
extern "C" void
prif_gaspi_start ()
{
  /* A PRIF program need not call prif_stop: its main program may just
     return, as Caffeine's test driver does.  Terminate normally then
     too (announce the stop and wait for the other images), or an image
     still waiting for this one would see it fail.  After prif_stop,
     error stop or fail image this does nothing: the runtime has
     finalized already, or the image left with _exit.  */
  if (std::atexit ([] { _gfortran_caf_finalize (); }) != 0)
    fatal ("prif_init: cannot register the exit handler");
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
  const std::size_t me = state.rank;
  std::vector<std::int64_t> v (2 * n, 0);
  v[2 * me] = static_cast<std::int64_t> (
      reinterpret_cast<std::uintptr_t> (heap_address (0)));
  v[(2 * me) + 1] = static_cast<std::int64_t> (
      reinterpret_cast<std::uintptr_t> (local_base));
  if (team_sum_i64 (initial_team (), v) != 0)
    fatal ("prif_init: an image failed during start-up");
  bases.resize (n);
  for (std::size_t r = 0; r < n; ++r)
    {
      bases[r].heap = static_cast<std::uintptr_t> (v[2 * r]);
      bases[r].local = static_cast<std::uintptr_t> (v[(2 * r) + 1]);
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
   REMOTE on initial-team image IMAGE.  Returns 0, CAF_STAT_FAILED_IMAGE
   for a failed image, or -1 for an address outside the segments.  A
   stopped image's data remain available (F2023 5.3.7, NOTE 2): its
   segments live until every image has terminated.  */
extern "C" int
prif_gaspi_transfer (int put, int image, std::intptr_t remote, void *buffer,
                     std::size_t size)
{
  if (size == 0)
    return 0;
  const auto rank = static_cast<gaspi_rank_t> (image - 1);
  if (rank == state.rank)
    {
      /* PRIF passes addresses as integers.  */
      // NOLINTNEXTLINE(performance-no-int-to-ptr)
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
  /* A buffer in one of this image's segments (a coarray, or memory from
     prif_allocate) needs no staging.  */
  gaspi_segment_id_t lseg = 0;
  gaspi_offset_t loff = 0;
  if (translate (state.rank, reinterpret_cast<std::uintptr_t> (buffer), size,
                 &lseg, &loff))
    return transfer_direct (put != 0, rank, seg, off, lseg, loff, size);
  const std::lock_guard<std::mutex> lock (staging_mutex);
  return transfer (put != 0, rank, seg, off, static_cast<char *> (buffer),
                   size);
}

/* Strided transfers.  */

namespace
{

/* Byte offsets of the RANK-dimensional region with EXTENT and STRIDE,
   first dimension fastest.  */
[[nodiscard]] std::vector<std::ptrdiff_t>
element_offsets (const std::ptrdiff_t *stride, const std::size_t *extent,
                 int rank)
{
  std::size_t n = 1;
  for (int i = 0; i < rank; ++i)
    n *= extent[i];
  std::vector<std::ptrdiff_t> offs;
  offs.reserve (n);
  if (n == 0)
    return offs;
  std::vector<std::size_t> idx (static_cast<std::size_t> (rank), 0);
  std::ptrdiff_t off = 0;
  for (std::size_t k = 0; k < n; ++k)
    {
      offs.push_back (off);
      for (int i = 0; i < rank; ++i)
        {
          const auto u = static_cast<std::size_t> (i);
          if (++idx[u] < extent[i])
            {
              off += stride[i];
              break;
            }
          off -= stride[i] * static_cast<std::ptrdiff_t> (extent[i] - 1);
          idx[u] = 0;
        }
    }
  return offs;
}

/* Wait for the main queue when it is more than half full.  */
[[nodiscard]] int
drain_if_full (gaspi_rank_t rank)
{
  gaspi_number_t used = 0;
  gaspi_number_t max = 0;
  if (gaspi_queue_size (main_queue, &used) == GASPI_SUCCESS
      && gaspi_queue_size_max (&max) == GASPI_SUCCESS && used >= max / 2)
    return complete (rank);
  return 0;
}

} // namespace

/* Copy the ELEM-byte elements of a strided region between the calling
   image (LOCAL, LSTRIDE) and initial-team image IMAGE (REMOTE,
   RSTRIDE).  Returns as prif_gaspi_transfer.  */
extern "C" int
prif_gaspi_strided (int put, int image, std::intptr_t remote,
                    const std::ptrdiff_t *rstride, void *local,
                    const std::ptrdiff_t *lstride, std::size_t elem,
                    const std::size_t *extent, int rank)
{
  const std::vector<std::ptrdiff_t> roffs
      = element_offsets (rstride, extent, rank);
  const std::vector<std::ptrdiff_t> loffs
      = element_offsets (lstride, extent, rank);
  if (roffs.empty () || elem == 0)
    return 0;
  auto *lbase = static_cast<char *> (local);
  const auto target = static_cast<gaspi_rank_t> (image - 1);
  if (target == state.rank)
    {
      // NOLINTNEXTLINE(performance-no-int-to-ptr)
      auto *rbase = reinterpret_cast<char *> (remote);
      for (std::size_t k = 0; k < roffs.size (); ++k)
        {
          if (put != 0)
            std::memcpy (rbase + roffs[k], lbase + loffs[k], elem);
          else
            std::memcpy (lbase + loffs[k], rbase + roffs[k], elem);
        }
      return 0;
    }

  /* The whole region must lie in one segment.  */
  const auto [lo, hi] = std::minmax_element (roffs.begin (), roffs.end ());
  gaspi_segment_id_t seg = 0;
  gaspi_offset_t base = 0;
  if (!translate (target, static_cast<std::uintptr_t> (remote + *lo),
                  static_cast<std::size_t> (*hi - *lo) + elem, &seg, &base))
    return -1;
  if (image_state (target) == CAF_STAT_FAILED_IMAGE)
    return CAF_STAT_FAILED_IMAGE;

  const std::lock_guard<std::mutex> lock (staging_mutex);

  /* A get whose elements are spread over a modest span reads the whole
     span with one request and picks the elements out: with GPI-2's TCP
     device every request costs several microseconds, however small.
     Puts cannot do this, since other images may write the gaps.  */
  const auto span = static_cast<std::size_t> (*hi - *lo) + elem;
  if (put == 0 && span <= staging_size
      && span <= std::max<std::size_t> (8 * elem * roffs.size (), 64 << 10))
    {
      check_gaspi (gaspi_read (staging_segment, 0, target, seg, base, span,
                               main_queue, GASPI_BLOCK),
                   "gaspi_read");
      if (const int s = complete (target); s != 0)
        return s;
      for (std::size_t k = 0; k < roffs.size (); ++k)
        std::memcpy (lbase + loffs[k], staging + (roffs[k] - *lo), elem);
      return 0;
    }

  const std::size_t per_chunk = std::max<std::size_t> (staging_size / elem, 1);
  /* Largest list transfer, at most the queue's depth.  */
  static const std::size_t list_max = [] {
    gaspi_number_t m = 0;
    CAF_GASPI_CHECK (gaspi_rw_list_elem_max (&m));
    gaspi_number_t q = 0;
    CAF_GASPI_CHECK (gaspi_queue_size_max (&q));
    return static_cast<std::size_t> (
        std::max<gaspi_number_t> (1, std::min (m, q / 2)));
  }();
  struct run
  {
    gaspi_offset_t local;  /* In the staging segment.  */
    gaspi_offset_t remote; /* In SEG on TARGET.  */
    std::size_t bytes;
  };
  std::vector<run> runs;
  std::vector<gaspi_segment_id_t> lsegs;
  std::vector<gaspi_segment_id_t> rsegs;
  std::vector<gaspi_offset_t> list_loffs;
  std::vector<gaspi_offset_t> list_roffs;
  std::vector<gaspi_size_t> sizes;
  if (elem > staging_size)
    fatal ("strided access: element of %zu bytes larger than the staging "
           "buffer",
           elem);
  for (std::size_t first = 0; first < roffs.size (); first += per_chunk)
    {
      const std::size_t last = std::min (roffs.size (), first + per_chunk);
      if (put != 0)
        for (std::size_t k = first; k < last; ++k)
          std::memcpy (staging + ((k - first) * elem), lbase + loffs[k], elem);
      /* One list element per run of elements adjacent on the remote
         side, posted as list transfers.  */
      runs.clear ();
      for (std::size_t k = first; k < last;)
        {
          std::size_t j = k + 1;
          while (j < last
                 && roffs[j]
                        == roffs[j - 1] + static_cast<std::ptrdiff_t> (elem))
            ++j;
          runs.push_back (
              { (k - first) * elem,
                base + static_cast<gaspi_offset_t> (roffs[k] - *lo),
                (j - k) * elem });
          k = j;
        }
      for (std::size_t r = 0; r < runs.size (); r += list_max)
        {
          const std::size_t m = std::min (list_max, runs.size () - r);
          lsegs.assign (m, staging_segment);
          rsegs.assign (m, seg);
          list_loffs.resize (m);
          list_roffs.resize (m);
          sizes.resize (m);
          for (std::size_t i = 0; i < m; ++i)
            {
              list_loffs[i] = runs[r + i].local;
              list_roffs[i] = runs[r + i].remote;
              sizes[i] = runs[r + i].bytes;
            }
          const auto num = static_cast<gaspi_number_t> (m);
          if (put != 0)
            check_gaspi (
                gaspi_write_list (num, lsegs.data (), list_loffs.data (),
                                  target, rsegs.data (), list_roffs.data (),
                                  sizes.data (), main_queue, GASPI_BLOCK),
                "gaspi_write_list");
          else
            check_gaspi (
                gaspi_read_list (num, lsegs.data (), list_loffs.data (),
                                 target, rsegs.data (), list_roffs.data (),
                                 sizes.data (), main_queue, GASPI_BLOCK),
                "gaspi_read_list");
          if (const int s = drain_if_full (target); s != 0)
            return s;
        }
      if (const int s = complete (target); s != 0)
        return s;
      if (put == 0)
        for (std::size_t k = first; k < last; ++k)
          std::memcpy (lbase + loffs[k], staging + ((k - first) * elem), elem);
    }
  return 0;
}

/* Atomics on 64-bit words, events, notify and locks.  */

namespace
{

/* Lock outcomes besides 0 and the image states (libcaf's
   CAF_STAT_UNLOCKED is 0, the value of success).  */
constexpr int lock_held_by_me = 2001;
constexpr int lock_not_locked = 2002;
constexpr int lock_held_by_other = 2003;

enum atomic_op
{
  op_add = 0,
  op_and,
  op_or,
  op_xor,
  op_define,
  op_ref,
  op_cas
};

/* (segment, offset) of the 64-bit word at ADDR on RANK.  */
[[nodiscard]] bool
word (gaspi_rank_t rank, std::intptr_t addr, gaspi_segment_id_t *seg,
      gaspi_offset_t *off)
{
  return translate (rank, static_cast<std::uintptr_t> (addr),
                    sizeof (gaspi_atomic_value_t), seg, off)
         && *off % sizeof (gaspi_atomic_value_t) == 0;
}

[[nodiscard]] gaspi_atomic_value_t
fetch_add (gaspi_segment_id_t seg, gaspi_offset_t off, gaspi_rank_t rank,
           gaspi_atomic_value_t add)
{
  gaspi_atomic_value_t old = 0;
  CAF_GASPI_CHECK (
      gaspi_atomic_fetch_add (seg, off, rank, add, &old, GASPI_BLOCK));
  return old;
}

[[nodiscard]] gaspi_atomic_value_t
compare_swap (gaspi_segment_id_t seg, gaspi_offset_t off, gaspi_rank_t rank,
              gaspi_atomic_value_t expect, gaspi_atomic_value_t desired)
{
  gaspi_atomic_value_t old = 0;
  CAF_GASPI_CHECK (gaspi_atomic_compare_swap (seg, off, rank, expect, desired,
                                              &old, GASPI_BLOCK));
  return old;
}

} // namespace

/* Atomic OP on the word at REMOTE of initial-team image IMAGE: VALUE is
   the operand (the new value for CAS), COMPARE the value CAS compares
   with.  *OLD receives the previous value.  Returns as
   prif_gaspi_transfer.  */
extern "C" int
prif_gaspi_atomic (int op, int image, std::intptr_t remote, std::int64_t value,
                   std::int64_t compare, std::int64_t *old)
{
  const auto rank = static_cast<gaspi_rank_t> (image - 1);
  gaspi_segment_id_t seg = 0;
  gaspi_offset_t off = 0;
  if (!word (rank, remote, &seg, &off))
    return -1;
  if (image_state (rank) == CAF_STAT_FAILED_IMAGE)
    return CAF_STAT_FAILED_IMAGE;
  /* Atomics are image-ordered with earlier puts.  */
  std::atomic_thread_fence (std::memory_order_seq_cst);
  wait_all_queues ();
  const auto v = static_cast<gaspi_atomic_value_t> (value);
  gaspi_atomic_value_t prev = 0;
  switch (op)
    {
    case op_add:
      prev = fetch_add (seg, off, rank, v);
      break;
    case op_ref:
      prev = fetch_add (seg, off, rank, 0);
      break;
    case op_cas:
      prev = compare_swap (seg, off, rank,
                           static_cast<gaspi_atomic_value_t> (compare), v);
      break;
    default:
      {
        gaspi_atomic_value_t cur = fetch_add (seg, off, rank, 0);
        for (;;)
          {
            gaspi_atomic_value_t next = v;
            if (op == op_and)
              next = cur & v;
            else if (op == op_or)
              next = cur | v;
            else if (op == op_xor)
              next = cur ^ v;
            const gaspi_atomic_value_t got
                = compare_swap (seg, off, rank, cur, next);
            if (got == cur)
              break;
            cur = got;
          }
        prev = cur;
      }
      break;
    }
  *old = static_cast<std::int64_t> (prev);
  return 0;
}

/* Wait until the counter at LOCAL on this image reaches COUNT, then
   subtract COUNT (EVENT WAIT, NOTIFY WAIT).  */
extern "C" int
prif_gaspi_counter_wait (void *local, std::int64_t count)
{
  gaspi_segment_id_t seg = 0;
  gaspi_offset_t off = 0;
  if (!word (state.rank, reinterpret_cast<std::intptr_t> (local), &seg, &off))
    return -1;
  const auto need = static_cast<gaspi_atomic_value_t> (count > 0 ? count : 1);
  for (unsigned attempt = 0;; ++attempt)
    {
      if (fetch_add (seg, off, state.rank, 0) >= need)
        {
          /* Only this image waits on its own counter, so it cannot drop
             below NEED meanwhile.  */
          (void)fetch_add (seg, off, state.rank, ~need + 1);
          break;
        }
      backoff (attempt, 16, 256);
    }
  std::atomic_thread_fence (std::memory_order_seq_cst);
  return 0;
}

/* LOCK (TRY: with ACQUIRED_LOCK=) of the lock word at REMOTE on IMAGE.
   *ACQUIRED is set when TRY.  Returns 0, -1, a libcaf STAT value for a
   stopped or failed image, or lock_held_by_me.  */
extern "C" int
prif_gaspi_lock (int image, std::intptr_t remote, int try_only, int *acquired)
{
  const auto rank = static_cast<gaspi_rank_t> (image - 1);
  gaspi_segment_id_t seg = 0;
  gaspi_offset_t off = 0;
  if (!word (rank, remote, &seg, &off))
    return -1;
  const auto me = static_cast<gaspi_atomic_value_t> (initial_image_index ());
  for (unsigned attempt = 0;; ++attempt)
    {
      if (const int s = image_state (rank); s != 0)
        return s;
      const gaspi_atomic_value_t old = compare_swap (seg, off, rank, 0, me);
      if (old == 0)
        {
          *acquired = 1;
          break;
        }
      if (old == me)
        return lock_held_by_me;
      if (try_only != 0)
        {
          *acquired = 0;
          break;
        }
      backoff (attempt, 16, 256);
    }
  std::atomic_thread_fence (std::memory_order_seq_cst);
  return 0;
}

/* UNLOCK.  Returns 0, -1, a libcaf STAT value for a stopped or failed
   image, lock_not_locked or lock_held_by_other.  */
extern "C" int
prif_gaspi_unlock (int image, std::intptr_t remote)
{
  const auto rank = static_cast<gaspi_rank_t> (image - 1);
  gaspi_segment_id_t seg = 0;
  gaspi_offset_t off = 0;
  if (!word (rank, remote, &seg, &off))
    return -1;
  if (const int s = image_state (rank); s != 0)
    return s;
  std::atomic_thread_fence (std::memory_order_seq_cst);
  wait_all_queues ();
  const auto me = static_cast<gaspi_atomic_value_t> (initial_image_index ());
  const gaspi_atomic_value_t old = compare_swap (seg, off, rank, me, 0);
  if (old == me)
    return 0;
  return old == 0 ? lock_not_locked : lock_held_by_other;
}

/* Teams.  */

/* Initial-team image index of image INDEX of a team: TEAM (a
   caf_team_t), else the team numbered NUMBER if HAS_NUMBER (the initial
   team or a sibling), else the current team.  0 if there is no such
   image.  */
extern "C" int
prif_gaspi_initial_index (void *team, int has_number, int number, int index)
{
  const struct team *t = nullptr;
  if (team != nullptr)
    t = static_cast<const struct team *> (team);
  else if (has_number != 0)
    t = select_team (nullptr, &number);
  else
    t = current_team;
  gaspi_rank_t rank = 0;
  if (t == nullptr || !team_rank (*t, index, &rank))
    return 0;
  return static_cast<int> (rank) + 1;
}

/* Number of images of the team numbered NUMBER (the initial team or a
   sibling of the current team), or -1 if there is none.  */
extern "C" int
prif_gaspi_team_size (int number)
{
  const struct team *t = select_team (nullptr, &number);
  return t != nullptr ? t->size () : -1;
}

/* CO_REDUCE.  */

using prif_op_wrapper = void (*) (void *arg1, void *arg2_and_out,
                                  std::size_t count, void *cdata);

/* Reduce the COUNT contiguous ELEM-byte elements at DATA over the
   current team with the PRIF operation wrapper OP, which the reduction
   tree calls once per chunk of elements.  Returns 1 if this image must
   take the result (RESULT_IMAGE is 0 or this image), 0 if not or on an
   error, which is reported through STAT and ERRMSG as for any
   collective.  */
extern "C" int
prif_gaspi_co_reduce_buffer (void *data, std::size_t count, std::size_t elem,
                             prif_op_wrapper op, void *cdata, int result_image,
                             int *stat, char *errmsg, std::size_t errmsg_len)
{
  if (result_image < 0 || result_image > current_team->size ())
    {
      report_error (1, "CO_REDUCE: invalid RESULT_IMAGE", stat, errmsg,
                    errmsg_len);
      return 0;
    }
  const combiner combine
      = [op, cdata] (char *dst, const char *src, std::size_t m) {
          /* The result goes to ARG2_AND_OUT; ARG1 is only read.  */
          op (const_cast<char *> (src), dst, m, cdata);
        };
  const int st
      = allreduce_current (static_cast<char *> (data), count, elem, combine);
  if (st != 0)
    {
      report_error (st, "collective subroutine: failed image in the team",
                    stat, errmsg, errmsg_len);
      return 0;
    }
  set_success (stat, errmsg, errmsg_len);
  return result_image == 0 || result_image == current_team->index + 1 ? 1 : 0;
}
