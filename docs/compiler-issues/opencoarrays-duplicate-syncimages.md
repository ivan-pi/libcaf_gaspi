# OpenCoarrays: `duplicate_syncimages` checks a status for a program error that need not be detected

- **Affects:** OpenCoarrays 2.11.0 test suite (`src/tests`)
- **Found by:** running the tests with gfortran 16.2 (libcaf_gaspi and
  libcaf_shmem), ifx 2026.1 and NAG 7.2
- **Upstream:** not filed yet (draft GitHub issue for
  sourceryinstitute/OpenCoarrays below)
- **Workaround:** none; libcaf_gaspi follows the standard here, so the
  test fails with it (as with ifx or NAG).

**Title:** `duplicate_syncimages`: repeated values in a SYNC IMAGES image set are not an error condition

File: `src/tests/unit/sync/duplicate_syncimages.f90`.

Image 1 executes

```fortran
array = [5, 6, 7, 5]
sync images(array, stat=stat)
if (stat == 3) then; print *, "Test passed." ...
```

11.7.4 p1: "If image-set is an array expression, the value of each element
shall be positive and not greater than the number of images in the current
team, and there shall be no repeated values." This is a requirement on the
program, not an error condition with a defined STAT value (11.7.11 lists
the conditions that set STAT=). A program with repeated values does not
conform, and a processor may do anything; the value 3 is the private
`STAT_DUP_SYNC_IMAGES` code of libcaf. The test also assumes at least 7
images and that images 5, 6 and 7 never execute a matching SYNC IMAGES.

It fails with ifx, NAG and libcaf_gaspi, which all ignore the duplicate.

**Suggested fix:** drop the test, or mark it as a check of an OpenCoarrays
extension (diagnosing a non-conforming program) rather than of the
standard.
