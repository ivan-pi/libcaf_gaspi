/* Atomic subroutines.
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

/* Atomic subroutines.  Fortran's atomic_int_kind and atomic_logical_kind
   are 4 bytes, while GASPI atomics work on aligned 64-bit words.  An
   atomic variable is therefore one 32-bit lane of the word containing
   it, updated with compare-and-swap loops on the whole word so that the
   other lane is never disturbed.  */

#include "caf_gaspi.h"

#include <atomic>
#include <cstring>
#include <utility>

namespace caf_gaspi
{

namespace
{

struct lane
{
  gaspi_rank_t rank;
  gaspi_offset_t word; /* Offset of the containing 64-bit word.  */
  unsigned shift;      /* Bit position of the lane in the word.  */
};

[[nodiscard]] lane
locate (caf_token_t token, size_t offset, int image_index, int kind)
{
  if (kind != 4)
    fatal ("atomic operation on kind %d is not supported", kind);
  const token_data *t = to_token (token);
  if (t == nullptr || !t->in_heap)
    fatal ("atomic variable outside the symmetric heap");
  const gaspi_rank_t rank = [&] {
    gaspi_rank_t r = state.rank;
    if (image_index != 0 && !team_rank (*current_team, image_index, &r))
      fatal ("atomic operation: invalid image index %d", image_index);
    return r;
  }();
  const gaspi_offset_t byte = t->offset + offset;
  if (byte % 4 != 0)
    fatal ("misaligned atomic variable");
  const gaspi_offset_t word = byte & ~gaspi_offset_t{ 7 };
  /* Little endian: the lane at the lower address is the low half.  */
  const lane l{ .rank = rank,
                .word = word,
                .shift = static_cast<unsigned> (byte - word) * 8 };
  return l;
}

[[nodiscard]] gaspi_atomic_value_t
read_word (const lane &l)
{
  gaspi_atomic_value_t old = 0;
  CAF_GASPI_CHECK (gaspi_atomic_fetch_add (heap_segment, l.word, l.rank, 0,
                                           &old, GASPI_BLOCK));
  return old;
}

[[nodiscard]] std::uint32_t
get_lane (const lane &l, gaspi_atomic_value_t word)
{
  return static_cast<std::uint32_t> (word >> l.shift);
}

[[nodiscard]] gaspi_atomic_value_t
set_lane (const lane &l, gaspi_atomic_value_t word, std::uint32_t v)
{
  const gaspi_atomic_value_t mask = gaspi_atomic_value_t{ 0xffffffffU }
                                    << l.shift;
  return (word & ~mask) | (gaspi_atomic_value_t{ v } << l.shift);
}

/* Replace the lane by F(old lane) atomically; return the old lane.  */
template <typename F>
[[nodiscard]] std::uint32_t
update (const lane &l, F f)
{
  gaspi_atomic_value_t word = read_word (l);
  for (;;)
    {
      const std::uint32_t old = get_lane (l, word);
      const gaspi_atomic_value_t desired = set_lane (l, word, f (old));
      gaspi_atomic_value_t seen = 0;
      CAF_GASPI_CHECK (gaspi_atomic_compare_swap (
          heap_segment, l.word, l.rank, word, desired, &seen, GASPI_BLOCK));
      if (seen == word)
        return old;
      word = seen;
    }
}

[[nodiscard]] std::uint32_t
load32 (const void *p)
{
  std::uint32_t v = 0;
  std::memcpy (&v, p, sizeof v);
  return v;
}

void
store32 (void *p, std::uint32_t v)
{
  std::memcpy (p, &v, sizeof v);
}

} // namespace

} // namespace caf_gaspi

using namespace caf_gaspi;

extern "C" void
_gfortran_caf_atomic_define (caf_token_t token, size_t offset, int image_index,
                             void *value, int *stat, int /*type*/, int kind)
{
  const lane l = locate (token, offset, image_index, kind);
  const std::uint32_t v = load32 (value);
  std::atomic_thread_fence (std::memory_order_seq_cst);
  (void)update (l, [v] (std::uint32_t) { return v; });
  set_success (stat, nullptr, 0);
}

extern "C" void
_gfortran_caf_atomic_ref (caf_token_t token, size_t offset, int image_index,
                          void *value, int *stat, int /*type*/, int kind)
{
  const lane l = locate (token, offset, image_index, kind);
  store32 (value, get_lane (l, read_word (l)));
  std::atomic_thread_fence (std::memory_order_seq_cst);
  set_success (stat, nullptr, 0);
}

extern "C" void
_gfortran_caf_atomic_cas (caf_token_t token, size_t offset, int image_index,
                          void *old, void *compare, void *new_val, int *stat,
                          int /*type*/, int kind)
{
  const lane l = locate (token, offset, image_index, kind);
  const std::uint32_t cmp = load32 (compare);
  const std::uint32_t nv = load32 (new_val);
  const std::uint32_t prev
      = update (l, [cmp, nv] (std::uint32_t o) { return o == cmp ? nv : o; });
  store32 (old, prev);
  set_success (stat, nullptr, 0);
}

extern "C" void
_gfortran_caf_atomic_op (int op, caf_token_t token, size_t offset,
                         int image_index, void *value, void *old, int *stat,
                         int /*type*/, int kind)
{
  /* Op codes from gcc/fortran/libgfortran.h.  */
  enum : std::uint8_t
  {
    atomic_add = 1,
    atomic_and,
    atomic_or,
    atomic_xor
  };
  const lane l = locate (token, offset, image_index, kind);
  const std::uint32_t v = load32 (value);
  std::uint32_t prev = 0;
  switch (op)
    {
    case atomic_add:
      prev = update (l, [v] (std::uint32_t o) { return o + v; });
      break;
    case atomic_and:
      prev = update (l, [v] (std::uint32_t o) { return o & v; });
      break;
    case atomic_or:
      prev = update (l, [v] (std::uint32_t o) { return o | v; });
      break;
    case atomic_xor:
      prev = update (l, [v] (std::uint32_t o) { return o ^ v; });
      break;
    default:
      fatal ("unknown atomic operation %d", op);
    }
  if (old != nullptr)
    store32 (old, prev);
  set_success (stat, nullptr, 0);
}
