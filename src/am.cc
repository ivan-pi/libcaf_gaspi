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
   of its client area and the header at offset 0, then sends the header
   with gaspi_passive_send.  The progress thread of T receives it with
   gaspi_passive_receive, fetches the payload with gaspi_read, runs the
   handler and writes the reply into the caller's client area with
   gaspi_write_notify, using the notification id of that area.  Each
   client area has at most one request in flight; the progress thread
   serves one request at a time.  Separate client areas keep a nested
   request of the progress thread from waiting for the application
   thread, which may itself wait for a reply.  */

#include "caf_gaspi.h"

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

namespace caf_gaspi
{

namespace
{

constexpr gaspi_segment_id_t am_segment = 1;
constexpr std::size_t server_area = 2;
constexpr std::size_t header_bytes = 256;
constexpr std::size_t default_buffer_size = std::size_t{ 16 } << 20;

struct am_header
{
  std::uint32_t kind;
  std::int32_t caller_image;
  std::uint32_t reply_notification; /* Notification id of the area.  */
  std::uint32_t padding;
  std::uint64_t payload_offset; /* In the caller's segment.  */
  std::uint64_t payload_size;
  std::uint64_t reply_offset;   /* In the caller's segment.  */
  std::uint64_t reply_capacity; /* Bytes available there.  */
};
static_assert (sizeof (am_header) <= header_bytes);

std::size_t buffer_size = 0;
char *segment_base = nullptr;
/* Never destroyed: the program may exit (ERROR STOP, runtime errors)
   while the thread still runs, and destroying a joinable std::thread
   calls std::terminate.  */
std::thread *progress_thread = nullptr;
/* Serialises application threads (e.g. OpenMP) using area 0.  */
std::mutex client_mutex;
thread_local bool on_progress_thread = false;

std::size_t
area_offset (std::size_t area)
{
  return area * buffer_size;
}

std::size_t
align_up (std::size_t n, std::size_t a)
{
  return (n + a - 1) / a * a;
}

std::size_t
buffer_size_from_env ()
{
  const char *s = std::getenv ("GFC_CAF_GASPI_BUFFER_SIZE");
  if (s == nullptr || *s == '\0')
    return default_buffer_size;
  char *end = nullptr;
  unsigned long long n = std::strtoull (s, &end, 10);
  switch (*end)
    {
    case 'G':
    case 'g':
      n <<= 10;
      [[fallthrough]];
    case 'M':
    case 'm':
      n <<= 10;
      [[fallthrough]];
    case 'K':
    case 'k':
      n <<= 10;
      break;
    case '\0':
      break;
    default:
      fatal ("invalid GFC_CAF_GASPI_BUFFER_SIZE '%s'", s);
    }
  if (n < 4 * header_bytes)
    fatal ("GFC_CAF_GASPI_BUFFER_SIZE is too small");
  return align_up (static_cast<std::size_t> (n), 64);
}

/* Reply layout: 8-byte length followed by the reply bytes.  */
void
send_reply (const am_header &hdr, const am_buffer &reply)
{
  const std::size_t server_offset = area_offset (server_area);
  char *server = segment_base + server_offset;
  const std::uint64_t len = reply.size ();
  if (sizeof len + len > hdr.reply_capacity || sizeof len + len > buffer_size)
    fatal ("reply of %lu bytes to image %d exceeds the communication "
           "buffer; increase GFC_CAF_GASPI_BUFFER_SIZE",
           static_cast<unsigned long> (len), hdr.caller_image);
  std::memcpy (server, &len, sizeof len);
  if (len > 0)
    std::memcpy (server + sizeof len, reply.data (), len);
  const auto caller = static_cast<gaspi_rank_t> (hdr.caller_image - 1);
  CAF_GASPI_CHECK (gaspi_write_notify (
      am_segment, server_offset, caller, am_segment, hdr.reply_offset,
      sizeof len + len,
      static_cast<gaspi_notification_id_t> (hdr.reply_notification), 1,
      progress_queue, GASPI_BLOCK));
  CAF_GASPI_CHECK (gaspi_wait (progress_queue, GASPI_BLOCK));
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

      char *payload = server + header_bytes;
      if (header_bytes + hdr.payload_size > buffer_size)
        fatal ("request of %lu bytes from image %d exceeds the "
               "communication buffer",
               static_cast<unsigned long> (hdr.payload_size),
               hdr.caller_image);
      if (hdr.payload_size > 0)
        {
          CAF_GASPI_CHECK (
              gaspi_read (am_segment, server_offset + header_bytes, from,
                          am_segment, hdr.payload_offset, hdr.payload_size,
                          progress_queue, GASPI_BLOCK));
          CAF_GASPI_CHECK (gaspi_wait (progress_queue, GASPI_BLOCK));
        }
      const am_buffer reply
          = am_handle (kind, hdr.caller_image, payload, hdr.payload_size);
      send_reply (hdr, reply);
    }
}

} // namespace

