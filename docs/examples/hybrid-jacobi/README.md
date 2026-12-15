# Hybrid GASPI + coarray Jacobi examples

GPI-2 built with `--with-mpi` runs in a *mixed mode*: MPI starts the
processes and is initialised first, GASPI then picks up the same ranks,
and both APIs can be used in one program. libcaf_gaspi allows the same
with coarrays in place of MPI, because every image is a GASPI rank. Two
programs solve the same linear system with the Jacobi method to show
both directions:

| Program | Main program | Iterations in | Files |
|---|---|---|---|
| `jacobi_fortran_main` | Fortran (coarrays) | GASPI, C++ | `fortran_main.f90`, `jacobi_gaspi.cc` |
| `jacobi_gaspi_main` | C++ (GASPI) | coarrays, Fortran | `gaspi_main.cc`, `caf_runtime.h`, `cfi_view.h`, `jacobi_coarray.f90` |

They are adapted from the MPI + GPI-2 Jacobi example in:

- T. Rotaru, *Best Practice Guide for Writing GASPI - MPI Interoperable
  Programs*, version 1.0, INTERTWinE project (H2020 grant 671602),
  June 2016.
- R. Machado, T. Rotaru, M. Rahn, V. Bartsch, *Guide to Porting MPI
  Applications to GPI-2*, EPiGRAM project (FP7 grant 610598),
  February 2016.

## Problem

A x = b with A symmetric and strictly diagonally dominant
(a_ij = 1/(1+|i-j|), a_ii = twice the sum of the off-diagonal terms of
row i) and b = A·(1, …, 1), so the exact solution is all ones. Rows are
distributed in contiguous blocks; every image keeps a full copy of x.
Each block of A is an nrows × n column-major array, in Fortran and in
C++ alike, indexed by global row number (`a(lo:hi, n)` in Fortran, an
accessor lambda `a (i, j)` in C++). In scenario 1 every image builds
its own rows; in scenario 2 rank 0 builds the system and scatters it
with GASPI, as the guide does with MPI. Each iteration computes the
image's block of the new x and sends it to all other images. Both programs stop when the largest change of any
component is below 1e-12 (42 iterations for the default n = 480) and
check that the error is below 1e-9.

## Scenario 1: Fortran main program, GASPI section

