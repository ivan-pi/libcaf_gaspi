! SPDX-License-Identifier: BSD-3-Clause
! Coindexed transfers larger than the communication buffers (sent and
! returned in parts): 40 MiB arrays, whole and strided.
program large_transfer
  use iso_fortran_env, only: real64
  implicit none
  integer, parameter :: n = 5 * 1024 * 1024
  real(real64), allocatable :: a(:)[:], b(:)
  integer :: me, np, right, i
  me = this_image()
  np = num_images()
  right = merge(1, me + 1, me == np)
  allocate (a(n)[*], b(n))
  a = [(real(i, real64) + me, i = 1, n)]
  sync all
  b = a(:)[right]
  if (any(b /= [(real(i, real64) + right, i = 1, n)])) error stop 1
  sync all
  a(:)[right] = -b
  sync all
  if (any(a /= -[(real(i, real64) + me, i = 1, n)])) error stop 2
  b(1:n/2) = a(1:n:2)[right]
  if (any(b(1:n/2) /= -[(real(i, real64) + right, i = 1, n, 2)])) error stop 3
  ! RIGHT may not stop before this image has read from it.
  sync all
end program large_transfer
