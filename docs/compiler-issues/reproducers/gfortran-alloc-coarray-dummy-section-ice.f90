! SPDX-License-Identifier: BSD-3-Clause
! gfortran -fcoarray=lib -c: internal compiler error: Segmentation fault
! (-fcoarray=single compiles it).
subroutine s(c, n)
  implicit none
  integer, allocatable, intent(in) :: c(:)[:]
  integer :: n, l, u
  l = 2; u = 3
  n = size(c(l:u))
end subroutine
