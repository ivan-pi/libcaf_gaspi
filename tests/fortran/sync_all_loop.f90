! SPDX-License-Identifier: BSD-3-Clause
! Many consecutive SYNC ALL statements, with and without STAT=.
program sync_all_loop
  implicit none
  integer :: i, st
  do i = 1, 2000
    sync all
  end do
  do i = 1, 100
    sync all (stat=st)
    if (st /= 0) error stop 1
    sync memory
  end do
end program sync_all_loop
