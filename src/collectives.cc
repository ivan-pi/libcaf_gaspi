/* Collective subroutines.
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

/* Collective subroutines.  Every collective is an allreduce over a
   binomial tree rooted at image 1, followed by a broadcast down the
   same tree (with RESULT_IMAGE=, A becomes undefined on the other
   images, so giving everyone the result is allowed).  CO_BROADCAST is
   the same allreduce with an operation that keeps the source image's
   value.

   Data moves through segment coll_segment, split into equal slots:
   one to stage outgoing data and, for every sending image S, one for
   partial results from S (reduce) and one for results from S
   (broadcast).  A message is a gaspi_write_notify into the receiver's
   slot for the sender, notification id = slot.  Large arrays are
   processed in chunks of one slot.

   Slots per sender matter because consecutive collectives may run in
   different teams with different trees: an image that has finished a
   collective in one team may already send for the next collective
   (e.g. in the parent team) to an image that is still waiting for a
   message of the previous one from another sender.

   A slot is never overwritten before it has been consumed: a sender
   writes again to the same reduce slot only in a later chunk or
   collective, after it has received that operation's broadcast, which
   requires the receiver to have consumed the slot; and the receiver
   consumes a broadcast before it sends anything for the next one.  */

#include "caf_gaspi.h"

#include <algorithm>
#include <array>
#include <bit>
#include <complex>
#include <cstring>
#include <functional>
#include <utility>
#include <vector>

