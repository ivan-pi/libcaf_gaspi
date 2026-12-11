# Differences from libcaf_shmem

The unit tests in `tests/fortran` run against both libcaf_gaspi and
GCC 16.2's `libcaf_shmem` (CTest labels `gaspi` and `shmem`). Where the
two libraries differ, the test is adjusted as follows.

| Test | libcaf_shmem 16.2 | Handling |
|---|---|---|
| `stop_code`, `error_stop` | The program exits with status 1 whenever an image fails, not with the `STOP`/`ERROR STOP` code. The exit status is processor dependent. | With shmem, any nonzero status passes. |
| `error_stop` (2 or more images) | When one image executes `ERROR STOP` while the others wait in `SYNC ALL`, the others never terminate and the run hangs. Fortran 2018 requires error termination of all images. | Disabled for shmem with 2 or more images. Worth reporting to GCC. |
| `heap_exhausted` | Has no fixed-size heap; a 1 TiB `ALLOCATE` succeeds lazily. | libcaf_gaspi only. |

The tests also found a gfortran 16.2 bug: a coindexed substring used as
an rvalue (`name[i](1:5)`) fails to compile with "size of variable
caf_res is too large". `derived_type_access.f90` avoids it.
