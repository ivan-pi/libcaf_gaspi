/* Coindexed access: get, send, transfer and presence queries.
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

/* For every coindexed reference the compiler generates an accessor
   that must run on the image owning the data: a getter copies data out
   of the coarray, a receiver stores into it, and a presence check
   inspects allocation status.  The requesting image serialises the
   accessor index, the accessor's extra data and the descriptors into a
   request (see am.cc); the owning image rebuilds the arguments, runs the
   accessor against its own memory and returns the result.  */

#include "caf_gaspi.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace caf_gaspi
{

namespace
{

using full_descriptor = GFC_FULL_ARRAY_DESCRIPTOR (GFC_MAX_DIMENSIONS, void);

using getter_t
    = void (*) (void *, const int *, void *, int32_t *, void *, caf_token_t,
                const size_t, size_t *, const size_t *);
using receiver_t
    = void (*) (void *, const int *, void *, const void *, caf_token_t,
                const size_t, const size_t *, const size_t *);
using is_present_t = void (*) (void *, const int *, int32_t *, void *,
                               caf_token_t, const size_t);

/* Accessors are registered with the getter type; cast through a generic
   function pointer type to call them with their actual type.  */
template <typename T>
[[nodiscard]] T
accessor_as (int index)
{
  return reinterpret_cast<T> (
      reinterpret_cast<void (*) ()> (get_accessor (index)));
}

[[nodiscard]] gfc_descriptor_t *
as_desc (full_descriptor *d)
{
  return reinterpret_cast<gfc_descriptor_t *> (d);
}

/* Flags in requests.  */
constexpr std::uint32_t has_src_desc = 1U << 0;
constexpr std::uint32_t has_dst_desc = 1U << 1;
constexpr std::uint32_t has_src_charlen = 1U << 2;
constexpr std::uint32_t has_dst_charlen = 1U << 3;
constexpr std::uint32_t dst_is_array = 1U << 4;
constexpr std::uint32_t src_is_array = 1U << 5;

/* Append-only byte buffer.  */
class writer
{
public:
  template <typename T>
  void
  put (const T &v)
  {
    put_bytes (&v, sizeof v);
  }

  void
  put_bytes (const void *p, std::size_t n)
  {
    const auto *c = static_cast<const char *> (p);
    buf_.insert (buf_.end (), c, c + n);
  }

  void
  align ()
  {
    buf_.resize (align_up (buf_.size (), payload_alignment));
  }

  /* Reserve N bytes and return their position.  */
  [[nodiscard]] std::size_t
  reserve (std::size_t n)
  {
    const std::size_t pos = buf_.size ();
    buf_.resize (pos + n);
    return pos;
  }

  [[nodiscard]] char *
  at (std::size_t pos)
  {
    return buf_.data () + pos;
  }

  am_buffer &
  buffer ()
  {
    return buf_;
  }

private:
  am_buffer buf_;
};

/* Reader over a payload or reply.  BASE must be aligned to
   payload_alignment for align () to yield aligned addresses.  */
class reader
{
public:
  reader (char *base, std::size_t size) : base_ (base), size_ (size) {}

  template <typename T>
  [[nodiscard]] T
  get ()
  {
    T v;
    std::memcpy (&v, take (sizeof v), sizeof v);
    return v;
  }

  [[nodiscard]] char *
  take (std::size_t n)
  {
    if (pos_ + n > size_)
      fatal ("malformed coarray request (%zu + %zu > %zu)", pos_, n, size_);
    char *p = base_ + pos_;
    pos_ += n;
    return p;
  }

  void
  align ()
  {
    pos_ = align_up (pos_, payload_alignment);
  }

private:
  char *base_;
  std::size_t size_;
  std::size_t pos_ = 0;
};

/* Descriptor metadata (no base address).  */
void
put_desc (writer &w, const gfc_descriptor_t *d)
{
  const int rank = GFC_DESCRIPTOR_RANK (d);
  w.put (d->offset);
  w.put (d->dtype);
  w.put (d->span);
  for (int i = 0; i < rank; ++i)
    w.put (d->dim[i]);
}

void
get_desc (reader &r, full_descriptor *d, void *base)
{
  std::memset (d, 0, sizeof *d);
  d->base_addr = base;
  d->offset = r.get<std::size_t> ();
  d->dtype = r.get<dtype_type> ();
  d->span = r.get<index_type> ();
  const int rank = d->dtype.rank;
  if (rank < 0 || rank > GFC_MAX_DIMENSIONS)
    fatal ("malformed descriptor of rank %d", rank);
  for (int i = 0; i < rank; ++i)
    d->dim[i] = r.get<descriptor_dimension> ();
}

/* The header of an array by value (see put_array); returns the byte
   count of its elements.  */
std::size_t
put_array_header (writer &w, const gfc_descriptor_t *d)
{
  const int rank = GFC_DESCRIPTOR_RANK (d);
  w.put (d->dtype);
  for (int i = 0; i < rank; ++i)
    {
      w.put (d->dim[i].lower_bound);
      w.put (d->dim[i]._ubound);
    }
  const std::size_t bytes = count_elements (d) * GFC_DESCRIPTOR_SIZE (d);
  w.put (static_cast<std::uint64_t> (bytes));
  w.align ();
  return bytes;
}

/* An array by value: dtype, bounds, byte count and, aligned, its
   elements in array element order.  */
void
put_array (writer &w, const gfc_descriptor_t *d)
{
  const int rank = GFC_DESCRIPTOR_RANK (d);
  w.put (d->dtype);
  for (int i = 0; i < rank; ++i)
    {
      w.put (d->dim[i].lower_bound);
      w.put (d->dim[i]._ubound);
    }
  const std::size_t bytes = count_elements (d) * GFC_DESCRIPTOR_SIZE (d);
  w.put (static_cast<std::uint64_t> (bytes));
  w.align ();
  if (bytes > 0)
    pack (d, w.at (w.reserve (bytes)));
}

using bounds = std::array<index_type, GFC_MAX_DIMENSIONS>;

/* The RANK pairs of bounds written by put_array.  */
void
get_bounds (reader &r, int rank, bounds &lb, bounds &ub)
{
  for (std::size_t i = 0; i < static_cast<std::size_t> (rank); ++i)
    {
      lb[i] = r.get<index_type> ();
      ub[i] = r.get<index_type> ();
    }
}

/* Where the data behind a token lives, as sent in a request: an offset
   in the symmetric heap, or, for callback tokens, an address on the
   image the request goes to.  */
struct location
{
  std::uint64_t value;
  bool absolute;
};

[[nodiscard]] bool
is_callback (caf_token_t token)
{
  return token != nullptr && to_token (token)->callback;
}

[[nodiscard]] location
token_location (caf_token_t token)
{
  if (is_callback (token))
    return { .value
             = reinterpret_cast<std::uintptr_t> (to_token (token)->local),
             .absolute = true };
  return { .value = heap_token (token, "coindexed access to a coarray").offset,
           .absolute = false };
}

/* Map IMAGE_INDEX to a rank, or report an error.  Requests through a
   callback token go to the image that made the outer request.  */
[[nodiscard]] bool
image_to_rank (caf_token_t token, int image_index, gaspi_rank_t *rank,
               int *stat, caf_team_t *team, const int *team_number)
{
  if (is_callback (token))
    {
      *rank = to_token (token)->callback_rank;
      return true;
    }
  const struct team *t = select_team (team, team_number);
  if (t == nullptr)
    {
      report_error (1, "coindexed access: no such team", stat, nullptr, 0);
      return false;
    }
  if (!team_rank (*t, image_index, rank))
    {
      report_errorf (1, stat, nullptr, 0,
                     "coindexed access: invalid image index %d (1 to %d)",
                     image_index, t->size ());
      return false;
    }
  return true;
}

/* Common part of every request: data location, accessor, add_data.  */
void
put_common (writer &w, location loc, int accessor, const void *add_data,
            std::size_t add_data_size)
{
  w.put (loc.value);
  w.put (static_cast<std::uint32_t> (loc.absolute ? 1 : 0));
  w.put (static_cast<std::int32_t> (accessor));
  w.put (static_cast<std::uint64_t> (add_data_size));
  /* The caller's own address of add_data, for callbacks.  */
  w.put (static_cast<std::uint64_t> (
      reinterpret_cast<std::uintptr_t> (add_data)));
  w.align ();
  if (add_data_size > 0)
    w.put_bytes (add_data, add_data_size);
  w.align ();
}

struct common_part
{
  std::uint64_t caller_add_data; /* Address on the calling image.  */
  void *local;
  int accessor;
  void *add_data;
};

[[nodiscard]] common_part
get_common (reader &r)
{
  common_part c{};
  const auto value = r.get<std::uint64_t> ();
  const bool absolute = r.get<std::uint32_t> () != 0;
  /* Callback tokens carry an address on this very image.  */
  // NOLINTBEGIN(performance-no-int-to-ptr)
  c.local
      = absolute
            ? reinterpret_cast<void *> (static_cast<std::uintptr_t> (value))
            : heap_address (static_cast<gaspi_offset_t> (value));
  // NOLINTEND(performance-no-int-to-ptr)
  c.accessor = r.get<std::int32_t> ();
  const auto add_size = r.get<std::uint64_t> ();
  c.caller_add_data = r.get<std::uint64_t> ();
  r.align ();
  c.add_data = add_size > 0 ? r.take (add_size) : nullptr;
  r.align ();
  return c;
}

/* The token passed to an accessor.  When the accessor makes a coarray
   call with it, the call goes to the calling image and refers to its
   add_data there (which may contain pointers valid only there).  */
[[nodiscard]] token_data
callback_token (const common_part &c, int caller_image)
{
  token_data t;
  // NOLINTNEXTLINE(performance-no-int-to-ptr)
  t.local = reinterpret_cast<void *> (
      static_cast<std::uintptr_t> (c.caller_add_data));
  t.callback = true;
  t.callback_rank = static_cast<gaspi_rank_t> (caller_image - 1);
  return t;
}

/* Result of a remote getter.  */
struct get_result
{
  std::size_t charlen = 0;
  int rank = 0;
  dtype_type dtype{};
  bounds lb{};
  bounds ub{};
  am_buffer reply;                /* Owns the data, unless EXTERNAL is set.  */
  const char *external = nullptr; /* The reply still in place.  */
  std::size_t data_offset = 0;
  std::size_t size = 0;
  bool failed = false; /* Target stopped or failed; STAT= is set.  */
  bool used = false;   /* Passed to the USE function of remote_get.  */

  [[nodiscard]] const char *
  data () const
  {
    return (external != nullptr ? external : reply.data ()) + data_offset;
  }
};

/* --- Handlers, run on the image that owns the data.  --- */

[[nodiscard]] am_reply
handle_get (int caller_image, char *payload, std::size_t size)
{
  reader r (payload, size);
  const common_part c = get_common (r);
  const auto flags = r.get<std::uint32_t> ();
  const auto dst_size = r.get<std::uint64_t> ();
  auto src_charlen = static_cast<std::size_t> (r.get<std::uint64_t> ());
  auto dst_charlen = static_cast<std::size_t> (r.get<std::uint64_t> ());
  const auto dst_dtype = r.get<dtype_type> ();

  full_descriptor src_desc;
  void *src_ptr = c.local;
  if ((flags & has_src_desc) != 0U)
    {
      get_desc (r, &src_desc, c.local);
      src_ptr = &src_desc;
    }

  token_data cb_token = callback_token (c, caller_image);
  auto getter = accessor_as<getter_t> (c.accessor);
  int32_t free_buffer = 0;
  size_t *dst_charlen_p
      = (flags & has_dst_charlen) != 0U ? &dst_charlen : nullptr;
  const size_t *src_charlen_p
      = (flags & has_src_charlen) != 0U ? &src_charlen : nullptr;

  writer w;
  if ((flags & dst_is_array) != 0U)
    {
      full_descriptor dst{};
      dst.base_addr = nullptr;
      dst.dtype = dst_dtype;
      getter (c.add_data, &caller_image, &dst, &free_buffer, src_ptr,
              &cb_token, 0, dst_charlen_p, src_charlen_p);
      w.put (static_cast<std::uint64_t> (dst_charlen));
      const gfc_descriptor_t *d = as_desc (&dst);
      if (is_contiguous (d))
        {
          /* Send the getter's result as it is, without packing it.  */
          am_reply reply;
          const std::size_t bytes = put_array_header (w, d);
          reply.head = std::move (w.buffer ());
          reply.tail = static_cast<const char *> (dst.base_addr);
          reply.tail_size = bytes;
          if (free_buffer != 0)
            reply.owned.reset (static_cast<char *> (dst.base_addr));
          return reply;
        }
      put_array (w, d);
      if (free_buffer != 0)
        std::free (dst.base_addr);
    }
  else
    {
      /* Scalar: the getter makes *BUF point at the value, or copies
         into the buffer it points to.  For characters DST_SIZE is the
         size of one character and the length is in DST_CHARLEN.  */
      const std::size_t max_len = std::max (dst_charlen, src_charlen);
      am_buffer scratch ((dst_size * std::max<std::size_t> (max_len, 1))
                         + payload_alignment);
      void *buf = scratch.data ();
      getter (c.add_data, &caller_image, static_cast<void *> (&buf),
              &free_buffer, src_ptr, &cb_token, 0, dst_charlen_p,
              src_charlen_p);
      const std::size_t bytes
          = dst_charlen_p != nullptr ? dst_charlen * dst_size : dst_size;
      w.put (static_cast<std::uint64_t> (dst_charlen));
      w.put (dst_dtype);
      w.put (static_cast<std::uint64_t> (bytes));
      w.align ();
      if (bytes > 0)
        w.put_bytes (buf, bytes);
      if (free_buffer != 0)
        std::free (buf);
    }
  return std::move (w.buffer ());
}

[[nodiscard]] am_buffer
handle_send (int caller_image, char *payload, std::size_t size)
{
  reader r (payload, size);
  const common_part c = get_common (r);
  const auto flags = r.get<std::uint32_t> ();
  const auto dst_charlen = static_cast<std::size_t> (r.get<std::uint64_t> ());
  const auto src_charlen = static_cast<std::size_t> (r.get<std::uint64_t> ());

  full_descriptor dst_desc;
  void *dst_ptr = c.local;
  if ((flags & has_dst_desc) != 0U)
    {
      get_desc (r, &dst_desc, c.local);
      dst_ptr = &dst_desc;
    }

  full_descriptor src_desc{};
  const void *src_ptr = nullptr;
  if ((flags & src_is_array) != 0U)
    {
      src_desc.dtype = r.get<dtype_type> ();
      const int rank = src_desc.dtype.rank;
      bounds lb{};
      bounds ub{};
      get_bounds (r, rank, lb, ub);
      const auto bytes = r.get<std::uint64_t> ();
      r.align ();
      src_desc.base_addr = r.take (bytes);
      set_contiguous (as_desc (&src_desc), rank, lb.data (), ub.data (),
                      src_desc.dtype.elem_len);
      src_ptr = &src_desc;
    }
  else
    {
      const auto bytes = r.get<std::uint64_t> ();
      r.align ();
      src_ptr = r.take (bytes);
    }

  token_data cb_token = callback_token (c, caller_image);
  auto receiver = accessor_as<receiver_t> (c.accessor);
  receiver (c.add_data, &caller_image, dst_ptr, src_ptr, &cb_token, 0,
            (flags & has_dst_charlen) != 0U ? &dst_charlen : nullptr,
            (flags & has_src_charlen) != 0U ? &src_charlen : nullptr);
  return {};
}

[[nodiscard]] am_buffer
handle_is_present (int caller_image, char *payload, std::size_t size)
{
  reader r (payload, size);
  const common_part c = get_common (r);
  const auto flags = r.get<std::uint32_t> ();
  full_descriptor desc;
  void *local = c.local;
  void *arg = static_cast<void *> (&local);
  if ((flags & has_src_desc) != 0U)
    {
      get_desc (r, &desc, c.local);
      arg = &desc;
    }
  token_data cb_token = callback_token (c, caller_image);
  auto present = accessor_as<is_present_t> (c.accessor);
  int32_t result = 0;
  present (c.add_data, &caller_image, &result, arg, &cb_token, 0);
  writer w;
  w.put (result);
  return std::move (w.buffer ());
}

/* --- Client side.  --- */

/* Read the result header of REPLY (LENGTH bytes at BASE) into RES.  */
void
parse_result (get_result &res, const char *base, std::size_t length,
              bool want_array)
{
  reader r (const_cast<char *> (base), length);
  res.charlen = r.get<std::uint64_t> ();
  res.dtype = r.get<dtype_type> ();
  res.rank = want_array ? res.dtype.rank : 0;
  get_bounds (r, res.rank, res.lb, res.ub);
  res.size = r.get<std::uint64_t> ();
  r.align ();
  res.data_offset = static_cast<std::size_t> (r.take (res.size) - base);
}

/* Run a getter on RANK and return the serialised result.  With USE, a
   result that arrives in one part is passed to it while still in the
   communication buffer (saving a copy), and the returned result has
   USED set.  */
[[nodiscard]] get_result
remote_get (gaspi_rank_t rank, caf_token_t token,
            const gfc_descriptor_t *opt_src_desc,
            const size_t *opt_src_charlen, size_t dst_size,
            const size_t *opt_dst_charlen, const gfc_descriptor_t *dst_desc,
            bool want_array, int accessor, void *add_data,
            size_t add_data_size, int *stat,
            const std::function<void (const get_result &)> *use = nullptr)
{
  writer w;
  put_common (w, token_location (token), accessor, add_data, add_data_size);
  const std::uint32_t flags = [&] {
    std::uint32_t f = 0;
    if (opt_src_desc != nullptr)
      f |= has_src_desc;
    if (opt_src_charlen != nullptr)
      f |= has_src_charlen;
    if (opt_dst_charlen != nullptr)
      f |= has_dst_charlen;
    if (want_array)
      f |= dst_is_array;
    return f;
  }();
  w.put (flags);
  w.put (static_cast<std::uint64_t> (dst_size));
  w.put (static_cast<std::uint64_t> (
      opt_src_charlen != nullptr ? *opt_src_charlen : 0));
  w.put (static_cast<std::uint64_t> (
      opt_dst_charlen != nullptr ? *opt_dst_charlen : 0));
  dtype_type dt{};
  if (dst_desc != nullptr)
    dt = dst_desc->dtype;
  w.put (dt);
  if (opt_src_desc != nullptr)
    put_desc (w, opt_src_desc);

  get_result res;
  int status = 0;
  const reply_view view = [&] (const char *data, std::size_t length) {
    get_result in_place;
    parse_result (in_place, data, length, want_array);
    in_place.external = data;
    (*use) (in_place);
    res.used = true;
  };
  res.reply = am_call (rank, am_kind::get, w.buffer (),
                       stat != nullptr ? &status : nullptr, nullptr, 0,
                       use != nullptr ? &view : nullptr);
  if (status != 0)
    {
      report_error (status, "coindexed read from a stopped or failed image",
                    stat, nullptr, 0);
      res.failed = true;
      return res;
    }
  if (!res.used)
    parse_result (res, res.reply.data (), res.reply.size (), want_array);
  return res;
}

[[nodiscard]] bool
remote_send (gaspi_rank_t rank, caf_token_t token,
             const gfc_descriptor_t *opt_dst_desc,
             const size_t *opt_dst_charlen, const void *src_data,
             size_t src_size, const size_t *opt_src_charlen,
             const gfc_descriptor_t *opt_src_desc, int accessor,
             void *add_data, size_t add_data_size, int *stat)
{
  writer w;
  put_common (w, token_location (token), accessor, add_data, add_data_size);
  const std::uint32_t flags = [&] {
    std::uint32_t f = 0;
    if (opt_dst_desc != nullptr)
      f |= has_dst_desc;
    if (opt_dst_charlen != nullptr)
      f |= has_dst_charlen;
    if (opt_src_charlen != nullptr)
      f |= has_src_charlen;
    if (opt_src_desc != nullptr)
      f |= src_is_array;
    return f;
  }();
  w.put (flags);
  w.put (static_cast<std::uint64_t> (
      opt_dst_charlen != nullptr ? *opt_dst_charlen : 0));
  w.put (static_cast<std::uint64_t> (
      opt_src_charlen != nullptr ? *opt_src_charlen : 0));
  if (opt_dst_desc != nullptr)
    put_desc (w, opt_dst_desc);
  /* The source's elements follow the request, sent from where they are
     when contiguous.  */
  const char *tail = nullptr;
  std::size_t tail_size = 0;
  if (opt_src_desc != nullptr && is_contiguous (opt_src_desc))
    {
      tail_size = put_array_header (w, opt_src_desc);
      tail = static_cast<const char *> (opt_src_desc->base_addr);
    }
  else if (opt_src_desc != nullptr)
    put_array (w, opt_src_desc);
  else
    {
      /* For characters SRC_SIZE is the size of one character.  */
      const std::size_t bytes = opt_src_charlen != nullptr
                                    ? *opt_src_charlen * src_size
                                    : src_size;
      w.put (static_cast<std::uint64_t> (bytes));
      w.align ();
      tail = static_cast<const char *> (src_data);
      tail_size = bytes;
    }
  int status = 0;
  (void)am_call (rank, am_kind::send, w.buffer (),
                 stat != nullptr ? &status : nullptr, tail, tail_size);
  if (status != 0)
    {
      report_error (status, "coindexed write to a stopped or failed image",
                    stat, nullptr, 0);
      return false;
    }
  return true;
}

/* Store a get_result into the caller's destination.  */
void
store_result (const get_result &res, void **dst_data,
              gfc_descriptor_t *opt_dst_desc, bool may_realloc_dst,
              size_t *opt_dst_charlen)
{
  if (opt_dst_charlen != nullptr)
    *opt_dst_charlen = res.charlen;

  if (opt_dst_desc == nullptr)
    {
      if (*dst_data == nullptr)
        *dst_data = std::malloc (std::max<std::size_t> (res.size, 1));
      if (res.size > 0)
        std::memcpy (*dst_data, res.data (), res.size);
      return;
    }

  gfc_descriptor_t *d = opt_dst_desc;
  bool same_shape
      = d->base_addr != nullptr && GFC_DESCRIPTOR_RANK (d) == res.rank;
  for (int i = 0; same_shape && i < res.rank; ++i)
    same_shape = GFC_DESCRIPTOR_EXTENT (d, i)
                 == res.ub[static_cast<std::size_t> (i)]
                        - res.lb[static_cast<std::size_t> (i)] + 1;

  if (d->base_addr != nullptr && (!may_realloc_dst || same_shape))
    {
      /* Existing contiguous destination, as in libcaf_single.  */
      if (res.size > 0)
        std::memcpy (d->base_addr, res.data (), res.size);
      return;
    }

  /* (Re)allocate and describe the result.  */
  std::free (d->base_addr);
  d->base_addr = std::malloc (std::max<std::size_t> (res.size, 1));
  if (res.size > 0)
    std::memcpy (d->base_addr, res.data (), res.size);
  d->dtype = res.dtype;
  set_contiguous (d, res.rank, res.lb.data (), res.ub.data (),
                  res.dtype.elem_len);
}

/* After a failed read with STAT=: a result the library was to allocate
   becomes a zero-size array, so that code using its bounds does not
   touch the (null) data.  */
void
define_empty_result (gfc_descriptor_t *d)
{
  if (d == nullptr || d->base_addr != nullptr)
    return;
  bounds lb{};
  bounds ub{};
  lb.fill (1);
  set_contiguous (d, GFC_DESCRIPTOR_RANK (d), lb.data (), ub.data (),
                  GFC_DESCRIPTOR_SIZE (d));
}

} // namespace

[[nodiscard]] am_reply
am_handle (am_kind kind, int caller_image, char *payload, std::size_t size)
{
  switch (kind)
    {
    case am_kind::get:
      return handle_get (caller_image, payload, size);
    case am_kind::send:
      return handle_send (caller_image, payload, size);
    case am_kind::is_present:
      return handle_is_present (caller_image, payload, size);
    case am_kind::barrier_query:
      return handle_barrier_query (payload, size);
    case am_kind::shutdown:
      break;
    }
  fatal ("unknown coarray request %u", static_cast<unsigned> (kind));
}

} // namespace caf_gaspi

