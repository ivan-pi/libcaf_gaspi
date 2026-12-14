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

#include <cmath>

#pragma GCC visibility push(default)
#include "caf_gaspi_query.h"
#pragma GCC visibility pop

using namespace caf_gaspi;

namespace
{

/* True if the runtime can be queried (between init and finalize).  */
[[nodiscard]] inline bool
running ()
{
  return state.initialized && !state.finalized && current_team != nullptr;
}

} // namespace

int
caf_gaspi_query_heap (caf_gaspi_heap_info *info)
{
  if (info == nullptr || !running ())
    return 1;
  const auto [size, in_use, high_water] = heap_stats ();
  *info = { .size = size, .in_use = in_use, .high_water = high_water };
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
  return 0;
}

int
caf_gaspi_query_team (int *ranks, int capacity, int *size)
{
  if (ranks == nullptr || size == nullptr || !running ()
      || capacity < current_team->size ())
    return 1;
  for (int *out = ranks; const gaspi_rank_t r : current_team->members)
    *out++ = static_cast<int> (r);
  *size = current_team->size ();
  return 0;
}
