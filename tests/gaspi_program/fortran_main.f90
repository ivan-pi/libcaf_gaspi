! SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1
! A GASPI program in Fortran with a coarray part (coarray_part.f90):
! caf_gaspi_configure (libcaf_gaspi.h) must be callable from Fortran.
! Compiled without -fcoarray=lib, so that the program, not gfortran,
! starts the coarray runtime after GASPI.
program gaspi_program_fortran
  use, intrinsic :: iso_c_binding, only: c_int, c_long, c_ptr, c_null_ptr
  implicit none

  ! GASPI_BLOCK, the largest gaspi_timeout_t (unsigned long).
  integer(c_long), parameter :: gaspi_block = -1_c_long

  interface
    integer(c_int) function caf_gaspi_configure() bind(c)
      import :: c_int
    end function caf_gaspi_configure

    integer(c_int) function gaspi_proc_init(timeout) bind(c)
      import :: c_int, c_long
      integer(c_long), value :: timeout
    end function gaspi_proc_init

    integer(c_int) function gaspi_proc_term(timeout) bind(c)
      import :: c_int, c_long
      integer(c_long), value :: timeout
    end function gaspi_proc_term

    subroutine caf_init(argc, argv) bind(c, name='_gfortran_caf_init')
      import :: c_ptr
      type(c_ptr), value :: argc, argv
    end subroutine caf_init

    subroutine caf_finalize() bind(c, name='_gfortran_caf_finalize')
    end subroutine caf_finalize

    subroutine coarray_part(mode) bind(c)
      import :: c_int
      integer(c_int), value :: mode
    end subroutine coarray_part
  end interface

  if (caf_gaspi_configure() /= 0) error stop 'caf_gaspi_configure failed'
  if (gaspi_proc_init(gaspi_block) /= 0) error stop 'gaspi_proc_init failed'
  ! libcaf_gaspi does not use argc and argv.
  call caf_init(c_null_ptr, c_null_ptr)
  call coarray_part(0_c_int)
  call caf_finalize()
  if (gaspi_proc_term(gaspi_block) /= 0) error stop 'gaspi_proc_term failed'
  print '(a)', 'gaspi_program_fortran: ok'
end program gaspi_program_fortran
