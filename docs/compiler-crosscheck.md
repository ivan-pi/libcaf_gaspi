# Cross-check with ifx and NAG

The unit tests in `tests/fortran`, the run tests of GCC 16.2's coarray
testsuite (`gfortran.dg/coarray/` and `gfortran.dg/coarray_*`) and the
OpenCoarrays 2.11.0 tests were built with two independent coarray
compilers and compared with gfortran 16.2 + libcaf_gaspi and
gfortran 16.2 + libcaf_shmem:

- Intel ifx 2026.1.0, `-coarray=shared`, run with `FOR_COARRAY_NUM_IMAGES`.
  The program starts `mpiexec.hydra -genv I_MPI_DEVICE shm -genv
  I_MPI_FALLBACK disable`, so the images are processes of Intel MPI
  2021.18 on its shared-memory transport, all on one node.
- NAG Fortran 7.2 (build 7225), `-coarray` (Co-SMP mode), run with
  `NAGFORTRAN_NUM_IMAGES`. The images are threads of one process.

Image counts: 1, 2, 4 and 7 (as CTest) for `tests/fortran`; 1, 2 and 8
for the GCC tests; the counts OpenCoarrays' CMake file gives for its
tests. All runs were on one 8-core machine.

Where results differ, the standard (F2023, J3/24-007) decides which side
is wrong. ifx sets `STAT_FAILED_IMAGE` to -15: a negative value means
the processor cannot detect failed images (16.10.2.28), so the
failed-image tests do not apply to ifx.

## Tests in tests/fortran that were wrong (fixed)

| Test | Problem | Fix |
|---|---|---|
| `alloc_dealloc`, `collectives`, `collectives_more_types`, `get_put_scalar`, `heap_exhausted`, `large_transfer` | Literal kind 8 (`real(8)`, `1000000000_8`, `real(x, 8)`). Kind values are processor dependent; NAG numbers kinds 1, 2, 3 and rejects 8. | `real64` / `int64` from `ISO_FORTRAN_ENV`. |
| `failed_holder` | `ATOMIC_ADD` and `ATOMIC_REF` on a default integer. ATOM must have kind `ATOMIC_INT_KIND` (16.9.20, 16.9.26); it is 64-bit in NAG. | `integer(atomic_int_kind) :: taken[*]`. |
| `teams` | `TEAM_NUMBER(odd_even)`, `NUM_IMAGES(odd_even)` and `THIS_IMAGE(odd_even)` before `CHANGE TEAM`: the TEAM argument must identify the current or an ancestor team (16.9.156, 16.9.207, 16.9.208), not a child team. The test also assumed that without `NEW_INDEX=` the images keep their parent order, which is processor dependent (11.7.9 p4). | Checks 1, 3 and 4 dropped (checks 5 to 7 inside `CHANGE TEAM` cover them); `NEW_INDEX=` given explicitly. |
| `critical_teams` | `total[1, team_number=-1]` inside `CHANGE TEAM`. In a child team `TEAM_NUMBER=` must name a sibling team (9.6 p3); -1 is the initial team, not a sibling. | `total[1, team=initial]` with `initial = get_team(initial_team)`. The test now also passes with libcaf_shmem, so its shmem runs are enabled. |

All tests still pass with libcaf_gaspi and libcaf_shmem (`ctest`: 175 of
175 enabled tests pass).

`access_failed` check 3 expected `STAT_STOPPED_IMAGE` from a coindexed
read of an image that has stopped. F2023 9.6 p6 defines only
`STAT_FAILED_IMAGE` or zero for an image selector, `STAT_STOPPED_IMAGE`
is only for statements that synchronise with the image (16.10.2.31), and
5.3.7 NOTE 2 says the data of a stopped image remain available. The test
now expects the read to succeed with STAT zero, and also writes to the
stopped image with and without STAT= (fixed together with the runtime,
below).

## Tests in tests/fortran that are not portable but left alone

