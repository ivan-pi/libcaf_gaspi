# Plan

Living summary of the development plan. Decisions so far:

- GPLv3 (or later) with the GCC Runtime Library Exception 3.1.
- C++20 in GNU style; clang-format (GNU), clang-tidy and pre-commit.
- CMake build; GCC >= 16 only (accessor-based coarray ABI).
- GPI-2 >= 1.8 with the TCP device for development on one machine.
- Scope: distributed (inter-node) communication. Parallelism inside an
  image is the user's (e.g. OpenMP); single-node runs are better served
  by GCC's `libcaf_shmem`. Single-node runs stay supported for
  development and testing, but are not a performance target.

## Key design points

- **Memory.** One GASPI segment per image holds a symmetric heap. Coarray
  allocation is collective and deterministic, so a coarray has the same
  offset on every image. Non-collective allocations (allocatable
  components) live in ordinary memory and are reached through accessors.
- **Remote access.** GCC 16 generates accessor functions for coindexed
  references that must run on the image owning the data. Each image runs
  a progress thread that blocks in `gaspi_passive_receive`. A request
  header travels by passive send; the target fetches the payload with
  `gaspi_read` from the caller's buffer segment, runs the accessor and
  writes the reply back with `gaspi_write_notify` (see `src/am.cc`,
  `src/rma.cc`). Requests and replies larger than the 16 MiB buffers travel in
  parts. An RDMA fast path for contiguous data comes later.
- **Synchronisation.** `SYNC MEMORY` waits on all queues; `SYNC ALL` adds
  `gaspi_barrier`; `SYNC IMAGES` uses pairwise notification counters.
- **Atomics, locks, events** use 64-bit GASPI atomics on heap words.
- **Collectives.** A binomial-tree allreduce over `gaspi_write_notify`
  (`src/collectives.cc`), chunked for large arrays; `CO_BROADCAST` is an
  allreduce that keeps the source's value. `gaspi_allreduce` could
  speed up small numeric cases later.
- **Teams** (`src/teams.cc`) record their members' ranks; image indices,
  barriers and collectives work over that list, so no GASPI groups are
  needed. Coarrays allocated in a team are freed at `END TEAM`, which
  keeps the symmetric heap consistent.
- **Failed and stopped images** (`src/status.cc`). Each image holds a
  status word per image, which an image sets on all others with GASPI
  atomics when it stops or executes `FAIL IMAGE`; images that die
  silently are found with `gaspi_proc_ping` while someone waits for
  them. `SYNC ALL` and `SYNC TEAM` are a dissemination barrier
  (log2 n rounds of GASPI notifications whose values carry a count and
  the stopped/failed status found so far); `SYNC IMAGES` is pairwise.
  Both stop waiting for such images and report `STAT_STOPPED_IMAGE` /
  `STAT_FAILED_IMAGE`. Normal termination waits on the status table.
  SYNC ALL costs about 15/40/120 µs on 2/4/8 images with the TCP device,
  no more than `gaspi_barrier`. Coindexed
  access to a stopped or failed image returns `STAT_STOPPED_IMAGE` /
  `STAT_FAILED_IMAGE` (or terminates without `STAT=`). Collectives
  carry a status word with every message, so a failure found anywhere
  in the tree reaches every survivor, which all return
  `STAT_FAILED_IMAGE`.

## Milestones

| | Scope | Status |
|---|---|---|
| M0 | Build scripts, CMake, `caf`/`cafrun`, all entry points present | done |
| M1 | init, finalize, image queries, `SYNC ALL`, `STOP`, `ERROR STOP` | done |
| M2 | Symmetric heap, register/deregister, `SYNC MEMORY` | done (local) |
| M3 | Accessors, active messages, get/send/transfer, `is_present` | done |
| M4 | `SYNC IMAGES`, critical, locks, events, atomics | done |
| M5 | Collectives, `RANDOM_INIT` | done |
| M6 | Teams | done |
| M7 | Failed and stopped images | done |
| M8 | Performance of inter-node communication | in progress |
| M9 | Introspection module `caf_gaspi_info` (optional) | done |

