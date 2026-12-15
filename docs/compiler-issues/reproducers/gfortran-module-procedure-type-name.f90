! SPDX-License-Identifier: BSD-3-Clause
! Invalid program: a compiler must diagnose the MODULE PROCEDURE
! statement, because t is a derived type, not a module procedure.
module m
  implicit none
  type :: t
    integer :: i
  end type t
  interface g
    module procedure t          ! violates C1507 (F2023 15.4.3.2)
  end interface g
end module m
