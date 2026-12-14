! SPDX-License-Identifier: BSD-3-Clause
! Original code: a minimal program written to show the bug found by
! cray_reductions_int16_int64.f90 (itself a rewrite of tests-cray smaf/shmem_*_to_all_*.F90, BSD-3-Clause);
! no code was copied from the upstream test.
! Run with 2 or more images.  CO_REDUCE on integer(int64) must combine
! all 64 bits; ifx combines the low 32 bits only.
program p
  use iso_fortran_env, only: int64
  implicit none
  integer(int64) :: y, want
  integer :: j
  y = 2_int64**33 * this_image() + 1
  call co_reduce (y, add)
  want = 0
  do j = 1, num_images()
    want = want + 2_int64**33 * j + 1
  end do
  if (this_image() == 1) then
    print '(a,i0,a,i0)', 'got ', y, ', expected ', want
    if (y /= want) error stop 1
    print '(a)', 'PASS'
  end if
contains
  pure function add (a, b) result (c)
    integer(int64), intent(in) :: a, b
    integer(int64) :: c
    c = a + b
  end function add
end program p
