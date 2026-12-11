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

extern "C"
{
  /* Provided by libgfortran.  */
  void _gfortran_random_init (int32_t, int32_t, int32_t);
}

using namespace caf_gaspi;

namespace
{

/* Collective subroutines on one image leave A unchanged.  */
void
single_image_collective (const char *name, int *stat, char *errmsg,
                         size_t errmsg_len)
{
  if (state.nranks != 1)
    not_implemented (name);
  set_success (stat, errmsg, errmsg_len);
}

} // namespace

extern "C" void
_gfortran_caf_co_broadcast (gfc_descriptor_t * /*a*/, int /*source_image*/,
                            int *stat, char *errmsg, size_t errmsg_len)
{
  single_image_collective ("CO_BROADCAST", stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_co_sum (gfc_descriptor_t * /*a*/, int /*result_image*/,
                      int *stat, char *errmsg, size_t errmsg_len)
{
  single_image_collective ("CO_SUM", stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_co_min (gfc_descriptor_t * /*a*/, int /*result_image*/,
                      int *stat, char *errmsg, int /*a_len*/,
                      size_t errmsg_len)
{
  single_image_collective ("CO_MIN", stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_co_max (gfc_descriptor_t * /*a*/, int /*result_image*/,
                      int *stat, char *errmsg, int /*a_len*/,
                      size_t errmsg_len)
{
  single_image_collective ("CO_MAX", stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_co_reduce (gfc_descriptor_t * /*a*/,
                         void *(* /*opr*/) (void *, void *), int /*opr_flags*/,
                         int /*result_image*/, int *stat, char *errmsg,
                         int /*a_len*/, size_t errmsg_len)
{
  single_image_collective ("CO_REDUCE", stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_get_from_remote (
    caf_token_t /*token*/, const gfc_descriptor_t * /*opt_src_desc*/,
    const size_t * /*opt_src_charlen*/, const int /*image_index*/,
    const size_t /*dst_size*/, void ** /*dst_data*/,
    size_t * /*opt_dst_charlen*/, gfc_descriptor_t * /*opt_dst_desc*/,
    const bool /*may_realloc_dst*/, const int /*accessor_index*/,
    void * /*add_data*/, const size_t /*add_data_size*/, int * /*stat*/,
    caf_team_t * /*team*/, int * /*team_number*/)
{
  not_implemented ("coindexed read (caf_get_from_remote)");
}

extern "C" int32_t
_gfortran_caf_is_present_on_remote (caf_token_t /*token*/, int /*image*/,
                                    int /*index*/, void * /*add_data*/,
                                    const size_t /*add_data_size*/)
{
  not_implemented ("caf_is_present_on_remote");
}

extern "C" void
_gfortran_caf_send_to_remote (
    caf_token_t /*token*/, gfc_descriptor_t * /*opt_dst_desc*/,
    const size_t * /*opt_dst_charlen*/, const int /*image_index*/,
    const size_t /*src_size*/, const void * /*src_data*/,
    const size_t * /*opt_src_charlen*/,
    const gfc_descriptor_t * /*opt_src_desc*/, const int /*accessor_index*/,
    void * /*add_data*/, const size_t /*add_data_size*/, int * /*stat*/,
    caf_team_t * /*team*/, int * /*team_number*/)
{
  not_implemented ("coindexed write (caf_send_to_remote)");
}

extern "C" void
_gfortran_caf_transfer_between_remotes (
    caf_token_t /*dst_token*/, gfc_descriptor_t * /*opt_dst_desc*/,
    size_t * /*opt_dst_charlen*/, const int /*dst_image_index*/,
    const int /*dst_access_index*/, void * /*dst_add_data*/,
    const size_t /*dst_add_data_size*/, caf_token_t /*src_token*/,
    const gfc_descriptor_t * /*opt_src_desc*/,
    const size_t * /*opt_src_charlen*/, const int /*src_image_index*/,
    const int /*src_access_index*/, void * /*src_add_data*/,
    const size_t /*src_add_data_size*/, const size_t /*src_size*/,
    const bool /*scalar_transfer*/, int * /*dst_stat*/, int * /*src_stat*/,
    caf_team_t * /*dst_team*/, int * /*dst_team_number*/,
    caf_team_t * /*src_team*/, int * /*src_team_number*/)
{
  not_implemented ("coindexed transfer (caf_transfer_between_remotes)");
}

extern "C" void
_gfortran_caf_atomic_define (caf_token_t /*token*/, size_t /*offset*/,
                             int /*image_index*/, void * /*value*/,
                             int * /*stat*/, int /*type*/, int /*kind*/)
{
  not_implemented ("ATOMIC_DEFINE");
}

extern "C" void
_gfortran_caf_atomic_ref (caf_token_t /*token*/, size_t /*offset*/,
                          int /*image_index*/, void * /*value*/,
                          int * /*stat*/, int /*type*/, int /*kind*/)
{
  not_implemented ("ATOMIC_REF");
}

extern "C" void
_gfortran_caf_atomic_cas (caf_token_t /*token*/, size_t /*offset*/,
                          int /*image_index*/, void * /*old*/,
                          void * /*compare*/, void * /*new_val*/,
                          int * /*stat*/, int /*type*/, int /*kind*/)
{
  not_implemented ("ATOMIC_CAS");
}

extern "C" void
_gfortran_caf_atomic_op (int /*op*/, caf_token_t /*token*/, size_t /*offset*/,
                         int /*image_index*/, void * /*value*/, void * /*old*/,
                         int * /*stat*/, int /*type*/, int /*kind*/)
{
  not_implemented ("atomic operation");
}

extern "C" void
_gfortran_caf_lock (caf_token_t /*token*/, size_t /*index*/,
                    int /*image_index*/, int * /*acquired_lock*/,
                    int * /*stat*/, char * /*errmsg*/, size_t /*errmsg_len*/)
{
  not_implemented ("LOCK");
}

extern "C" void
_gfortran_caf_unlock (caf_token_t /*token*/, size_t /*index*/,
                      int /*image_index*/, int * /*stat*/, char * /*errmsg*/,
                      size_t /*errmsg_len*/)
{
  not_implemented ("UNLOCK");
}

extern "C" void
_gfortran_caf_event_post (caf_token_t /*token*/, size_t /*index*/,
                          int /*image_index*/, int * /*stat*/,
                          char * /*errmsg*/, size_t /*errmsg_len*/)
{
  not_implemented ("EVENT POST");
}

extern "C" void
_gfortran_caf_event_wait (caf_token_t /*token*/, size_t /*index*/,
                          int /*until_count*/, int * /*stat*/,
                          char * /*errmsg*/, size_t /*errmsg_len*/)
{
  not_implemented ("EVENT WAIT");
}

extern "C" void
_gfortran_caf_event_query (caf_token_t /*token*/, size_t /*index*/,
                           int /*image_index*/, int * /*count*/,
                           int * /*stat*/)
{
  not_implemented ("EVENT_QUERY");
}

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

extern "C" void
_gfortran_caf_random_init (bool repeatable, bool image_distinct)
{
  _gfortran_random_init (repeatable, image_distinct,
                         static_cast<int32_t> (state.rank) + 1);
}

extern "C" void
_gfortran_caf_form_team (int /*team_no*/, caf_team_t * /*team*/,
                         int * /*new_index*/, int * /*stat*/,
                         char * /*errmsg*/, size_t /*errmsg_len*/)
{
  not_implemented ("FORM TEAM");
}

extern "C" void
_gfortran_caf_change_team (caf_team_t /*team*/, int * /*stat*/,
                           char * /*errmsg*/, size_t /*errmsg_len*/)
{
  not_implemented ("CHANGE TEAM");
}

extern "C" void
_gfortran_caf_end_team (int * /*stat*/, char * /*errmsg*/,
                        size_t /*errmsg_len*/)
{
  not_implemented ("END TEAM");
}

extern "C" void
_gfortran_caf_sync_team (caf_team_t /*team*/, int * /*stat*/,
                         char * /*errmsg*/, size_t /*errmsg_len*/)
{
  not_implemented ("SYNC TEAM");
}

extern "C" int
_gfortran_caf_team_number (caf_team_t /*team*/)
{
  not_implemented ("TEAM_NUMBER");
}

extern "C" caf_team_t
_gfortran_caf_get_team (int32_t * /*level*/)
{
  not_implemented ("GET_TEAM");
}
