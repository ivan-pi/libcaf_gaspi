/* Image control: SYNC ALL, SYNC MEMORY, SYNC IMAGES.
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

#include <atomic>

namespace caf_gaspi
{

void
wait_all_queues ()
{
  /* Only the application thread's queue: the progress thread completes
     its own queue before it replies.  */
  CAF_GASPI_CHECK (gaspi_wait (main_queue, GASPI_BLOCK));
}

void
barrier_all ()
{
  wait_all_queues ();
  CAF_GASPI_CHECK (wait_with_backoff (
      [] (gaspi_timeout_t t) { return gaspi_barrier (GASPI_GROUP_ALL, t); }));
}

} // namespace caf_gaspi

using namespace caf_gaspi;

extern "C" void
_gfortran_caf_sync_all (int *stat, char *errmsg, size_t errmsg_len)
{
  std::atomic_thread_fence (std::memory_order_seq_cst);
  barrier_all ();
  set_success (stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_sync_memory (int *stat, char *errmsg, size_t errmsg_len)
{
  wait_all_queues ();
  std::atomic_thread_fence (std::memory_order_seq_cst);
  set_success (stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_sync_images (int count, int images[], int *stat, char *errmsg,
                           size_t errmsg_len)
{
  /* With a single image, SYNC IMAGES (*) and SYNC IMAGES (1) are
     no-ops.  */
  if (state.nranks == 1)
    {
      for (int i = 0; i < count; ++i)
        if (images[i] != 1)
          {
            report_error (1, "SYNC IMAGES: invalid image index", stat, errmsg,
                          errmsg_len);
            return;
          }
      set_success (stat, errmsg, errmsg_len);
      return;
    }
  not_implemented ("SYNC IMAGES");
}
