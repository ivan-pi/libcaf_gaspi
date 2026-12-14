/* Collectives on assumed-rank TYPE(*) arguments: read the Fortran
   compiler's C descriptor (CFI_cdesc_t) and call the runtime.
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

/* The layout of CFI_cdesc_t and the CFI_type_* codes differ between
   Fortran compilers, so this file is compiled against the
   ISO_Fortran_binding.h of the compiler that builds the prif module,
   and it is the only place that reads a CFI_cdesc_t.  Only the TYPE(*)
   collective arguments need it: Fortran cannot tell the type of such
   an argument, the descriptor can.

   Until the runtime has a compiler-neutral core (plan, P0), the
   descriptor is translated into a gfortran descriptor for the
   collectives of libcaf_gaspi.  */

#include <ISO_Fortran_binding.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "gfc_descriptor.h"

#ifndef CFI_MAX_RANK
#define CFI_MAX_RANK 15
#endif

typedef GFC_FULL_ARRAY_DESCRIPTOR (GFC_MAX_DIMENSIONS, void) gfc_full_t;

/* libcaf.h entry points (in the same library).  */
void _gfortran_caf_co_broadcast (void *, int, int *, char *, size_t);
void _gfortran_caf_co_sum (void *, int, int *, char *, size_t);
void _gfortran_caf_co_min (void *, int, int *, char *, int, size_t);
void _gfortran_caf_co_max (void *, int, int *, char *, int, size_t);

/* The gfortran type code for a CFI type, or BT_UNKNOWN.  Several
   CFI_type_* macros may share a value, hence no switch.  */
static int
gfc_type (CFI_type_t t)
{
  if (t == CFI_type_signed_char || t == CFI_type_short || t == CFI_type_int
      || t == CFI_type_long || t == CFI_type_long_long || t == CFI_type_size_t
      || t == CFI_type_int8_t || t == CFI_type_int16_t || t == CFI_type_int32_t
      || t == CFI_type_int64_t || t == CFI_type_int_least8_t
      || t == CFI_type_int_least16_t || t == CFI_type_int_least32_t
      || t == CFI_type_int_least64_t || t == CFI_type_int_fast8_t
      || t == CFI_type_int_fast16_t || t == CFI_type_int_fast32_t
      || t == CFI_type_int_fast64_t || t == CFI_type_intmax_t
      || t == CFI_type_intptr_t || t == CFI_type_ptrdiff_t)
    return BT_INTEGER;
  if (t == CFI_type_float || t == CFI_type_double || t == CFI_type_long_double)
    return BT_REAL;
  if (t == CFI_type_float_Complex || t == CFI_type_double_Complex
      || t == CFI_type_long_double_Complex)
    return BT_COMPLEX;
  if (t == CFI_type_Bool)
    return BT_LOGICAL;
  if (t == CFI_type_char)
    return BT_CHARACTER;
  return BT_UNKNOWN;
}

/* Describe the array of A in D, as type BT.  */
static void
to_gfc (const CFI_cdesc_t *a, int bt, gfc_full_t *d)
{
  memset (d, 0, sizeof *d);
  d->base_addr = a->base_addr;
  d->dtype.elem_len = (size_t)a->elem_len; /* int64_t in LFortran */
  d->dtype.rank = (signed char)a->rank;
  d->dtype.type = (signed char)bt;
  /* Strides in elements when the byte strides allow it, otherwise in
     bytes with a span of 1.  */
  index_type span = (index_type)a->elem_len;
  for (int i = 0; i < a->rank; ++i)
    if (span == 0 || a->dim[i].sm % span != 0)
      span = 1;
  d->span = span;
  index_type offset = 0;
  for (int i = 0; i < a->rank; ++i)
    {
      const index_type stride = a->dim[i].sm / span;
      d->dim[i]._stride = stride;
      d->dim[i].lower_bound = 1;
      d->dim[i]._ubound = a->dim[i].extent;
      offset -= stride;
    }
  d->offset = (size_t)offset;
}

void
prif_gaspi_co_broadcast (CFI_cdesc_t *a, int source_image, int *stat,
                         char *errmsg, size_t errmsg_len)
{
  int bt = gfc_type (a->type);
  /* Broadcast copies bytes, whatever the type.  */
  if (bt == BT_UNKNOWN)
    bt = BT_DERIVED;
  gfc_full_t d;
  to_gfc (a, bt, &d);
  _gfortran_caf_co_broadcast (&d, source_image, stat, errmsg, errmsg_len);
}

