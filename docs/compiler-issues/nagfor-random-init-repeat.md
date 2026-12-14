# NAG: repeated non-repeatable RANDOM_INIT gives the same seed

- **Affects:** NAG Fortran 7.2 (build 7225). GCC 16.2's libcaf_shmem (see
  [`../shmem-differences.md`](../shmem-differences.md)) and OpenCoarrays
  2.11.0 also fail.
- **Found by:** `tests/fortran/random_init.f90`; OpenCoarrays `random_init`
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-random-init-repeat.f90`](reproducers/nagfor-random-init-repeat.f90)

**Cross-check:**

| gfortran+libcaf_gaspi | gfortran+libcaf_shmem | gfortran+OpenCoarrays | ifx 2026.1 | nagfor 7.2 |
|---|---|---|---|---|
| pass | fail (wrong result) | fail (wrong result) | pass | fail (wrong result) |

Two calls of `RANDOM_INIT (.false., .false.)` give the same seed. F2023
16.9.167 case (iv) requires a processor-dependent seed that differs each
time.

**Workaround:** none needed in libcaf_gaspi.
