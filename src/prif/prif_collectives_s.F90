! Collective subroutines (PRIF 0.8, section 5.13).
! Copyright (C) 2026 The libcaf_gaspi authors.
!
! This file is part of libcaf_gaspi.  libcaf_gaspi is free software; you
! can redistribute it and/or modify it under the terms of the GNU General
! Public License as published by the Free Software Foundation; either
! version 3, or (at your option) any later version.
!
! libcaf_gaspi is distributed in the hope that it will be useful, but
! WITHOUT ANY WARRANTY; without even the implied warranty of
! MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
! General Public License for more details.
!
! Under Section 7 of GPL version 3, you are granted additional
! permissions described in the GCC Runtime Library Exception, version
! 3.1, as published by the Free Software Foundation.
!
! You should have received a copy of the GNU General Public License and
! a copy of the GCC Runtime Library Exception along with this program;
! see the files COPYING and COPYING.RUNTIME respectively.  If not, see
! <http://www.gnu.org/licenses/>.

! The TYPE(*) argument reaches prif_cfi.c as a C descriptor, the only
! way to learn its type.  A result image of 0 means "all images".

submodule (prif:prif_common_s) prif_collectives_s
  use, intrinsic :: iso_c_binding, only: c_funloc
  implicit none

  integer(c_int), parameter :: op_sum = 0, op_min = 1, op_max = 2

  interface
    subroutine c_co_broadcast(a, source_image, stat, errmsg, errmsg_len) &
        bind(C, name='prif_gaspi_co_broadcast')
      import :: c_int, c_ptr, c_size_t
      type(*), intent(inout) :: a(..)
      integer(c_int), value :: source_image
      type(c_ptr), value :: stat, errmsg
      integer(c_size_t), value :: errmsg_len
    end subroutine c_co_broadcast

    subroutine c_co_broadcast_bytes(p, n, source_image, stat, errmsg, &
        errmsg_len) bind(C, name='prif_gaspi_co_broadcast_bytes')
      import :: c_int, c_ptr, c_size_t
      type(c_ptr), value :: p
      integer(c_size_t), value :: n
      integer(c_int), value :: source_image
      type(c_ptr), value :: stat, errmsg
      integer(c_size_t), value :: errmsg_len
    end subroutine c_co_broadcast_bytes

    function c_co_op(op, a, result_image, stat, errmsg, errmsg_len) &
        result(unsupported) bind(C, name='prif_gaspi_co_op')
      import :: c_int, c_ptr, c_size_t
      integer(c_int), value :: op
      type(*), intent(inout) :: a(..)
      integer(c_int), value :: result_image
      type(c_ptr), value :: stat, errmsg
      integer(c_size_t), value :: errmsg_len
      integer(c_int) :: unsupported
    end function c_co_op

    subroutine c_co_reduce(a, op, cdata, result_image, stat, errmsg, &
        errmsg_len) bind(C, name='prif_gaspi_co_reduce')
      import :: c_funptr, c_int, c_ptr, c_size_t
      type(*), intent(inout) :: a(..)
      type(c_funptr), value :: op
      type(c_ptr), value :: cdata
      integer(c_int), value :: result_image
      type(c_ptr), value :: stat, errmsg
      integer(c_size_t), value :: errmsg_len
    end subroutine c_co_reduce

    ! Returns whether this image takes the result, which the contiguous
    ! buffer already holds.
    function c_co_reduce_buffer(p, count, elem, op, cdata, result_image, &
        stat, errmsg, errmsg_len) result(take) &
        bind(C, name='prif_gaspi_co_reduce_buffer')
      import :: c_funptr, c_int, c_ptr, c_size_t
      type(c_ptr), value :: p
      integer(c_size_t), value :: count, elem
      type(c_funptr), value :: op
      type(c_ptr), value :: cdata
      integer(c_int), value :: result_image
      type(c_ptr), value :: stat, errmsg
      integer(c_size_t), value :: errmsg_len
      integer(c_int) :: take
    end function c_co_reduce_buffer
  end interface