- `failed_holder` hard-codes `STAT_UNLOCKED_FAILED_IMAGE = 6002` (the
  libcaf.h value) because gfortran 16 lacks the constant. Other
  compilers use other values (ifx 783, NAG 313).
- `heap_exhausted` checks for "heap" in ERRMSG, which is processor
  dependent; it is already marked `GASPI_ONLY`.

## libcaf_gaspi: access to a stopped image (fixed)

Since the failed/stopped-image work on 2026-12-12, a coindexed access to
an image that had initiated normal termination stopped the program
("coindexed access to a stopped image") or, with STAT=, returned
`STAT_STOPPED_IMAGE`. The standard keeps that data available (5.3.7
NOTE 2). A stopped image's progress thread keeps serving requests until
every image has terminated (`finalize_runtime` waits for all images
before `am_finalize`), so `am_call` now refuses only failed images. This
fixes tests that passed with earlier builds and with libcaf_shmem, ifx
and NAG:

- GCC: `coarray/coindexed_3.f08`, `coarray/get_to_indirect_array.f90`
  (2 and 8 images);
- OpenCoarrays: `co_reduce-factorial`, `co_reduce-factorial-int8`,
  `co_reduce-factorial-int64`, `co_reduce_res_im`, `hello_multiverse`,
  `syncall`, `syncimages`, `issue-700-allow-multiple-scalar-dim-array-gets`.

## Compiler bugs found by the unit tests

