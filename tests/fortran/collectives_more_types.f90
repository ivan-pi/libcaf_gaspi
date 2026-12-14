! SPDX-License-Identifier: BSD-3-Clause
! Collectives on complex and character data, and CO_BROADCAST of a
! character and a derived type.
program collectives_more_types
  use iso_fortran_env, only: real64
  implicit none
  type :: pt
    integer :: id
    real :: x(2)
  end type
  integer :: me, n
  complex :: z
  character(len=6) :: s
  type(pt) :: p
  character(len=80) :: names(0)
  complex(real64) :: zs(0)
  me = this_image()
  n = num_images()

  z = cmplx(me, 1)
  call co_sum (z)
  if (z /= cmplx(n * (n + 1) / 2, n)) error stop 1

  write (s, '(a,i2.2)') 'name', me
  call co_max (s)
  if (s /= 'name' // achar(48 + n / 10) // achar(48 + mod(n, 10))) error stop 2
  write (s, '(a,i2.2)') 'name', me
  call co_min (s)
  if (s /= 'name01') error stop 3

  s = 'xxxxxx'
  if (me == n) s = 'source'
  call co_broadcast (s, n)
  if (s /= 'source') error stop 4

  p = pt(me, [real(me), -1.0])
  call co_broadcast (p, 1)
  if (p%id /= 1 .or. any(p%x /= [1.0, -1.0])) error stop 5

  ! Zero-size arguments synchronise but combine nothing; elements larger
  ! than one byte must not be combined at all.
  call co_min (names)
  call co_sum (zs)
  if (size(names) /= 0 .or. size(zs) /= 0) error stop 6

end program collectives_more_types
