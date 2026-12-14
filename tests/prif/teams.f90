! SPDX-License-Identifier: BSD-3-Clause
! FORM TEAM / CHANGE TEAM / END TEAM with a coarray from the initial
! team (compiled to PRIF by LFortran --coarray=true).
program p4
  use iso_fortran_env, only: team_type
  implicit none
  type(team_type) :: t
  integer :: a[*]
  integer :: me, n, half, x
  me = this_image()
  n = num_images()
  a = me
  sync all
  half = merge(1, 2, me <= (n + 1) / 2)
  form team (half, t)
  change team (t)
    x = this_image()
    if (num_images() /= merge((n + 1) / 2, n / 2, half == 1)) error stop 1
    sync all
  end team
  if (a[n] /= n) error stop 2
  sync all
  if (me == 1) print *, 'ok', n
end program
