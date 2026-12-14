! SPDX-License-Identifier: BSD-3-Clause
! Run with 2 or more images.
program p
  implicit none
  character(len=6) :: s
  write (s, '(a,i2.2)') 'name', this_image()
  call co_max (s)
  if (s /= 'name' // achar(48 + num_images() / 10) &
      // achar(48 + mod(num_images(), 10))) error stop 1
end program p
