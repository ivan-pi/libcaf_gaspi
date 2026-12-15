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
| `jacobi_gaspi_main` | C++ (GASPI) | coarrays, Fortran | `gaspi_main.cc`, `caf_runtime.h`, `jacobi_coarray.f90` |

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
In scenario 1 every image builds its own rows; in scenario 2 rank 0
builds the system and scatters it with GASPI, as the guide does with
MPI. Each
iteration computes the image's block of the new x and sends it to all
other images. Both programs stop when the largest change of any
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

`gaspi_main.cc` is a GASPI program in C++ that hands the iterations to a
coarray procedure:

- **Start-up.** Creating a `caf::runtime` object (`caf_runtime.h`) as
  the first statement of `main` takes the place of `gaspi_proc_init`,
  just as `MPI_Init` comes before `gaspi_proc_init` in the guide. It
  calls `_gfortran_caf_init`, which starts the coarray runtime and
  GASPI. The program then checks `gaspi_initialized` (a GPI-2
  extension), so that a coarray runtime without GASPI gives a clear
  error. From then on the program uses GASPI as usual: `gaspi_proc_rank`,
  `gaspi_proc_num`, its own segment and queue.
- **Distribution (GASPI).** Rank 0 builds the whole system in its
  segment and sends every other rank its rows of A, their right-hand
  sides and the start vector with one `gaspi_write_list_notify` (the
  guide's `MPI_Scatterv` and `MPI_Bcast`). The other ranks wait for that
  notification. Segment sizes differ per rank (rank 0 holds everything).
- **Iterations (coarrays).** `jacobi_coarray` (`jacobi_coarray.f90`,
  standard Fortran 2018 with `BIND(C)`) works directly on the segment's
  memory. Its dummies are assumed-shape arrays, so the C++ side
  describes A (rank 2), b and x with `CFI_establish`
  (`ISO_Fortran_binding.h`) and passes `CFI_cdesc_t` pointers. It puts its block into the other images' copy with a
  coindexed assignment, then runs `SYNC ALL` and `CO_MAX` of the local
  change. A two-column coarray `buf(n, 2)[*]` provides the double
  buffering, so one `SYNC ALL` per iteration is enough.
- **Check (GASPI).** `gaspi_allreduce` (`GASPI_OP_MAX`) of the error on
  each rank's rows.
- **Shutdown.** The destructor of `caf::runtime`, which runs last at
  the end of `main` (on every return path), takes the place of
  `gaspi_proc_term`. It calls `_gfortran_caf_finalize`, which waits for
  all images, like the end of a Fortran main program, and terminates
  GASPI.

`caf_runtime.h` is part of the example, not of libcaf_gaspi's API. It
keeps the `_gfortran_caf_*` calls (the calls a gfortran main program
makes itself) in one place: `caf::runtime`, `caf::this_image`,
`caf::num_images` and `caf::error_stop`. Any runtime with gfortran's
coarray ABI can be linked instead; a runtime with another ABI (e.g.
PRIF) needs only another version of this header.

A gfortran main program also calls `_gfortran_set_args` and
`_gfortran_set_options` (libgfortran, not the coarray ABI). The example
does not need them; call `_gfortran_set_args (argc, argv)` too if the
Fortran section uses `GET_COMMAND_ARGUMENT`.

Link with `gfortran` (or add `-lgfortran`): the Fortran section and
libcaf_gaspi need libgfortran.

## Rules for mixing

Same idea as the guide's "initialise MPI before GASPI": **the coarray
runtime owns GASPI.**

- Do not call `gaspi_proc_init` or `gaspi_proc_term`. libcaf_gaspi
  initialises GASPI in `_gfortran_caf_init` (or earlier, when a static
  coarray is registered from a constructor) and terminates it at the end
  of the program. Initialising GASPI first is not supported: the
  runtime then fails with `gaspi_config_set (config) failed: Invalid
  function after initialization`, or with `GASPI_ERR_INITED` outside
  `cafrun`.
- GASPI rank = initial-team image index − 1. Call GASPI sections that
  use `GASPI_GROUP_ALL` from all images of the initial team (not inside
  `CHANGE TEAM`).
- Leave segments 0-6, queues 0 and 1 and passive communication to the
  runtime: create your own segments and queues as above.
- GPI-2 is thread safe, and the runtime's progress thread does not
  take part in collectives, so GASPI barriers and collectives from the
  main thread are fine.
- Coarray and GASPI accesses must not target the same memory without
  synchronisation in between: a coarray image control statement does
  not wait for GASPI writes, and GASPI notifications say nothing about
  coarray segments.

## Build and run

The examples are built with the tests (`BUILD_TESTING`, on by default)
and run by `ctest -L example`. By hand, after installing libcaf_gaspi:

```bash
cafrun -n 4 build/bin/jacobi_fortran_main      # optional argument: n
cafrun -n 4 build/bin/jacobi_gaspi_main 1000
```

Output (both programs):

```
n = 480, images = 4, iterations = 42, max error =  2.28E-13
```
