/* Internal declarations of libcaf_gaspi.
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

#ifndef CAF_GASPI_H
#define CAF_GASPI_H

#include <GASPI.h>

#include <sched.h>
#include <time.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

/* The library is built with hidden visibility; only the ABI entry
   points declared in libcaf.h and the functions for GASPI programs in
   libcaf_gaspi.h are exported.  */
#pragma GCC visibility push(default)
extern "C"
{
#include "libcaf.h"
}
#include "libcaf_gaspi.h"
#pragma GCC visibility pop

namespace caf_gaspi
{

/* The GASPI segments of every image.  create_segment gives each the
   lowest free ID while the runtime starts, so they are 0, 1, ... unless
   the program had created segments of its own before (see
   runtime_state::adopted).  */
inline gaspi_segment_id_t heap_segment = 0;   /* Symmetric heap.  */
inline gaspi_segment_id_t am_segment = 0;     /* Requests (am.cc).  */
inline gaspi_segment_id_t sync_segment = 0;   /* Notifications only.  */
inline gaspi_segment_id_t coll_segment = 0;   /* Collectives.  */
inline gaspi_segment_id_t status_segment = 0; /* Image status words.  */
/* libprif_gaspi only (prif_runtime.cc).  */
inline gaspi_segment_id_t prif_heap_segment = 0;    /* prif_allocate.  */
inline gaspi_segment_id_t prif_staging_segment = 0; /* Transfers.  */

/* Create a segment of BYTES bytes on all images, store its ID in ID
   and return its local address.  */
[[nodiscard]] char *create_segment (gaspi_segment_id_t &id, std::size_t bytes,
                                    gaspi_alloc_t policy);
/* Delete the segments made by create_segment (heap.cc).  */
void delete_segments ();

/* N rounded up to a multiple of A.  */
[[nodiscard]] constexpr std::size_t
align_up (std::size_t n, std::size_t a)
{
  return (n + a - 1) / a * a;
}

/* Alignment of the data in requests and replies (am.cc, rma.cc).  */
constexpr std::size_t payload_alignment = 16;

/* Per-process runtime state.  */
struct runtime_state
{
  gaspi_rank_t rank = 0;    /* 0-based GASPI rank.  */
  gaspi_rank_t nranks = 0;  /* Number of images.  */
  bool initialized = false; /* GASPI and the heap are set up.  */
  bool started = false;     /* All images have passed _gfortran_caf_init.  */
  bool finalized = false;
  /* GASPI was already initialised when the runtime started (a GASPI
     program with a coarray part): the program terminates GASPI, unless
     the coarray part ends it with STOP.  */
  bool adopted = false;
  /* True when started by our own launcher (cafrun), which reaps the
     other images itself on error stop.  */
  bool under_cafrun = false;
  int debug = 0; /* CAF_GASPI_DEBUG.  */
  /* Random value chosen by image 1 at start-up, the same on every
     image (for RANDOM_INIT (.false., .false.)).  */
  std::uint64_t run_seed = 0;
};

extern runtime_state state;

/* Image index of this image in the initial team.  */
[[nodiscard]] inline int
initial_image_index ()
{
  return static_cast<int> (state.rank) + 1;
}

/* Set up GASPI, the heap and the progress thread, without
   synchronising (init.cc).  */
void start_runtime ();

/* Size in bytes from environment variable NAME (suffix k, M or G).  */
[[nodiscard]] std::size_t size_from_env (const char *name,
                                         std::size_t default_size);

/* Data behind a caf_token_t.  */
struct token_data
{
  void *local = nullptr;     /* Local address of the data.  */
  gaspi_offset_t offset = 0; /* Offset in heap_segment, if in_heap.  */
  bool in_heap = false;      /* Lives in the symmetric heap.  */
  bool owning = false;       /* Memory is owned by the token.  */
  /* Lock of a CRITICAL construct: its image index is one of the initial
     team, whatever team is current.  */
  bool critical = false;
  /* Token that the library hands to an accessor.  Its memory is the
     add_data of the request on the calling image; accessors use it to
     fetch values (e.g. vector subscripts) from there.  */
  bool callback = false;
  gaspi_rank_t callback_rank = 0;   /* Image owning that add_data.  */
  struct team *team = nullptr;      /* Team the coarray was allocated in.  */
  gfc_descriptor_t *desc = nullptr; /* Descriptor for arrays, or null.  */
};

[[nodiscard]] inline token_data *
to_token (caf_token_t t)
{
  return static_cast<token_data *> (t);
}

/* Array descriptors.  */

/* Number of elements of the array described by D (1 for a scalar).  */
[[nodiscard]] inline std::size_t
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

/* Bytes between consecutive elements of D for a stride of 1.

   gfortran 16 leaves the span (and the offset) of the rank-1
   descriptor it builds for each allocatable array component in
   CO_BROADCAST uninitialised (trans-array.cc, BCAST_ALLOC_COMP), so a
   span is trusted only if it is consistent: at least the element size
   and, for lower bound 1 and stride 1, with the offset -1 that every
   such descriptor made by gfortran has.  Otherwise the elements are
   taken to be contiguous.  */
[[nodiscard]] inline index_type
element_span (const gfc_descriptor_t *d)
{
  const auto elem = static_cast<index_type> (GFC_DESCRIPTOR_SIZE (d));
  if (d->span < elem)
    return elem;
  if (GFC_DESCRIPTOR_RANK (d) == 1 && d->dim[0].lower_bound == 1
      && d->dim[0]._stride == 1 && d->offset != static_cast<std::size_t> (-1))
    return elem;
  return d->span;
}

/* Call F with the address of every element of D in array element order.
 */
template <typename F>
void
for_each_element (const gfc_descriptor_t *d, F f)
{
  char *base = static_cast<char *> (d->base_addr);
  const int rank = GFC_DESCRIPTOR_RANK (d);
  if (rank == 0)
    {
      f (base);
      return;
    }
  const index_type span = element_span (d);
  std::array<index_type, GFC_MAX_DIMENSIONS> extent{};
  std::array<index_type, GFC_MAX_DIMENSIONS> stride{};
  const auto r = static_cast<std::size_t> (rank);
  for (std::size_t i = 0; i < r; ++i)
    {
      extent[i] = GFC_DESCRIPTOR_EXTENT (d, i);
      stride[i] = d->dim[i]._stride * span;
    }
  /* Zero if any extent is not positive.  */
  const std::size_t n = count_elements (d);
  for (std::size_t k = 0; k < n; ++k)
    {
      /* Element K's position, from its linear index.  Carrying a
         multi-index from one element to the next (an odometer) is
         faster, but nvc++ 24.1 at -O2 miscompiles every variant of it
         tried (the last element is read one stride too far).  */
      index_type off = 0;
      std::size_t q = k;
      for (std::size_t i = 0; i < r; ++i)
        {
          const auto e = static_cast<std::size_t> (extent[i]);
          off += static_cast<index_type> (q % e) * stride[i];
          q /= e;
        }
      f (base + off);
    }
}

/* True if the elements of D lie one after the other in memory, in
   array element order.  */
[[nodiscard]] inline bool
is_contiguous (const gfc_descriptor_t *d)
{
  if (GFC_DESCRIPTOR_RANK (d) == 0)
    return true;
  if (element_span (d) != static_cast<index_type> (GFC_DESCRIPTOR_SIZE (d)))
    return false;
  index_type expected = 1;
  for (int i = 0; i < GFC_DESCRIPTOR_RANK (d); ++i)
    {
      if (d->dim[i]._stride != expected)
        return false;
      expected *= GFC_DESCRIPTOR_EXTENT (d, i);
    }
  return true;
}

/* Copy the elements of D, in array element order, to OUT, STRIDE bytes
   apart (0: one after the other).  */
inline void
pack (const gfc_descriptor_t *d, char *out, std::size_t stride = 0)
{
  const std::size_t elem = GFC_DESCRIPTOR_SIZE (d);
  const std::size_t step = stride != 0 ? stride : elem;
  const std::size_t n = count_elements (d);
  if (n == 0 || elem == 0)
    return;
  if (!is_contiguous (d))
    {
      for_each_element (d, [&] (const char *p) {
        std::memcpy (out, p, elem);
        out += step;
      });
      return;
    }
  const char *in = static_cast<const char *> (d->base_addr);
  if (step == elem)
    std::memcpy (out, in, n * elem);
  else
    for (std::size_t k = 0; k < n; ++k)
      std::memcpy (out + (k * step), in + (k * elem), elem);
}

/* The inverse of pack: copy from IN to the elements of D.  */
inline void
unpack (const gfc_descriptor_t *d, const char *in, std::size_t stride = 0)
{
  const std::size_t elem = GFC_DESCRIPTOR_SIZE (d);
  const std::size_t step = stride != 0 ? stride : elem;
  const std::size_t n = count_elements (d);
  if (n == 0 || elem == 0)
    return;
  if (!is_contiguous (d))
    {
      for_each_element (d, [&] (char *p) {
        std::memcpy (p, in, elem);
        in += step;
      });
      return;
    }
  char *out = static_cast<char *> (d->base_addr);
  if (step == elem)
    std::memcpy (out, in, n * elem);
  else
    for (std::size_t k = 0; k < n; ++k)
      std::memcpy (out + (k * elem), in + (k * step), elem);
}

/* Make D describe a contiguous array of ELEM-byte elements with the
   given bounds.  */
inline void
set_contiguous (gfc_descriptor_t *d, int rank, const index_type *lb,
                const index_type *ub, std::size_t elem)
{
  index_type stride = 1;
  index_type offset = 0;
  for (int i = 0; i < rank; ++i)
    {
      d->dim[i].lower_bound = lb[i];
      d->dim[i]._ubound = ub[i];
      d->dim[i]._stride = stride;
      offset -= lb[i] * stride;
      stride *= std::max<index_type> (ub[i] - lb[i] + 1, 0);
    }
  d->offset = static_cast<std::size_t> (offset);
  d->span = static_cast<index_type> (elem);
  d->dtype.rank = static_cast<signed char> (rank);
}

/* Teams (teams.cc).  A team lists its images' GASPI ranks in image
   index order.  Image indices in coindexed references, image control
   statements and collectives are relative to the current team.  */
struct team
{
  team *parent = nullptr;    /* Set by CHANGE TEAM; null for the initial.  */
  team *formed_in = nullptr; /* Team current at FORM TEAM.  */
  int number = -1;           /* Team number; -1 for the initial team.  */
  std::vector<gaspi_rank_t> members;
  int index = 0; /* 0-based index of this image.  */
  /* All teams formed by the same FORM TEAM: number -> members.  */
  std::shared_ptr<const std::map<int, std::vector<gaspi_rank_t>>> siblings;
  /* Teams most recently formed by FORM TEAM in this team.  */
  std::shared_ptr<const std::map<int, std::vector<gaspi_rank_t>>> children;
  /* Coarrays allocated while this team was current.  */
  std::vector<token_data *> allocated;
  /* Barriers entered over these members (see team_sync), set on the
     first barrier.  */
  mutable std::atomic<std::uint64_t> *barriers_entered = nullptr;
  mutable std::uint64_t members_key = 0;

