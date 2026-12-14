! SPDX-License-Identifier: BSD-3-Clause
! An image that dies without warning (kill -9): the others detect it
! while waiting in SYNC ALL and report STAT_FAILED_IMAGE.
program killed_image
  use iso_fortran_env, only: stat_failed_image
  use iso_c_binding, only: c_int
  implicit none
  interface
    integer(c_int) function getpid () bind(c)
      import :: c_int
    end function
  end interface
  integer :: me, n, st
  character(len=40) :: cmd
  me = this_image()
  n = num_images()
  if (n < 3) stop
  sync all
  if (me == n) then
    write (cmd, '(a,i0)') 'kill -9 ', getpid()
    call execute_command_line (cmd)
  end if
  sync all (stat=st)
  if (st /= stat_failed_image) error stop 1
  if (image_status(n) /= stat_failed_image) error stop 2
end program killed_image
