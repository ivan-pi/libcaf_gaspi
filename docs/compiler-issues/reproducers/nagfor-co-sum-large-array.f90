! SPDX-License-Identifier: BSD-3-Clause
! Run with 2 or more images.
program p
  use iso_fortran_env, only: real64
  implicit none
  real(real64) :: big(100000)
  integer :: n
  n = num_images()
  big = real(this_image(), real64)
  call co_sum (big)
  if (any(big /= real(n * (n + 1) / 2, real64))) error stop 1
end program p
