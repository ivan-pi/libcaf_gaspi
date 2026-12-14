! SPDX-License-Identifier: BSD-3-Clause
! An image that stops early: the others get STAT_STOPPED_IMAGE when they
! synchronise with it, and see it in IMAGE_STATUS and STOPPED_IMAGES.
program stopped_image
  use iso_fortran_env, only: stat_stopped_image
  implicit none
  integer :: me, n, st, k
  integer, allocatable :: stopped(:)
  me = this_image()
  n = num_images()
  if (n < 2) stop
  sync all
  if (me == n) stop
  sync images (n, stat=st)
  if (st /= stat_stopped_image) error stop 1
  if (image_status(n) /= stat_stopped_image) error stop 2
  stopped = stopped_images()
  if (size(stopped) /= 1 .or. stopped(1) /= n) error stop 3
  if (size(failed_images()) /= 0) error stop 4
  ! Survivors wait for each other, so that none stops (and shows up in
  ! STOPPED_IMAGES) while another is still checking.
  sync images ([(k, k = 1, n - 1)], stat=st)
  if (st /= 0) error stop 5
end program stopped_image
