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
  use, intrinsic :: iso_c_binding, only: c_loc, c_null_char
  use, intrinsic :: iso_fortran_env, only: error_unit, output_unit
  implicit none

  ! Size of the buffer the runtime writes error messages into.
  integer, parameter :: msg_len = 128

  ! STAT= values of libcaf.h (enum caf_stat_codes).
  integer(c_int), parameter :: caf_stat_locked = 1
  integer(c_int), parameter :: caf_stat_locked_other_image = 2
  integer(c_int), parameter :: caf_stat_stopped_image = 6000
  integer(c_int), parameter :: caf_stat_failed_image = 6001
  integer(c_int), parameter :: caf_stat_unlocked_failed_image = 6002

  ! prif_init has run on this image.
  logical :: initialized = .false.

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
  end interface

contains

  ! Stop with an error for a procedure that is not implemented yet.
  subroutine unimplemented(name)
    character(len=*), intent(in) :: name
    error stop 'libcaf_gaspi: ' // name // ' is not implemented yet'
  end subroutine unimplemented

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
