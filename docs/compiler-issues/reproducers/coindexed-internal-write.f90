! SPDX-License-Identifier: BSD-3-Clause
! An internal WRITE to a coindexed character variable must change the
! variable on that image.  Run with 2 or more images.
program p
  implicit none
  character(len=8) :: s[*]
  integer :: other
  s = 'unset'
  sync all
  other = modulo(this_image(), num_images()) + 1
  write (s[other], '(a,i0)') 'from ', this_image()
  sync all
  if (num_images() > 1) then
    if (s(1:5) /= 'from ') error stop 1
  end if
end program p
