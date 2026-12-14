! SPDX-License-Identifier: BSD-3-Clause
! Run with 2 or more images.  Image 1 executes STOP, the others reach
! END PROGRAM; both are normal termination and the run must end.
program p
  implicit none
  if (this_image () == 1) stop
end program p
