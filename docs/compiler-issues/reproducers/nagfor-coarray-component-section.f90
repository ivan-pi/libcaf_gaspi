! SPDX-License-Identifier: BSD-3-Clause
! Run with 1 or more images.
program p
  implicit none
  type holder
    integer, allocatable :: a(:,:)[:]
  end type holder
  type(holder) :: x
  allocate (x%a(2,2)[*])
  x%a = this_image ()
  sync all
  if (any (x%a(:,:)[1] /= 1)) error stop 1   ! compiler panic
end program p
