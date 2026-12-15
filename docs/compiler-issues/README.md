# Compiler issues

Problems in compilers and test suites found while building and testing
libcaf_gaspi: one file per issue, with the symptom, the affected
versions, the libcaf_gaspi workaround and the upstream report, if filed.
Minimal programs are in [`reproducers/`](reproducers/).

ifx and NAG issues were found by cross-checking the tests with those
compilers; their reproducers are reduced from the failing tests. Where
libcaf_shmem (GCC's own library) differs from libcaf_gaspi, see
[`../shmem-differences.md`](../shmem-differences.md).

The reproducers were run on 2026-12-14 with gfortran 16.2 (libcaf_gaspi,
libcaf_shmem, and OpenCoarrays 2.11.0 on Intel MPI), ifx 2026.1 and nagfor
7.2; each file has a cross-check table with PASS, FAIL or "not run" per
compiler and runtime. That OpenCoarrays build has no failed-image support.
A FAIL comment is one of:

- **compile error:** the compiler rejects valid code with a diagnostic;
- **ICE:** the compiler crashes (internal compiler error or panic);
- **runtime error:** the program compiles but stops with an error
  message from the runtime (unsupported feature or a diagnostic);
- **crash:** the program dies with a signal (e.g. SIGSEGV);
- **hang:** the program does not finish within 60 s;
- **wrong result:** the program runs to the end, but a check fails;
- **no diagnostic:** the compiler accepts an invalid program (where
  the reproducer is invalid, PASS means the compiler rejects it).

## gfortran 16.2

- [ATOMIC_CAS with expressions as COMPARE and NEW crashes](gfortran-atomic-cas-expressions.md)
- [Components allocated by assignment are registered as coarrays](gfortran-caf-alloc-type-components.md)
- [Coindexed access to a scalar `class(t)` coarray dummy goes to the wrong image](gfortran-class-dummy-cobound.md)
- [CO_BROADCAST of allocatable components passes a descriptor with uninitialised span and offset](gfortran-co-broadcast-alloc-comp-span.md)
- [CO_BROADCAST does not (re)allocate allocatable components](gfortran-co-broadcast-alloc-comp.md)
- [Two CO_BROADCAST calls on a type with an allocatable component ICE](gfortran-co-broadcast-ice.md)
- [Coindexed reference with a variable subscript to an allocatable coarray in a BLOCK ICEs](gfortran-block-coarray-coindex-ice.md)
- [Coindexed read from an assumed-shape coarray dummy crashes in the getter](gfortran-coindexed-get-assumed-shape.md)
- [Coindexed substring as an rvalue does not compile](gfortran-coindexed-substring-rvalue.md)
- [An internal WRITE to a coindexed variable is lost](gfortran-coindexed-internal-write.md)
- [Let the coarray library use one-sided RMA for simple coindexed accesses](gfortran-direct-rma-proposal.md)
- [The library gets no descriptor at END TEAM or MOVE_ALLOC](gfortran-end-team-descriptor.md)
- [A section of an allocatable coarray dummy with variable bounds ICEs](gfortran-alloc-coarray-dummy-section-ice.md)
- [A coindexed write to a module coarray ICEs or does not link](gfortran-module-coarray-put-ice.md)
- [An allocatable component of a nested component of a coarray is never registered](gfortran-nested-alloc-component.md)
- [MODULE PROCEDURE rejects a dummy procedure whose interface is BIND(C)](gfortran-modproc-bindc-dummy.md)
- [A derived-type name is accepted in a MODULE PROCEDURE statement](gfortran-module-procedure-type-name.md)
- [The TEAM= and TEAM_NUMBER= keywords of NUM_IMAGES and IMAGE_INDEX are rejected](gfortran-num-images-team-number-keyword.md)
- [A coindexed write through the second pointer component of a coarray is lost or crashes](gfortran-pointer-component-put.md)
- [Nested submodule loses BIND(C) of C_FUNPTR read from the parent's .smod](gfortran-smod-c-funptr-bindc.md)
- [libcaf_shmem: CO_REDUCE with a COMPLEX operation gives a wrong result](gfortran-shmem-co-reduce-complex.md)
- [libcaf_shmem, OpenCoarrays: an image that reached END PROGRAM does not count as stopped](gfortran-shmem-end-program-stopped-image.md)
- [libcaf_shmem: STOP on some images and END PROGRAM on the others hangs](gfortran-shmem-stop-end-program-hang.md)
- [libcaf_shmem: crashes at start-up when its shared heap cannot be mapped](gfortran-shmem-mmap-failed.md)
- [libcaf_shmem: coindexed access through a pointer component crashes](gfortran-shmem-pointer-component.md)
- [ISO_FORTRAN_ENV has no STAT_UNLOCKED_FAILED_IMAGE](gfortran-stat-unlocked-failed-image.md)

## Intel ifx 2026.1

- [OpenMP WORKSHARE plus a coindexed read in one procedure ICEs](ifx-openmp-workshare-coindexed-ice.md)
- [CO_MAX and CO_MIN leave a character argument unchanged](ifx-co-max-character.md)
- [A coindexed component is accepted as a pointer target](ifx-coindexed-data-target.md)
- [An internal WRITE to a coindexed variable is lost](ifx-coindexed-internal-write.md)
- [CO_REDUCE with a COMPLEX operation gives a wrong result](ifx-co-reduce-complex.md)
- [CO_REDUCE on INTEGER(INT64) combines only the low 32 bits](ifx-co-reduce-int64.md)
- [`FAIL IMAGE` after a logical IF is rejected](ifx-fail-image-logical-if.md)
- [LOCK of a lock held by a failed image gives the wrong STAT](ifx-lock-failed-holder.md)
- [A run-time error in a coarray program gives exit status 0](ifx-runtime-error-exit-status.md)

## NAG Fortran 7.2

- [A scalar assigned to an array component of a coarray: the generated C does not compile](nagfor-coarray-component-scalar-assign.md)
- [Main-program arrays larger than 64 KiB are shared by all images](nagfor-main-program-array-shared.md)
- [The compiler hangs on SELECT TYPE of an ASSOCIATE name defined in a pure procedure](nagfor-pure-associate-select-type-hang.md)
- [Compiler panic on a coindexed reference with a vector subscript](nagfor-coindexed-vector-subscript.md)
- [Compiler panic on a coindexed section of a coarray component](nagfor-coarray-component-section.md)
- [Intermittent crash with a coarray component on one image](nagfor-coarray-component-crash.md)
- [Collectives with STAT= hang after an image has failed](nagfor-collectives-failed-image-hang.md)
- [Coindexed read from a failed image gives STAT zero](nagfor-failed-image-coindexed-stat.md)
- [FORM TEAM and GET_TEAM are not available with one image](nagfor-form-team-single-image.md)
- [Repeated non-repeatable RANDOM_INIT gives the same seed](nagfor-random-init-repeat.md)
- [Assigning an integer to a real coarray of rank 2 or more sets only the first column](nagfor-real-coarray-integer-assign.md)
- [Two zero-size collectives in a row hang](nagfor-zero-size-collectives.md)

## OpenCoarrays 2.11.0 tests

- [`duplicate_syncimages` checks a status for a program error that need not be detected](opencoarrays-duplicate-syncimages.md)
- [`image_fail_and_stopped_images_test_1` races with normal termination of the other images](opencoarrays-stopped-images-race.md)
- [`teams_num_images` and `teams_this_image` pass a child team to NUM_IMAGES and THIS_IMAGE](opencoarrays-teams-child-team-query.md)

## Not yet reduced

Seen in GCC 16.2's coarray testsuite, unverified beyond the failing check:

- ifx: wrong results on strided and negative-stride coindexed sections
  (`get_array`, `send_array`, `sendget_array`); wrong `LCOBOUND` for a
  `class(t) :: x(:)[4,2:*]` dummy (`poly_run_1`); internal compiler
  errors on `co_reduce_string.f90` and `codimension.f90`.
- NAG: panics on `associate_1.f90`, `scalar_alloc_1.f90`,
  `get_with_fn_parameter.f90` and `coarray_40.f90`; bad generated C for
  `image_status_2.f08`, `lib_realloc_1.f90`, `pr85510.f90`,
  `registering_1.f90` and `coarray_allocate_4.f08`.
- NAG, in local coarray test programs (2026-12-14): `hash_table` (SIGBUS), `npb_mg` and `alltoall`
  (SIGSEGV) crash with one image; `coarray_alloc` fails a check with 2
  and 4 images; `stopped_image` hangs with 4 images. All pass with
  gfortran + libcaf_gaspi and with ifx.
- ifx and NAG both reject `LCOBOUND(b%a%i)` in `subobject_1.f90`,
  although F2023 5.4.7 p6 makes `b%a%i` a coarray.
