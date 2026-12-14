# gfortran: coindexed read from an assumed-shape coarray dummy crashes in the getter

Status: **not filed yet**. This is a draft for GCC Bugzilla, component `fortran`.
Reproducer: [`reproducers/gfortran-coindexed-get-assumed-shape.f90`](reproducers/gfortran-coindexed-get-assumed-shape.f90).

**Cross-check:**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | FAIL | crash |
| gfortran 16.2 + libcaf_shmem | FAIL | crash |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | crash |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

We found this while running the EPCC cafbench micro-benchmarks. Their
`cafget` routines read `source(i:j)[image]`, where `source` is a dummy
declared `dimension(:), codimension[*]`. The program crashed under both
libcaf_shmem and libcaf_gaspi.

`npb_mg.f90`, a coarray port of `Fortran/MG/mg.f` from [openshmem-npbs](https://github.com/openshmem-org/openshmem-npbs) (commit 0028e8d, BSD-3-Clause, Copyright University of Houston System and Oak Ridge National Laboratory; the benchmark is NASA's NPB MG), one of the coarray test programs adapted from OpenSHMEM, BSP and MPI RMA tests and parallel kernels (2026-12-14), hits it too: its halo exchange reads
`xs(k)[i, j, l]%a(...)` from a dummy `type(grid3) :: xs(:)[pg(1), pg(2), *]`
and crashes in `_caf_accessor_main_xs_1` with libcaf_gaspi and
libcaf_shmem on any number of images. With the dummy declared
`allocatable :: xs(:)[:, :, :]` it passes with libcaf_gaspi on 1, 2 and
4 images.

Workaround used in cafbench: declare the source dummy as
`allocatable, dimension(:), codimension[:]`. Every actual argument there is
an allocatable coarray, so this works.

---

## Bugzilla fields

- **Component:** fortran
- **Version:** 16.2.0. The same code is on trunk (`master`, checked 2026-12-12).
- **Keywords:** wrong-code
- **Summary:**
  `[coarray] Segfault in getter for coindexed read of assumed-shape coarray dummy: NULL opt_src_desc passed to caf_get_from_remote`

## Description

The program reads from an assumed-shape coarray dummy argument on another
image. gfortran generates a getter accessor that takes the coarray as an
array descriptor. The call site, however, passes `opt_src_desc = NULL` to
`_gfortran_caf_get_from_remote`.

The runtime then hands the getter something that is not a descriptor:

- libcaf_shmem passes the remote image's data pointer.
- libcaf_gaspi passes its own local base address.

The getter reads bounds and strides from that memory, so it crashes or reads
garbage.

A coindexed write to the same dummy (`a(:)[img] = ...`) works. The send path
passes a descriptor.

### Reproducer (`pr.f90`)

```fortran
program pr
  implicit none
  real, allocatable :: x(:)[:]
  allocate (x(4)[*])
  x = this_image ()
  sync all
  if (this_image () == 1) call get (x, num_images ())
  sync all
contains
  subroutine get (a, img)
    real :: a(:)[*]
    integer :: img
    real :: b(4)
    b = a(:)[img]
    print *, b
  end subroutine get
end program pr
```

### Command and actual output

```
$ gfortran -g -fcoarray=lib pr.f90 -lcaf_shmem
$ GFORTRAN_NUM_IMAGES=2 ./a.out

Program received signal SIGSEGV: Segmentation fault - invalid memory reference.

Backtrace for this error:
#0  0x... in ???
#1  0x40294b in _caf_accessor_main_a_1
	at pr.f90:14
#2  0x402d16 in get
	at pr.f90:14
#3  0x402b6f in pr
	at pr.f90:7
#4  0x402e5f in main
	at pr.f90:8
ERROR: Image 1(pid: ...) failed with signal 11, exitstatus 0.
```

(Image 2 then waits at SYNC ALL; that is a separate matter.)

### Expected output

```
   2.00000000       2.00000000       2.00000000       2.00000000
```

With `-fcoarray=single` and one image, the program prints the expected
values (all 1.0).

### Generated code (`-fdump-tree-original`)

The getter takes the coarray as a descriptor (parameter `a`):

```
void _caf_accessor_main_a_1 (struct @_caf_add_data_t_a_1 * restrict __add_data_main_a_1,
    integer(kind=4) & restrict __caller_image,
    struct array01_real(kind=4) & restrict __buffer,
    logical(kind=4) & restrict __free_buffer,
    struct array01_real(kind=4) & restrict a,
    void * restrict caf_token.0, integer(kind=8) caf_offset.1)
```

but the call site passes no descriptor (second argument, `opt_src_desc`):

```
_gfortran_caf_get_from_remote (caf_token.2, 0B, 0B, *img, ..., &D.4843, 0B,
    &atmp.15, 0, __caf_get_from_remote_fn_index_0, 0B, 0, 0B, 0B, 0B)
```

For an allocatable coarray the same call passes `(void *) &x`, and that case
works.

### Variants checked (gfortran 16.2.0, libcaf_shmem, 2 images)

| Variant | Result |
| --- | --- |
| `real :: a(:)[*]`, `b = a(:)[img]` (as above) | SIGSEGV |
| `real, contiguous :: a(:)[*]` | SIGSEGV |
| element read `b(1) = a(2)[img]` | SIGSEGV |
| explicit-shape `real :: a(4)[*]` | OK |
| `real, allocatable :: a(:)[:]` | OK |
| coindexed write `a(:)[img] = 7` to `real :: a(:)[*]` | OK |

The same program also crashes with libcaf_gaspi, a third-party runtime
that implements the GCC 16 ABI on GPI-2. There, the getter runs on the image
that owns the data.

### Probable cause

`gfc_conv_intrinsic_caf_get` in `trans-intrinsic.cc` (line 1339 in 16.2.0,
line 1349 on master) decides whether to pass a descriptor from the type of
the coarray's backend decl:

```c
  if (!TYPE_LANG_SPECIFIC (TREE_TYPE (caf_decl))->rank
      || GFC_ARRAY_TYPE_P (TREE_TYPE (caf_decl)))
    opt_src_desc = build_zero_cst (pvoid_type_node);
  else
    opt_src_desc = gfc_build_addr_expr (pvoid_type_node, caf_decl);
```

For an assumed-shape dummy, `caf_decl` is the local array that gfortran
derives from the incoming descriptor, so its type is `GFC_ARRAY_TYPE_P`. The
descriptor itself is in `GFC_DECL_SAVED_DESCRIPTOR`. The getter's dummy is
still built as an assumed-shape array, so it expects a descriptor.

`conv_caf_send_to_remote` has the same problem, and handles it. It looks at
the type of the receiver's third formal argument in the function decl and
passes a descriptor whenever that is a descriptor type. Its comment says "in
the gfc_symbol's formal argument an array may have no descriptor while in
the generated function decl it has".

A possible fix: do the same on the get side. Look at the getter's fifth
formal argument (`a` above). If it is a descriptor type, pass the address of the saved
descriptor, or build one with `gfc_conv_expr_descriptor` on the whole
variable.

### Duplicates searched

We searched GCC Bugzilla (product gcc, component fortran) for bugs created
since 2025-01-01 whose summaries contain "coarray", "coindexed", "remote
image", "accessor" or "dummy coarray". We also ran quick searches for
"get_from_remote", "caf_get_from_remote" and "coarray assumed-shape dummy".
No report matches. Related but different:

- PR 125113: a segfault in a getter that reads through a pointer component.
  That is specific to libcaf_shmem's address mapping. Its getter receives a
  valid descriptor.
- PR 125051: an undefined `__caf_get_from_remote_fn_index` reference (fixed).
