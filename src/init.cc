/* Start-up, shutdown, image queries and STOP statements.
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

#include <GASPI_Ext.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

extern "C"
{
  /* Provided by libgfortran: prints the IEEE exception summary.  */
  void _gfortran_report_exception (void) __attribute__ ((weak));
  /* Provided by libgfortran: FLUSH; a null unit flushes all units.
     Weak: libprif_gaspi's programs need not use libgfortran, and its
     prif procedures flush their compiler's units themselves.  */
  void _gfortran_flush_i4 (int32_t *unit) __attribute__ ((weak));
}

namespace caf_gaspi
{

runtime_state state;

namespace
{

/* Default size of the symmetric heap; override with
   CAF_GASPI_HEAP_SIZE (bytes, optional suffix k, M or G).  */
constexpr std::size_t default_heap_size = std::size_t{ 256 } << 20;

/* Machine file created when the program runs without a launcher.  */
std::string standalone_mfile;

/* GPI-2 learns rank, number of ranks and the machine file from
   environment variables that its launcher sets.  When the program is
   started directly, set them up for a single image.  */
void
setup_standalone_environment ()
{
  if (std::getenv ("GASPI_MFILE") != nullptr)
    return;

  char host[256] = {};
  if (gethostname (host, sizeof host - 1) != 0)
    fatal ("gethostname failed");

  const char *tmpdir = std::getenv ("TMPDIR");
  std::string path = std::string (tmpdir != nullptr ? tmpdir : "/tmp")
                     + "/libcaf_gaspi.XXXXXX";
  const int fd = mkstemp (path.data ());
  if (fd < 0)
    fatal ("cannot create machine file %s", path.c_str ());
  const std::string line = std::string (host) + "\n";
  if (write (fd, line.data (), line.size ())
      != static_cast<ssize_t> (line.size ()))
    fatal ("cannot write machine file %s", path.c_str ());
  close (fd);
  standalone_mfile = path;

  setenv ("GASPI_MFILE", path.c_str (), 1);
  setenv ("GASPI_MASTER", host, 1);
  setenv ("GASPI_SOCKET", "0", 1);
  setenv ("GASPI_RANK", "0", 1);
  setenv ("GASPI_NRANKS", "1", 1);
}

void
remove_standalone_mfile ()
{
  if (!standalone_mfile.empty ())
    {
      unlink (standalone_mfile.c_str ());
      standalone_mfile.clear ();
    }
}

void
report_exception ()
{
  if (_gfortran_report_exception != nullptr)
    _gfortran_report_exception ();
}

/* Terminate with CODE after a failure was seen.  GPI-2 1.8.0's
   threads can double-free while the process exits normally with failed
   peers (both in gaspi_proc_term and in exit handlers), so flush the
   Fortran units and C streams ourselves and leave with _exit.  */
[[noreturn]] void
exit_after_failure (int code)
{
  if (_gfortran_flush_i4 != nullptr)
    _gfortran_flush_i4 (nullptr);
  std::fflush (nullptr);
  remove_standalone_mfile ();
  _exit (code);
}

/* Normal termination of the runtime; exits with EXIT_CODE right away
   if images have failed.  PROGRAM_ENDS: the process exits next (STOP),
   so GASPI is terminated even if the program had initialised it.  If
   the program had initialised GASPI and another image executed STOP,
   the program ends here as well (exit status 0): it cannot go on using
   GASPI without that rank.  */
void
finalize_runtime (int exit_code, bool program_ends)
{
  if (!state.initialized || state.finalized)
    return;
  /* Normal termination (F2023 11.5): tell the other images, then wait
     until all of them have initiated termination or failed.  */
  wait_all_queues ();
  announce_stopped ();
  wait_all_terminated ();
  am_finalize ();
  heap_finalize ();
  state.finalized = true;
  if (any_failed ())
    exit_after_failure (exit_code);
  const bool section_ends = state.adopted && !program_ends;
  if (state.adopted)
    {
      /* Every image is here, through STOP or the end of the coarray
         section; find out whether any of them executed STOP.  */
      long stop = program_ends ? 1 : 0;
      long any_stop = 0;
      CAF_GASPI_CHECK (wait_with_backoff ([&] (gaspi_timeout_t t) {
        return gaspi_allreduce (&stop, &any_stop, 1, GASPI_OP_MAX,
                                GASPI_TYPE_LONG, GASPI_GROUP_ALL, t);
      }));
      if (any_stop == 0)
        {
          /* Leave GASPI as we found it for the rest of the program:
             nobody accesses our segments any more.  GPI-2 hands out
             queue IDs in order, so delete ours last first (and before
             the program deletes any it created after ours).  */
          delete_segments ();
          CAF_GASPI_CHECK (gaspi_queue_delete (progress_queue));
          CAF_GASPI_CHECK (gaspi_queue_delete (main_queue));
          return;
        }
    }
  CAF_GASPI_CHECK (gaspi_proc_term (GASPI_BLOCK));
  remove_standalone_mfile ();
  if (section_ends)
    {
      std::fflush (nullptr);
      std::exit (0);
    }
}

/* Initialise GASPI ourselves when the program has not: standalone
   machine file and cafrun's port range.  */
void
init_gaspi ()
{
  setup_standalone_environment ();
  if (const auto ret = static_cast<gaspi_return_t> (caf_gaspi_configure ());
      ret != GASPI_SUCCESS)
    fatal ("cannot configure GASPI (CAF_GASPI_PORT=%s): %s",
           std::getenv ("CAF_GASPI_PORT"), gaspi_error_str (ret));
  CAF_GASPI_CHECK (gaspi_proc_init (GASPI_BLOCK));
}

/* Normal termination: wait for all images, then exit.  */
[[noreturn]] void
normal_exit (int code)
{
  finalize_runtime (code, true);
  std::exit (code);
}

/* Unless QUIET, print the IEEE exception summary and the stop code as
   libgfortran does: PREFIX and CODE, or the LEN characters at STRING.  */
void
announce_stop (bool quiet, const char *prefix, int code)
{
  if (quiet)
    return;
  report_exception ();
  std::fprintf (stderr, "%s %d\n", prefix, code);
}

void
announce_stop (bool quiet, const char *prefix, const char *string, size_t len)
{
  if (quiet)
    return;
  report_exception ();
  std::fprintf (stderr, "%s ", prefix);
  std::fwrite (string, 1, len, stderr);
  std::fputc ('\n', stderr);
}

} // namespace

} // namespace caf_gaspi

