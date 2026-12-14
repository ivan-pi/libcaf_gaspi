! SPDX-License-Identifier: BSD-3-Clause
! MOVE_ALLOC hands a coarray to another variable without the library
! knowing; deallocating it later must not touch the variable it came
! from, which may have been allocated again since.
program move_alloc_coarray
  implicit none
  integer, allocatable :: a(:)[:], b(:)[:]
  integer :: me, n
  me = this_image()
  n = num_images()
  allocate (a(10)[*])
  a = me
  call move_alloc (a, b)
  if (allocated(a)) error stop 1
  allocate (a(20)[*])
  a = 2 * me
  sync all
  deallocate (b)
  if (.not. allocated(a)) error stop 2
  if (size(a) /= 20) error stop 3
  sync all
  if (a(20)[n] /= 2 * n) error stop 4
  ! Image N must not stop while the others still read from it.
  sync all
end program move_alloc_coarray
