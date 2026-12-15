/* Scenario 2: a GASPI program in C++ with a coarray section.
   SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1

   An ordinary GASPI program: it initialises and terminates GASPI, and
   rank 0 builds the whole system and sends every rank its rows with
   gaspi_write_list_notify (the MPI_Scatterv / MPI_Bcast of the guide's
   listing 5); the error is reduced with gaspi_allreduce.  The
   iterations in between are a coarray procedure (jacobi_coarray.f90),
   run inside a caf::runtime scope (caf_runtime.h).  libcaf_gaspi finds
   GASPI initialised and uses it, as GPI-2 uses MPI in its mixed mode.

   Usage: cafrun -n N ./jacobi_gaspi_main [n]  */

#include "caf_runtime.h"
#include "cfi_view.h"

#include <GASPI.h>
#include <GASPI_Ext.h>

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>

extern "C"
{
  /* jacobi_coarray.f90.  A (rank 2), B and X (rank 1) are descriptors
     of assumed-shape arrays.  */
  int jacobi_coarray (const CFI_cdesc_t *a, const CFI_cdesc_t *b,
                      CFI_cdesc_t *x, int offset, int maxiter, double tol);
}

/* Evaluate CALL, a GASPI procedure; unless it succeeds, report it and
   exit (cafrun then ends the other ranks).  */
#define CHECK(call)                                                           \
  do                                                                          \
    {                                                                         \
      if (const gaspi_return_t check_ret_ = (call);                           \
          check_ret_ != GASPI_SUCCESS)                                        \
        {                                                                     \
          std::fprintf (stderr, "%s:%d: %s: %s\n", __FILE__, __LINE__, #call, \
                        gaspi_error_str (check_ret_));                        \
          std::exit (EXIT_FAILURE);                                           \
        }                                                                     \
    }                                                                         \
  while (0)

namespace
{

/* cafrun gives every job its own GPI-2 port range (CAF_GASPI_PORT, see
   src/init.cc), so that jobs on one host do not collide.  libcaf_gaspi
   applies it when it initialises GASPI itself; a program that
   initialises GASPI has to do the same.  */
void
apply_cafrun_ports ()
{
  const char *const port = std::getenv ("CAF_GASPI_PORT");
  if (port == nullptr)
    return;
  const auto base = static_cast<gaspi_uint> (std::strtoul (port, nullptr, 10));
  gaspi_config_t config;
  CHECK (gaspi_config_get (&config));
  config.sn_port = base;
  config.dev_config.params.tcp.port = base + 768;
  CHECK (gaspi_config_set (config));
}

/* First row (0-based) of rank R of NP, for N rows.  */
[[nodiscard]] std::size_t
first_row (int r, int n, int np)
{
  return static_cast<std::size_t> (static_cast<long> (r) * n / np);
}

/* Rows LO .. LO + NROWS - 1 (0-based) of a symmetric, strictly
   diagonally dominant matrix, as an NROWS x N column-major block
   ABLOCK, and their right-hand sides B = A * (1, ..., 1).  */
void
build_rows (int n, int lo, int nrows, double *ablock, double *b)
{
  /* a (i, j) is matrix element (i, j), with I the global row number.  */
  const auto a = [ablock, nrows, lo] (int i, int j) -> double & {
    return ablock[static_cast<std::size_t> (i - lo)
                  + static_cast<std::size_t> (j) * nrows];
  };
  for (int j = 0; j < n; ++j)
    for (int i = lo; i < lo + nrows; ++i)
      a (i, j) = 1.0 / (1 + std::abs (i - j));
  for (int i = lo; i < lo + nrows; ++i)
    {
      double off = 0.0;
      for (int j = 0; j < n; ++j)
        if (j != i)
          off += a (i, j);
      a (i, i) = 2 * off;
      b[i - lo] = off + a (i, i);
    }
}

} // namespace

