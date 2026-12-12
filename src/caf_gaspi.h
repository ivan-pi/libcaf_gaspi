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

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

/* The library is built with hidden visibility; only the ABI entry
   points declared in libcaf.h are exported.  */
#pragma GCC visibility push(default)
extern "C"
{
#include "libcaf.h"
}
#pragma GCC visibility pop

namespace caf_gaspi
{

/* Segment that holds the symmetric heap of every image.  */
constexpr gaspi_segment_id_t heap_segment = 0;
/* Segment 1 is used by am.cc.  Segment for SYNC IMAGES notifications;
   notification id = rank of the notifying image.  */
constexpr gaspi_segment_id_t sync_segment = 2;

/* Per-process runtime state.  */
struct runtime_state
{
  gaspi_rank_t rank = 0;    /* 0-based GASPI rank.  */
  gaspi_rank_t nranks = 0;  /* Number of images.  */
  bool initialized = false; /* GASPI and the heap are set up.  */
  bool started = false;     /* All images have passed _gfortran_caf_init.  */
  bool finalized = false;
  /* True when started by our own launcher (cafrun), which reaps the
     other images itself on error stop.  */
  bool under_cafrun = false;
  int debug = 0; /* CAF_GASPI_DEBUG.  */
  /* Random value chosen by image 1 at start-up, the same on every
     image (for RANDOM_INIT (.false., .false.)).  */
  std::uint64_t run_seed = 0;
};

extern runtime_state state;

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
  std::size_t size = 0;      /* Size in bytes.  */
  gaspi_offset_t offset = 0; /* Offset in heap_segment, if in_heap.  */
  bool in_heap = false;      /* Lives in the symmetric heap.  */
  bool owning = false;       /* Memory is owned by the token.  */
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
  const index_type span
      = d->span != 0 ? d->span
                     : static_cast<index_type> (GFC_DESCRIPTOR_SIZE (d));
  std::array<index_type, GFC_MAX_DIMENSIONS> extent{};
  std::array<index_type, GFC_MAX_DIMENSIONS> stride{};
  const auto r = static_cast<std::size_t> (rank);
  for (std::size_t i = 0; i < r; ++i)
    {
      extent[i] = d->dim[i]._ubound + 1 - d->dim[i].lower_bound;
      stride[i] = d->dim[i]._stride * span;
      if (extent[i] <= 0)
        return;
    }
  std::size_t n = 1;
  for (std::size_t i = 0; i < r; ++i)
    n *= static_cast<std::size_t> (extent[i]);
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

  int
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
/* Synchronise the images of T.  */
void team_barrier (const team &t);
/* Barrier over the images of T (dissemination, log2 n rounds).
   Returns 0, CAF_STAT_STOPPED_IMAGE or CAF_STAT_FAILED_IMAGE.  */
[[nodiscard]] int team_sync (const team &t);
/* Report the result of pairwise_sync through STAT/ERRMSG.  */
void finish_sync (int result, const char *what, int *stat, char *errmsg,
                  size_t errmsg_len);
/* Synchronise with PARTNERS (pairwise, notification based).  Returns 0,
   CAF_STAT_STOPPED_IMAGE or CAF_STAT_FAILED_IMAGE.  CHANNEL separates
   SYNC IMAGES (0) from SYNC ALL / SYNC TEAM (1).  */
[[nodiscard]] int pairwise_sync (const std::vector<gaspi_rank_t> &partners,
                                 int channel);

/* Error handling (error.cc).  */
[[noreturn]] void fatal (const char *fmt, ...)
    __attribute__ ((format (printf, 1, 2)));
[[noreturn]] void not_implemented (const char *what);
void check_gaspi (gaspi_return_t ret, const char *what);
void report_error (int code, const char *msg, int *stat, char *errmsg,
                   std::size_t errmsg_len);
void set_success (int *stat, char *errmsg, std::size_t errmsg_len);
[[noreturn]] void terminate_all (int exit_code);

/* Symmetric heap (heap.cc).  */
void heap_init (std::size_t bytes);
void heap_finalize ();
/* Returns false if the heap is exhausted.  */
[[nodiscard]] bool heap_alloc (std::size_t bytes, gaspi_offset_t *offset);
void heap_free (gaspi_offset_t offset);
/* Base address of this image's heap (heap.cc).  */
extern char *heap_base;
[[nodiscard]] inline void *
heap_address (gaspi_offset_t offset)
{
  return heap_base + offset;
}
/* If P points into the heap, store its offset and return true.  */
[[nodiscard]] bool heap_contains (const void *p, gaspi_offset_t *offset);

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
  shutdown = 4
};

