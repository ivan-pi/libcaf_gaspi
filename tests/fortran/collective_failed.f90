! SPDX-License-Identifier: BSD-3-Clause
! Collectives in a team with a failed image return STAT_FAILED_IMAGE on
! every surviving image instead of hanging (F2023 16.6).
program collective_failed
  use iso_fortran_env, only: stat_failed_image
  implicit none
  integer :: me, n, st, x, k
  real :: r(1000)
  me = this_image()
  n = num_images()
  if (n < 3) stop
  sync all
  ! The image in the middle of the tree fails.
  if (me == 2) fail image
  x = me
  call co_sum (x, stat=st)
  if (st /= stat_failed_image) error stop 1
  r = 1.0
  call co_max (r, stat=st)
  if (st /= stat_failed_image) error stop 2
  call co_broadcast (x, 1, stat=st)
  if (st /= stat_failed_image) error stop 3
  sync images ([1, (k, k = 3, n)])
end program collective_failed