  [[nodiscard]] int
  size () const
  {
    return static_cast<int> (members.size ());
  }
};

extern team *current_team;
[[nodiscard]] team &initial_team ();
void teams_init ();
/* Rank of image IMAGE_INDEX (1-based) of T; false if out of range.  */
[[nodiscard]] inline bool
team_rank (const team &t, int image_index, gaspi_rank_t *rank)
{
  if (image_index < 1 || image_index > t.size ())
    return false;
  *rank = t.members[static_cast<std::size_t> (image_index - 1)];
  return true;
}
/* Team selected by a TEAM= or TEAM_NUMBER= specifier (either may be
   null), or the current team; null if there is no such team.  */
[[nodiscard]] const team *select_team (const caf_team_t *team_var,
                                       const int *team_number);

/* Synchronisation (sync.cc).  */
void sync_init ();
/* Complete the requests posted by the application thread.  Requests to
   images that have failed may complete with an error; that is not
   fatal.  */
void wait_all_queues ();
/* Post a request with POST (a GASPI call), first completing the
   requests already in the queue if it is full.  */
template <typename Post>
[[nodiscard]] gaspi_return_t
post_request (Post post)
{
  for (;;)
    {
      const gaspi_return_t ret = post ();
      if (ret != GASPI_QUEUE_FULL)
        return ret;
      wait_all_queues ();
    }
}
/* Barrier over all images, for start-up.  */
void barrier_all ();
/* Barrier over the images of T (dissemination, log2 n rounds).
   Returns 0, CAF_STAT_STOPPED_IMAGE or CAF_STAT_FAILED_IMAGE.  */
[[nodiscard]] int team_sync (const team &t);
/* Synchronise with PARTNERS (SYNC IMAGES: pairwise, notification
   based).  Returns 0, CAF_STAT_STOPPED_IMAGE or CAF_STAT_FAILED_IMAGE.  */
[[nodiscard]] int pairwise_sync (const std::vector<gaspi_rank_t> &partners);
/* Report the result of team_sync or pairwise_sync through
   STAT/ERRMSG.  */
void finish_sync (int result, const char *what, int *stat, char *errmsg,
                  size_t errmsg_len);
/* The same for an implicit synchronisation, which reports a stopped or
   failed image only if STAT is present.  */
inline void
finish_sync_if_stat (int result, const char *what, int *stat, char *errmsg,
                     size_t errmsg_len)
{
  finish_sync (stat != nullptr ? result : 0, what, stat, errmsg, errmsg_len);
}

/* Error handling (error.cc).  */
[[noreturn]] void fatal (const char *fmt, ...)
    __attribute__ ((format (printf, 1, 2)));
void check_gaspi (gaspi_return_t ret, const char *what);
void report_error (int code, const char *msg, int *stat, char *errmsg,
                   std::size_t errmsg_len);
/* The same with a printf-style message.  */
void report_errorf (int code, int *stat, char *errmsg, std::size_t errmsg_len,
                    const char *fmt, ...)
    __attribute__ ((format (printf, 5, 6)));
void set_success (int *stat, char *errmsg, std::size_t errmsg_len);
[[noreturn]] void terminate_all (int exit_code);

/* Symmetric heap (heap.cc).  */
void heap_init (std::size_t bytes);
void heap_finalize ();
/* Returns false if the heap is exhausted.  */
[[nodiscard]] bool heap_alloc (std::size_t bytes, gaspi_offset_t *offset);
void heap_free (gaspi_offset_t offset);
/* Size of this image's heap in bytes.  */
[[nodiscard]] std::size_t heap_bytes ();
/* Size of the heap, bytes allocated (including alignment) and the most
   that have been allocated at any time (for query.cc).  */
struct heap_usage
{
  std::size_t size;
  std::size_t in_use;
  std::size_t peak;
};
[[nodiscard]] heap_usage heap_stats ();
/* Base address of this image's heap (heap.cc).  */
extern char *heap_base;
[[nodiscard]] inline void *
heap_address (gaspi_offset_t offset)
{
  return heap_base + offset;
}
/* If P points into the heap, store its offset and return true.  */
[[nodiscard]] bool heap_contains (const void *p, gaspi_offset_t *offset);
/* The data of TOKEN, which must live in the symmetric heap; WHAT names
   the object in the error message otherwise.  */
[[nodiscard]] inline const token_data &
heap_token (caf_token_t token, const char *what)
{
  const token_data *t = to_token (token);
  if (t == nullptr || !t->in_heap)
    fatal ("%s outside the symmetric heap", what);
  return *t;
}
/* GASPI atomics on the 64-bit word at OFF in the heap of RANK; both
   return the previous value, or nothing if RANK has failed.  */
[[nodiscard]] std::optional<gaspi_atomic_value_t>
heap_fetch_add (gaspi_offset_t off, gaspi_rank_t rank,
                gaspi_atomic_value_t add);
[[nodiscard]] std::optional<gaspi_atomic_value_t>
heap_compare_swap (gaspi_offset_t off, gaspi_rank_t rank,
                   gaspi_atomic_value_t expect, gaspi_atomic_value_t desired);
/* The same on the 64-bit word at OFF of segment SEG (heap_segment or
   one of PRIF's segments).  */
[[nodiscard]] std::optional<gaspi_atomic_value_t>
segment_fetch_add (gaspi_segment_id_t seg, gaspi_offset_t off,
                   gaspi_rank_t rank, gaspi_atomic_value_t add);
[[nodiscard]] std::optional<gaspi_atomic_value_t>
segment_compare_swap (gaspi_segment_id_t seg, gaspi_offset_t off,
                      gaspi_rank_t rank, gaspi_atomic_value_t expect,
                      gaspi_atomic_value_t desired);

/* Compiler-generated accessors (accessor.cc).  */
using accessor_t
    = void (*) (void *, const int *, void **, int32_t *, void *, caf_token_t,
                const size_t, size_t *, const size_t *);
[[nodiscard]] accessor_t get_accessor (int index);

/* Active messages (am.cc).  A request is a byte payload that is
   executed by a handler on the target image, which answers with a byte
   reply.  Requests to the calling image run the handler directly.  */
enum class am_kind : std::uint32_t
{
  get = 1,
  send = 2,
  is_present = 3,
  shutdown = 4,
  barrier_query = 5
};

/* Allocator whose value-initialisation does nothing: growing a buffer
   that is about to be overwritten does not zero it first.  */
template <typename T> struct default_init_allocator : std::allocator<T>
{
  template <typename U> struct rebind
  {
    using other = default_init_allocator<U>;
  };
  using std::allocator<T>::allocator;
  template <typename U>
  void
  construct (U *p) noexcept
  {
    ::new (static_cast<void *> (p)) U;
  }
  template <typename U, typename... Args>
  void
  construct (U *p, Args &&...args)
  {
    ::new (static_cast<void *> (p)) U (std::forward<Args> (args)...);
  }
};

using am_buffer = std::vector<char, default_init_allocator<char>>;

void am_init ();
void am_finalize ();
/* A reply: HEAD followed by TAIL_SIZE bytes at TAIL (e.g. a getter's
   result, sent without copying it into HEAD first).  OWNED, if set, is
   freed with the reply.  */
struct am_reply
{
  am_buffer head;
  const char *tail = nullptr;
  std::size_t tail_size = 0;
  std::unique_ptr<char, decltype (&std::free)> owned{ nullptr, &std::free };

