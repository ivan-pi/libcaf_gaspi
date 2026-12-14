! The prif module: types, named constants and procedure interfaces of
! the Parallel Runtime Interface for Fortran (PRIF), revision 0.8
! (LBNL-2001760, doi:10.25344/S4Z88F).  Procedure names, dummy argument
! names, their order and attributes follow the specification exactly:
! LLVM flang does not read this module, it calls these procedures by
! their mangled names.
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

module prif
  use, intrinsic :: iso_c_binding, only: c_bool, c_char, c_funptr, c_int, &
      c_int64_t, c_intptr_t, c_null_ptr, c_ptr, c_ptrdiff_t, c_size_t
  implicit none
  private

  public :: c_bool, c_char, c_int, c_int64_t, c_intptr_t, c_ptr, &
      c_ptrdiff_t, c_size_t

  ! Specification revision implemented (4.4.3, 4.4.4).
  integer(c_int), parameter, public :: PRIF_VERSION_MAJOR = 0
  integer(c_int), parameter, public :: PRIF_VERSION_MINOR = 8

  ! Atomic kinds (4.3.1, 4.3.2).  GASPI atomics act on 64-bit words;
  ! LLVM flang's ATOMIC_INT_KIND and ATOMIC_LOGICAL_KIND are both 8.
  integer, parameter, public :: PRIF_ATOMIC_INT_KIND = c_int64_t
  integer, parameter, public :: PRIF_ATOMIC_LOGICAL_KIND = 8

  ! Team levels for prif_get_team (4.3.3 - 4.3.5).  The values are
  ! those of LLVM flang's ISO_FORTRAN_ENV.
  integer(c_int), parameter, public :: PRIF_CURRENT_TEAM = -1
  integer(c_int), parameter, public :: PRIF_INITIAL_TEAM = -2
  integer(c_int), parameter, public :: PRIF_PARENT_TEAM = -3

  ! STAT= values (4.3.6 - 4.3.11), also those of LLVM flang's
  ! ISO_FORTRAN_ENV.  PRIF_STAT_FAILED_IMAGE is positive because failed
  ! images are detected.
  integer(c_int), parameter, public :: PRIF_STAT_FAILED_IMAGE = 101
  integer(c_int), parameter, public :: PRIF_STAT_LOCKED = 102
  integer(c_int), parameter, public :: PRIF_STAT_LOCKED_OTHER_IMAGE = 103
  integer(c_int), parameter, public :: PRIF_STAT_STOPPED_IMAGE = 104
  integer(c_int), parameter, public :: PRIF_STAT_UNLOCKED = 105
  integer(c_int), parameter, public :: PRIF_STAT_UNLOCKED_FAILED_IMAGE = 106

  ! PRIF-specific STAT= values (4.4.1, 4.4.2).
  integer(c_int), parameter, public :: PRIF_STAT_OUT_OF_MEMORY = 201
  integer(c_int), parameter, public :: PRIF_STAT_ALREADY_INIT = 202

  ! Team descriptor, defined by the runtime core (4.1.1).
  type :: prif_team_descriptor
    private
    type(c_ptr) :: core = c_null_ptr
  end type prif_team_descriptor

  ! TEAM_TYPE, exactly as the specification prescribes (4.1.1).
  type, public :: prif_team_type
    private
    type(prif_team_descriptor), pointer :: info => null()
  end type prif_team_type

  ! EVENT_TYPE and NOTIFY_TYPE: a counter in one 64-bit word, updated
  ! with GASPI atomics (4.1.2, 4.1.4).
  type, public :: prif_event_type
    private
    integer(c_int64_t) :: counter = 0
  end type prif_event_type

  type, public :: prif_notify_type
    private
    integer(c_int64_t) :: counter = 0
  end type prif_notify_type

  ! LOCK_TYPE and the CRITICAL construct's coarray type: 0 when
  ! unlocked, else the initial-team index of the owner (4.1.3, 4.2.2).
  type, public :: prif_lock_type
    private
    integer(c_int64_t) :: owner = 0
  end type prif_lock_type

  type, public :: prif_critical_type
    private
    integer(c_int64_t) :: owner = 0
  end type prif_critical_type

  ! Handle of a coarray descriptor (4.2.1), exactly as prescribed.
  type, public, bind(C) :: prif_coarray_handle
    private
    type(c_ptr) :: info
  end type prif_coarray_handle

  abstract interface
    subroutine prif_stop_callback_interface(is_error_stop, quiet, &
        stop_code_int, stop_code_char)
      import :: c_bool, c_int
      implicit none
      logical(c_bool), intent(in) :: is_error_stop, quiet
      integer(c_int), intent(in), optional :: stop_code_int
      character(len=*), intent(in), optional :: stop_code_char
    end subroutine prif_stop_callback_interface

    subroutine prif_coarray_cleanup_interface(handle) bind(C)
      import :: prif_coarray_handle
      implicit none
      type(prif_coarray_handle), value, intent(in) :: handle
    end subroutine prif_coarray_cleanup_interface

    subroutine prif_operation_wrapper_interface(arg1, arg2_and_out, count, &
        cdata) bind(C)
      import :: c_ptr, c_size_t
      implicit none
      type(c_ptr), intent(in), value :: arg1
      type(c_ptr), intent(in), value :: arg2_and_out
      integer(c_size_t), intent(in), value :: count
      type(c_ptr), intent(in), value :: cdata
    end subroutine prif_operation_wrapper_interface
  end interface

  public :: prif_stop_callback_interface, prif_coarray_cleanup_interface, &
      prif_operation_wrapper_interface

  public :: prif_stop, &
      prif_init, &
      prif_error_stop, &
      prif_register_stop_callback, &
      prif_fail_image, &
      prif_num_images, &
      prif_num_images_with_team, &
      prif_num_images_with_team_number, &
      prif_this_image_no_coarray, &
      prif_this_image_with_coarray, &
      prif_this_image_with_dim, &
      prif_failed_images, &
      prif_stopped_images, &
      prif_image_status, &
      prif_allocate_coarray, &
      prif_allocate, &
      prif_deallocate_coarray, &
      prif_deallocate_coarrays, &
      prif_deallocate, &
      prif_alias_create, &
      prif_alias_destroy, &
      prif_image_index, &
      prif_image_index_with_team, &
      prif_image_index_with_team_number, &
      prif_initial_team_index, &
      prif_initial_team_index_with_team, &
      prif_initial_team_index_with_team_number, &
      prif_lcobound_no_dim, &
      prif_lcobound_with_dim, &
      prif_ucobound_no_dim, &
      prif_ucobound_with_dim, &
      prif_coshape, &
      prif_local_data_pointer, &
      prif_size_bytes, &
      prif_set_context_data, &
      prif_get_context_data, &
      prif_get, &
      prif_get_indirect, &
      prif_put, &
      prif_put_indirect, &
      prif_put_with_notify, &
      prif_put_with_notify_indirect, &
      prif_put_indirect_with_notify, &
      prif_put_indirect_with_notify_indirect, &
      prif_get_strided, &
      prif_get_strided_indirect, &
      prif_put_strided, &
      prif_put_strided_indirect, &
      prif_put_strided_with_notify, &
      prif_put_strided_with_notify_indirect, &
      prif_put_strided_indirect_with_notify, &
      prif_put_strided_indirect_with_notify_indirect, &
      prif_sync_memory, &
      prif_sync_all, &
      prif_sync_team, &
      prif_sync_images, &
      prif_lock, &
      prif_lock_indirect, &
      prif_unlock, &
      prif_unlock_indirect, &
      prif_critical, &
      prif_end_critical, &
      prif_event_post, &
      prif_event_post_indirect, &
      prif_event_wait, &
      prif_event_query, &
      prif_notify_wait, &
      prif_form_team, &
      prif_get_team, &
      prif_team_number, &
      prif_change_team, &
      prif_end_team, &
      prif_co_broadcast, &
      prif_co_broadcast_cptr, &
      prif_co_max, &
      prif_co_max_character, &
      prif_co_min, &
      prif_co_min_character, &
      prif_co_sum, &
      prif_co_reduce, &
      prif_co_reduce_cptr, &
      prif_atomic_add, &
      prif_atomic_add_indirect, &
      prif_atomic_and, &
      prif_atomic_and_indirect, &
      prif_atomic_or, &
      prif_atomic_or_indirect, &
      prif_atomic_xor, &
      prif_atomic_xor_indirect, &
      prif_atomic_fetch_add, &
      prif_atomic_fetch_add_indirect, &
      prif_atomic_fetch_and, &
      prif_atomic_fetch_and_indirect, &
      prif_atomic_fetch_or, &
      prif_atomic_fetch_or_indirect, &
      prif_atomic_fetch_xor, &
      prif_atomic_fetch_xor_indirect, &
      prif_atomic_define_int, &
      prif_atomic_define_logical, &
      prif_atomic_define_int_indirect, &
      prif_atomic_define_logical_indirect, &
      prif_atomic_ref_int, &
      prif_atomic_ref_logical, &
      prif_atomic_ref_int_indirect, &
      prif_atomic_ref_logical_indirect, &
      prif_atomic_cas_int, &
      prif_atomic_cas_logical, &
      prif_atomic_cas_int_indirect, &
      prif_atomic_cas_logical_indirect

  interface
    module subroutine prif_stop(quiet, stop_code_int, stop_code_char)
      implicit none
      logical(c_bool), intent(in) :: quiet
      integer(c_int), intent(in), optional :: stop_code_int
      character(len=*), intent(in), optional :: stop_code_char
    end subroutine prif_stop

    module subroutine prif_init(stat)
      implicit none
      integer(c_int), intent(out) :: stat
    end subroutine prif_init

    module subroutine prif_error_stop(quiet, stop_code_int, stop_code_char)
      implicit none
      logical(c_bool), intent(in) :: quiet
      integer(c_int), intent(in), optional :: stop_code_int
      character(len=*), intent(in), optional :: stop_code_char
    end subroutine prif_error_stop

    module subroutine prif_register_stop_callback(callback)
      implicit none
      procedure(prif_stop_callback_interface), pointer, intent(in) :: callback
    end subroutine prif_register_stop_callback

    module subroutine prif_fail_image()
      implicit none
    end subroutine prif_fail_image

    module subroutine prif_num_images(num_images)
      implicit none
      integer(c_int), intent(out) :: num_images
    end subroutine prif_num_images

    module subroutine prif_num_images_with_team(team, num_images)
      implicit none
      type(prif_team_type), intent(in) :: team
      integer(c_int), intent(out) :: num_images
    end subroutine prif_num_images_with_team

    module subroutine prif_num_images_with_team_number(team_number, num_images)
      implicit none
      integer(c_int64_t), intent(in) :: team_number
      integer(c_int), intent(out) :: num_images
    end subroutine prif_num_images_with_team_number

    module subroutine prif_this_image_no_coarray(team, this_image)
      implicit none
      type(prif_team_type), intent(in), optional :: team
      integer(c_int), intent(out) :: this_image
    end subroutine prif_this_image_no_coarray

    module subroutine prif_this_image_with_coarray(coarray_handle, team, &
        cosubscripts)
      implicit none
      type(prif_coarray_handle), intent(in) :: coarray_handle
      type(prif_team_type), intent(in), optional :: team
      integer(c_int64_t), intent(out) :: cosubscripts(:)
    end subroutine prif_this_image_with_coarray

    module subroutine prif_this_image_with_dim(coarray_handle, dim, team, &
        cosubscript)
      implicit none
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_int), intent(in) :: dim
      type(prif_team_type), intent(in), optional :: team
      integer(c_int64_t), intent(out) :: cosubscript
    end subroutine prif_this_image_with_dim

    module subroutine prif_failed_images(team, failed_images)
      implicit none
      type(prif_team_type), intent(in), optional :: team
      integer(c_int), allocatable, intent(out) :: failed_images(:)
    end subroutine prif_failed_images

    module subroutine prif_stopped_images(team, stopped_images)
      implicit none
      type(prif_team_type), intent(in), optional :: team
      integer(c_int), allocatable, intent(out) :: stopped_images(:)
    end subroutine prif_stopped_images

    module subroutine prif_image_status(image, team, image_status)
      implicit none
      integer(c_int), intent(in) :: image
      type(prif_team_type), intent(in), optional :: team
      integer(c_int), intent(out) :: image_status
    end subroutine prif_image_status

    module subroutine prif_allocate_coarray(lcobounds, ucobounds, &
        size_in_bytes, final_proc, coarray_handle, allocated_memory, stat, &
        errmsg, errmsg_alloc)
      implicit none
      integer(c_int64_t), intent(in) :: lcobounds(:), ucobounds(:)
      integer(c_size_t), intent(in) :: size_in_bytes
      procedure(prif_coarray_cleanup_interface), pointer, intent(in) &
          :: final_proc
      type(prif_coarray_handle), intent(out) :: coarray_handle
      type(c_ptr), intent(out) :: allocated_memory
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_allocate_coarray

    module subroutine prif_allocate(size_in_bytes, allocated_memory, stat, &
        errmsg, errmsg_alloc)
      implicit none
      integer(c_size_t), intent(in) :: size_in_bytes
      type(c_ptr), intent(out) :: allocated_memory
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_allocate

    module subroutine prif_deallocate_coarray(coarray_handle, stat, errmsg, &
        errmsg_alloc)
      implicit none
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_deallocate_coarray

    module subroutine prif_deallocate_coarrays(coarray_handles, stat, &
        errmsg, errmsg_alloc)
      implicit none
      type(prif_coarray_handle), intent(in) :: coarray_handles(:)
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_deallocate_coarrays

    module subroutine prif_deallocate(mem, stat, errmsg, errmsg_alloc)
      implicit none
      type(c_ptr), intent(in) :: mem
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_deallocate

    module subroutine prif_alias_create(source_handle, alias_lcobounds, &
        alias_ucobounds, data_pointer_offset, alias_handle)
      implicit none
      type(prif_coarray_handle), intent(in) :: source_handle
      integer(c_int64_t), intent(in) :: alias_lcobounds(:)
      integer(c_int64_t), intent(in) :: alias_ucobounds(:)
      integer(c_size_t), intent(in) :: data_pointer_offset
      type(prif_coarray_handle), intent(out) :: alias_handle
    end subroutine prif_alias_create

    module subroutine prif_alias_destroy(alias_handle)
      implicit none
      type(prif_coarray_handle), intent(in) :: alias_handle
    end subroutine prif_alias_destroy

    module subroutine prif_image_index(coarray_handle, sub, image_index)
      implicit none
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_int64_t), intent(in) :: sub(:)
      integer(c_int), intent(out) :: image_index
    end subroutine prif_image_index

    module subroutine prif_image_index_with_team(coarray_handle, sub, team, &
        image_index)
      implicit none
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_int64_t), intent(in) :: sub(:)
      type(prif_team_type), intent(in) :: team
      integer(c_int), intent(out) :: image_index
    end subroutine prif_image_index_with_team

    module subroutine prif_image_index_with_team_number(coarray_handle, sub, &
        team_number, image_index)
      implicit none
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_int64_t), intent(in) :: sub(:)
      integer(c_int64_t), intent(in) :: team_number
      integer(c_int), intent(out) :: image_index
    end subroutine prif_image_index_with_team_number

    module subroutine prif_initial_team_index(coarray_handle, sub, &
        initial_team_index, stat)
      implicit none
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_int64_t), intent(in) :: sub(:)
      integer(c_int), intent(out) :: initial_team_index
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_initial_team_index

    module subroutine prif_initial_team_index_with_team(coarray_handle, sub, &
        team, initial_team_index, stat)
      implicit none
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_int64_t), intent(in) :: sub(:)
      type(prif_team_type), intent(in) :: team
      integer(c_int), intent(out) :: initial_team_index
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_initial_team_index_with_team

    module subroutine &
        prif_initial_team_index_with_team_number(coarray_handle, sub, &
        team_number, initial_team_index, stat)
      implicit none
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_int64_t), intent(in) :: sub(:)
      integer(c_int64_t), intent(in) :: team_number
      integer(c_int), intent(out) :: initial_team_index
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_initial_team_index_with_team_number

    module subroutine prif_lcobound_no_dim(coarray_handle, lcobounds)
      implicit none
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_int64_t), intent(out) :: lcobounds(:)
    end subroutine prif_lcobound_no_dim

    module subroutine prif_lcobound_with_dim(coarray_handle, dim, lcobound)
      implicit none
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_int), intent(in) :: dim
      integer(c_int64_t), intent(out) :: lcobound
    end subroutine prif_lcobound_with_dim

    module subroutine prif_ucobound_no_dim(coarray_handle, ucobounds)
      implicit none
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_int64_t), intent(out) :: ucobounds(:)
    end subroutine prif_ucobound_no_dim

    module subroutine prif_ucobound_with_dim(coarray_handle, dim, ucobound)
      implicit none
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_int), intent(in) :: dim
      integer(c_int64_t), intent(out) :: ucobound
    end subroutine prif_ucobound_with_dim

    module subroutine prif_coshape(coarray_handle, sizes)
      implicit none
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(out) :: sizes(:)
    end subroutine prif_coshape

    module subroutine prif_local_data_pointer(coarray_handle, local_data) &
        bind(C)
      implicit none
      type(prif_coarray_handle), value, intent(in) :: coarray_handle
      type(c_ptr), intent(out) :: local_data
    end subroutine prif_local_data_pointer

    module subroutine prif_size_bytes(coarray_handle, data_size) bind(C)
      implicit none
      type(prif_coarray_handle), value, intent(in) :: coarray_handle
      integer(c_size_t), intent(out) :: data_size
    end subroutine prif_size_bytes

    module subroutine prif_set_context_data(coarray_handle, context_data) &
        bind(C)
      implicit none
      type(prif_coarray_handle), value, intent(in) :: coarray_handle
      type(c_ptr), value, intent(in) :: context_data
    end subroutine prif_set_context_data

    module subroutine prif_get_context_data(coarray_handle, context_data) &
        bind(C)
      implicit none
      type(prif_coarray_handle), value, intent(in) :: coarray_handle
      type(c_ptr), intent(out) :: context_data
    end subroutine prif_get_context_data

    module subroutine prif_get(image_num, coarray_handle, offset, &
        current_image_buffer, size_in_bytes, stat, errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      type(c_ptr), intent(in) :: current_image_buffer
      integer(c_size_t), intent(in) :: size_in_bytes
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_get

    module subroutine prif_get_indirect(image_num, remote_ptr, &
        current_image_buffer, size_in_bytes, stat, errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: remote_ptr
      type(c_ptr), intent(in) :: current_image_buffer
      integer(c_size_t), intent(in) :: size_in_bytes
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_get_indirect

    module subroutine prif_put(image_num, coarray_handle, offset, &
        current_image_buffer, size_in_bytes, stat, errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      type(c_ptr), intent(in) :: current_image_buffer
      integer(c_size_t), intent(in) :: size_in_bytes
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_put

    module subroutine prif_put_indirect(image_num, remote_ptr, &
        current_image_buffer, size_in_bytes, stat, errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: remote_ptr
      type(c_ptr), intent(in) :: current_image_buffer
      integer(c_size_t), intent(in) :: size_in_bytes
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_put_indirect

    module subroutine prif_put_with_notify(image_num, coarray_handle, &
        offset, current_image_buffer, size_in_bytes, notify_coarray_handle, &
        notify_offset, stat, errmsg, errmsg_alloc)
      implicit none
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
    end subroutine prif_put_with_notify

    module subroutine prif_put_with_notify_indirect(image_num, &
        coarray_handle, offset, current_image_buffer, size_in_bytes, &
        notify_ptr, stat, errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      type(c_ptr), intent(in) :: current_image_buffer
      integer(c_size_t), intent(in) :: size_in_bytes
      integer(c_intptr_t), intent(in) :: notify_ptr
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_put_with_notify_indirect

    module subroutine prif_put_indirect_with_notify(image_num, remote_ptr, &
        current_image_buffer, size_in_bytes, notify_coarray_handle, &
        notify_offset, stat, errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: remote_ptr
      type(c_ptr), intent(in) :: current_image_buffer
      integer(c_size_t), intent(in) :: size_in_bytes
      type(prif_coarray_handle), intent(in) :: notify_coarray_handle
      integer(c_size_t), intent(in) :: notify_offset
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_put_indirect_with_notify

    module subroutine prif_put_indirect_with_notify_indirect(image_num, &
        remote_ptr, current_image_buffer, size_in_bytes, notify_ptr, stat, &
        errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: remote_ptr
      type(c_ptr), intent(in) :: current_image_buffer
      integer(c_size_t), intent(in) :: size_in_bytes
      integer(c_intptr_t), intent(in) :: notify_ptr
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_put_indirect_with_notify_indirect

    module subroutine prif_get_strided(image_num, coarray_handle, offset, &
        remote_stride, current_image_buffer, current_image_stride, &
        element_size, extent, stat, errmsg, errmsg_alloc)
      implicit none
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
    end subroutine prif_get_strided

    module subroutine prif_get_strided_indirect(image_num, remote_ptr, &
        remote_stride, current_image_buffer, current_image_stride, &
        element_size, extent, stat, errmsg, errmsg_alloc)
      implicit none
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
    end subroutine prif_get_strided_indirect

    module subroutine prif_put_strided(image_num, coarray_handle, offset, &
        remote_stride, current_image_buffer, current_image_stride, &
        element_size, extent, stat, errmsg, errmsg_alloc)
      implicit none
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
    end subroutine prif_put_strided

    module subroutine prif_put_strided_indirect(image_num, remote_ptr, &
        remote_stride, current_image_buffer, current_image_stride, &
        element_size, extent, stat, errmsg, errmsg_alloc)
      implicit none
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
    end subroutine prif_put_strided_indirect

    module subroutine prif_put_strided_with_notify(image_num, &
        coarray_handle, offset, remote_stride, current_image_buffer, &
        current_image_stride, element_size, extent, notify_coarray_handle, &
        notify_offset, stat, errmsg, errmsg_alloc)
      implicit none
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
    end subroutine prif_put_strided_with_notify

    module subroutine prif_put_strided_with_notify_indirect(image_num, &
        coarray_handle, offset, remote_stride, current_image_buffer, &
        current_image_stride, element_size, extent, notify_ptr, stat, &
        errmsg, errmsg_alloc)
      implicit none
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
    end subroutine prif_put_strided_with_notify_indirect

    module subroutine prif_put_strided_indirect_with_notify(image_num, &
        remote_ptr, remote_stride, current_image_buffer, &
        current_image_stride, element_size, extent, notify_coarray_handle, &
        notify_offset, stat, errmsg, errmsg_alloc)
      implicit none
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
    end subroutine prif_put_strided_indirect_with_notify

    module subroutine &
        prif_put_strided_indirect_with_notify_indirect(image_num, &
        remote_ptr, remote_stride, current_image_buffer, &
        current_image_stride, element_size, extent, notify_ptr, stat, &
        errmsg, errmsg_alloc)
      implicit none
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
    end subroutine prif_put_strided_indirect_with_notify_indirect

    module subroutine prif_sync_memory(stat, errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_sync_memory

    module subroutine prif_sync_all(stat, errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_sync_all

    module subroutine prif_sync_team(team, stat, errmsg, errmsg_alloc)
      implicit none
      type(prif_team_type), intent(in) :: team
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_sync_team

    module subroutine prif_sync_images(image_set, stat, errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(in), optional :: image_set(:)
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_sync_images

    module subroutine prif_lock(image_num, coarray_handle, offset, &
        acquired_lock, stat, errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      logical(c_bool), intent(out), optional :: acquired_lock
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_lock

    module subroutine prif_lock_indirect(image_num, lock_var_ptr, &
        acquired_lock, stat, errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: lock_var_ptr
      logical(c_bool), intent(out), optional :: acquired_lock
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_lock_indirect

    module subroutine prif_unlock(image_num, coarray_handle, offset, stat, &
        errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_unlock

    module subroutine prif_unlock_indirect(image_num, lock_var_ptr, stat, &
        errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: lock_var_ptr
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_unlock_indirect

    module subroutine prif_critical(critical_coarray, stat, errmsg, &
        errmsg_alloc)
      implicit none
      type(prif_coarray_handle), intent(in) :: critical_coarray
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_critical

    module subroutine prif_end_critical(critical_coarray)
      implicit none
      type(prif_coarray_handle), intent(in) :: critical_coarray
    end subroutine prif_end_critical

    module subroutine prif_event_post(image_num, coarray_handle, offset, &
        stat, errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_event_post

    module subroutine prif_event_post_indirect(image_num, event_var_ptr, &
        stat, errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: event_var_ptr
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_event_post_indirect

    module subroutine prif_event_wait(event_var_ptr, until_count, stat, &
        errmsg, errmsg_alloc)
      implicit none
      type(c_ptr), intent(in) :: event_var_ptr
      integer(c_int64_t), intent(in), optional :: until_count
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_event_wait

    module subroutine prif_event_query(event_var_ptr, count, stat)
      implicit none
      type(c_ptr), intent(in) :: event_var_ptr
      integer(c_int64_t), intent(out) :: count
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_event_query

    module subroutine prif_notify_wait(notify_var_ptr, until_count, stat, &
        errmsg, errmsg_alloc)
      implicit none
      type(c_ptr), intent(in) :: notify_var_ptr
      integer(c_int64_t), intent(in), optional :: until_count
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_notify_wait

    module subroutine prif_form_team(team_number, team, new_index, stat, &
        errmsg, errmsg_alloc)
      implicit none
      integer(c_int64_t), intent(in) :: team_number
      type(prif_team_type), intent(out) :: team
      integer(c_int), intent(in), optional :: new_index
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_form_team

    module subroutine prif_get_team(level, team)
      implicit none
      integer(c_int), intent(in), optional :: level
      type(prif_team_type), intent(out) :: team
    end subroutine prif_get_team

    module subroutine prif_team_number(team, team_number)
      implicit none
      type(prif_team_type), intent(in), optional :: team
      integer(c_int64_t), intent(out) :: team_number
    end subroutine prif_team_number

    module subroutine prif_change_team(team, stat, errmsg, errmsg_alloc)
      implicit none
      type(prif_team_type), intent(in) :: team
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_change_team

    module subroutine prif_end_team(stat, errmsg, errmsg_alloc)
      implicit none
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_end_team

    module subroutine prif_co_broadcast(a, source_image, stat, errmsg, &
        errmsg_alloc)
      implicit none
      type(*), intent(inout), target :: a(..)
      integer(c_int), intent(in) :: source_image
      integer(c_int), optional, intent(out) :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_co_broadcast

    module subroutine prif_co_broadcast_cptr(a_ptr, size_in_bytes, &
        source_image, stat, errmsg, errmsg_alloc)
      implicit none
      type(c_ptr), intent(in) :: a_ptr
      integer(c_size_t), intent(in) :: size_in_bytes
      integer(c_int), intent(in) :: source_image
      integer(c_int), optional, intent(out) :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_co_broadcast_cptr

    module subroutine prif_co_max(a, result_image, stat, errmsg, errmsg_alloc)
      implicit none
      type(*), intent(inout), target :: a(..)
      integer(c_int), intent(in), optional :: result_image
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_co_max

    module subroutine prif_co_max_character(a, result_image, stat, errmsg, &
        errmsg_alloc)
      implicit none
      character(len=*, kind=c_char), intent(inout), target :: a(..)
      integer(c_int), intent(in), optional :: result_image
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_co_max_character

    module subroutine prif_co_min(a, result_image, stat, errmsg, errmsg_alloc)
      implicit none
      type(*), intent(inout), target :: a(..)
      integer(c_int), intent(in), optional :: result_image
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_co_min

    module subroutine prif_co_min_character(a, result_image, stat, errmsg, &
        errmsg_alloc)
      implicit none
      character(len=*, kind=c_char), intent(inout), target :: a(..)
      integer(c_int), intent(in), optional :: result_image
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_co_min_character

    module subroutine prif_co_sum(a, result_image, stat, errmsg, errmsg_alloc)
      implicit none
      type(*), intent(inout), target :: a(..)
      integer(c_int), intent(in), optional :: result_image
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_co_sum

    module subroutine prif_co_reduce(a, operation_wrapper, cdata, &
        result_image, stat, errmsg, errmsg_alloc)
      implicit none
      type(*), intent(inout), target :: a(..)
      procedure(prif_operation_wrapper_interface), pointer, intent(in) &
          :: operation_wrapper
      type(c_ptr), intent(in), value :: cdata
      integer(c_int), intent(in), optional :: result_image
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_co_reduce

    module subroutine prif_co_reduce_cptr(a_ptr, element_size, &
        element_count, operation_wrapper, cdata, result_image, stat, errmsg, &
        errmsg_alloc)
      implicit none
      type(c_ptr), intent(in) :: a_ptr
      integer(c_size_t), intent(in) :: element_size
      integer(c_size_t), intent(in) :: element_count
      procedure(prif_operation_wrapper_interface), pointer, intent(in) &
          :: operation_wrapper
      type(c_ptr), intent(in), value :: cdata
      integer(c_int), intent(in), optional :: result_image
      integer(c_int), intent(out), optional :: stat
      character(len=*), intent(inout), optional :: errmsg
      character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    end subroutine prif_co_reduce_cptr

    module subroutine prif_atomic_add(image_num, coarray_handle, offset, &
        value, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_add

    module subroutine prif_atomic_add_indirect(image_num, atom_remote_ptr, &
        value, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: atom_remote_ptr
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_add_indirect

    module subroutine prif_atomic_and(image_num, coarray_handle, offset, &
        value, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_and

    module subroutine prif_atomic_and_indirect(image_num, atom_remote_ptr, &
        value, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: atom_remote_ptr
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_and_indirect

    module subroutine prif_atomic_or(image_num, coarray_handle, offset, &
        value, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_or

    module subroutine prif_atomic_or_indirect(image_num, atom_remote_ptr, &
        value, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: atom_remote_ptr
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_or_indirect

    module subroutine prif_atomic_xor(image_num, coarray_handle, offset, &
        value, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_xor

    module subroutine prif_atomic_xor_indirect(image_num, atom_remote_ptr, &
        value, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: atom_remote_ptr
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_xor_indirect

    module subroutine prif_atomic_fetch_add(image_num, coarray_handle, &
        offset, value, old, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_fetch_add

    module subroutine prif_atomic_fetch_add_indirect(image_num, &
        atom_remote_ptr, value, old, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: atom_remote_ptr
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_fetch_add_indirect

    module subroutine prif_atomic_fetch_and(image_num, coarray_handle, &
        offset, value, old, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_fetch_and

    module subroutine prif_atomic_fetch_and_indirect(image_num, &
        atom_remote_ptr, value, old, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: atom_remote_ptr
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_fetch_and_indirect

    module subroutine prif_atomic_fetch_or(image_num, coarray_handle, &
        offset, value, old, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_fetch_or

    module subroutine prif_atomic_fetch_or_indirect(image_num, &
        atom_remote_ptr, value, old, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: atom_remote_ptr
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_fetch_or_indirect

    module subroutine prif_atomic_fetch_xor(image_num, coarray_handle, &
        offset, value, old, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_fetch_xor

    module subroutine prif_atomic_fetch_xor_indirect(image_num, &
        atom_remote_ptr, value, old, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: atom_remote_ptr
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_fetch_xor_indirect

    module subroutine prif_atomic_define_int(image_num, coarray_handle, &
        offset, value, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_define_int

    module subroutine prif_atomic_define_logical(image_num, coarray_handle, &
        offset, value, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      logical(PRIF_ATOMIC_LOGICAL_KIND), intent(in) :: value
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_define_logical

    module subroutine prif_atomic_define_int_indirect(image_num, &
        atom_remote_ptr, value, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: atom_remote_ptr
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_define_int_indirect

    module subroutine prif_atomic_define_logical_indirect(image_num, &
        atom_remote_ptr, value, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: atom_remote_ptr
      logical(PRIF_ATOMIC_LOGICAL_KIND), intent(in) :: value
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_define_logical_indirect

    module subroutine prif_atomic_ref_int(image_num, coarray_handle, offset, &
        value, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      integer(PRIF_ATOMIC_INT_KIND), intent(out) :: value
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_ref_int

    module subroutine prif_atomic_ref_logical(image_num, coarray_handle, &
        offset, value, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      logical(PRIF_ATOMIC_LOGICAL_KIND), intent(out) :: value
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_ref_logical

    module subroutine prif_atomic_ref_int_indirect(image_num, &
        atom_remote_ptr, value, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: atom_remote_ptr
      integer(PRIF_ATOMIC_INT_KIND), intent(out) :: value
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_ref_int_indirect

    module subroutine prif_atomic_ref_logical_indirect(image_num, &
        atom_remote_ptr, value, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: atom_remote_ptr
      logical(PRIF_ATOMIC_LOGICAL_KIND), intent(out) :: value
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_ref_logical_indirect

    module subroutine prif_atomic_cas_int(image_num, coarray_handle, offset, &
        old, compare, new, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: compare
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: new
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_cas_int

    module subroutine prif_atomic_cas_logical(image_num, coarray_handle, &
        offset, old, compare, new, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      type(prif_coarray_handle), intent(in) :: coarray_handle
      integer(c_size_t), intent(in) :: offset
      logical(PRIF_ATOMIC_LOGICAL_KIND), intent(out) :: old
      logical(PRIF_ATOMIC_LOGICAL_KIND), intent(in) :: compare
      logical(PRIF_ATOMIC_LOGICAL_KIND), intent(in) :: new
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_cas_logical

    module subroutine prif_atomic_cas_int_indirect(image_num, &
        atom_remote_ptr, old, compare, new, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: atom_remote_ptr
      integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: compare
      integer(PRIF_ATOMIC_INT_KIND), intent(in) :: new
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_cas_int_indirect

    module subroutine prif_atomic_cas_logical_indirect(image_num, &
        atom_remote_ptr, old, compare, new, stat)
      implicit none
      integer(c_int), intent(in) :: image_num
      integer(c_intptr_t), intent(in) :: atom_remote_ptr
      logical(PRIF_ATOMIC_LOGICAL_KIND), intent(out) :: old
      logical(PRIF_ATOMIC_LOGICAL_KIND), intent(in) :: compare
      logical(PRIF_ATOMIC_LOGICAL_KIND), intent(in) :: new
      integer(c_int), intent(out), optional :: stat
    end subroutine prif_atomic_cas_logical_indirect
  end interface

end module prif
