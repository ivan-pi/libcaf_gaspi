# NAG: two zero-size collectives in a row hang

- **Affects:** NAG Fortran 7.2 (build 7225)
- **Found by:** `tests/fortran/collectives_more_types.f90`
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-zero-size-collectives.f90`](reproducers/nagfor-zero-size-collectives.f90)

Two collective calls on zero-size arrays, one after the other, hang.

**Workaround:** none needed in libcaf_gaspi.
