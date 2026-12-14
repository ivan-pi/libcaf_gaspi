! SPDX-License-Identifier: BSD-3-Clause
! Run with 1 image, several times: it crashes in about half of the runs.
program p
  implicit none
  type holder
    integer, allocatable :: a(:,:)[:]
  end type holder
  type(holder) :: x
  allocate (x%a(2,2)[*])
  x%a = this_image ()
  sync all
  if (x%a(2,2)[1] /= 1) error stop 1
end program p
