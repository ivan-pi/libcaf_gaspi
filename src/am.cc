/* Active messages: requests executed on another image.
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

/* Protocol.  Every image owns segment am_segment, split in three areas
   of buffer_size bytes each:

     area 0  client area of the application thread: outgoing requests
             and the replies to them
     area 1  client area of the progress thread, for requests that an
             accessor makes while it is being served (e.g. to fetch a
             vector subscript from the calling image)
     area 2  server area: incoming request header, payload and reply

   To call image T, a thread writes the payload at offset header_bytes
   of its client area and the header at offset 0, then sends the first
   header_bytes bytes with gaspi_passive_send.  The progress thread of T
   receives them with gaspi_passive_receive, fetches the payload with
   gaspi_read, runs the handler and writes the reply into the caller's
   client area with gaspi_write_notify, using the reply notification id
   of that area.  A payload that fits into the message after the header
   (most scalar accesses) travels there instead, which saves the
   gaspi_read and with it one network round trip.  Each client area has
   at most one request in flight; the progress thread serves one
   request at a time.

   Callbacks.  While T serves a request from image C, the accessor may
   make a request to C (e.g. for a vector subscript that lives there).
   Such a callback does not go to C's progress thread, which may itself
   be busy serving a request from T and waiting for T: both would wait
   for ever.  It is written instead, header and payload, into the reply
   region of C's pending request, with the callback notification id of
   that area.  The thread of C that waits for the reply serves it and
   writes the answer into T's client area 1.  A callback cannot make
   further requests.

   Every request carries a sequence number that its reply echoes, so
   that a late reply to a request that was given up (its target was
   found to have failed) is not taken for the reply to a later one.  */

#include "caf_gaspi.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <mutex>
#include <thread>

