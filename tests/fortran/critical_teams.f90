! CRITICAL excludes the images of all teams (F2023 11.1.6): images in
! sibling teams must not execute the block at the same time.  Each
! image increments a counter on image 1 of the initial team inside the
! block, with a pause between read and write; an overlap loses updates.
program critical_teams
  use iso_fortran_env, only: team_type
  implicit none
  integer, parameter :: rounds = 10
  type(team_type) :: t
  integer :: total[*]
  integer :: i, v
  total = 0
  form team (2 - mod(this_image(), 2), t)
  sync all
  change team (t)
    do i = 1, rounds
      critical
        v = total[1, team_number=-1]
        call execute_command_line ('sleep 0.01')
        total[1, team_number=-1] = v + 1
      end critical
    end do
  end team
  sync all
  if (this_image() == 1 .and. total /= rounds * num_images()) error stop 1
end program critical_teams
