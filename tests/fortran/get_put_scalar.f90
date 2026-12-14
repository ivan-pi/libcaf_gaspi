! SPDX-License-Identifier: BSD-3-Clause
! Coindexed reads and writes of scalars of several types.
program get_put_scalar
  use iso_fortran_env, only: real64
  implicit none
  integer :: i[*], me, n, right, left
  real(real64) :: r[*]
  complex :: c[*]
  logical :: l[*]
  integer(1) :: b[*]
  me = this_image()
  n = num_images()
  right = merge(1, me + 1, me == n)
  left = merge(n, me - 1, me == 1)
  i = 10 * me
  r = 0.5d0 * me
  c = cmplx(me, -me)
  l = mod(me, 2) == 0
  b = int(me, 1)
  sync all
  ! Get from the right neighbour.
  if (i[right] /= 10 * right) error stop 1
  if (r[right] /= 0.5d0 * right) error stop 2
  if (c[right] /= cmplx(right, -right)) error stop 3
  if (l[right] .neqv. (mod(right, 2) == 0)) error stop 4
  if (b[right] /= right) error stop 5
  sync all
  ! Put to the right neighbour, then check what the left one wrote.
  i[right] = 100 + me
  r[right] = -1.0d0 * me
  sync all
  if (i /= 100 + left) error stop 6
  if (r /= -1.0d0 * left) error stop 7
  ! Access to the own image through a coindex.
  i[me] = 7
  if (i /= 7 .or. i[me] /= 7) error stop 8
end program get_put_scalar
