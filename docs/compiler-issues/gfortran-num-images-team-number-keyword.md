# gfortran: the TEAM= and TEAM_NUMBER= keywords of NUM_IMAGES and IMAGE_INDEX are rejected

- **Affects:** gfortran 16.2
- **Found by:** `tests/fortran/teams.f90`; the other keywords by `teams_advanced.f90`, a coarray rewrite of `tests/team.c` from [pmodels/oshmpi](https://github.com/pmodels/oshmpi) (commit ee5cf11, BSD-3-Clause, Copyright UChicago Argonne, LLC), one of the coarray test programs adapted from OpenSHMEM, BSP and MPI RMA tests and parallel kernels (2026-12-14)
- **Upstream:** not filed yet
- **Reproducers:** [`reproducers/gfortran-num-images-team-number-keyword.f90`](reproducers/gfortran-num-images-team-number-keyword.f90), [`reproducers/gfortran-team-keywords.f90`](reproducers/gfortran-team-keywords.f90)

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

The other team keywords fail the same way: `NUM_IMAGES (TEAM=t)`,
`IMAGE_INDEX (x, sub, TEAM=t)` and `IMAGE_INDEX (x, sub, TEAM_NUMBER=n)`
("Cannot find keyword named 'team'" / "'team_number'"); F2023 16.9.107
and 16.9.156 name both arguments. `THIS_IMAGE (TEAM=t)` is accepted.
ifx 2026.1 and nagfor 7.2 compile all of them.

**Workaround:** pass the argument by position, `NUM_IMAGES (n)`,
`NUM_IMAGES (t)`, `IMAGE_INDEX (x, sub, t)`. With that change
`teams_advanced.f90` passes with libcaf_gaspi on 1 to 4 images.