## PRIF (libprif_gaspi)

A PRIF 0.8 implementation on the same runtime; see [prif.md](prif.md).

| | Scope | Status |
|---|---|---|
| P1 | `prif` module, start-up, termination, image queries, SYNC, collectives | done |
| P2 | Coarray allocation, non-symmetric heap, queries, contiguous get / put | done |
| P3 | Strided access, notify, events, atomics, locks, CRITICAL | done |
| P4 | Teams, CO_REDUCE | done |
| P5 | CTest (`-L prif`, Caffeine's suite), CI, documentation | done |
| P0 | Split `src/` into a compiler-neutral core and the gfortran ABI | next |
| P6 | Performance: zero-copy puts, list transfers, registration cache | later |

## M9 (optional): introspection module

A small, non-portable Fortran module (`caf_gaspi_info`), built as a
separate library on top of libcaf_gaspi, with coarray-aware wrappers for
what GASPI/GPI-2 exposes. Not part of the coarray ABI. Done: `info/`,
built by default (`-DCAF_GASPI_INFO=OFF` leaves it out); compile with
`-I<prefix>/include/libcaf_gaspi` and link with `-lcaf_gaspi_info`.
Test: `tests/fortran/introspection.f90`.

- Topology: host name of an image, images sharing this image's node and
  this image's index among them (the GPI-2 machine file), NUMA socket
  (`gaspi_numa_socket`); all in image indices of the current team.
- Substrate: libcaf_gaspi and GPI-2 versions (`gaspi_version`), network
  device (`gaspi_network_type`: TCP, InfiniBand, libfabric), limits
  (segments, queues, notifications), and a one-line summary.

One module, no separate GASPI and GPI-2 layers (GPI-2 is the only GASPI
implementation), but each value says where it comes from: **GASPI**
(the specification's `gaspi_*` queries, which any implementation
answers), **GPI-2** (the implementation: `gaspi_version` is GPI-2's
version, the network device, the machine file and the
`gaspi_numa_socket` extension) or **libcaf_gaspi**. GPI-2 1.8 has no
GPU (GPUDirect) build option to report.
- Memory: symmetric heap size, bytes in use and high-water mark.

Not included: benchmarks (a separate driver program) and statistics
(possibly later, as an OMPT/MPI_T-style tools interface).

Interface (image indices of the current team):

| Procedure | Source | Returns |
|---|---|---|
| `caf_substrate()` | all | e.g. `GASPI 17.1 via GPI-2 1.8.0 (TCP)` |
| `caf_gaspi_specification` (constant) | GASPI | `17.1` (not queryable) |
| `caf_limits()` | GASPI | `caf_limits_type`: segments, queues, queue size, notifications, transfer sizes |
| `caf_gpi2_version()` | GPI-2 | `gaspi_version`, e.g. `1.8.0` |
| `caf_network()` | GPI-2 | `TCP`, `InfiniBand`, `RoCE` or `libfabric` |
| `caf_host_name([image])` | GPI-2 | host of an image, from the machine file |
| `caf_node_images()` | GPI-2 | images on this image's host, increasing |
| `caf_node_image_index()` | GPI-2 | this image's index in `caf_node_images()` |
| `caf_numa_socket()` | GPI-2 | `gaspi_numa_socket`, -1 if images are not bound |
| `caf_library_version()` | libcaf_gaspi | e.g. `0.1.0` |
| `caf_heap_size()`, `caf_heap_in_use()`, `caf_heap_high_water()` | libcaf_gaspi | bytes (`int64`) |

libcaf_gaspi exports the queries the module needs in
`include/caf_gaspi_query.h` (heap usage, GASPI values, current team's
ranks); that header is internal, not a stable interface. GPI-2 reads
the machine file only on its first rank: where the file is not
readable on other hosts, an image knows only its own host name, and
other images' names are blank and count as being on other nodes.

## Known limitations

- Whole-object coindexed access to a derived type with allocatable
  components (`t = s[2]`, `s[2] = t`) is not supported: the
  compiler-generated accessors pass pointers into the other image's
  memory, which only works where all images share one address space
  (libcaf_shmem). Component-wise access (`s[2]%v(i)`, `s[2]%v(:)`) works.
  Supporting it needs either compiler support (component-wise transfers,
  as for `CO_BROADCAST`) or mapping other images' memory locally (e.g. on
  one node through a shared-memory segment).
