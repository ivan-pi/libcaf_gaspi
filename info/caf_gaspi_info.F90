! caf_gaspi_info: non-portable queries about libcaf_gaspi, GPI-2 and
! the machine an image runs on.  Not part of the coarray ABI; link with
! -lcaf_gaspi_info.  Image indices are those of the current team.
!
! Each value is labelled with where it comes from: [GASPI] for the
! standard gaspi_* queries of the GASPI specification, which any
! implementation answers; [GPI-2] for GPI-2, the only GASPI
! implementation (its version, network device, machine file and NUMA
! extension); [libcaf_gaspi] for the coarray runtime itself.
!
! Copyright (C) 2026 The libcaf_gaspi authors.
! SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1
module caf_gaspi_info
  use, intrinsic :: iso_c_binding, only: c_char, c_int, c_int64_t, c_size_t
  use, intrinsic :: iso_fortran_env, only: int64, error_unit
  implicit none
  private

  ! Topology.
  public :: caf_host_name, caf_node_images, caf_node_image_index, &
            caf_numa_socket
  ! Substrate.
  public :: caf_substrate, caf_library_version, caf_gaspi_specification, &
            caf_gpi2_version, caf_network, caf_limits, caf_limits_type
  ! Memory.
  public :: caf_heap_size, caf_heap_in_use, caf_heap_high_water

  ! [GASPI] Version of the GASPI specification that GPI-2 implements
  ! (GASPI has no query for it).
  character(*), parameter :: caf_gaspi_specification = '17.1'

  ! [GASPI] Limits on this image (-1 where the query fails).
  type :: caf_limits_type
    integer(int64) :: segments_max = -1      ! gaspi_segment_max
    integer(int64) :: segments_in_use = -1   ! gaspi_segment_num
    integer(int64) :: queues = -1            ! gaspi_queue_num
    integer(int64) :: queues_max = -1        ! gaspi_queue_max
    integer(int64) :: queue_size_max = -1    ! gaspi_queue_size_max
    integer(int64) :: notifications = -1     ! gaspi_notification_num
    integer(int64) :: transfer_size_max = -1 ! gaspi_transfer_size_max
    integer(int64) :: passive_transfer_size_max = -1
  end type caf_limits_type

  ! The C structures of include/caf_gaspi_query.h.
  type, bind(c) :: heap_info
    integer(c_int64_t) :: size, in_use, high_water
  end type heap_info

  type, bind(c) :: gaspi_info
    integer(c_int) :: version_major, version_minor, version_revision
    integer(c_int) :: network, rank, nranks
    integer(c_int) :: numa_socket
    integer(c_int64_t) :: segment_max, segment_num, queue_num, queue_max
    integer(c_int64_t) :: queue_size_max, notification_num
    integer(c_int64_t) :: transfer_size_max, passive_transfer_size_max
  end type gaspi_info

  ! gaspi_network_t.
  integer, parameter :: gaspi_ib = 0, gaspi_roce = 1, gaspi_ethernet = 2, &
                        gaspi_ofi = 5

  interface
    function query_heap(info) bind(c, name='caf_gaspi_query_heap')
      import :: c_int, heap_info
      type(heap_info), intent(out) :: info
      integer(c_int) :: query_heap
    end function query_heap

    function query_gaspi(info) bind(c, name='caf_gaspi_query_gaspi')
      import :: c_int, gaspi_info
      type(gaspi_info), intent(out) :: info
      integer(c_int) :: query_gaspi
    end function query_gaspi

    function info_host_name(image, buf, len, name_len) &
        bind(c, name='caf_gaspi_info_host_name')
      import :: c_int, c_char, c_size_t
      integer(c_int), value :: image
      character(kind=c_char), intent(out) :: buf(*)
      integer(c_size_t), value :: len
      integer(c_size_t), intent(out) :: name_len
      integer(c_int) :: info_host_name
    end function info_host_name

    function info_node_images(images, count) &
        bind(c, name='caf_gaspi_info_node_images')
      import :: c_int
      integer(c_int), intent(out) :: images(*)
      integer(c_int), intent(out) :: count
      integer(c_int) :: info_node_images
    end function info_node_images
  end interface

