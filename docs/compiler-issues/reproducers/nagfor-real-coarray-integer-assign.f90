! SPDX-License-Identifier: BSD-3-Clause
! Run with 1 or more images.
program p
  implicit none
  real :: r(2,3)[*]
  integer :: k
  k = 1
  r = k                         ! only r(:,1) is set
  if (any (r /= 1.0)) error stop 1
  r = 2                         ! the same with a literal
  if (any (r /= 2.0)) error stop 2
end program p