namespace caf_gaspi
{

namespace
{

constexpr gaspi_segment_id_t coll_segment = 3;

std::size_t slot_size = 0;
char *coll_base = nullptr;

constexpr std::size_t send_slot = 0;
[[nodiscard]] std::size_t
reduce_slot (gaspi_rank_t sender)
{
  return 1 + std::size_t{ sender };
}
[[nodiscard]] std::size_t
bcast_slot (gaspi_rank_t sender)
{
  return 1 + std::size_t{ state.nranks } + sender;
}

[[nodiscard]] char *
slot_ptr (std::size_t slot)
{
  return coll_base + (slot * slot_size);
}

/* Combine COUNT elements: DST = op (DST, SRC).  */
using combiner
    = std::function<void (char *dst, const char *src, std::size_t count)>;

void
send_to (gaspi_rank_t rank, std::size_t slot, const char *data,
         std::size_t bytes)
{
  std::memcpy (slot_ptr (send_slot), data, bytes);
  CAF_GASPI_CHECK (gaspi_write_notify (
      coll_segment, send_slot * slot_size, rank, coll_segment,
      slot * slot_size, std::max<std::size_t> (bytes, 1),
      static_cast<gaspi_notification_id_t> (slot), 1, main_queue,
      GASPI_BLOCK));
  CAF_GASPI_CHECK (gaspi_wait (main_queue, GASPI_BLOCK));
}

[[nodiscard]] const char *
receive (std::size_t slot)
{
  const auto id = static_cast<gaspi_notification_id_t> (slot);
  gaspi_notification_id_t got = 0;
  CAF_GASPI_CHECK (wait_with_backoff ([&] (gaspi_timeout_t t) {
    return gaspi_notify_waitsome (coll_segment, id, 1, &got, t);
  }));
  gaspi_notification_t value = 0;
  CAF_GASPI_CHECK (gaspi_notify_reset (coll_segment, got, &value));
  return slot_ptr (slot);
}

/* Allreduce of DATA (COUNT elements of ELEM bytes) in place over the
   images of team T.  Tree positions are image indices in T.  */
void
allreduce (char *data, std::size_t count, std::size_t elem,
           const combiner &combine, const team &t = *current_team)
{
  const auto n = static_cast<std::size_t> (t.size ());
  const auto me = static_cast<std::size_t> (t.index);
  if (n == 1)
    return;
  static char dummy = 0;
  if (count == 0)
    {
      /* Still synchronise (used as a barrier).  */
      count = 1;
      elem = 1;
      data = &dummy;
    }
  if (elem > slot_size)
    fatal ("collective on elements of %zu bytes is not supported", elem);
  const std::size_t per_chunk = slot_size / elem;

  for (std::size_t first = 0; first < count; first += per_chunk)
    {
      const std::size_t m = std::min (per_chunk, count - first);
      char *chunk = data + (first * elem);
      const std::size_t bytes = m * elem;

      /* Reduce towards rank 0.  */
      std::size_t mask = 1;
      for (; mask < n; mask <<= 1)
        {
          if ((me & mask) != 0)
            {
              send_to (t.members[me - mask], reduce_slot (state.rank), chunk,
                       bytes);
              break;
            }
          if (me + mask < n)
            combine (chunk, receive (reduce_slot (t.members[me + mask])), m);
        }
      /* Broadcast back down the same tree.  */
      if (me != 0)
        {
          /* The parent clears the lowest set bit of our index.  */
          const std::size_t parent = me & (me - 1);
          std::memcpy (chunk, receive (bcast_slot (t.members[parent])), bytes);
        }
      for (mask >>= 1; mask > 0; mask >>= 1)
        if (me + mask < n && (me & mask) == 0)
          send_to (t.members[me + mask], bcast_slot (state.rank), chunk,
                   bytes);
    }
}

/* --- Packing of (possibly strided) arrays.  --- */

[[nodiscard]] std::size_t
elem_size (const gfc_descriptor_t *d)
{
  return GFC_DESCRIPTOR_SIZE (d);
}

[[nodiscard]] std::size_t
count_elements (const gfc_descriptor_t *d)
{
  std::size_t n = 1;
  for (int i = 0; i < GFC_DESCRIPTOR_RANK (d); ++i)
    {
      const index_type e = GFC_DESCRIPTOR_EXTENT (d, i);
      if (e <= 0)
        return 0;
      n *= static_cast<std::size_t> (e);
    }
  return n;
}

/* Visit the address of every element in array element order.  */
template <typename F>
void
for_each_element (const gfc_descriptor_t *d, F f)
{
  const int rank = GFC_DESCRIPTOR_RANK (d);
  char *base = static_cast<char *> (d->base_addr);
  if (rank == 0)
    {
      f (base);
      return;
    }
  const std::size_t n = count_elements (d);
  const index_type span
      = d->span != 0 ? d->span : static_cast<index_type> (elem_size (d));
  std::array<index_type, GFC_MAX_DIMENSIONS> idx{};
  for (std::size_t k = 0; k < n; ++k)
    {
      index_type off = 0;
      for (int i = 0; i < rank; ++i)
        off += idx[static_cast<std::size_t> (i)] * d->dim[i]._stride;
      f (base + (off * span));
      for (int i = 0; i < rank; ++i)
        {
          auto &j = idx[static_cast<std::size_t> (i)];
          if (++j < GFC_DESCRIPTOR_EXTENT (d, i))
            break;
          j = 0;
        }
    }
}

/* Pack A, run the allreduce, unpack.  With a RESULT_IMAGE, A on the
   other images becomes undefined by the standard; like libcaf_shmem
   (and GCC's tests) we leave it unchanged there.  */
void
collective (gfc_descriptor_t *a, std::size_t elem, const combiner &combine,
            int result_image = 0)
{
  const std::size_t n = count_elements (a);
  std::vector<char> buf (std::max<std::size_t> (n * elem, 1));
  std::size_t k = 0;
  for_each_element (
      a, [&] (char *p) { std::memcpy (buf.data () + (k++ * elem), p, elem); });
  allreduce (buf.data (), n, elem, combine);
  if (result_image != 0 && result_image != current_team->index + 1)
    return;
  k = 0;
  for_each_element (
      a, [&] (char *p) { std::memcpy (p, buf.data () + (k++ * elem), elem); });
}

template <typename T, typename Op>
[[nodiscard]] combiner
typed (Op op)
{
  return [op] (char *dst, const char *src, std::size_t count) {
    for (std::size_t i = 0; i < count; ++i)
      {
        T x;
        T y;
        std::memcpy (&x, dst + (i * sizeof (T)), sizeof (T));
        std::memcpy (&y, src + (i * sizeof (T)), sizeof (T));
        x = op (x, y);
        std::memcpy (dst + (i * sizeof (T)), &x, sizeof (T));
      }
  };
}

enum class reduction
{
  sum,
  min,
  max
};

template <typename T>
[[nodiscard]] combiner
arith (reduction r)
{
  switch (r)
    {
    case reduction::sum:
      return typed<T> ([] (T x, T y) { return static_cast<T> (x + y); });
    case reduction::min:
      return typed<T> ([] (T x, T y) { return y < x ? y : x; });
    case reduction::max:
      return typed<T> ([] (T x, T y) { return y > x ? y : x; });
    }
  return {};
}

template <typename T>
[[nodiscard]] combiner
complex_sum ()
{
  return typed<std::complex<T>> (
      [] (std::complex<T> x, std::complex<T> y) { return x + y; });
}

/* Fortran character comparison of equal-length strings of KIND.  */
[[nodiscard]] combiner
character (reduction r, std::size_t len, std::size_t kind)
{
  return [r, len, kind] (char *dst, const char *src, std::size_t count) {
    const std::size_t bytes = len * kind;
    for (std::size_t i = 0; i < count; ++i)
      {
        char *d = dst + (i * bytes);
        const char *s = src + (i * bytes);
        int cmp = 0;
        if (kind == 1)
          cmp = std::memcmp (s, d, len);
        else
          for (std::size_t c = 0; c < len && cmp == 0; ++c)
            {
              std::uint32_t a = 0;
              std::uint32_t b = 0;
              std::memcpy (&a, s + (c * 4), 4);
              std::memcpy (&b, d + (c * 4), 4);
              cmp = static_cast<int> (a > b) - static_cast<int> (a < b);
            }
        if ((r == reduction::min && cmp < 0)
            || (r == reduction::max && cmp > 0))
          std::memcpy (d, s, bytes);
      }
  };
}

[[nodiscard]] combiner
select_reduction (const gfc_descriptor_t *a, reduction r, int a_len)
{
  const std::size_t size = elem_size (a);
  switch (GFC_DESCRIPTOR_TYPE (a))
    {
    case BT_INTEGER:
      switch (size)
        {
        case 1:
          return arith<std::int8_t> (r);
        case 2:
          return arith<std::int16_t> (r);
        case 4:
          return arith<std::int32_t> (r);
        case 8:
          return arith<std::int64_t> (r);
        case 16:
          return arith<__int128> (r);
        default:
          break;
        }
      break;
    case BT_UNSIGNED:
      switch (size)
        {
        case 1:
          return arith<std::uint8_t> (r);
        case 2:
          return arith<std::uint16_t> (r);
        case 4:
          return arith<std::uint32_t> (r);
        case 8:
          return arith<std::uint64_t> (r);
        case 16:
          return arith<unsigned __int128> (r);
        default:
          break;
        }
      break;
    case BT_REAL:
      switch (size)
        {
        case 4:
          return arith<float> (r);
        case 8:
          return arith<double> (r);
        default:
          /* real(10) and real(16) both occupy 16 bytes and cannot be
             told apart from the descriptor.  */
          break;
        }
      break;
    case BT_COMPLEX:
      if (r == reduction::sum)
        switch (size)
          {
          case 8:
            return complex_sum<float> ();
          case 16:
            return complex_sum<double> ();
          default:
            break;
          }
      break;
    case BT_CHARACTER:
      if (r != reduction::sum && a_len > 0)
        return character (r, static_cast<std::size_t> (a_len),
                          size / static_cast<std::size_t> (a_len));
      break;
    default:
      break;
    }
  fatal ("collective subroutine not available for type %d of size %zu",
         static_cast<int> (GFC_DESCRIPTOR_TYPE (a)), size);
}

[[nodiscard]] bool
check_result_image (int result_image, int *stat, char *errmsg,
                    size_t errmsg_len)
{
  if (result_image < 0 || result_image > current_team->size ())
    {
      report_error (1, "collective: invalid RESULT_IMAGE", stat, errmsg,
                    errmsg_len);
      return false;
    }
  return true;
}

void
reduce (gfc_descriptor_t *a, int result_image, reduction r, int a_len,
        int *stat, char *errmsg, size_t errmsg_len)
{
  if (!check_result_image (result_image, stat, errmsg, errmsg_len))
    return;
  collective (a, elem_size (a), select_reduction (a, r, a_len), result_image);
  set_success (stat, errmsg, errmsg_len);
}

/* CO_REDUCE: calling conventions of the user operation as in
   libcaf_shmem (GFC_CAF_* flags from gcc/fortran/libgfortran.h).  */
constexpr int caf_arg_value = 1 << 2;

using user_op = void *(*)(void *, void *);

template <typename T>
[[nodiscard]] combiner
user_by_ref (user_op op)
{
  return typed<T> ([op] (T x, T y) {
    auto f = reinterpret_cast<T (*) (T *, T *)> (
        reinterpret_cast<void (*) ()> (op));
    return f (&x, &y);
  });
}

template <typename T>
[[nodiscard]] combiner
user_by_value (user_op op)
{
  return typed<T> ([op] (T x, T y) {
    auto f
        = reinterpret_cast<T (*) (T, T)> (reinterpret_cast<void (*) ()> (op));
    return f (x, y);
  });
}

[[nodiscard]] combiner
user_combiner (const gfc_descriptor_t *a, user_op op, int flags)
{
  const std::size_t size = elem_size (a);
  const bool by_value = (flags & caf_arg_value) != 0;
  const int type = GFC_DESCRIPTOR_TYPE (a);
  if (type == BT_CHARACTER)
    return [op, size] (char *dst, const char *src, std::size_t count) {
      auto f = reinterpret_cast<void (*) (char *, size_t, char *, const char *,
                                          size_t, size_t)> (
          reinterpret_cast<void (*) ()> (op));
      for (std::size_t i = 0; i < count; ++i)
        f (dst + (i * size), size, dst + (i * size), src + (i * size), size,
           size);
    };
  if (type == BT_REAL && size == 4)
    return user_by_ref<float> (op);
  if (type == BT_REAL && size == 8)
    return user_by_ref<double> (op);
  if (type != BT_REAL)
    switch (size)
      {
      case 1:
        return by_value ? user_by_value<std::uint8_t> (op)
                        : user_by_ref<std::uint8_t> (op);
      case 2:
        return by_value ? user_by_value<std::uint16_t> (op)
                        : user_by_ref<std::uint16_t> (op);
      case 4:
        return by_value ? user_by_value<std::uint32_t> (op)
                        : user_by_ref<std::uint32_t> (op);
      case 8:
        return by_value ? user_by_value<std::uint64_t> (op)
                        : user_by_ref<std::uint64_t> (op);
      default:
        break;
      }
  /* Other types: the operation returns a pointer to the result.  */
  return [op, size] (char *dst, const char *src, std::size_t count) {
    for (std::size_t i = 0; i < count; ++i)
      std::memcpy (
          dst + (i * size),
          op (dst + (i * size), const_cast<char *> (src + (i * size))), size);
  };
}

} // namespace

void
collectives_init ()
{
  /* One staging slot and two slots per image, each 64 KiB to 1 MiB.  */
  const std::size_t slots = 1 + (2 * std::size_t{ state.nranks });
  slot_size = std::clamp<std::size_t> ((std::size_t{ 16 } << 20) / slots,
                                       std::size_t{ 64 } << 10,
                                       std::size_t{ 1 } << 20)
              / 64 * 64;
  const std::size_t coll_segment_size = slots * slot_size;
  gaspi_number_t max_notifications = 0;
  CAF_GASPI_CHECK (gaspi_notification_num (&max_notifications));
  if (max_notifications < slots)
    fatal ("GPI-2 supports only %u notifications, too few for %u images",
           static_cast<unsigned> (max_notifications),
           static_cast<unsigned> (state.nranks));
  CAF_GASPI_CHECK (gaspi_segment_create (coll_segment, coll_segment_size,
                                         GASPI_GROUP_ALL, GASPI_BLOCK,
                                         GASPI_MEM_UNINITIALIZED));
  gaspi_pointer_t p = nullptr;
  CAF_GASPI_CHECK (gaspi_segment_ptr (coll_segment, &p));
  coll_base = static_cast<char *> (p);
}

[[nodiscard]] std::uint64_t
sum_u64 (std::uint64_t value)
{
  allreduce (reinterpret_cast<char *> (&value), 1, sizeof value,
             typed<std::uint64_t> (
                 [] (std::uint64_t x, std::uint64_t y) { return x + y; }),
             initial_team ());
  return value;
}

void
team_allreduce_barrier (const team &t)
{
  allreduce (nullptr, 0, 1, [] (char *, const char *, std::size_t) {}, t);
}

[[nodiscard]] std::vector<std::int64_t>
team_sum_i64 (const team &t, std::vector<std::int64_t> values)
{
  allreduce (reinterpret_cast<char *> (values.data ()), values.size (),
             sizeof (std::int64_t),
             typed<std::int64_t> (
                 [] (std::int64_t x, std::int64_t y) { return x + y; }),
             t);
  return values;
}

} // namespace caf_gaspi

