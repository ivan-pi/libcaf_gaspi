! SPDX-License-Identifier: BSD-3-Clause
! gfortran -fcoarray=lib -c: "size of variable 'caf_res' is too large"
program p
  implicit none
  character(len=8) :: name[*]
  name = 'image'
  sync all
  if (name[1](1:5) /= 'image') error stop 1
end program p
