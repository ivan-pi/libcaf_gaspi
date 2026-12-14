! Storage management, coarray queries and contiguous coarray access
! (PRIF 0.8, sections 5.4 - 5.6).
! Copyright (C) 2026 The libcaf_gaspi authors.
!
! This file is part of libcaf_gaspi.  libcaf_gaspi is free software; you
! can redistribute it and/or modify it under the terms of the GNU General
! Public License as published by the Free Software Foundation; either
! version 3, or (at your option) any later version.
!
! libcaf_gaspi is distributed in the hope that it will be useful, but
! WITHOUT ANY WARRANTY; without even the implied warranty of
! MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
! General Public License for more details.
!
! Under Section 7 of GPL version 3, you are granted additional
! permissions described in the GCC Runtime Library Exception, version
! 3.1, as published by the Free Software Foundation.
!
! You should have received a copy of the GNU General Public License and
! a copy of the GCC Runtime Library Exception along with this program;
! see the files COPYING and COPYING.RUNTIME respectively.  If not, see
! <http://www.gnu.org/licenses/>.

! The descriptor types are in prif_common_s.  The cobound arithmetic is
! done here; the C side (prif_runtime.cc) only allocates and moves
! bytes.
!
! Teams are not supported yet: the current team is the initial team.

submodule (prif:prif_common_s) prif_memory_s
  use, intrinsic :: iso_c_binding, only: c_f_procpointer, c_funloc, &
      c_null_funptr
  implicit none

  interface
    function c_initial_index(team, has_number, number, index) &
        result(initial) bind(C, name='prif_gaspi_initial_index')
      import :: c_int, c_ptr
      type(c_ptr), value :: team
      integer(c_int), value :: has_number, number, index
      integer(c_int) :: initial
    end function c_initial_index

    function c_team_size(number) result(n) &
        bind(C, name='prif_gaspi_team_size')
      import :: c_int
      integer(c_int), value :: number
      integer(c_int) :: n
    end function c_team_size

    function c_heap_alloc(size, offset) result(p) &
        bind(C, name='prif_gaspi_heap_alloc')
      import :: c_int64_t, c_ptr, c_size_t
      integer(c_size_t), value :: size
      integer(c_int64_t), intent(out) :: offset
      type(c_ptr) :: p
    end function c_heap_alloc

    subroutine c_heap_free(offset) bind(C, name='prif_gaspi_heap_free')
      import :: c_int64_t
      integer(c_int64_t), value :: offset
    end subroutine c_heap_free

    function c_local_alloc(size) result(p) &
        bind(C, name='prif_gaspi_local_alloc')
      import :: c_ptr, c_size_t
      integer(c_size_t), value :: size
      type(c_ptr) :: p
    end function c_local_alloc

    function c_local_free(p) result(bad) bind(C, name='prif_gaspi_local_free')
      import :: c_int, c_ptr
      type(c_ptr), value :: p
      integer(c_int) :: bad
    end function c_local_free

  end interface

