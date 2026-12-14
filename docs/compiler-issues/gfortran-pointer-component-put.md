# gfortran: a coindexed write through the second pointer component of a coarray is lost or crashes

- **Affects:** gfortran 16.2 with `-fcoarray=lib` (any library)
- **Found by:** `prk_stencil_pointer.f90`, a coarray rewrite of `SHMEM/Stencil/stencil.c` from the [Parallel Research Kernels](https://github.com/ParRes/Kernels) (commit 45bb3ee, BSD-3-Clause, Copyright Intel Corporation), one of the coarray test programs adapted from OpenSHMEM, BSP and MPI RMA tests and parallel kernels (2026-12-14)
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-pointer-component-put.f90`](reproducers/gfortran-pointer-component-put.f90)

**Cross-check (1 and 2 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | FAIL | wrong result (the write is lost); crash in `prk_stencil_pointer` |
| gfortran 16.2 + libcaf_shmem | FAIL | wrong result; crash in `prk_stencil_pointer` |
| gfortran 16.2 + OpenCoarrays 2.11.0 | not run | |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

A derived type with two or more array POINTER components is used as an
allocatable coarray. Each image associates the components with arrays
on its own image, and another image writes through one of them:

```fortran
type :: buf
  real, pointer :: p(:) => null(), q(:) => null()
end type buf
type(buf), allocatable :: x[:]
...
x%q => b
sync all
x[1]%q(:) = 2.5
```

F2023 9.4.2 allows a coindexed object whose last part is a pointer
component; the write reaches `b` on image 1. With gfortran the write
through `q` is silently lost (with one image as well); in
`prk_stencil_pointer` the same pattern with four rank-2 components
crashes in the send accessor (`_caf_accessor_main_gb_3`) with SIGSEGV.
A write through the *first* pointer component works.

**Cause.** With `-fcoarray=lib` each pointer component carries a coarray
token after its descriptor, but the two halves of the generated code
disagree on the size of that descriptor:

- the main program (allocation, default initialisation and the pointer
  assignment) uses the descriptor type of rank + 1 (`array02_real(kind=4)`
  for the rank-1 component, `-fdump-tree-original` shows
  `x->q = VIEW_CONVERT_EXPR<struct array02_real(kind=4)>(b)`), so `q`
  starts at byte 96 and the object registered with `_gfortran_caf_register`
  is 192 bytes;
- the send accessor reads `q` at byte 72 (rank-1 descriptor plus token;
  objdump of the accessor at `-O0` loads `q.data` from offset 0x48).

The accessor therefore reads the padding and the token of `p` as the
descriptor of `q`. In the reproducer its lower bound comes out larger
than its upper bound, so the loop writes nothing; in
`prk_stencil_pointer` it writes to a garbage address. The first
component is at offset 0 in both layouts, which is why it works.
The view-convert also copies 24 bytes from beyond the rank-1 descriptor
of `b` into the component.

**Workaround:** none in the library (the accessor gets a pointer to the
object and cannot know which layout the caller used). In a program,
use allocatable components as receive buffers instead of pointer
components (`prk_stencil_packed.f90` does this and passes).
