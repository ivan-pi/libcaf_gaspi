! SPDX-License-Identifier: BSD-3-Clause
! Invalid program: a compiler must diagnose the pointer assignment.
program p
  implicit none
  type t
    integer :: x
  end type t
  type(t), target :: a[*]
  integer, pointer :: q
  a%x = this_image ()
  q => a[1]%x                   ! violates C1029 (F2023 10.2.2.2)
  print *, q
end program p
