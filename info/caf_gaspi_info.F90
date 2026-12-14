! caf_gaspi_info: non-portable queries about libcaf_gaspi, GPI-2 and
! the machine an image runs on.  Not part of the coarray ABI; link with
! -lcaf_gaspi_info.  Image indices are those of the current team.
!
! The interface is kept small on purpose (procedures are easier to add
! than to remove).  Comments say where each value comes from: [GASPI]
! for the GASPI specification, [GPI-2] for GPI-2, its only
! implementation, and [libcaf_gaspi] for the coarray runtime.
!
! Copyright (C) 2026 The libcaf_gaspi authors.
! SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1
module caf_gaspi_info
  use, intrinsic :: iso_c_binding, only: c_char, c_int, c_int64_t, c_size_t
  use, intrinsic :: iso_fortran_env, only: int64, error_unit
  implicit none
  private

  public :: caf_substrate, caf_host_name, caf_node_images, caf_heap_usage

  ! The C structures of include/caf_gaspi_query.h.
  type, bind(c) :: heap_info
    integer(c_int64_t) :: size, in_use, high_water
  end type heap_info

  type, bind(c) :: gaspi_info
    integer(c_int) :: version_major, version_minor, version_revision
    integer(c_int) :: network, rank, nranks
  end type gaspi_info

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

  ! One line on the communication layer, e.g.
  ! "libcaf_gaspi 0.1.0, GASPI 17.1 via GPI-2 1.8.0 (TCP)":
  ! [libcaf_gaspi] its version; [GASPI] the specification GPI-2
  ! implements (GASPI cannot be asked for it); [GPI-2] gaspi_version
  ! (GPI-2's version, not the specification's) and gaspi_network_type.
  function caf_substrate() result(line)
    character(:), allocatable :: line
    character(64) :: version
    character(:), allocatable :: network
    type(gaspi_info) :: info
    if (query_gaspi(info) /= 0) call fail('the coarray runtime is not running')
    write (version, '(i0,".",i0,".",i0)') info%version_major, &
      info%version_minor, info%version_revision
    select case (info%network)
    case (0)
      network = 'InfiniBand'
    case (1)
      network = 'RoCE'
    case (2)
      network = 'TCP'
    case (5)
      network = 'libfabric'
    case default
      network = 'unknown network'
    end select
    line = 'libcaf_gaspi ' // CAF_GASPI_VERSION // ', GASPI 17.1 via GPI-2 ' &
           // trim(version) // ' (' // network // ')'
  end function caf_substrate

  ! [GPI-2] Host name of IMAGE (default: this image), from the GPI-2
  ! machine file; blank if not known (the file is not readable here).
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
  ! file), in increasing order.  This image's index among them is
  ! findloc(caf_node_images(), this_image(), dim=1).
  function caf_node_images() result(images)
    integer, allocatable :: images(:)
    integer(c_int), allocatable :: buf(:)
    integer(c_int) :: n
    allocate (buf(num_images()))
    if (info_node_images(buf, n) /= 0) &
      call fail('the coarray runtime is not running')
    images = int(buf(1:n))
  end function caf_node_images

  ! [libcaf_gaspi] This image's symmetric heap in bytes: its SIZE
  ! (CAF_GASPI_HEAP_SIZE), the bytes IN_USE by coarrays (rounded up to
  ! 64-byte alignment; the same on all images, as coarray allocation is
  ! collective) and the HIGH_WATER mark of IN_USE since start-up.
  subroutine caf_heap_usage(size, in_use, high_water)
    integer(int64), intent(out), optional :: size, in_use, high_water
    type(heap_info) :: info
    if (query_heap(info) /= 0) call fail('the coarray runtime is not running')
    if (present(size)) size = info%size
    if (present(in_use)) in_use = info%in_use
    if (present(high_water)) high_water = info%high_water
  end subroutine caf_heap_usage

end module caf_gaspi_info
