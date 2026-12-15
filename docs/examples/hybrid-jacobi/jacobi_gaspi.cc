/* Jacobi iterations with GASPI one-sided communication, called from a
   Fortran coarray program (fortran_main.f90).
   SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1

   The communication scheme follows T. Rotaru, "Best Practice Guide for
   Writing GASPI - MPI Interoperable Programs" (INTERTWinE, 2016),
   section 4.4-4.5: two segments used as double buffers,
   gaspi_write_notify of the local block to every other rank, and
   gaspi_notify_waitsome / gaspi_notify_reset on the receiving side.
   Here the coarray runtime plays the part of MPI: it has initialised
   GASPI before this code runs, and it terminates GASPI at the end.  */

#include <GASPI.h>
#include <GASPI_Ext.h>

#include <cmath>
#include <cstdio>
#include <cstring>

namespace
{

/* Report a failed GASPI call; return true if it failed.  */
[[nodiscard]] bool
failed (gaspi_return_t ret, const char *what)
{
  if (ret == GASPI_SUCCESS)
    return false;
  std::fprintf (stderr, "jacobi_gaspi: %s: %s\n", what, gaspi_error_str (ret));
  return true;
}

/* A notification value carries the iteration number (so that the
   receiver can check it) and whether the sender's block has converged.
   It must not be 0, which GASPI reserves for "no notification".  */
[[nodiscard]] constexpr gaspi_notification_t
encode (int iteration, bool converged)
{
  return (static_cast<gaspi_notification_t> (iteration + 1) << 1)
         | (converged ? 1U : 0U);
}

/* Bind BUF (N doubles, allocated by the caller) to a new segment on all
   ranks.  libcaf_gaspi creates all of its own segments while it starts
   up, so the first free ID is the same on every rank.  */
[[nodiscard]] bool
bind_segment (double *buf, int n, gaspi_segment_id_t *id)
{
  if (failed (gaspi_segment_avail_local (id), "gaspi_segment_avail_local"))
    return false;
  return !failed (gaspi_segment_use (*id, buf, n * sizeof (double),
                                     GASPI_GROUP_ALL, GASPI_BLOCK, 0),
                  "gaspi_segment_use");
}

} // namespace

/* Solve A x = b with at most MAXITER Jacobi iterations, until the
   largest change of any component is below TOL.

   This rank owns rows OFFSET .. OFFSET + NROWS - 1 (0-based): A holds
   them row by row (NROWS x N), B their right-hand sides.  X (N values,
   the same on every rank) is the start vector and receives the result;
   XNEW is N values of work space.  Must be called by all ranks of
   GASPI_GROUP_ALL, i.e. all images of the initial team.

   Returns the number of iterations, or -1 if a GASPI call failed.  */
extern "C" int
jacobi_gaspi (int n, int nrows, int offset, const double *a, const double *b,
              double *x, double *xnew, int maxiter, double tol)
{
  gaspi_rank_t rank = 0;
  gaspi_rank_t nranks = 0;
  if (failed (gaspi_proc_rank (&rank), "gaspi_proc_rank")
      || failed (gaspi_proc_num (&nranks), "gaspi_proc_num"))
    return -1;

  /* The application memory becomes the segments (section 4.5): no copy
     into and out of GASPI memory.  */
  gaspi_segment_id_t seg[2];
  if (!bind_segment (x, n, &seg[0]) || !bind_segment (xnew, n, &seg[1]))
    return -1;

  /* A queue of our own: libcaf_gaspi uses queues 0 and 1.  */
  gaspi_queue_id_t queue = 0;
  if (failed (gaspi_queue_create (&queue, GASPI_BLOCK), "gaspi_queue_create"))
    return -1;

  const auto bytes = static_cast<gaspi_size_t> (nrows) * sizeof (double);
  const auto block = static_cast<gaspi_offset_t> (offset) * sizeof (double);
  double *buf[2] = { x, xnew };
  int from = 0;
  int iteration = 0;
  bool done = false;
  while (!done && iteration < maxiter)
    {
      const int to = 1 - from;
      const double *const xold = buf[from];
      double *const xnext = buf[to];

      double change = 0.0;
      for (int i = 0; i < nrows; ++i)
        {
          const double *const row = a + static_cast<std::size_t> (i) * n;
          const int gi = offset + i;
          double d = b[i];
          for (int j = 0; j < n; ++j)
            if (j != gi)
              d -= row[j] * xold[j];
          xnext[gi] = d / row[gi];
          change = std::fmax (change, std::fabs (xnext[gi] - xold[gi]));
        }
      bool converged = change < tol;

      /* Put our block into every other rank's copy of the new vector.
         Notification ID = sender's rank.  */
      const gaspi_notification_t value = encode (iteration, converged);
      for (gaspi_rank_t dest = 0; dest < nranks; ++dest)
        if (dest != rank
            && failed (gaspi_write_notify (seg[to], block, dest, seg[to],
                                           block, bytes, rank, value, queue,
                                           GASPI_BLOCK),
                       "gaspi_write_notify"))
          return -1;

      /* Wait for the blocks of all other ranks, first come first
         served.  The iteration has converged when every block has.  */
      for (gaspi_rank_t received = 1; received < nranks; ++received)
        {
          gaspi_notification_id_t id = 0;
          gaspi_notification_t got = 0;
          if (failed (
                  gaspi_notify_waitsome (seg[to], 0, nranks, &id, GASPI_BLOCK),
                  "gaspi_notify_waitsome")
              || failed (gaspi_notify_reset (seg[to], id, &got),
                         "gaspi_notify_reset"))
            return -1;
          if ((got >> 1) != (value >> 1))
            {
              std::fprintf (stderr,
                            "jacobi_gaspi: rank %d: iteration %u from rank "
                            "%d, expected %d\n",
                            rank, (got >> 1) - 1, id, iteration);
              return -1;
            }
          converged = converged && (got & 1U) != 0;
        }

      /* No barrier: a rank can be at most one iteration ahead, since it
         needs our next notification to finish its own iteration, and
         by then we no longer read the buffer it writes to.  */
      done = converged;
      from = to;
      ++iteration;
    }

  /* Local completion of our writes.  Every rank stops after the same
     iteration (all saw the same convergence flags) and has received
     all notifications of it, so nobody writes to our segments any
     more: deleting them needs no barrier.  */
  if (failed (gaspi_wait (queue, GASPI_BLOCK), "gaspi_wait")
      || failed (gaspi_queue_delete (queue), "gaspi_queue_delete")
      || failed (gaspi_segment_delete (seg[0]), "gaspi_segment_delete")
      || failed (gaspi_segment_delete (seg[1]), "gaspi_segment_delete"))
    return -1;

  if (from != 0)
    std::memcpy (x, xnew, static_cast<std::size_t> (n) * sizeof (double));
  return iteration;
}
