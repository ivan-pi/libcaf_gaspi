! SPDX-License-Identifier: BSD-3-Clause
! Run with 3 or more images.
program p
  use iso_fortran_env, only: stat_failed_image
  implicit none
  integer :: x, st
  sync all
  if (this_image() == 2) then
    fail image
  end if
  x = this_image()
  call co_sum (x, stat=st)
  if (st /= stat_failed_image) error stop 1
end program p