int
main (int argc, char **argv)
{
  apply_cafrun_ports ();
  CHECK (gaspi_proc_init (GASPI_BLOCK));

  gaspi_rank_t rank = 0;
  gaspi_rank_t nranks = 0;
  CHECK (gaspi_proc_rank (&rank));
  CHECK (gaspi_proc_num (&nranks));
  const int me = rank;
  const int np = nranks;
  const int n = argc > 1 ? std::stoi (argv[1]) : 480;
  /* Solver settings, the same as in fortran_main.f90: at most MAXITER
     iterations, until no component changes by more than TOL; the run
     passes if max |x - 1| <= MAX_ERROR.  */
  constexpr int maxiter = 1000;
  constexpr double tol = 1e-12;
  constexpr double max_error = 1e-9;
  if (n < np)
    {
      if (me == 0)
        std::fprintf (stderr, "n must be at least the number of ranks\n");
      CHECK (gaspi_proc_term (GASPI_BLOCK));
      return 1;
    }
  const std::size_t lo = first_row (me, n, np);
  const std::size_t nrows = first_row (me + 1, n, np) - lo;
  const std::size_t un = n;
  constexpr std::size_t d = sizeof (double);

  /* One segment per rank.  Rank r holds its rows of A (an NROWS x N
     column-major block), their right-hand sides and the start vector,
     in this order.  Rank 0 holds the whole system: the blocks of all
     ranks one after another, so its own block comes first and the
     block of rank r starts at element FIRST_ROW (r) * N.  */
  const std::size_t local_rows = me == 0 ? un : nrows;
  constexpr gaspi_segment_id_t seg = 0;
  CHECK (gaspi_segment_create (seg, (local_rows * un + local_rows + un) * d,
                               GASPI_GROUP_ALL, GASPI_BLOCK,
                               GASPI_MEM_UNINITIALIZED));
  gaspi_pointer_t base = nullptr;
  CHECK (gaspi_segment_ptr (seg, &base));
  auto *const a = static_cast<double *> (base);
  double *const b = a + local_rows * un;
  double *const x = b + local_rows;
  constexpr gaspi_queue_id_t queue = 0;

  /* Distribute: one write_list_notify of three pieces per rank.  */
  if (me == 0)
    {
      for (int r = 0; r < np; ++r)
        {
          const std::size_t rlo = first_row (r, n, np);
          const std::size_t rrows = first_row (r + 1, n, np) - rlo;
          build_rows (n, static_cast<int> (rlo), static_cast<int> (rrows),
                      a + rlo * un, b + rlo);
        }
      for (std::size_t i = 0; i < un; ++i)
        x[i] = 0.0;
      for (int r = 1; r < np; ++r)
        {
          const std::size_t rlo = first_row (r, n, np);
          const std::size_t rrows = first_row (r + 1, n, np) - rlo;
          gaspi_segment_id_t segs[3] = { seg, seg, seg };
          gaspi_offset_t from[3]
              = { rlo * un * d, (un * un + rlo) * d, (un * un + un) * d };
          gaspi_offset_t to[3]
              = { 0, rrows * un * d, (rrows * un + rrows) * d };
          gaspi_size_t size[3] = { rrows * un * d, rrows * d, un * d };
          CHECK (gaspi_write_list_notify (
              3, segs, from, static_cast<gaspi_rank_t> (r), segs, to, size,
              seg, 0, 1, queue, GASPI_BLOCK));
        }
      CHECK (gaspi_wait (queue, GASPI_BLOCK));
    }
  else
    {
      gaspi_notification_id_t id = 0;
      gaspi_notification_t value = 0;
      CHECK (gaspi_notify_waitsome (seg, 0, 1, &id, GASPI_BLOCK));
      CHECK (gaspi_notify_reset (seg, id, &value));
    }

  /* The coarray section.  Every rank enters it.  */
  int iters = 0;
  {
    /* Starts the coarray runtime on our GASPI: it adds segments and
       queues of its own, and leaves ours alone.  */
    const caf::runtime caf (argc, argv);

    /* The procedure works on our segment's memory in place; views
       (C descriptors) give it the shapes.  They live only in this
       scope, for this one call.  */
    {
      const cfi::view av (a, nrows, n);
      const cfi::view bv (b, nrows);
      cfi::view xv (x, n);
      iters = jacobi_coarray (av, bv, xv, static_cast<int> (lo), maxiter, tol);
    }
  } /* Stops the coarray runtime (after all images got here) and removes
       its segments and queues; GASPI stays up.  */

  /* Every rank holds the whole solution; check its own rows and take
     the maximum over all ranks.  The exact solution is all ones.  */
  double err = 0.0;
  for (std::size_t i = lo; i < lo + nrows; ++i)
    err = std::fmax (err, std::fabs (x[i] - 1.0));
  double maxerr = 0.0;
  CHECK (gaspi_allreduce (&err, &maxerr, 1, GASPI_OP_MAX, GASPI_TYPE_DOUBLE,
                          GASPI_GROUP_ALL, GASPI_BLOCK));
  if (me == 0)
    std::printf ("n = %d, images = %d, iterations = %d, max error = %9.2e\n",
                 n, np, iters, maxerr);

  CHECK (gaspi_segment_delete (seg));
  CHECK (gaspi_proc_term (GASPI_BLOCK));
  return iters >= 0 && maxerr <= max_error ? 0 : 1; /* -1: no convergence.  */
}
