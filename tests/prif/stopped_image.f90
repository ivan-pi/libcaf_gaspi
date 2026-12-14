! SPDX-License-Identifier: BSD-3-Clause
! prif_get and prif_put on an image that has stopped succeed, with STAT
! zero: its data remain available until all images have terminated
! (F2023 5.3.7, NOTE 2).  The last image stops; the others read its
! value, write their own element there and read it back.
program stopped_image
  use, intrinsic :: iso_c_binding, only: c_bool, c_f_pointer, c_int, &
      c_int64_t, c_loc, c_ptr, c_size_t
  use prif
  implicit none
  procedure(prif_coarray_cleanup_interface), pointer :: no_final => null()
  integer(c_int64_t), parameter :: lco(1) = [1_c_int64_t]
  integer(c_int64_t) :: uco(0)
  type(prif_coarray_handle) :: h
  type(c_ptr) :: p
  integer(c_int), pointer :: a(:)
  integer(c_int), target :: x
  integer(c_int) :: me, n, st, init_stat, status, k
  integer(c_size_t) :: off

  call prif_init(init_stat)
  call prif_this_image_no_coarray(this_image=me)
  call prif_num_images(n)
  call prif_allocate_coarray(lco, uco, int(4 * (n + 1), c_size_t), &
      no_final, h, p)
  call c_f_pointer(p, a, [n + 1])
  a = 0
  a(n + 1) = me
  call prif_sync_all()
  if (n < 2) call prif_stop(.true._c_bool)
  if (me == n) call prif_stop(.true._c_bool)

  ! prif_stop synchronises with the images still executing first, so
  ! let image N through, then wait until it has stopped.
  call prif_sync_all()
  do
    call prif_image_status(n, image_status=status)
    if (status == PRIF_STAT_STOPPED_IMAGE) exit
  end do

  st = -1
  call prif_get(n, h, int(4 * n, c_size_t), c_loc(x), 4_c_size_t, stat=st)
  if (st /= 0 .or. x /= n) then
    print *, 'image', me, 'get stat', st, 'value', x
    error stop 1
  end if
  off = int(4 * (me - 1), c_size_t)
  x = 10 * me
  call prif_put(n, h, off, c_loc(x), 4_c_size_t, stat=st)
  if (st /= 0) error stop 2
  x = 0
  call prif_get(n, h, off, c_loc(x), 4_c_size_t)
  if (x /= 10 * me) error stop 3

  call prif_sync_images([(k, k = 1, n - 1)])
  if (me == 1) print '(a, i0, a)', 'stopped_image: ok on ', n, ' images'
  call prif_stop(.true._c_bool)
end program stopped_image
