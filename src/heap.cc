/* Symmetric heap in one GASPI segment per image.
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

#include <cstdint>
#include <iterator>
#include <map>

/* Coarray allocation is collective, and every image performs the same
   sequence of allocations and deallocations.  A deterministic
   allocator therefore returns the same offset on every image, so a
   coarray is located by (heap_segment, offset) on all of them.  */

namespace caf_gaspi
{

namespace
{

constexpr std::size_t heap_alignment = 64;

std::size_t heap_size = 0;
/* Free blocks, offset -> size, coalesced.  */
std::map<gaspi_offset_t, std::size_t> free_blocks;
/* Allocated blocks, offset -> size.  */
std::map<gaspi_offset_t, std::size_t> used_blocks;

} // namespace

char *heap_base = nullptr;

[[nodiscard]] char *
create_segment (gaspi_segment_id_t id, std::size_t bytes, gaspi_alloc_t policy)
{
  CAF_GASPI_CHECK (
      gaspi_segment_create (id, bytes, GASPI_GROUP_ALL, GASPI_BLOCK, policy));
  gaspi_pointer_t ptr = nullptr;
  CAF_GASPI_CHECK (gaspi_segment_ptr (id, &ptr));
  return static_cast<char *> (ptr);
}

namespace
{

/* Run OP, a GASPI atomic on RANK, returning its previous value.  An
   image that has failed is not accessed (its memory may still be
   there, after FAIL IMAGE); one that dies meanwhile makes OP fail.  */
template <typename Op>
[[nodiscard]] std::optional<gaspi_atomic_value_t>
heap_atomic (gaspi_rank_t rank, Op op)
{
  if (rank != state.rank && image_state (rank) == CAF_STAT_FAILED_IMAGE)
    return std::nullopt;
  gaspi_atomic_value_t old = 0;
  const gaspi_return_t ret = op (&old);
  if (ret == GASPI_SUCCESS)
    return old;
  if (rank != state.rank && !check_alive (rank))
    return std::nullopt;
  fatal ("GASPI atomic operation on image %d failed: %s (%d)",
         static_cast<int> (rank) + 1, gaspi_error_str (ret),
         static_cast<int> (ret));
}

} // namespace

[[nodiscard]] std::optional<gaspi_atomic_value_t>
heap_fetch_add (gaspi_offset_t off, gaspi_rank_t rank,
                gaspi_atomic_value_t add)
{
  return heap_atomic (rank, [&] (gaspi_atomic_value_t *old) {
    return gaspi_atomic_fetch_add (heap_segment, off, rank, add, old,
                                   GASPI_BLOCK);
  });
}

[[nodiscard]] std::optional<gaspi_atomic_value_t>
heap_compare_swap (gaspi_offset_t off, gaspi_rank_t rank,
                   gaspi_atomic_value_t expect, gaspi_atomic_value_t desired)
{
  return heap_atomic (rank, [&] (gaspi_atomic_value_t *old) {
    return gaspi_atomic_compare_swap (heap_segment, off, rank, expect, desired,
                                      old, GASPI_BLOCK);
  });
}

void
heap_init (std::size_t bytes)
{
  heap_size = align_up (bytes, heap_alignment);
  heap_base
      = create_segment (heap_segment, heap_size, GASPI_MEM_UNINITIALIZED);
  free_blocks.clear ();
  used_blocks.clear ();
  free_blocks.emplace (0, heap_size);
}

void
heap_finalize ()
{
  free_blocks.clear ();
  used_blocks.clear ();
  heap_base = nullptr;
}

[[nodiscard]] bool
heap_alloc (std::size_t bytes, gaspi_offset_t *offset)
{
  const std::size_t need = align_up (bytes == 0 ? 1 : bytes, heap_alignment);
  /* First fit.  */
  for (auto it = free_blocks.begin (); it != free_blocks.end (); ++it)
    {
      if (it->second < need)
        continue;
      const gaspi_offset_t off = it->first;
      const std::size_t rest = it->second - need;
      free_blocks.erase (it);
      if (rest > 0)
        free_blocks.emplace (off + need, rest);
      used_blocks.emplace (off, need);
      *offset = off;
      return true;
    }
  return false;
}

void
heap_free (gaspi_offset_t offset)
{
  auto used = used_blocks.find (offset);
  if (used == used_blocks.end ())
    fatal ("heap_free: invalid offset %lu",
           static_cast<unsigned long> (offset));
  std::size_t size = used->second;
  gaspi_offset_t start = offset;
  used_blocks.erase (used);

  /* Coalesce with the following block.  */
  auto next = free_blocks.lower_bound (start);
  if (next != free_blocks.end () && start + size == next->first)
    {
      size += next->second;
      next = free_blocks.erase (next);
    }
  /* Coalesce with the preceding block.  */
  if (next != free_blocks.begin ())
    {
      auto prev = std::prev (next);
      if (prev->first + prev->second == start)
        {
          start = prev->first;
          size += prev->second;
          free_blocks.erase (prev);
        }
    }
  free_blocks.emplace (start, size);
}

[[nodiscard]] bool
heap_contains (const void *p, gaspi_offset_t *offset)
{
  const auto *c = static_cast<const char *> (p);
  if (heap_base == nullptr || c < heap_base || c >= heap_base + heap_size)
    return false;
  *offset = static_cast<gaspi_offset_t> (c - heap_base);
  return true;
}

} // namespace caf_gaspi
