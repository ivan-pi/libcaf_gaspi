! SPDX-License-Identifier: BSD-3-Clause
! gfortran -fcoarray=lib -c: internal compiler error in gimplify_var_or_parm_decl
program p
  implicit none
  type :: dyn
    integer, allocatable :: v(:)
  end type
  type(dyn) :: d
  allocate (d%v(3))
  call co_broadcast (d, 1)
  call co_broadcast (d, 1)
end program p
