! SPDX-License-Identifier: BSD-3-Clause
! Atomic adds that overflow one 32-bit atomic variable must not change
! the variable that shares its 64-bit word (libcaf_gaspi packs both into
! one GASPI atomic word), and repeated updates by many images must add up.
program atomic_lanes
  use, intrinsic :: iso_fortran_env, only: atomic_int_kind
  implicit none
  integer(atomic_int_kind) :: pair(2)[*]
  integer(atomic_int_kind) :: v1, v2, old
  integer :: i, me, n
  integer, parameter :: reps = 200

  me = this_image ()
  n = num_images ()
  if (me == 1) then
    call atomic_define (pair(1), huge (0_atomic_int_kind))
    call atomic_define (pair(2), 7)
  end if
  sync all

  ! Low lane wraps around: the high lane keeps its value.
  if (me == n) then
    call atomic_fetch_add (pair(1)[1], 1, old)
    if (old /= huge (0_atomic_int_kind)) error stop 1
    call atomic_ref (v1, pair(1)[1])
    call atomic_ref (v2, pair(2)[1])
    if (v1 /= -huge (0_atomic_int_kind) - 1) error stop 2
    if (v2 /= 7) error stop 3
    ! High lane goes below zero: the low lane keeps its value.
    call atomic_add (pair(2)[1], -10)
    call atomic_ref (v1, pair(1)[1])
    call atomic_ref (v2, pair(2)[1])
    if (v1 /= -huge (0_atomic_int_kind) - 1) error stop 4
    if (v2 /= -3) error stop 5
  end if
  sync all
  if (me == 1) then
    call atomic_define (pair(1), 0)
    call atomic_define (pair(2), 0)
  end if
  sync all

  ! Contended updates on both lanes, mixing operations.
  do i = 1, reps
    call atomic_fetch_add (pair(1)[1], 1, old)
    call atomic_add (pair(2)[1], 2)
    call atomic_fetch_add (pair(2)[1], -1, old)
  end do
  sync all
  if (me == 1) then
    call atomic_ref (v1, pair(1))
    call atomic_ref (v2, pair(2))
    if (v1 /= reps * n) error stop 6
    if (v2 /= reps * n) error stop 7
  end if
end program atomic_lanes
