! The prif procedures that are not implemented yet: each stops with an
! error, so that programs using any part of prif compile and link.
! Procedures move from here to their own submodules as they are written.
!
! The procedures repeat their interfaces ("module subroutine") instead of
! using "module procedure": gfortran 16.2 rejects a procedure-pointer
! dummy argument with an abstract interface ("Interface of 'final_proc'
! at (1) must be explicit") in the "module procedure" form.
!
! SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1

submodule (prif:prif_common_s) prif_stub_s
  implicit none

contains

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


  module subroutine prif_sync_team(team, stat, errmsg, errmsg_alloc)
    type(prif_team_type), intent(in) :: team
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call unimplemented('prif_sync_team')
  end subroutine prif_sync_team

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

end submodule prif_stub_s
