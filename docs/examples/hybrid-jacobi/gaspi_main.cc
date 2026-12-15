/* Scenario 2: a GASPI program in C++ with a coarray section.
   SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1

   GASPI does the set-up and the final check: rank 0 builds the whole
   system and sends every rank its rows with gaspi_write_list_notify
   (the MPI_Scatterv / MPI_Bcast of the guide's listing 5), and the
   error is reduced with gaspi_allreduce.  The iterations in between are
   a coarray procedure (jacobi_coarray.f90).

   The coarray runtime owns GASPI: starting it (caf::runtime, see
   caf_runtime.h) takes the place of gaspi_proc_init, as MPI_Init comes
   before gaspi_proc_init in GPI-2's mixed mode, and stopping it that of
   gaspi_proc_term.

   Usage: cafrun -n N ./jacobi_gaspi_main [n]  */

#include "caf_runtime.h"

#include <GASPI.h>
#include <GASPI_Ext.h>

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>

extern "C"
{
  /* jacobi_coarray.f90 */
  int jacobi_coarray (int n, int nrows, int offset, const double *a,
                      const double *b, double *x, int maxiter, double tol);
}

namespace
{

/* Call a GASPI procedure; on failure, report and end all images.  */
void
check (gaspi_return_t ret, const char *what)
{
  if (ret == GASPI_SUCCESS)
    return;
  std::fprintf (stderr, "jacobi_gaspi_main: %s: %s\n", what,
                gaspi_error_str (ret));
  caf::error_stop (1);
}

/* First row (0-based) of rank R of NP, for N rows.  */
[[nodiscard]] std::size_t
first_row (int r, int n, int np)
{
  return static_cast<std::size_t> (static_cast<long> (r) * n / np);
}

/* The whole system, row by row: a symmetric, strictly diagonally
   dominant matrix, and b = A * (1, ..., 1).  */
void
build_system (int n, double *a, double *b)
{
  for (int i = 0; i < n; ++i)
    {
      double *const row = a + static_cast<std::size_t> (i) * n;
      double off = 0.0;
      for (int j = 0; j < n; ++j)
        if (j != i)
          {
            row[j] = 1.0 / (1 + std::abs (i - j));
            off += row[j];
          }
      row[i] = 2 * off;
      b[i] = off + row[i];
    }
}

} // namespace

int
main (int argc, char **argv)
{
  /* First: starts the coarray runtime and, with it, GASPI.  */
  const caf::runtime caf (argc, argv);

  gaspi_rank_t rank = 0;
  gaspi_rank_t nranks = 0;
  check (gaspi_proc_rank (&rank), "gaspi_proc_rank");
  check (gaspi_proc_num (&nranks), "gaspi_proc_num");
  const int me = rank;
  const int np = nranks;
  const int n = argc > 1 ? std::stoi (argv[1]) : 480;
  constexpr int maxiter = 1000;
  if (n < np)
    {
      if (me == 0)
        std::fprintf (stderr, "n must be at least the number of images\n");
      return 1;
    }
  const std::size_t lo = first_row (me, n, np);
  const std::size_t nrows = first_row (me + 1, n, np) - lo;
  const std::size_t un = n;
  constexpr std::size_t d = sizeof (double);

  /* One segment per rank (same ID everywhere: libcaf_gaspi creates its
     own segments at start-up).  Rank r holds its rows of A, their
     right-hand sides and the start vector, in this order; rank 0 holds
     the whole system, whose first rows are its own.  */
  const std::size_t local_rows = me == 0 ? un : nrows;
  gaspi_segment_id_t seg = 0;
  check (gaspi_segment_avail_local (&seg), "gaspi_segment_avail_local");
  check (gaspi_segment_create (seg, (local_rows * un + local_rows + un) * d,
                               GASPI_GROUP_ALL, GASPI_BLOCK,
                               GASPI_MEM_UNINITIALIZED),
         "gaspi_segment_create");
  gaspi_pointer_t base = nullptr;
  check (gaspi_segment_ptr (seg, &base), "gaspi_segment_ptr");
  auto *const a = static_cast<double *> (base);
  double *const b = a + local_rows * un;
  double *const x = b + local_rows;

  /* A queue of our own: libcaf_gaspi uses queues 0 and 1.  */
  gaspi_queue_id_t queue = 0;
  check (gaspi_queue_create (&queue, GASPI_BLOCK), "gaspi_queue_create");

  /* Distribute: one write_list_notify of three pieces per rank.  */
  if (me == 0)
    {
      build_system (n, a, b);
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
          check (gaspi_write_list_notify (
                     3, segs, from, static_cast<gaspi_rank_t> (r), segs, to,
                     size, seg, 0, 1, queue, GASPI_BLOCK),
                 "gaspi_write_list_notify");
        }
    }
  else
    {
      gaspi_notification_id_t id = 0;
      gaspi_notification_t value = 0;
      check (gaspi_notify_waitsome (seg, 0, 1, &id, GASPI_BLOCK),
             "gaspi_notify_waitsome");
      check (gaspi_notify_reset (seg, id, &value), "gaspi_notify_reset");
    }

  /* The coarray section works on the segment's memory in place.  */
  const int iters
      = jacobi_coarray (n, static_cast<int> (nrows), static_cast<int> (lo), a,
                        b, x, maxiter, 1e-12);

  /* Every image holds the whole solution; check its own rows and take
     the maximum over all ranks.  The exact solution is all ones.  */
  double err = 0.0;
  for (std::size_t i = lo; i < lo + nrows; ++i)
    err = std::fmax (err, std::fabs (x[i] - 1.0));
  double maxerr = 0.0;
  check (gaspi_allreduce (&err, &maxerr, 1, GASPI_OP_MAX, GASPI_TYPE_DOUBLE,
                          GASPI_GROUP_ALL, GASPI_BLOCK),
         "gaspi_allreduce");
  if (me == 0)
    std::printf ("n = %d, images = %d, iterations = %d, max error = %9.2e\n",
                 n, np, iters, maxerr);

  /* Rank 0's writes were received before the coarray section began, so
     local completion is all that is left before deleting.  */
  check (gaspi_wait (queue, GASPI_BLOCK), "gaspi_wait");
  check (gaspi_queue_delete (queue), "gaspi_queue_delete");
  check (gaspi_segment_delete (seg), "gaspi_segment_delete");

  return iters < maxiter && maxerr <= 1e-9 ? 0 : 1;
} /* caf's destructor stops the runtime and GASPI.  */