| Compiler | Test | Bug |
|---|---|---|
| ifx | `fail_image`, `access_failed`, `collective_failed`, `failed_atomics`, `barrier_failed` | `if (cond) fail image` is rejected (error #6343). FAIL IMAGE is an action statement (R515) and may follow a logical IF. |
| ifx | `collectives_more_types` | `CO_MAX`/`CO_MIN` on a character variable leave it unchanged (16.9.53, 16.9.54 allow character). |
| ifx | `failed_holder` | LOCK of a lock held by a failed image gives `STAT_LOCKED_OTHER_IMAGE` instead of `STAT_UNLOCKED_FAILED_IMAGE` (11.7.10); moot since ifx does not detect failed images. |
| NAG | `collectives` | `CO_SUM` of a 100000-element real(real64) local array in the main program gives wrong sums (small and allocatable arrays are fine). |
| NAG | `collectives_more_types` | Two zero-size collectives in a row hang. |
| NAG | `random_init` | Repeated `RANDOM_INIT(.false., .false.)` gives the same seed; 16.9.167 case (iv) requires a new one. |
| NAG | `get_put_array`, `callback_crossed` | Compiler panic on a coindexed reference with a vector subscript ("evcoindexed with bad N_COINDEXED parent"). |
| NAG | `access_failed`, `failed_holder` | A coindexed read with STAT= from a failed image gives STAT zero, not `STAT_FAILED_IMAGE` (9.6 p6). |
| NAG | `collective_failed` | Collectives with STAT= hang when an image has failed (16.6 requires `STAT_FAILED_IMAGE`). |
| NAG | `teams` (1 image) | "FORM TEAM is not available in single image mode". |
| NAG | `fail_image`, `failed_atomics`, `barrier_failed` | Not bugs: all checks pass, but NAG ends the run with status 2 when an image failed. The exit status is processor dependent. |

## GCC coarray testsuite

Run tests only, with 1, 2 and 8 images. The `gfortran.dg/coarray_*`
tests are mostly written for `-fcoarray=single` or `-lcaf_single` and
fail with more than one image on every setup; they say nothing about the
libraries.

Tests whose own code is not portable (gfortran-specific):

- `allocate_errgmsg.f90`: compares ERRMSG with gfortran's exact text.
- `sizeof_1.f90`: uses the `SIZEOF` extension.
- `coarray_allocated.f90`: `ALLOCATED(a[1])`, rejected by both ifx and
  NAG (a coindexed object as the argument; doubtful under 16.9.11).
- `coindexed_5.f90`, `codimension.f90`, `atomic_2.f90` (IAND of int64
  and default integer), `codimension_3.f90`: rejected by NAG and/or ifx
  for reasons that look like real constraint violations; not analysed
  further.

Compiler bugs seen (unverified beyond the failing check): ifx gives
wrong results on strided/negative-stride coindexed sections
(`get_array`, `send_array`, `sendget_array`), wrong `LCOBOUND` for a
`class(t) :: x(:)[4,2:*]` dummy (`poly_run_1`), and has internal
compiler errors on `co_reduce_string.f90` and `codimension.f90`. NAG
panics on `associate_1.f90`, `scalar_alloc_1.f90`,
`get_with_fn_parameter.f90` and `coarray_40.f90`, generates bad C for
`image_status_2.f08`, `lib_realloc_1.f90`, `pr85510.f90`,
`registering_1.f90` and `coarray_allocate_4.f08`, and wrongly rejects
`STAT=` in `a[1, team=team, stat=s]` (`coindexed_3.f08`,
`coarray_stat_2.f90`). ifx and NAG both reject `LCOBOUND(b%a%i)` in
`subobject_1.f90`, although 5.4.7 p6 makes `b%a%i` a coarray
(no allocatable or pointer component selection after `b%a`).

## OpenCoarrays 2.11.0

Draft issues for the tests that are at fault are collected in
`compiler-issues/`.

Besides the stopped-image regression above:

- `teams_num_images` and `teams_this_image` call `NUM_IMAGES(team)` and
  `THIS_IMAGE(team)` with a child team before `CHANGE TEAM`, and
  `NUM_IMAGES(team_number)` with a child team number from the initial
  team. Both are non-conforming (16.9.156, 16.9.208); ifx and NAG
  reject them at run time. Same mistake as our `teams` test had.
- `image_fail_and_stopped_images_test_1` lets images reach END PROGRAM
  while others still call `STOPPED_IMAGES()`, which may then report more
  than the one image the test expects (16.9.199). Fails with
  libcaf_gaspi and ifx.
- `duplicate_syncimages` fails with libcaf_gaspi, ifx and NAG: the image
  list contains repeated values, which 11.7.4 p1 forbids, so a
  processor need not report it.
- `co_broadcast_allocatable_components` is the known gfortran bug (see
  `shmem-differences.md`); ifx and NAG pass it.
- `co_sum` and `random_init` fail with NAG (the NAG bugs above).
- `teams_coindexed`, `test_teams_1`, `co_reduce`, `co_reduce_string`
  and `co_broadcast_derived_type` do not compile with either ifx or NAG;
  ifx does not compile the failed-image tests (`fail image` after a
  logical IF, as above).

## Applications

Coarray applications and tutorial programs were built with gfortran
16.2 (libcaf_gaspi and libcaf_shmem), ifx 2026.1 and nagfor 7.2 and run
on one 8-core machine (2026-12-14):

| Application | Runs | libcaf_gaspi | libcaf_shmem | ifx | nagfor |
|---|---|---|---|---|---|
| [coarray-collectives](https://github.com/nncarlson/coarray-collectives) c2d40a5 | `co_sum_scan` test, 1-5, 7, 8 images | PASS | PASS | PASS | PASS |
| [coarray-halo-exchange](https://github.com/nncarlson/coarray-halo-exchange) 5343c4a | methods 1, 1a, 1b, 2, 3, 4 on `debug` and B0/B1 data, 1, 2, 4, 8 images | PASS | crash from 2 images | PASS | PASS |
| [index-map](https://github.com/nncarlson/index-map) 5e46cb9, CAF backend | 6 tests, `assert`, 3 examples (`NZ = 33`, compared with the serial result), 1-5, 8 images | PASS except 3 test bugs | crash or hang from 2 images | same 3 test bugs | same 3 test bugs |
| [coarray_examples](https://github.com/vmagnin/coarray_examples) 18b8e3f (Buddhabrot, 10^7 samples, `CO_SUM` total checked against the sum of local totals) | 1-4, 8 images | PASS | PASS | PASS | FAIL (NAG bug and 2 app problems) |
| [coarray_fortran_intel_tutorial](https://github.com/Beliavsky/coarray_fortran_intel_tutorial) b94f9e7 (`mcpi`, 2.4*10^7 trials) | 1-4, 8 images | PASS | PASS | PASS | PASS |
| [coarray-tutorial](https://github.com/tkoenig1/coarray-tutorial) 0380f1a (the 20 example programs in `tutorial.md`) | 1-4, 8 images | 2 FAIL (gfortran bug); LOCK example race (tutorial bug) | PASS | 2 FAIL (ifx bug); LOCK example race (tutorial bug) | PASS |
| [CloverLeaf_CAF_buffers](https://github.com/UK-MAC/CloverLeaf_CAF_buffers) f691407 (96x96 and 960x960 `bm_short` decks, final field summary compared) | 1-4 images | PASS after app fixes and a gfortran ICE workaround (bit-identical to libcaf_shmem) | PASS (same) | PASS (same) | PASS (same) |
| [matcha](https://github.com/BerkeleyLab/matcha) 98a670d (fpm; test suite, `matcha`, `diffusion`, `heat-equation`) | 1, 2, 4 images | PASS after app fixes and a gfortran workaround | PASS (same) | PASS | 1 test FAIL, crash on 4 images (not investigated) |
| [cofortran](https://github.com/takuya4880/cofortran) 34421cd (2-D MHD, 120x80 cells to t = 5; final fields compared on the global grid) | 1x1, 2x1, 2x2 images | PASS after a race fix (bit-identical across decompositions and to libcaf_shmem) | PASS (same) | PASS (agrees to 3e-12) with OpenMP off (ifx ICE) | PASS (agrees to 3e-12) |
| [MHD-3dmlw](https://github.com/takuya4880/MHD-3dmlw) c31fdb8 (3-D MHD, 48x12x48 cells to t = 1) | 1x1x1, 2x1x1, 1x2x1, 1x1x2 images | PASS (bit-identical across decompositions and to libcaf_shmem) | PASS (same) | PASS (agrees to 7e-12) | does not compile (NAG bug) |
| CASUP 5 (Cellular Automata library for SUPercomputers; library without its MPI, HDF5 and NetCDF modules; 41 of its tests that need none of them, boxes cut to at most 64^3 cells per image) | 1, 2, 4 images | PASS after gfortran ICE workarounds | PASS | PASS after an app race fix (hung before) | PASS after app fixes |
| University of Bristol coarray course 1.8 (BSD-3-Clause; the 18 solution and complete example programs, Laplace and edge solvers compared bit for bit with the serial result, 200 iterations, pi series to 2^24) | 1, 2, 4 images | PASS | `8term` hangs from 2 images ([report](compiler-issues/gfortran-shmem-stop-end-program-hang.md)) | PASS | PASS |
| [komahanb/coarray-fortran](https://github.com/komahanb/coarray-fortran) 813e766 (6 programs: norm, mat-vec, CG on a 400-point Poisson system, small tests; sizes reduced from up to 5 GB per image) | 1, 2, 4 images | PASS after app fixes and a gfortran ICE workaround | PASS (same) | PASS (same) | PASS (same, `-kind=byte`) |

The Bristol course solution for CO_REDUCE uses the pre-standard keyword
`operator=`; with the Fortran 2018 name `operation=` it passes
everywhere. The course programs also pass with gfortran + OpenCoarrays
2.11.0. Running them showed that ifx exits with status 0 after a
run-time error in a coarray program
([report](compiler-issues/ifx-runtime-error-exit-status.md)).

komahanb/coarray-fortran needed these application fixes: the CG driver
reads the matrix from image 1 before image 1 has assembled it (its
`sync all` is commented out; with 2 or more images every compiler gives
NaN), and so does the small `test.f90`; `reduce.f90` uses the
pre-standard `operator=` keyword of CO_REDUCE and never defines its
function result; and a generic interface lists a type name as a module
procedure ([gfortran accepts it](compiler-issues/gfortran-module-procedure-type-name.md),
ifx and NAG reject it). The CG driver also needed its coarrays moved
out of a BLOCK ([gfortran ICE](compiler-issues/gfortran-block-coarray-coindex-ice.md)).

The libcaf_shmem failures are
[`compiler-issues/gfortran-shmem-pointer-component.md`](compiler-issues/gfortran-shmem-pointer-component.md):
both applications read and write remote data as `box[i]%data(k)`, where
`data` is a pointer component that points at local memory. The index-map
test bugs (an owned off-process index in `localize` on 1 image; int8
overflow in the rank-4 `collate` and `distribute` cases from 7 images)
fail identically with all three compilers; an upstream issue is drafted
but not filed.

With NAG the Buddhabrot program (1) stops on floating overflow, because
it iterates diverging sequences 200 times and NAG traps overflow by
default (`-ieee=full` avoids it), (2) cannot write its 3 MB PPM row as
one formatted record ("Buffer overflow on output"; the record length
limit is processor dependent, so the program should use stream access),
and (3) from 2 images sums the wrong pixel array:
[`compiler-issues/nagfor-main-program-array-shared.md`](compiler-issues/nagfor-main-program-array-shared.md).

In the coarray tutorial, the two greeting programs do an internal WRITE
to a coindexed variable (`write (unit=greetings[you], ...)`); gfortran
and ifx lose the write
([`compiler-issues/gfortran-coindexed-internal-write.md`](compiler-issues/gfortran-coindexed-internal-write.md)).
The LOCK example prints `i[1]` on image 1 without synchronizing after
the other images' updates, so it may print a partial product (seen
with libcaf_gaspi and ifx); with a `SYNC ALL` before the print all
compilers give n!. The error-handling fragment is incomplete (no `END`,
tests `stat` instead of `sync_stat`) and was run in corrected form.

CloverLeaf_CAF_buffers needed four application fixes: `-cpp` (the
`.f90` files use `#ifdef`; without it both branches of each
`LOCAL_SYNC` block compile); `CO_SUM(value, total, result_image=1)`,
`CO_MIN(value, minimum)` and `CO_MAX(value, maximum)` written as if the
second argument were a result variable (it is `RESULT_IMAGE`; for
`CO_MAX(error, maximum)` this even compiles); the nonstandard
`CALL FLUSH` (as `FLUSH` statements it flushed a unit after closing it);
and `IACHAR(l(i:))` with a length-500 argument (NAG stops). gfortran then
hit [`compiler-issues/gfortran-module-coarray-put-ice.md`](compiler-issues/gfortran-module-coarray-put-ice.md)
on the halo-exchange puts, worked around with a helper taking the module
coarray as a dummy. Its built-in `test_problem 1` reference value does
not match any shipped deck, so results were compared between compilers
and image counts instead: the kinetic energy agrees to 13 digits
everywhere.

matcha needed the same gfortran workaround (its halo puts go to a
submodule coarray and fail to link), a fix to its Julienne 2.4.0
dependency (`CO_BROADCAST` of a deferred-length character that is
unallocated on all images but 1; 16.9.54 requires A to have the same
type parameters on every image, and libcaf_gaspi stops with a
diagnostic), a `SYNC ALL` in the `heat-equation` example (an image
overwrote its neighbour's halo while the neighbour could still be reading
it, so results depended on timing and differed between runtimes; with the
fix gfortran with both libraries, ifx and NAG agree), and for NAG an
`impure` on an elemental function that passes an `INTENT(IN)` dummy to
`C_LOC` (C1599).

cofortran has a data race in its boundary exchange: `periodicbc`
copies whole columns of the x neighbours, including their corner ghost
cells, while those neighbours are still filling them (physical boundary
conditions and the z exchange), so results changed from run to run with
gfortran (both libraries) and NAG, by up to 1e-3 relative. Two `SYNC ALL`
(after the physical boundary conditions and between the x and z
exchanges) make every decomposition bit-identical. It also calls
`omp_set_num_threads` unconditionally (now `!$`-guarded, so it builds
without OpenMP). ifx ICEs on `detdt.f90` with `-qopenmp`
([`compiler-issues/ifx-openmp-workshare-coindexed-ice.md`](compiler-issues/ifx-openmp-workshare-coindexed-ice.md)).

MHD-3dmlw calls the nonstandard `SYSTEM` (now `EXECUTE_COMMAND_LINE`).
On grids much coarser than intended (24x8x24) the solution becomes NaN
after a few steps and the time loop never ends, since `t > tend` is
never true for NaN. NAG cannot compile it
([`compiler-issues/nagfor-coarray-component-scalar-assign.md`](compiler-issues/nagfor-coarray-component-scalar-assign.md)).
Under `ulimit -v 2G`, libcaf_shmem crashes at start-up
([`compiler-issues/gfortran-shmem-mmap-failed.md`](compiler-issues/gfortran-shmem-mmap-failed.md))
and ifx (Intel MPI) hangs; libcaf_gaspi runs.

CASUP 5 hit a gfortran ICE in three places
([`compiler-issues/gfortran-alloc-coarray-dummy-section-ice.md`](compiler-issues/gfortran-alloc-coarray-dummy-section-ice.md)),
worked around with local copies; for NAG it needed `IEEE_IS_NAN` instead
of the nonstandard `ISNAN` and `EXECUTE_COMMAND_LINE` instead of `SYSTEM`
in the tests. `cgca_redand` (logical AND across images) has a data race:
every image reads `z[1]` after the final `SYNC ALL`, while image 1 may
already overwrite it in the next call. In `cgca_sld2` some images then
saw the next iteration's result and left the loop, and ifx hung in the
coarray deallocation; one `SYNC ALL` after the read fixes it. `testABU`
has a format with `I0` for a real value. The tests skipped are the
Ising tests (they need CASUP's MPI halo module) and `testABK` (CrayPat
calls). The solidification and cleavage runs use random numbers,
so they were checked by their own consistency checks and by the final
state (a single nucleus leaves every cell in grain 1).

All applications above were also run with gfortran 16.2 + OpenCoarrays
2.11.0 (`libcaf_mpi` on Intel MPI 2021.11, shared-memory transport), on 1
to 4 images (coarray-collectives up to 8), with the application fixes
applied. Everything passes: halo-exchange and index-map (including the
pointer-component exchanges that crash libcaf_shmem), CloverLeaf, matcha,
cofortran and MHD-3dmlw give results bit-identical to libcaf_gaspi; the
41 CASUP tests, the Buddhabrot (`CO_SUM` check) and `mcpi` use random
numbers and pass their checks; the komahanb/coarray-fortran programs
agree with libcaf_gaspi (CG converges in the same 401 iterations). The only failures are the two tutorial programs hit by the
gfortran internal-WRITE bug
([`compiler-issues/gfortran-coindexed-internal-write.md`](compiler-issues/gfortran-coindexed-internal-write.md)).
No new OpenCoarrays bug turned up. Under `ulimit -v 2G` Intel MPI cannot
start, so those runs went without the limit.

The installed `libcaf_gaspi.so` had no RUNPATH to GPI-2, so programs
built with the installed `caf` failed to start unless `LD_LIBRARY_PATH`
named the GPI-2 library directory; fixed by
`CMAKE_INSTALL_RPATH_USE_LINK_PATH`.
