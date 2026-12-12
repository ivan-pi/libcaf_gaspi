/* Teams.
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

/* Teams (F2023 11.7.9 FORM TEAM, 11.1.5 CHANGE TEAM, 11.7.8 SYNC TEAM).
   A team records the GASPI ranks of its images in image index order;
   team operations need no GASPI groups.  Barriers and collectives in a
   team run over a tree of its members (collectives.cc).  Coarrays
   allocated while a team is current come from the symmetric heap of
   its members only; END TEAM frees them again, which returns the heap
   of every member to the same state.  */

#include "caf_gaspi.h"

#include <algorithm>
#include <atomic>
#include <utility>

namespace caf_gaspi
{

team *current_team = nullptr;

[[nodiscard]] team &
initial_team ()
{
  static team t;
  return t;
}

void
teams_init ()
{
  team &t = initial_team ();
  t.members.resize (state.nranks);
  for (gaspi_rank_t r = 0; r < state.nranks; ++r)
    t.members[r] = r;
  t.index = static_cast<int> (state.rank);
  t.number = -1;
  current_team = &t;
}

[[nodiscard]] const team *
select_team (const caf_team_t *team_var, const int *team_number)
{
  if (team_var != nullptr && *team_var != nullptr)
    {
      /* TEAM= must name the current team or an ancestor (F2023 9.6).  */
      const auto *wanted = static_cast<const team *> (*team_var);
      for (const team *t = current_team; t != nullptr; t = t->parent)
        if (t == wanted)
          return wanted;
      return wanted == &initial_team () ? wanted : nullptr;
    }
  if (team_number == nullptr)
    return current_team;
  if (*team_number == -1)
    return &initial_team ();
  /* A sibling of the current team (F2023 9.6).  As an extension, like
     libcaf_shmem, also a team formed in the current team.  */
  const team &cur = *current_team;
  for (const auto &family : { cur.siblings, cur.children })
    {
      if (!family)
        continue;
      const auto it = family->find (*team_number);
      if (it == family->end ())
        continue;
      static std::map<std::pair<const void *, int>, team> cache;
      team &t = cache[{ family.get (), *team_number }];
      if (t.members.empty ())
        {
          t.members = it->second;
          t.number = *team_number;
          t.siblings = family;
          const auto me
              = std::find (t.members.begin (), t.members.end (), state.rank);
          t.index = me == t.members.end ()
                        ? -1
                        : static_cast<int> (me - t.members.begin ());
        }
      return &t;
    }
  return nullptr;
}

namespace
{

[[nodiscard]] team *
as_team (caf_team_t t)
{
  return static_cast<team *> (t);
}

} // namespace

} // namespace caf_gaspi

using namespace caf_gaspi;

extern "C" int
_gfortran_caf_this_image (caf_team_t team)
{
  const struct team *t = team != nullptr ? as_team (team) : current_team;
  return t->index + 1;
}

extern "C" int
_gfortran_caf_num_images (caf_team_t team, int32_t *team_number)
{
  if (team != nullptr)
    return as_team (team)->size ();
  if (team_number != nullptr)
    {
      const int number = *team_number;
      const struct team *t = select_team (nullptr, &number);
      if (t == nullptr)
        fatal ("NUM_IMAGES: no team with team number %d", number);
      return t->size ();
    }
  return current_team->size ();
}

