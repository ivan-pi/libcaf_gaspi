! SPDX-License-Identifier: BSD-3-Clause
! gfortran -fcoarray=lib -c: internal compiler error in make_decl_rtl,
! at varasm.cc:1491.
module m
  implicit none
  real, allocatable :: t(:)[:]
contains
  subroutine s(i, v)
    integer :: i
    real :: v
    t(i)[1] = v
  end subroutine
end module m
