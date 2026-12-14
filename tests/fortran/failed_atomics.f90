! SPDX-License-Identifier: BSD-3-Clause
! Atomic subroutines, EVENT POST and LOCK on a
! variable held by a failed image give STAT_FAILED_IMAGE (F2023 16.5,
! 11.7.10) instead of ending the program.
program failed_atomics
  use iso_fortran_env, only: atomic_int_kind, event_type, lock_type, &
                             stat_failed_image
  implicit none
  integer(atomic_int_kind) :: x[*], v
  type(event_type) :: ev[*]
  type(lock_type) :: lck[*]
  integer :: me, n, st
  me = this_image()
  n = num_images()
  if (n < 2) stop
  x = 0
  sync all
  if (me == n) fail image
  do while (image_status(n) == 0)
    call execute_command_line ('sleep 0.01')
  end do
  call atomic_define (x[n], 1_atomic_int_kind, stat=st)
  if (st /= stat_failed_image) error stop 1
  call atomic_ref (v, x[n], stat=st)
  if (st /= stat_failed_image) error stop 2
  call atomic_add (x[n], 1_atomic_int_kind, stat=st)
  if (st /= stat_failed_image) error stop 3
  event post (ev[n], stat=st)
  if (st /= stat_failed_image) error stop 4
  lock (lck[n], stat=st)
  if (st /= stat_failed_image) error stop 6
  ! The others still work.
  call atomic_add (x[1], 1_atomic_int_kind, stat=st)
  if (st /= 0) error stop 7
  sync all (stat=st)
  if (me == 1 .and. x /= n - 1) error stop 8
end program failed_atomics
