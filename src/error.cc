/* Error reporting and abnormal termination.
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

#include <algorithm>
#include <array>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <fcntl.h>
#include <unistd.h>

namespace caf_gaspi
{

void
fatal (const char *fmt, ...)
{
  std::va_list ap;
  va_start (ap, fmt);
  std::fprintf (stderr, "libcaf_gaspi: image %d: ", initial_image_index ());
  std::vfprintf (stderr, fmt, ap);
  std::fputc ('\n', stderr);
  va_end (ap);
  terminate_all (1);
}

void
check_gaspi (gaspi_return_t ret, const char *what)
{
  if (ret != GASPI_SUCCESS)
    fatal ("%s failed: %s (%d)", what, gaspi_error_str (ret),
           static_cast<int> (ret));
}

/* Copy MSG into the Fortran character variable ERRMSG, blank padded.  */
static void
copy_errmsg (const char *msg, char *errmsg, std::size_t errmsg_len)
{
  if (errmsg == nullptr || errmsg_len == 0)
    return;
  const std::size_t len = std::min (std::strlen (msg), errmsg_len);
  /* Fortran strings are blank padded, not null terminated.  */
  // NOLINTNEXTLINE(bugprone-not-null-terminated-result)
  std::memcpy (errmsg, msg, len);
  std::memset (errmsg + len, ' ', errmsg_len - len);
}

void
report_error (int code, const char *msg, int *stat, char *errmsg,
              std::size_t errmsg_len)
{
  if (stat == nullptr)
    fatal ("%s", msg);
  *stat = code;
  copy_errmsg (msg, errmsg, errmsg_len);
}

void
report_errorf (int code, int *stat, char *errmsg, std::size_t errmsg_len,
               const char *fmt, ...)
{
  std::array<char, 96> msg{};
  std::va_list ap;
  va_start (ap, fmt);
  (void)std::vsnprintf (msg.data (), msg.size (), fmt, ap);
  va_end (ap);
  report_error (code, msg.data (), stat, errmsg, errmsg_len);
}

void
set_success (int *stat, char * /*errmsg*/, std::size_t /*errmsg_len*/)
{
  if (stat != nullptr)
    *stat = 0;
}

void
terminate_all (int exit_code)
{
  std::fflush (stdout);
  std::fflush (stderr);
  /* Under cafrun the launcher terminates the remaining images and
     reports EXIT_CODE; the marker file tells it that this is an error
     termination, which the exit status alone cannot (ERROR STOP 0, or
     codes from 128 that look like a signal).  Otherwise (e.g. gaspi_run)
     bring the images down ourselves so that no image hangs in a
     barrier.  */
  if (const char *marker = std::getenv ("CAF_GASPI_ABORT_FILE");
      marker != nullptr && state.under_cafrun)
    {
      const int fd = open (marker, O_WRONLY | O_CREAT | O_CLOEXEC, 0600);
      if (fd >= 0)
        close (fd);
    }
  if (state.initialized && !state.finalized && !state.under_cafrun)
    for (gaspi_rank_t r = 0; r < state.nranks; ++r)
      if (r != state.rank)
        (void)gaspi_proc_kill (r, 1000);
  /* exit, not _Exit, so that libgfortran flushes its units.  */
  std::exit (exit_code);
}

} // namespace caf_gaspi
