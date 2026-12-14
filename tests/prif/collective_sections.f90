! SPDX-License-Identifier: BSD-3-Clause
! Collectives on noncontiguous arguments, through direct prif calls: the
! TYPE(*) argument reaches prif_cfi.c as a C descriptor whose byte
! strides become a gfortran descriptor (to_gfc).  Covers strided and
! negative-stride sections, rank 2, components of a derived type (byte
! strides that are not a multiple of the element size), characters,
! CO_BROADCAST and CO_REDUCE, and checks that the elements outside the
! section are left alone.
module sections_ops
  use, intrinsic :: iso_c_binding, only: c_int, c_ptr, c_size_t, &
      c_f_pointer
  implicit none
contains
  subroutine add_int(arg1, arg2_and_out, count, cdata) bind(C)
    type(c_ptr), intent(in), value :: arg1, arg2_and_out, cdata
    integer(c_size_t), intent(in), value :: count
    integer(c_int), pointer :: a(:), b(:)
    if (count == 0) return
    call c_f_pointer(arg1, a, [count])
    call c_f_pointer(arg2_and_out, b, [count])
    b = a + b
  end subroutine add_int
end module sections_ops

program collective_sections
  use, intrinsic :: iso_c_binding, only: c_bool, c_char, c_double, c_int, &
      c_int8_t, c_null_ptr
  use prif
  use sections_ops, only: add_int
  implicit none
  type :: pair
    real(c_double) :: x
    integer(c_int) :: k
    integer(c_int8_t) :: tag
    character(len=3, kind=c_char) :: name
  end type pair
  procedure(prif_operation_wrapper_interface), pointer :: op
  integer(c_int) :: me, n, st, i, j
  integer(c_int) :: a(20), r(20)
  real(c_double) :: b(6, 6), rb(6, 6)
  type(pair) :: p(10), q(10)
  character(len=3, kind=c_char) :: c(8)
  logical :: ok

  call prif_init(st)
  call prif_this_image_no_coarray(this_image=me)
  call prif_num_images(n)
  ok = .true.

  ! 1. Every third element, and a negative stride.
  a = [(100 * me + i, i = 1, 20)]
  r = a
  call prif_co_sum(a(1:20:3))
  call prif_co_sum(a(20:2:-6))
  do i = 1, 20
    if (mod(i - 1, 3) == 0) then
      r(i) = n * (n + 1) / 2 * 100 + n * i
    else if (i == 20 .or. i == 14 .or. i == 8 .or. i == 2) then
      r(i) = n * (n + 1) / 2 * 100 + n * i
    end if
  end do
  call check(all(a == r), 'integer sections')

  ! 2. Rank 2: rows 2:5, every second column.
  b = reshape([(real(me * 1000 + i, c_double), i = 1, 36)], [6, 6])
  rb = b
  call prif_co_max(b(2:5, 1:6:2))
  do j = 1, 6, 2
    do i = 2, 5
      rb(i, j) = real(n * 1000 + (j - 1) * 6 + i, c_double)
    end do
  end do
  call check(all(b == rb), 'rank-2 section')

  ! 3. A component of an array of a derived type: byte stride of the
  !    element type's size, not a multiple of the integer's size in
  !    general.
  do i = 1, 10
    p(i) = pair(real(i, c_double), me * 10 + i, int(me, c_int8_t), &
        achar(iachar('a') + me) // 'xy')
  end do
  q = p
  call prif_co_min(p(1:10:2)%k)
  call prif_co_sum(p(:)%tag)
  ! 3-byte elements 16 bytes apart: the byte stride is not a multiple of
  ! the element size.
  call prif_co_max_character(p(2:10:3)%name)
  do i = 1, 10
    if (mod(i, 2) == 1) q(i)%k = 10 + i
    q(i)%tag = int(n * (n + 1) / 2, c_int8_t)
    if (mod(i - 2, 3) == 0) q(i)%name = achar(iachar('a') + n) // 'xy'
  end do
  call check(all(p%k == q%k) .and. all(p%x == q%x) &
      .and. all(p%tag == q%tag) .and. all(p%name == q%name), &
      'derived-type components')

  ! 4. Characters, every second element.
  do i = 1, 8
    c(i) = achar(iachar('a') + me) // achar(iachar('a') + i) // 'z'
  end do
  call prif_co_max_character(c(1:8:2))
  ok = .true.
  do i = 1, 8
    if (mod(i, 2) == 1) then
      ok = ok .and. c(i) == achar(iachar('a') + n) // achar(iachar('a') + i) &
          // 'z'
    else
      ok = ok .and. c(i) == achar(iachar('a') + me) &
          // achar(iachar('a') + i) // 'z'
    end if
  end do
  call check(ok, 'character section')

  ! 5. CO_BROADCAST of a strided section of derived-type elements.
  do i = 1, 10
    p(i) = pair(real(me * i, c_double), me, int(i, c_int8_t), 'abc')
  end do
  q = p
  call prif_co_broadcast(p(1:10:4), n)
  do i = 1, 10, 4
    q(i) = pair(real(n * i, c_double), n, int(i, c_int8_t), 'abc')
  end do
  call check(all(p%x == q%x) .and. all(p%k == q%k) .and. all(p%tag == q%tag), &
      'co_broadcast of a section')

  ! 6. CO_REDUCE on a noncontiguous section.
  a = [(me * i, i = 1, 20)]
  r = a
  op => add_int
  call prif_co_reduce(a(2:20:5), op, c_null_ptr)
  do i = 2, 20, 5
    r(i) = n * (n + 1) / 2 * i
  end do
  call check(all(a == r), 'co_reduce of a section')

  call prif_sync_all()
  if (me == 1) print '(a, i0, a)', 'collective_sections: ok on ', n, &
      ' images'
  call prif_stop(.true._c_bool)

contains

  subroutine check(cond, what)
    logical, intent(in) :: cond
    character(len=*), intent(in) :: what
    if (.not. cond) then
      print '(a, i0, 2a)', 'image ', me, ': wrong result: ', what
      error stop 1
    end if
  end subroutine check

end program collective_sections
