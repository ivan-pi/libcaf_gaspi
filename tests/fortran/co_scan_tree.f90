! SPDX-License-Identifier: MIT
! Copyright (c) 2022 Neil N. Carlson (algorithm and SYNC IMAGES pattern)
! Adapted from co_sum_scan in https://github.com/nncarlson/coarray-collectives
! (commit c2d40a5); MIT licence text in LICENSE.coarray-collectives.
!
! Prefix scan over the images with Carlson's work-efficient tree: an up
! sweep, one read of the finished prefix of image me-m, and a down sweep
! that only releases waiting images.  The operation is a segmented-sum
! carry, which is associative but not commutative, so a read from the
! wrong image or at the wrong time gives a wrong result.  Checks the
! inclusive and exclusive scans against a serial fold for several
! segment patterns, reusing the scratch coarray between calls.
program co_scan_tree
  implicit none
  type :: carry
    integer :: sum = 0
    logical :: started = .false.
  end type carry
  type(carry), allocatable :: buf[:]
  type(carry) :: incl, excl, ref
  integer :: me, np, icase, rep, j

  me = this_image()
  np = num_images()
  allocate(buf[*])
  do icase = 1, 6
    do rep = 1, 3
      call tree_scan(input(me, icase, rep), incl, excl)
      ref = carry()
      do j = 1, me - 1
        ref = combine(ref, input(j, icase, rep))
      end do
      if (.not. same(excl, ref)) error stop 1
      if (.not. same(incl, combine(ref, input(me, icase, rep)))) error stop 2
    end do
  end do

contains

  subroutine tree_scan(x, incl, excl)
    type(carry), intent(in) :: x
    type(carry), intent(out) :: incl, excl
    integer :: m
    buf = x
    m = 1
    do while (2*m <= np)                  ! up sweep
      if (modulo(me, 2*m) == 0) then
        sync images (me - m)
        buf = combine(buf[me - m], buf)
      else
        if (me + m <= np) sync images (me + m)
        exit
      end if
      m = 2*m
    end do
    if (me > m) then                      ! finished prefix of image me-m
      sync images (me - m)
      buf = combine(buf[me - m], buf)
    end if
    do while (m > 1)                      ! down sweep: release waiters
      m = m/2
      if (me + m <= np) sync images (me + m)
    end do
    incl = buf
    ! Exclusive scan: the inclusive result of image me-1.
    if (me < np) sync images (me + 1)
    excl = carry()
    if (me > 1) then
      sync images (me - 1)
      excl = buf[me - 1]
    end if
    sync all                              ! reads done before buf is reused
  end subroutine tree_scan

  ! Run x followed by run y: a segment start in y discards x.
  pure function combine(x, y) result(r)
    type(carry), intent(in) :: x, y
    type(carry) :: r
    r = y
    if (.not. y%started) r = carry(x%sum + y%sum, x%started)
  end function combine

  pure logical function same(a, b)
    type(carry), intent(in) :: a, b
    same = a%sum == b%sum .and. (a%started .eqv. b%started)
  end function same

  pure function input(j, icase, rep) result(c)
    integer, intent(in) :: j, icase, rep
    type(carry) :: c
    select case (icase)
    case (1); c%started = .false.         ! no segment start
    case (2); c%started = j == 1          ! first image only
    case (3); c%started = j == np         ! last image only
    case (4); c%started = .true.          ! every image
    case (5); c%started = modulo(j, 3) == 0
    case (6); c%started = j == 2
    end select
    c%sum = j + 100*rep
  end function input
end program co_scan_tree
