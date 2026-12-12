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
#include <string.h>

#include "gfc_descriptor.h"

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
      || t == CFI_type_long || t == CFI_type_long_long
      || t == CFI_type_size_t || t == CFI_type_int8_t
      || t == CFI_type_int16_t || t == CFI_type_int32_t
      || t == CFI_type_int64_t || t == CFI_type_int_least8_t
      || t == CFI_type_int_least16_t || t == CFI_type_int_least32_t
      || t == CFI_type_int_least64_t || t == CFI_type_int_fast8_t
      || t == CFI_type_int_fast16_t || t == CFI_type_int_fast32_t
      || t == CFI_type_int_fast64_t || t == CFI_type_intmax_t
      || t == CFI_type_intptr_t || t == CFI_type_ptrdiff_t)
    return BT_INTEGER;
  if (t == CFI_type_float || t == CFI_type_double
      || t == CFI_type_long_double)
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
  d->dtype.elem_len = a->elem_len;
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
prif_gaspi_co_broadcast_bytes (void *p, size_t n, int source_image,
                               int *stat, char *errmsg, size_t errmsg_len)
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
  if (bt != BT_INTEGER && bt != BT_REAL
      && !(bt == BT_COMPLEX && op == 0) && !(bt == BT_CHARACTER && op != 0))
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
      _gfortran_caf_co_min (&d, result_image, stat, errmsg, a_len,
                            errmsg_len);
      break;
    default:
      _gfortran_caf_co_max (&d, result_image, stat, errmsg, a_len,
                            errmsg_len);
      break;
    }
  return 0;
}

/* CO_REDUCE.  The runtime's reduction combines elements of a character
   type with a user operation of the form
     op (result, len, x, y, len_x, len_y)
   with RESULT == X, so a character descriptor carries elements of any
   size.  The trampoline calls the PRIF operation wrapper on one pair,
   keeping the result in X (ARG2_AND_OUT).  */

typedef void (*prif_op_wrapper) (void *arg1, void *arg2_and_out,
                                 size_t count, void *cdata);

void _gfortran_caf_co_reduce (void *, void *(*) (void *, void *), int, int,
                              int *, char *, int, size_t);

static _Thread_local prif_op_wrapper current_op;
static _Thread_local void *current_cdata;

static void
reduce_trampoline (char *result, size_t len, char *x, const char *y,
                   size_t len_x, size_t len_y)
{
  (void)result;
  (void)len;
  (void)len_x;
  (void)len_y;
  current_op ((void *)y, x, 1, current_cdata);
}

static void
co_reduce (gfc_full_t *d, prif_op_wrapper op, void *cdata, int result_image,
           int *stat, char *errmsg, size_t errmsg_len)
{
  current_op = op;
  current_cdata = cdata;
  _gfortran_caf_co_reduce (
      d, (void *(*) (void *, void *))(void (*) (void))reduce_trampoline, 0,
      result_image, stat, errmsg, (int)d->dtype.elem_len, errmsg_len);
  current_op = NULL;
  current_cdata = NULL;
}

void
prif_gaspi_co_reduce (CFI_cdesc_t *a, prif_op_wrapper op, void *cdata,
                      int result_image, int *stat, char *errmsg,
                      size_t errmsg_len)
{
  gfc_full_t d;
  to_gfc (a, BT_CHARACTER, &d);
  co_reduce (&d, op, cdata, result_image, stat, errmsg, errmsg_len);
}

void
prif_gaspi_co_reduce_bytes (void *p, size_t elem, size_t count,
                            prif_op_wrapper op, void *cdata,
                            int result_image, int *stat, char *errmsg,
                            size_t errmsg_len)
{
  gfc_full_t d;
  memset (&d, 0, sizeof d);
  d.base_addr = p;
  d.dtype.elem_len = elem;
  d.dtype.rank = 1;
  d.dtype.type = BT_CHARACTER;
  d.span = (index_type)elem;
  d.dim[0]._stride = 1;
  d.dim[0].lower_bound = 1;
  d.dim[0]._ubound = (index_type)count;
  d.offset = (size_t)-1;
  co_reduce (&d, op, cdata, result_image, stat, errmsg, errmsg_len);
}
