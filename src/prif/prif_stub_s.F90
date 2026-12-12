! Placeholder implementation of the prif module: every procedure stops
! with an error.  It lets programs that use prif compile and link while
! the real implementation over the GASPI core is written.
!
! The procedures repeat their interfaces ("module subroutine") instead of
! using "module procedure": gfortran 16.2 rejects a procedure-pointer
! dummy argument with an abstract interface ("Interface of 'final_proc'
! at (1) must be explicit") in the "module procedure" form.
!
! SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1

submodule (prif) prif_stub_s
  implicit none

contains

  subroutine unimplemented(name)
    character(len=*), intent(in) :: name
    error stop 'libcaf_gaspi: ' // name // ' is not implemented yet'
  end subroutine unimplemented

  module subroutine prif_stop(quiet, stop_code_int, stop_code_char)
    logical(c_bool), intent(in) :: quiet
    integer(c_int), intent(in), optional :: stop_code_int
    character(len=*), intent(in), optional :: stop_code_char
    call unimplemented('prif_stop')
  end subroutine prif_stop

  module subroutine prif_init(stat)
    integer(c_int), intent(out) :: stat
    call unimplemented('prif_init')
  end subroutine prif_init

  module subroutine prif_error_stop(quiet, stop_code_int, stop_code_char)
    logical(c_bool), intent(in) :: quiet
    integer(c_int), intent(in), optional :: stop_code_int
    character(len=*), intent(in), optional :: stop_code_char
    call unimplemented('prif_error_stop')
  end subroutine prif_error_stop

  module subroutine prif_register_stop_callback(callback)
    procedure(prif_stop_callback_interface), pointer, intent(in) :: callback
    call unimplemented('prif_register_stop_callback')
  end subroutine prif_register_stop_callback

  module subroutine prif_fail_image()
    call unimplemented('prif_fail_image')
  end subroutine prif_fail_image

  module subroutine prif_num_images(num_images)
    integer(c_int), intent(out) :: num_images
    call unimplemented('prif_num_images')
  end subroutine prif_num_images

  module subroutine prif_num_images_with_team(team, num_images)
    type(prif_team_type), intent(in) :: team
    integer(c_int), intent(out) :: num_images
    call unimplemented('prif_num_images_with_team')
  end subroutine prif_num_images_with_team

  module subroutine prif_num_images_with_team_number(team_number, num_images)
    integer(c_int64_t), intent(in) :: team_number
    integer(c_int), intent(out) :: num_images
    call unimplemented('prif_num_images_with_team_number')
  end subroutine prif_num_images_with_team_number

  module subroutine prif_this_image_no_coarray(team, this_image)
    type(prif_team_type), intent(in), optional :: team
    integer(c_int), intent(out) :: this_image
    call unimplemented('prif_this_image_no_coarray')
  end subroutine prif_this_image_no_coarray

  module subroutine prif_this_image_with_coarray(coarray_handle, team, &
      cosubscripts)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    type(prif_team_type), intent(in), optional :: team
    integer(c_int64_t), intent(out) :: cosubscripts(:)
    call unimplemented('prif_this_image_with_coarray')
  end subroutine prif_this_image_with_coarray

  module subroutine prif_this_image_with_dim(coarray_handle, dim, team, &
      cosubscript)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int), intent(in) :: dim
    type(prif_team_type), intent(in), optional :: team
    integer(c_int64_t), intent(out) :: cosubscript
    call unimplemented('prif_this_image_with_dim')
  end subroutine prif_this_image_with_dim

  module subroutine prif_failed_images(team, failed_images)
    type(prif_team_type), intent(in), optional :: team
    integer(c_int), allocatable, intent(out) :: failed_images(:)
    call unimplemented('prif_failed_images')
  end subroutine prif_failed_images

  module subroutine prif_stopped_images(team, stopped_images)
    type(prif_team_type), intent(in), optional :: team
    integer(c_int), allocatable, intent(out) :: stopped_images(:)
    call unimplemented('prif_stopped_images')
  end subroutine prif_stopped_images

  module subroutine prif_image_status(image, team, image_status)
    integer(c_int), intent(in) :: image
    type(prif_team_type), intent(in), optional :: team
    integer(c_int), intent(out) :: image_status
    call unimplemented('prif_image_status')
  end subroutine prif_image_status

  module subroutine prif_allocate_coarray(lcobounds, ucobounds, &
      size_in_bytes, final_proc, coarray_handle, allocated_memory, stat, &
      errmsg, errmsg_alloc)
    integer(c_int64_t), intent(in) :: lcobounds(:), ucobounds(:)
    integer(c_size_t), intent(in) :: size_in_bytes
    procedure(prif_coarray_cleanup_interface), pointer, intent(in) &
        :: final_proc
    type(prif_coarray_handle), intent(out) :: coarray_handle
    type(c_ptr), intent(out) :: allocated_memory
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_allocate_coarray')
  end subroutine prif_allocate_coarray

  module subroutine prif_allocate(size_in_bytes, allocated_memory, stat, &
      errmsg, errmsg_alloc)
    integer(c_size_t), intent(in) :: size_in_bytes
    type(c_ptr), intent(out) :: allocated_memory
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_allocate')
  end subroutine prif_allocate

  module subroutine prif_deallocate_coarray(coarray_handle, stat, errmsg, &
      errmsg_alloc)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_deallocate_coarray')
  end subroutine prif_deallocate_coarray

  module subroutine prif_deallocate_coarrays(coarray_handles, stat, &
      errmsg, errmsg_alloc)
    type(prif_coarray_handle), intent(in) :: coarray_handles(:)
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_deallocate_coarrays')
  end subroutine prif_deallocate_coarrays

  module subroutine prif_deallocate(mem, stat, errmsg, errmsg_alloc)
    type(c_ptr), intent(in) :: mem
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_deallocate')
  end subroutine prif_deallocate

  module subroutine prif_alias_create(source_handle, alias_lcobounds, &
      alias_ucobounds, data_pointer_offset, alias_handle)
    type(prif_coarray_handle), intent(in) :: source_handle
    integer(c_int64_t), intent(in) :: alias_lcobounds(:)
    integer(c_int64_t), intent(in) :: alias_ucobounds(:)
    integer(c_size_t), intent(in) :: data_pointer_offset
    type(prif_coarray_handle), intent(out) :: alias_handle
    call unimplemented('prif_alias_create')
  end subroutine prif_alias_create

  module subroutine prif_alias_destroy(alias_handle)
    type(prif_coarray_handle), intent(in) :: alias_handle
    call unimplemented('prif_alias_destroy')
  end subroutine prif_alias_destroy

  module subroutine prif_image_index(coarray_handle, sub, image_index)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int64_t), intent(in) :: sub(:)
    integer(c_int), intent(out) :: image_index
    call unimplemented('prif_image_index')
  end subroutine prif_image_index

  module subroutine prif_image_index_with_team(coarray_handle, sub, team, &
      image_index)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int64_t), intent(in) :: sub(:)
    type(prif_team_type), intent(in) :: team
    integer(c_int), intent(out) :: image_index
    call unimplemented('prif_image_index_with_team')
  end subroutine prif_image_index_with_team

  module subroutine prif_image_index_with_team_number(coarray_handle, sub, &
      team_number, image_index)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int64_t), intent(in) :: sub(:)
    integer(c_int64_t), intent(in) :: team_number
    integer(c_int), intent(out) :: image_index
    call unimplemented('prif_image_index_with_team_number')
  end subroutine prif_image_index_with_team_number

  module subroutine prif_initial_team_index(coarray_handle, sub, &
      initial_team_index, stat)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int64_t), intent(in) :: sub(:)
    integer(c_int), intent(out) :: initial_team_index
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_initial_team_index')
  end subroutine prif_initial_team_index

  module subroutine prif_initial_team_index_with_team(coarray_handle, sub, &
      team, initial_team_index, stat)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int64_t), intent(in) :: sub(:)
    type(prif_team_type), intent(in) :: team
    integer(c_int), intent(out) :: initial_team_index
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_initial_team_index_with_team')
  end subroutine prif_initial_team_index_with_team

  module subroutine &
      prif_initial_team_index_with_team_number(coarray_handle, sub, &
      team_number, initial_team_index, stat)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int64_t), intent(in) :: sub(:)
    integer(c_int64_t), intent(in) :: team_number
    integer(c_int), intent(out) :: initial_team_index
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_initial_team_index_with_team_number')
  end subroutine prif_initial_team_index_with_team_number

  module subroutine prif_lcobound_no_dim(coarray_handle, lcobounds)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int64_t), intent(out) :: lcobounds(:)
    call unimplemented('prif_lcobound_no_dim')
  end subroutine prif_lcobound_no_dim

  module subroutine prif_lcobound_with_dim(coarray_handle, dim, lcobound)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int), intent(in) :: dim
    integer(c_int64_t), intent(out) :: lcobound
    call unimplemented('prif_lcobound_with_dim')
  end subroutine prif_lcobound_with_dim

  module subroutine prif_ucobound_no_dim(coarray_handle, ucobounds)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int64_t), intent(out) :: ucobounds(:)
    call unimplemented('prif_ucobound_no_dim')
  end subroutine prif_ucobound_no_dim

  module subroutine prif_ucobound_with_dim(coarray_handle, dim, ucobound)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int), intent(in) :: dim
    integer(c_int64_t), intent(out) :: ucobound
    call unimplemented('prif_ucobound_with_dim')
  end subroutine prif_ucobound_with_dim

  module subroutine prif_coshape(coarray_handle, sizes)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(out) :: sizes(:)
    call unimplemented('prif_coshape')
  end subroutine prif_coshape

  module subroutine prif_local_data_pointer(coarray_handle, local_data) &
      bind(C)
    type(prif_coarray_handle), value, intent(in) :: coarray_handle
    type(c_ptr), intent(out) :: local_data
    call unimplemented('prif_local_data_pointer')
  end subroutine prif_local_data_pointer

  module subroutine prif_size_bytes(coarray_handle, data_size) bind(C)
    type(prif_coarray_handle), value, intent(in) :: coarray_handle
    integer(c_size_t), intent(out) :: data_size
    call unimplemented('prif_size_bytes')
  end subroutine prif_size_bytes

  module subroutine prif_set_context_data(coarray_handle, context_data) &
      bind(C)
    type(prif_coarray_handle), value, intent(in) :: coarray_handle
    type(c_ptr), value, intent(in) :: context_data
    call unimplemented('prif_set_context_data')
  end subroutine prif_set_context_data

  module subroutine prif_get_context_data(coarray_handle, context_data) &
      bind(C)
    type(prif_coarray_handle), value, intent(in) :: coarray_handle
    type(c_ptr), intent(out) :: context_data
    call unimplemented('prif_get_context_data')
  end subroutine prif_get_context_data

  module subroutine prif_get(image_num, coarray_handle, offset, &
      current_image_buffer, size_in_bytes, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_size_t), intent(in) :: size_in_bytes
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_get')
  end subroutine prif_get

  module subroutine prif_get_indirect(image_num, remote_ptr, &
      current_image_buffer, size_in_bytes, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: remote_ptr
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_size_t), intent(in) :: size_in_bytes
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_get_indirect')
  end subroutine prif_get_indirect

  module subroutine prif_put(image_num, coarray_handle, offset, &
      current_image_buffer, size_in_bytes, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_size_t), intent(in) :: size_in_bytes
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_put')
  end subroutine prif_put

  module subroutine prif_put_indirect(image_num, remote_ptr, &
      current_image_buffer, size_in_bytes, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: remote_ptr
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_size_t), intent(in) :: size_in_bytes
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_put_indirect')
  end subroutine prif_put_indirect

  module subroutine prif_put_with_notify(image_num, coarray_handle, &
      offset, current_image_buffer, size_in_bytes, notify_coarray_handle, &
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
    call unimplemented('prif_put_with_notify')
  end subroutine prif_put_with_notify

  module subroutine prif_put_with_notify_indirect(image_num, &
      coarray_handle, offset, current_image_buffer, size_in_bytes, &
      notify_ptr, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_size_t), intent(in) :: size_in_bytes
    integer(c_intptr_t), intent(in) :: notify_ptr
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_put_with_notify_indirect')
  end subroutine prif_put_with_notify_indirect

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
    call unimplemented('prif_put_indirect_with_notify')
  end subroutine prif_put_indirect_with_notify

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
    call unimplemented('prif_put_indirect_with_notify_indirect')
  end subroutine prif_put_indirect_with_notify_indirect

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
    call unimplemented('prif_get_strided')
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
    call unimplemented('prif_get_strided_indirect')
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
    call unimplemented('prif_put_strided')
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
    call unimplemented('prif_put_strided_indirect')
  end subroutine prif_put_strided_indirect

  module subroutine prif_put_strided_with_notify(image_num, &
      coarray_handle, offset, remote_stride, current_image_buffer, &
      current_image_stride, element_size, extent, notify_coarray_handle, &
      notify_offset, stat, errmsg, errmsg_alloc)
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
    call unimplemented('prif_put_strided_with_notify')
  end subroutine prif_put_strided_with_notify

  module subroutine prif_put_strided_with_notify_indirect(image_num, &
      coarray_handle, offset, remote_stride, current_image_buffer, &
      current_image_stride, element_size, extent, notify_ptr, stat, &
      errmsg, errmsg_alloc)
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
    call unimplemented('prif_put_strided_with_notify_indirect')
  end subroutine prif_put_strided_with_notify_indirect

  module subroutine prif_put_strided_indirect_with_notify(image_num, &
      remote_ptr, remote_stride, current_image_buffer, &
      current_image_stride, element_size, extent, notify_coarray_handle, &
      notify_offset, stat, errmsg, errmsg_alloc)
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
    call unimplemented('prif_put_strided_indirect_with_notify')
  end subroutine prif_put_strided_indirect_with_notify

  module subroutine &
      prif_put_strided_indirect_with_notify_indirect(image_num, &
      remote_ptr, remote_stride, current_image_buffer, &
      current_image_stride, element_size, extent, notify_ptr, stat, &
      errmsg, errmsg_alloc)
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
    call unimplemented('prif_put_strided_indirect_with_notify_indirect')
  end subroutine prif_put_strided_indirect_with_notify_indirect

  module subroutine prif_sync_memory(stat, errmsg, errmsg_alloc)
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_sync_memory')
  end subroutine prif_sync_memory

  module subroutine prif_sync_all(stat, errmsg, errmsg_alloc)
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_sync_all')
  end subroutine prif_sync_all

  module subroutine prif_sync_team(team, stat, errmsg, errmsg_alloc)
    type(prif_team_type), intent(in) :: team
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_sync_team')
  end subroutine prif_sync_team

  module subroutine prif_sync_images(image_set, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in), optional :: image_set(:)
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_sync_images')
  end subroutine prif_sync_images

  module subroutine prif_lock(image_num, coarray_handle, offset, &
      acquired_lock, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    logical(c_bool), intent(out), optional :: acquired_lock
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_lock')
  end subroutine prif_lock

  module subroutine prif_lock_indirect(image_num, lock_var_ptr, &
      acquired_lock, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: lock_var_ptr
    logical(c_bool), intent(out), optional :: acquired_lock
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_lock_indirect')
  end subroutine prif_lock_indirect

  module subroutine prif_unlock(image_num, coarray_handle, offset, stat, &
      errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_unlock')
  end subroutine prif_unlock

  module subroutine prif_unlock_indirect(image_num, lock_var_ptr, stat, &
      errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: lock_var_ptr
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_unlock_indirect')
  end subroutine prif_unlock_indirect

  module subroutine prif_critical(critical_coarray, stat, errmsg, &
      errmsg_alloc)
    type(prif_coarray_handle), intent(in) :: critical_coarray
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_critical')
  end subroutine prif_critical

  module subroutine prif_end_critical(critical_coarray)
    type(prif_coarray_handle), intent(in) :: critical_coarray
    call unimplemented('prif_end_critical')
  end subroutine prif_end_critical

  module subroutine prif_event_post(image_num, coarray_handle, offset, &
      stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_event_post')
  end subroutine prif_event_post

  module subroutine prif_event_post_indirect(image_num, event_var_ptr, &
      stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: event_var_ptr
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_event_post_indirect')
  end subroutine prif_event_post_indirect

  module subroutine prif_event_wait(event_var_ptr, until_count, stat, &
      errmsg, errmsg_alloc)
    type(c_ptr), intent(in) :: event_var_ptr
    integer(c_int64_t), intent(in), optional :: until_count
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_event_wait')
  end subroutine prif_event_wait

  module subroutine prif_event_query(event_var_ptr, count, stat)
    type(c_ptr), intent(in) :: event_var_ptr
    integer(c_int64_t), intent(out) :: count
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_event_query')
  end subroutine prif_event_query

  module subroutine prif_notify_wait(notify_var_ptr, until_count, stat, &
      errmsg, errmsg_alloc)
    type(c_ptr), intent(in) :: notify_var_ptr
    integer(c_int64_t), intent(in), optional :: until_count
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_notify_wait')
  end subroutine prif_notify_wait

  module subroutine prif_form_team(team_number, team, new_index, stat, &
      errmsg, errmsg_alloc)
    integer(c_int64_t), intent(in) :: team_number
    type(prif_team_type), intent(out) :: team
    integer(c_int), intent(in), optional :: new_index
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_form_team')
  end subroutine prif_form_team

  module subroutine prif_get_team(level, team)
    integer(c_int), intent(in), optional :: level
    type(prif_team_type), intent(out) :: team
    call unimplemented('prif_get_team')
  end subroutine prif_get_team

  module subroutine prif_team_number(team, team_number)
    type(prif_team_type), intent(in), optional :: team
    integer(c_int64_t), intent(out) :: team_number
    call unimplemented('prif_team_number')
  end subroutine prif_team_number

  module subroutine prif_change_team(team, stat, errmsg, errmsg_alloc)
    type(prif_team_type), intent(in) :: team
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_change_team')
  end subroutine prif_change_team

  module subroutine prif_end_team(stat, errmsg, errmsg_alloc)
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_end_team')
  end subroutine prif_end_team

  module subroutine prif_co_broadcast(a, source_image, stat, errmsg, &
      errmsg_alloc)
    type(*), intent(inout), target :: a(..)
    integer(c_int), intent(in) :: source_image
    integer(c_int), optional, intent(out) :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_co_broadcast')
  end subroutine prif_co_broadcast

  module subroutine prif_co_broadcast_cptr(a_ptr, size_in_bytes, &
      source_image, stat, errmsg, errmsg_alloc)
    type(c_ptr), intent(in) :: a_ptr
    integer(c_size_t), intent(in) :: size_in_bytes
    integer(c_int), intent(in) :: source_image
    integer(c_int), optional, intent(out) :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_co_broadcast_cptr')
  end subroutine prif_co_broadcast_cptr

  module subroutine prif_co_max(a, result_image, stat, errmsg, errmsg_alloc)
    type(*), intent(inout), target :: a(..)
    integer(c_int), intent(in), optional :: result_image
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_co_max')
  end subroutine prif_co_max

  module subroutine prif_co_max_character(a, result_image, stat, errmsg, &
      errmsg_alloc)
    character(len=*, kind=c_char), intent(inout), target :: a(..)
    integer(c_int), intent(in), optional :: result_image
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_co_max_character')
  end subroutine prif_co_max_character

  module subroutine prif_co_min(a, result_image, stat, errmsg, errmsg_alloc)
    type(*), intent(inout), target :: a(..)
    integer(c_int), intent(in), optional :: result_image
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_co_min')
  end subroutine prif_co_min

  module subroutine prif_co_min_character(a, result_image, stat, errmsg, &
      errmsg_alloc)
    character(len=*, kind=c_char), intent(inout), target :: a(..)
    integer(c_int), intent(in), optional :: result_image
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_co_min_character')
  end subroutine prif_co_min_character

  module subroutine prif_co_sum(a, result_image, stat, errmsg, errmsg_alloc)
    type(*), intent(inout), target :: a(..)
    integer(c_int), intent(in), optional :: result_image
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_co_sum')
  end subroutine prif_co_sum

  module subroutine prif_co_reduce(a, operation_wrapper, cdata, &
      result_image, stat, errmsg, errmsg_alloc)
    type(*), intent(inout), target :: a(..)
    procedure(prif_operation_wrapper_interface), pointer, intent(in) &
        :: operation_wrapper
    type(c_ptr), intent(in), value :: cdata
    integer(c_int), intent(in), optional :: result_image
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_co_reduce')
  end subroutine prif_co_reduce

  module subroutine prif_co_reduce_cptr(a_ptr, element_size, &
      element_count, operation_wrapper, cdata, result_image, stat, errmsg, &
      errmsg_alloc)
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
    call unimplemented('prif_co_reduce_cptr')
  end subroutine prif_co_reduce_cptr

  module subroutine prif_atomic_add(image_num, coarray_handle, offset, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_add')
  end subroutine prif_atomic_add

  module subroutine prif_atomic_add_indirect(image_num, atom_remote_ptr, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_add_indirect')
  end subroutine prif_atomic_add_indirect

  module subroutine prif_atomic_and(image_num, coarray_handle, offset, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_and')
  end subroutine prif_atomic_and

  module subroutine prif_atomic_and_indirect(image_num, atom_remote_ptr, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_and_indirect')
  end subroutine prif_atomic_and_indirect

  module subroutine prif_atomic_or(image_num, coarray_handle, offset, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_or')
  end subroutine prif_atomic_or

  module subroutine prif_atomic_or_indirect(image_num, atom_remote_ptr, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_or_indirect')
  end subroutine prif_atomic_or_indirect

  module subroutine prif_atomic_xor(image_num, coarray_handle, offset, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_xor')
  end subroutine prif_atomic_xor

  module subroutine prif_atomic_xor_indirect(image_num, atom_remote_ptr, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_xor_indirect')
  end subroutine prif_atomic_xor_indirect

  module subroutine prif_atomic_fetch_add(image_num, coarray_handle, &
      offset, value, old, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_fetch_add')
  end subroutine prif_atomic_fetch_add

  module subroutine prif_atomic_fetch_add_indirect(image_num, &
      atom_remote_ptr, value, old, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_fetch_add_indirect')
  end subroutine prif_atomic_fetch_add_indirect

  module subroutine prif_atomic_fetch_and(image_num, coarray_handle, &
      offset, value, old, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_fetch_and')
  end subroutine prif_atomic_fetch_and

  module subroutine prif_atomic_fetch_and_indirect(image_num, &
      atom_remote_ptr, value, old, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_fetch_and_indirect')
  end subroutine prif_atomic_fetch_and_indirect

  module subroutine prif_atomic_fetch_or(image_num, coarray_handle, &
      offset, value, old, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_fetch_or')
  end subroutine prif_atomic_fetch_or

  module subroutine prif_atomic_fetch_or_indirect(image_num, &
      atom_remote_ptr, value, old, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_fetch_or_indirect')
  end subroutine prif_atomic_fetch_or_indirect

  module subroutine prif_atomic_fetch_xor(image_num, coarray_handle, &
      offset, value, old, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_fetch_xor')
  end subroutine prif_atomic_fetch_xor

  module subroutine prif_atomic_fetch_xor_indirect(image_num, &
      atom_remote_ptr, value, old, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_fetch_xor_indirect')
  end subroutine prif_atomic_fetch_xor_indirect

  module subroutine prif_atomic_define_int(image_num, coarray_handle, &
      offset, value, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_define_int')
  end subroutine prif_atomic_define_int

  module subroutine prif_atomic_define_logical(image_num, coarray_handle, &
      offset, value, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_define_logical')
  end subroutine prif_atomic_define_logical

  module subroutine prif_atomic_define_int_indirect(image_num, &
      atom_remote_ptr, value, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_define_int_indirect')
  end subroutine prif_atomic_define_int_indirect

  module subroutine prif_atomic_define_logical_indirect(image_num, &
      atom_remote_ptr, value, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(in) :: value
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_define_logical_indirect')
  end subroutine prif_atomic_define_logical_indirect

  module subroutine prif_atomic_ref_int(image_num, coarray_handle, offset, &
      value, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: value
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_ref_int')
  end subroutine prif_atomic_ref_int

  module subroutine prif_atomic_ref_logical(image_num, coarray_handle, &
      offset, value, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(out) :: value
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_ref_logical')
  end subroutine prif_atomic_ref_logical

  module subroutine prif_atomic_ref_int_indirect(image_num, &
      atom_remote_ptr, value, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: value
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_ref_int_indirect')
  end subroutine prif_atomic_ref_int_indirect

  module subroutine prif_atomic_ref_logical_indirect(image_num, &
      atom_remote_ptr, value, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(out) :: value
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_ref_logical_indirect')
  end subroutine prif_atomic_ref_logical_indirect

  module subroutine prif_atomic_cas_int(image_num, coarray_handle, offset, &
      old, compare, new, stat)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: compare
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: new
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_cas_int')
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
    call unimplemented('prif_atomic_cas_logical')
  end subroutine prif_atomic_cas_logical

  module subroutine prif_atomic_cas_int_indirect(image_num, &
      atom_remote_ptr, old, compare, new, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    integer(PRIF_ATOMIC_INT_KIND), intent(out) :: old
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: compare
    integer(PRIF_ATOMIC_INT_KIND), intent(in) :: new
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_cas_int_indirect')
  end subroutine prif_atomic_cas_int_indirect

  module subroutine prif_atomic_cas_logical_indirect(image_num, &
      atom_remote_ptr, old, compare, new, stat)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: atom_remote_ptr
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(out) :: old
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(in) :: compare
    logical(PRIF_ATOMIC_LOGICAL_KIND), intent(in) :: new
    integer(c_int), intent(out), optional :: stat
    call unimplemented('prif_atomic_cas_logical_indirect')
  end subroutine prif_atomic_cas_logical_indirect

end submodule prif_stub_s
