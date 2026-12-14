# NAG: compiler panic on a coindexed section of a coarray component

- **Affects:** NAG Fortran 7.2 (build 7225)
- **Found by:** an external coarray test suite run locally, 2026-12-14 (while reducing [a crash](nagfor-coarray-component-crash.md))
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-coarray-component-section.f90`](reproducers/nagfor-coarray-component-section.f90)

**Cross-check (1, 2 and 3 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | PASS | |
| gfortran 16.2 + OpenCoarrays 2.11.0 | PASS | |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | FAIL | ICE |

An allocatable coarray component of a non-coarray variable, referenced
as a coindexed array section (`x%a(:,:)[1]`), stops the compiler with
"Panic: Do not know how to cosubscript this". A coindexed element
(`x%a(2,2)[1]`) compiles.

**Workaround:** copy element by element, or associate the component
with a local name first.