`fortran_main.f90` is an ordinary coarray program. It broadcasts the
start vector with `CO_BROADCAST` (the guide's `MPI_Bcast`), calls the C++
function `jacobi_gaspi` through `BIND(C)`, and checks the result with
`CO_MAX`. `jacobi_gaspi.cc` follows sections 4.4-4.5 of the guide:

- **Segments.** The caller's `x` and `xnew` become two segments with
  `gaspi_segment_use`, so there is no copy into or out of GASPI memory.
  IDs come from `gaspi_segment_avail_local`: libcaf_gaspi creates all of
  its segments during start-up, so every image gets the same ID.
- **Queue.** Its own queue from `gaspi_queue_create`.
- **Communication.** `gaspi_write_notify` of the local block into the
  other images' "to" segment, notification ID = sender's rank; then
  `gaspi_notify_waitsome` / `gaspi_notify_reset` on all ranks, first
  come first served. The segments swap roles each iteration (double
  buffering), so no barrier is needed: an image can run at most one
  iteration ahead.
- **Convergence.** The notification value is `2·(iteration+1) + c`,
  where c = 1 if the sender's block has converged. Every image thus
  learns the global decision from the notifications it waits for anyway,
  with no extra reduction, and all images stop after the same
  iteration. The iteration number is also checked on receipt.
- **Clean-up.** `gaspi_wait` on the queue, then delete the queue and
  the segments (local operations; no peer writes any more).

## Scenario 2: GASPI main program, coarray section

`gaspi_main.cc` is an ordinary GASPI program in C++ that hands the
iterations to a coarray procedure:

- **Start-up.** `gaspi_proc_init`, `gaspi_proc_rank`, `gaspi_proc_num`;
  one segment (ID 0) and queue 0, as in any GASPI program. Before
  `gaspi_proc_init` it calls `caf_gaspi_configure` (`libcaf_gaspi.h`,
  callable from C and Fortran), which applies the port range that
  `cafrun` chose for the job, so that several jobs can share a host.
- **Distribution (GASPI).** Rank 0 builds the whole system in its
  segment, as the column-major blocks of all ranks one after another,
  and sends every other rank its block of A, the right-hand sides and
  the start vector with one `gaspi_write_list_notify` (the guide's
  `MPI_Scatterv` and `MPI_Bcast`). The other ranks wait for that
  notification. Segment sizes differ per rank (rank 0 holds everything).
- **Iterations (coarrays).** A block holding a `caf::runtime` object
  (`caf_runtime.h`) is the coarray section: its constructor calls
  `_gfortran_caf_init`, its destructor `_gfortran_caf_finalize`.
  libcaf_gaspi finds GASPI initialised and uses it, the way GPI-2 uses
  MPI in mixed mode. Inside, `jacobi_coarray` (`jacobi_coarray.f90`,
  standard Fortran 2018 with `BIND(C)`) works directly on the GASPI
  segment's memory. Its dummies are assumed-shape arrays, so the C++
  side wraps A (rank 2), b and x in a small `cfi::view<T, Rank>` class
  template (`cfi_view.h`, a trimmed-down `Fcpp::cdesc` from
  [fcpp](https://github.com/ivan-pi/fcpp)) that builds the C descriptor
  with `CFI_establish` (`ISO_Fortran_binding.h`) and converts to
  `CFI_cdesc_t *`. A deduction guide takes the type from the pointer
  and the rank from the number of extents: `cfi::view av (a, nrows, n)`.
  `jacobi_coarray` puts its block into the other images' copy with a
  coindexed assignment, then runs `SYNC ALL` and `CO_MAX` of the local
  change. A two-column coarray `buf(n, 2)[*]` provides the double buffering, so one
  `SYNC ALL` per iteration is enough.
- **Check (GASPI).** `gaspi_allreduce` (`GASPI_OP_MAX`) of the error on
  each rank's rows.
- **Shutdown.** `gaspi_segment_delete`, `gaspi_proc_term`.

`caf_runtime.h` is part of the example, not of libcaf_gaspi's API. It
keeps the `_gfortran_caf_*` calls (the calls a gfortran main program
makes itself) in one class, `caf::runtime`. Any runtime with gfortran's
coarray ABI can be linked instead; a runtime with another ABI (e.g.
PRIF) needs only another version of this header.

A gfortran main program also calls `_gfortran_set_args` and
`_gfortran_set_options` (libgfortran, not the coarray ABI). The example
does not need them; call `_gfortran_set_args (argc, argv)` too if the
Fortran section uses `GET_COMMAND_ARGUMENT`.

Link with `gfortran` (or add `-lgfortran`): the Fortran section and
libcaf_gaspi need libgfortran.

## Rules for mixing

**Who initialises GASPI.** Either side may. If GASPI is not initialised
when the coarray runtime starts (`_gfortran_caf_init`, or earlier when a
static coarray is registered from a constructor), libcaf_gaspi
initialises it and terminates it at the end of the program, as in
scenario 1. If it is (`gaspi_initialized`), libcaf_gaspi uses it as it
is, as in scenario 2: it creates its segments and two queues next to the
program's, and `_gfortran_caf_finalize` deletes them again and leaves
GASPI running. A `STOP` in the coarray section ends the program and
terminates GASPI; if only some images execute it, the others end the
program (exit status 0) when they reach the end of the section, since
the GASPI part cannot go on without those ranks. `ERROR STOP` ends all
ranks.

- **One coarray section per process.** Start the coarray runtime on
  all ranks of `GASPI_GROUP_ALL`, once: after `_gfortran_caf_finalize`
  it cannot be started again (libcaf_gaspi stops with an error), as
  gfortran registers static coarrays only once, before `main`. To
  alternate GASPI and coarray phases, keep one `caf::runtime` alive
  across all of them and call the GASPI code inside it.
- GASPI rank = initial-team image index − 1. Call GASPI code that uses
  `GASPI_GROUP_ALL` from all images of the initial team (not inside
  `CHANGE TEAM`).
- Before the coarray runtime starts, the program must have created the
  same segment IDs on every rank: libcaf_gaspi takes the lowest free IDs
  and stops with an error if they differ between ranks. Create segments
  and queues of your own with `gaspi_segment_avail_local` and
  `gaspi_queue_create` while the coarray runtime runs (scenario 1).
- GPI-2 numbers queues in creation order and `gaspi_queue_delete`
  gives back the last number: delete queues in the reverse order of
  creation, and those created during the coarray section before it ends.
- Leave passive communication to the runtime: its progress thread
  receives all passive messages.
- GPI-2 is thread safe, and the runtime's progress thread does not
  take part in collectives, so GASPI barriers and collectives from the
  main thread are fine.
- Coarray and GASPI accesses must not target the same memory without
  synchronisation in between: a coarray image control statement does
  not wait for GASPI writes, and GASPI notifications say nothing about
  coarray segments.
- A program that initialises GASPI itself needs a launcher: `cafrun`
  or `gaspi_run` (libcaf_gaspi's single-image start without a launcher
  only works when it initialises GASPI).

## Build and run

The examples are built with the tests (`BUILD_TESTING`, on by default)
and run by `ctest -L example`. By hand, after installing libcaf_gaspi:

```bash
cafrun -n 4 build/bin/jacobi_fortran_main      # optional argument: n
cafrun -n 4 build/bin/jacobi_gaspi_main 1000
```

Output (`jacobi_fortran_main`, then `jacobi_gaspi_main`; the kernels
round differently, so the last digit of the error may differ):

```
n = 480, images = 4, iterations = 42, max error =  2.29E-13
n = 480, images = 4, iterations = 42, max error =  2.28e-13
```
