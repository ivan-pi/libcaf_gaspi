! SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1
! The caf_gaspi_info module (docs/plan.md, M9): the substrate line;
! symmetric heap size, bytes in use and peak usage around
! ALLOCATE/DEALLOCATE and END TEAM; host names and node-local images, in
! the initial team and inside CHANGE TEAM.  All images run on one host
! here (cafrun).
program introspection
  use caf_gaspi_info
  use iso_fortran_env, only: int64, team_type
  implicit none
  type(team_type) :: odd_even
  character(:), allocatable :: host, s
  character(len=256) :: host_of[*]
  integer, allocatable :: node(:)
  integer :: me, n, i, m, p
  integer(int64) :: heap0, used0, used1, used2, top, k
  real(8), allocatable :: a(:)[:], b(:)[:]

  me = this_image()
  n = num_images()

  ! "libcaf_gaspi X.Y.Z, GASPI 17.1 via GPI-2 1.Y.Z (network)".
  s = caf_substrate()
  if (index(s, 'libcaf_gaspi ') /= 1) error stop 1
  p = index(s, ', GASPI 17.1 via GPI-2 1.')
  if (p < 15) error stop 2
  if (verify(s(14:p - 1), '0123456789.') /= 0) error stop 3
  if (all([index(s, '(TCP)'), index(s, '(InfiniBand)'), index(s, '(RoCE)'), &
           index(s, '(libfabric)')] == 0)) error stop 4
  if (s(len(s):) /= ')') error stop 5

  ! Memory.  host_of is in the heap already.
  call caf_heap_usage(size=heap0, in_use=used0, peak=top)
  if (heap0 <= 0) error stop 20
  if (used0 < 256 .or. used0 > heap0) error stop 21
  if (top < used0) error stop 22
  allocate (a(100000)[*])
  used1 = in_use()
  if (used1 < used0 + 800000) error stop 23
  if (peak() < used1) error stop 24
  allocate (b(10)[*])
  used2 = in_use()
  if (used2 <= used1) error stop 25
  deallocate (a)
  if (in_use() /= used2 - (used1 - used0)) error stop 26
  deallocate (b)
  if (in_use() /= used0) error stop 27
  top = peak()
  if (top < used2 .or. top > heap0) error stop 28
  ! Allocation is collective: the same numbers on every image.
  k = used2
  call co_max (k)
  if (k /= used2) error stop 29
  k = top
  call co_min (k)
  if (k /= top) error stop 30
  call caf_heap_usage(size=k)
  if (k /= heap0) error stop 31

  ! Topology.
  host = caf_host_name()
  if (len(host) == 0) error stop 40
  if (caf_host_name(me) /= host) error stop 41
  host_of = host
  sync all
  do i = 1, n
    if (caf_host_name(i) /= trim(host_of[i])) error stop 42
    if (caf_host_name(i) /= host) error stop 43
  end do
  node = caf_node_images()
  if (size(node) /= n) error stop 44
  if (any(node /= [(i, i = 1, n)])) error stop 45

  ! Team-relative indices: odd images in team 1, even ones in team 2.
  form team (2 - mod(me, 2), odd_even)
  change team (odd_even)
    m = num_images()
    if (this_image() /= (me + 1) / 2) error stop 50
    node = caf_node_images()
    if (size(node) /= m) error stop 51
    if (any(node /= [(i, i = 1, m)])) error stop 52
    if (caf_host_name(m) /= host) error stop 54
    ! Coarrays allocated in the team are freed at END TEAM.
    allocate (b(1000)[*])
    if (in_use() < used0 + 8000) error stop 55
  end team
  if (in_use() /= used0) error stop 56

  sync all
  if (me == 1) print '(a)', 'introspection: ok'

contains

  integer(int64) function in_use()
    call caf_heap_usage(in_use=in_use)
  end function in_use

  integer(int64) function peak()
    call caf_heap_usage(peak=peak)
  end function peak

end program introspection
