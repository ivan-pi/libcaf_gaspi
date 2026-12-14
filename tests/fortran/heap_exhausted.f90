! SPDX-License-Identifier: BSD-3-Clause
! Allocation larger than the symmetric heap fails with STAT /= 0.
program heap_exhausted
  use iso_fortran_env, only: int64
  implicit none
  integer(1), allocatable :: big(:)[:]
  integer :: st
  character(len=80) :: msg
  allocate (big(2_int64**40)[*], stat=st, errmsg=msg)
  if (st == 0) error stop 1
  if (index(msg, 'heap') == 0) error stop 2
end program heap_exhausted
