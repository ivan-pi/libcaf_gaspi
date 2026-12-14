! SPDX-License-Identifier: BSD-3-Clause
! Coindexed reads and writes of a scalar and an array element (compiled
! to prif_get / prif_put by LFortran --coarray=true).
program p2
  implicit none
  integer :: a[*]
  real(8) :: b(5)[*]
  integer :: me, n, right, left, x, i
  me = this_image()
  n = num_images()
  right = merge(1, me + 1, me == n)
  left = merge(n, me - 1, me == 1)
  a = 100 * me
  b = [(real(me*10 + i, 8), i = 1, 5)]
  sync all
  x = a[right]
  if (x /= 100 * right) error stop 1
  a[right] = me
  sync all
  if (a /= left) error stop 2
  b(3)[right] = -1.0_8 * me
  sync all
  if (b(3) /= -1.0_8 * left) error stop 3
  if (b(1) /= real(me*10 + 1, 8)) error stop 4
  if (me == 1) print *, 'ok', n
end program
