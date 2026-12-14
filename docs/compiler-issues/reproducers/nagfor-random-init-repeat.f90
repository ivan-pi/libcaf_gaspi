! SPDX-License-Identifier: BSD-3-Clause
program p
  implicit none
  integer :: k
  integer, allocatable :: first(:), second(:)
  call random_seed (size=k)
  allocate (first(k), second(k))
  call random_init (.false., .false.)
  call random_seed (get=first)
  call random_init (.false., .false.)
  call random_seed (get=second)
  if (all(first == second)) error stop 1
end program p
