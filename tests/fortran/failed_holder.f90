! SPDX-License-Identifier: BSD-3-Clause
! Failed images in LOCK and coindexed array reads (F2023 11.7.10, 9.6):
! a lock held by a failed image is taken over by exactly one image, with
! STAT_UNLOCKED_FAILED_IMAGE, and an array read from a failed image with
! STAT= gives a zero-size result.
program failed_holder
  use iso_fortran_env, only: atomic_int_kind, lock_type, stat_failed_image
  implicit none
  ! Not yet in gfortran 16's ISO_FORTRAN_ENV (libcaf.h value).
  integer, parameter :: stat_unlocked_failed_image = 6002
  type(lock_type) :: lck[*]
  integer(atomic_int_kind) :: taken[*]
  integer, allocatable :: a(:)[:], y(:)
  integer :: me, n, st, k
  me = this_image()
  n = num_images()
  if (n < 3) stop
  allocate (a(4)[*])
  a = me
  taken = 0
  sync all
  if (me == n) then
    lock (lck[1])
    fail image
  end if
  do while (image_status(n) == 0)
    call execute_command_line ('sleep 0.01')
  end do

  lock (lck[1], stat=st)
  if (st == stat_unlocked_failed_image) then
    call atomic_add (taken[1], 1_atomic_int_kind)
  else if (st /= 0) then
    error stop 1
  end if
  unlock (lck[1])

  y = a(:)[n, stat=st]
  if (st /= stat_failed_image) error stop 2
  if (size(y) /= 0) error stop 3

  sync images ([(k, k = 1, n - 1)])
  if (me == 1) then
    call atomic_ref (k, taken)
    if (k /= 1) error stop 4
  end if
end program failed_holder
