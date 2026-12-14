! SPDX-License-Identifier: BSD-3-Clause
! RANDOM_INIT: seeds are the same or different on the images as
! IMAGE_DISTINCT requires, and REPEATABLE gives the same sequence again.
program random_init_test
  implicit none
  integer :: n, me, k
  integer, allocatable :: seed(:), first(:), mine(:)
  real :: x, y
  me = this_image()
  n = num_images()
  call random_seed (size=k)
  allocate (seed(k), first(k), mine(k))

  call check (.true., .true., 1)
  call check (.true., .false., 2)
  call check (.false., .true., 3)
  call check (.false., .false., 4)

  call random_init (.true., .true.)
  call random_number (x)
  call random_init (.true., .true.)
  call random_number (y)
  if (x /= y) error stop 5

  ! Not repeatable: a second call gives a new seed.
  call random_init (.false., .false.)
  call random_seed (get=first)
  call random_init (.false., .false.)
  call random_seed (get=mine)
  if (all(first == mine)) error stop 6
contains
  subroutine check (repeatable, distinct, code)
    logical, intent(in) :: repeatable, distinct
    integer, intent(in) :: code
    integer :: same
    call random_init (repeatable, distinct)
    call random_seed (get=mine)
    first = mine
    call co_broadcast (first, 1)
    same = 0
    if (me /= 1 .and. all(mine == first)) same = 1
    call co_sum (same)
    if (distinct .and. same /= 0) error stop code
    if (.not. distinct .and. same /= n - 1) error stop code
  end subroutine check
end program random_init_test
