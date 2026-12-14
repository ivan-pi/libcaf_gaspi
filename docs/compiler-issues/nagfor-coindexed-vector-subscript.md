# NAG: compiler panic on a coindexed reference with a vector subscript

- **Affects:** NAG Fortran 7.2 (build 7225)
- **Found by:** `tests/fortran/get_put_array.f90`, `tests/fortran/callback_crossed.f90`
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-coindexed-vector-subscript.f90`](reproducers/nagfor-coindexed-vector-subscript.f90)

**Cross-check:**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | PASS | |
| gfortran 16.2 + OpenCoarrays 2.11.0 | PASS | |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | FAIL | ICE |

A coindexed reference with a vector subscript, such as `a(idx)[img]`,
stops the compiler with "Panic: evcoindexed with bad N_COINDEXED parent".

**Workaround:** none needed in libcaf_gaspi.
