! SPDX-License-Identifier: BSD-3-Clause
! gfortran -fcoarray=lib -c: "Cannot find keyword named 'team'" and
! "Cannot find keyword named 'team_number'" (F2023 16.9.107, 16.9.156).
program p
  use iso_fortran_env, only: team_type, initial_team
  implicit none
  type(team_type) :: t
  integer :: x[*]
  print *, num_images(team=get_team(initial_team))
  print *, image_index(x, [1], team=get_team(initial_team))
  form team (1, t)
  change team (t)
    print *, image_index(x, [1], team_number=-1)
  end team
end program p
