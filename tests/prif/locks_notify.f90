! SPDX-License-Identifier: BSD-3-Clause
! LOCK / UNLOCK, CRITICAL and put with NOTIFY through direct prif calls
! (no compiler lowers these to PRIF yet).  Every image increments a
! counter on image 1 under a lock and under CRITICAL, then sends its
! image index to its right neighbour with a notified put.
program locks_notify
  use, intrinsic :: iso_c_binding, only: c_bool, c_f_pointer, c_int, &
      c_int64_t, c_loc, c_null_funptr, c_ptr, c_size_t
  use prif
  implicit none
  procedure(prif_coarray_cleanup_interface), pointer :: no_final => null()
  type(prif_coarray_handle) :: hlock, hcrit, hcount, hval, hnote
  type(c_ptr) :: plock, pcrit, pcount, pval, pnote
  integer(c_int), pointer :: count, val
  integer(c_int), target :: x
  integer(c_int) :: me, n, stat, init_stat, i
  logical(c_bool) :: got

  call prif_init(init_stat)
  call prif_this_image_no_coarray(this_image=me)
  call prif_num_images(n)

  call alloc(int(storage_size(0_c_int64_t) / 8, c_size_t), hlock, plock)
  call alloc(int(storage_size(0_c_int64_t) / 8, c_size_t), hcrit, pcrit)
  call alloc(4_c_size_t, hcount, pcount)
  call alloc(4_c_size_t, hval, pval)
  call alloc(8_c_size_t, hnote, pnote)
  call c_f_pointer(pcount, count)
  call c_f_pointer(pval, val)
  count = 0
  val = 0
  call prif_sync_all()

  ! Counter under LOCK.
  do i = 1, 10
    call prif_lock(1, hlock, 0_c_size_t)
    call prif_get(1, hcount, 0_c_size_t, c_loc(x), 4_c_size_t)
    x = x + 1
    call prif_put(1, hcount, 0_c_size_t, c_loc(x), 4_c_size_t)
    call prif_unlock(1, hlock, 0_c_size_t)
  end do
  ! Counter under CRITICAL; a different lock, so not while others are
  ! still in the loop above.
  call prif_sync_all()
  do i = 1, 10
    call prif_critical(hcrit)
    call prif_get(1, hcount, 0_c_size_t, c_loc(x), 4_c_size_t)
    x = x + 1
    call prif_put(1, hcount, 0_c_size_t, c_loc(x), 4_c_size_t)
    call prif_end_critical(hcrit)
  end do
  call prif_sync_all()
  if (me == 1 .and. count /= 20 * n) then
    print *, 'counter', count, 'expected', 20 * n
    error stop 1
  end if

  ! STAT= of LOCK and UNLOCK.
  if (me == 1) then
    call prif_unlock(1, hlock, 0_c_size_t, stat=stat)
    if (stat /= PRIF_STAT_UNLOCKED) error stop 2
    call prif_lock(1, hlock, 0_c_size_t, stat=stat)
    if (stat /= 0) error stop 3
    call prif_lock(1, hlock, 0_c_size_t, stat=stat)
    if (stat /= PRIF_STAT_LOCKED) error stop 4
  end if
  call prif_sync_all()
  if (me == n .and. n > 1) then
    call prif_lock(1, hlock, 0_c_size_t, acquired_lock=got)
    if (got) error stop 5
    call prif_unlock(1, hlock, 0_c_size_t, stat=stat)
    if (stat /= PRIF_STAT_LOCKED_OTHER_IMAGE) error stop 6
  end if
  call prif_sync_all()
  if (me == 1) call prif_unlock(1, hlock, 0_c_size_t)

  ! Put with NOTIFY to the right neighbour, NOTIFY WAIT for the left.
  x = me
  call prif_put_with_notify(modulo(me, n) + 1, hval, 0_c_size_t, &
      c_loc(x), 4_c_size_t, hnote, 0_c_size_t)
  call prif_notify_wait(pnote)
  if (val /= modulo(me - 2, n) + 1) then
    print *, 'image', me, 'got', val
    error stop 7
  end if

  call prif_sync_all()
  if (me == 1) print '(a, i0, a)', 'locks_notify: ok on ', n, ' images'
  call prif_stop(.true._c_bool)

contains

  subroutine alloc(bytes, h, p)
    integer(c_size_t), intent(in) :: bytes
    type(prif_coarray_handle), intent(out) :: h
    type(c_ptr), intent(out) :: p
    integer(c_int64_t), parameter :: lco(1) = [1_c_int64_t]
    integer(c_int64_t) :: uco(0)
    call prif_allocate_coarray(lco, uco, bytes, no_final, h, p)
  end subroutine alloc

end program locks_notify
