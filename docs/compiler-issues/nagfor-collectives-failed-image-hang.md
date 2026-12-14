# NAG: collectives with STAT= hang after an image has failed

- **Affects:** NAG Fortran 7.2 (build 7225). ifx and libcaf_shmem also
  hang; only libcaf_gaspi passes.
- **Found by:** `tests/fortran/collective_failed.f90`
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-collectives-failed-image-hang.f90`](reproducers/nagfor-collectives-failed-image-hang.f90)

**Cross-check:**

| gfortran+libcaf_gaspi | gfortran+libcaf_shmem | gfortran+OpenCoarrays | ifx 2026.1 | nagfor 7.2 |
|---|---|---|---|---|
| pass | fail (hang) | n/a | fail (hang) | fail (hang) |

When an image of the team has failed, `CO_SUM (x, stat=st)` hangs.
F2023 16.6 requires the collective to complete with `STAT_FAILED_IMAGE`.

**Workaround:** none needed in libcaf_gaspi.
