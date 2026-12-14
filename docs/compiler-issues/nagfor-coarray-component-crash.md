# NAG: intermittent crash with a coarray component on one image

- **Affects:** NAG Fortran 7.2 (build 7225)
- **Found by:** an external coarray test suite run locally, 2026-12-14
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-coarray-component-crash.f90`](reproducers/nagfor-coarray-component-crash.f90)

**Cross-check (1, 2 and 3 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | PASS | |
| gfortran 16.2 + OpenCoarrays 2.11.0 | PASS | |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | FAIL | crash (SIGSEGV) in about half of the runs with 1 image; 2 and 3 images pass |

A non-coarray variable `x` of a type with an allocatable coarray
component `a(:,:)[:]`: after `ALLOCATE (x%a(2,2)[*])`, an assignment,
`SYNC ALL` and a coindexed read `x%a(2,2)[1]`, the program sometimes
dies with SIGSEGV when it runs on a single image. The crash comes
after the last statement; nothing in the program is wrong.

**Workaround:** none known.