using namespace caf_gaspi;

extern "C" void
_gfortran_caf_get_from_remote (
    caf_token_t token, const gfc_descriptor_t *opt_src_desc,
    const size_t *opt_src_charlen, const int image_index,
    const size_t dst_size, void **dst_data, size_t *opt_dst_charlen,
    gfc_descriptor_t *opt_dst_desc, const bool may_realloc_dst,
    const int accessor_index, void *add_data, const size_t add_data_size,
    int *stat, caf_team_t *team, int *team_number)
{
  set_success (stat, nullptr, 0);
  gaspi_rank_t rank = 0;
  if (!image_to_rank (token, image_index, &rank, stat, team, team_number))
    {
      define_empty_result (opt_dst_desc);
      return;
    }
  const std::function<void (const get_result &)> store
      = [&] (const get_result &r) {
          store_result (r, dst_data, opt_dst_desc, may_realloc_dst,
                        opt_dst_charlen);
        };
  const get_result res
      = remote_get (rank, token, opt_src_desc, opt_src_charlen, dst_size,
                    opt_dst_charlen, opt_dst_desc, opt_dst_desc != nullptr,
                    accessor_index, add_data, add_data_size, stat, &store);
  if (res.failed)
    {
      define_empty_result (opt_dst_desc);
      return;
    }
  if (!res.used)
    store (res);
}

