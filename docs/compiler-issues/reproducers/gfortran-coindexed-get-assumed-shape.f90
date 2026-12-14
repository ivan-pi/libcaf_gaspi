! SPDX-License-Identifier: BSD-3-Clause
program pr
  implicit none
  real, allocatable :: x(:)[:]
  allocate (x(4)[*])
  x = this_image ()
  sync all
  if (this_image () == 1) call get (x, num_images ())
  sync all
contains
  subroutine get (a, img)
    real :: a(:)[*]
    integer :: img
    real :: b(4)
    b = a(:)[img]
    print *, b
  end subroutine get
end program pr