contains

  ! CO_SUM, CO_MIN or CO_MAX on A.
  subroutine co_op(op, name, a, result_image, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: op
    character(len=*), intent(in) :: name
    type(*), intent(inout) :: a(..)
    integer(c_int), intent(in), optional :: result_image
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int), target :: s
    character(kind=c_char), target :: buf(msg_len)
    integer(c_int) :: root
    root = 0
    if (present(result_image)) root = result_image
    if (present(stat)) then
      if (c_co_op(op, a, root, c_loc(s), c_loc(buf), &
          int(msg_len, c_size_t)) /= 0) call unsupported(name)
      call finish(s, buf, stat, errmsg, errmsg_alloc)
    else
      if (c_co_op(op, a, root, c_null_ptr, c_null_ptr, 0_c_size_t) /= 0) &
          call unsupported(name)
    end if
  end subroutine co_op

  subroutine unsupported(name)
    character(len=*), intent(in) :: name
    error stop 'libcaf_gaspi: ' // name // ': unsupported argument type'
  end subroutine unsupported

  module subroutine prif_co_broadcast(a, source_image, stat, errmsg, &
      errmsg_alloc)
    type(*), intent(inout), target :: a(..)
    integer(c_int), intent(in) :: source_image
    integer(c_int), optional, intent(out) :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int), target :: s
    character(kind=c_char), target :: buf(msg_len)
    if (present(stat)) then
      call c_co_broadcast(a, source_image, c_loc(s), c_loc(buf), &
          int(msg_len, c_size_t))
      call finish(s, buf, stat, errmsg, errmsg_alloc)
    else
      call c_co_broadcast(a, source_image, c_null_ptr, c_null_ptr, &
          0_c_size_t)
    end if
  end subroutine prif_co_broadcast

  module subroutine prif_co_broadcast_cptr(a_ptr, size_in_bytes, &
      source_image, stat, errmsg, errmsg_alloc)
    type(c_ptr), intent(in) :: a_ptr
    integer(c_size_t), intent(in) :: size_in_bytes
    integer(c_int), intent(in) :: source_image
    integer(c_int), optional, intent(out) :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int), target :: s
    character(kind=c_char), target :: buf(msg_len)
    if (present(stat)) then
      call c_co_broadcast_bytes(a_ptr, size_in_bytes, source_image, &
          c_loc(s), c_loc(buf), int(msg_len, c_size_t))
      call finish(s, buf, stat, errmsg, errmsg_alloc)
    else
      call c_co_broadcast_bytes(a_ptr, size_in_bytes, source_image, &
          c_null_ptr, c_null_ptr, 0_c_size_t)
    end if
  end subroutine prif_co_broadcast_cptr

  module subroutine prif_co_sum(a, result_image, stat, errmsg, errmsg_alloc)
    type(*), intent(inout), target :: a(..)
    integer(c_int), intent(in), optional :: result_image
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call co_op(op_sum, 'prif_co_sum', a, result_image, stat, errmsg, &
        errmsg_alloc)
  end subroutine prif_co_sum

  module subroutine prif_co_min(a, result_image, stat, errmsg, errmsg_alloc)
    type(*), intent(inout), target :: a(..)
    integer(c_int), intent(in), optional :: result_image
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call co_op(op_min, 'prif_co_min', a, result_image, stat, errmsg, &
        errmsg_alloc)
  end subroutine prif_co_min

  module subroutine prif_co_max(a, result_image, stat, errmsg, errmsg_alloc)
    type(*), intent(inout), target :: a(..)
    integer(c_int), intent(in), optional :: result_image
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call co_op(op_max, 'prif_co_max', a, result_image, stat, errmsg, &
        errmsg_alloc)
  end subroutine prif_co_max

  module subroutine prif_co_min_character(a, result_image, stat, errmsg, &
      errmsg_alloc)
    character(len=*, kind=c_char), intent(inout), target :: a(..)
    integer(c_int), intent(in), optional :: result_image
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call co_op(op_min, 'prif_co_min_character', a, result_image, stat, &
        errmsg, errmsg_alloc)
  end subroutine prif_co_min_character

  module subroutine prif_co_max_character(a, result_image, stat, errmsg, &
      errmsg_alloc)
    character(len=*, kind=c_char), intent(inout), target :: a(..)
    integer(c_int), intent(in), optional :: result_image
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call co_op(op_max, 'prif_co_max_character', a, result_image, stat, &
        errmsg, errmsg_alloc)
  end subroutine prif_co_max_character

  ! CO_REDUCE: the runtime's reduction tree, calling OPERATION_WRAPPER on
  ! one pair of elements at a time (prif_cfi.c).
  module subroutine prif_co_reduce(a, operation_wrapper, cdata, &
      result_image, stat, errmsg, errmsg_alloc)
    type(*), intent(inout), target :: a(..)
    procedure(prif_operation_wrapper_interface), pointer, intent(in) :: &
        operation_wrapper
    type(c_ptr), intent(in), value :: cdata
    integer(c_int), intent(in), optional :: result_image
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int), target :: s
    character(kind=c_char), target :: buf(msg_len)
    integer(c_int) :: root
    procedure(prif_operation_wrapper_interface), pointer :: op
    ! Through a local pointer: see prif_allocate_coarray.
    op => operation_wrapper
    root = 0
    if (present(result_image)) root = result_image
    if (present(stat)) then
      call c_co_reduce(a, c_funloc(op), cdata, root, &
          c_loc(s), c_loc(buf), int(msg_len, c_size_t))
      call finish(s, buf, stat, errmsg, errmsg_alloc)
    else
      call c_co_reduce(a, c_funloc(op), cdata, root, &
          c_null_ptr, c_null_ptr, 0_c_size_t)
    end if
  end subroutine prif_co_reduce

  module subroutine prif_co_reduce_cptr(a_ptr, element_size, element_count, &
      operation_wrapper, cdata, result_image, stat, errmsg, errmsg_alloc)
    type(c_ptr), intent(in) :: a_ptr
    integer(c_size_t), intent(in) :: element_size
    integer(c_size_t), intent(in) :: element_count
    procedure(prif_operation_wrapper_interface), pointer, intent(in) :: &
        operation_wrapper
    type(c_ptr), intent(in), value :: cdata
    integer(c_int), intent(in), optional :: result_image
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int), target :: s
    character(kind=c_char), target :: buf(msg_len)
    integer(c_int) :: root, take
    procedure(prif_operation_wrapper_interface), pointer :: op
    op => operation_wrapper
    root = 0
    if (present(result_image)) root = result_image
    if (present(stat)) then
      take = c_co_reduce_buffer(a_ptr, element_count, element_size, &
          c_funloc(op), cdata, root, c_loc(s), c_loc(buf), &
          int(msg_len, c_size_t))
      call finish(s, buf, stat, errmsg, errmsg_alloc)
    else
      take = c_co_reduce_buffer(a_ptr, element_count, element_size, &
          c_funloc(op), cdata, root, c_null_ptr, c_null_ptr, &
          0_c_size_t)
    end if
  end subroutine prif_co_reduce_cptr

end submodule prif_collectives_s
