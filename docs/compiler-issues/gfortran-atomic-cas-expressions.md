# gfortran: ATOMIC_CAS with expressions as COMPARE and NEW crashes

- **Affects:** gfortran 16.2, with libcaf_shmem, libcaf_gaspi and OpenCoarrays
- **Found by:** `tests/fortran/atomics.f90`
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-atomic-cas-expressions.f90`](reproducers/gfortran-atomic-cas-expressions.f90)

**Cross-check:**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | FAIL | crash |
| gfortran 16.2 + libcaf_shmem | FAIL | crash |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | crash |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

`call atomic_cas (a[1], old, 100 * n, -me)` crashes at run time with
every library. With variables as COMPARE and NEW it works. The reproducer
converts COMPARE and NEW with `int(..., atomic_int_kind)`, so that it is valid
where ATOMIC_INT_KIND is not the default kind (64-bit in NAG).

**Workaround:** assign COMPARE and NEW to variables first, as `tests/fortran/atomics.f90` does.
