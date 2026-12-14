! SPDX-License-Identifier: BSD-3-Clause
! Run with 2 or more images.
program p
  use iso_fortran_env, only: stat_failed_image
  implicit none
  integer :: a[*], y, st, n
  n = num_images()
  a = this_image()
  sync all
  if (this_image() == n) then
    fail image
  end if
  do while (image_status(n) == 0)
    call execute_command_line ('sleep 0.01')
  end do
  y = a[n, stat=st]
  if (st /= stat_failed_image) error stop 1
end program p