using namespace caf_gaspi;

/* GPI-2 listens on fixed ports.  With
   patches/gpi2-1.8.0-configurable-ports.patch they are, relative to
   base = sn_port: [base, base + 512) for the control network,
   [base + 512, base + 768) for its allgather and, with the TCP device,
   tcp.port + local rank (the other devices use no ports of their own).
   We put the TCP ports at [base + 768, base + 1024).  cafrun picks a
   free base per job (CAF_GASPI_PORT) so that several jobs can run on
   one host at the same time.  */
extern "C" int
caf_gaspi_configure (void)
{
  const char *const port = std::getenv ("CAF_GASPI_PORT");
  if (port == nullptr)
    return GASPI_SUCCESS;
  char *end = nullptr;
  errno = 0;
  const unsigned long base = std::strtoul (port, &end, 10);
  if (errno != 0 || end == port || *end != '\0' || base < 1024
      || base > 65536 - 1024)
    return GASPI_ERR_CONFIG;
  gaspi_config_t config;
  if (const gaspi_return_t ret = gaspi_config_get (&config);
      ret != GASPI_SUCCESS)
    return ret;
  config.sn_port = static_cast<gaspi_uint> (base);
  config.dev_config.params.tcp.port = static_cast<gaspi_uint> (base + 768);
  return gaspi_config_set (config);
}

