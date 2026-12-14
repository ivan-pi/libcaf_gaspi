! SPDX-License-Identifier: BSD-3-Clause
! libcaf_shmem: coindexed reference through a pointer component whose
! target is not a coarray crashes with SIGSEGV (run with 2 images).
program p
  implicit none
  type box
    integer, pointer :: data(:)
  end type
  type(box), allocatable :: src[:]
  integer, allocatable, target :: local(:)
  integer :: other, i
  allocate(src[*])
  local = [(100*this_image() + i, i = 1, 4)]
  src%data => local
  sync all
  other = modulo(this_image(), num_images()) + 1
  ! Read from the other image's pointer target
  if (src[other]%data(3) /= 100*other + 3) error stop 1
  ! Write to it
  src[other]%data(2) = -this_image()
  sync all
  if (num_images() > 1) then
    if (local(2) /= -(modulo(this_image() - 2, num_images()) + 1)) error stop 2
  end if
  if (this_image() == 1) print *, 'PASS'
end program p
