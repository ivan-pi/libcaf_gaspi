# libcaf_shmem: STOP on some images and END PROGRAM on the others hangs

- **Affects:** gfortran 16.2 + libcaf_shmem (`-fcoarray=lib -lcaf_shmem`)
- **Found by:** the `8term` example of the University of Bristol coarray course (BSD-3-Clause), 2026-12-14
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-shmem-stop-end-program-hang.f90`](reproducers/gfortran-shmem-stop-end-program-hang.f90)

**Cross-check (1, 2 and 4 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | FAIL | hang from 2 images |
| gfortran 16.2 + OpenCoarrays 2.11.0 | PASS | |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

```fortran
program p
  if (this_image () == 1) stop
end program p
```

Image 1 prints `STOP` and the run never ends. Both `STOP` and reaching
`END PROGRAM` initiate normal termination (F2023 11.4, 5.3.3); each
image then waits until all images have initiated termination, and the
program ends (5.3.7). The run also ends normally when every image executes
`STOP`, or when none does; only the mix hangs.

This is the converse of
[an image that reached END PROGRAM does not count as stopped](gfortran-shmem-end-program-stopped-image.md):
gfortran calls `_gfortran_caf_stop_numeric` for `STOP` and
`_gfortran_caf_finalize` at `END PROGRAM`, and libcaf_shmem does not
treat the two as the same termination.

**Workaround:** end every image the same way, e.g. with an explicit
`STOP` before `END PROGRAM`.
