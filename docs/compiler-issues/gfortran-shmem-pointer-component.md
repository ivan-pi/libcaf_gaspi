# libcaf_shmem: coindexed access through a pointer component crashes

- **Affects:** gfortran 16.2 + libcaf_shmem (`-fcoarray=lib -lcaf_shmem`)
- **Found by:** the coarray applications [coarray-halo-exchange](https://github.com/nncarlson/coarray-halo-exchange)
  (all six methods) and [index-map](https://github.com/nncarlson/index-map)
  (CAF backend tests and examples), 2026-12-14
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-shmem-pointer-component.f90`](reproducers/gfortran-shmem-pointer-component.f90)

**Cross-check (1, 2 and 3 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | FAIL | crash (SIGSEGV) from 2 images on; 1 image passes |
| gfortran 16.2 + OpenCoarrays 2.11.0 | not run | |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

A coarray of a derived type with a POINTER component, where each image
associates the component with a non-coarray target on its own image,
and another image reads or writes through it:

```fortran
type box
  integer, pointer :: data(:)
end type
type(box), allocatable :: src[:]
integer, allocatable, target :: local(:)
...
src%data => local
sync all
x = src[other]%data(3)        ! SIGSEGV
src[other]%data(2) = 0        ! SIGSEGV
```

This is valid: "A data pointer and its target are always on the same
image ... `Z[P]%PTR` will be a reference to that target" (F2023 10.2.2.2,
NOTE; also 8.5.6 NOTE 1). The applications above use this pattern for
every halo exchange.

**Cause:** `_gfortran_caf_get_from_remote` and `_gfortran_caf_send_to_remote`
in `libgfortran/caf/shmem.c` call the compiler-generated accessor on the
*calling* image, with the remote image's coarray memory mapped through
the shared segment. The accessor then dereferences the pointer
component, which holds an address in the other process; that address is
not mapped (or maps something else) in the calling process. Only data
inside the shared coarray heap is reachable this way. libcaf_gaspi runs
the accessor on the image that owns the data, so the pointer is followed
in the right address space.

With index-map, the same cause shows up as hangs as well as crashes
(`localize`, `collate`, `distribute`, the examples) once an image dies
inside an exchange and the others wait in the next `SYNC ALL`.

**Workaround:** none in the library. Programs can use an allocatable
component or a plain coarray buffer instead of a pointer to local data.