void
prif_gaspi_co_broadcast_bytes (void *p, size_t n, int source_image, int *stat,
                               char *errmsg, size_t errmsg_len)
{
  gfc_full_t d;
  memset (&d, 0, sizeof d);
  d.base_addr = p;
  d.dtype.elem_len = 1;
  d.dtype.rank = 1;
  d.dtype.type = BT_INTEGER;
  d.span = 1;
  d.dim[0]._stride = 1;
  d.dim[0].lower_bound = 1;
  d.dim[0]._ubound = (index_type)n;
  d.offset = (size_t)-1;
  _gfortran_caf_co_broadcast (&d, source_image, stat, errmsg, errmsg_len);
}

/* OP: 0 sum, 1 min, 2 max.  Returns nonzero if the type of A is not
   supported.  */
int
prif_gaspi_co_op (int op, CFI_cdesc_t *a, int result_image, int *stat,
                  char *errmsg, size_t errmsg_len)
{
  const int bt = gfc_type (a->type);
  if (bt != BT_INTEGER && bt != BT_REAL && !(bt == BT_COMPLEX && op == 0)
      && !(bt == BT_CHARACTER && op != 0))
    return 1;
  gfc_full_t d;
  to_gfc (a, bt, &d);
  const int a_len = bt == BT_CHARACTER ? (int)a->elem_len : 0;
  switch (op)
    {
    case 0:
      _gfortran_caf_co_sum (&d, result_image, stat, errmsg, errmsg_len);
      break;
    case 1:
      _gfortran_caf_co_min (&d, result_image, stat, errmsg, a_len, errmsg_len);
      break;
    default:
      _gfortran_caf_co_max (&d, result_image, stat, errmsg, a_len, errmsg_len);
      break;
    }
  return 0;
}

/* CO_REDUCE: the elements are gathered into a contiguous buffer (when
   A is not contiguous already), reduced by the runtime's reduction
   tree, which calls the PRIF operation wrapper once per chunk, and
   copied back on the images that take the result.  */

typedef void (*prif_op_wrapper) (void *arg1, void *arg2_and_out, size_t count,
                                 void *cdata);

int prif_gaspi_co_reduce_buffer (void *data, size_t count, size_t elem,
                                 prif_op_wrapper op, void *cdata,
                                 int result_image, int *stat, char *errmsg,
                                 size_t errmsg_len);

/* Copy the elements of A, in array element order, to BUF (TO_BUF) or
   from BUF back to A.  */
static void
copy_elements (const CFI_cdesc_t *a, char *buf, int to_buf)
{
  const size_t elem = (size_t)a->elem_len;
  ptrdiff_t idx[CFI_MAX_RANK] = { 0 };
  size_t n = 1;
  for (int i = 0; i < a->rank; ++i)
    n *= (size_t)a->dim[i].extent;
  for (size_t k = 0; k < n; ++k)
    {
      ptrdiff_t off = 0;
      for (int i = 0; i < a->rank; ++i)
        off += idx[i] * (ptrdiff_t)a->dim[i].sm;
      char *p = (char *)a->base_addr + off;
      if (to_buf)
        memcpy (buf + (k * elem), p, elem);
      else
        memcpy (p, buf + (k * elem), elem);
      for (int i = 0; i < a->rank; ++i)
        {
          if (++idx[i] < (ptrdiff_t)a->dim[i].extent)
            break;
          idx[i] = 0;
        }
    }
}

void
prif_gaspi_co_reduce (CFI_cdesc_t *a, prif_op_wrapper op, void *cdata,
                      int result_image, int *stat, char *errmsg,
                      size_t errmsg_len)
{
  const size_t elem = (size_t)a->elem_len;
  size_t n = 1;
  int contiguous = 1;
  for (int i = 0; i < a->rank; ++i)
    {
      if ((size_t)a->dim[i].sm != n * elem)
        contiguous = 0;
      n *= (size_t)a->dim[i].extent;
    }
  if (contiguous || n == 0)
    {
      (void)prif_gaspi_co_reduce_buffer (a->base_addr, n, elem, op, cdata,
                                         result_image, stat, errmsg,
                                         errmsg_len);
      return;
    }
  char *buf = malloc (n * elem);
  if (buf == NULL)
    abort ();
  copy_elements (a, buf, 1);
  if (prif_gaspi_co_reduce_buffer (buf, n, elem, op, cdata, result_image, stat,
                                   errmsg, errmsg_len))
    copy_elements (a, buf, 0);
  free (buf);
}

void
prif_gaspi_co_reduce_bytes (void *p, size_t elem, size_t count,
                            prif_op_wrapper op, void *cdata, int result_image,
                            int *stat, char *errmsg, size_t errmsg_len)
{
  (void)prif_gaspi_co_reduce_buffer (p, count, elem, op, cdata, result_image,
                                     stat, errmsg, errmsg_len);
}