contains

  subroutine fail(what)
    character(*), intent(in) :: what
    write (error_unit, '(a)') 'caf_gaspi_info: ' // what
    error stop 1
  end subroutine fail

  function heap() result(info)
    type(heap_info) :: info
    if (query_heap(info) /= 0) call fail('the coarray runtime is not running')
  end function heap

  function substrate() result(info)
    type(gaspi_info) :: info
    if (query_gaspi(info) /= 0) call fail('the coarray runtime is not running')
  end function substrate

  ! [GPI-2] Host name of IMAGE (default: this image), from the GPI-2
  ! machine file; blank if not known (the machine file is not readable here).
  function caf_host_name(image) result(name)
    integer, intent(in), optional :: image
    character(:), allocatable :: name
    character(kind=c_char, len=256) :: buf
    integer(c_size_t) :: n
    integer :: k
    k = this_image()
    if (present(image)) k = image
    if (info_host_name(int(k, c_int), buf, len(buf, kind=c_size_t), n) /= 0) &
      call fail('caf_host_name: image index out of range')
    name = buf(1:n)
  end function caf_host_name

  ! [GPI-2] The images on this image's node (host, from the machine
  ! file), in increasing order.
  function caf_node_images() result(images)
    integer, allocatable :: images(:)
    integer(c_int), allocatable :: buf(:)
    integer(c_int) :: n
    allocate (buf(num_images()))
    if (info_node_images(buf, n) /= 0) &
      call fail('the coarray runtime is not running')
    images = int(buf(1:n))
  end function caf_node_images

  ! Index of this image among caf_node_images().
  integer function caf_node_image_index()
    caf_node_image_index = findloc(caf_node_images(), this_image(), dim=1)
  end function caf_node_image_index

  ! [GPI-2] NUMA socket of this image (gaspi_numa_socket, a GPI-2
  ! extension), -1 if GPI-2 does not bind images to sockets.
  integer function caf_numa_socket()
    type(gaspi_info) :: info
    info = substrate()
    caf_numa_socket = info%numa_socket
  end function caf_numa_socket

  ! One line on the communication layer, e.g.
  ! "GASPI 17.1 via GPI-2 1.8.0 (TCP)".
  function caf_substrate() result(line)
    character(:), allocatable :: line
    line = 'GASPI ' // caf_gaspi_specification // ' via GPI-2 ' &
           // caf_gpi2_version() // ' (' // caf_network() // ')'
  end function caf_substrate

  ! [libcaf_gaspi] Its version, e.g. "0.1.0" (built together with it).
  function caf_library_version() result(version)
    character(:), allocatable :: version
    version = CAF_GASPI_VERSION
  end function caf_library_version

  ! [GPI-2] Version of GPI-2, e.g. "1.8.0": gaspi_version returns the
  ! implementation's version, not the specification's.
  function caf_gpi2_version() result(version)
    character(:), allocatable :: version
    character(32) :: buf
    type(gaspi_info) :: info
    info = substrate()
    write (buf, '(i0,".",i0,".",i0)') info%version_major, &
      info%version_minor, info%version_revision
    version = trim(buf)
  end function caf_gpi2_version

  ! [GPI-2] Network device GPI-2 was built for (gaspi_network_type):
  ! "TCP", "InfiniBand", "RoCE", "libfabric" or "unknown".
  function caf_network() result(network)
    character(:), allocatable :: network
    type(gaspi_info) :: info
    info = substrate()
    select case (info%network)
    case (gaspi_ethernet)
      network = 'TCP'
    case (gaspi_ib)
      network = 'InfiniBand'
    case (gaspi_roce)
      network = 'RoCE'
    case (gaspi_ofi)
      network = 'libfabric'
    case default
      network = 'unknown'
    end select
  end function caf_network

  ! [GASPI] See caf_limits_type.
  function caf_limits() result(limits)
    type(caf_limits_type) :: limits
    type(gaspi_info) :: info
    info = substrate()
    limits%segments_max = info%segment_max
    limits%segments_in_use = info%segment_num
    limits%queues = info%queue_num
    limits%queues_max = info%queue_max
    limits%queue_size_max = info%queue_size_max
    limits%notifications = info%notification_num
    limits%transfer_size_max = info%transfer_size_max
    limits%passive_transfer_size_max = info%passive_transfer_size_max
  end function caf_limits

  ! [libcaf_gaspi] Size of this image's symmetric heap in bytes
  ! (CAF_GASPI_HEAP_SIZE).
  integer(int64) function caf_heap_size()
    type(heap_info) :: info
    info = heap()
    caf_heap_size = info%size
  end function caf_heap_size

  ! [libcaf_gaspi] Bytes of the symmetric heap allocated to coarrays (rounded up to
  ! the heap's 64-byte alignment).  The same on all images, as coarray
  ! allocation is collective.
  integer(int64) function caf_heap_in_use()
    type(heap_info) :: info
    info = heap()
    caf_heap_in_use = info%in_use
  end function caf_heap_in_use

  ! [libcaf_gaspi] The largest caf_heap_in_use() since the program
  ! started.
  integer(int64) function caf_heap_high_water()
    type(heap_info) :: info
    info = heap()
    caf_heap_high_water = info%high_water
  end function caf_heap_high_water

end module caf_gaspi_info
