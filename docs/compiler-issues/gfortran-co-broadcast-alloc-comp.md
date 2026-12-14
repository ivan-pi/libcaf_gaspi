# gfortran: CO_BROADCAST does not (re)allocate allocatable components

- **Affects:** gfortran 16.2
- **Found by:** `tests/fortran/broadcast_alloc_comp.f90`; OpenCoarrays
  `co_broadcast_allocatable_components` (ifx and NAG pass it)
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-co-broadcast-alloc-comp.f90`](reproducers/gfortran-co-broadcast-alloc-comp.f90)

**Cross-check:**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | FAIL | runtime error |
| gfortran 16.2 + libcaf_shmem | FAIL | crash |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | crash |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

libcaf_gaspi stops with its diagnostic (the workaround).

`CO_BROADCAST` of a derived type with allocatable components broadcasts
each component into the receiver's existing storage. It never allocates
or reallocates the components, as F2023 16.9.54 requires (A becomes
defined as if by intrinsic assignment). It only works when every image
already has the components allocated with the source's shapes and
lengths. libcaf_shmem then hangs or crashes.

**Workaround:** libcaf_gaspi checks the sizes and reports an error
instead of writing out of bounds. Programs must allocate the components
on all images first.
