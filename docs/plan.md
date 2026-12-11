# Plan

Living summary of the development plan. Decisions so far:

- GPLv3 (or later) with the GCC Runtime Library Exception 3.1.
- C++20 in GNU style; clang-format (GNU), clang-tidy and pre-commit.
- CMake build; GCC >= 16 only (accessor-based coarray ABI).
- GPI-2 >= 1.8 with the TCP device for development on one machine;
  the libfabric `shm` provider later for performance.

## Key design points

- **Memory.** One GASPI segment per image holds a symmetric heap. Coarray
  allocation is collective and deterministic, so a coarray has the same
  offset on every image. Non-collective allocations (allocatable
  components) live in ordinary memory and are reached through accessors.
- **Remote access.** GCC 16 generates accessor functions for coindexed
  references that must run on the image owning the data. A progress
  thread per image serves requests (GASPI passive communication or a
  mailbox plus notifications) and replies with `gaspi_write_notify`. An
  RDMA fast path for contiguous data comes later.
- **Synchronisation.** `SYNC MEMORY` waits on all queues; `SYNC ALL` adds
  `gaspi_barrier`; `SYNC IMAGES` uses pairwise notification counters.
- **Atomics, locks, events** use 64-bit GASPI atomics on heap words.
- **Collectives.** `gaspi_allreduce` for small numeric cases, own
  tree-based algorithms otherwise.
- **Teams** map to GASPI groups; **failed images** use GPI-2 fault
  tolerance.

## Milestones

| | Scope | Status |
|---|---|---|
| M0 | Build scripts, CMake, `caf`/`cafrun`, all entry points present | done |
| M1 | init, finalize, image queries, `SYNC ALL`, `STOP`, `ERROR STOP` | done |
| M2 | Symmetric heap, register/deregister, `SYNC MEMORY` | done (local) |
| M3 | Accessors, active messages, get/send/transfer, `is_present` | next |
| M4 | `SYNC IMAGES`, critical, locks, events, atomics | |
| M5 | Collectives, `RANDOM_INIT` | |
| M6 | Teams | |
| M7 | Failed and stopped images | |
| M8 | Performance: libfabric shm, RDMA fast path, benchmarks | |

## Testing

1. Small self-checking Fortran programs (`tests/fortran`), run by CTest
   through `cafrun` with 1, 2, 4 and 7 images, each with a timeout.
2. The GCC testsuite (`gcc/testsuite/gfortran.dg/coarray`) compiled with
   `-fcoarray=lib` against this library, with an expected-failure list.
3. Differential runs against GCC's `libcaf_shmem`.
4. Later: Parallel Research Kernels for performance; CI on GitHub
   Actions with the TCP build.
