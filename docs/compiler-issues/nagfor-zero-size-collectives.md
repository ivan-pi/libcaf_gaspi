# NAG: two zero-size collectives in a row hang

- **Affects:** NAG Fortran 7.2 (build 7225). libcaf_shmem and OpenCoarrays
  fail for another reason: they do not support character CO_MAX/CO_MIN.
- **Found by:** `tests/fortran/collectives_more_types.f90`
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-zero-size-collectives.f90`](reproducers/nagfor-zero-size-collectives.f90)

**Cross-check:**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | FAIL | runtime error |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | runtime error |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | FAIL | hang |

Two collective calls on zero-size arrays, one after the other, hang.

**Workaround:** none needed in libcaf_gaspi.
