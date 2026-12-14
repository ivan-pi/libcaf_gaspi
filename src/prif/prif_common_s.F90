! Shared parts of the prif implementation: the C entry points of the
! GASPI runtime, the translation of STAT= values and messages, and the
! state that several submodules need.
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

! Until the runtime is split into a compiler-neutral core (plan, P0),
! the procedures call the libcaf.h entry points of the same sources,
! which take C pointers and lengths only.  They never see a gfortran
! array descriptor here.

submodule (prif) prif_common_s
  use, intrinsic :: iso_c_binding, only: c_associated, c_f_pointer, &
      c_int32_t, c_loc, c_null_char
  use, intrinsic :: iso_fortran_env, only: error_unit, output_unit
  implicit none

  ! Size of the buffer the runtime writes error messages into.
  integer, parameter :: msg_len = 128

  ! STAT= values of libcaf.h (enum caf_stat_codes).
  integer(c_int), parameter :: caf_stat_stopped_image = 6000
  integer(c_int), parameter :: caf_stat_failed_image = 6001
  integer(c_int), parameter :: caf_stat_unlocked_failed_image = 6002

  ! prif_init has run on this image.
  logical :: initialized = .false.

  ! A coarray handle points to a descriptor (cobounds and the offset of
  ! its data), which points to the allocation (symmetric heap offset,
  ! size, final_proc, context data); aliases share the allocation.
  ! FINAL_PROC holds a C_FUNPTR as an integer: gfortran 16.2 loses the
  ! BIND(C) of C_FUNPTR when a submodule's descendants import it.
  type :: allocation
    integer(c_int64_t) :: heap_offset = 0
    integer(c_size_t) :: size = 0
    type(c_ptr) :: local = c_null_ptr
    integer(c_intptr_t) :: final_proc = 0
    type(c_ptr) :: context = c_null_ptr
    ! The team current at allocation (a caf_team_t), and the descriptor
    ! made by prif_allocate_coarray: END TEAM frees what its team
    ! allocated.  All live allocations form a list.
    type(c_ptr) :: team = c_null_ptr
    type(descriptor), pointer :: owner => null()
    type(allocation), pointer :: prev => null(), next => null()
  end type allocation

  type :: descriptor
    type(allocation), pointer :: alloc => null()
    integer(c_size_t) :: data_offset = 0
    ! UCO(corank) follows the size of the current team when the last
    ! upper cobound was given as '*' (STAR).
    integer(c_int64_t), allocatable :: lco(:), uco(:)
    logical :: star = .false.
    logical :: alias = .false.
  end type descriptor

  ! Live coarray allocations, newest first.
  type(allocation), pointer :: live => null()

  ! Stop callbacks, newest first (prif_register_stop_callback).
  type :: callback_entry
    procedure(prif_stop_callback_interface), pointer, nopass :: callback &
        => null()
    type(callback_entry), pointer :: next => null()
  end type callback_entry
  type(callback_entry), pointer :: callbacks => null()

  interface
    subroutine caf_init(argc, argv) bind(C, name='_gfortran_caf_init')
      import :: c_ptr
      type(c_ptr), value :: argc, argv
    end subroutine caf_init

    subroutine prif_gaspi_start() bind(C, name='prif_gaspi_start')
    end subroutine prif_gaspi_start

    function caf_this_image(team) result(image) &
        bind(C, name='_gfortran_caf_this_image')
      import :: c_int, c_ptr
      type(c_ptr), value :: team
      integer(c_int) :: image
    end function caf_this_image

    function caf_num_images(team, team_number) result(n) &
        bind(C, name='_gfortran_caf_num_images')
      import :: c_int, c_ptr
      type(c_ptr), value :: team, team_number
      integer(c_int) :: n
    end function caf_num_images

    function caf_image_status(image, team) result(status) &
        bind(C, name='_gfortran_caf_image_status')
      import :: c_int, c_ptr
      integer(c_int), value :: image
      type(c_ptr), value :: team
      integer(c_int) :: status
    end function caf_image_status

    function caf_get_team(level) result(team) &
        bind(C, name='_gfortran_caf_get_team')
      import :: c_ptr
      type(c_ptr), value :: level
      type(c_ptr) :: team
    end function caf_get_team

    subroutine caf_sync_all(stat, errmsg, errmsg_len) &
        bind(C, name='_gfortran_caf_sync_all')
      import :: c_ptr, c_size_t
      type(c_ptr), value :: stat, errmsg
      integer(c_size_t), value :: errmsg_len
    end subroutine caf_sync_all

    subroutine caf_sync_memory(stat, errmsg, errmsg_len) &
        bind(C, name='_gfortran_caf_sync_memory')
      import :: c_ptr, c_size_t
      type(c_ptr), value :: stat, errmsg
      integer(c_size_t), value :: errmsg_len
    end subroutine caf_sync_memory

    subroutine caf_sync_images(count, images, stat, errmsg, errmsg_len) &
        bind(C, name='_gfortran_caf_sync_images')
      import :: c_int, c_ptr, c_size_t
      integer(c_int), value :: count
      integer(c_int), intent(in) :: images(*)
      type(c_ptr), value :: stat, errmsg
      integer(c_size_t), value :: errmsg_len
    end subroutine caf_sync_images

    subroutine caf_stop_numeric(code, quiet) &
        bind(C, name='_gfortran_caf_stop_numeric')
      import :: c_bool, c_int
      integer(c_int), value :: code
      logical(c_bool), value :: quiet
    end subroutine caf_stop_numeric

    subroutine caf_error_stop(code, quiet) &
        bind(C, name='_gfortran_caf_error_stop')
      import :: c_bool, c_int
      integer(c_int), value :: code
      logical(c_bool), value :: quiet
    end subroutine caf_error_stop

    subroutine caf_fail_image() bind(C, name='_gfortran_caf_fail_image')
    end subroutine caf_fail_image

    function c_heap_address(image, offset) result(addr) &
        bind(C, name='prif_gaspi_heap_address')
      import :: c_int, c_int64_t, c_intptr_t
      integer(c_int), value :: image
      integer(c_int64_t), value :: offset
      integer(c_intptr_t) :: addr
    end function c_heap_address

    subroutine c_heap_free(offset) bind(C, name='prif_gaspi_heap_free')
      import :: c_int64_t
      integer(c_int64_t), value :: offset
    end subroutine c_heap_free

    function c_team_size(number) result(n) &
        bind(C, name='prif_gaspi_team_size')
      import :: c_int
      integer(c_int), value :: number
      integer(c_int) :: n
    end function c_team_size

    function c_transfer(put, image, remote, buffer, size) result(status) &
        bind(C, name='prif_gaspi_transfer')
      import :: c_int, c_intptr_t, c_ptr, c_size_t
      integer(c_int), value :: put, image
      integer(c_intptr_t), value :: remote
      type(c_ptr), value :: buffer
      integer(c_size_t), value :: size
      integer(c_int) :: status
    end function c_transfer
  end interface

