/* Table of compiler-generated accessor functions.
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
#include <vector>

/* For coindexed accesses the compiler generates accessor functions and
   registers them at start-up, identified by a hash.  All images run
   the same executable, so after sorting by hash the index of an
   accessor is the same on every image and can be sent to a remote
   image in a request.  */

namespace caf_gaspi
{

namespace
{

struct accessor_entry
{
  int hash;
  accessor_t fn;
};

std::vector<accessor_entry> accessors;
bool accessors_sorted = false;

} // namespace

[[nodiscard]] accessor_t
get_accessor (int index)
{
  if (index < 0 || static_cast<std::size_t> (index) >= accessors.size ())
    fatal ("invalid accessor index %d", index);
  return accessors[static_cast<std::size_t> (index)].fn;
}

} // namespace caf_gaspi

using namespace caf_gaspi;

extern "C" void
_gfortran_caf_register_accessor (const int hash, accessor_t accessor)
{
  accessors.push_back ({ hash, accessor });
  accessors_sorted = false;
}

extern "C" void
_gfortran_caf_register_accessors_finish (void)
{
  std::sort (accessors.begin (), accessors.end (),
             [] (const accessor_entry &a, const accessor_entry &b) {
               return a.hash < b.hash;
             });
  accessors_sorted = true;
}

extern "C" int
_gfortran_caf_get_remote_function_index (const int hash)
{
  if (!accessors_sorted)
    _gfortran_caf_register_accessors_finish ();
  auto it = std::lower_bound (
      accessors.begin (), accessors.end (), hash,
      [] (const accessor_entry &a, int h) { return a.hash < h; });
  if (it == accessors.end () || it->hash != hash)
    fatal ("no accessor registered for hash %d", hash);
  return static_cast<int> (it - accessors.begin ());
}
