/* Entry points not implemented yet.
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

/* Entry points that are not implemented yet.  Each one stops the
   program with a clear message, so that any coarray program links and
   the tests show what is still missing.  Collectives are trivial on a
   single image and are handled for that case.  */

#include "caf_gaspi.h"

using namespace caf_gaspi;

extern "C" void
_gfortran_caf_failed_images (gfc_descriptor_t * /*array*/,
                             caf_team_t * /*team*/, int * /*kind*/)
{
  not_implemented ("FAILED_IMAGES");
}

extern "C" int
_gfortran_caf_image_status (int /*image*/, caf_team_t * /*team*/)
{
  not_implemented ("IMAGE_STATUS");
}

extern "C" void
_gfortran_caf_stopped_images (gfc_descriptor_t * /*array*/,
                              caf_team_t * /*team*/, int * /*kind*/)
{
  not_implemented ("STOPPED_IMAGES");
}

extern "C" void
_gfortran_caf_fail_image (void)
{
  not_implemented ("FAIL IMAGE");
}
