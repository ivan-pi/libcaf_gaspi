! SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1
!
! Scenario 1: a Fortran coarray program with a GASPI section.
!
! The coarray runtime (libcaf_gaspi) initialises GASPI before the main
! program starts and terminates it at the end; the program uses
! coarrays to set up the problem and check the result, and hands the
! iterations to a GASPI kernel written in C++ (jacobi_gaspi.cc).
!
! Usage: cafrun -n N ./jacobi_fortran_main [n]
program jacobi_fortran_main
  use, intrinsic :: iso_c_binding, only: c_int, c_double
  implicit none

  interface
    integer(c_int) function jacobi_gaspi(n, nrows, offset, a, b, x, xnew, &
        maxiter, tol) bind(c)
      import :: c_int, c_double
      integer(c_int), value :: n, nrows, offset, maxiter
      real(c_double), intent(in) :: a(nrows, n), b(nrows)
      real(c_double), intent(inout) :: x(n), xnew(n)
      real(c_double), value :: tol
    end function jacobi_gaspi
  end interface

  ! Solver settings, the same as in gaspi_main.cc: at most MAXITER
  ! iterations, until no component changes by more than TOL; the run
  ! passes if max |x - 1| <= MAX_ERROR.
  integer, parameter :: maxiter = 1000
  real(c_double), parameter :: tol = 1.0e-12_c_double
  real(c_double), parameter :: max_error = 1.0e-9_c_double
  integer :: n, me, np, lo, hi, nrows, iters
  real(c_double), allocatable :: a(:, :), b(:), x(:), xnew(:)
  real(c_double) :: err

  n = problem_size(default=480)
  me = this_image()
  np = num_images()
  if (n < np) error stop 'n must be at least the number of images'

  ! Block row distribution.  A and b are indexed by global row number:
  ! a(i, j) is matrix element (i, j), stored column-major as usual.
  lo = (me - 1) * n / np + 1
  hi = me * n / np
  nrows = hi - lo + 1
  allocate (a(lo:hi, n), b(lo:hi), x(n), xnew(n))
  call build_rows(n, lo, a, b)

  ! The start vector comes from image 1 (MPI_Bcast in the original).
  if (me == 1) x = 0
  call co_broadcast(x, source_image=1)

  iters = jacobi_gaspi(n, nrows, lo - 1, a, b, x, xnew, maxiter, tol)
  if (iters == -1) error stop 'GASPI section failed'

  ! Back in coarray land: the exact solution is all ones.
  err = maxval(abs(x(lo:hi) - 1))
  call co_max(err)
  if (me == 1) print '(a,i0,a,i0,a,i0,a,es9.2)', 'n = ', n, ', images = ', &
      np, ', iterations = ', iters, ', max error = ', err
  if (iters < 0 .or. err > max_error) error stop 1

contains

  ! Rows LO .. UBOUND(A, 1) of a symmetric, strictly diagonally
  ! dominant matrix, and b = A * (1, ..., 1).
  subroutine build_rows(n, lo, a, b)
    integer, intent(in) :: n, lo
    real(c_double), intent(out) :: a(lo:, :), b(lo:)
    integer :: i, j
    real(c_double) :: off
    do j = 1, n
      do i = lo, ubound(a, 1)
        a(i, j) = 1.0_c_double / (1 + abs(i - j))
      end do
    end do
    do i = lo, ubound(a, 1)
      a(i, i) = 0           ! so that sum() adds the off-diagonal terms
      off = sum(a(i, :))
      a(i, i) = 2 * off
      b(i) = off + a(i, i)
    end do
  end subroutine build_rows

  integer function problem_size(default)
    integer, intent(in) :: default
    character(len=32) :: arg
    integer :: stat
    problem_size = default
    if (command_argument_count() < 1) return
    call get_command_argument(1, arg)
    read (arg, *, iostat=stat) problem_size
    if (stat /= 0) error stop 'usage: jacobi_fortran_main [n]'
  end function problem_size

end program jacobi_fortran_main
