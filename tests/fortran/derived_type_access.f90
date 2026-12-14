! SPDX-License-Identifier: BSD-3-Clause
! Coindexed access to components, including allocatable components of a
! derived-type coarray, and character data.
program derived_type_access
  implicit none
  type :: payload
    integer :: id
    real :: x(3)
    integer, allocatable :: list(:)
  end type
  type(payload) :: p[*]
  character(len=8) :: name[*], got
  integer :: me, n, right, k
  me = this_image()
  n = num_images()
  right = merge(1, me + 1, me == n)
  p%id = me
  p%x = [1.0, 2.0, 3.0] * me
  allocate (p%list(me + 2))
  p%list = [(me * 10 + k, k = 1, me + 2)]
  write (name, '(a,i0)') 'image', me
  sync all
  if (p[right]%id /= right) error stop 1
  if (any(p[right]%x /= [1.0, 2.0, 3.0] * right)) error stop 2
  if (p[right]%x(2) /= 2.0 * right) error stop 3
  if (p[right]%list(2) /= right * 10 + 2) error stop 4
  if (any(p[right]%list(:) /= [(right * 10 + k, k = 1, right + 2)])) &
    error stop 5
  if (.not. allocated(p[right]%list)) error stop 6
  got = name[right]
  if (got /= 'image' // achar(48 + mod(right, 10)) .and. right < 10) &
    error stop 7
  ! name[right](1:5) as an rvalue hits a gfortran 16.2 bug ("size of
  ! variable caf_res is too large"), so compare a full copy instead.
  if (got(1:5) /= 'image') error stop 8
  sync all
  p[right]%list(1) = -me
  name[right](6:8) = 'xyz'
  sync all
  if (p%list(1) /= -merge(n, me - 1, me == 1)) error stop 9
  if (name(6:8) /= 'xyz') error stop 10
end program derived_type_access
