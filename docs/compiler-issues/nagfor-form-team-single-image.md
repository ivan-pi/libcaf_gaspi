# NAG: FORM TEAM is not available with one image

- **Affects:** NAG Fortran 7.2 (build 7225)
- **Found by:** `tests/fortran/teams.f90` with 1 image
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-form-team-single-image.f90`](reproducers/nagfor-form-team-single-image.f90)

Run with one image, FORM TEAM stops with "FORM TEAM is not available in
single image mode". The standard has no such restriction.

**Workaround:** none needed in libcaf_gaspi.
