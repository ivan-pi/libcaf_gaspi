/* Topology queries of the caf_gaspi_info module.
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

#include "caf_gaspi_query.h"

#include <unistd.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

/* Host names come from the GPI-2 machine file (GASPI_MFILE), whose line
   I names the host of GASPI rank I; cafrun and gaspi_run set it, and
   libcaf_gaspi writes one for a program started without a launcher.
   GPI-2 reads the file only on its first rank, so on other hosts it may
   be missing; then only this image's host name is known (from
   gethostname) and other images count as being on other nodes.  */

namespace
{

struct host_table
{
  std::vector<std::string> names; /* By GASPI rank; empty if unknown.  */
  std::string own;                /* This image's host name.  */
  int rank = -1;                  /* This image's GASPI rank.  */
};

[[nodiscard]] std::string
own_host_name ()
{
  std::array<char, 256> host{};
  if (gethostname (host.data (), host.size () - 1) != 0)
    return {};
  return host.data ();
}

/* The first N host names of the machine file, or nothing if it cannot
   be read or is too short.  */
[[nodiscard]] std::vector<std::string>
read_machine_file (std::size_t n)
{
  const char *const path = std::getenv ("GASPI_MFILE");
  if (path == nullptr)
    return {};
  std::ifstream in (path);
  std::vector<std::string> names;
  std::string line;
  while (names.size () < n && std::getline (in, line))
    {
      const auto end = line.find_last_not_of (" \t\r");
      if (end == std::string::npos)
        continue;
      const auto begin = line.find_first_not_of (" \t");
      names.push_back (line.substr (begin, end + 1 - begin));
    }
  if (names.size () < n)
    return {};
  return names;
}

/* The host table, read once.  Null before the runtime is up.  */
[[nodiscard]] const host_table *
hosts ()
{
  static host_table table;
  static bool ready = false;
  if (ready)
    return &table;
  caf_gaspi_gaspi_info info{};
  if (caf_gaspi_query_gaspi (&info) != 0)
    return nullptr;
  table.rank = info.rank;
  table.names = read_machine_file (static_cast<std::size_t> (info.nranks));
  table.own = table.names.empty ()
                  ? own_host_name ()
                  : table.names[static_cast<std::size_t> (table.rank)];
  ready = true;
  return &table;
}

/* GASPI ranks of the current team in image index order.  */
[[nodiscard]] std::vector<int>
team_ranks ()
{
  int size = 0;
  int index = 0;
  if (caf_gaspi_query_team (&size, &index) != 0)
    return {};
  std::vector<int> ranks (static_cast<std::size_t> (size));
  if (caf_gaspi_query_team_ranks (ranks.data (), size) != 0)
    return {};
  return ranks;
}

/* Host name of GASPI rank RANK; empty if unknown.  */
[[nodiscard]] std::string
host_of (const host_table &t, int rank)
{
  if (rank == t.rank)
    return t.own;
  if (t.names.empty ())
    return {};
  return t.names[static_cast<std::size_t> (rank)];
}

} // namespace

extern "C"
{
  /* Host name of image IMAGE of the current team, in BUF (LEN bytes, not
     NUL-terminated, blank-padded); *NAME_LEN is its length, 0 if not
     known.  Returns 0, or 1 if IMAGE is out of range or the runtime is
     not running.  */
  [[nodiscard]] int
  caf_gaspi_info_host_name (int image, char *buf, std::size_t len,
                            std::size_t *name_len)
  {
    const host_table *const t = hosts ();
    const std::vector<int> ranks = team_ranks ();
    if (t == nullptr || image < 1 || image > static_cast<int> (ranks.size ()))
      return 1;
    const std::string name
        = host_of (*t, ranks[static_cast<std::size_t> (image - 1)]);
    const std::size_t n = std::min (name.size (), len);
    name.copy (buf, n);
    std::memset (buf + n, ' ', len - n);
    *name_len = n;
    return 0;
  }

  /* The images of the current team on this image's host, in increasing
     order, into IMAGES (room for CAPACITY, at least the team size);
     *COUNT is their number.  Returns 0, or 1 on error.  */
  [[nodiscard]] int
  caf_gaspi_info_node_images (int *images, int capacity, int *count)
  {
    const host_table *const t = hosts ();
    const std::vector<int> ranks = team_ranks ();
    if (t == nullptr || ranks.empty ()
        || capacity < static_cast<int> (ranks.size ()))
      return 1;
    int n = 0;
    int image = 0;
    for (const int r : ranks)
      {
        ++image;
        if (r == t->rank || (!t->own.empty () && host_of (*t, r) == t->own))
          images[n++] = image;
      }
    *count = n;
    return 0;
  }
}
