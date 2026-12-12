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
   client area with gaspi_write_notify, using the notification id of
   that area.  A payload that fits into the message after the header
   (most scalar accesses) travels there instead, which saves the
   gaspi_read and with it one network round trip.  Each
   client area has at most one request in flight; the progress thread
   serves one request at a time.  Separate client areas keep a nested
   request of the progress thread from waiting for the application
   thread, which may itself wait for a reply.  */

#include "caf_gaspi.h"

#include <algorithm>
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
  std::uint32_t reply_notification; /* Notification id of the area.  */
  std::uint32_t flags;              /* flag_assembled, flag_inline.  */
  std::uint64_t payload_offset;     /* In the caller's segment.  */
  std::uint64_t payload_size;
  std::uint64_t reply_offset;   /* In the caller's segment.  */
  std::uint64_t reply_capacity; /* Bytes available there.  */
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

/* Reply layout: total length, length of this part, its bytes.  */
struct reply_header
{
  std::uint64_t total;
  std::uint64_t length;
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

/* Progress thread only: per calling image, a request payload being
   assembled and a reply being fetched in parts.  */
std::vector<am_buffer> assembling;
std::vector<am_buffer> pending_reply;

[[nodiscard]] std::size_t
area_offset (std::size_t area)
{
  return area * buffer_size;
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

/* Send a part (LENGTH bytes at DATA) of a reply of TOTAL bytes.  */
void
send_reply_part (const am_header &hdr, std::uint64_t total, const char *data,
                 std::uint64_t length)
{
  const std::size_t server_offset = area_offset (server_area);
  char *server = segment_base + server_offset;
  const reply_header rh{ .total = total, .length = length };
  std::memcpy (server, &rh, sizeof rh);
  if (length > 0)
    std::memcpy (server + sizeof rh, data, length);
  const auto caller = static_cast<gaspi_rank_t> (hdr.caller_image - 1);
  CAF_GASPI_CHECK (gaspi_write_notify (
      am_segment, server_offset, caller, am_segment, hdr.reply_offset,
      sizeof rh + length,
      static_cast<gaspi_notification_id_t> (hdr.reply_notification), 1,
      progress_queue, GASPI_BLOCK));
  CAF_GASPI_CHECK (gaspi_wait (progress_queue, GASPI_BLOCK));
}

/* Largest reply part that fits the caller's reply area and ours.  */
[[nodiscard]] std::size_t
reply_room (const am_header &hdr)
{
  return std::min<std::size_t> (hdr.reply_capacity, buffer_size)
         - sizeof (reply_header);
}

/* Send REPLY, keeping what does not fit for part_fetch requests.  */
void
send_reply (const am_header &hdr, am_buffer reply)
{
  const std::size_t room = reply_room (hdr);
  const std::size_t first = std::min (room, reply.size ());
  send_reply_part (hdr, reply.size (), reply.data (), first);
  if (first < reply.size ())
    pending_reply[static_cast<std::size_t> (hdr.caller_image - 1)]
        = std::move (reply);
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
      CAF_GASPI_CHECK (gaspi_passive_receive (am_segment, server_offset, &from,
                                              header_bytes, GASPI_BLOCK));
      am_header hdr{};
      std::memcpy (&hdr, server, sizeof hdr);
      const auto kind = static_cast<am_kind> (hdr.kind);
      if (kind == am_kind::shutdown)
        return;

      const auto caller = static_cast<std::size_t> (hdr.caller_image - 1);
      const bool is_inline = (hdr.flags & flag_inline) != 0;
      char *payload = server + (is_inline ? sizeof hdr : header_bytes);
      if ((is_inline ? sizeof hdr : header_bytes) + hdr.payload_size
          > (is_inline ? header_bytes : buffer_size))
        fatal ("request of %lu bytes from image %d exceeds the "
               "communication buffer",
               static_cast<unsigned long> (hdr.payload_size),
               hdr.caller_image);
      if (hdr.payload_size > 0 && !is_inline)
        {
          CAF_GASPI_CHECK (
              gaspi_read (am_segment, server_offset + header_bytes, from,
                          am_segment, hdr.payload_offset, hdr.payload_size,
                          progress_queue, GASPI_BLOCK));
          CAF_GASPI_CHECK (gaspi_wait (progress_queue, GASPI_BLOCK));
        }

      if (kind == part_append)
        {
          assembling[caller].insert (assembling[caller].end (), payload,
                                     payload + hdr.payload_size);
          send_reply_part (hdr, 0, nullptr, 0);
          continue;
        }
      if (kind == part_fetch)
        {
          std::uint64_t offset = 0;
          std::memcpy (&offset, payload, sizeof offset);
          const am_buffer &r = pending_reply[caller];
          const std::size_t n
              = std::min (reply_room (hdr), r.size () - offset);
          send_reply_part (hdr, r.size (), r.data () + offset, n);
          if (offset + n == r.size ())
            pending_reply[caller] = am_buffer ();
          continue;
        }
      if ((hdr.flags & flag_assembled) != 0)
        {
          /* vector storage is suitably aligned for the handler.  */
          am_buffer whole = std::move (assembling[caller]);
          assembling[caller] = am_buffer ();
          send_reply (hdr, am_handle (kind, hdr.caller_image, whole.data (),
                                      whole.size ()));
          continue;
        }
      send_reply (
          hdr, am_handle (kind, hdr.caller_image, payload, hdr.payload_size));
    }
}

} // namespace

