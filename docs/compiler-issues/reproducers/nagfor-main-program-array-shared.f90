! SPDX-License-Identifier: BSD-3-Clause
! Run with 2 or more images.  NAG 7.2 (-coarray) gives all images the
! same copy of a main-program array larger than 64 KiB.
program p
  implicit none
  integer :: big(16385)
  big = this_image()
  sync all
  if (big(1) /= this_image()) error stop 1
end program p
