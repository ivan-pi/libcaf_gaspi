# Differences from libcaf_shmem

The unit tests in `tests/fortran` run against both libcaf_gaspi and
GCC 16.2's `libcaf_shmem` (CTest labels `gaspi` and `shmem`). Where the
two libraries differ, the test is adjusted as follows.

| Test | libcaf_shmem 16.2 | Handling |
|---|---|---|
| `stop_code`, `error_stop` | The program exits with status 1 whenever an image fails, not with the `STOP`/`ERROR STOP` code. The exit status is processor dependent. | With shmem, any nonzero status passes. |
| `error_stop` (2 or more images) | When one image executes `ERROR STOP` while the others wait in `SYNC ALL`, the others never terminate and the run hangs. Fortran 2018 requires error termination of all images. | Disabled for shmem with 2 or more images. Worth reporting to GCC. |
| `locks_critical` | Locking a lock the image already holds does not set `STAT_LOCKED` (F2023 11.7.10), after which the run hangs. | Disabled for shmem. |
| `events` (2 or more images) | A coindexed write made before `EVENT POST` is sometimes not visible after the matching `EVENT WAIT`, although the post and wait order the two segments. | Disabled for shmem with 2 or more images. |
| `collectives_more_types` | `CO_SUM`, `CO_MIN` and `CO_MAX` support only integer and real(4/8); complex and character stop with "not available for type/kind combination". | libcaf_gaspi only. |
| `random_init` | `RANDOM_INIT (.true., .false.)` gives the images different seeds, and repeated `RANDOM_INIT (.false., .false.)` calls give the same seed; F2023 16.9.167 cases (ii) and (iv) require the opposite. | Disabled for shmem. |
| `teams` | A coindexed reference with `TEAM_NUMBER=` naming a sibling team stops with "requested team not found" (F2023 9.6 allows it), and a coarray allocated inside `CHANGE TEAM` is still allocated after `END TEAM` (F2023 11.1.5.2 requires its deallocation). | Disabled for shmem. |
| `fail_image`, `stopped_image` (2 or more images) | `FAILED_IMAGES` and `STOPPED_IMAGES` return bounds 1:n, which gfortran reads as one element too many (it expects 0:n-1). | Disabled for shmem with 2 or more images. |
| `large_transfer` | Intermittent segmentation fault (about 1 run in 3 under parallel `ctest`) with 40 MiB coindexed transfers on one image. | Disabled for shmem. |
| `heap_exhausted` | Has no fixed-size heap; a 1 TiB `ALLOCATE` succeeds lazily. | libcaf_gaspi only. |

## gfortran 16.2 bugs found so far

- A coindexed substring used as an rvalue (`name[i](1:5)`) fails to
  compile with "size of variable caf_res is too large".
  `derived_type_access.f90` avoids it.
- For a `class(t) :: x(:)[*]` dummy argument, `x(:)[n]` is sent to
  image `n + 1` (the generated code uses a lower cobound of 0). GCC's
  testsuite does not notice because it runs `dummy_3.f90` with 8 images
  where all images hold the same data; with 1 image both libcaf_shmem
  and libcaf_gaspi report an invalid image index.
- `NUM_IMAGES (TEAM_NUMBER=n)` with the keyword is rejected at compile
  time ("Cannot find keyword named 'team_number'"); positional
  `NUM_IMAGES (n)` works.
- `CO_BROADCAST` of a derived type with allocatable components
  broadcasts the components one by one into each receiver's own storage
  and never (re)allocates them, as F2023 16.9.54 requires. It only works
  when every image already has the components allocated with the
  source's shapes and lengths; libcaf_gaspi reports an error otherwise
  (libcaf_shmem hangs or crashes). OpenCoarrays'
  `co_broadcast_allocatable_components` hits this.
- Two `CO_BROADCAST` calls on a derived type with an allocatable
  component in one scope crash the compiler (internal compiler error in
  `gimplify_var_or_parm_decl`).
- `call atomic_cas (a[1], old, 100 * n, -me)`, with expressions as
  COMPARE and NEW, crashes with both libraries; with variables it works.
