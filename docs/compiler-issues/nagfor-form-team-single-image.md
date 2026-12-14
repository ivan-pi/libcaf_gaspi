# NAG: FORM TEAM and GET_TEAM are not available with one image

- **Affects:** NAG Fortran 7.2 (build 7225)
- **Found by:** `tests/fortran/teams.f90` with 1 image; GCC testsuite
  `coarray/coindexed_3.f08` with 1 image
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-form-team-single-image.f90`](reproducers/nagfor-form-team-single-image.f90),
  [`reproducers/nagfor-get-team-single-image.f90`](reproducers/nagfor-get-team-single-image.f90)

**Cross-check:**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | PASS | |
| gfortran 16.2 + OpenCoarrays 2.11.0 | PASS | |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | FAIL | runtime error |

Both reproducers, 1 image.

Run with one image, FORM TEAM stops with "FORM TEAM is not available in
single image mode", and GET_TEAM with "GET_TEAM is not available in single
image mode". The standard has no such restriction. With 2 images both work.

**Workaround:** none needed in libcaf_gaspi.