  am_reply () = default;
  am_reply (am_buffer b) : head (std::move (b)) {}

  [[nodiscard]] std::size_t
  size () const
  {
    return head.size () + tail_size;
  }

  /* The whole reply as one buffer.  */
  [[nodiscard]] am_buffer
  flatten () &&
  {
    if (tail_size > 0)
      head.insert (head.end (), tail, tail + tail_size);
    tail = nullptr;
    tail_size = 0;
    owned.reset ();
    return std::move (head);
  }
};

/* Called with the reply while it is still in the communication buffer,
   to use it without copying it out first.  */
using reply_view = std::function<void (const char *, std::size_t)>;

/* Send PAYLOAD, followed by TAIL_SIZE bytes at TAIL, to RANK, run the
   handler for KIND there, return the reply.  PAYLOAD's size must be a
   multiple of payload_alignment when there is a tail.  The handler may
   overwrite PAYLOAD when RANK is this image.  With VIEW, a reply that
   arrives in one part is passed to it in place and the returned buffer
   is empty; a larger one is returned and not passed.  If the target
   image has failed: with STATUS, set it to CAF_STAT_FAILED_IMAGE and
   return an empty reply; without, terminate with an error.  A stopped
   image is still served (F2023 5.3.7, NOTE 2).  */
[[nodiscard]] am_buffer am_call (gaspi_rank_t rank, am_kind kind,
                                 am_buffer &payload, int *status = nullptr,
                                 const char *tail = nullptr,
                                 std::size_t tail_size = 0,
                                 const reply_view *view = nullptr);
/* Handler for one request, defined in rma.cc.  PAYLOAD is writable and
   aligned to payload_alignment.  */
[[nodiscard]] am_reply am_handle (am_kind kind, int caller_image,
                                  char *payload, std::size_t size);
/* Reply to a barrier_query request (sync.cc).  */
[[nodiscard]] am_buffer handle_barrier_query (const char *payload,
                                              std::size_t size);

/* Queue used by the application thread.  */
inline gaspi_queue_id_t main_queue = 0;
/* Queue used by the progress thread.  Both are 0 and 1 unless GASPI was
   adopted; then the runtime creates queues of its own (init.cc).  */
inline gaspi_queue_id_t progress_queue = 1;

/* Back off in a polling loop: nothing for the first SPIN attempts, then
   yield, and from attempt YIELD on sleep for 20 us.  GPI-2 busy-polls in
   blocking calls; images waiting in a barrier would then take the CPU
   from the images doing work whenever there are more threads than
   cores.  */
inline void
backoff (unsigned attempt, unsigned spin = 64, unsigned yield = 2048)
{
  if (attempt < spin)
    return;
  if (attempt < yield)
    sched_yield ();
  else
    {
      const timespec pause{ .tv_sec = 0, .tv_nsec = 20000 };
      nanosleep (&pause, nullptr);
    }
}

/* Call OP (a GASPI call taking a timeout) until it completes, polling
   with backoff.  */
template <typename Op>
gaspi_return_t
wait_with_backoff (Op op)
{
  for (unsigned i = 0;; ++i)
    {
      const gaspi_return_t ret = op (GASPI_TEST);
      if (ret != GASPI_TIMEOUT)
        return ret;
      backoff (i, 64, 1024);
    }
}

/* Image status (status.cc).  */
void status_init ();
/* 0 if RANK is running, else CAF_STAT_STOPPED_IMAGE or
   CAF_STAT_FAILED_IMAGE.  */
[[nodiscard]] int image_state (gaspi_rank_t rank);
/* Ping RANK; mark it failed and return false if it does not answer.  */
[[nodiscard]] bool check_alive (gaspi_rank_t rank);
/* After a request of ours completed with an error: true if a peer that
   GPI-2 marks as unreachable has failed (the error is then expected).  */
[[nodiscard]] bool unreachable_peer_failed ();
[[nodiscard]] bool any_failed ();
void announce_stopped ();
void wait_all_terminated ();

/* For loops that wait for RANK: pings it at most once a second.  */
class liveness_probe
{
public:
  explicit liveness_probe (gaspi_rank_t rank) : rank_ (rank) {}