using namespace caf_gaspi;

extern "C" void
_gfortran_caf_co_sum (gfc_descriptor_t *a, int result_image, int *stat,
                      char *errmsg, size_t errmsg_len)
{
  reduce (a, result_image, reduction::sum, 0, stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_co_min (gfc_descriptor_t *a, int result_image, int *stat,
                      char *errmsg, int a_len, size_t errmsg_len)
{
  reduce (a, result_image, reduction::min, a_len, stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_co_max (gfc_descriptor_t *a, int result_image, int *stat,
                      char *errmsg, int a_len, size_t errmsg_len)
{
  reduce (a, result_image, reduction::max, a_len, stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_co_reduce (gfc_descriptor_t *a, void *(*opr) (void *, void *),
                         int opr_flags, int result_image, int *stat,
                         char *errmsg, int /*a_len*/, size_t errmsg_len)
{
  if (!check_result_image (result_image, stat, errmsg, errmsg_len))
    return;
  collective (a, elem_size (a), user_combiner (a, opr, opr_flags),
              result_image);
  set_success (stat, errmsg, errmsg_len);
}

extern "C" void
_gfortran_caf_co_broadcast (gfc_descriptor_t *a, int source_image, int *stat,
                            char *errmsg, size_t errmsg_len)
{
  if (source_image < 1 || source_image > current_team->size ())
    {
      report_error (1, "CO_BROADCAST: invalid SOURCE_IMAGE", stat, errmsg,
                    errmsg_len);
      return;
    }
  /* Every element carries a flag byte; the operation keeps the value
     whose flag is set, i.e. the one from SOURCE_IMAGE.  */
  const std::size_t size = elem_size (a);
  const std::size_t n = count_elements (a);
  const std::size_t rec = size + 1;
  std::vector<char> buf (std::max<std::size_t> (n * rec, 1));
  const char flag = source_image == current_team->index + 1 ? 1 : 0;
  std::size_t k = 0;
  for_each_element (a, [&] (char *p) {
    buf[k * rec] = flag;
    std::memcpy (buf.data () + (k * rec) + 1, p, size);
    ++k;
  });
  allreduce (buf.data (), n, rec,
             [rec] (char *dst, const char *src, std::size_t count) {
               for (std::size_t i = 0; i < count; ++i)
                 if (src[i * rec] != 0)
                   std::memcpy (dst + (i * rec), src + (i * rec), rec);
             });
  k = 0;
  for_each_element (a, [&] (char *p) {
    std::memcpy (p, buf.data () + (k * rec) + 1, size);
    ++k;
  });
  set_success (stat, errmsg, errmsg_len);
}
