! SPDX-License-Identifier: BSD-3-Clause
! CO_SUM, CO_MIN, CO_MAX, CO_BROADCAST and CO_REDUCE on integer and
! real scalars and arrays, strided sections, RESULT_IMAGE= and STAT=.
! The reduction operations live in a module: internal procedures passed
! as arguments need trampolines on an executable stack, which sanitizer
! builds do not provide.
module collectives_ops
  use iso_fortran_env, only: int64, real64
  implicit none
contains
  pure function mult (a, b)
    integer, intent(in) :: a, b
    integer :: mult
    mult = a * b
  end function mult
  pure function maxd (a, b)
    real(real64), intent(in) :: a, b
    real(real64) :: maxd
    maxd = max(a, b)
  end function maxd
end module collectives_ops

program collectives
  use collectives_ops
  implicit none
  integer :: me, n, i, k, st, ia(5), ib(7), mref(4, 3)
  integer(int64) :: i8
  real :: r(3)
  real(real64) :: d, big(100000)
  integer :: m(4, 3)
  me = this_image()
  n = num_images()

  i = me
  call co_sum (i)
  if (i /= n * (n + 1) / 2) error stop 1
  i8 = int(me, int64) * 1000000000_int64
  call co_max (i8)
  if (i8 /= int(n, int64) * 1000000000_int64) error stop 2
  ia = [(me * k, k = 1, 5)]
  call co_min (ia)
  if (any(ia /= [(k, k = 1, 5)])) error stop 3

  r = [1.0, -real(me), real(me)]
  call co_sum (r, result_image=1, stat=st)
  if (st /= 0) error stop 4
  if (me == 1) then
    if (r(1) /= real(n) .or. r(2) /= -real(n * (n + 1) / 2)) error stop 5
  end if

  d = 0.5d0 * me
  call co_max (d)
  if (d /= 0.5d0 * n) error stop 6

  ! Large array (more than one chunk) and a strided section.
  big = real(me, real64)
  call co_sum (big)
  if (any(big /= real(n * (n + 1) / 2, real64))) error stop 8
  ib = me
  call co_sum (ib(1:7:3))
  if (any(ib(1:7:3) /= n * (n + 1) / 2) .or. ib(2) /= me) error stop 9
  m = reshape([(me * k, k = 1, 12)], [4, 3])
  call co_max (m(2:3, :))
  mref = n * reshape([(k, k = 1, 12)], [4, 3])
  if (any(m(2:3, :) /= mref(2:3, :))) error stop 10


  ! Broadcast from the last image.
  ia = me
  call co_broadcast (ia, source_image=n)
  if (any(ia /= n)) error stop 12

  ! User-defined reduction.
  i = me
  call co_reduce (i, mult)
  if (i /= product([(k, k = 1, n)])) error stop 13
  d = real(me, real64)
  call co_reduce (d, maxd, result_image=n)
  if (me == n .and. d /= real(n, real64)) error stop 14
end program collectives