void
am_init ()
{
  buffer_size = buffer_size_from_env ();
  segment_base
      = create_segment (am_segment, 3 * buffer_size, GASPI_MEM_UNINITIALIZED);
  assembling.resize (state.nranks);
  pending_reply.resize (state.nranks);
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

namespace
{

/* Thrown inside am_call when the target image is found to have
   failed.  */
struct target_failed
{
};

} // namespace

[[nodiscard]] am_buffer
am_call (gaspi_rank_t rank, am_kind kind, am_buffer &payload, int *status)
{
  if (status != nullptr)
    *status = 0;
  /* Requests to a stopped or failed image are error conditions (STAT=
     gets STAT_STOPPED_IMAGE or STAT_FAILED_IMAGE).  */
  const auto gone = [&] (int st) -> am_buffer {
    if (status == nullptr)
      fatal ("coindexed access to a %s image",
             st == CAF_STAT_FAILED_IMAGE ? "failed" : "stopped");
    *status = st;
    return {};
  };
  if (rank != state.rank && !on_progress_thread)
    if (const int st = image_state (rank); st != 0)
      return gone (st);
  if (rank == state.rank)
    /* Run locally; vector storage is suitably aligned for the
       handler.  */
    return am_handle (kind, initial_image_index (), payload.data (),
                      payload.size ());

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

  /* One message: header + payload, wait for the reply part.  */
  struct reply_part
  {
    const char *data;
    reply_header header;
  };
  const auto transact = [&] (am_kind k, std::uint32_t flags, const char *data,
                             std::size_t size) -> reply_part {
    const std::size_t reply_rel = align_up (header_bytes + size, 64);
    am_header hdr{};
    hdr.kind = static_cast<std::uint32_t> (k);
    hdr.caller_image = initial_image_index ();
    hdr.reply_notification = static_cast<std::uint32_t> (area);
    const bool is_inline = size <= inline_capacity;
    hdr.flags = flags | (is_inline ? flag_inline : 0U);
    hdr.payload_offset = base + header_bytes;
    hdr.payload_size = size;
    hdr.reply_offset = base + reply_rel;
    hdr.reply_capacity = buffer_size - reply_rel;
    if (size > 0)
      std::memcpy (client + (is_inline ? sizeof hdr : header_bytes), data,
                   size);
    std::memcpy (client, &hdr, sizeof hdr);
    /* Send and wait with timeouts, so that a target that dies does not
       block us forever.  */
    for (;;)
      {
        const gaspi_return_t ret
            = gaspi_passive_send (am_segment, base, rank, header_bytes, 1000);
        if (ret == GASPI_SUCCESS)
          break;
        if (!check_alive (rank))
          throw target_failed{};
        if (ret != GASPI_TIMEOUT)
          check_gaspi (ret, "gaspi_passive_send");
      }
    const auto note = static_cast<gaspi_notification_id_t> (area);
    gaspi_notification_id_t id = 0;
    liveness_probe probe (rank);
    CAF_GASPI_CHECK (wait_with_backoff ([&] (gaspi_timeout_t t) {
      const gaspi_return_t ret
          = gaspi_notify_waitsome (am_segment, note, 1, &id, t);
      if (ret == GASPI_TIMEOUT && !probe.alive ())
        throw target_failed{};
      return ret;
    }));
    gaspi_notification_t value = 0;
    CAF_GASPI_CHECK (gaspi_notify_reset (am_segment, id, &value));
    reply_part part{ .data = client + reply_rel + sizeof (reply_header),
                     .header = {} };
    std::memcpy (&part.header, client + reply_rel, sizeof part.header);
    return part;
  };

  try
    {
      /* Large payloads go ahead in parts, leaving room for a reply.  */
      const std::size_t max_part = buffer_size - header_bytes - 4096;
      std::uint32_t flags = 0;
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

      const reply_part first = transact (kind, flags, data, size);
      am_buffer reply (first.header.total);
      if (first.header.length > 0)
        std::memcpy (reply.data (), first.data, first.header.length);
      /* Large replies come back in parts.  */
      std::uint64_t got = first.header.length;
      while (got < first.header.total)
        {
          const reply_part part
              = transact (part_fetch, 0, reinterpret_cast<const char *> (&got),
                          sizeof got);
          std::memcpy (reply.data () + got, part.data, part.header.length);
          got += part.header.length;
        }
      return reply;
    }
  catch (const target_failed &)
    {
      return gone (CAF_STAT_FAILED_IMAGE);
    }
}

} // namespace caf_gaspi
