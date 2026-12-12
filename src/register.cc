/* Registration of coarrays, locks and events.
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

#include <cstdlib>
#include <cstring>
#include <unordered_set>

namespace caf_gaspi
{

namespace
{

/* Allocations that every image performs together, and so can live in
   the symmetric heap.  */
[[nodiscard]] bool
is_collective (caf_register_t type)
{
  switch (type)
    {
    case CAF_REGTYPE_COARRAY_STATIC:
    case CAF_REGTYPE_COARRAY_ALLOC:
    case CAF_REGTYPE_LOCK_STATIC:
    case CAF_REGTYPE_LOCK_ALLOC:
    case CAF_REGTYPE_CRITICAL:
    case CAF_REGTYPE_EVENT_STATIC:
    case CAF_REGTYPE_EVENT_ALLOC:
      return true;
    default:
      return false;
    }
}

/* Bytes needed for SIZE elements of TYPE.  Locks and events are
   counted in elements; each gets a 64-bit word so that GASPI atomics
   can operate on it.  */
[[nodiscard]] std::size_t
bytes_for (std::size_t size, caf_register_t type)
{
  switch (type)
    {
    case CAF_REGTYPE_LOCK_STATIC:
    case CAF_REGTYPE_LOCK_ALLOC:
    case CAF_REGTYPE_CRITICAL:
    case CAF_REGTYPE_EVENT_STATIC:
    case CAF_REGTYPE_EVENT_ALLOC:
      return size * sizeof (std::uint64_t);
    default:
      return size;
    }
}

/* Tokens of allocatable components of derived-type coarrays (those
   registered with CAF_REGTYPE_COARRAY_ALLOC_REGISTER_ONLY).  */
std::unordered_set<const token_data *> component_tokens;

} // namespace

} // namespace caf_gaspi

using namespace caf_gaspi;

extern "C" void
_gfortran_caf_register (size_t size, caf_register_t type, caf_token_t *token,
                        gfc_descriptor_t *data, int *stat, char *errmsg,
                        size_t errmsg_len)
{
  /* Static coarrays are registered from a constructor that runs before
     main calls _gfortran_caf_init.  */
  start_runtime ();

  /* gfortran 16 also uses CAF_REGTYPE_COARRAY_ALLOC for a component when
     an intrinsic assignment allocates it, or a deep copy of a derived
     type coarray does; only this image allocates then, with a size of
     its own, so it must not come from the symmetric heap (nor
     synchronise when it is deallocated).  The component's token was
     registered before, which tells such a call from the allocation of
     a coarray.  */
  if (type == CAF_REGTYPE_COARRAY_ALLOC
      && component_tokens.contains (to_token (*token)))
    type = CAF_REGTYPE_COARRAY_ALLOC_ALLOCATE_ONLY;

  token_data *const tok = [&] {
    if (type == CAF_REGTYPE_COARRAY_ALLOC_ALLOCATE_ONLY)
      return to_token (*token);
    auto *t = new token_data;
    *token = t;
    return t;
  }();

  const std::size_t bytes = bytes_for (size, type);
  tok->desc = GFC_DESCRIPTOR_RANK (data) > 0 ? data : nullptr;
  tok->critical = type == CAF_REGTYPE_CRITICAL;

  if (is_collective (type))
    {
      gaspi_offset_t off = 0;
      if (!heap_alloc (bytes, &off))
        {
          report_error (1,
                        "Failed to allocate coarray: symmetric heap "
                        "exhausted (set CAF_GASPI_HEAP_SIZE)",
                        stat, errmsg, errmsg_len);
          return;
        }
      tok->offset = off;
      tok->in_heap = true;
      tok->owning = true;
      if (current_team != &initial_team ()
          && (type == CAF_REGTYPE_COARRAY_ALLOC
              || type == CAF_REGTYPE_LOCK_ALLOC
              || type == CAF_REGTYPE_EVENT_ALLOC))
        {
          current_team->allocated.push_back (tok);
          tok->team = current_team;
        }
      tok->local = heap_address (off);
      std::memset (tok->local, 0, bytes);
    }
  else if (type == CAF_REGTYPE_COARRAY_ALLOC_REGISTER_ONLY)
    {
      tok->local = nullptr;
      tok->owning = false;
      component_tokens.insert (tok);
    }
  else if (type == CAF_REGTYPE_COARRAY_MAP_EXISTING)
    {
      /* E.g. an associate name for a coarray: if the memory is part of
         a coarray, remote images find it at the same heap offset.  */
      tok->local = GFC_DESCRIPTOR_DATA (data);
      tok->owning = false;
      tok->in_heap = heap_contains (tok->local, &tok->offset);
    }
  else /* CAF_REGTYPE_COARRAY_ALLOC_ALLOCATE_ONLY  */
    {
      tok->local = std::malloc (bytes == 0 ? 1 : bytes);
      if (tok->local == nullptr)
        {
          report_error (1, "Failed to allocate coarray component", stat,
                        errmsg, errmsg_len);
          return;
        }
      tok->owning = true;
    }

  GFC_DESCRIPTOR_DATA (data) = tok->local;
  set_success (stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_deregister (caf_token_t *token, caf_deregister_t type, int *stat,
                          char *errmsg, size_t errmsg_len)
{
  token_data *tok = to_token (*token);
  if (tok == nullptr)
    {
      set_success (stat, errmsg, errmsg_len);
      return;
    }

  int sync_status = 0;
  if (tok->in_heap && tok->owning)
    {
      /* DEALLOCATE of a coarray implies synchronisation of all images
         before the memory goes away.  */
      if (!state.finalized)
        sync_status = team_sync (*current_team);
      heap_free (tok->offset);
    }
  else if (tok->owning)
    std::free (tok->local);

  /* Mark the variable deallocated, unless the descriptor no longer
     describes this memory: MOVE_ALLOC hands the token to another
     variable without telling the library, and the descriptor recorded
     at registration may be that of a variable allocated since.  */
  if (tok->desc != nullptr && GFC_DESCRIPTOR_DATA (tok->desc) == tok->local)
    GFC_DESCRIPTOR_DATA (tok->desc) = nullptr;
  tok->local = nullptr;
  tok->owning = false;
  tok->in_heap = false;
  if (tok->team != nullptr)
    {
      auto &v = tok->team->allocated;
      std::erase (v, tok);
      tok->team = nullptr;
    }
  if (type == CAF_DEREGTYPE_COARRAY_DEREGISTER)
    {
      component_tokens.erase (tok);
      delete tok;
      *token = nullptr;
    }
  finish_sync_if_stat (sync_status, "DEALLOCATE", stat, errmsg, errmsg_len);
}
