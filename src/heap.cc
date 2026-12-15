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
#include "first_fit.h"

#include <GASPI_Ext.h>

#include <cstdint>
#include <vector>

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
first_fit blocks;

} // namespace

char *heap_base = nullptr;

namespace
{

/* Segments made by create_segment, for delete_segments.  */
std::vector<gaspi_segment_id_t> created_segments;

} // namespace

[[nodiscard]] char *
create_segment (gaspi_segment_id_t &id, std::size_t bytes,
                gaspi_alloc_t policy)
{
  CAF_GASPI_CHECK (gaspi_segment_avail_local (&id));
  if (state.adopted)
    {
      /* The program's own segments decide which IDs are free; they
         must leave the same ID free everywhere.  */
      long mine = id;
      long low = 0;
      long high = 0;
      CAF_GASPI_CHECK (gaspi_allreduce (&mine, &low, 1, GASPI_OP_MIN,
                                        GASPI_TYPE_LONG, GASPI_GROUP_ALL,
                                        GASPI_BLOCK));
      CAF_GASPI_CHECK (gaspi_allreduce (&mine, &high, 1, GASPI_OP_MAX,
                                        GASPI_TYPE_LONG, GASPI_GROUP_ALL,
                                        GASPI_BLOCK));
      if (low != high)
        fatal ("the program's GASPI segments differ between images: the "
               "lowest free segment ID is %ld on some, %ld on others",
               low, high);
    }
  CAF_GASPI_CHECK (
      gaspi_segment_create (id, bytes, GASPI_GROUP_ALL, GASPI_BLOCK, policy));
  created_segments.push_back (id);
  gaspi_pointer_t ptr = nullptr;
  CAF_GASPI_CHECK (gaspi_segment_ptr (id, &ptr));
  return static_cast<char *> (ptr);
}

void
delete_segments ()
{
  for (const gaspi_segment_id_t id : created_segments)
    CAF_GASPI_CHECK (gaspi_segment_delete (id));
  created_segments.clear ();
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
segment_fetch_add (gaspi_segment_id_t seg, gaspi_offset_t off,
                   gaspi_rank_t rank, gaspi_atomic_value_t add)
{
  return heap_atomic (rank, [&] (gaspi_atomic_value_t *old) {
    return gaspi_atomic_fetch_add (seg, off, rank, add, old, GASPI_BLOCK);
  });
}

[[nodiscard]] std::optional<gaspi_atomic_value_t>
segment_compare_swap (gaspi_segment_id_t seg, gaspi_offset_t off,
                      gaspi_rank_t rank, gaspi_atomic_value_t expect,
                      gaspi_atomic_value_t desired)
{
  return heap_atomic (rank, [&] (gaspi_atomic_value_t *old) {
    return gaspi_atomic_compare_swap (seg, off, rank, expect, desired, old,
                                      GASPI_BLOCK);
  });
}

[[nodiscard]] std::optional<gaspi_atomic_value_t>
heap_fetch_add (gaspi_offset_t off, gaspi_rank_t rank,
                gaspi_atomic_value_t add)
{
  return segment_fetch_add (heap_segment, off, rank, add);
}

[[nodiscard]] std::optional<gaspi_atomic_value_t>
heap_compare_swap (gaspi_offset_t off, gaspi_rank_t rank,
                   gaspi_atomic_value_t expect, gaspi_atomic_value_t desired)
{
  return segment_compare_swap (heap_segment, off, rank, expect, desired);
}

void
heap_init (std::size_t bytes)
{
  heap_size = align_up (bytes, heap_alignment);
  heap_base
      = create_segment (heap_segment, heap_size, GASPI_MEM_UNINITIALIZED);
  blocks.reset (heap_size);
}

void
heap_finalize ()
{
  blocks.reset (0);
  heap_base = nullptr;
}

[[nodiscard]] bool
heap_alloc (std::size_t bytes, gaspi_offset_t *offset)
{
  const auto off
      = blocks.alloc (align_up (bytes == 0 ? 1 : bytes, heap_alignment));
  if (!off)
    return false;
  *offset = *off;
  return true;
}

void
heap_free (gaspi_offset_t offset)
{
  if (!blocks.release (offset))
    fatal ("heap_free: invalid offset %lu",
           static_cast<unsigned long> (offset));
}

[[nodiscard]] std::size_t
heap_bytes ()
{
  return heap_size;
}

[[nodiscard]] heap_usage
heap_stats ()
{
  return { .size = heap_size,
           .in_use = blocks.in_use (),
           .peak = blocks.peak () };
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