using am_buffer = std::vector<char>;

void am_init ();
void am_finalize ();
/* Send PAYLOAD to RANK, run the handler for KIND there, return the
   reply.  */
/* If the target image has stopped or failed: with STATUS, set it to
   CAF_STAT_STOPPED_IMAGE / CAF_STAT_FAILED_IMAGE and return an empty
   reply; without, terminate with an error.  */
[[nodiscard]] am_buffer am_call (gaspi_rank_t rank, am_kind kind,
                                 const am_buffer &payload,
                                 int *status = nullptr);
/* Handler for one request, defined in rma.cc.  PAYLOAD is writable and
   16-byte aligned.  */
[[nodiscard]] am_buffer am_handle (am_kind kind, int caller_image,
                                   char *payload, std::size_t size);

/* Queue used by the application thread.  */
constexpr gaspi_queue_id_t main_queue = 0;
/* Queue used by the progress thread.  */
constexpr gaspi_queue_id_t progress_queue = 1;

/* Call OP (a GASPI call taking a timeout) until it completes.  GPI-2
   busy-polls in blocking calls; images waiting in a barrier would then
   take the CPU from the images doing work whenever there are more
   threads than cores.  Poll briefly, then yield, then sleep.  */
template <typename Op>
gaspi_return_t
wait_with_backoff (Op op)
{
  for (unsigned i = 0;; ++i)
    {
      const gaspi_return_t ret = op (GASPI_TEST);
      if (ret != GASPI_TIMEOUT)
        return ret;
      if (i < 64)
        continue;
      if (i < 1024)
        sched_yield ();
      else
        {
          const timespec pause{ .tv_sec = 0, .tv_nsec = 20000 };
          nanosleep (&pause, nullptr);
        }
    }
}

/* Image status (status.cc).  */
void status_init ();
/* 0 if RANK is running, else CAF_STAT_STOPPED_IMAGE or
   CAF_STAT_FAILED_IMAGE.  */
[[nodiscard]] int image_state (gaspi_rank_t rank);
/* Ping RANK; mark it failed and return false if it does not answer.  */
[[nodiscard]] bool check_alive (gaspi_rank_t rank);
[[nodiscard]] bool any_failed ();
void announce_stopped ();
void wait_all_terminated ();

/* Synchronisation helpers (sync.cc).  */
void sync_init ();

/* Collectives (collectives.cc).  */
void collectives_init ();
/* Sum of VALUE over all images; every image must call it.  */
[[nodiscard]] std::uint64_t sum_u64 (std::uint64_t value);
/* Barrier and element-wise sum over the images of team T.  */
/* Returns 0, CAF_STAT_STOPPED_IMAGE or CAF_STAT_FAILED_IMAGE.  */
[[nodiscard]] int team_allreduce_barrier (const team &t);
/* Element-wise sum of VALUES over T, in place.  Returns 0 or
   CAF_STAT_FAILED_IMAGE.  */
[[nodiscard]] int team_sum_i64 (const team &t,
                                std::vector<std::int64_t> &values);
void wait_all_queues ();
void barrier_all ();

} // namespace caf_gaspi

#define CAF_GASPI_CHECK(call) ::caf_gaspi::check_gaspi ((call), #call)

#endif /* CAF_GASPI_H */
