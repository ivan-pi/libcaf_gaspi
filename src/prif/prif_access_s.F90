! Strided access, put with notify, events, notify wait, locks, CRITICAL
! and atomic memory operations (PRIF 0.8, sections 5.6 - 5.11, 5.14).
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

! Events, notify variables, locks and the CRITICAL coarray are 64-bit
! words updated with GASPI atomics (prif_runtime.cc).  A put with
! NOTIFY= completes the data first, then increments the notify word.
! The procedure bodies follow a few patterns and were generated from the
! specification's interfaces; keep them in that shape.

submodule (prif:prif_common_s) prif_access_s
  implicit none

  ! Operations of prif_gaspi_atomic.
  integer(c_int), parameter :: op_add = 0, op_and = 1, op_or = 2, &
      op_xor = 3, op_define = 4, op_ref = 5, op_cas = 6

  ! Lock outcomes of prif_gaspi_lock / _unlock (prif_runtime.cc).
  integer(c_int), parameter :: lock_held_by_me = 2001, &
      lock_not_locked = 2002, lock_held_by_other = 2003

  interface
    function c_strided(put, image, remote, rstride, local, lstride, elem, &
        extent, rank) result(status) bind(C, name='prif_gaspi_strided')
      import :: c_int, c_intptr_t, c_ptr, c_ptrdiff_t, c_size_t
      integer(c_int), value :: put, image
      integer(c_intptr_t), value :: remote
      integer(c_ptrdiff_t), intent(in) :: rstride(*), lstride(*)
      type(c_ptr), value :: local
      integer(c_size_t), value :: elem
      integer(c_size_t), intent(in) :: extent(*)
      integer(c_int), value :: rank
      integer(c_int) :: status
    end function c_strided

    function c_atomic(op, image, remote, value, compare, old) &
        result(status) bind(C, name='prif_gaspi_atomic')
      import :: c_int, c_int64_t, c_intptr_t
      integer(c_int), value :: op, image
      integer(c_intptr_t), value :: remote
      integer(c_int64_t), value :: value, compare
      integer(c_int64_t), intent(out) :: old
      integer(c_int) :: status
    end function c_atomic

    function c_counter_wait(local, count) result(status) &
        bind(C, name='prif_gaspi_counter_wait')
      import :: c_int, c_int64_t, c_ptr
      type(c_ptr), value :: local
      integer(c_int64_t), value :: count
      integer(c_int) :: status
    end function c_counter_wait

    function c_lock(image, remote, try_only, acquired) result(status) &
        bind(C, name='prif_gaspi_lock')
      import :: c_int, c_intptr_t
      integer(c_int), value :: image, try_only
      integer(c_intptr_t), value :: remote
      integer(c_int), intent(out) :: acquired
      integer(c_int) :: status
    end function c_lock

    function c_unlock(image, remote) result(status) &
        bind(C, name='prif_gaspi_unlock')
      import :: c_int, c_intptr_t
      integer(c_int), value :: image
      integer(c_intptr_t), value :: remote
      integer(c_int) :: status
    end function c_unlock
  end interface

