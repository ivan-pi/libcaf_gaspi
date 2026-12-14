# PRIF tests

Programs for `libprif_gaspi` (`-DCAF_GASPI_PRIF=ON`), run with `cafrun`:

- `locks_notify.f90` calls `prif_*` directly (LOCK / UNLOCK, CRITICAL,
  put with NOTIFY), since no compiler lowers these to PRIF yet. Build it
  with any Fortran compiler against the `prif` module of the build.
- `stopped_image.f90` calls `prif_get` / `prif_put` on an image that has
  stopped, which must succeed (F2023 5.3.7, NOTE 2); same build.
- `coindexed.f90` and `teams.f90` are ordinary coarray programs for a
  compiler that lowers coarrays to PRIF, e.g.
  `lfortran --coarray=true --separate-compilation`.

Caffeine's PRIF test suite: `tests/caffeine/build-caffeine-tests.sh -p
BUILD_DIR`. Its `prif_stop` / `prif_error_stop` tests launch Caffeine's
example programs through fpm and fail without them.
