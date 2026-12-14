! SPDX-License-Identifier: BSD-3-Clause
! Allocation and deallocation of coarrays; local access only.
program alloc_dealloc
  use iso_fortran_env, only: real64
  implicit none
  integer :: x[*]
  real(real64) :: s(100)[*]
  integer, allocatable :: a(:)[:]
  real, allocatable :: b(:,:)[:,:]
  integer :: i, n, st
  x = this_image()
  s = real(this_image(), real64)
  do i = 1, 200
    n = 1 + mod(i * 37, 5000)
    allocate (a(n)[*])
    a = i + this_image()
    if (any(a /= i + this_image())) error stop 1
    if (mod(i, 3) == 0) then
      allocate (b(n, 3)[2, *], stat=st)
      if (st /= 0) error stop 2
      b = 1.0
      if (sum(b) /= 3.0 * n) error stop 3
      deallocate (b)
    end if
    deallocate (a)
  end do
  if (x /= this_image()) error stop 4
  if (any(s /= real(this_image(), real64))) error stop 5
end program alloc_dealloc
