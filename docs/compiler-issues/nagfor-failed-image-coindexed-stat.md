# NAG: coindexed read from a failed image gives STAT zero

- **Affects:** NAG Fortran 7.2 (build 7225)
- **Found by:** `tests/fortran/access_failed.f90`, `tests/fortran/failed_holder.f90`
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-failed-image-coindexed-stat.f90`](reproducers/nagfor-failed-image-coindexed-stat.f90)

A coindexed read with `STAT=` in the image selector from a failed image
sets STAT to zero. F2023 9.6 p6 requires `STAT_FAILED_IMAGE`.

**Workaround:** none needed in libcaf_gaspi.
