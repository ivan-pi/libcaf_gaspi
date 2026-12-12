! Coindexed reads and writes with STAT= to a stopped and to a failed
! image give STAT_STOPPED_IMAGE / STAT_FAILED_IMAGE (F2023 9.6).
program access_failed
  use iso_fortran_env, only: stat_failed_image, stat_stopped_image
  implicit none
  integer :: x[*], me, n, st, v, k
  me = this_image()
  n = num_images()
  if (n < 4) stop
  x = me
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
  v = x[n - 1, stat=st]
  if (st /= stat_stopped_image) error stop 3
  ! Healthy images still work.
  v = x[1, stat=st]
  if (st /= 0 .or. v /= 1) error stop 4
  sync images ([(k, k = 1, n - 2)])
contains
  subroutine sleep_ms ()
    call execute_command_line ('sleep 0.01')
  end subroutine sleep_ms
end program access_failed