namespace caf_gaspi
{

namespace
{

constexpr std::size_t server_area = 2;
constexpr std::size_t header_bytes = 256;
constexpr std::size_t default_buffer_size = std::size_t{ 16 } << 20;

struct am_header
{
  std::uint32_t kind;
  std::int32_t caller_image;
  /* Notification id for the reply in the caller's segment; the id for
     callbacks is one more.  */
  std::uint32_t reply_notification;
  std::uint32_t flags; /* flag_assembled, flag_inline.  */
  std::uint64_t sequence;
  std::uint64_t payload_offset; /* In the caller's segment.  */
  std::uint64_t payload_size;
  std::uint64_t reply_offset;   /* In the caller's segment.  */
  std::uint64_t reply_capacity; /* Bytes available there.  */
  std::uint64_t reserved;
};
static_assert (sizeof (am_header) <= header_bytes);
/* Handlers need an aligned payload, also behind the header.  */
static_assert (sizeof (am_header) % payload_alignment == 0);

/* The request's payload was sent before in part_append messages.  */
constexpr std::uint32_t flag_assembled = 1;
/* The payload follows the header in the passive message.  */
constexpr std::uint32_t flag_inline = 2;
constexpr std::size_t inline_capacity = header_bytes - sizeof (am_header);

/* Internal message kinds for transfers larger than the buffers.  */
constexpr auto part_append = static_cast<am_kind> (100);
constexpr auto part_fetch = static_cast<am_kind> (101);

/* Reply layout: total length, length of this part, the request's
   sequence number, then the part's bytes.  */
struct reply_header
{
  std::uint64_t total;
  std::uint64_t length;
  std::uint64_t sequence;
  std::uint64_t reserved;
};
static_assert (sizeof (reply_header) % payload_alignment == 0);

[[nodiscard]] constexpr gaspi_notification_id_t
reply_note (std::size_t area)
{
  return static_cast<gaspi_notification_id_t> (2 * area);
}

/* State of the requests from one client: a payload being assembled
   from parts and a reply being fetched in parts.  */
struct request_state
{
  am_buffer assembling;
  am_buffer pending;
};

std::size_t buffer_size = 0;
char *segment_base = nullptr;
/* Never destroyed: the program may exit (ERROR STOP, runtime errors)
   while the thread still runs, and destroying a joinable std::thread
   calls std::terminate.  */
std::thread *progress_thread = nullptr;
/* Serialises application threads (e.g. OpenMP) using area 0.  */
std::mutex client_mutex;
thread_local bool on_progress_thread = false;
/* Sequence numbers of the client areas (area 0 under client_mutex,
   area 1 on the progress thread only).  */
std::array<std::uint64_t, 2> next_sequence{};
/* Progress thread only: per client (calling image and area).  */
std::vector<request_state> clients;
/* Callbacks served while waiting, per client area.  */
std::array<request_state, 2> callbacks;

/* The request the progress thread is serving, while it runs the
   handler.  */
struct serving_context
{
  gaspi_rank_t caller;
  const am_header *hdr;
};
thread_local const serving_context *serving = nullptr;
/* True while this thread serves a callback.  */
thread_local bool in_callback = false;

/* Thrown inside am_call when the target image is found to have
   failed.  */
struct target_failed
{
};

[[nodiscard]] std::size_t
area_offset (std::size_t area)
{
  return area * buffer_size;
}

[[nodiscard]] gaspi_rank_t
rank_of_image (std::int32_t image)
{
  return static_cast<gaspi_rank_t> (image - 1);
}

/* CAF_GASPI_BUFFER_SIZE is an internal knob for testing the splitting
   of large transfers, not a documented option.  */
[[nodiscard]] std::size_t
buffer_size_from_env ()
{
  const std::size_t n
      = size_from_env ("CAF_GASPI_BUFFER_SIZE", default_buffer_size);
  if (n < 4 * header_bytes)
    fatal ("CAF_GASPI_BUFFER_SIZE is too small");
  return align_up (n, 64);
}

/* Complete the requests in QUEUE.  False if PEER, whom they concern,
   is found to have failed meanwhile.  */
[[nodiscard]] bool
complete (gaspi_queue_id_t queue, gaspi_rank_t peer)
{
  for (;;)
    {
      const gaspi_return_t ret = gaspi_wait (queue, 1000);
      if (ret == GASPI_SUCCESS)
        return true;
      if (ret == GASPI_TIMEOUT)
        {
          if (!check_alive (peer))
            return false;
          continue;
        }
      /* An error completion: a request to an image that died, PEER or
         another one; gaspi_wait stops at it, so wait again.  */
      if (!unreachable_peer_failed ())
        check_gaspi (ret, "gaspi_wait");
      if (image_state (peer) == CAF_STAT_FAILED_IMAGE)
        return false;
    }
}

/* Post a request to PEER on QUEUE with POST (a GASPI call taking a
   timeout).  False if PEER is found to have failed.  */
template <typename Post>
[[nodiscard]] bool
post_to (gaspi_queue_id_t queue, gaspi_rank_t peer, Post post)
{
  for (;;)
    {
      const gaspi_return_t ret = post (gaspi_timeout_t{ 1000 });
      if (ret == GASPI_SUCCESS)
        return true;
      if (ret == GASPI_QUEUE_FULL)
        {
          if (!complete (queue, peer))
            return false;
          continue;
        }
      if (!check_alive (peer))
        return false;
      if (ret != GASPI_TIMEOUT)
        check_gaspi (ret, "posting a request");
    }
}

/* Write BYTES from LOCAL_OFFSET of our segment to REMOTE_OFFSET of
   PEER's, with notification NOTE, and complete the write.  False if
   PEER is found to have failed.  */
[[nodiscard]] bool
write_to (gaspi_queue_id_t queue, gaspi_rank_t peer, std::size_t local_offset,
          std::uint64_t remote_offset, std::size_t bytes,
          gaspi_notification_id_t note)
{
  return post_to (queue, peer,
                  [&] (gaspi_timeout_t t) {
                    return gaspi_write_notify (am_segment, local_offset, peer,
                                               am_segment, remote_offset,
                                               bytes, note, 1, queue, t);
                  })
         && complete (queue, peer);
}

/* Send a part (LENGTH bytes at DATA, then TAIL_LENGTH bytes at TAIL)
   of the reply of TOTAL bytes to request HDR, staged at STAGE_OFFSET of
   our segment.  */
[[nodiscard]] bool
send_part (gaspi_queue_id_t queue, std::size_t stage_offset,
           const am_header &hdr, std::uint64_t total, const char *data,
           std::uint64_t length, const char *tail = nullptr,
           std::uint64_t tail_length = 0)
{
  char *stage = segment_base + stage_offset;
  const reply_header rh{ .total = total,
                         .length = length + tail_length,
                         .sequence = hdr.sequence,
                         .reserved = 0 };
  std::memcpy (stage, &rh, sizeof rh);
  if (length > 0)
    std::memcpy (stage + sizeof rh, data, length);
  if (tail_length > 0)
    std::memcpy (stage + sizeof rh + length, tail, tail_length);
  return write_to (
      queue, rank_of_image (hdr.caller_image), stage_offset, hdr.reply_offset,
      sizeof rh + length + tail_length,
      static_cast<gaspi_notification_id_t> (hdr.reply_notification));
}

/* Serve request HDR with PAYLOAD for a client in state CLIENT.  SEND
   (total, data, length, tail, tail_length) sends a part of the reply, of
   at most ROOM bytes; what does not fit is kept for part_fetch
   requests.  */
template <typename Send>
void
dispatch (const am_header &hdr, char *payload, request_state &client,
          std::size_t room, Send send)
{
  const auto kind = static_cast<am_kind> (hdr.kind);
  if (kind == part_append)
    {
      client.assembling.insert (client.assembling.end (), payload,
                                payload + hdr.payload_size);
      (void)send (0, nullptr, 0, nullptr, 0);
      return;
    }
  if (kind == part_fetch)
    {
      std::uint64_t offset = 0;
      std::memcpy (&offset, payload, sizeof offset);
      const am_buffer &r = client.pending;
      if (offset > r.size ())
        fatal ("malformed reply request from image %d", hdr.caller_image);
      const std::size_t n = std::min (room, r.size () - offset);
      (void)send (r.size (), r.data () + offset, n, nullptr, 0);
      if (offset + n == r.size ())
        client.pending = am_buffer ();
      return;
    }
  am_reply reply;
  if ((hdr.flags & flag_assembled) != 0)
    {
      /* vector storage is suitably aligned for the handler.  */
      am_buffer whole = std::move (client.assembling);
      client.assembling = am_buffer ();
      reply = am_handle (kind, hdr.caller_image, whole.data (), whole.size ());
    }
  else
    reply = am_handle (kind, hdr.caller_image, payload, hdr.payload_size);
  if (reply.size () <= room)
    {
      /* One part: head and tail straight into the staging area.  */
      (void)send (reply.size (), reply.head.data (), reply.head.size (),
                  reply.tail, reply.tail_size);
      return;
    }
  am_buffer whole = std::move (reply).flatten ();
  const std::size_t first = std::min (room, whole.size ());
  if (send (whole.size (), whole.data (), first, nullptr, 0)
      && first < whole.size ())
    client.pending = std::move (whole);
}

void
serve ()
{
  on_progress_thread = true;
  const std::size_t server_offset = area_offset (server_area);
  char *server = segment_base + server_offset;
  for (;;)
    {
      gaspi_rank_t from = 0;
      if (const gaspi_return_t ret = gaspi_passive_receive (
              am_segment, server_offset, &from, header_bytes, GASPI_BLOCK);
          ret != GASPI_SUCCESS)
        {
          /* The sender died while its message was on the way.  */
          if (!unreachable_peer_failed ())
            check_gaspi (ret, "gaspi_passive_receive");
          continue;
        }
      am_header hdr{};
      std::memcpy (&hdr, server, sizeof hdr);
      const auto kind = static_cast<am_kind> (hdr.kind);
      if (kind == am_kind::shutdown)
        return;
      /* After FAIL IMAGE this image takes no further part.  */
      if (image_state (state.rank) == CAF_STAT_FAILED_IMAGE)
        continue;

      const gaspi_rank_t caller = rank_of_image (hdr.caller_image);
      const bool is_inline = (hdr.flags & flag_inline) != 0;
      const std::size_t payload_at = is_inline ? sizeof hdr : header_bytes;
      char *payload = server + payload_at;
      if (payload_at + hdr.payload_size
          > (is_inline ? header_bytes : buffer_size))
        fatal ("request of %lu bytes from image %d exceeds the "
               "communication buffer",
               static_cast<unsigned long> (hdr.payload_size),
               hdr.caller_image);
      if (hdr.payload_size > 0 && !is_inline
          && !(post_to (progress_queue, caller,
                        [&] (gaspi_timeout_t t) {
                          return gaspi_read (
                              am_segment, server_offset + header_bytes, caller,
                              am_segment, hdr.payload_offset, hdr.payload_size,
                              progress_queue, t);
                        })
               && complete (progress_queue, caller)))
        continue;

      const std::size_t room
          = std::min<std::size_t> (hdr.reply_capacity, buffer_size)
            - sizeof (reply_header);
      const serving_context context{ .caller = caller, .hdr = &hdr };
      serving = &context;
      dispatch (
          hdr, payload,
          clients[(2 * std::size_t{ caller }) + (hdr.reply_notification / 2)],
          room,
          [&] (std::uint64_t total, const char *data, std::uint64_t length,
               const char *tail, std::uint64_t tail_length) {
            return send_part (progress_queue, server_offset, hdr, total, data,
                              length, tail, tail_length);
          });
      serving = nullptr;
    }
}

/* Serve the callback that arrived in the reply region (at REPLY_REL) of
   the request that client area AREA is waiting for.  */
void
serve_callback (std::size_t area, std::size_t reply_rel)
{
  const std::size_t inbox_offset = area_offset (area) + reply_rel;
  char *inbox = segment_base + inbox_offset;
  am_header cb{};
  std::memcpy (&cb, inbox, sizeof cb);
  /* The reply is staged where the callback was: the handler is done
     with it by then.  */
  const std::size_t room
      = std::min<std::size_t> (cb.reply_capacity, buffer_size - reply_rel)
        - sizeof (reply_header);
  const gaspi_queue_id_t queue
      = on_progress_thread ? progress_queue : main_queue;
  in_callback = true;
  dispatch (cb, inbox + sizeof cb, callbacks[area], room,
            [&] (std::uint64_t total, const char *data, std::uint64_t length,
                 const char *tail, std::uint64_t tail_length) {
              return send_part (queue, inbox_offset, cb, total, data, length,
                                tail, tail_length);
            });
  in_callback = false;
}

} // namespace

void
am_init ()
{
  buffer_size = buffer_size_from_env ();
  segment_base
      = create_segment (am_segment, 3 * buffer_size, GASPI_MEM_UNINITIALIZED);
  clients.resize (2 * std::size_t{ state.nranks });
  progress_thread = new std::thread (serve);
}

void
am_finalize ()
{
  if (progress_thread == nullptr)
    return;
  /* All images have passed the final barrier, so no requests are in
     flight.  Wake our own progress thread with a shutdown message.  */
  const std::lock_guard<std::mutex> lock (client_mutex);
  am_header hdr{};
  hdr.kind = static_cast<std::uint32_t> (am_kind::shutdown);
  hdr.caller_image = initial_image_index ();
  std::memcpy (segment_base, &hdr, sizeof hdr);
  CAF_GASPI_CHECK (gaspi_passive_send (am_segment, 0, state.rank, header_bytes,
                                       GASPI_BLOCK));
  progress_thread->join ();
  delete progress_thread;
  progress_thread = nullptr;
}

[[nodiscard]] am_buffer
am_call (gaspi_rank_t rank, am_kind kind, am_buffer &payload, int *status,
         const char *tail, std::size_t tail_size, const reply_view *view)
{
  if (status != nullptr)
    *status = 0;
  /* Requests to a failed image are error conditions (STAT= gets
     STAT_FAILED_IMAGE, F2023 9.6).  A stopped image is still served:
     its data remain available until all images have terminated
     (F2023 5.3.7, NOTE 2), and its progress thread runs until then
     (finalize_runtime waits for every image before am_finalize).  */
  const auto gone = [&] () -> am_buffer {
    if (status == nullptr)
      fatal ("coindexed access to a failed image");
    *status = CAF_STAT_FAILED_IMAGE;
    return {};
  };
  if (rank == state.rank)
    {
      /* Run locally; vector storage is suitably aligned for the
         handler.  */
      if (tail_size > 0)
        payload.insert (payload.end (), tail, tail + tail_size);
      return am_handle (kind, initial_image_index (), payload.data (),
                        payload.size ())
          .flatten ();
    }
  if (in_callback)
    fatal ("coindexed access from within a coarray callback is not "
           "supported");
  /* A request to the image whose request the progress thread serves is
     a callback (see the protocol above).  */
  const bool callback = serving != nullptr && rank == serving->caller;
  if (!callback && image_state (rank) == CAF_STAT_FAILED_IMAGE)
    return gone ();

  /* The progress thread has its own area; application threads share
     area 0.  */
  std::unique_lock<std::mutex> lock (client_mutex, std::defer_lock);
  std::size_t area = 1;
  if (!on_progress_thread)
    {
      lock.lock ();
      area = 0;
    }
  const std::size_t base = area_offset (area);
  char *client = segment_base + base;
  const gaspi_notification_id_t note = reply_note (area);

  /* One message: header + payload, wait for the reply part, serving
     the callbacks that arrive meanwhile.  */
  struct reply_part
  {
    const char *data;
    reply_header header;
  };
  const auto transact = [&] (am_kind k, std::uint32_t flags, const char *data,
                             std::size_t data_size, const char *more = nullptr,
                             std::size_t more_size = 0) -> reply_part {
    const std::size_t size = data_size + more_size;
    /* The message's payload: DATA, then MORE.  */
    const auto fill = [&] (char *at) {
      if (data_size > 0)
        std::memcpy (at, data, data_size);
      if (more_size > 0)
        std::memcpy (at + data_size, more, more_size);
    };
    am_header hdr{};
    hdr.kind = static_cast<std::uint32_t> (k);
    hdr.caller_image = initial_image_index ();
    hdr.reply_notification = note;
    hdr.sequence = ++next_sequence[area];
    hdr.payload_size = size;
    std::size_t reply_rel = 0;
    if (callback)
      {
        /* Header and payload together into the caller's inbox.  */
        const std::size_t message = sizeof hdr + size;
        reply_rel = align_up (message, 64);
        hdr.flags = flags;
        hdr.reply_offset = base + reply_rel;
        hdr.reply_capacity = buffer_size - reply_rel;
        fill (client + sizeof hdr);
        std::memcpy (client, &hdr, sizeof hdr);
        const am_header &outer = *serving->hdr;
        if (!write_to (progress_queue, rank, base, outer.reply_offset, message,
                       static_cast<gaspi_notification_id_t> (
                           outer.reply_notification + 1)))
          throw target_failed{};
      }
    else
      {
        reply_rel = align_up (header_bytes + size, 64);
        const bool is_inline = size <= inline_capacity;
        hdr.flags = flags | (is_inline ? flag_inline : 0U);
        hdr.payload_offset = base + header_bytes;
        hdr.reply_offset = base + reply_rel;
        hdr.reply_capacity = buffer_size - reply_rel;
        fill (client + (is_inline ? sizeof hdr : header_bytes));
        std::memcpy (client, &hdr, sizeof hdr);
        /* Send and wait with timeouts, so that a target that dies does
           not block us for ever.  */
        for (;;)
          {
            const gaspi_return_t ret = gaspi_passive_send (
                am_segment, base, rank, header_bytes, 1000);
            if (ret == GASPI_SUCCESS)
              break;
            if (!check_alive (rank))
              throw target_failed{};
            if (ret != GASPI_TIMEOUT)
              check_gaspi (ret, "gaspi_passive_send");
          }
      }
    liveness_probe probe (rank);
    for (unsigned attempt = 0;; ++attempt)
      {
        gaspi_notification_id_t id = 0;
        if (gaspi_notify_waitsome (am_segment, note, 2, &id, GASPI_TEST)
            == GASPI_SUCCESS)
          {
            gaspi_notification_t value = 0;
            CAF_GASPI_CHECK (gaspi_notify_reset (am_segment, id, &value));
            if (value == 0)
              continue;
            if (id != note)
              {
                serve_callback (area, reply_rel);
                continue;
              }
            reply_part part{ .data
                             = client + reply_rel + sizeof (reply_header),
                             .header = {} };
            std::memcpy (&part.header, client + reply_rel, sizeof part.header);
            /* Otherwise a late reply to a request that was given up.  */
            if (part.header.sequence == hdr.sequence)
              return part;
            continue;
          }
        if (!probe.alive ())
          throw target_failed{};
        backoff (attempt, 64, 1024);
      }
  };

  try
    {
      /* Large payloads go ahead in parts, leaving room for a reply.  A
         callback must fit the caller's inbox.  */
      std::size_t max_part = buffer_size - header_bytes - 4096;
      if (callback)
        {
          const std::uint64_t inbox = serving->hdr->reply_capacity;
          if (inbox <= sizeof (am_header) + 64)
            fatal ("no room for a coarray callback to image %d",
                   static_cast<int> (rank) + 1);
          max_part
              = std::min<std::size_t> (max_part, inbox - sizeof (am_header));
        }
      std::uint32_t flags = 0;
      if (payload.size () + tail_size > max_part && tail_size > 0)
        {
          /* Sent in parts: as one buffer.  */
          payload.insert (payload.end (), tail, tail + tail_size);
          tail = nullptr;
          tail_size = 0;
        }
      const char *data = payload.data ();
      std::size_t size = payload.size ();
      if (size > max_part)
        {
          for (std::size_t off = 0; off < size; off += max_part)
            (void)transact (part_append, 0, data + off,
                            std::min (max_part, size - off));
          flags = flag_assembled;
          data = nullptr;
          size = 0;
        }

      const auto [first, head]
          = transact (kind, flags, data, size, tail, tail_size);
      if (view != nullptr && head.length == head.total)
        {
          (*view) (first, head.length);
          return {};
        }
      am_buffer reply (head.total);
      if (head.length > 0)
        std::memcpy (reply.data (), first, head.length);
      /* Large replies come back in parts.  */
      std::uint64_t got = head.length;
      while (got < head.total)
        {
          const auto [bytes, part]
              = transact (part_fetch, 0, reinterpret_cast<const char *> (&got),
                          sizeof got);
          std::memcpy (reply.data () + got, bytes, part.length);
          got += part.length;
        }
      return reply;
    }
  catch (const target_failed &)
    {
      return gone ();
    }
}

} // namespace caf_gaspi
