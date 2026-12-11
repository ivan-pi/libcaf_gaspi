! Allocation larger than the symmetric heap fails with STAT /= 0.
program heap_exhausted
  implicit none
  integer(1), allocatable :: big(:)[:]
  integer :: st
  character(len=80) :: msg
  allocate (big(2_8**40)[*], stat=st, errmsg=msg)
  if (st == 0) error stop 1
  if (index(msg, 'heap') == 0) error stop 2
end program heap_exhausted
