! SPDX-License-Identifier: BSD-3-Clause
! Teams (F2023 11.7.9, 11.1.5, 11.7.8, 16.9): odd/even teams as in the
! standard's FORM TEAM note, NEW_INDEX=, image indices, NUM_IMAGES and
! THIS_IMAGE with TEAM/TEAM_NUMBER, GET_TEAM, TEAM_NUMBER, SYNC ALL,
! collectives and coarrays inside a team, coindexing with TEAM_NUMBER=,
! and nested teams.
program teams
  use iso_fortran_env, only: team_type, initial_team, parent_team, &
                             current_team
  implicit none
  type(team_type) :: odd_even, reversed, halves, t
  integer :: me, n, my_team, k, s
  integer :: x[*]
  integer, allocatable :: y(:)[:]
  me = this_image()
  n = num_images()
  x = me
  my_team = 2 - mod(me, 2)

  ! NOTE 1 of 11.7.9: odd images in team 1, even images in team 2.
  ! Without NEW_INDEX= the image indices in the new team are processor
  ! dependent (11.7.9), so give them explicitly.
  form team (my_team, odd_even, new_index=(me + 1) / 2)
  if (team_number() /= -1) error stop 2
  ! TEAM_NUMBER, NUM_IMAGES and THIS_IMAGE take a TEAM argument only for
  ! the current or an ancestor team (16.9.156, 16.9.207, 16.9.208), so
  ! odd_even is checked inside CHANGE TEAM (checks 5 to 7).

  change team (odd_even)
    if (team_number() /= my_team) error stop 5
    if (this_image() /= (me + 1) / 2) error stop 6
    if (num_images() /= (n + 2 - my_team) / 2) error stop 7
    ! gfortran 16.2 rejects the TEAM_NUMBER= keyword; pass it by position.
    if (num_images(-1) /= n) error stop 8
    t = get_team(initial_team)
    if (num_images(t) /= n) error stop 9
    t = get_team(parent_team)
    if (team_number(t) /= -1) error stop 10
    t = get_team(current_team)
    if (team_number(t) /= my_team) error stop 11
    ! Coindices are image indices of the current team: image k of
    ! team 1 is initial image 2k-1, of team 2 image 2k.
    sync all
    k = num_images()
    if (x[k] /= 2 * k - (2 - my_team)) error stop 12
    ! A coindexed reference to the sibling team.
    if (n >= 2) then
      if (x[1, team_number=3 - my_team] /= 3 - my_team) error stop 13
    end if
    ! Collectives over the team.
    s = 1
    call co_sum (s)
    if (s /= num_images()) error stop 14
    s = me
    call co_max (s, result_image=1)
    if (this_image() == 1 .and. mod(s, 2) /= mod(me, 2)) error stop 22
    ! A coarray allocated in the team, accessed by team image indices;
    ! END TEAM deallocates it.
    allocate (y(2)[*])
    y = this_image()
    sync all
    if (y(1)[num_images()] /= num_images()) error stop 15
    sync team (odd_even)
  end team
  if (allocated(y)) error stop 16
  if (this_image() /= me .or. num_images() /= n) error stop 17

  ! NEW_INDEX: reverse the order in one team containing every image.
  form team (1, reversed, new_index=n - me + 1)
  change team (reversed)
    if (this_image() /= n - me + 1) error stop 18
    sync all
    if (x[1] /= n) error stop 19
    ! Nested team: split the reversed team in halves.
    form team (merge(1, 2, this_image() <= (num_images() + 1) / 2), halves)
    change team (halves)
      t = get_team(parent_team)
      if (team_number(t) /= 1) error stop 20
      if (num_images(get_team(initial_team)) /= n) error stop 21
      sync all
    end team
  end team
  sync all
end program teams
