! SPDX-License-Identifier: BSD-3-Clause
! Original code: a minimal program written to show the bug found by
! teams_advanced.f90 (itself a rewrite of pmodels/oshmpi tests/team.c, BSD-3-Clause);
! no code was copied from the upstream test.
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
