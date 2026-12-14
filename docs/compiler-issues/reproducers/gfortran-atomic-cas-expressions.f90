! SPDX-License-Identifier: BSD-3-Clause
! Run with 2 images. Crashes at run time with gfortran 16.2
! (libcaf_shmem, libcaf_gaspi, OpenCoarrays). COMPARE and NEW are
! converted to ATOMIC_INT_KIND so the program is valid for every compiler.
program p
  use iso_fortran_env, only: atomic_int_kind
  implicit none
  integer(atomic_int_kind) :: a[*], old
  integer :: me, n
  me = this_image()
  n = num_images()
  a = 0
  sync all
  call atomic_cas (a[1], old, int(100 * n, atomic_int_kind), &
                   int(-me, atomic_int_kind))
  sync all
  if (this_image() == 1) print *, 'old =', old, ' a =', a
end program p
