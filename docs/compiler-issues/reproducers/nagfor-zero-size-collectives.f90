! SPDX-License-Identifier: BSD-3-Clause
! Run with 2 or more images.
program p
  implicit none
  character(len=80) :: names(0)
  complex :: zs(0)
  call co_min (names)
  call co_sum (zs)
end program p
