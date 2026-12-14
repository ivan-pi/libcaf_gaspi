! SPDX-License-Identifier: BSD-3-Clause
! ifx -coarray -c: error #6343 (statement following the logical IF is invalid).
! Other compilers compile it; at run time image 2 fails and the others
! see STAT_FAILED_IMAGE at SYNC ALL.
program p
  use iso_fortran_env, only: stat_failed_image
  implicit none
  integer :: st
  if (this_image() == 2) fail image
  sync all (stat=st)
  if (st /= 0 .and. st /= stat_failed_image) error stop 1
end program p
