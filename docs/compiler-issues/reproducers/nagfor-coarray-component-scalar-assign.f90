! SPDX-License-Identifier: BSD-3-Clause
! nagfor -coarray -c: the generated C does not compile
! ("invalid type argument of '->' (have '__NAGf90_CoDope1')").
subroutine s(box)
  implicit none
  type cell
    double precision :: x(2,2,3)
  end type
  type(cell) :: box[*]
  box%x = 0.
end subroutine
