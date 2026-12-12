/* First-fit allocator over a range of offsets.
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

#ifndef CAF_GASPI_FIRST_FIT_H
#define CAF_GASPI_FIRST_FIT_H

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <map>
#include <optional>

namespace caf_gaspi
{

/* Blocks of [0, SIZE): first fit over the free blocks, which are
   coalesced on release.  The same sequence of calls gives the same
   offsets, which the symmetric heap relies on.  Not thread safe.  */
class first_fit
{
public:
  /* Forget all blocks; the whole range of SIZE bytes is free.  */
  void
  reset (std::size_t size)
  {
    free_.clear ();
    used_.clear ();
    in_use_ = 0;
    high_water_ = 0;
    if (size > 0)
      free_.emplace (0, size);
  }

  /* Offset of a block of BYTES (> 0) bytes, or nothing if no free block
     is large enough.  */
  [[nodiscard]] std::optional<std::size_t>
  alloc (std::size_t bytes)
  {
    for (auto it = free_.begin (); it != free_.end (); ++it)
      {
        if (it->second < bytes)
          continue;
        const auto [off, avail] = *it;
        free_.erase (it);
        if (avail > bytes)
          free_.emplace (off + bytes, avail - bytes);
        used_.emplace (off, bytes);
        in_use_ += bytes;
        high_water_ = std::max (high_water_, in_use_);
        return off;
      }
    return std::nullopt;
  }

  /* Release the block at OFFSET.  Returns false if no block starts
     there.  */
  [[nodiscard]] bool
  release (std::size_t offset)
  {
    const auto used = used_.find (offset);
    if (used == used_.end ())
      return false;
    std::size_t start = offset;
    std::size_t size = used->second;
    used_.erase (used);
    in_use_ -= size;

    /* Coalesce with the following block.  */
    auto next = free_.lower_bound (start);
    if (next != free_.end () && start + size == next->first)
      {
        size += next->second;
        next = free_.erase (next);
      }
    /* Coalesce with the preceding block.  */
    if (next != free_.begin ())
      {
        const auto prev = std::prev (next);
        if (prev->first + prev->second == start)
          {
            start = prev->first;
            size += prev->second;
            free_.erase (prev);
          }
      }
    free_.emplace (start, size);
    return true;
  }

  /* Bytes in allocated blocks, and the most there have been since the
     last reset.  */
  [[nodiscard]] std::size_t
  in_use () const
  {
    return in_use_;
  }

  [[nodiscard]] std::size_t
  high_water () const
  {
    return high_water_;
  }

private:
  std::map<std::size_t, std::size_t> free_; /* Offset -> size.  */
  std::map<std::size_t, std::size_t> used_; /* Offset -> size.  */
  std::size_t in_use_ = 0;
  std::size_t high_water_ = 0;
};

} // namespace caf_gaspi

#endif
