# gfortran: ATOMIC_CAS with expressions as COMPARE and NEW crashes

- **Affects:** gfortran 16.2, with libcaf_shmem and libcaf_gaspi
- **Found by:** `tests/fortran/atomics.f90`
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-atomic-cas-expressions.f90`](reproducers/gfortran-atomic-cas-expressions.f90)

`call atomic_cas (a[1], old, 100 * n, -me)` crashes at run time with
both libraries. With variables as COMPARE and NEW it works.

**Workaround:** assign COMPARE and NEW to variables first, as `tests/fortran/atomics.f90` does.
