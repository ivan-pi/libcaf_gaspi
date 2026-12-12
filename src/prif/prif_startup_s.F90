! Program start-up and termination, image queries and SYNC statements
! (PRIF 0.8, sections 5.2, 5.3 and 5.8).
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

! The procedures repeat their interfaces ("module subroutine"): gfortran
! 16.2 rejects a procedure-pointer dummy argument with an abstract
! interface in the "module procedure" form.

submodule (prif:prif_common_s) prif_startup_s
  implicit none

contains

  module subroutine prif_init(stat)
    integer(c_int), intent(out) :: stat
    if (initialized) then
      stat = PRIF_STAT_ALREADY_INIT
      return
    end if
    call caf_init(c_null_ptr, c_null_ptr)
    call prif_gaspi_start()
    initialized = .true.
    stat = 0
  end subroutine prif_init

  ! Normal termination: synchronise with the other images, run the stop
  ! callbacks, print the stop code, then wait until every image has
  ! initiated termination (or failed) and exit.
  module subroutine prif_stop(quiet, stop_code_int, stop_code_char)
    logical(c_bool), intent(in) :: quiet
    integer(c_int), intent(in), optional :: stop_code_int
    character(len=*), intent(in), optional :: stop_code_char
    integer(c_int), target :: s
    character(kind=c_char), target :: buf(msg_len)
    integer(c_int) :: code
    call flush_units()
    ! Images that already stopped or failed do not hold the others up.
    call caf_sync_all(c_loc(s), c_loc(buf), int(msg_len, c_size_t))
    call run_callbacks(.false._c_bool, quiet, stop_code_int, &
        stop_code_char)
    code = 0
    if (present(stop_code_char)) then
      if (.not. quiet) write (output_unit, '(a)') "STOP '" &
          // stop_code_char // "'"
    else if (present(stop_code_int)) then
      code = stop_code_int
      if (.not. quiet) write (output_unit, '(a, i0)') 'STOP ', code
    end if
    call flush_units()
    call caf_stop_numeric(code, .true._c_bool)
  end subroutine prif_stop

  ! Error termination of all images; only this image runs callbacks.
  module subroutine prif_error_stop(quiet, stop_code_int, stop_code_char)
    logical(c_bool), intent(in) :: quiet
    integer(c_int), intent(in), optional :: stop_code_int
    character(len=*), intent(in), optional :: stop_code_char
    integer(c_int) :: code
    call flush_units()
    call run_callbacks(.true._c_bool, quiet, stop_code_int, &
        stop_code_char)
    code = 1
    if (present(stop_code_char)) then
      if (.not. quiet) write (error_unit, '(a)') "ERROR STOP '" &
          // stop_code_char // "'"
    else if (present(stop_code_int)) then
      code = stop_code_int
      if (.not. quiet) write (error_unit, '(a, i0)') 'ERROR STOP ', code
    else
      if (.not. quiet) write (error_unit, '(a)') 'ERROR STOP'
    end if
    call flush_units()
    call caf_error_stop(code, .true._c_bool)
  end subroutine prif_error_stop

  module subroutine prif_register_stop_callback(callback)
    procedure(prif_stop_callback_interface), pointer, intent(in) :: callback
    type(callback_entry), pointer :: e
    allocate (e)
    e%callback => callback
    e%next => callbacks
    callbacks => e
  end subroutine prif_register_stop_callback

  module subroutine prif_fail_image()
    call flush_units()
    call caf_fail_image()
  end subroutine prif_fail_image

  module subroutine prif_num_images(num_images)
    integer(c_int), intent(out) :: num_images
    num_images = caf_num_images(c_null_ptr, c_null_ptr)
  end subroutine prif_num_images

  module subroutine prif_this_image_no_coarray(team, this_image)
    type(prif_team_type), intent(in), optional :: team
    integer(c_int), intent(out) :: this_image
    if (present(team)) then
      call unimplemented('prif_this_image_no_coarray with TEAM')
    end if
    this_image = caf_this_image(c_null_ptr)
  end subroutine prif_this_image_no_coarray

  module subroutine prif_image_status(image, team, image_status)
    integer(c_int), intent(in) :: image
    type(prif_team_type), intent(in), optional :: team
    integer(c_int), intent(out) :: image_status
    if (present(team)) call unimplemented('prif_image_status with TEAM')
    image_status = prif_stat(caf_image_status(image, c_null_ptr))
  end subroutine prif_image_status

  module subroutine prif_failed_images(team, failed_images)
    type(prif_team_type), intent(in), optional :: team
    integer(c_int), allocatable, intent(out) :: failed_images(:)
    if (present(team)) call unimplemented('prif_failed_images with TEAM')
    failed_images = images_with(PRIF_STAT_FAILED_IMAGE)
  end subroutine prif_failed_images

  module subroutine prif_stopped_images(team, stopped_images)
    type(prif_team_type), intent(in), optional :: team
    integer(c_int), allocatable, intent(out) :: stopped_images(:)
    if (present(team)) call unimplemented('prif_stopped_images with TEAM')
    stopped_images = images_with(PRIF_STAT_STOPPED_IMAGE)
  end subroutine prif_stopped_images

  ! The images of the current team whose status is STATUS, in order.
  function images_with(status) result(images)
    integer(c_int), intent(in) :: status
    integer(c_int), allocatable :: images(:)
    integer(c_int) :: i, n
    logical, allocatable :: mask(:)
    n = caf_num_images(c_null_ptr, c_null_ptr)
    allocate (mask(n))
    do i = 1, n
      mask(i) = prif_stat(caf_image_status(i, c_null_ptr)) == status
    end do
    images = pack([(i, i = 1, n)], mask)
  end function images_with

  module subroutine prif_sync_memory(stat, errmsg, errmsg_alloc)
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int), target :: s
    character(kind=c_char), target :: buf(msg_len)
    call caf_sync_memory(c_loc(s), c_loc(buf), int(msg_len, c_size_t))
    call finish(s, buf, stat, errmsg, errmsg_alloc)
  end subroutine prif_sync_memory

  module subroutine prif_sync_all(stat, errmsg, errmsg_alloc)
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int), target :: s
    character(kind=c_char), target :: buf(msg_len)
    if (present(stat)) then
      call caf_sync_all(c_loc(s), c_loc(buf), int(msg_len, c_size_t))
      call finish(s, buf, stat, errmsg, errmsg_alloc)
    else
      ! Without STAT=, an error terminates the program.
      call caf_sync_all(c_null_ptr, c_null_ptr, 0_c_size_t)
    end if
  end subroutine prif_sync_all

  module subroutine prif_sync_images(image_set, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in), optional :: image_set(:)
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    integer(c_int), target :: s
    character(kind=c_char), target :: buf(msg_len)
    integer(c_int), allocatable :: images(:)
    integer(c_int) :: count
    ! SYNC IMAGES (*) is a negative count.
    if (present(image_set)) then
      images = image_set
      count = size(images, kind=c_int)
    else
      allocate (images(1))
      images = 0
      count = -1
    end if
    if (present(stat)) then
      call caf_sync_images(count, images, c_loc(s), c_loc(buf), &
          int(msg_len, c_size_t))
      call finish(s, buf, stat, errmsg, errmsg_alloc)
    else
      call caf_sync_images(count, images, c_null_ptr, c_null_ptr, &
          0_c_size_t)
    end if
  end subroutine prif_sync_images

end submodule prif_startup_s
