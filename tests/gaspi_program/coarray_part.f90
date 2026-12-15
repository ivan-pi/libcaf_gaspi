! SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1
! Coarray part of the gaspi_program test (main.cc).  MODE 0: return;
! 1: STOP; 2: ERROR STOP 7 on image 2; 4: STOP on image 2 only.
subroutine coarray_part(mode) bind(c)
  use, intrinsic :: iso_c_binding, only: c_int
  implicit none
  integer(c_int), value :: mode
  integer, allocatable :: v[:]
  allocate (v[*])
  v = this_image()
  sync all
  if (v[num_images()] /= num_images()) error stop 'wrong remote value'
  if (mode == 1) stop
  if (mode == 4 .and. this_image() == 2) stop
  if (mode == 2 .and. this_image() == 2) error stop 7
  deallocate (v)
end subroutine coarray_part
