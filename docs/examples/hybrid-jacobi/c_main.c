/* Scenario 2: a C program with a coarray section.
   SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1

   A gfortran main program calls _gfortran_caf_init and
   _gfortran_caf_finalize itself; a C main program has to make these
   calls.  Between them, every process is an image and may call
   coarray procedures (jacobi_coarray.f90) through BIND(C).

   Usage: cafrun -n N ./jacobi_c_main [n]  */

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

/* From libgfortran/caf/libcaf.h (GCC 16); a null team is the current
   team.  */
void _gfortran_caf_init (int *argc, char ***argv);
void _gfortran_caf_finalize (void);
void _gfortran_caf_error_stop (int code, bool quiet);
int _gfortran_caf_this_image (void *team);
int _gfortran_caf_num_images (void *team, int *team_number);

/* jacobi_coarray.f90 */
int jacobi_coarray (int n, int nrows, int offset, const double *a,
                    const double *b, double *x, int maxiter, double tol);

/* Rows LO .. LO + NROWS - 1 (0-based) of a symmetric, strictly
   diagonally dominant matrix, row by row, and b = A * (1, ..., 1).  */
static void
build_rows (int n, int lo, int nrows, double *a, double *b)
{
  for (int k = 0; k < nrows; ++k)
    {
      const int i = lo + k;
      double *row = a + (size_t)k * n;
      double off = 0.0;
      for (int j = 0; j < n; ++j)
        if (j != i)
          {
            row[j] = 1.0 / (1 + abs (i - j));
            off += row[j];
          }
      row[i] = 2 * off;
      b[k] = off + row[i];
    }
}

int
main (int argc, char **argv)
{
  /* Before any other coarray call.  GASPI is now initialised too.  */
  _gfortran_caf_init (&argc, &argv);

  const int me = _gfortran_caf_this_image (NULL);
  const int np = _gfortran_caf_num_images (NULL, NULL);
  const int n = argc > 1 ? atoi (argv[1]) : 480;
  const int maxiter = 1000;
  if (n < np)
    {
      if (me == 1)
        fprintf (stderr, "n must be at least the number of images\n");
      _gfortran_caf_finalize ();
      return 1;
    }

  const int lo = (int)((long)(me - 1) * n / np);
  const int nrows = (int)((long)me * n / np) - lo;
  double *a = malloc ((size_t)nrows * n * sizeof *a);
  double *b = malloc ((size_t)nrows * sizeof *b);
  double *x = calloc ((size_t)n, sizeof *x);
  if (a == NULL || b == NULL || x == NULL)
    {
      fprintf (stderr, "out of memory\n");
      _gfortran_caf_error_stop (1, true); /* Ends all images.  */
    }
  build_rows (n, lo, nrows, a, b);

  const int iters = jacobi_coarray (n, nrows, lo, a, b, x, maxiter, 1e-12);

  /* Every image holds the whole solution; the exact one is all ones.  */
  double err = 0.0;
  for (int i = 0; i < n; ++i)
    err = fmax (err, fabs (x[i] - 1.0));
  if (me == 1)
    printf ("n = %d, images = %d, iterations = %d, max error = %9.2e\n", n, np,
            iters, err);
  const int status = iters < maxiter && err <= 1e-9 ? 0 : 1;

  free (a);
  free (b);
  free (x);
  /* Waits for all images, like the end of a Fortran main program, and
     terminates GASPI.  */
  _gfortran_caf_finalize ();
  return status;
}
