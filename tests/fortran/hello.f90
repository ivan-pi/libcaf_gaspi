! SPDX-License-Identifier: BSD-3-Clause
! Every image reports itself; checks this_image/num_images and SYNC ALL.
program hello
  implicit none
  integer :: me, n
  me = this_image()
  n = num_images()
  if (me < 1 .or. me > n) error stop 1
  print '(a,i0,a,i0)', 'Hello from image ', me, ' of ', n
  sync all
end program hello
