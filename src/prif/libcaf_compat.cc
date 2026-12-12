/* Stand-ins for the libgfortran functions that the shared runtime
   sources call, so that libprif_gaspi does not depend on libgfortran
   (its programs may be built by flang or LFortran).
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

#include <cstdint>

/* The library is built with hidden visibility, so these bind inside
   libprif_gaspi and never replace libgfortran's own functions.  The
   prif procedures flush the Fortran units themselves before they stop
   or fail the image.  These go away with the split into a
   compiler-neutral core (plan, P0).  */
extern "C" void
_gfortran_flush_i4 (std::int32_t * /*unit*/)
{
}
