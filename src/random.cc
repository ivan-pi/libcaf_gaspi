/* RANDOM_INIT.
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

/* RANDOM_INIT (REPEATABLE, IMAGE_DISTINCT), F2023 16.9.164.  The seed
   is a function of:
     repeatable, distinct      fixed value and the image index
     repeatable, not distinct  fixed value
     not repeatable, distinct  fresh value on each image
     not repeatable, not dist. fresh value, the same on every image:
                               derived from a value image 1 chose at
                               start-up and the number of such calls,
                               so each call gets a new seed  */

#include "caf_gaspi.h"

#include <random>
#include <vector>

extern "C"
{
  /* Provided by libgfortran.  */
  void _gfortran_random_seed_i4 (int32_t *size, gfc_array_void *put,
                                 gfc_array_void *get);
}

namespace
{

[[nodiscard]] std::uint64_t
splitmix64 (std::uint64_t &x)
{
  std::uint64_t z = (x += 0x9e3779b97f4a7c15ULL);
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
  return z ^ (z >> 31);
}

void
put_seed (std::uint64_t base)
{
  int32_t n = 0;
  _gfortran_random_seed_i4 (&n, nullptr, nullptr);
  std::vector<int32_t> seed (static_cast<std::size_t> (n));
  for (auto &s : seed)
    s = static_cast<int32_t> (splitmix64 (base));
  GFC_FULL_ARRAY_DESCRIPTOR (1, void) d{};
  d.base_addr = seed.data ();
  d.dtype.elem_len = sizeof (int32_t);
  d.dtype.type = BT_INTEGER;
  const index_type lb = 1;
  const index_type ub = n;
  caf_gaspi::set_contiguous (reinterpret_cast<gfc_descriptor_t *> (&d), 1, &lb,
                             &ub, sizeof (int32_t));
  _gfortran_random_seed_i4 (nullptr, reinterpret_cast<gfc_array_void *> (&d),
                            nullptr);
}

} // namespace

using namespace caf_gaspi;

extern "C" void
_gfortran_caf_random_init (bool repeatable, bool image_distinct)
{
  constexpr std::uint64_t fixed = 57911963;
  const auto image = static_cast<std::uint64_t> (initial_image_index ());
  if (repeatable)
    put_seed (image_distinct ? fixed + (image << 32) : fixed);
  else if (image_distinct)
    put_seed ((std::uint64_t{ std::random_device{}() } << 32)
              ^ std::random_device{}() ^ image);
  else
    {
      static std::uint64_t calls = 0;
      put_seed (state.run_seed + (++calls * 0x9e3779b97f4a7c15ULL));
    }
}
