! SPDX-License-Identifier: BSD-3-Clause
! Run with 2 or more images.  Image 1 reaches END PROGRAM at once; the
! other images synchronise with it after it has stopped.
program p
  use, intrinsic :: iso_fortran_env, only: stat_stopped_image
  implicit none
  integer :: st, t0, t, rate
  if (this_image () /= 1) then
    call system_clock (t0, rate)
    do                              ! give image 1 time to stop
      call system_clock (t)
      if (t - t0 > rate) exit
    end do
    sync all (stat=st)
    if (st /= stat_stopped_image) error stop 1
    sync images (1, stat=st)
    if (st /= stat_stopped_image) error stop 2
  end if
end program p
