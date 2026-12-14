! The caf_gaspi_info module (docs/plan.md, M9): versions, network and
! limits; symmetric heap size, bytes in use and high-water mark around
! ALLOCATE/DEALLOCATE and END TEAM; host names, node-local images and
! their indices, in the initial team and inside CHANGE TEAM.  All
! images run on one host here (cafrun).
program introspection
  use caf_gaspi_info
  use iso_fortran_env, only: int64, team_type
  implicit none
  type(caf_limits_type) :: lim
  type(team_type) :: odd_even
  character(:), allocatable :: host, v, net
  character(len=256) :: host_of[*]
  integer, allocatable :: node(:)
  integer :: me, n, i, m
  integer(int64) :: heap0, used0, used1, used2, hw, k
  real(8), allocatable :: a(:)[:], b(:)[:]

  me = this_image()
  n = num_images()

  ! Substrate.
  v = caf_library_version()
  if (len(v) == 0 .or. verify(v, '0123456789.') /= 0) error stop 1
  v = caf_gpi2_version()
  if (len(v) < 5 .or. verify(v, '0123456789.') /= 0) error stop 2
  if (v(1:2) /= '1.') error stop 3
  net = caf_network()
  if (all(net /= [character(10) :: 'TCP', 'InfiniBand', 'RoCE', &
                                   'libfabric'])) error stop 4
  if (caf_gaspi_specification /= '17.1') error stop 12
  if (caf_substrate() /= 'GASPI 17.1 via GPI-2 ' // v // ' (' // net // ')') &
    error stop 13
  lim = caf_limits()
  ! libcaf_gaspi creates five segments and uses two queues.
  if (lim%segments_in_use < 5) error stop 5
  if (lim%segments_max < lim%segments_in_use) error stop 6
  if (lim%queues < 2 .or. lim%queues_max < lim%queues) error stop 7
  if (lim%queue_size_max <= 0 .or. lim%notifications <= 0) error stop 8
  if (lim%transfer_size_max <= 0) error stop 9
  if (lim%passive_transfer_size_max <= 0) error stop 10
  if (caf_numa_socket() < -1) error stop 11

  ! Memory.  host_of is in the heap already.
  heap0 = caf_heap_size()
  used0 = caf_heap_in_use()
  if (heap0 <= 0) error stop 20
  if (used0 < 256 .or. used0 > heap0) error stop 21
  if (caf_heap_high_water() < used0) error stop 22
  allocate (a(100000)[*])
  used1 = caf_heap_in_use()
  if (used1 < used0 + 800000) error stop 23
  if (caf_heap_high_water() < used1) error stop 24
  allocate (b(10)[*])
  used2 = caf_heap_in_use()
  if (used2 <= used1) error stop 25
  deallocate (a)
  if (caf_heap_in_use() /= used2 - (used1 - used0)) error stop 26
  deallocate (b)
  if (caf_heap_in_use() /= used0) error stop 27
  hw = caf_heap_high_water()
  if (hw < used2 .or. hw > heap0) error stop 28
  ! Allocation is collective: the same numbers on every image.
  k = used2
  call co_max (k)
  if (k /= used2) error stop 29
  k = hw
  call co_min (k)
  if (k /= hw) error stop 30
  if (caf_heap_size() /= heap0) error stop 31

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
  if (caf_node_image_index() /= me) error stop 46

  ! Team-relative indices: odd images in team 1, even ones in team 2.
  form team (2 - mod(me, 2), odd_even)
  change team (odd_even)
    m = num_images()
    if (this_image() /= (me + 1) / 2) error stop 50
    node = caf_node_images()
    if (size(node) /= m) error stop 51
    if (any(node /= [(i, i = 1, m)])) error stop 52
    if (caf_node_image_index() /= this_image()) error stop 53
    if (caf_host_name(m) /= host) error stop 54
    ! Coarrays allocated in the team are freed at END TEAM.
    allocate (b(1000)[*])
    if (caf_heap_in_use() < used0 + 8000) error stop 55
  end team
  if (caf_heap_in_use() /= used0) error stop 56
  if (caf_node_image_index() /= me) error stop 57

  sync all
  if (me == 1) print '(a)', 'introspection: ok'
end program introspection
