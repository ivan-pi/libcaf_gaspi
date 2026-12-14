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
#include <complex>
#include <cstring>
#include <functional>
#include <limits>
#include <span>
#include <vector>

namespace caf_gaspi
{

namespace
{

/* integer(16) and unsigned(16); a GNU extension, also in Clang.  */
__extension__ using int128 = __int128;
__extension__ using uint128 = unsigned __int128;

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

/* Post a message to RANK's SLOT: the first BYTES bytes of the staging
   slot, or only a notification if BYTES is 0.  The notification value
   carries the status: 1 + (0, or CAF_STAT_STOPPED_IMAGE /
   CAF_STAT_FAILED_IMAGE if such an image was found on the way).  A
   message with data must be completed with gaspi_wait before the
   staging slot is changed; one without is not waited for: barriers
   then cost one network latency per tree level.  */
[[nodiscard]] gaspi_return_t
post (gaspi_rank_t rank, std::size_t slot, std::uint64_t status,
      std::size_t bytes)
{
  if (image_state (rank) == CAF_STAT_FAILED_IMAGE)
    return GASPI_SUCCESS;
  const auto id = static_cast<gaspi_notification_id_t> (slot);
  const auto value = static_cast<gaspi_notification_t> (1 + status);
  /* Waiting for a full queue leaves the staging slot alone.  */
  return post_request ([&] {
    if (bytes == 0)
      return gaspi_notify (coll_segment, rank, id, value, main_queue, 5000);
    return gaspi_write_notify (coll_segment, send_slot * slot_size, rank,
                               coll_segment, slot * slot_size, bytes, id,
                               value, main_queue, 5000);
  });
}

/* Send the same message (see post) to each of RANKS: stage DATA once,
   post all writes, then wait for them together.  */
void
send_to (std::span<const gaspi_rank_t> ranks, std::size_t slot,
         std::uint64_t status, const char *data, std::size_t bytes)
{
  if (ranks.empty ())
    return;
  if (bytes > 0)
    std::memcpy (slot_ptr (send_slot), data, bytes);
  /* A failing post or wait means that a receiver is gone.  */
  for (const gaspi_rank_t rank : ranks)
    if (post (rank, slot, status, bytes) != GASPI_SUCCESS)
      (void)check_alive (rank);
  /* The staging slot is reused by the next message.  */
  if (bytes > 0 && gaspi_wait (main_queue, 5000) != GASPI_SUCCESS)
    for (const gaspi_rank_t rank : ranks)
      (void)check_alive (rank);
}

/* Wait for the message from SENDER in SLOT.  Returns its data, or null
   with *STATUS set if SENDER failed.  */
[[nodiscard]] const char *
receive (std::size_t slot, gaspi_rank_t sender, std::uint64_t *status)
{
  const auto id = static_cast<gaspi_notification_id_t> (slot);
  liveness_probe probe (sender);
  for (unsigned attempt = 0;; ++attempt)
    {
      gaspi_notification_id_t got = 0;
      if (gaspi_notify_waitsome (coll_segment, id, 1, &got, GASPI_TEST)
          == GASPI_SUCCESS)
        {
          gaspi_notification_t value = 0;
          CAF_GASPI_CHECK (gaspi_notify_reset (coll_segment, got, &value));
          *status = value - 1;
          return slot_ptr (slot);
        }
      /* A stopped or failed sender will not send.  */
      if (const int st = image_state (sender); st != 0)
        {
          *status = static_cast<std::uint64_t> (st);
          return nullptr;
        }
      if (!probe.alive ())
        {
          *status = CAF_STAT_FAILED_IMAGE;
          return nullptr;
        }
      backoff (attempt);
    }
}

} // namespace

/* Allreduce of DATA (COUNT elements of ELEM bytes) in place over the
   images of team T.  Tree positions are image indices in T.  Returns 0,
   or CAF_STAT_STOPPED_IMAGE / CAF_STAT_FAILED_IMAGE if an image of the
   team has stopped or failed; then every remaining image returns it and
   DATA is undefined.  The status found anywhere travels up to the root
   with the partial results and back down with the broadcast, so all
   remaining images agree.  */
[[nodiscard]] int
allreduce (char *data, std::size_t count, std::size_t elem,
           const combiner &combine, const team &t)
{
  const auto n = static_cast<std::size_t> (t.size ());
  const auto me = static_cast<std::size_t> (t.index);
  if (n == 1)
    return 0;
  /* A zero-size array still synchronises, as for any collective: send
     one byte, which is not combined.  */
  static char dummy = 0;
  static const combiner none = [] (char *, const char *, std::size_t) {};
  const combiner *op = &combine;
  if (count == 0)
    {
      count = 1;
      elem = 1;
      data = &dummy;
      op = &none;
    }
  if (elem > slot_size)
    fatal ("collective on elements of %zu bytes is not supported", elem);
  const std::size_t per_chunk = slot_size / elem;

  for (std::size_t first = 0; first < count; first += per_chunk)
    {
      const std::size_t m = std::min (per_chunk, count - first);
      char *chunk = data + (first * elem);
      const std::size_t bytes = m * elem;
      std::uint64_t st = 0;

      /* Reduce towards index 0.  */
      std::size_t mask = 1;
      for (; mask < n; mask <<= 1)
        {
          if ((me & mask) != 0)
            {
              send_to ({ &t.members[me - mask], 1 }, reduce_slot (state.rank),
                       st, chunk, bytes);
              break;
            }
          if (me + mask < n)
            {
              const gaspi_rank_t child = t.members[me + mask];
              std::uint64_t cst = 0;
              const char *in = receive (reduce_slot (child), child, &cst);
              /* Failed (6001) outranks stopped (6000).  */
              if (cst != 0)
                st = std::max (st, cst);
              else if (st == 0)
                (*op) (chunk, in, m);
            }
        }
      /* Broadcast back down the same tree, with the root's status.  */
      if (me != 0)
        {
          /* The parent clears the lowest set bit of our index.  */
          const gaspi_rank_t parent = t.members[me & (me - 1)];
          std::uint64_t pst = 0;
          const char *in = receive (bcast_slot (parent), parent, &pst);
          st = pst;
          if (st == 0)
            std::memcpy (chunk, in, bytes);
        }
      std::array<gaspi_rank_t, std::numeric_limits<std::size_t>::digits>
          children{};
      std::size_t num_children = 0;
      for (mask >>= 1; mask > 0; mask >>= 1)
        if (me + mask < n && (me & mask) == 0)
          children[num_children++] = t.members[me + mask];
      send_to ({ children.data (), num_children }, bcast_slot (state.rank), st,
               chunk, st == 0 ? bytes : 0);
      if (st != 0)
        return static_cast<int> (st);
    }
  return 0;
}

namespace
{

/* Pack A, run the allreduce, unpack.  With a RESULT_IMAGE, A on the
   other images becomes undefined by the standard; like libcaf_shmem
   (and GCC's tests) we leave it unchanged there.  */
[[nodiscard]] int
collective (gfc_descriptor_t *a, const combiner &combine, int result_image)
{
  const std::size_t elem = GFC_DESCRIPTOR_SIZE (a);
  const std::size_t n = count_elements (a);
  std::vector<char> buf (std::max<std::size_t> (n * elem, 1));
  pack (a, buf.data ());
  if (const int st = allreduce (buf.data (), n, elem, combine); st != 0)
    return st;
  if (result_image != 0 && result_image != current_team->index + 1)
    return 0;
  unpack (a, buf.data ());
  return 0;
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
  const std::size_t size = GFC_DESCRIPTOR_SIZE (a);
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
          return arith<int128> (r);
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
          return arith<uint128> (r);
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

void
finish_collective (int status, int *stat, char *errmsg, size_t errmsg_len)
{
  if (status == 0)
    set_success (stat, errmsg, errmsg_len);
  else
    report_error (status, "collective subroutine: failed image in the team",
                  stat, errmsg, errmsg_len);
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
  finish_collective (
      collective (a, select_reduction (a, r, a_len), result_image), stat,
      errmsg, errmsg_len);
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
  const std::size_t size = GFC_DESCRIPTOR_SIZE (a);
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
  /* A COMPLEX function result is returned like a C _Complex value (in
     SSE registers on x86-64), not like an integer of the same size.  */
  if (type == BT_COMPLEX && size == 8)
    return by_value ? user_by_value<__complex__ float> (op)
                    : user_by_ref<__complex__ float> (op);
  if (type == BT_COMPLEX && size == 16)
    return by_value ? user_by_value<__complex__ double> (op)
                    : user_by_ref<__complex__ double> (op);
  if (type == BT_INTEGER && size == 16)
    return by_value ? user_by_value<uint128> (op) : user_by_ref<uint128> (op);
  if (type != BT_REAL && type != BT_COMPLEX)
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
  gaspi_number_t max_notifications = 0;
  CAF_GASPI_CHECK (gaspi_notification_num (&max_notifications));
  if (max_notifications < slots)
    fatal ("GPI-2 supports only %u notifications, too few for %u images",
           static_cast<unsigned> (max_notifications),
           static_cast<unsigned> (state.nranks));
  coll_base = create_segment (coll_segment, slots * slot_size,
                              GASPI_MEM_UNINITIALIZED);
}

[[nodiscard]] std::uint64_t
sum_u64 (std::uint64_t value)
{
  (void)allreduce (reinterpret_cast<char *> (&value), 1, sizeof value,
                   arith<std::uint64_t> (reduction::sum), initial_team ());
  return value;
}

[[nodiscard]] int
team_sum_i64 (const team &t, std::vector<std::int64_t> &values)
{
  return allreduce (reinterpret_cast<char *> (values.data ()), values.size (),
                    sizeof (std::int64_t),
                    arith<std::int64_t> (reduction::sum), t);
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
  finish_collective (
      collective (a, user_combiner (a, opr, opr_flags), result_image), stat,
      errmsg, errmsg_len);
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
  const std::size_t size = GFC_DESCRIPTOR_SIZE (a);
  const std::size_t n = count_elements (a);
  const bool is_source = source_image == current_team->index + 1;

  /* All images must pass A with the same shape and allocated storage.
     gfortran 16 broadcasts allocatable components one by one with the
     receiver's own (possibly unallocated) storage and never
     reallocates them, so check first and let every image report the
     same error instead of crashing or desynchronising the exchange.  */
  {
    const bool unusable
        = size == 0 || (n > 0 && GFC_DESCRIPTOR_DATA (a) == nullptr);
    /* One exchange gives everyone the size on SOURCE_IMAGE, the number
       of images with unusable storage, and the smallest and largest
       size: the sizes agree if both equal the source's.  */
    struct shape_check
    {
      std::int64_t source_size;
      std::int64_t unusable;
      std::int64_t min_size;
      std::int64_t max_size;
    };
    const auto my_size = static_cast<std::int64_t> (n);
    shape_check check{ .source_size = is_source ? my_size : 0,
                       .unusable = unusable ? 1 : 0,
                       .min_size = my_size,
                       .max_size = my_size };
    const int st
        = allreduce (reinterpret_cast<char *> (&check), 1, sizeof check,
                     [] (char *dst, const char *src, std::size_t) {
                       shape_check x{};
                       shape_check y{};
                       std::memcpy (&x, dst, sizeof x);
                       std::memcpy (&y, src, sizeof y);
                       x.source_size += y.source_size;
                       x.unusable += y.unusable;
                       x.min_size = std::min (x.min_size, y.min_size);
                       x.max_size = std::max (x.max_size, y.max_size);
                       std::memcpy (dst, &x, sizeof x);
                     });
    if (st != 0)
      {
        finish_collective (st, stat, errmsg, errmsg_len);
        return;
      }
    if (check.unusable != 0 || check.min_size != check.source_size
        || check.max_size != check.source_size)
      {
        report_error (1,
                      "CO_BROADCAST: A is not allocated, or differs in shape "
                      "from SOURCE_IMAGE (allocatable components are not "
                      "reallocated by gfortran 16)",
                      stat, errmsg, errmsg_len);
        return;
      }
  }

  /* Every element carries a flag byte, set on SOURCE_IMAGE; the
     operation keeps the values whose flag is set.  All elements of one
     image's buffer carry the same flag, so the first one decides.  */
  const std::size_t rec = size + 1;
  std::vector<char> buf (std::max<std::size_t> (n * rec, 1),
                         is_source ? 1 : 0);
  pack (a, buf.data () + 1, rec);
  const int st
      = allreduce (buf.data (), n, rec,
                   [rec] (char *dst, const char *src, std::size_t count) {
                     if (count > 0 && src[0] != 0)
                       std::memcpy (dst, src, count * rec);
                   });
  unpack (a, buf.data () + 1, rec);
  finish_collective (st, stat, errmsg, errmsg_len);
}
