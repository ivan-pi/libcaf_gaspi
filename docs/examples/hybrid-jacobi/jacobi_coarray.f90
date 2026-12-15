! SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1
!
! Scenario 2, coarray section: Jacobi iterations with coarrays, called
! from a C++ GASPI program (gaspi_main.cc).  Standard Fortran 2018; nothing in here
! is specific to libcaf_gaspi.
module jacobi_coarray_m
  use, intrinsic :: iso_c_binding, only: c_int, c_double
  implicit none
  private
  public :: jacobi_coarray

contains

  ! Solve A x = b with at most MAXITER Jacobi iterations, until the
  ! largest change of any component is below TOL.
  !
  ! This image owns rows OFFSET + 1 .. OFFSET + SIZE(A, 2): column k of
  ! A is row OFFSET + k (so C passes the rows row by row), B holds their
  ! right-hand sides.  X (the same on every image) is the start vector
  ! and receives the result.  From C, A, B and X are C descriptors
  ! (CFI_cdesc_t, ISO_Fortran_binding.h).  Must be called by all images
  ! of the current team.  Returns the number of iterations, or -1 if
  ! the iterations did not converge within MAXITER.
  integer(c_int) function jacobi_coarray(a, b, x, offset, maxiter, tol) &
      bind(c)
    real(c_double), intent(in) :: a(:, :), b(:)
    real(c_double), intent(inout) :: x(:)
    integer(c_int), value :: offset, maxiter
    real(c_double), value :: tol

    ! Two copies of the vector on every image: read one, write the
    ! other, then swap (the two GASPI segments of the original).
    real(c_double), allocatable :: buf(:, :)[:]
    real(c_double) :: change, d
    integer :: n, nrows, me, np, img, cur, nxt, it, i, k, lo, hi

    n = size(x)
    nrows = size(a, 2)
    if (size(a, 1) /= n .or. size(b) /= nrows) &
        error stop 'jacobi_coarray: shape mismatch'
    me = this_image()
    np = num_images()
    lo = offset + 1
    hi = offset + nrows
    allocate (buf(n, 2)[*])   ! synchronises all images
    buf(:, 1) = x
    cur = 1

    jacobi_coarray = -1   ! until converged
    do it = 1, maxiter
      ! Flip-flop index: cur and nxt alternate between 1 and 2, so each
      ! iteration reads buf(:, cur) and writes buf(:, nxt).
      nxt = 3 - cur
      do k = 1, nrows
        i = offset + k
        d = b(k) - dot_product(a(:, k), buf(:, cur)) + a(i, k) * buf(i, cur)
        buf(i, nxt) = d / a(i, k)
      end do
      change = maxval(abs(buf(lo:hi, nxt) - buf(lo:hi, cur)))

      ! Put our block into every other image's copy of the new vector.
      do img = 1, np
        if (img /= me) buf(lo:hi, nxt)[img] = buf(lo:hi, nxt)
      end do

      ! One SYNC ALL per iteration.  After it, a faster image writes
      ! only to buf(:, cur), which this image no longer reads; it
      ! cannot write to buf(:, nxt) before the next SYNC ALL.
      sync all
      call co_max(change)
      cur = nxt
      if (change < tol) then
        jacobi_coarray = it
        exit
      end if
    end do

    x = buf(:, cur)
    deallocate (buf)          ! synchronises all images
  end function jacobi_coarray

end module jacobi_coarray_m
