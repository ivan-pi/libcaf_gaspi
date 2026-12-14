! SPDX-License-Identifier: BSD-3-Clause
! Allocating an allocatable component of a derived-type coarray by
! intrinsic assignment is local to the image, with a size of its own:
! later coarrays must still be at the same place on every image, and
! deallocating the component must not synchronise.
program component_assign
  implicit none
  type :: t
    integer, allocatable :: list(:)
  end type
  type(t) :: p[*]
  integer, allocatable :: v(:)[:]
  integer :: me, n, k
  me = this_image()
  n = num_images()
  p%list = [(k, k = 1, 100 * me)]
  allocate (v(4)[*])
  v = me
  sync all
  do k = 1, n
    if (v(1)[k] /= k) error stop 1
  end do
  if (size(p[n]%list) /= 100 * n) error stop 2
  sync all
  ! Not collective: only some images do it.
  if (mod(me, 2) == 0) deallocate (p%list)
  sync all
  if (mod(me, 2) == 0 .and. allocated(p%list)) error stop 3
  if (mod(me, 2) == 1 .and. size(p%list) /= 100 * me) error stop 4
end program component_assign
