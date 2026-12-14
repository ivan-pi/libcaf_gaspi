! SPDX-License-Identifier: BSD-3-Clause
! Coindexed reads and writes with STAT= to a failed image give
! STAT_FAILED_IMAGE (F2023 9.6).  The data of a stopped image remain
! available (5.3.7, NOTE 2): accesses to it succeed, with STAT zero.
program access_failed
  use iso_fortran_env, only: stat_failed_image
  implicit none
  integer :: x[*], me, n, st, v, k
  integer, allocatable :: y(:)[:]
  me = this_image()
  n = num_images()
  if (n < 4) stop
  x = me
  allocate (y(n)[*])
  y = 0
  sync all
  if (me == n) fail image
  if (me == n - 1) stop
  ! Wait until both have gone.
  do while (image_status(n) == 0 .or. image_status(n - 1) == 0)
    call sleep_ms ()
  end do
  v = x[n, stat=st]
  if (st /= stat_failed_image) error stop 1
  x[n, stat=st] = 1
  if (st /= stat_failed_image) error stop 2
  st = -1
  v = x[n - 1, stat=st]
  if (st /= 0 .or. v /= n - 1) error stop 3
  ! Each image writes its own element on the stopped image and reads
  ! it back, with and without STAT=.
  y(me)[n - 1, stat=st] = 10 * me
  if (st /= 0) error stop 5
  if (y(me)[n - 1] /= 10 * me) error stop 6
  v = x[n - 1]
  if (v /= n - 1) error stop 7
  ! Healthy images still work.
  v = x[1, stat=st]
  if (st /= 0 .or. v /= 1) error stop 4
  sync images ([(k, k = 1, n - 2)])
contains
  subroutine sleep_ms ()
    call execute_command_line ('sleep 0.01')
  end subroutine sleep_ms
end program access_failed
