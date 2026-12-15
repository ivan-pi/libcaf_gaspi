! SPDX-License-Identifier: BSD-3-Clause
! gfortran -fcoarray=lib -c: internal compiler error in
! gimplify_var_or_parm_decl (-fcoarray=single compiles it).
program p
  implicit none
  integer :: m
  m = this_image ()
  block
    real, allocatable :: a(:)[:]
    real :: x
    allocate (a(8)[*])
    a = 1.0
    sync all
    x = a(m)[1]
    if (x /= 1.0) error stop 1
  end block
end program p
