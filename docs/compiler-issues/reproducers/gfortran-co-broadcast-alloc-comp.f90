! SPDX-License-Identifier: BSD-3-Clause
! Run with 2 or more images: d%v is not allocated on the receivers.
program p
  implicit none
  type :: dyn
    integer, allocatable :: v(:)
  end type
  type(dyn) :: d
  if (this_image() == 1) d%v = [1, 2, 3]
  call co_broadcast (d, 1)
  if (.not. allocated(d%v)) error stop 1
  if (any(d%v /= [1, 2, 3])) error stop 2
end program p
