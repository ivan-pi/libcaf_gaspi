# gfortran: `NUM_IMAGES (TEAM_NUMBER=n)` is rejected

- **Affects:** gfortran 16.2
- **Found by:** `tests/fortran/teams.f90`
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-num-images-team-number-keyword.f90`](reproducers/gfortran-num-images-team-number-keyword.f90)

**Cross-check:**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | FAIL | compile error |
| gfortran 16.2 + libcaf_shmem | FAIL | compile error |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | compile error |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

`NUM_IMAGES (TEAM_NUMBER=n)` fails at compile time with "Cannot find
keyword named 'team_number'". F2023 16.9.156 names the argument
`TEAM_NUMBER`.

**Workaround:** pass it by position, `NUM_IMAGES (n)`.
