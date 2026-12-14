# ifx: CO_MAX and CO_MIN leave a character argument unchanged

- **Affects:** Intel ifx 2026.1.0. libcaf_shmem and OpenCoarrays
  fail too: they do not support character CO_MAX/CO_MIN.
- **Found by:** `tests/fortran/collectives_more_types.f90`
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/ifx-co-max-character.f90`](reproducers/ifx-co-max-character.f90)

**Cross-check:**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | FAIL | runtime error |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | runtime error |
| ifx 2026.1 | FAIL | wrong result |
| nagfor 7.2 | PASS | |

`CO_MAX` and `CO_MIN` on a character variable return without changing
it. F2023 16.9.53 and 16.9.54 allow character arguments.

**Workaround:** none needed in libcaf_gaspi.
