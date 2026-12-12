/* Internal queries for the caf_gaspi_info module (not the coarray ABI).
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

#ifndef CAF_GASPI_QUERY_H
#define CAF_GASPI_QUERY_H

/* What libcaf_gaspi exports for its optional introspection library
   (info/).  Not part of the GNU Fortran coarray ABI and not a stable
   interface: the introspection library is built together with
   libcaf_gaspi.  All functions may be called only between
   _gfortran_caf_init and _gfortran_caf_finalize; they return 0 on
   success and nonzero otherwise.  */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

  /* The symmetric heap of this image, in bytes.  IN_USE counts the
     blocks allocated to coarrays (rounded up to the heap's alignment);
     HIGH_WATER is the largest IN_USE since start-up.  */
  struct caf_gaspi_heap_info
  {
    uint64_t size;
    uint64_t in_use;
    uint64_t high_water;
  };

  /* GPI-2 and its limits, as reported by GASPI on this image.  */
  struct caf_gaspi_gaspi_info
  {
    int version_major; /* GPI-2 version (gaspi_version).  */
    int version_minor;
    int version_revision;
    int network;     /* gaspi_network_t (gaspi_network_type).  */
    int rank;        /* gaspi_proc_rank, 0-based (initial team).  */
    int nranks;      /* gaspi_proc_num.  */
    int local_rank;  /* gaspi_proc_local_rank, 0-based.  */
    int local_num;   /* gaspi_proc_local_num.  */
    int numa_socket; /* gaspi_numa_socket, -1 if unavailable.  */
    int64_t segment_max;
    int64_t segment_num; /* Segments allocated (by libcaf_gaspi).  */
    int64_t queue_num;   /* Queues in use.  */
    int64_t queue_max;
    int64_t queue_size_max;
    int64_t notification_num;
    int64_t transfer_size_max;
    int64_t passive_transfer_size_max;
  };

  /* Version of libcaf_gaspi, e.g. "0.1.0".  */
  const char *caf_gaspi_query_version (void);

  int caf_gaspi_query_heap (struct caf_gaspi_heap_info *info);

  int caf_gaspi_query_gaspi (struct caf_gaspi_gaspi_info *info);

  /* Number of images of the current team and the 1-based index of this
     image in it.  */
  int caf_gaspi_query_team (int *size, int *index);

  /* The 0-based GASPI ranks of the images of the current team, in
     image index order; RANKS has room for CAPACITY entries (at least
     the team size).  */
  int caf_gaspi_query_team_ranks (int *ranks, int capacity);

#ifdef __cplusplus
}
#endif

#endif /* CAF_GASPI_QUERY_H */