- `CO_BROADCAST` of such types works only if all images already have the
  components allocated with the source's shapes (gfortran 16 does not
  reallocate them); otherwise an error is reported.

## Performance backlog (M8)

Measured with `bench/cafgbs.f90` against the GPI-2 micro-benchmarks
(2 images):

1. RDMA fast path (direct `gaspi_write`/`gaspi_read` for plain coarray
   data): not possible with the accessor ABI, which never tells the
   library the remote address. Needs a gfortran change; see the draft
   proposal `docs/upstream-bugs/gfortran-direct-rma-proposal.md`
   (PR 9). An 8-byte put costs 30 µs on TCP (raw write 15 µs) and
   2.0 µs on libfabric shm (raw 0.4 µs).
2. Large transfers: fewer copies (PR 9). 512 KB put 72 µs on shm and
   145 µs on TCP (raw 41 and 65 µs).
3. Atomics: one network atomic per uncontended update (PR 9).
   Fetch-add 15 µs on TCP, 39 µs on shm (raw 13 and 34 µs).

Still open:

- Ideas from libcaf_shmem:
  - Local fast path: for coindexed access to the calling image, call the
    accessor in place instead of serialising a request (saves two
    copies).
  - Launcher-driven failure detection: when an image dies by a signal,
    `cafrun` signals the survivors, which mark it failed at once instead
    of after a 1–2 s ping.
- Batching; more GASPI queues.
- Out of scope (single-node performance, which `libcaf_shmem` covers):
  a node-local shared-memory heap mapped by all images of a node,
  node-local locks, events and barriers on process-shared futexes, and a
  libfabric `shm` build of GPI-2.
- Benchmark the collectives (later). Vectorise the local reduction step
  (`#pragma omp simd` or auto-vectorisation with `-march`), and use
  bandwidth-optimal algorithms for large arrays: reduce-scatter plus
  allgather (Rabenseifner) or a pipelined ring instead of the binomial
  tree.
- Strided packing: copy contiguous runs with one `memcpy` each. Optional
  experiment: non-temporal loads and stores (hard to exploit in
  practice).
- Keep the library single-threaded apart from the progress thread, so it
  does not compete with users' OpenMP.

## Runtime options

User-facing environment variables are kept to the minimum:
`CAF_GASPI_HEAP_SIZE` and `CAF_GASPI_DEBUG` (levels: 1 set-up and errors,
2 statistics and hang reports, 3 call tracing; only level 1 exists so
far). The number of images comes from `cafrun -n`; `CAF_GASPI_PORT` is
internal between `cafrun` and the library.

## Launcher

`cafrun -n N ./prog` starts the images itself instead of `gaspi_run`
(which discards the output of all but the first image), forwards
arguments, propagates the `ERROR STOP` code and reserves a free port
range so that several jobs can run on one host (needs the GPI-2 patch in
`patches/`).

## Testing

1. Small self-checking Fortran programs (`tests/fortran`), run by CTest
   through `cafrun` with 1, 2, 4 and 7 images, each with a timeout.
2. The GCC testsuite (`gcc/testsuite/gfortran.dg/coarray`) compiled with
   `-fcoarray=lib` against this library, with an expected-failure list.
3. Differential runs against GCC's `libcaf_shmem`.
4. Later: Parallel Research Kernels for performance; CI on GitHub
   Actions with the TCP build.
