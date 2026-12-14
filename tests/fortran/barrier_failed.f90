! SPDX-License-Identifier: BSD-3-Clause
! SYNC ALL with a failed image still synchronises the remaining images
! (F2023 11.7.11): no image leaves before every other remaining image
! has arrived, also when the failed image held messages that would have
! told it so.
program barrier_failed
  use iso_fortran_env, only: stat_failed_image
  implicit none
  integer :: x[*], me, n, st, k
  me = this_image()
  n = num_images()
  if (n < 4) stop
  x = 0
  sync all
  if (me == 2) fail image
  if (me == 1) then
    call execute_command_line ('sleep 0.5')
    x = 1
  end if
  sync all (stat=st)
  if (st /= stat_failed_image) error stop 1
  do k = 3, n
    if (me == k .and. x[1] /= 1) error stop 2
  end do
  sync images ([1, (k, k = 3, n)], stat=st)
end program barrier_failed