extern "C" void
_gfortran_caf_form_team (int team_no, caf_team_t *team, int *new_index,
                         int *stat, char *errmsg, size_t errmsg_len)
{
  /* Every image of the current team contributes (team number,
     NEW_INDEX or 0); the sum over the team gives everyone all pairs.
     This is also the implicit synchronisation.  Errors are detected
     after the exchange so that all images agree on them.  */
  const struct team &cur = *current_team;
  const auto n = static_cast<std::size_t> (cur.size ());
  const auto me = static_cast<std::size_t> (cur.index);
  std::vector<std::int64_t> pairs (2 * n, 0);
  pairs[2 * me] = team_no;
  pairs[(2 * me) + 1] = new_index != nullptr ? *new_index : 0;
  if (const int st = team_sum_i64 (cur, pairs); st != 0)
    {
      report_error (st, "FORM TEAM: failed image in the current team", stat,
                    errmsg, errmsg_len);
      return;
    }

  /* Team number -> current indices of its images.  */
  std::map<int, std::vector<std::size_t>> by_number;
  for (std::size_t i = 0; i < n; ++i)
    {
      if (pairs[2 * i] <= 0)
        {
          report_error (1, "FORM TEAM: team numbers must be positive", stat,
                        errmsg, errmsg_len);
          return;
        }
      by_number[static_cast<int> (pairs[2 * i])].push_back (i);
    }

  auto siblings
      = std::make_shared<std::map<int, std::vector<gaspi_rank_t>>> ();
  for (const auto &[number, indices] : by_number)
    {
      const std::size_t m = indices.size ();
      std::vector<gaspi_rank_t> members (m);
      std::vector<bool> taken (m, false);
      /* Images with NEW_INDEX= first, then the others in their current
         order.  */
      for (const std::size_t i : indices)
        {
          const std::int64_t want = pairs[(2 * i) + 1];
          if (want == 0)
            continue;
          if (want < 1 || static_cast<std::size_t> (want) > m)
            {
              report_error (1, "FORM TEAM: NEW_INDEX out of range", stat,
                            errmsg, errmsg_len);
              return;
            }
          const auto pos = static_cast<std::size_t> (want - 1);
          if (taken[pos])
            {
              report_error (1, "FORM TEAM: NEW_INDEX values are not unique",
                            stat, errmsg, errmsg_len);
              return;
            }
          taken[pos] = true;
          members[pos] = cur.members[i];
        }
      std::size_t next = 0;
      for (const std::size_t i : indices)
        {
          if (pairs[(2 * i) + 1] != 0)
            continue;
          while (taken[next])
            ++next;
          taken[next] = true;
          members[next] = cur.members[i];
        }
      (*siblings)[number] = std::move (members);
    }

  auto *t = new struct team;
  t->number = team_no;
  t->formed_in = current_team;
  t->members = siblings->at (team_no);
  t->index = static_cast<int> (
      std::find (t->members.begin (), t->members.end (), state.rank)
      - t->members.begin ());
  current_team->children = siblings;
  t->siblings = std::move (siblings);
  *team = t;
  set_success (stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_change_team (caf_team_t team, int *stat, char *errmsg,
                           size_t errmsg_len)
{
  struct team *t = as_team (team);
  if (t == nullptr || t->formed_in != current_team)
    {
      report_error (1, "CHANGE TEAM: team was not formed in the current team",
                    stat, errmsg, errmsg_len);
      return;
    }
  t->parent = current_team;
  current_team = t;
  team_barrier (*t);
  set_success (stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_end_team (int *stat, char *errmsg, size_t errmsg_len)
{
  struct team *t = current_team;
  if (t->parent == nullptr)
    {
      report_error (1, "END TEAM: not in a CHANGE TEAM construct", stat,
                    errmsg, errmsg_len);
      return;
    }
  /* Deallocate the coarrays allocated in the team that are still
     allocated (each deregistration synchronises the team).  */
  while (!t->allocated.empty ())
    {
      caf_token_t tok = t->allocated.back ();
      _gfortran_caf_deregister (&tok, CAF_DEREGTYPE_COARRAY_DEALLOCATE_ONLY,
                                nullptr, nullptr, 0);
    }
  team_barrier (*t);
  current_team = t->parent;
  t->parent = nullptr;
  set_success (stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_sync_team (caf_team_t team, int *stat, char *errmsg,
                         size_t errmsg_len)
{
  const struct team *t = as_team (team);
  if (t == nullptr || t->index < 0)
    {
      report_error (1, "SYNC TEAM: this image is not a member of the team",
                    stat, errmsg, errmsg_len);
      return;
    }
  std::vector<gaspi_rank_t> partners;
  for (const gaspi_rank_t r : t->members)
    if (r != state.rank)
      partners.push_back (r);
  finish_sync (pairwise_sync (partners, 1), "SYNC TEAM", stat, errmsg,
               errmsg_len);
}

extern "C" int
_gfortran_caf_team_number (caf_team_t team)
{
  return team != nullptr ? as_team (team)->number : current_team->number;
}

extern "C" caf_team_t
_gfortran_caf_get_team (int32_t *level)
{
  if (level == nullptr)
    return current_team;
  switch (static_cast<caf_team_level_t> (*level))
    {
    case CAF_INITIAL_TEAM:
      return &initial_team ();
    case CAF_PARENT_TEAM:
      return current_team->parent != nullptr ? current_team->parent
                                             : current_team;
    case CAF_CURRENT_TEAM:
      return current_team;
    }
  fatal ("GET_TEAM: invalid level %d", static_cast<int> (*level));
}
