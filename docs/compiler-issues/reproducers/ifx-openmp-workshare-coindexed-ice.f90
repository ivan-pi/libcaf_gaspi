! SPDX-License-Identifier: BSD-3-Clause
! ifx -coarray=shared -qopenmp -c: error #5623 internal compiler error
! (without -qopenmp it compiles).
module m
  implicit none
  type cell
    real :: x(4)
  end type
contains
  subroutine s(box)
    type(cell) :: box[*]
    real, allocatable :: v(:)
    real :: y
    allocate(v(4))
    !$omp parallel workshare
    v = box%x
    !$omp end parallel workshare
    y = box[1]%x(1)
  end subroutine
end module
