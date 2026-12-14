# NAG: two zero-size collectives in a row hang

- **Affects:** NAG Fortran 7.2 (build 7225). libcaf_shmem and OpenCoarrays
  fail for another reason: they do not support character CO_MAX/CO_MIN.
- **Found by:** `tests/fortran/collectives_more_types.f90`
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-zero-size-collectives.f90`](reproducers/nagfor-zero-size-collectives.f90)

**Cross-check:**

| gfortran+libcaf_gaspi | gfortran+libcaf_shmem | gfortran+OpenCoarrays | ifx 2026.1 | nagfor 7.2 |
|---|---|---|---|---|
| pass | fail (runtime error) | fail (runtime error) | pass | fail (hang) |

Two collective calls on zero-size arrays, one after the other, hang.

**Workaround:** none needed in libcaf_gaspi.
