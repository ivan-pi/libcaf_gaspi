# libcaf_shmem, OpenCoarrays: an image that reached END PROGRAM does not count as stopped

- **Affects:** gfortran 16.2 + libcaf_shmem; gfortran 16.2 + OpenCoarrays 2.11.0
- **Found by:** an external coarray test suite run locally, 2026-12-14
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-shmem-end-program-stopped-image.f90`](reproducers/gfortran-shmem-end-program-stopped-image.f90)

**Cross-check (2 and 3 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | FAIL | wrong result (SYNC ALL gives STAT 0); SYNC IMAGES alone hangs |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | wrong result (SYNC ALL gives STAT 0) |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

Image 1 reaches `END PROGRAM` at once; a second later the other images
execute `SYNC ALL (STAT=st)` and `SYNC IMAGES (1, STAT=st)`. Executing
an end-program-stmt initiates normal termination (F2023 5.3.3), so
image 1 is a stopped image and both statements must give
`STAT_STOPPED_IMAGE` (F2023 11.7.11). libcaf_shmem and OpenCoarrays
complete `SYNC ALL` with STAT 0 instead. Without the `SYNC ALL`,
libcaf_shmem's `SYNC IMAGES (1, STAT=st)` waits for image 1 forever.

The same program with an explicit `STOP` on image 1 passes with
libcaf_shmem, so the library marks an image stopped in
`_gfortran_caf_stop_numeric` but not in `_gfortran_caf_finalize`, which
is what gfortran calls at the end of the main program.

**Workaround:** none needed in libcaf_gaspi. Programs can end with an
explicit `STOP`.
