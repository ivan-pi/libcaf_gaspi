! SPDX-License-Identifier: BSD-3-Clause
! Coindexed access to allocatable coarrays and transfers between two
! remote images.
program alloc_coarray_access
  implicit none
  real, allocatable :: v(:)[:]
  integer, allocatable :: s[:]
  integer :: me, n, right, left, k, other
  me = this_image()
  n = num_images()
  right = merge(1, me + 1, me == n)
  left = merge(n, me - 1, me == 1)
  allocate (v(0:9)[*], s[*])
  v = [(real(me + k), k = 0, 9)]
  s = me
  sync all
  if (any(v(:)[right] /= [(real(right + k), k = 0, 9)])) error stop 1
  if (v(9)[right] /= real(right + 9)) error stop 2
  if (s[left] /= left) error stop 3
  sync all
  ! Image 1 moves data between two other images.
  if (me == 1 .and. n >= 3) then
    v(0:4)[3] = v(5:9)[2]
    s[3] = s[2]
  end if
  sync all
  if (me == 3 .and. n >= 3) then
    if (any(v(0:4) /= [(real(2 + k), k = 5, 9)])) error stop 4
    if (any(v(5:9) /= [(real(3 + k), k = 5, 9)])) error stop 5
    if (s /= 2) error stop 6
  end if
  deallocate (v, s)
  other = 0
end program alloc_coarray_access
