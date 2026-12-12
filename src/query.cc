/* Internal queries for the caf_gaspi_info module.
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

#include <cmath>

#pragma GCC visibility push(default)
#include "caf_gaspi_query.h"
#pragma GCC visibility pop

#ifndef CAF_GASPI_VERSION
#error "CAF_GASPI_VERSION must be defined by the build"
#endif

using namespace caf_gaspi;

namespace
{

/* True if the runtime can be queried (between init and finalize).  */
[[nodiscard]] inline bool
running ()
{
  return state.initialized && !state.finalized && current_team != nullptr;
}

/* The value of a GASPI query for a gaspi_number_t / gaspi_size_t, or -1
   if it fails.  */
template <typename T, typename Query>
[[nodiscard]] std::int64_t
gaspi_value (Query query)
{
  T value{};
  return query (&value) == GASPI_SUCCESS ? static_cast<std::int64_t> (value)
                                         : -1;
}

} // namespace

const char *
caf_gaspi_query_version (void)
{
  return CAF_GASPI_VERSION;
}

int
caf_gaspi_query_heap (caf_gaspi_heap_info *info)
{
  if (info == nullptr || !running ())
    return 1;
  const auto [size, in_use, high_water] = heap_stats ();
  info->size = size;
  info->in_use = in_use;
  info->high_water = high_water;
  return 0;
}

int
caf_gaspi_query_gaspi (caf_gaspi_gaspi_info *info)
{
  if (info == nullptr || !running ())
    return 1;
  *info = {};

  /* gaspi_version encodes major + minor / 10 + revision / 100.  */
  float version = 0.0F;
  if (gaspi_version (&version) == GASPI_SUCCESS)
    {
      const auto v = static_cast<int> (std::lround (version * 100.0F));
      info->version_major = v / 100;
      info->version_minor = (v / 10) % 10;
      info->version_revision = v % 10;
    }

  gaspi_network_t network{};
  info->network = gaspi_network_type (&network) == GASPI_SUCCESS
                      ? static_cast<int> (network)
                      : -1;
  info->rank = static_cast<int> (state.rank);
  info->nranks = static_cast<int> (state.nranks);
  gaspi_rank_t local = 0;
  info->local_rank = gaspi_proc_local_rank (&local) == GASPI_SUCCESS
                         ? static_cast<int> (local)
                         : -1;
  info->local_num = gaspi_proc_local_num (&local) == GASPI_SUCCESS
                        ? static_cast<int> (local)
                        : -1;
  gaspi_uchar socket = 0;
  info->numa_socket = gaspi_numa_socket (&socket) == GASPI_SUCCESS
                          ? static_cast<int> (socket)
                          : -1;

  info->segment_max = gaspi_value<gaspi_number_t> (gaspi_segment_max);
  info->segment_num = gaspi_value<gaspi_number_t> (gaspi_segment_num);
  info->queue_num = gaspi_value<gaspi_number_t> (gaspi_queue_num);
  info->queue_max = gaspi_value<gaspi_number_t> (gaspi_queue_max);
  info->queue_size_max = gaspi_value<gaspi_number_t> (gaspi_queue_size_max);
  info->notification_num
      = gaspi_value<gaspi_number_t> (gaspi_notification_num);
  info->transfer_size_max
      = gaspi_value<gaspi_size_t> (gaspi_transfer_size_max);
  info->passive_transfer_size_max
      = gaspi_value<gaspi_size_t> (gaspi_passive_transfer_size_max);
  return 0;
}

int
caf_gaspi_query_team (int *size, int *index)
{
  if (size == nullptr || index == nullptr || !running ())
    return 1;
  *size = current_team->size ();
  *index = current_team->index + 1;
  return 0;
}

int
caf_gaspi_query_team_ranks (int *ranks, int capacity)
{
  if (ranks == nullptr || !running () || capacity < current_team->size ())
    return 1;
  for (int *out = ranks; const gaspi_rank_t r : current_team->members)
    *out++ = static_cast<int> (r);
  return 0;
}