extern "C" int32_t
_gfortran_caf_is_present_on_remote (caf_token_t token, const int image_index,
                                    const int present_index, void *add_data,
                                    const size_t add_data_size)
{
  /* Unregistered or deallocated coarrays are not present anywhere.  */
  if (token == nullptr
      || (!to_token (token)->in_heap && !to_token (token)->callback))
    return 0;
  gaspi_rank_t rank = 0;
  if (!image_to_rank (token, image_index, &rank, nullptr, nullptr, nullptr))
    return 0;
  const token_data *tok = to_token (token);
  writer w;
  put_common (w, token_location (token), present_index, add_data,
              add_data_size);
  const std::uint32_t flags
      = tok->desc != nullptr ? std::uint32_t{ has_src_desc } : 0U;
  w.put (flags);
  if (tok->desc != nullptr)
    put_desc (w, tok->desc);
  am_buffer reply = am_call (rank, am_kind::is_present, w.buffer ());
  reader r (reply.data (), reply.size ());
  return r.get<int32_t> ();
}

extern "C" void
_gfortran_caf_send_to_remote (
    caf_token_t token, gfc_descriptor_t *opt_dst_desc,
    const size_t *opt_dst_charlen, const int image_index,
    const size_t src_size, const void *src_data, const size_t *opt_src_charlen,
    const gfc_descriptor_t *opt_src_desc, const int accessor_index,
    void *add_data, const size_t add_data_size, int *stat, caf_team_t *team,
    int *team_number)
{
  set_success (stat, nullptr, 0);
  gaspi_rank_t rank = 0;
  if (!image_to_rank (token, image_index, &rank, stat, team, team_number))
    return;
  (void)remote_send (rank, token, opt_dst_desc, opt_dst_charlen, src_data,
                     src_size, opt_src_charlen, opt_src_desc, accessor_index,
                     add_data, add_data_size, stat);
}

