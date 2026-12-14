! SPDX-License-Identifier: BSD-3-Clause
! Atomics, EVENT POST, LOCK and CRITICAL with a failed image, through
! direct prif calls.  The last image takes a lock on image 1 and enters
! CRITICAL, then fails.  The others then expect PRIF_STAT_FAILED_IMAGE
! from atomics and EVENT POST on the failed image, and take over the
! lock (PRIF_STAT_UNLOCKED_FAILED_IMAGE) and the CRITICAL construct
! (PRIF_STAT_FAILED_IMAGE), instead of aborting or waiting for ever.
program failed_image
  use, intrinsic :: iso_c_binding, only: c_bool, c_int, c_int64_t, c_ptr, &
      c_size_t
  use prif
  implicit none
  procedure(prif_coarray_cleanup_interface), pointer :: no_final => null()
  type(prif_coarray_handle) :: hlock, hcrit, hword
  type(c_ptr) :: plock, pcrit, pword
  integer(c_int) :: me, n, stat, init_stat, status, i
  integer(PRIF_ATOMIC_INT_KIND) :: old
  logical(c_bool) :: got

  call prif_init(init_stat)
  call prif_this_image_no_coarray(this_image=me)
  call prif_num_images(n)
  call alloc(hlock, plock)
  call alloc(hcrit, pcrit)
  call alloc(hword, pword)
  call prif_sync_all()

  if (n < 2) then
    print '(a)', 'failed_image: needs 2 or more images, skipped'
    call prif_stop(.true._c_bool)
  end if

  if (me == n) then
    call prif_lock(1, hlock, 0_c_size_t)
    call prif_critical(hcrit)
    call prif_fail_image()
  end if

  ! Wait until image N has failed.
  do i = 1, 1000000
    call prif_image_status(n, image_status=status)
    if (status == PRIF_STAT_FAILED_IMAGE) exit
  end do
  if (status /= PRIF_STAT_FAILED_IMAGE) error stop 1

  ! Atomics and EVENT POST on the failed image report it.
  call prif_atomic_add(n, hword, 0_c_size_t, 1_PRIF_ATOMIC_INT_KIND, &
      stat=stat)
  if (stat /= PRIF_STAT_FAILED_IMAGE) error stop 2
  call prif_atomic_fetch_or(n, hword, 0_c_size_t, 1_PRIF_ATOMIC_INT_KIND, &
      old, stat=stat)
  if (stat /= PRIF_STAT_FAILED_IMAGE) error stop 3
  call prif_atomic_cas_int(n, hword, 0_c_size_t, old, &
      0_PRIF_ATOMIC_INT_KIND, 1_PRIF_ATOMIC_INT_KIND, stat=stat)
  if (stat /= PRIF_STAT_FAILED_IMAGE) error stop 4
  call prif_event_post(n, hword, 0_c_size_t, stat=stat)
  if (stat /= PRIF_STAT_FAILED_IMAGE) error stop 5

  ! The lock held by the failed image: one image takes it over.
  if (me == 1) then
    call prif_lock(1, hlock, 0_c_size_t, acquired_lock=got, stat=stat)
    if (stat /= PRIF_STAT_UNLOCKED_FAILED_IMAGE .or. .not. got) error stop 6
    call prif_unlock(1, hlock, 0_c_size_t, stat=stat)
    if (stat /= 0) error stop 7
  end if

  ! CRITICAL after the failed image's turn: every image gets in.
  call prif_critical(hcrit, stat=stat)
  if (stat /= 0 .and. stat /= PRIF_STAT_FAILED_IMAGE) error stop 8
  call prif_end_critical(hcrit)

  call prif_sync_all(stat=stat)
  if (stat /= PRIF_STAT_FAILED_IMAGE) error stop 9
  if (me == 1) print '(a, i0, a)', 'failed_image: ok on ', n, ' images'
  call prif_stop(.true._c_bool)

contains

  subroutine alloc(h, p)
    type(prif_coarray_handle), intent(out) :: h
    type(c_ptr), intent(out) :: p
    integer(c_int64_t), parameter :: lco(1) = [1_c_int64_t]
    integer(c_int64_t) :: uco(0)
    call prif_allocate_coarray(lco, uco, 8_c_size_t, no_final, h, p)
  end subroutine alloc

end program failed_image
