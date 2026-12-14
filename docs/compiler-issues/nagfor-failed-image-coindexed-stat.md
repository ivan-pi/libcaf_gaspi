# NAG: coindexed read from a failed image gives STAT zero

- **Affects:** NAG Fortran 7.2 (build 7225). libcaf_shmem also fails.
- **Found by:** `tests/fortran/access_failed.f90`, `tests/fortran/failed_holder.f90`
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-failed-image-coindexed-stat.f90`](reproducers/nagfor-failed-image-coindexed-stat.f90)

**Cross-check:**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | FAIL | wrong result |
| gfortran 16.2 + OpenCoarrays 2.11.0 | not run | no failed-image support in this build |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | FAIL | wrong result |

A coindexed read with `STAT=` in the image selector from a failed image
sets STAT to zero. F2023 9.6 p6 requires `STAT_FAILED_IMAGE`.

**Workaround:** none needed in libcaf_gaspi.
