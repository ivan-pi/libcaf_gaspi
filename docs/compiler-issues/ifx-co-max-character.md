# ifx: CO_MAX and CO_MIN leave a character argument unchanged

- **Affects:** Intel ifx 2026.1.0. libcaf_shmem and OpenCoarrays
  fail too: they do not support character CO_MAX/CO_MIN.
- **Found by:** `tests/fortran/collectives_more_types.f90`
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/ifx-co-max-character.f90`](reproducers/ifx-co-max-character.f90)

**Cross-check:**

| gfortran+libcaf_gaspi | gfortran+libcaf_shmem | gfortran+OpenCoarrays | ifx 2026.1 | nagfor 7.2 |
|---|---|---|---|---|
| pass | fail (runtime error) | fail (runtime error) | fail (wrong result) | pass |

`CO_MAX` and `CO_MIN` on a character variable return without changing
it. F2023 16.9.53 and 16.9.54 allow character arguments.

**Workaround:** none needed in libcaf_gaspi.
