! SPDX-License-Identifier: BSD-3-Clause
! LOCK/UNLOCK and CRITICAL: mutual exclusion of read-modify-write
! sequences on image 1, ACQUIRED_LOCK= and the STAT= error codes.
program locks_critical
  use iso_fortran_env, only: lock_type, stat_locked, stat_unlocked
  implicit none
  type(lock_type) :: lck[*]
  integer :: counter[*], i, me, n, st, k
  logical :: got
  me = this_image()
  n = num_images()
  counter = 0
  sync all

  do i = 1, 50
    lock (lck[1])
    k = counter[1]
    counter[1] = k + 1
    unlock (lck[1])
  end do
  sync all
  if (me == 1 .and. counter /= 50 * n) error stop 1
  sync all

  counter = 0
  sync all
  do i = 1, 50
    critical
      k = counter[1]
      counter[1] = k + 1
    end critical
  end do
  sync all
  if (me == 1 .and. counter /= 50 * n) error stop 2

  ! Errors: locking twice, unlocking an unlocked variable.
  lock (lck)
  lock (lck, stat=st)
  if (st /= stat_locked) error stop 3
  unlock (lck)
  unlock (lck, stat=st)
  if (st /= stat_unlocked) error stop 4

  ! ACQUIRED_LOCK=: image 1 holds its own lock while the others try.
  if (me == 1) lock (lck)
  sync all
  if (me /= 1) then
    lock (lck[1], acquired_lock=got)
    if (got) error stop 5
  end if
  sync all
  if (me == 1) unlock (lck)
  sync all
  lock (lck[me], acquired_lock=got)
  if (.not. got) error stop 6
  unlock (lck[me])
end program locks_critical
