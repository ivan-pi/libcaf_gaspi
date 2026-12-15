! SPDX-License-Identifier: BSD-3-Clause
! Run with 1 or more images.  Image 1 hits a run-time error (an input
! conversion error), which causes error termination: the run must end
! with a nonzero exit status.
program p
  implicit none
  integer :: k
  character(len=3) :: s = 'abc'
  if (this_image () == 1) read (s, '(i3)') k
  sync all
end program p
