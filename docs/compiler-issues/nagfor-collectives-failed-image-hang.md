# NAG: collectives with STAT= hang after an image has failed

- **Affects:** NAG Fortran 7.2 (build 7225). ifx and libcaf_shmem also
  hang; only libcaf_gaspi passes.
- **Found by:** `tests/fortran/collective_failed.f90`
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-collectives-failed-image-hang.f90`](reproducers/nagfor-collectives-failed-image-hang.f90)

**Cross-check:**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | FAIL | hang |
| gfortran 16.2 + OpenCoarrays 2.11.0 | not run | no failed-image support in this build |
| ifx 2026.1 | FAIL | hang |
| nagfor 7.2 | FAIL | hang |

When an image of the team has failed, `CO_SUM (x, stat=st)` hangs.
F2023 16.6 requires the collective to complete with `STAT_FAILED_IMAGE`.

**Workaround:** none needed in libcaf_gaspi.
