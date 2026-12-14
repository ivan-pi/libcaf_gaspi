# NAG: STAT= together with TEAM= in an image selector is rejected

- **Affects:** NAG Fortran 7.2 (build 7225)
- **Found by:** GCC testsuite `coarray/coindexed_3.f08`, `coarray_stat_2.f90`
- **Upstream:** not reported yet

NAG rejects `a[1, team=team, stat=s]`. F2023 9.6 allows TEAM= and STAT= together
in an image selector (each may appear at most once).

**Workaround:** none needed in libcaf_gaspi.
