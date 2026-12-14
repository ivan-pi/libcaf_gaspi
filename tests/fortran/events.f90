! SPDX-License-Identifier: BSD-3-Clause
! EVENT POST / EVENT WAIT / EVENT_QUERY: every image posts to image 1,
! which waits for all posts; UNTIL_COUNT=; counts seen by EVENT_QUERY.
program events
  use iso_fortran_env, only: event_type
  implicit none
  type(event_type) :: ev[*], done[*]
  integer :: me, n, cnt, i, payload[*]
  me = this_image()
  n = num_images()
  payload = 0
  ! Nobody may write payload[1] before image 1 has initialised it.
  sync all

  if (me /= 1) then
    payload[1] = 1   ! benign race: every image writes the same value
    event post (ev[1])
  else
    if (n > 1) event wait (ev, until_count=n - 1)
    call event_query (ev, cnt)
    if (cnt /= 0) error stop 1
    if (n > 1 .and. payload /= 1) error stop 2
  end if

  ! Several posts to one's own event, then query and wait one by one.
  do i = 1, 5
    event post (done)
  end do
  call event_query (done, cnt)
  if (cnt /= 5) error stop 3
  do i = 1, 5
    event wait (done)
  end do
  call event_query (done, cnt)
  if (cnt /= 0) error stop 4

  ! Ping-pong between image 1 and the last image.
  if (n > 1) then
    do i = 1, 100
      if (me == 1) then
        event post (ev[n])
        event wait (ev)
      else if (me == n) then
        event wait (ev)
        event post (ev[1])
      end if
    end do
  end if
end program events
