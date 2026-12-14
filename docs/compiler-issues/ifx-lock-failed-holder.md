# ifx: LOCK of a lock held by a failed image gives the wrong STAT

- **Affects:** Intel ifx 2026.1.0
- **Found by:** `tests/fortran/failed_holder.f90`
- **Upstream:** not reported yet (low priority)
- **Reproducer:** [`reproducers/ifx-lock-failed-holder.f90`](reproducers/ifx-lock-failed-holder.f90)

**Cross-check:**

| gfortran+libcaf_gaspi | gfortran+libcaf_shmem | gfortran+OpenCoarrays | ifx 2026.1 | nagfor 7.2 |
|---|---|---|---|---|
| pass | fail (hang) | n/a | fail (wrong result) | pass |

The gfortran columns use 6002 in place of `STAT_UNLOCKED_FAILED_IMAGE`; see
[gfortran-stat-unlocked-failed-image.md](gfortran-stat-unlocked-failed-image.md).

LOCK of a lock held by a failed image sets STAT=777
(`STAT_LOCKED_OTHER_IMAGE`) instead of `STAT_UNLOCKED_FAILED_IMAGE` (783 in
ifx; F2023 11.7.10). nagfor is correct. Moot in practice, since ifx does not
detect failed images.

**Workaround:** none needed in libcaf_gaspi.