extern "C" void
_gfortran_caf_transfer_between_remotes (
    caf_token_t dst_token, gfc_descriptor_t *opt_dst_desc,
    size_t *opt_dst_charlen, const int dst_image_index,
    const int dst_access_index, void *dst_add_data,
    const size_t dst_add_data_size, caf_token_t src_token,
    const gfc_descriptor_t *opt_src_desc, const size_t *opt_src_charlen,
    const int src_image_index, const int src_access_index, void *src_add_data,
    const size_t src_add_data_size, const size_t src_size,
    const bool scalar_transfer, int *dst_stat, int *src_stat,
    caf_team_t *dst_team, int *dst_team_number, caf_team_t *src_team,
    int *src_team_number)
{
  set_success (src_stat, nullptr, 0);
  set_success (dst_stat, nullptr, 0);
  gaspi_rank_t src_rank = 0;
  if (!image_to_rank (src_token, src_image_index, &src_rank, src_stat,
                      src_team, src_team_number))
    return;

  const get_result res = remote_get (
      src_rank, src_token, opt_src_desc, opt_src_charlen, src_size,
      opt_dst_charlen, nullptr, !scalar_transfer, src_access_index,
      src_add_data, src_add_data_size, src_stat);
  if (res.failed)
    return;

  gaspi_rank_t dst_rank = 0;
  if (!image_to_rank (dst_token, dst_image_index, &dst_rank, dst_stat,
                      dst_team, dst_team_number))
    return;

  if (scalar_transfer)
    {
      /* The data now has the destination's character length.  */
      const size_t len = res.charlen;
      (void)remote_send (
          dst_rank, dst_token, opt_dst_desc, opt_dst_charlen, res.data (),
          src_size, opt_dst_charlen != nullptr ? &len : nullptr, nullptr,
          dst_access_index, dst_add_data, dst_add_data_size, dst_stat);
      return;
    }
  full_descriptor tmp{};
  tmp.base_addr = const_cast<char *> (res.data ());
  tmp.dtype = res.dtype;
  set_contiguous (as_desc (&tmp), res.rank, res.lb.data (), res.ub.data (),
                  res.dtype.elem_len);
  (void)remote_send (dst_rank, dst_token, opt_dst_desc, opt_dst_charlen,
                     nullptr, 0, opt_src_charlen, as_desc (&tmp),
                     dst_access_index, dst_add_data, dst_add_data_size,
                     dst_stat);
}
