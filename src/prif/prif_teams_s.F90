! Teams (PRIF 0.8, section 5.12), SYNC TEAM and NUM_IMAGES with a team.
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

! A prif_team_type points to a prif_team_descriptor holding the
! runtime's team (a caf_team_t); the runtime keeps the team stack.

submodule (prif:prif_common_s) prif_teams_s
  use, intrinsic :: iso_c_binding, only: c_f_procpointer, c_null_funptr
  implicit none

  interface
    subroutine caf_form_team(team_no, team, new_index, stat, errmsg, &
        errmsg_len) bind(C, name='_gfortran_caf_form_team')
      import :: c_int, c_ptr, c_size_t
      integer(c_int), value :: team_no
      type(c_ptr), value :: team, new_index, stat, errmsg
      integer(c_size_t), value :: errmsg_len
    end subroutine caf_form_team

    subroutine caf_change_team(team, stat, errmsg, errmsg_len) &
        bind(C, name='_gfortran_caf_change_team')
      import :: c_ptr, c_size_t
      type(c_ptr), value :: team, stat, errmsg
      integer(c_size_t), value :: errmsg_len
    end subroutine caf_change_team

    subroutine caf_end_team(stat, errmsg, errmsg_len) &
        bind(C, name='_gfortran_caf_end_team')
      import :: c_ptr, c_size_t
      type(c_ptr), value :: stat, errmsg
      integer(c_size_t), value :: errmsg_len
    end subroutine caf_end_team

    subroutine caf_sync_team(team, stat, errmsg, errmsg_len) &
        bind(C, name='_gfortran_caf_sync_team')
      import :: c_ptr, c_size_t
      type(c_ptr), value :: team, stat, errmsg
      integer(c_size_t), value :: errmsg_len
    end subroutine caf_sync_team

    function caf_team_number(team) result(number) &
        bind(C, name='_gfortran_caf_team_number')
      import :: c_int, c_ptr
      type(c_ptr), value :: team
      integer(c_int) :: number
    end function caf_team_number

    function c_team_size(number) result(n) &
        bind(C, name='prif_gaspi_team_size')
      import :: c_int
      integer(c_int), value :: number
      integer(c_int) :: n
    end function c_team_size

    subroutine c_heap_free(offset) bind(C, name='prif_gaspi_heap_free')
      import :: c_int64_t
      integer(c_int64_t), value :: offset
    end subroutine c_heap_free
  end interface

