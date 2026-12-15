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
#include <cstddef>
#include <cstdio>
#include <cstring>

/* Evaluate CALL, a GASPI procedure; unless it succeeds, report it and
   return -1 from the calling function.  */
#define CHECK(call)                                                           \
  do                                                                          \
    {                                                                         \
      if (const gaspi_return_t check_ret_ = (call);                           \
          check_ret_ != GASPI_SUCCESS)                                        \
        {                                                                     \
          std::fprintf (stderr, "%s:%d: %s: %s\n", __FILE__, __LINE__, #call, \
                        gaspi_error_str (check_ret_));                        \
          return -1;                                                          \
        }                                                                     \
    }                                                                         \
  while (0)

namespace
{

/* A notification value carries the iteration number (so that the
   receiver can check it) and whether the sender's block has converged.
   It must not be 0, which GASPI reserves for "no notification".  */
[[nodiscard]] constexpr gaspi_notification_t
encode (int iteration, bool converged)
{
  return (static_cast<gaspi_notification_t> (iteration + 1) << 1)
         | (converged ? 1U : 0U);
}

} // namespace

/* Solve A x = b with at most MAXITER Jacobi iterations, until the
   largest change of any component is below TOL.

   This rank owns rows OFFSET .. OFFSET + NROWS - 1 (0-based): ABLOCK
   holds them as an NROWS x N column-major array (leading dimension
   NROWS, as Fortran stores it), B their right-hand sides.  X (N
   values, the same on every rank) is the start vector and receives the
   result; XNEW is N values of work space.  Must be called by all ranks of
   GASPI_GROUP_ALL, i.e. all images of the initial team.

   Returns the number of iterations, -1 if a GASPI call failed, or -2
   if the iterations did not converge within MAXITER.  After -1 the
   segments over X and XNEW may still exist: end the program then.  */
extern "C" int
jacobi_gaspi (int n, int nrows, int offset, const double *ablock,
              const double *b, double *x, double *xnew, int maxiter,
              double tol)
{
  /* a (i, j) is the matrix element in row I and column J, with I the
     global row number, so that the loop below reads like the algebra.  */
  const auto a = [ablock, nrows, offset] (int i, int j) -> const double & {
    return ablock[static_cast<std::size_t> (i - offset)
                  + static_cast<std::size_t> (j) * nrows];
  };

  gaspi_rank_t me = 0;
  gaspi_rank_t nranks = 0;
  CHECK (gaspi_proc_rank (&me));
  CHECK (gaspi_proc_num (&nranks));

  /* The application memory becomes the segments (section 4.5): no copy
     into and out of GASPI memory.  Each segment gets the first free
     ID from gaspi_segment_avail_local: libcaf_gaspi creates all of its
     own segments while it starts up, so the first free ID is the same
     on every rank.  */
  double *buf[2] = { x, xnew };
  gaspi_segment_id_t seg[2];
  for (int k = 0; k < 2; ++k)
    {
      CHECK (gaspi_segment_avail_local (&seg[k]));
      CHECK (gaspi_segment_use (seg[k], buf[k], n * sizeof (double),
                                GASPI_GROUP_ALL, GASPI_BLOCK, 0));
    }

  /* A queue of our own: libcaf_gaspi uses queues 0 and 1.  */
  gaspi_queue_id_t queue = 0;
  CHECK (gaspi_queue_create (&queue, GASPI_BLOCK));

  const auto bytes = static_cast<gaspi_size_t> (nrows) * sizeof (double);
  const auto block = static_cast<gaspi_offset_t> (offset) * sizeof (double);
  int from = 0;
  int iteration = 0;
  bool converged = false;
  while (!converged && iteration < maxiter)
    {
      const int to = 1 - from;
      const double *const xold = buf[from];
      double *const xnext = buf[to];

      double change = 0.0;
      for (int i = offset; i < offset + nrows; ++i)
        {
          double d = b[i - offset];
          for (int j = 0; j < n; ++j)
            if (j != i)
              d -= a (i, j) * xold[j];
          xnext[i] = d / a (i, i);
          change = std::fmax (change, std::fabs (xnext[i] - xold[i]));
        }
      converged = change < tol;

      /* Put our block into every other rank's copy of the new vector.
         Notification ID = sender's rank.  */
      const gaspi_notification_t value = encode (iteration, converged);
      for (gaspi_rank_t dest = 0; dest < nranks; ++dest)
        if (dest != me)
          CHECK (gaspi_write_notify (seg[to], block, dest, seg[to], block,
                                     bytes, me, value, queue, GASPI_BLOCK));

      /* Wait for the blocks of all other ranks, first come first
         served.  The iteration has converged when every block has.  */
      for (gaspi_rank_t received = 1; received < nranks; ++received)
        {
          gaspi_notification_id_t id = 0;
          gaspi_notification_t got = 0;
          CHECK (gaspi_notify_waitsome (seg[to], 0, nranks, &id, GASPI_BLOCK));
          CHECK (gaspi_notify_reset (seg[to], id, &got));
          if ((got >> 1) != (value >> 1))
            {
              std::fprintf (stderr,
                            "jacobi_gaspi: rank %d: iteration %u from rank "
                            "%d, expected %d\n",
                            me, (got >> 1) - 1, id, iteration);
              return -1;
            }
          converged = converged && (got & 1U) != 0;
        }

      /* Local completion of our writes, before the next iteration but
         one overwrites their source; this also keeps the queue from
         filling up.  No barrier: a rank can be at most one iteration
         ahead, since it needs our next notification to finish its own
         iteration, and by then we no longer read the buffer it writes
         to.  */
      CHECK (gaspi_wait (queue, GASPI_BLOCK));
      from = to;
      ++iteration;
    }

  /* Every rank stops after the same iteration (all saw the same
     convergence flags) and has received all notifications of it, so
     nobody writes to our segments any more: deleting them needs no
     barrier.  */
  CHECK (gaspi_queue_delete (queue));
  CHECK (gaspi_segment_delete (seg[0]));
  CHECK (gaspi_segment_delete (seg[1]));

  if (from != 0)
    std::memcpy (x, xnew, static_cast<std::size_t> (n) * sizeof (double));
  return converged ? iteration : -2;
}
