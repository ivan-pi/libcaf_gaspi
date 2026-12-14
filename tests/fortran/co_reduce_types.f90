! SPDX-License-Identifier: BSD-3-Clause
! CO_REDUCE with complex and 128-bit integer operations.  A COMPLEX or
! INTEGER(16) function result is returned in registers like the C type of
! the same kind, not through a pointer, so the library has to call the
! operation with the matching C signature.
program co_reduce_types
  use iso_fortran_env, only: real32, real64
  implicit none
  ! 128-bit integers where the compiler has them (gfortran, flang); ifx
  ! and nagfor have none, so they test the widest kind they have instead.
  integer, parameter :: i16 = merge(selected_int_kind(30), selected_int_kind(18), &
                                    selected_int_kind(30) > 0)
  complex(real32) :: c4(2), e4(2)
  complex(real64) :: c8, e8, v8
  integer(i16) :: k, ek
  integer :: me, n, j

  me = this_image()
  n = num_images()

  c4 = [cmplx(me, -me, real32), cmplx(1, me, real32)]
  call co_reduce (c4, mul4)
  e4 = 1
  do j = 1, n
    e4 = e4 * [cmplx(j, -j, real32), cmplx(1, j, real32)]
  end do
  if (any(c4 /= e4)) error stop 1

  c8 = cmplx(1, me, real64)
  call co_reduce (c8, mul8)
  e8 = 1
  do j = 1, n
    e8 = e8 * cmplx(1, j, real64)
  end do
  if (c8 /= e8) error stop 2

  v8 = cmplx(me, 2, real64)
  call co_reduce (v8, mul8_value, result_image=n)
  e8 = 1
  do j = 1, n
    e8 = e8 * cmplx(j, 2, real64)
  end do
  if (me == n .and. v8 /= e8) error stop 3

  k = (2_i16**(digits(k) - 8) + 1) * me
  call co_reduce (k, add16)
  ek = (2_i16**(digits(k) - 8) + 1) * (n * (n + 1) / 2)
  if (k /= ek) error stop 4

contains

  pure complex(real32) function mul4 (a, b)
    complex(real32), intent(in) :: a, b
    mul4 = a * b
  end function mul4

  pure complex(real64) function mul8 (a, b)
    complex(real64), intent(in) :: a, b
    mul8 = a * b
  end function mul8

  pure complex(real64) function mul8_value (a, b)
    complex(real64), value :: a, b
    mul8_value = a * b
  end function mul8_value

  pure integer(i16) function add16 (a, b)
    integer(i16), intent(in) :: a, b
    add16 = a + b
  end function add16

end program co_reduce_types
