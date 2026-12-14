# NAG: compiler panic on a coindexed reference with a vector subscript

- **Affects:** NAG Fortran 7.2 (build 7225)
- **Found by:** `tests/fortran/get_put_array.f90`, `tests/fortran/callback_crossed.f90`
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-coindexed-vector-subscript.f90`](reproducers/nagfor-coindexed-vector-subscript.f90)

A coindexed reference with a vector subscript, such as `a(idx)[img]`,
stops the compiler with "Panic: evcoindexed with bad N_COINDEXED parent".

**Workaround:** none needed in libcaf_gaspi.
