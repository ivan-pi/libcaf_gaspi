! SPDX-License-Identifier: BSD-3-Clause
! Run with 1 or more images. Coindexed read x[n] of a scalar class(t)
! coarray dummy uses a wrong (often uninitialised) image index.
! Expected output: x[n]%i = n.
program p
  implicit none
  type :: t
    integer :: i
  end type
  type(t) :: s0[*]
  s0%i = this_image()
  sync all
  call sc(s0, num_images())
  sync all
contains
  subroutine sc(x, n)
    class(t) :: x[*]
    integer :: n, v
    v = x[n]%i
    print *, 'x[', n, ']%i =', v
    if (v /= n) error stop 1
  end subroutine
end program p
