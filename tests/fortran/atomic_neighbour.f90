! SPDX-License-Identifier: BSD-3-Clause
! A plain write next to an atomic variable must survive concurrent remote
! atomic updates of that variable.  libcaf_gaspi keeps the 4-byte atomic
! in one half of a 64-bit GASPI atomic word; GPI-2's TCP device updated
! that word with plain loads and stores, so a write to the other half
! between them was lost (patches/gpi2-1.8.0-tcp-atomics.patch).
! Original code, written after the failure of adjacent_amo.f90 (a rewrite
! of jeffhammond/oshmpi tests/thirdparty/adjacent_32bit_amo.c, BSD-3-Clause);
! no code was copied from the upstream test.
program atomic_neighbour
  use, intrinsic :: iso_fortran_env, only: ak => atomic_int_kind
  implicit none
  integer, parameter :: tries = 2000
  integer(ak) :: two(2)[*]
  integer(ak) :: v
  integer :: i, me, n, lost

  me = this_image ()
  n = num_images ()
  if (n < 2) stop
  two(1) = 0
  call atomic_define (two(2), 0_ak)
  sync all

  lost = 0
  if (me == 1) then
    ! Plain writes to the other half of the word, read back at once.
    ! Coindexed, so that the compiler keeps every store and load.
    do i = 1, tries
      two(1)[1] = i
      if (two(1)[1] /= i) lost = lost + 1
    end do
  else
    do i = 1, tries
      call atomic_add (two(2)[1], 1_ak)
      call atomic_ref (v, two(2)[1])
    end do
  end if
  sync all
  if (me == 1) then
    call atomic_ref (v, two(2))
    if (v /= (n - 1) * tries) error stop 1
    if (two(1) /= tries) error stop 2
  end if
  call co_sum (lost)
  if (lost /= 0) error stop 3
end program atomic_neighbour
