! SPDX-License-Identifier: BSD-3-Clause
! Run with NAGFORTRAN_NUM_IMAGES=1: nagfor stops with
! "GET_TEAM is not available in single image mode".
program p
  use iso_fortran_env, only: team_type
  implicit none
  type(team_type) :: t
  integer :: a[*], s
  a = 42
  t = get_team()
  sync all
  if (a[1, team=t, stat=s] /= 42 .or. s /= 0) error stop 1
end program p
