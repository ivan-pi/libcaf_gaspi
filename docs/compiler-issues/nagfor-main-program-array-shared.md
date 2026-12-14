# NAG: main-program arrays larger than 64 KiB are shared by all images

- **Affects:** NAG Fortran 7.2 (build 7225), `-coarray` (Co-SMP: images are threads)
- **Found by:** `tests/fortran/collectives.f90` (seen as wrong `CO_SUM`
  results) and the [coarray_examples](https://github.com/vmagnin/coarray_examples)
  Buddhabrot program (2026-12-14)
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-main-program-array-shared.f90`](reproducers/nagfor-main-program-array-shared.f90)

**Cross-check (2 and 3 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | PASS | |
| gfortran 16.2 + OpenCoarrays 2.11.0 | not run | |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | FAIL | wrong result |

A non-coarray array declared in the main program is one object shared by
all images once it is larger than 64 KiB (16384 default integers
work, 16385 do not). Every image sees the values the last image wrote.
Each image must have its own copy: "Each image has its own ... set of
data objects" (F2023 5.3.4). Smaller arrays, module variables,
`SAVE` variables of procedures, local arrays of procedures and
allocatable arrays are not affected.

```fortran
integer :: big(16385)
big = this_image()
sync all
print *, this_image(), big(1)   ! the same value on every image
```

Collectives on such an array then combine the shared copy with itself,
so `CO_SUM` of a 100000-element `real(real64)` main-program array gives
wrong sums, which is how `tests/fortran/collectives.f90` and the
OpenCoarrays `co_sum` test first showed it. In the Buddhabrot program
every image accumulates into the same 1000x1000 pixel array, so the
picture and `CO_SUM` total are wrong from 2 images on.

**Workaround:** declare the array `allocatable`, or in a module or
procedure. Nothing is needed in libcaf_gaspi.
