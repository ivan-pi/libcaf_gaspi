! SPDX-License-Identifier: BSD-3-Clause
! Atomic subroutines on integer and logical atomic variables, including
! two atomic variables sharing one 64-bit word.
program atomics
  use iso_fortran_env, only: atomic_int_kind, atomic_logical_kind
  implicit none
  integer(atomic_int_kind) :: a[*], b[*], pair(2)[*]
  logical(atomic_logical_kind) :: flag[*]
  integer(atomic_int_kind) :: v, old, cmp, nv
  integer :: me, n, i
  logical :: f
  me = this_image()
  n = num_images()
  if (me == 1) then
    call atomic_define (a, 0)
    call atomic_define (b, 0)
    call atomic_define (pair(1), 0)
    call atomic_define (pair(2), 0)
    call atomic_define (flag, .false.)
  end if
  sync all

  do i = 1, 100
    call atomic_add (a[1], 1)
    call atomic_add (pair(1)[1], 1)
    call atomic_add (pair(2)[1], 2)
  end do
  call atomic_fetch_add (b[1], me, old)
  sync all
  if (me == 1) then
    call atomic_ref (v, a)
    if (v /= 100 * n) error stop 1
    call atomic_ref (v, pair(1))
    if (v /= 100 * n) error stop 2
    call atomic_ref (v, pair(2))
    if (v /= 200 * n) error stop 3
    call atomic_ref (v, b)
    if (v /= n * (n + 1) / 2) error stop 4
  end if
  sync all

  ! Exactly one image wins the compare-and-swap.
  ! COMPARE and NEW are variables: with expressions gfortran 16.2
  ! passes values instead of addresses and the program crashes, with
  ! libcaf_shmem as well.
  cmp = 100 * n
  nv = -me
  call atomic_cas (a[1], old, cmp, nv)
  sync all
  call atomic_ref (v, a[1])
  if (v >= 0 .or. v < -n) error stop 5

  ! Bitwise operations.
  sync all
  if (me == 1) call atomic_define (b, 0)
  sync all
  call atomic_or (b[1], ishft(1, mod(me - 1, 31)))
  sync all
  if (me == 1) then
    call atomic_ref (v, b)
    if (popcnt(v) /= min(n, 31)) error stop 6
    call atomic_fetch_and (b, 1, old)
    call atomic_ref (v, b)
    if (v /= 1) error stop 7
    call atomic_xor (b, 3)
    call atomic_ref (v, b)
    if (v /= 2) error stop 8
  end if

  call atomic_define (flag[me], .true.)
  call atomic_ref (f, flag[me])
  if (.not. f) error stop 9
end program atomics
