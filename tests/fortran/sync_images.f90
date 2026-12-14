! SPDX-License-Identifier: BSD-3-Clause
! SYNC IMAGES: pairwise ordering in a ring, with all images, with (*),
! repeated many times, and with STAT=.
program sync_images_test
  implicit none
  integer :: val[*], me, n, left, right, i, st
  me = this_image()
  n = num_images()
  left = merge(n, me - 1, me == 1)
  right = merge(1, me + 1, me == n)

  ! Pass a token around the ring: image k waits for k-1, then writes.
  val = 0
  sync all
  if (me > 1) sync images (me - 1)
  if (me > 1) then
    if (val /= me - 1) error stop 1
  end if
  if (me < n) then
    val[me + 1] = me
    sync images (me + 1)
  end if

  sync all

  ! Neighbour exchange, many rounds.  The image set must not contain
  ! duplicates.
  do i = 1, 200
    val[right] = i * 1000 + me
    call sync_neighbours ()
    if (val /= i * 1000 + left) error stop 2
    call sync_neighbours ()
  end do

  ! Image 1 against all others, both forms.
  if (me == 1) then
    sync images (*)
  else
    sync images (1)
  end if
  sync images (*, stat=st)
  if (st /= 0) error stop 3
  sync images (me)
contains
  subroutine sync_neighbours ()
    if (left /= right) then
      sync images ([left, right])
    else
      sync images (left)
    end if
  end subroutine sync_neighbours
end program sync_images_test
