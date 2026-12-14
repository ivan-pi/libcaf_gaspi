! SPDX-License-Identifier: BSD-3-Clause
! Coindexed array access: whole arrays, sections, strides, 2-D, and
! vector subscripts.
program get_put_array
  implicit none
  integer, parameter :: m = 12
  integer :: a(m)[*], t(m), me, n, right, left, k, idx(3)
  real :: g(4, 5)[*], h(4, 5), g0(4, 5)
  me = this_image()
  n = num_images()
  right = merge(1, me + 1, me == n)
  left = merge(n, me - 1, me == 1)
  a = [(100 * me + k, k = 1, m)]
  g = reshape([(real(me * 1000 + k), k = 1, 20)], [4, 5])
  sync all

  t = a(:)[right]
  if (any(t /= [(100 * right + k, k = 1, m)])) error stop 1
  t(1:4) = a(3:9:2)[right]
  if (any(t(1:4) /= [(100 * right + k, k = 3, 9, 2)])) error stop 2
  t(1:3) = a(m:m-4:-2)[right]
  if (any(t(1:3) /= [(100 * right + k, k = m, m - 4, -2)])) error stop 3
  idx = [5, 1, 9]
  t(1:3) = a(idx)[right]
  if (any(t(1:3) /= 100 * right + idx)) error stop 4
  h = g(:, :)[right]
  if (any(h /= reshape([(real(right * 1000 + k), k = 1, 20)], [4, 5]))) &
    error stop 5
  if (any(g(2:3, 2:5:3)[right] /= h(2:3, 2:5:3))) error stop 6
  sync all

  a(2:6:2)[right] = [-1, -2, -3] * me
  g(1, :)[right] = -real(me)
  sync all
  if (any(a(2:6:2) /= [-1, -2, -3] * left)) error stop 7
  if (any(a([1, 3, 5, 7]) /= 100 * me + [1, 3, 5, 7])) error stop 8
  if (any(g(1, :) /= -real(left))) error stop 9
  g0 = reshape([(real(me * 1000 + k), k = 1, 20)], [4, 5])
  if (any(g(2:, :) /= g0(2:, :))) error stop 10
end program get_put_array
