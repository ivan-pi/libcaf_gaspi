! SPDX-License-Identifier: BSD-3-Clause
! Original code: a minimal program written to show the bug found by
! prk_stencil_pointer.f90 (itself a rewrite of PRK SHMEM/Stencil/stencil.c, BSD-3-Clause);
! no code was copied from the upstream test.
! A coindexed write through a pointer component of a derived-type coarray.
! Expected: image 1 prints "PASS"; b holds 2.5 and a is unchanged.
program ptrcomp
  implicit none
  type :: buf
    real, pointer :: p(:) => null(), q(:) => null()
  end type buf
  type(buf), allocatable :: x[:]
  real, allocatable, target :: a(:), b(:)
  allocate (x[*])
  allocate (a(4), b(4), source=0.0)
  x%p => a
  x%q => b
  sync all
  if (this_image () == num_images ()) x[1]%q(:) = 2.5
  sync all
  if (this_image () == 1) then
    print '(a,8f5.1)', 'a, b =', a, b
    if (any (a /= 0.0) .or. any (b /= 2.5)) then
      print '(a)', 'FAIL'
      error stop 1
    end if
    print '(a)', 'PASS'
  end if
end program ptrcomp
