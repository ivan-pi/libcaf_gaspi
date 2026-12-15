# ifx: a run-time error in a coarray program gives exit status 0

- **Affects:** Intel ifx 2026.1 (`-coarray=shared`)
- **Found by:** the `9laplace` example of the University of Bristol coarray course (BSD-3-Clause), run without its command-line argument, 2026-12-14
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/ifx-runtime-error-exit-status.f90`](reproducers/ifx-runtime-error-exit-status.f90)

**Cross-check (1, 2 and 4 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | exit status 2 |
| gfortran 16.2 + libcaf_shmem | PASS on 1 image | hang from 2 images (see [`../shmem-differences.md`](../shmem-differences.md), `error_stop`) |
| gfortran 16.2 + OpenCoarrays 2.11.0 | PASS | exit status 2 or 255 |
| ifx 2026.1 | FAIL | wrong result (exit status 0) |
| nagfor 7.2 | PASS | exit status 134 (SIGABRT) |

PASS means the run ends with a nonzero exit status. Image 1 reads
`'abc'` with format `(i3)`; ifx prints "forrtl: severe (64): input
conversion error" and error termination follows, but the program
exits with status 0, also on one image. The same program compiled
without `-coarray` exits with 64, and `ERROR STOP 3` in a coarray
program exits with 3. The exit status is processor dependent, but a
zero status after an error makes failures invisible to scripts and
test harnesses (CTest, `make`).

**Workaround:** check the output for `forrtl: severe`, or use `IOSTAT=`
and `ERROR STOP` explicitly.