contains

  ! The PRIF STAT= value for a libcaf one.
  pure function prif_stat(caf_stat) result(stat)
    integer(c_int), intent(in) :: caf_stat
    integer(c_int) :: stat
    select case (caf_stat)
    case (caf_stat_stopped_image)
      stat = PRIF_STAT_STOPPED_IMAGE
    case (caf_stat_failed_image)
      stat = PRIF_STAT_FAILED_IMAGE
    case (caf_stat_unlocked_failed_image)
      stat = PRIF_STAT_UNLOCKED_FAILED_IMAGE
    case default
      stat = caf_stat
    end select
  end function prif_stat

  ! The message the runtime left in BUF, up to the first NUL.
  pure function message(buf) result(msg)
    character(kind=c_char), intent(in) :: buf(:)
    character(len=:), allocatable :: msg
    integer :: i, n
    n = size(buf)
    do i = 1, size(buf)
      if (buf(i) == c_null_char) then
        n = i - 1
        exit
      end if
    end do
    allocate (character(len=n) :: msg)
    do i = 1, n
      msg(i:i) = buf(i)
    end do
    msg = trim(msg)
  end function message

  ! Hand the outcome of a call that had STAT= on to the PRIF arguments.
  subroutine finish(caf_stat, buf, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: caf_stat
    character(kind=c_char), intent(in) :: buf(:)
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    if (present(stat)) stat = prif_stat(caf_stat)
    if (caf_stat == 0) return
    if (present(errmsg)) errmsg = message(buf)
    if (present(errmsg_alloc)) errmsg_alloc = message(buf)
  end subroutine finish

  ! The descriptor behind HANDLE.
  function desc(handle) result(d)
    type(prif_coarray_handle), intent(in) :: handle
    type(descriptor), pointer :: d
    call c_f_pointer(handle%info, d)
  end function desc

  ! Address of byte OFFSET of the coarray of HANDLE on initial-team
  ! IMAGE.
  function remote_address(handle, image, offset) result(addr)
    type(prif_coarray_handle), intent(in) :: handle
    integer(c_int), intent(in) :: image
    integer(c_size_t), intent(in) :: offset
    integer(c_intptr_t) :: addr
    type(descriptor), pointer :: d
    d => desc(handle)
    addr = c_heap_address(image, d%alloc%heap_offset) &
        + int(d%data_offset + offset, c_intptr_t)
  end function remote_address

  ! Report error S with message MSG through the PRIF arguments; without
  ! STAT=, stop with MSG.
  subroutine fail(s, msg, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: s
    character(len=*), intent(in) :: msg
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    if (.not. present(stat)) error stop msg
    stat = s
    if (present(errmsg)) errmsg = msg
    if (present(errmsg_alloc)) errmsg_alloc = msg
  end subroutine fail

  ! Report STATUS of a transfer (0, a libcaf STAT value or -1).
  subroutine transferred(status, what, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: status
    character(len=*), intent(in) :: what
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    character(len=:), allocatable :: msg
    integer(c_int) :: s
    if (status == 0) then
      if (present(stat)) stat = 0
      return
    end if
    s = prif_stat(status)
    select case (s)
    case (PRIF_STAT_FAILED_IMAGE)
      msg = what // ': image has failed'
    case (PRIF_STAT_STOPPED_IMAGE)
      msg = what // ': image has stopped'
    case default
      msg = what // ': address not allocated by prif'
      s = 1
    end select
    call fail(s, msg, stat, errmsg, errmsg_alloc)
  end subroutine transferred

  ! The caf_team_t of TEAM, or null (the current team) if absent.
  function core_of(team) result(core)
    type(prif_team_type), intent(in), optional :: team
    type(c_ptr) :: core
    core = c_null_ptr
    if (present(team)) then
      if (.not. associated(team%info)) error stop 'prif: undefined team'
      core = team%info%core
    end if
  end function core_of

  ! The caf_team_t of the initial team.
  function initial_core() result(core)
    type(c_ptr) :: core
    integer(c_int32_t), target :: level
    level = 0 ! CAF_INITIAL_TEAM
    core = caf_get_team(c_loc(level))
  end function initial_core

  ! IMAGE_STATUS (as a PRIF STAT value) of IMAGE of the team CORE.
  function status_in(image, core) result(status)
    integer(c_int), intent(in) :: image
    type(c_ptr), intent(in) :: core
    integer(c_int) :: status
    type(c_ptr), target :: t
    t = core
    if (c_associated(core)) then
      status = prif_stat(caf_image_status(image, c_loc(t)))
    else
      status = prif_stat(caf_image_status(image, c_null_ptr))
    end if
  end function status_in

  ! Run the final procedure of the allocation A, if any, on HANDLE.
  subroutine finalize_allocation(a, handle)
    ! Here, not in the submodule: gfortran 16.2 loses the BIND(C) of
    ! C_FUNPTR in the descendants of a submodule that imports it.
    use, intrinsic :: iso_c_binding, only: c_f_procpointer, c_null_funptr
    type(allocation), intent(in) :: a
    type(prif_coarray_handle), intent(in) :: handle
    procedure(prif_coarray_cleanup_interface), pointer :: fp
    if (a%final_proc == 0) return
    call c_f_procpointer(transfer(a%final_proc, c_null_funptr), fp)
    call fp(handle)
  end subroutine finalize_allocation

  ! Free the allocation A: its heap memory, its descriptor and A.
  subroutine release_allocation(a)
    type(allocation), pointer, intent(in) :: a
    type(allocation), pointer :: p
    ! A copy: A may be a component of the descriptor freed here.
    p => a
    call c_heap_free(p%heap_offset)
    call unlink_allocation(p)
    deallocate (p%owner)
    deallocate (p)
  end subroutine release_allocation

  subroutine link_allocation(a)
    type(allocation), pointer, intent(in) :: a
    a%next => live
    if (associated(live)) live%prev => a
    live => a
  end subroutine link_allocation

  subroutine unlink_allocation(a)
    type(allocation), pointer, intent(in) :: a
    if (associated(a%prev)) then
      a%prev%next => a%next
    else
      live => a%next
    end if
    if (associated(a%next)) a%next%prev => a%prev
  end subroutine unlink_allocation

  ! Flush the units that stop codes and program output go to.
  subroutine flush_units()
    flush (output_unit)
    flush (error_unit)
  end subroutine flush_units

  ! Run the stop callbacks, newest first.
  subroutine run_callbacks(is_error_stop, quiet, stop_code_int, &
      stop_code_char)
    logical(c_bool), intent(in) :: is_error_stop, quiet
    integer(c_int), intent(in), optional :: stop_code_int
    character(len=*), intent(in), optional :: stop_code_char
    type(callback_entry), pointer :: e
    e => callbacks
    do while (associated(e))
      call e%callback(is_error_stop, quiet, stop_code_int, stop_code_char)
      e => e%next
    end do
  end subroutine run_callbacks

end submodule prif_common_s
