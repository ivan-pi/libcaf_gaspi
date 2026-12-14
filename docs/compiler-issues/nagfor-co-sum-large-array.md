# NAG: CO_SUM of a large local real(real64) array gives wrong sums

- **Affects:** NAG Fortran 7.2 (build 7225), `-coarray`
- **Found by:** `tests/fortran/collectives.f90`
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-co-sum-large-array.f90`](reproducers/nagfor-co-sum-large-array.f90)

**Cross-check:**

| gfortran+libcaf_gaspi | gfortran+libcaf_shmem | gfortran+OpenCoarrays | ifx 2026.1 | nagfor 7.2 |
|---|---|---|---|---|
| pass | pass | pass | pass | fail (wrong result) |

`CO_SUM` of a 100000-element `real(real64)` local array in the main
program gives wrong sums. Small arrays and allocatable arrays are fine.
The OpenCoarrays `co_sum` test also fails with NAG.

**Workaround:** none needed in libcaf_gaspi.
