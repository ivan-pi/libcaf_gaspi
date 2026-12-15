/* Public interface of libcaf_gaspi for GASPI programs.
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

#ifndef LIBCAF_GASPI_H
#define LIBCAF_GASPI_H

#ifdef __cplusplus
extern "C"
{
#endif

  /* Configure GASPI for the job that cafrun started: call it before
     gaspi_proc_init in a program that initialises GASPI itself and
     runs coarray code on it.  libcaf_gaspi does the same when it
     initialises GASPI.

     cafrun gives every job its own range of GPI-2 ports, so that
     several jobs can run on one host at the same time (GPI-2 listens
     on fixed ports otherwise).  This sets the ports of the GASPI
     configuration (gaspi_config_set) to that range: sn_port, and the
     first port of the TCP device.  It works with every GPI-2 device;
     the other devices ignore the TCP port.  Without cafrun it does
     nothing.

     Returns a gaspi_return_t: GASPI_SUCCESS (0), GASPI_ERR_CONFIG if
     the port range from cafrun is invalid, or the error of
     gaspi_config_get or gaspi_config_set (GASPI_ERR_INITED after
     gaspi_proc_init).

     From Fortran:

       interface
         integer(c_int) function caf_gaspi_configure() bind(c)
           import :: c_int
         end function caf_gaspi_configure
       end interface  */
  int caf_gaspi_configure (void);

#ifdef __cplusplus
}
#endif

#endif /* LIBCAF_GASPI_H */