void
am_init ()
{
  buffer_size = buffer_size_from_env ();
  CAF_GASPI_CHECK (gaspi_segment_create (am_segment, 3 * buffer_size,
                                         GASPI_GROUP_ALL, GASPI_BLOCK,
                                         GASPI_MEM_UNINITIALIZED));
  gaspi_pointer_t ptr = nullptr;
  CAF_GASPI_CHECK (gaspi_segment_ptr (am_segment, &ptr));
  segment_base = static_cast<char *> (ptr);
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
  hdr.caller_image = static_cast<int> (state.rank) + 1;
  std::memcpy (segment_base, &hdr, sizeof hdr);
  CAF_GASPI_CHECK (gaspi_passive_send (am_segment, 0, state.rank, header_bytes,
                                       GASPI_BLOCK));
  progress_thread->join ();
  delete progress_thread;
  progress_thread = nullptr;
}

am_buffer
am_call (gaspi_rank_t rank, am_kind kind, const am_buffer &payload)
{
  if (rank == state.rank)
    {
      /* Run locally on an aligned, writable copy.  */
      am_buffer copy (payload.size () + 16);
      char *aligned = copy.data ();
      aligned += (16 - reinterpret_cast<std::uintptr_t> (aligned) % 16) % 16;
      if (!payload.empty ())
        std::memcpy (aligned, payload.data (), payload.size ());
      return am_handle (kind, static_cast<int> (state.rank) + 1, aligned,
                        payload.size ());
    }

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
  const std::size_t reply_rel = align_up (header_bytes + payload.size (), 64);
  if (reply_rel + 64 > buffer_size)
    fatal ("request of %lu bytes exceeds the communication buffer; "
           "increase GFC_CAF_GASPI_BUFFER_SIZE",
           static_cast<unsigned long> (payload.size ()));

  am_header hdr{};
  hdr.kind = static_cast<std::uint32_t> (kind);
  hdr.caller_image = static_cast<int> (state.rank) + 1;
  hdr.reply_notification = static_cast<std::uint32_t> (area);
  hdr.payload_offset = base + header_bytes;
  hdr.payload_size = payload.size ();
  hdr.reply_offset = base + reply_rel;
  hdr.reply_capacity = buffer_size - reply_rel;
  if (!payload.empty ())
    std::memcpy (client + header_bytes, payload.data (), payload.size ());
  std::memcpy (client, &hdr, sizeof hdr);

  CAF_GASPI_CHECK (
      gaspi_passive_send (am_segment, base, rank, header_bytes, GASPI_BLOCK));

  const auto note = static_cast<gaspi_notification_id_t> (area);
  gaspi_notification_id_t id = 0;
  CAF_GASPI_CHECK (wait_with_backoff ([&] (gaspi_timeout_t t) {
    return gaspi_notify_waitsome (am_segment, note, 1, &id, t);
  }));
  gaspi_notification_t value = 0;
  CAF_GASPI_CHECK (gaspi_notify_reset (am_segment, id, &value));

  std::uint64_t len = 0;
  std::memcpy (&len, client + reply_rel, sizeof len);
  const char *data = client + reply_rel + sizeof len;
  return { data, data + len };
}

} // namespace caf_gaspi