contains

  ! A team value for the runtime's team CORE.
  function team_value(core) result(team)
    type(c_ptr), intent(in) :: core
    type(prif_team_type) :: team
    allocate (team%info)
    team%info%core = core
  end function team_value

  module subroutine prif_form_team(team_number, team, new_index, stat, &
      errmsg, errmsg_alloc)
    integer(c_int64_t), intent(in) :: team_number
    type(prif_team_type), intent(out) :: team
    integer(c_int), intent(in), optional :: new_index
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    type(c_ptr), target :: core
    integer(c_int), target :: s, index
    character(kind=c_char), target :: buf(msg_len)
    type(c_ptr) :: index_ptr
    core = c_null_ptr
    index_ptr = c_null_ptr
    if (present(new_index)) then
      index = new_index
      index_ptr = c_loc(index)
    end if
    if (present(stat)) then
      call caf_form_team(int(team_number, c_int), c_loc(core), index_ptr, &
          c_loc(s), c_loc(buf), int(msg_len, c_size_t))
      call finish(s, buf, stat, errmsg, errmsg_alloc)
      if (s /= 0) return
    else
      call caf_form_team(int(team_number, c_int), c_loc(core), index_ptr, &
          c_null_ptr, c_null_ptr, 0_c_size_t)
    end if
    team = team_value(core)
  end subroutine prif_form_team

  module subroutine prif_change_team(team, stat, errmsg, errmsg_alloc)
    type(prif_team_type), intent(in) :: team
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int), target :: s
    character(kind=c_char), target :: buf(msg_len)
    if (present(stat)) then
      call caf_change_team(core_of(team), c_loc(s), c_loc(buf), &
          int(msg_len, c_size_t))
      call finish(s, buf, stat, errmsg, errmsg_alloc)
    else
      call caf_change_team(core_of(team), c_null_ptr, c_null_ptr, &
          0_c_size_t)
    end if
  end subroutine prif_change_team

  ! END TEAM deallocates the coarrays allocated in the team (their final
  ! procedures run on every image of the team), then returns to the
  ! parent team.
  module subroutine prif_end_team(stat, errmsg, errmsg_alloc)
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int), target :: s
    character(kind=c_char), target :: buf(msg_len)
    call free_team_coarrays(caf_get_team(c_null_ptr))
    if (present(stat)) then
      call caf_end_team(c_loc(s), c_loc(buf), int(msg_len, c_size_t))
      call finish(s, buf, stat, errmsg, errmsg_alloc)
    else
      call caf_end_team(c_null_ptr, c_null_ptr, 0_c_size_t)
    end if
  end subroutine prif_end_team

  ! Free the live coarrays allocated while CORE was the current team.
  ! Every image of the team allocated them in the same order, so all
  ! visit them in the same order (newest first).
  subroutine free_team_coarrays(core)
    type(c_ptr), intent(in) :: core
    type(allocation), pointer :: a, next
    procedure(prif_coarray_cleanup_interface), pointer :: fp
    type(prif_coarray_handle) :: h
    logical :: any_freed
    any_freed = .false.
    a => live
    do while (associated(a))
      next => a%next
      if (c_associated(a%team, core)) then
        if (.not. any_freed) call caf_sync_all(c_null_ptr, c_null_ptr, &
            0_c_size_t)
        any_freed = .true.
        if (a%final_proc /= 0) then
          h%info = c_loc(a%owner)
          call c_f_procpointer(transfer(a%final_proc, c_null_funptr), fp)
          call fp(h)
        end if
        call c_heap_free(a%heap_offset)
        call unlink_allocation(a)
        deallocate (a%owner)
        deallocate (a)
      end if
      a => next
    end do
  end subroutine free_team_coarrays

  module subroutine prif_get_team(level, team)
    integer(c_int), intent(in), optional :: level
    type(prif_team_type), intent(out) :: team
    integer(c_int32_t), target :: caf_level
    if (.not. present(level)) then
      team = team_value(caf_get_team(c_null_ptr))
      return
    end if
    select case (level)
    case (PRIF_INITIAL_TEAM)
      caf_level = 0
    case (PRIF_PARENT_TEAM)
      caf_level = 1
    case (PRIF_CURRENT_TEAM)
      caf_level = 2
    case default
      error stop 'prif_get_team: invalid level'
    end select
    team = team_value(caf_get_team(c_loc(caf_level)))
  end subroutine prif_get_team

  module subroutine prif_team_number(team, team_number)
    type(prif_team_type), intent(in), optional :: team
    integer(c_int64_t), intent(out) :: team_number
    team_number = caf_team_number(core_of(team))
  end subroutine prif_team_number

  module subroutine prif_sync_team(team, stat, errmsg, errmsg_alloc)
    type(prif_team_type), intent(in) :: team
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int), target :: s
    character(kind=c_char), target :: buf(msg_len)
    if (present(stat)) then
      call caf_sync_team(core_of(team), c_loc(s), c_loc(buf), &
          int(msg_len, c_size_t))
      call finish(s, buf, stat, errmsg, errmsg_alloc)
    else
      call caf_sync_team(core_of(team), c_null_ptr, c_null_ptr, 0_c_size_t)
    end if
  end subroutine prif_sync_team

  module subroutine prif_num_images_with_team(team, num_images)
    type(prif_team_type), intent(in) :: team
    integer(c_int), intent(out) :: num_images
    num_images = caf_num_images(core_of(team), c_null_ptr)
  end subroutine prif_num_images_with_team

  module subroutine prif_num_images_with_team_number(team_number, num_images)
    integer(c_int64_t), intent(in) :: team_number
    integer(c_int), intent(out) :: num_images
    num_images = c_team_size(int(team_number, c_int))
    if (num_images < 0) error stop &
        'prif_num_images_with_team_number: no team with that number'
  end subroutine prif_num_images_with_team_number

end submodule prif_teams_s
