# PRIF on GASPI

`libprif_gaspi` implements the Parallel Runtime Interface for Fortran,
revision 0.8 ([spec](https://doi.org/10.25344/S4Z88F)), on the runtime
of libcaf_gaspi. The plan behind it is in the project's PRIF plan
document; this page records what is built.

## Layout

| File | Contents |
|---|---|
| `src/prif/prif.F90` | The `prif` module: types, named constants and all 109 procedure interfaces, generated from the specification text (names, argument order and attributes as specified; flang calls them by name without reading the module) |
| `src/prif/prif_common_s.F90` | Parent submodule: C entry points, STAT= translation, coarray descriptors, stop callbacks, team helpers |
| `src/prif/prif_startup_s.F90` | Start-up, STOP / ERROR STOP / FAIL IMAGE, image queries, SYNC statements |
| `src/prif/prif_collectives_s.F90` | CO_SUM / MIN / MAX / BROADCAST / REDUCE |
| `src/prif/prif_memory_s.F90` | Coarray and non-symmetric allocation, aliases, coarray queries, contiguous get / put |
| `src/prif/prif_access_s.F90` | Strided access, put with NOTIFY, events, NOTIFY WAIT, LOCK, CRITICAL, atomics |
| `src/prif/prif_teams_s.F90` | FORM / CHANGE / END TEAM, GET_TEAM, TEAM_NUMBER, SYNC TEAM |
| `src/prif/prif_runtime.cc` | Non-symmetric heap, address translation, staged one-sided transfers, atomics, lock words |
| `src/prif/prif_cfi.c` | Reads the compiler's `CFI_cdesc_t` for TYPE(*) collective arguments; built against that compiler's `ISO_Fortran_binding.h` |
| `src/prif/libcaf_compat.cc` | Stand-in for libgfortran's FLUSH, so the library does not need libgfortran |

The runtime (`src/`) is built once as an object library and linked into
both libraries. Until its gfortran entry points move into a front end of
their own (plan, P0 step 2), the Fortran submodules call those
`libcaf.h` entry points with C pointers and lengths only.

## Design

- **Memory.** Coarrays live in the symmetric heap (same offset on every
  image); `prif_allocate` uses a non-symmetric heap in its own segment.
  At start-up every image publishes both segment base addresses, so an
  address from an indirect access translates into (segment, offset).
- **Access.** `prif_get` / `prif_put` are `gaspi_read` / `gaspi_write`,
  completed before returning: directly when the local buffer is already
  in a registered segment (a coarray, or `prif_allocate` memory),
  otherwise through a 4 MiB staging segment. Strided puts post one list
  element per run of remote-contiguous elements; a strided get whose
  elements lie within a compact span reads the span with one request.
  The calling image uses `memcpy`.
- **Image numbers.** PRIF communication calls name initial-team images,
  so the GASPI rank is `image_num - 1`; `prif_initial_team_index`
  translates from the current team.
- **Atomics, events, notify, locks** are 64-bit words updated with
  `gaspi_atomic_fetch_add` / `gaspi_atomic_compare_swap`. A put with
  NOTIFY completes the data, then increments the notify word.
- **Teams** are the runtime's teams; END TEAM frees the coarrays
  allocated in the team and runs their final procedures. The `*` upper
  cobound follows the size of the current team.
- **CO_REDUCE** runs the runtime's reduction tree, which calls the
  compiler's operation wrapper once per chunk of elements.

## Status

| Check | Result |
|---|---|
| Caffeine's suite, gfortran 16.2 and flang 23.1.6, 1 / 2 / 4 / 7 images | 75 of 82 pass; 5 `prif_stop` / `prif_error_stop` tests need fpm and Caffeine's example programs, 2 thread-safety tests are skipped by Caffeine |
| `tests/prif/locks_notify.f90` (direct `prif_*` calls) | passes with gfortran, flang, LFortran |
| `tests/prif/coindexed.f90`, `teams.f90` (LFortran `--coarray=true`) | pass |

What the compilers lower to PRIF (December 2026): flang 23.1.6 lowers
start-up, SYNC statements, collectives except CO_REDUCE, coarray
allocation, FORM TEAM and coarray queries, but no coindexed access; the
nvfortran 26.11ng beta (`-Xflang -fcoarray`) adds events. LFortran
(main, 0.69) lowers coindexed reads and writes and CHANGE TEAM, but not
events, locks, CRITICAL or atomics.

## Performance (2 images on one host, GPI-2 TCP device)

| Operation | Time |
|---|---|
| `prif_put` 8 B | 16 µs |
| `prif_put` 8 MiB, buffer in a coarray (zero-copy) | 0.81 ms |
| `prif_put` 8 MiB, ordinary buffer (staged) | 2.0 ms |
| `prif_get_strided`, 4096 doubles, stride 4 | 54 µs (was 23 ms) |
| `prif_put_strided`, 4096 doubles, stride 4 | 26 ms |

## Known limitations

- Remote completion: after `gaspi_wait` a write is complete locally;
  events, notify and unlock rely on GPI-2 delivering it before a later
  atomic, as libcaf_gaspi does. No lost update was seen with the TCP
  device.
- Puts and gets from ordinary memory go through the staging segment;
  registering large user buffers (with a cache) would avoid the copy.
- Strided puts cost one GASPI request per run of remote-contiguous
  elements (about 6 µs each with the TCP device). Unpacking on the
  target would need an active message, like libcaf_gaspi's accessors.
- The non-symmetric heap has a fixed size (a quarter of
  `CAF_GASPI_HEAP_SIZE`) until both heaps share one segment.
- gfortran 16.2 bugs worked around: `module procedure` with a
  procedure-pointer dummy argument, and C_FUNPTR in nested submodules.
