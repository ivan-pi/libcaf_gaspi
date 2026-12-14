! SPDX-License-Identifier: BSD-3-Clause
! CO_BROADCAST of a derived type with an allocatable component.
! gfortran 16 broadcasts the component into each receiver's existing
! storage, so this works when every image has it allocated with the same
! shape; otherwise libcaf_gaspi reports an error (instead of crashing).  Each CO_BROADCAST is in its own procedure: two of them on
! such a type in one scope crash gfortran 16.2 (internal compiler error).
module broadcast_alloc_comp_m
  implicit none
  type :: dyn
    integer, allocatable :: v(:)
  end type
contains
  subroutine bcast (d, source)
    type(dyn), intent(inout) :: d
    integer, intent(in) :: source
    call co_broadcast (d, source)
  end subroutine bcast
  subroutine bcast_stat (d, source, st)
    type(dyn), intent(inout) :: d
    integer, intent(in) :: source
    integer, intent(out) :: st
    call co_broadcast (d, source, stat=st)
  end subroutine bcast_stat
end module broadcast_alloc_comp_m

program broadcast_alloc_comp
  use broadcast_alloc_comp_m
  implicit none
  type(dyn) :: d
  integer :: me, n, st
  me = this_image()
  n = num_images()
  allocate (d%v(3))
  d%v = me
  call bcast (d, n)
  if (any(d%v /= n)) error stop 1
  ! With the component unallocated on the receivers libcaf_gaspi
  ! reports an error; gfortran passes STAT= only to some of the calls it
  ! generates, so that cannot be tested with STAT= here.
  call bcast_stat (d, 1, st)
  if (st /= 0) error stop 2
end program broadcast_alloc_comp