  /* False once RANK is found to have failed.  */
  [[nodiscard]] bool
  alive ()
  {
    const auto now = std::chrono::steady_clock::now ();
    if (now - last_check_ <= std::chrono::seconds (1))
      return true;
    last_check_ = now;
    return check_alive (rank_);
  }

private:
  gaspi_rank_t rank_;
  std::chrono::steady_clock::time_point last_check_
      = std::chrono::steady_clock::now ();
};

/* Collectives (collectives.cc).  */
void collectives_init ();
/* Combine COUNT elements: DST = op (DST, SRC).  */
using combiner
    = std::function<void (char *dst, const char *src, std::size_t count)>;
/* Allreduce of DATA (COUNT elements of ELEM bytes) in place over team
   T, COMBINE called once per chunk.  Returns 0, or
   CAF_STAT_STOPPED_IMAGE / CAF_STAT_FAILED_IMAGE.  */
[[nodiscard]] int allreduce (char *data, std::size_t count, std::size_t elem,
                             const combiner &combine,
                             const team &t = *current_team);
/* Sum of VALUE over all images; every image must call it.  */
[[nodiscard]] std::uint64_t sum_u64 (std::uint64_t value);
/* Element-wise sum of VALUES over T, in place.  Returns 0,
   CAF_STAT_STOPPED_IMAGE or CAF_STAT_FAILED_IMAGE.  */
[[nodiscard]] int team_sum_i64 (const team &t,
                                std::vector<std::int64_t> &values);

} // namespace caf_gaspi

#define CAF_GASPI_CHECK(call) ::caf_gaspi::check_gaspi ((call), #call)

#endif /* CAF_GASPI_H */
