! SPDX-License-Identifier: BSD-3-Clause
! gfortran -fcoarray=lib prog.f90 -lcaf_shmem
! (ulimit -v 2000000; GFORTRAN_NUM_IMAGES=1 ./a.out)  -> SIGSEGV
! With GFORTRAN_SHARED_MEMORY_SIZE=256M it runs.
program p
  implicit none
  integer :: x[*]
  x = this_image()
  sync all
end program p
