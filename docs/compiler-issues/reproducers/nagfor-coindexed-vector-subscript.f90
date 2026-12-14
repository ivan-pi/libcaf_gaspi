! SPDX-License-Identifier: BSD-3-Clause
! nagfor -coarray -c: Panic: evcoindexed with bad N_COINDEXED parent
program p
  implicit none
  integer :: a(12)[*], t(3), idx(3)
  a = this_image()
  idx = [5, 1, 9]
  sync all
  t = a(idx)[1]
end program p
