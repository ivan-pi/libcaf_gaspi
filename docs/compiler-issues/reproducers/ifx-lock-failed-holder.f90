! SPDX-License-Identifier: BSD-3-Clause
! Run with 2 images: LOCK of a lock held by a failed image must give
! STAT_UNLOCKED_FAILED_IMAGE (F2023 11.7.10).
program p
  use iso_fortran_env
  implicit none
  type(lock_type) :: l[*]
  integer :: st
  if (this_image() == 2) then
    lock (l[1])
    fail image
  end if
  do while (image_status(2) == 0)
    call execute_command_line ('sleep 0.01')
  end do
  if (this_image() == 1) then
    lock (l[1], stat=st)
    print *, 'stat =', st, ' expected STAT_UNLOCKED_FAILED_IMAGE =', &
             stat_unlocked_failed_image
    if (st /= stat_unlocked_failed_image) error stop 1
  end if
end program p
