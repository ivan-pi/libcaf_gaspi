! SPDX-License-Identifier: BSD-3-Clause
! ERROR STOP on the last image while the others wait in SYNC ALL:
! the whole run ends with the error stop code.
program error_stop_test
  implicit none
  if (this_image() == num_images()) error stop 7
  sync all
  print *, 'image ', this_image(), ' should not get here'
end program error_stop_test
