! SPDX-License-Identifier: BSD-3-Clause
! Original code: a minimal program written to show the bug found by
! cray_reductions_complex.f90 (itself a rewrite of tests-cray smaf/shmem_prod_to_all_*.F90, BSD-3-Clause);
! no code was copied from the upstream test.
! Run with 2 or more images.  CO_REDUCE with a complex operation.
program p
  use iso_fortran_env, only: real64
  implicit none
  complex(real64) :: z, want
  integer :: j
  z = cmplx(1, this_image(), real64)
  call co_reduce (z, mul)
  want = 1
  do j = 1, num_images()
    want = want * cmplx(1, j, real64)
  end do
  if (this_image() == 1) then
    print '(a,2f8.1,a,2f8.1)', 'got ', z, ', expected ', want
    if (z /= want) error stop 1
    print '(a)', 'PASS'
  end if
contains
  pure complex(real64) function mul (a, b)
    complex(real64), intent(in) :: a, b
    mul = a * b
  end function mul
end program p
