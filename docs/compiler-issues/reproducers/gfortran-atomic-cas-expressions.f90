! Crashes at run time with libcaf_shmem and libcaf_gaspi.
program p
  use iso_fortran_env, only: atomic_int_kind
  implicit none
  integer(atomic_int_kind) :: a[*], old
  integer :: me, n
  me = this_image()
  n = num_images()
  a = 0
  sync all
  call atomic_cas (a[1], old, 100 * n, -me)
end program p
