! SPDX-License-Identifier: BSD-3-Clause
! Run with NAGFORTRAN_NUM_IMAGES=1.
program p
  use iso_fortran_env, only: team_type
  implicit none
  type(team_type) :: t
  form team (1, t)
  change team (t)
  end team
end program p
