! cafgbs: coarray counterparts of the GPI-2 micro-benchmarks.
! SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1
!
! Written independently for libcaf_gaspi; no code is taken from the
! GPI-2 Benchmarks.  It measures the same operations as their
! gbs_write_lat, gbs_read_lat, gbs_atomic_fadd, gbs_barrier and
! gbs_allreduce, so that the two can be compared:
!   GPI-2 Benchmarks, N. J. Bartelheimer and S. M. Neuwirth,
!   https://github.com/NeuwirthLab/gpi-2-benchmarks
! 2 images, image 1 drives, median of ITERS after WARMUP iterations.
program cafgbs
  use, intrinsic :: iso_fortran_env, only: int8, int64, atomic_int_kind
  implicit none
  integer, parameter :: iters = 200, warmup = 20, maxsize = 524288
  integer(int8), allocatable :: buf(:)[:]
  integer(int8) :: loc(maxsize)
  integer(atomic_int_kind) :: counter[*]
  integer(atomic_int_kind) :: old
  double precision :: t(iters), v
  integer :: i, size
  double precision :: t0
  allocate (buf(maxsize)[*])
  buf = 0; loc = 1; counter = 0
  sync all
  if (this_image () == 1) then
    print '(a)', 'test           bytes   median_us'
    size = 1
    do while (size <= maxsize)
      do i = 1, iters + warmup
        call tic (); buf(1:size)[2] = loc(1:size); call toc (i)
      end do
      print '(a,i10,f12.3)', 'put       ', size, median ()
      size = size * 2
    end do
    size = 1
    do while (size <= maxsize)
      do i = 1, iters + warmup
        call tic (); loc(1:size) = buf(1:size)[2]; call toc (i)
      end do
      print '(a,i10,f12.3)', 'get       ', size, median ()
      size = size * 2
    end do
    do i = 1, iters + warmup
      call tic (); call atomic_fetch_add (counter[2], 1, old); call toc (i)
    end do
    print '(a,i10,f12.3)', 'fetch_add ', 8, median ()
  end if
  sync all
  do i = 1, iters + warmup
    call tic (); sync all; call toc (i)
  end do
  if (this_image () == 1) print '(a,i10,f12.3)', 'sync all  ', 0, median ()
  do i = 1, iters + warmup
    v = this_image ()
    call tic (); call co_sum (v); call toc (i)
  end do
  if (this_image () == 1) print '(a,i10,f12.3)', 'co_sum    ', 8, median ()
contains
  subroutine tic ()
    integer(int64) :: c, r
    call system_clock (c, r)
    t0 = dble (c) / dble (r)
  end subroutine tic
  subroutine toc (i)
    integer, intent(in) :: i
    integer(int64) :: c, r
    call system_clock (c, r)
    if (i > warmup) t(i - warmup) = 1d6 * (dble (c) / dble (r) - t0)
  end subroutine toc
  double precision function median ()
    double precision :: s(iters), x
    integer :: a, b
    s = t
    do a = 2, iters
      x = s(a); b = a - 1
      do while (b >= 1)
        if (s(b) <= x) exit
        s(b + 1) = s(b); b = b - 1
      end do
      s(b + 1) = x
    end do
    median = 0.5d0 * (s(iters / 2) + s(iters / 2 + 1))
  end function median
end program cafgbs