contains

  ! Cobounds for a coarray of corank SIZE(LCO); UCO may omit the last
  ! upper cobound (the '*').
  subroutine set_cobounds(d, lco, uco)
    type(descriptor), intent(inout) :: d
    integer(c_int64_t), intent(in) :: lco(:), uco(:)
    integer :: k
    k = size(lco)
    d%lco = lco
    allocate (d%uco(k))
    d%star = size(uco) < k
    if (d%star) then
      d%uco(1:k-1) = uco
      d%uco(k) = lco(k)
    else
      d%uco = uco
    end if
  end subroutine set_cobounds

  ! The upper cobounds of D for a team of N images.
  function ucobounds(d, n) result(uco)
    type(descriptor), intent(in) :: d
    integer(c_int), intent(in) :: n
    integer(c_int64_t), allocatable :: uco(:)
    integer(c_int64_t) :: span
    integer :: k
    uco = d%uco
    if (.not. d%star) return
    k = size(uco)
    span = product(uco(1:k-1) - d%lco(1:k-1) + 1)
    uco(k) = d%lco(k) + (n + span - 1) / span - 1
  end function ucobounds

  ! Image index in the current team of cosubscripts SUB, or 0.
  function index_of(d, sub, n) result(image)
    type(descriptor), intent(in) :: d
    integer(c_int64_t), intent(in) :: sub(:)
    integer(c_int), intent(in) :: n
    integer(c_int) :: image
    integer(c_int64_t) :: k, mult
    integer(c_int64_t), allocatable :: uco(:)
    integer :: i
    image = 0
    if (size(sub) /= size(d%lco)) return
    uco = ucobounds(d, n)
    if (any(sub < d%lco) .or. any(sub > uco)) return
    k = 0
    mult = 1
    do i = 1, size(sub)
      k = k + (sub(i) - d%lco(i)) * mult
      mult = mult * (uco(i) - d%lco(i) + 1)
    end do
    if (k + 1 > n) return
    image = int(k + 1, c_int)
  end function index_of

  function current_ucobounds(d) result(uco)
    type(descriptor), intent(in) :: d
    integer(c_int64_t), allocatable :: uco(:)
    uco = ucobounds(d, num_images_now())
  end function current_ucobounds

  function num_images_now() result(n)
    integer(c_int) :: n
    n = caf_num_images(c_null_ptr, c_null_ptr)
  end function num_images_now

  ! Out-of-memory or other allocation failure.
  subroutine alloc_failed(what, stat, errmsg, errmsg_alloc)
    character(len=*), intent(in) :: what
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    character(len=*), parameter :: msg = ': out of memory' &
        // ' (raise CAF_GASPI_HEAP_SIZE)'
    if (.not. present(stat)) error stop what // msg
    stat = PRIF_STAT_OUT_OF_MEMORY
    if (present(errmsg)) errmsg = what // msg
    if (present(errmsg_alloc)) errmsg_alloc = what // msg
  end subroutine alloc_failed

  ! Storage management (5.4).

  module subroutine prif_allocate_coarray(lcobounds, ucobounds, &
      size_in_bytes, final_proc, coarray_handle, allocated_memory, stat, &
      errmsg, errmsg_alloc)
    integer(c_int64_t), intent(in) :: lcobounds(:), ucobounds(:)
    integer(c_size_t), intent(in) :: size_in_bytes
    procedure(prif_coarray_cleanup_interface), pointer, intent(in) :: &
        final_proc
    type(prif_coarray_handle), intent(out) :: coarray_handle
    type(c_ptr), intent(out) :: allocated_memory
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    type(descriptor), pointer :: d
    type(allocation), pointer :: a
    integer(c_int64_t) :: offset
    type(c_ptr) :: p
    procedure(prif_coarray_cleanup_interface), pointer :: fp
    p = c_heap_alloc(size_in_bytes, offset)
    if (.not. c_associated(p)) then
      call alloc_failed('prif_allocate_coarray', stat, errmsg, errmsg_alloc)
      allocated_memory = c_null_ptr
      coarray_handle%info = c_null_ptr
      return
    end if
    allocate (a)
    a%heap_offset = offset
    a%size = size_in_bytes
    a%local = p
    if (associated(final_proc)) then
      ! Through a local pointer: the gfortran 16 snapshot of March 2026
      ! returns the address of the dummy pointer itself for C_FUNLOC of
      ! a procedure-pointer dummy argument.
      fp => final_proc
      a%final_proc = transfer(c_funloc(fp), 0_c_intptr_t)
    end if
    allocate (d)
    d%alloc => a
    a%owner => d
    a%team = caf_get_team(c_null_ptr)
    call link_allocation(a)
    call set_cobounds(d, lcobounds, ucobounds)
    coarray_handle%info = c_loc(d)
    allocated_memory = p
    if (present(stat)) stat = 0
    ! Allocation of a coarray synchronises the images of the team.
    call caf_sync_all(c_null_ptr, c_null_ptr, 0_c_size_t)
  end subroutine prif_allocate_coarray

  module subroutine prif_allocate(size_in_bytes, allocated_memory, stat, &
      errmsg, errmsg_alloc)
    integer(c_size_t), intent(in) :: size_in_bytes
    type(c_ptr), intent(out) :: allocated_memory
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    allocated_memory = c_local_alloc(size_in_bytes)
    if (.not. c_associated(allocated_memory)) then
      call alloc_failed('prif_allocate', stat, errmsg, errmsg_alloc)
      return
    end if
    if (present(stat)) stat = 0
  end subroutine prif_allocate

  module subroutine prif_deallocate_coarray(coarray_handle, stat, errmsg, &
      errmsg_alloc)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call prif_deallocate_coarrays([coarray_handle], stat, errmsg, &
        errmsg_alloc)
  end subroutine prif_deallocate_coarray

  module subroutine prif_deallocate_coarrays(coarray_handles, stat, errmsg, &
      errmsg_alloc)
    type(prif_coarray_handle), intent(in) :: coarray_handles(:)
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    procedure(prif_coarray_cleanup_interface), pointer :: fp
    type(descriptor), pointer :: d
    integer(c_int), target :: s
    character(kind=c_char), target :: buf(msg_len)
    integer :: i
    ! Starts and ends with a synchronisation of the team; the final
    ! procedures run in between, on every image.
    if (present(stat)) then
      call caf_sync_all(c_loc(s), c_loc(buf), int(msg_len, c_size_t))
      call finish(s, buf, stat, errmsg, errmsg_alloc)
      if (s /= 0) return
    else
      call caf_sync_all(c_null_ptr, c_null_ptr, 0_c_size_t)
    end if
    do i = 1, size(coarray_handles)
      d => desc(coarray_handles(i))
      if (d%alloc%final_proc /= 0) then
        call c_f_procpointer(transfer(d%alloc%final_proc, c_null_funptr), fp)
        call fp(coarray_handles(i))
      end if
    end do
    do i = 1, size(coarray_handles)
      d => desc(coarray_handles(i))
      call c_heap_free(d%alloc%heap_offset)
      call unlink_allocation(d%alloc)
      deallocate (d%alloc)
      deallocate (d)
    end do
    if (present(stat)) then
      call caf_sync_all(c_loc(s), c_loc(buf), int(msg_len, c_size_t))
      call finish(s, buf, stat, errmsg, errmsg_alloc)
    else
      call caf_sync_all(c_null_ptr, c_null_ptr, 0_c_size_t)
    end if
  end subroutine prif_deallocate_coarrays

  module subroutine prif_deallocate(mem, stat, errmsg, errmsg_alloc)
    type(c_ptr), intent(in) :: mem
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    character(len=*), parameter :: msg = &
        'prif_deallocate: memory not allocated by prif_allocate'
    if (c_local_free(mem) == 0) then
      if (present(stat)) stat = 0
      return
    end if
    if (.not. present(stat)) error stop msg
    stat = 1
    if (present(errmsg)) errmsg = msg
    if (present(errmsg_alloc)) errmsg_alloc = msg
  end subroutine prif_deallocate

  module subroutine prif_alias_create(source_handle, alias_lcobounds, &
      alias_ucobounds, data_pointer_offset, alias_handle)
    type(prif_coarray_handle), intent(in) :: source_handle
    integer(c_int64_t), intent(in) :: alias_lcobounds(:)
    integer(c_int64_t), intent(in) :: alias_ucobounds(:)
    integer(c_size_t), intent(in) :: data_pointer_offset
    type(prif_coarray_handle), intent(out) :: alias_handle
    type(descriptor), pointer :: src, d
    src => desc(source_handle)
    allocate (d)
    d%alloc => src%alloc
    d%data_offset = src%data_offset + data_pointer_offset
    d%alias = .true.
    call set_cobounds(d, alias_lcobounds, alias_ucobounds)
    alias_handle%info = c_loc(d)
  end subroutine prif_alias_create

  module subroutine prif_alias_destroy(alias_handle)
    type(prif_coarray_handle), intent(in) :: alias_handle
    type(descriptor), pointer :: d
    d => desc(alias_handle)
    if (.not. d%alias) error stop 'prif_alias_destroy: not an alias'
    deallocate (d)
  end subroutine prif_alias_destroy

  ! Coarray queries (5.5 and THIS_IMAGE with a coarray, 5.3.3).

  module subroutine prif_this_image_with_coarray(coarray_handle, team, &
      cosubscripts)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    type(prif_team_type), intent(in), optional :: team
    integer(c_int64_t), intent(out) :: cosubscripts(:)
    type(descriptor), pointer :: d
    integer(c_int64_t) :: k, ext
    integer :: i
    d => desc(coarray_handle)
    k = caf_this_image(core_of(team)) - 1
    do i = 1, size(d%lco)
      ext = d%uco(i) - d%lco(i) + 1
      if (i == size(d%lco)) then
        cosubscripts(i) = d%lco(i) + k
      else
        cosubscripts(i) = d%lco(i) + mod(k, ext)
        k = k / ext
      end if
    end do
  end subroutine prif_this_image_with_coarray

  module subroutine prif_this_image_with_dim(coarray_handle, dim, team, &
      cosubscript)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int), intent(in) :: dim
    type(prif_team_type), intent(in), optional :: team
    integer(c_int64_t), intent(out) :: cosubscript
    integer(c_int64_t), allocatable :: sub(:)
    type(descriptor), pointer :: d
    d => desc(coarray_handle)
    allocate (sub(size(d%lco)))
    call prif_this_image_with_coarray(coarray_handle, team, sub)
    cosubscript = sub(dim)
  end subroutine prif_this_image_with_dim

  module subroutine prif_image_index(coarray_handle, sub, image_index)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int64_t), intent(in) :: sub(:)
    integer(c_int), intent(out) :: image_index
    type(descriptor), pointer :: d
    d => desc(coarray_handle)
    image_index = index_of(d, sub, num_images_now())
  end subroutine prif_image_index

  module subroutine prif_initial_team_index(coarray_handle, sub, &
      initial_team_index, stat)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int64_t), intent(in) :: sub(:)
    integer(c_int), intent(out) :: initial_team_index
    integer(c_int), intent(out), optional :: stat
    type(descriptor), pointer :: d
    d => desc(coarray_handle)
    initial_team_index = c_initial_index(c_null_ptr, 0_c_int, 0_c_int, &
        index_of(d, sub, num_images_now()))
    if (present(stat)) then
      stat = 0
      if (status_in(initial_team_index, initial_core()) &
          == PRIF_STAT_FAILED_IMAGE) stat = PRIF_STAT_FAILED_IMAGE
    end if
  end subroutine prif_initial_team_index

  module subroutine prif_lcobound_no_dim(coarray_handle, lcobounds)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int64_t), intent(out) :: lcobounds(:)
    type(descriptor), pointer :: d
    d => desc(coarray_handle)
    lcobounds = d%lco
  end subroutine prif_lcobound_no_dim

  module subroutine prif_lcobound_with_dim(coarray_handle, dim, lcobound)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int), intent(in) :: dim
    integer(c_int64_t), intent(out) :: lcobound
    type(descriptor), pointer :: d
    d => desc(coarray_handle)
    lcobound = d%lco(dim)
  end subroutine prif_lcobound_with_dim

  module subroutine prif_ucobound_no_dim(coarray_handle, ucobounds)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int64_t), intent(out) :: ucobounds(:)
    type(descriptor), pointer :: d
    d => desc(coarray_handle)
    ucobounds = current_ucobounds(d)
  end subroutine prif_ucobound_no_dim

  module subroutine prif_ucobound_with_dim(coarray_handle, dim, ucobound)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int), intent(in) :: dim
    integer(c_int64_t), intent(out) :: ucobound
    type(descriptor), pointer :: d
    integer(c_int64_t), allocatable :: uco(:)
    d => desc(coarray_handle)
    uco = current_ucobounds(d)
    ucobound = uco(dim)
  end subroutine prif_ucobound_with_dim

  module subroutine prif_coshape(coarray_handle, sizes)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(out) :: sizes(:)
    type(descriptor), pointer :: d
    d => desc(coarray_handle)
    sizes = int(current_ucobounds(d) - d%lco + 1, c_size_t)
  end subroutine prif_coshape

  module subroutine prif_local_data_pointer(coarray_handle, local_data) &
      bind(C)
    type(prif_coarray_handle), value, intent(in) :: coarray_handle
    type(c_ptr), intent(out) :: local_data
    type(descriptor), pointer :: d
    d => desc(coarray_handle)
    local_data = transfer(transfer(d%alloc%local, 0_c_intptr_t) &
        + int(d%data_offset, c_intptr_t), c_null_ptr)
  end subroutine prif_local_data_pointer

  module subroutine prif_size_bytes(coarray_handle, data_size) bind(C)
    type(prif_coarray_handle), value, intent(in) :: coarray_handle
    integer(c_size_t), intent(out) :: data_size
    type(descriptor), pointer :: d
    d => desc(coarray_handle)
    data_size = d%alloc%size
  end subroutine prif_size_bytes

  module subroutine prif_set_context_data(coarray_handle, context_data) &
      bind(C)
    type(prif_coarray_handle), value, intent(in) :: coarray_handle
    type(c_ptr), value, intent(in) :: context_data
    type(descriptor), pointer :: d
    d => desc(coarray_handle)
    d%alloc%context = context_data
  end subroutine prif_set_context_data

  module subroutine prif_get_context_data(coarray_handle, context_data) &
      bind(C)
    type(prif_coarray_handle), value, intent(in) :: coarray_handle
    type(c_ptr), intent(out) :: context_data
    type(descriptor), pointer :: d
    d => desc(coarray_handle)
    context_data = d%alloc%context
  end subroutine prif_get_context_data

  ! Contiguous coarray access (5.6).

  module subroutine prif_get(image_num, coarray_handle, offset, &
      current_image_buffer, size_in_bytes, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_size_t), intent(in) :: size_in_bytes
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call transferred(c_transfer(0_c_int, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        current_image_buffer, size_in_bytes), 'prif_get', stat, errmsg, &
        errmsg_alloc)
  end subroutine prif_get

  module subroutine prif_get_indirect(image_num, remote_ptr, &
      current_image_buffer, size_in_bytes, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: remote_ptr
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_size_t), intent(in) :: size_in_bytes
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call transferred(c_transfer(0_c_int, image_num, remote_ptr, &
        current_image_buffer, size_in_bytes), 'prif_get_indirect', stat, &
        errmsg, errmsg_alloc)
  end subroutine prif_get_indirect

  module subroutine prif_put(image_num, coarray_handle, offset, &
      current_image_buffer, size_in_bytes, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_size_t), intent(in) :: offset
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_size_t), intent(in) :: size_in_bytes
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call transferred(c_transfer(1_c_int, image_num, &
        remote_address(desc(coarray_handle), image_num, offset), &
        current_image_buffer, size_in_bytes), 'prif_put', stat, errmsg, &
        errmsg_alloc)
  end subroutine prif_put

  module subroutine prif_put_indirect(image_num, remote_ptr, &
      current_image_buffer, size_in_bytes, stat, errmsg, errmsg_alloc)
    integer(c_int), intent(in) :: image_num
    integer(c_intptr_t), intent(in) :: remote_ptr
    type(c_ptr), intent(in) :: current_image_buffer
    integer(c_size_t), intent(in) :: size_in_bytes
    integer(c_int), intent(out), optional :: stat
    character(len=*), intent(inout), optional :: errmsg
    character(len=:), intent(inout), allocatable, optional :: errmsg_alloc
    call transferred(c_transfer(1_c_int, image_num, remote_ptr, &
        current_image_buffer, size_in_bytes), 'prif_put_indirect', stat, &
        errmsg, errmsg_alloc)
  end subroutine prif_put_indirect

  ! TEAM= and TEAM_NUMBER= variants of the coarray queries.

  module subroutine prif_image_index_with_team(coarray_handle, sub, team, &
      image_index)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int64_t), intent(in) :: sub(:)
    type(prif_team_type), intent(in) :: team
    integer(c_int), intent(out) :: image_index
    type(descriptor), pointer :: d
    d => desc(coarray_handle)
    image_index = index_of(d, sub, caf_num_images(core_of(team), c_null_ptr))
  end subroutine prif_image_index_with_team

  module subroutine prif_image_index_with_team_number(coarray_handle, sub, &
      team_number, image_index)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int64_t), intent(in) :: sub(:)
    integer(c_int64_t), intent(in) :: team_number
    integer(c_int), intent(out) :: image_index
    type(descriptor), pointer :: d
    integer(c_int) :: n
    d => desc(coarray_handle)
    n = c_team_size(int(team_number, c_int))
    image_index = 0
    if (n > 0) image_index = index_of(d, sub, n)
  end subroutine prif_image_index_with_team_number

  module subroutine prif_initial_team_index_with_team(coarray_handle, sub, &
      team, initial_team_index, stat)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int64_t), intent(in) :: sub(:)
    type(prif_team_type), intent(in) :: team
    integer(c_int), intent(out) :: initial_team_index
    integer(c_int), intent(out), optional :: stat
    type(descriptor), pointer :: d
    d => desc(coarray_handle)
    initial_team_index = c_initial_index(core_of(team), 0_c_int, 0_c_int, &
        index_of(d, sub, caf_num_images(core_of(team), c_null_ptr)))
    call failed_stat(initial_team_index, stat)
  end subroutine prif_initial_team_index_with_team

  module subroutine prif_initial_team_index_with_team_number(coarray_handle, &
      sub, team_number, initial_team_index, stat)
    type(prif_coarray_handle), intent(in) :: coarray_handle
    integer(c_int64_t), intent(in) :: sub(:)
    integer(c_int64_t), intent(in) :: team_number
    integer(c_int), intent(out) :: initial_team_index
    integer(c_int), intent(out), optional :: stat
    type(descriptor), pointer :: d
    d => desc(coarray_handle)
    initial_team_index = c_initial_index(c_null_ptr, 1_c_int, &
        int(team_number, c_int), &
        index_of(d, sub, c_team_size(int(team_number, c_int))))
    call failed_stat(initial_team_index, stat)
  end subroutine prif_initial_team_index_with_team_number

  ! STAT= of prif_initial_team_index*: whether the image has failed.
  subroutine failed_stat(initial_team_index, stat)
    integer(c_int), intent(in) :: initial_team_index
    integer(c_int), intent(out), optional :: stat
    if (.not. present(stat)) return
    stat = 0
    if (status_in(initial_team_index, initial_core()) &
        == PRIF_STAT_FAILED_IMAGE) stat = PRIF_STAT_FAILED_IMAGE
  end subroutine failed_stat

end submodule prif_memory_s