contains

  ! An atomic operation; atomics have STAT= only.
  subroutine atomic(op, image, remote, value, compare, old, what, stat)
    integer(c_int), intent(in) :: op, image
    integer(c_intptr_t), intent(in) :: remote
    integer(c_int64_t), intent(in) :: value, compare
    integer(c_int64_t), intent(out) :: old
    character(len=*), intent(in) :: what
    integer(c_int), intent(out), optional :: stat
    old = 0
    call transferred(c_atomic(op, image, remote, value, compare, old), &
        what, stat)
  end subroutine atomic

  ! Report the outcome CODE of a LOCK or UNLOCK.
  subroutine lock_outcome(code, what, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: code
    character(len=*), intent(in) :: what
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int) :: s
    character(len=:), allocatable :: msg
    select case (code)
    case (lock_held_by_me)
      s = PRIF_STAT_LOCKED
      msg = what // ': lock variable already locked by this image'
    case (lock_not_locked)
      s = PRIF_STAT_UNLOCKED
      msg = what // ': lock variable is not locked'
    case (lock_held_by_other)
      s = PRIF_STAT_LOCKED_OTHER_IMAGE
      msg = what // ': lock variable is locked by another image'
    case default
      call transferred(code, what, stat, errmsg, errmsg_alloc)
      return
    end select
    if (.not. present(stat)) error stop msg
    stat = s
    if (present(errmsg)) errmsg = msg
    if (present(errmsg_alloc)) errmsg_alloc = msg
  end subroutine lock_outcome

  module subroutine prif_get_strided(image_num, coarray_handle, offset, &
      remote_stride, current_image_buffer, current_image_stride, &
      element_size, extent, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(c_ptrdiff_t), intent(in) :: remote_stride(:)
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_ptrdiff_t), intent(in) :: current_image_stride(:)
    integer(c_size_t), intent(in) :: element_size
    integer(c_size_t), intent(in) :: extent(:)
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int) :: s
    call transferred(c_strided(0_c_int, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        remote_stride, current_image_buffer, current_image_stride, &
        element_size, extent, size(extent, kind=c_int)), 'prif_get_strided', s, &
        errmsg, errmsg_alloc)
    if (present(stat)) then
      stat = s
    else if (s /= 0) then
      error stop 'prif_get_strided'
    end if
  end subroutine prif_get_strided

  module subroutine prif_get_strided_indirect(image_num, remote_ptr, &
      remote_stride, current_image_buffer, current_image_stride, &
      element_size, extent, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: remote_ptr
    integer(c_ptrdiff_t), intent(in) :: remote_stride(:)
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_ptrdiff_t), intent(in) :: current_image_stride(:)
    integer(c_size_t), intent(in) :: element_size
    integer(c_size_t), intent(in) :: extent(:)
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int) :: s
    call transferred(c_strided(0_c_int, image_num, &
        remote_ptr, &
        remote_stride, current_image_buffer, current_image_stride, &
        element_size, extent, size(extent, kind=c_int)), 'prif_get_strided_indirect', s, &
        errmsg, errmsg_alloc)
    if (present(stat)) then
      stat = s
    else if (s /= 0) then
      error stop 'prif_get_strided_indirect'
    end if
  end subroutine prif_get_strided_indirect

  module subroutine prif_put_strided(image_num, coarray_handle, offset, &
      remote_stride, current_image_buffer, current_image_stride, &
      element_size, extent, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(c_ptrdiff_t), intent(in) :: remote_stride(:)
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_ptrdiff_t), intent(in) :: current_image_stride(:)
    integer(c_size_t), intent(in) :: element_size
    integer(c_size_t), intent(in) :: extent(:)
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int) :: s
    call transferred(c_strided(1_c_int, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        remote_stride, current_image_buffer, current_image_stride, &
        element_size, extent, size(extent, kind=c_int)), 'prif_put_strided', s, &
        errmsg, errmsg_alloc)
    if (present(stat)) then
      stat = s
    else if (s /= 0) then
      error stop 'prif_put_strided'
    end if
  end subroutine prif_put_strided

  module subroutine prif_put_strided_indirect(image_num, remote_ptr, &
      remote_stride, current_image_buffer, current_image_stride, &
      element_size, extent, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: remote_ptr
    integer(c_ptrdiff_t), intent(in) :: remote_stride(:)
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_ptrdiff_t), intent(in) :: current_image_stride(:)
    integer(c_size_t), intent(in) :: element_size
    integer(c_size_t), intent(in) :: extent(:)
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int) :: s
    call transferred(c_strided(1_c_int, image_num, &
        remote_ptr, &
        remote_stride, current_image_buffer, current_image_stride, &
        element_size, extent, size(extent, kind=c_int)), 'prif_put_strided_indirect', s, &
        errmsg, errmsg_alloc)
    if (present(stat)) then
      stat = s
    else if (s /= 0) then
      error stop 'prif_put_strided_indirect'
    end if
  end subroutine prif_put_strided_indirect

  module subroutine prif_put_strided_with_notify(image_num, coarray_handle, &
      offset, remote_stride, current_image_buffer, current_image_stride, &
      element_size, extent, notify_coarray_handle, notify_offset, stat, &
      errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(c_ptrdiff_t), intent(in) :: remote_stride(:)
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_ptrdiff_t), intent(in) :: current_image_stride(:)
    integer(c_size_t), intent(in) :: element_size
    integer(c_size_t), intent(in) :: extent(:)
    type(prif_coarray_handle), intent(in) :: notify_coarray_handle
    integer(c_size_t), intent(in) :: notify_offset
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int) :: s
    integer(c_int64_t) :: old
    call transferred(c_strided(1_c_int, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        remote_stride, current_image_buffer, current_image_stride, &
        element_size, extent, size(extent, kind=c_int)), 'prif_put_strided_with_notify', s, &
        errmsg, errmsg_alloc)
    if (s == 0) call transferred(c_atomic(op_add, image_num, &
        remote_address(desc(notify_coarray_handle), image_num, notify_offset), 1_c_int64_t, &
        0_c_int64_t, old), 'prif_put_strided_with_notify', s, errmsg, errmsg_alloc)
    if (present(stat)) then
      stat = s
    else if (s /= 0) then
      error stop 'prif_put_strided_with_notify'
    end if
  end subroutine prif_put_strided_with_notify

  module subroutine prif_put_with_notify(image_num, coarray_handle, offset, &
      current_image_buffer, size_in_bytes, notify_coarray_handle, &
      notify_offset, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_size_t), intent(in) :: size_in_bytes
    type(prif_coarray_handle), intent(in) :: notify_coarray_handle
    integer(c_size_t), intent(in) :: notify_offset
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int) :: s
    integer(c_int64_t) :: old
    call transferred(c_transfer(1_c_int, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        current_image_buffer, size_in_bytes), 'prif_put_with_notify', s, errmsg, &
        errmsg_alloc)
    if (s == 0) call transferred(c_atomic(op_add, image_num, &
        remote_address(desc(notify_coarray_handle), image_num, notify_offset), 1_c_int64_t, &
        0_c_int64_t, old), 'prif_put_with_notify', s, errmsg, errmsg_alloc)
    if (present(stat)) then
      stat = s
    else if (s /= 0) then
      error stop 'prif_put_with_notify'
    end if
  end subroutine prif_put_with_notify

  module subroutine prif_put_strided_with_notify_indirect(image_num, &
      coarray_handle, offset, remote_stride, current_image_buffer, &
      current_image_stride, element_size, extent, notify_ptr, stat, errmsg, &
      errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(c_ptrdiff_t), intent(in) :: remote_stride(:)
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_ptrdiff_t), intent(in) :: current_image_stride(:)
    integer(c_size_t), intent(in) :: element_size
    integer(c_size_t), intent(in) :: extent(:)
    integer(c_intptr_t), intent(in) :: notify_ptr
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int) :: s
    integer(c_int64_t) :: old
    call transferred(c_strided(1_c_int, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        remote_stride, current_image_buffer, current_image_stride, &
        element_size, extent, size(extent, kind=c_int)), 'prif_put_strided_with_notify_indirect', s, &
        errmsg, errmsg_alloc)
    if (s == 0) call transferred(c_atomic(op_add, image_num, &
        notify_ptr, 1_c_int64_t, &
        0_c_int64_t, old), 'prif_put_strided_with_notify_indirect', s, errmsg, errmsg_alloc)
    if (present(stat)) then
      stat = s
    else if (s /= 0) then
      error stop 'prif_put_strided_with_notify_indirect'
    end if
  end subroutine prif_put_strided_with_notify_indirect

  module subroutine prif_put_with_notify_indirect(image_num, coarray_handle, &
      offset, current_image_buffer, size_in_bytes, notify_ptr, stat, errmsg, &
      errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_size_t), intent(in) :: size_in_bytes
    integer(c_intptr_t), intent(in) :: notify_ptr
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int) :: s
    integer(c_int64_t) :: old
    call transferred(c_transfer(1_c_int, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        current_image_buffer, size_in_bytes), 'prif_put_with_notify_indirect', s, errmsg, &
        errmsg_alloc)
    if (s == 0) call transferred(c_atomic(op_add, image_num, &
        notify_ptr, 1_c_int64_t, &
        0_c_int64_t, old), 'prif_put_with_notify_indirect', s, errmsg, errmsg_alloc)
    if (present(stat)) then
      stat = s
    else if (s /= 0) then
      error stop 'prif_put_with_notify_indirect'
    end if
  end subroutine prif_put_with_notify_indirect

  module subroutine prif_put_strided_indirect_with_notify(image_num, &
      remote_ptr, remote_stride, current_image_buffer, current_image_stride, &
      element_size, extent, notify_coarray_handle, notify_offset, stat, &
      errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: remote_ptr
    integer(c_ptrdiff_t), intent(in) :: remote_stride(:)
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_ptrdiff_t), intent(in) :: current_image_stride(:)
    integer(c_size_t), intent(in) :: element_size
    integer(c_size_t), intent(in) :: extent(:)
    type(prif_coarray_handle), intent(in) :: notify_coarray_handle
    integer(c_size_t), intent(in) :: notify_offset
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int) :: s
    integer(c_int64_t) :: old
    call transferred(c_strided(1_c_int, image_num, &
        remote_ptr, &
        remote_stride, current_image_buffer, current_image_stride, &
        element_size, extent, size(extent, kind=c_int)), 'prif_put_strided_indirect_with_notify', s, &
        errmsg, errmsg_alloc)
    if (s == 0) call transferred(c_atomic(op_add, image_num, &
        remote_address(desc(notify_coarray_handle), image_num, notify_offset), 1_c_int64_t, &
        0_c_int64_t, old), 'prif_put_strided_indirect_with_notify', s, errmsg, errmsg_alloc)
    if (present(stat)) then
      stat = s
    else if (s /= 0) then
      error stop 'prif_put_strided_indirect_with_notify'
    end if
  end subroutine prif_put_strided_indirect_with_notify

  module subroutine prif_put_indirect_with_notify(image_num, remote_ptr, &
      current_image_buffer, size_in_bytes, notify_coarray_handle, &
      notify_offset, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: remote_ptr
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_size_t), intent(in) :: size_in_bytes
    type(prif_coarray_handle), intent(in) :: notify_coarray_handle
    integer(c_size_t), intent(in) :: notify_offset
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int) :: s
    integer(c_int64_t) :: old
    call transferred(c_transfer(1_c_int, image_num, &
        remote_ptr, &
        current_image_buffer, size_in_bytes), 'prif_put_indirect_with_notify', s, errmsg, &
        errmsg_alloc)
    if (s == 0) call transferred(c_atomic(op_add, image_num, &
        remote_address(desc(notify_coarray_handle), image_num, notify_offset), 1_c_int64_t, &
        0_c_int64_t, old), 'prif_put_indirect_with_notify', s, errmsg, errmsg_alloc)
    if (present(stat)) then
      stat = s
    else if (s /= 0) then
      error stop 'prif_put_indirect_with_notify'
    end if
  end subroutine prif_put_indirect_with_notify

  module subroutine &
      prif_put_strided_indirect_with_notify_indirect(image_num, remote_ptr, &
      remote_stride, current_image_buffer, current_image_stride, &
      element_size, extent, notify_ptr, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: remote_ptr
    integer(c_ptrdiff_t), intent(in) :: remote_stride(:)
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_ptrdiff_t), intent(in) :: current_image_stride(:)
    integer(c_size_t), intent(in) :: element_size
    integer(c_size_t), intent(in) :: extent(:)
    integer(c_intptr_t), intent(in) :: notify_ptr
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int) :: s
    integer(c_int64_t) :: old
    call transferred(c_strided(1_c_int, image_num, &
        remote_ptr, &
        remote_stride, current_image_buffer, current_image_stride, &
        element_size, extent, size(extent, kind=c_int)), 'prif_put_strided_indirect_with_notify_indirect', s, &
        errmsg, errmsg_alloc)
    if (s == 0) call transferred(c_atomic(op_add, image_num, &
        notify_ptr, 1_c_int64_t, &
        0_c_int64_t, old), 'prif_put_strided_indirect_with_notify_indirect', s, errmsg, errmsg_alloc)
    if (present(stat)) then
      stat = s
    else if (s /= 0) then
      error stop 'prif_put_strided_indirect_with_notify_indirect'
    end if
  end subroutine prif_put_strided_indirect_with_notify_indirect

  module subroutine prif_put_indirect_with_notify_indirect(image_num, &
      remote_ptr, current_image_buffer, size_in_bytes, notify_ptr, stat, &
      errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: remote_ptr
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_size_t), intent(in) :: size_in_bytes
    integer(c_intptr_t), intent(in) :: notify_ptr
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int) :: s
    integer(c_int64_t) :: old
    call transferred(c_transfer(1_c_int, image_num, &
        remote_ptr, &
        current_image_buffer, size_in_bytes), 'prif_put_indirect_with_notify_indirect', s, errmsg, &
        errmsg_alloc)
    if (s == 0) call transferred(c_atomic(op_add, image_num, &
        notify_ptr, 1_c_int64_t, &
        0_c_int64_t, old), 'prif_put_indirect_with_notify_indirect', s, errmsg, errmsg_alloc)
    if (present(stat)) then
      stat = s
    else if (s /= 0) then
      error stop 'prif_put_indirect_with_notify_indirect'
    end if
  end subroutine prif_put_indirect_with_notify_indirect

  module subroutine prif_atomic_add(image_num, coarray_handle, offset, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_add, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_add', stat)
  end subroutine prif_atomic_add

  module subroutine prif_atomic_fetch_add(image_num, coarray_handle, offset, &
      value, old, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_add, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_fetch_add', stat)
    old = old_word
  end subroutine prif_atomic_fetch_add

  module subroutine prif_atomic_add_indirect(image_num, atom_remote_ptr, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_add, image_num, &
        atom_remote_ptr, &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_add_indirect', stat)
  end subroutine prif_atomic_add_indirect

  module subroutine prif_atomic_fetch_add_indirect(image_num, &
      atom_remote_ptr, value, old, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_add, image_num, &
        atom_remote_ptr, &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_fetch_add_indirect', stat)
    old = old_word
  end subroutine prif_atomic_fetch_add_indirect

  module subroutine prif_atomic_and(image_num, coarray_handle, offset, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_and, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_and', stat)
  end subroutine prif_atomic_and

  module subroutine prif_atomic_fetch_and(image_num, coarray_handle, offset, &
      value, old, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_and, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_fetch_and', stat)
    old = old_word
  end subroutine prif_atomic_fetch_and

  module subroutine prif_atomic_and_indirect(image_num, atom_remote_ptr, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_and, image_num, &
        atom_remote_ptr, &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_and_indirect', stat)
  end subroutine prif_atomic_and_indirect

  module subroutine prif_atomic_fetch_and_indirect(image_num, &
      atom_remote_ptr, value, old, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_and, image_num, &
        atom_remote_ptr, &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_fetch_and_indirect', stat)
    old = old_word
  end subroutine prif_atomic_fetch_and_indirect

  module subroutine prif_atomic_or(image_num, coarray_handle, offset, value, &
      stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_or, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_or', stat)
  end subroutine prif_atomic_or

  module subroutine prif_atomic_fetch_or(image_num, coarray_handle, offset, &
      value, old, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_or, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_fetch_or', stat)
    old = old_word
  end subroutine prif_atomic_fetch_or

  module subroutine prif_atomic_or_indirect(image_num, atom_remote_ptr, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_or, image_num, &
        atom_remote_ptr, &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_or_indirect', stat)
  end subroutine prif_atomic_or_indirect

  module subroutine prif_atomic_fetch_or_indirect(image_num, &
      atom_remote_ptr, value, old, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_or, image_num, &
        atom_remote_ptr, &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_fetch_or_indirect', stat)
    old = old_word
  end subroutine prif_atomic_fetch_or_indirect

  module subroutine prif_atomic_xor(image_num, coarray_handle, offset, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_xor, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_xor', stat)
  end subroutine prif_atomic_xor

  module subroutine prif_atomic_fetch_xor(image_num, coarray_handle, offset, &
      value, old, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_xor, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_fetch_xor', stat)
    old = old_word
  end subroutine prif_atomic_fetch_xor

  module subroutine prif_atomic_xor_indirect(image_num, atom_remote_ptr, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_xor, image_num, &
        atom_remote_ptr, &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_xor_indirect', stat)
  end subroutine prif_atomic_xor_indirect

  module subroutine prif_atomic_fetch_xor_indirect(image_num, &
      atom_remote_ptr, value, old, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_xor, image_num, &
        atom_remote_ptr, &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_fetch_xor_indirect', stat)
    old = old_word
  end subroutine prif_atomic_fetch_xor_indirect

  module subroutine prif_atomic_define_int(image_num, coarray_handle, &
      offset, value, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_define, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_define_int', stat)
  end subroutine prif_atomic_define_int

  module subroutine prif_atomic_define_logical(image_num, coarray_handle, &
      offset, value, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_define, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        merge(1_c_int64_t, 0_c_int64_t, value), &
        0_c_int64_t, old_word, 'prif_atomic_define_logical', stat)
  end subroutine prif_atomic_define_logical

  module subroutine prif_atomic_ref_int(image_num, coarray_handle, offset, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: value
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_ref, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        0_c_int64_t, &
        0_c_int64_t, old_word, 'prif_atomic_ref_int', stat)
    value = old_word
  end subroutine prif_atomic_ref_int

  module subroutine prif_atomic_ref_logical(image_num, coarray_handle, &
      offset, value, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(out) :: value
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_ref, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        0_c_int64_t, &
        0_c_int64_t, old_word, 'prif_atomic_ref_logical', stat)
    value = old_word /= 0
  end subroutine prif_atomic_ref_logical

  module subroutine prif_atomic_cas_int(image_num, coarray_handle, offset, &
      old, compare, new, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: compare
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: new
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_cas, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        int(new, c_int64_t), &
        int(compare, c_int64_t), old_word, 'prif_atomic_cas_int', stat)
    old = old_word
  end subroutine prif_atomic_cas_int

  module subroutine prif_atomic_cas_logical(image_num, coarray_handle, &
      offset, old, compare, new, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(out) :: old
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(in) :: compare
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(in) :: new
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_cas, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        merge(1_c_int64_t, 0_c_int64_t, new), &
        merge(1_c_int64_t, 0_c_int64_t, compare), old_word, 'prif_atomic_cas_logical', stat)
    old = old_word /= 0
  end subroutine prif_atomic_cas_logical

  module subroutine prif_atomic_define_int_indirect(image_num, &
      atom_remote_ptr, value, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_define, image_num, &
        atom_remote_ptr, &
        int(value, c_int64_t), &
        0_c_int64_t, old_word, 'prif_atomic_define_int_indirect', stat)
  end subroutine prif_atomic_define_int_indirect

  module subroutine prif_atomic_define_logical_indirect(image_num, &
      atom_remote_ptr, value, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_define, image_num, &
        atom_remote_ptr, &
        merge(1_c_int64_t, 0_c_int64_t, value), &
        0_c_int64_t, old_word, 'prif_atomic_define_logical_indirect', stat)
  end subroutine prif_atomic_define_logical_indirect

  module subroutine prif_atomic_ref_int_indirect(image_num, atom_remote_ptr, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: value
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_ref, image_num, &
        atom_remote_ptr, &
        0_c_int64_t, &
        0_c_int64_t, old_word, 'prif_atomic_ref_int_indirect', stat)
    value = old_word
  end subroutine prif_atomic_ref_int_indirect

  module subroutine prif_atomic_ref_logical_indirect(image_num, &
      atom_remote_ptr, value, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(out) :: value
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_ref, image_num, &
        atom_remote_ptr, &
        0_c_int64_t, &
        0_c_int64_t, old_word, 'prif_atomic_ref_logical_indirect', stat)
    value = old_word /= 0
  end subroutine prif_atomic_ref_logical_indirect

  module subroutine prif_atomic_cas_int_indirect(image_num, atom_remote_ptr, &
      old, compare, new, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: compare
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: new
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_cas, image_num, &
        atom_remote_ptr, &
        int(new, c_int64_t), &
        int(compare, c_int64_t), old_word, 'prif_atomic_cas_int_indirect', stat)
    old = old_word
  end subroutine prif_atomic_cas_int_indirect

  module subroutine prif_atomic_cas_logical_indirect(image_num, &
      atom_remote_ptr, old, compare, new, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(out) :: old
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(in) :: compare
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(in) :: new
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_cas, image_num, &
        atom_remote_ptr, &
        merge(1_c_int64_t, 0_c_int64_t, new), &
        merge(1_c_int64_t, 0_c_int64_t, compare), old_word, 'prif_atomic_cas_logical_indirect', stat)
    old = old_word /= 0
  end subroutine prif_atomic_cas_logical_indirect

  module subroutine prif_event_post(image_num, coarray_handle, offset, stat, &
      errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int64_t) :: old_word
    call atomic(op_add, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        1_c_int64_t, &
        0_c_int64_t, old_word, 'prif_event_post', stat)
  end subroutine prif_event_post

  module subroutine prif_event_post_indirect(image_num, event_var_ptr, stat, &
      errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: event_var_ptr
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int64_t) :: old_word
    call atomic(op_add, image_num, event_var_ptr, 1_c_int64_t, &
        0_c_int64_t, old_word, 'prif_event_post_indirect', stat)
  end subroutine prif_event_post_indirect

  module subroutine prif_event_wait(event_var_ptr, until_count, stat, &
      errmsg, errmsg_alloc)
    type(c_ptr), intent(in) :: event_var_ptr
    integer(c_int64_t), intent(in), optional :: until_count
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int64_t) :: count
    count = 1
    if (present(until_count)) count = until_count
    if (c_counter_wait(event_var_ptr, count) /= 0) &
        error stop 'prif_event_wait: variable not allocated by prif'
    if (present(stat)) stat = 0
  end subroutine prif_event_wait

  module subroutine prif_notify_wait(notify_var_ptr, until_count, stat, &
      errmsg, errmsg_alloc)
    type(c_ptr), intent(in) :: notify_var_ptr
    integer(c_int64_t), intent(in), optional :: until_count
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int64_t) :: count
    count = 1
    if (present(until_count)) count = until_count
    if (c_counter_wait(notify_var_ptr, count) /= 0) &
        error stop 'prif_notify_wait: variable not allocated by prif'
    if (present(stat)) stat = 0
  end subroutine prif_notify_wait

  module subroutine prif_event_query(event_var_ptr, count, stat)
    type(c_ptr), intent(in) :: event_var_ptr
    integer(c_int64_t), intent(out) :: count
    integer(c_int), intent(out), optional :: stat
    integer(c_int64_t) :: old_word
    call atomic(op_ref, caf_this_image(c_null_ptr), &
        transfer(event_var_ptr, 0_c_intptr_t), 0_c_int64_t, 0_c_int64_t, &
        old_word, 'prif_event_query', stat)
    count = old_word
  end subroutine prif_event_query

  module subroutine prif_lock(image_num, coarray_handle, offset, &
      acquired_lock, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    logical(c_bool), intent(out), optional :: acquired_lock
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int) :: got, code
    code = c_lock(image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        merge(1_c_int, 0_c_int, present(acquired_lock)), got)
    if (present(acquired_lock)) acquired_lock = got /= 0
    call lock_outcome(code, 'prif_lock', stat, errmsg, errmsg_alloc)
  end subroutine prif_lock

  module subroutine prif_unlock(image_num, coarray_handle, offset, stat, &
      errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call lock_outcome(c_unlock(image_num, &
        remote_address(desc(coarray_handle), image_num, offset)), 'prif_unlock', &
        stat, errmsg, errmsg_alloc)
  end subroutine prif_unlock

  module subroutine prif_lock_indirect(image_num, lock_var_ptr, &
      acquired_lock, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: lock_var_ptr
    logical(c_bool), intent(out), optional :: acquired_lock
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int) :: got, code
    code = c_lock(image_num, &
        lock_var_ptr, &
        merge(1_c_int, 0_c_int, present(acquired_lock)), got)
    if (present(acquired_lock)) acquired_lock = got /= 0
    call lock_outcome(code, 'prif_lock_indirect', stat, errmsg, errmsg_alloc)
  end subroutine prif_lock_indirect

  module subroutine prif_unlock_indirect(image_num, lock_var_ptr, stat, &
      errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: lock_var_ptr
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call lock_outcome(c_unlock(image_num, &
        lock_var_ptr), 'prif_unlock_indirect', &
        stat, errmsg, errmsg_alloc)
  end subroutine prif_unlock_indirect

  module subroutine prif_critical(critical_coarray, stat, errmsg, errmsg_alloc)
    type(prif_coarray_handle), intent(in) :: critical_coarray
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int) :: got
    ! The lock word of image 1 of the critical construct's coarray.
    call lock_outcome(c_lock(1_c_int, &
        remote_address(desc(critical_coarray), 1_c_int, 0_c_size_t), &
        0_c_int, got), 'prif_critical', stat, errmsg, errmsg_alloc)
  end subroutine prif_critical

  module subroutine prif_end_critical(critical_coarray)
    type(prif_coarray_handle), intent(in) :: critical_coarray
    call lock_outcome(c_unlock(1_c_int, &
        remote_address(desc(critical_coarray), 1_c_int, 0_c_size_t)), &
        'prif_end_critical')
  end subroutine prif_end_critical

end submodule prif_access_s
