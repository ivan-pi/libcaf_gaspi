! SPDX-License-Identifier: BSD-3-Clause
! Run with 1 or more images.
program p
  implicit none
  type inner
    integer, allocatable :: a(:)
  end type inner
  type outer
    type(inner) :: in
  end type outer
  type(outer), allocatable :: x[:]
  allocate (x[*])
  allocate (x%in%a(4))         ! crashes in caf_register
  x%in%a = this_image ()
  sync all
  if (any (x[1]%in%a /= 1)) error stop 1
end program p