void
caf_gaspi::start_runtime ()
{
  if (state.finalized)
    fatal ("the coarray runtime cannot be started again after "
           "_gfortran_caf_finalize");
  if (state.initialized)
    return;

  /* A GASPI program may start the coarray runtime after it has
     initialised GASPI itself (as GPI-2's MPI mixed mode expects MPI to
     come first).  Then use its GASPI as it is, and create queues of our
     own: the program's requests must not count against ours.  */
  gaspi_number_t gaspi_up = 0;
  CAF_GASPI_CHECK (gaspi_initialized (&gaspi_up));
  state.adopted = gaspi_up != 0;
  state.under_cafrun = std::getenv ("CAF_GASPI_LAUNCHER") != nullptr;
  if (state.adopted)
    {
      CAF_GASPI_CHECK (gaspi_queue_create (&main_queue, GASPI_BLOCK));
      CAF_GASPI_CHECK (gaspi_queue_create (&progress_queue, GASPI_BLOCK));
    }
  else
    init_gaspi ();

  CAF_GASPI_CHECK (gaspi_proc_rank (&state.rank));
  CAF_GASPI_CHECK (gaspi_proc_num (&state.nranks));
  state.initialized = true;

  if (const char *d = std::getenv ("CAF_GASPI_DEBUG"); d != nullptr)
    state.debug = static_cast<int> (std::strtol (d, nullptr, 10));
  const std::size_t heap
      = size_from_env ("CAF_GASPI_HEAP_SIZE", default_heap_size);
  heap_init (heap);
  teams_init ();
  sync_init ();
  status_init ();
  collectives_init ();
  am_init ();
  if (state.debug >= 1)
    {
      const char *port = std::getenv ("CAF_GASPI_PORT");
      if (state.adopted)
        port = "of the program";
      else if (port == nullptr)
        port = "default";
      std::fprintf (stderr,
                    "libcaf_gaspi: image %d of %d: heap %zu MiB, GPI-2 port "
                    "base %s, launcher %s\n",
                    initial_image_index (), static_cast<int> (state.nranks),
                    heap >> 20, port, state.under_cafrun ? "cafrun" : "other");
    }
}

[[nodiscard]] std::size_t
caf_gaspi::size_from_env (const char *name, std::size_t default_size)
{
  const char *s = std::getenv (name);
  if (s == nullptr || *s == '\0')
    return default_size;
  char *end = nullptr;
  unsigned long long n = std::strtoull (s, &end, 10);
  switch (*end)
    {
    case 'g':
    case 'G':
      n <<= 10;
      [[fallthrough]];
    case 'm':
    case 'M':
      n <<= 10;
      [[fallthrough]];
    case 'k':
    case 'K':
      n <<= 10;
      break;
    case '\0':
      break;
    default:
      fatal ("invalid %s '%s'", name, s);
    }
  return static_cast<std::size_t> (n);
}

extern "C" void
_gfortran_caf_init (int * /*argc*/, char *** /*argv*/)
{
  /* Static coarrays are registered, and given their initial values,
     in constructors that run before main calls this function; they may
     already have started the runtime.  The barrier makes sure that no
     image accesses another before that image has initialised them.  */
  start_runtime ();
  if (!state.started)
    {
      barrier_all ();
      std::uint64_t seed = 0;
      if (state.rank == 0)
        seed
            = std::random_device{}() * 0x100000000ULL + std::random_device{}();
      state.run_seed = sum_u64 (seed);
      state.started = true;
    }
}

extern "C" void
_gfortran_caf_finalize (void)
{
  finalize_runtime (0, !state.adopted);
}

extern "C" void
_gfortran_caf_stop_numeric (int code, bool quiet)
{
  announce_stop (quiet, "STOP", code);
  normal_exit (code);
}

extern "C" void
_gfortran_caf_stop_str (const char *string, size_t len, bool quiet)
{
  /* A STOP without a stop code prints nothing, as in libgfortran.  */
  if (string != nullptr)
    announce_stop (quiet, "STOP", string, len);
  else if (!quiet)
    report_exception ();
  normal_exit (0);
}

extern "C" void
_gfortran_caf_error_stop (int code, bool quiet)
{
  announce_stop (quiet, "ERROR STOP", code);
  terminate_all (code);
}

extern "C" void
_gfortran_caf_error_stop_str (const char *string, size_t len, bool quiet)
{
  announce_stop (quiet, "ERROR STOP", string, len);
  terminate_all (1);
}
