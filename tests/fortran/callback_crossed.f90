! SPDX-License-Identifier: BSD-3-Clause
! Two images read from each other with an allocatable vector subscript
! at the same time.  gfortran fetches such a subscript from the reading
! image inside the accessor (a callback); while each image serves the
! other's read, both callbacks must still be answered.
program callback_crossed
  implicit none
  integer :: a(10)[*]
  integer, allocatable :: idx(:)
  integer :: t(3), me, partner, i, k
  me = this_image()
  partner = merge(me + 1, me - 1, mod(me, 2) == 1)
  if (partner > num_images()) partner = me
  a = [(100 * me + k, k = 1, 10)]
  allocate (idx(3))
  idx = [1, 3, 5]
  sync all
  do i = 1, 200
    t = a(idx)[partner]
    if (any(t /= 100 * partner + idx)) error stop 1
  end do
  sync all
end program callback_crossed
