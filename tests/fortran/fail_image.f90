! SPDX-License-Identifier: BSD-3-Clause
! FAIL IMAGE on the last image: the others see it as failed in SYNC ALL,
! IMAGE_STATUS and FAILED_IMAGES, and continue (F2023 11.7.11, 16.9).
program fail_image_test
  use iso_fortran_env, only: stat_failed_image
  implicit none
  integer :: me, n, st, k
  integer, allocatable :: failed(:)
  me = this_image()
  n = num_images()
  if (n < 3) stop     ! nothing to test
  sync all
  if (me == n) fail image
  sync all (stat=st)
  if (st /= stat_failed_image) error stop 1
  if (image_status(n) /= stat_failed_image) error stop 2
  failed = failed_images()
  if (size(failed) /= 1) error stop 3
  if (failed(1) /= n) error stop 4
  if (size(stopped_images()) /= 0) error stop 5
  if (image_status(1) /= 0) error stop 6
  sync images ([(k, k = 1, n - 1)], stat=st)
  if (st /= 0) error stop 9
  ! The surviving images still synchronise with each other.
  if (me == 1) then
    sync images (2, stat=st)
    if (st /= 0) error stop 7
  else if (me == 2) then
    sync images (1, stat=st)
    if (st /= 0) error stop 8
  end if
end program fail_image_test
