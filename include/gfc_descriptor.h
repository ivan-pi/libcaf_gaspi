/* Minimal subset of GCC's internal libgfortran.h needed by libcaf.h.
   Copyright (C) 2002-2026 Free Software Foundation, Inc.

This file is part of libcaf_gaspi, a GASPI implementation of the GNU
Fortran coarray runtime library.  The declarations below are taken
from libgfortran/libgfortran.h of GCC 16 and must be kept in sync with
it.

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

#ifndef GFC_DESCRIPTOR_H
#define GFC_DESCRIPTOR_H

#include <stddef.h>
#include <stdint.h>
#ifndef __cplusplus
#include <stdbool.h>
#endif

typedef ptrdiff_t index_type;

/* Basic types, keep in sync with gcc/fortran/libgfortran.h.  */
typedef enum
{
  BT_UNKNOWN = 0,
  BT_INTEGER,
  BT_LOGICAL,
  BT_REAL,
  BT_COMPLEX,
  BT_DERIVED,
  BT_CHARACTER,
  BT_CLASS,
  BT_PROCEDURE,
  BT_HOLLERITH,
  BT_VOID,
  BT_ASSUMED,
  BT_UNION,
  BT_BOZ,
  BT_UNSIGNED
} bt;

typedef struct descriptor_dimension
{
  index_type _stride;
  index_type lower_bound;
  index_type _ubound;
} descriptor_dimension;

typedef struct dtype_type
{
  size_t elem_len;
  int version;
  signed char rank;
  signed char type;
  signed short attribute;
} dtype_type;

/* The flexible array member is a GNU extension in C++.  */
#define GFC_ARRAY_DESCRIPTOR(type)                                            \
  struct                                                                      \
  {                                                                           \
    type *base_addr;                                                          \
    size_t offset;                                                            \
    dtype_type dtype;                                                         \
    index_type span;                                                          \
    descriptor_dimension dim[];                                               \
  }

typedef GFC_ARRAY_DESCRIPTOR (void) gfc_array_void;

#define GFC_MAX_DIMENSIONS 15

/* Descriptor with room for any rank.  */
#define GFC_FULL_ARRAY_DESCRIPTOR(r, type)                                    \
  struct                                                                      \
  {                                                                           \
    type *base_addr;                                                          \
    size_t offset;                                                            \
    dtype_type dtype;                                                         \
    index_type span;                                                          \
    descriptor_dimension dim[r];                                              \
  }

#define GFC_DESCRIPTOR_RANK(desc) ((desc)->dtype.rank)
#define GFC_DESCRIPTOR_TYPE(desc) ((desc)->dtype.type)
#define GFC_DESCRIPTOR_SIZE(desc) ((desc)->dtype.elem_len)
#define GFC_DESCRIPTOR_DATA(desc) ((desc)->base_addr)
#define GFC_DESCRIPTOR_SPAN(desc) ((desc)->span)
#define GFC_DESCRIPTOR_LBOUND(desc, i) ((desc)->dim[i].lower_bound)
#define GFC_DESCRIPTOR_UBOUND(desc, i) ((desc)->dim[i]._ubound)
#define GFC_DESCRIPTOR_EXTENT(desc, i)                                        \
  ((desc)->dim[i]._ubound + 1 - (desc)->dim[i].lower_bound)
#define GFC_DESCRIPTOR_STRIDE(desc, i) ((desc)->dim[i]._stride)

#endif /* GFC_DESCRIPTOR_H */
