! SPDX-License-Identifier: BSD-3-Clause
! ERROR STOP with a code from 128 on, which looks like a signal in an
! exit status, still ends the images waiting for it.
program error_stop_high
  use iso_fortran_env, only: event_type
  implicit none
  type(event_type) :: ev[*]
  sync all
  if (this_image() == num_images()) error stop 200
  event wait (ev)
end program error_stop_high
