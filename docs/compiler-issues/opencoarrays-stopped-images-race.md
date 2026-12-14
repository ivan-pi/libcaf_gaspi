# OpenCoarrays: `image_fail_and_stopped_images_test_1` races with normal termination of the other images

- **Affects:** OpenCoarrays 2.11.0 test suite (`src/tests`)
- **Found by:** running the tests with gfortran 16.2 (libcaf_gaspi and
  libcaf_shmem), ifx 2026.1 and NAG 7.2
- **Upstream:** not filed yet (draft GitHub issue for
  sourceryinstitute/OpenCoarrays below)
- **Workaround:** none; libcaf_gaspi follows the standard here, so the
  test fails with it (as with ifx or NAG).

**Title:** `image_fail_and_stopped_images_test_1`: STOPPED_IMAGES may also report images that reached END PROGRAM

File: `src/tests/unit/fail_images/image_fail_and_stopped_images_test_1.f90`.

```fortran
sync all
if (me == 2) stop 0
sync all (STAT=stat)
simages = stopped_images()
if (size(simages) /= 1) error stop "stopped_images()'s size should be one."
```

After the second `SYNC ALL`, nothing keeps the images together: a fast
image reaches `END PROGRAM` and initiates normal termination while a slower
one is still about to call `STOPPED_IMAGES()`. 16.9.199: the result
contains "the image indices of the images in the specified team that have
initiated normal termination" known to the invoking image, so the slower
image can legitimately see 2 or more stopped images, and the test fails
depending on timing. It failed in our runs with libcaf_gaspi and ifx on
4 images.

**Suggested fix:** let the surviving images synchronise once more after
the check, so that no survivor terminates while another is still checking:

```fortran
simages = stopped_images()
if (size(simages) /= 1) error stop ...
sync images ([1, (i, i = 3, np)])
```
