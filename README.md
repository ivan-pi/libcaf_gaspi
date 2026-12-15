# libcaf_gaspi

A GNU Fortran coarray runtime library built on
[GASPI](https://www.gaspi.de/) through
[GPI-2](https://github.com/cc-hpc-itwm/GPI-2). Programs compiled with
`gfortran -fcoarray=lib` link against `libcaf_gaspi` instead of
OpenCoarrays or GCC's own `libcaf_shmem`. It targets runs across
nodes; on a single node, `libcaf_shmem` is the faster choice.

It implements the coarray ABI of GCC 16 and later
(`libgfortran/caf/libcaf.h`, vendored in `include/`). Older GCC
versions use a different ABI and are not supported.

A second library, `libprif_gaspi`, implements the
[Parallel Runtime Interface for Fortran](https://doi.org/10.25344/S4Z88F)
(PRIF 0.8) on the same runtime, for compilers that lower coarrays to
PRIF: LLVM flang (`-fcoarray`) and LFortran (`--coarray=true`). See
[PRIF](#prif) below.

**Status:** feature-complete for what gfortran 16 can generate: all 45
entry points are implemented (milestones M0–M7), including teams and
failed/stopped images. The unit tests, 79 of 82 GCC coarray tests and
94 of 99 OpenCoarrays tests pass. Known gaps are on the gfortran side:
whole-object coindexed copies of derived types with allocatable
components, and `CO_BROADCAST` into unallocated components. All PRIF
0.8 procedures are implemented too. An optional, non-portable module
`caf_gaspi_info` (`-lcaf_gaspi_info`) reports images' hosts, the
library, GPI-2 version and network, and symmetric heap usage. Next is the
performance of inter-node communication (M8); see the
[project plan](docs/plan.md).

**Disclaimer:** the code and documentation in this repository were
generated using [Claude](https://www.anthropic.com/claude) (Anthropic).

## Requirements

- gfortran >= 16, and a C++20 compiler for the library (tested with
  GCC 16.2, Clang 20 and NVIDIA nvc++ 24.1)
- GPI-2 >= 1.8
- CMake >= 3.20, pkg-config

`scripts/build-gpi2.sh` builds GPI-2 with the TCP device, which needs no
special network hardware and is enough for one multicore machine. It
applies the patches in `patches/`, which let several jobs run on one
host at the same time.
`scripts/build-gcc.sh` builds a GCC release.

## Building

```bash
source scripts/env.sh
cmake -S . -B build -DGPI2_ROOT=$GPI2_ROOT
cmake --build build -j8
ctest --test-dir build -j8 --output-on-failure
tests/gcc/run-gcc-coarray-tests.sh -b build   # GCC's coarray testsuite
cmake --install build --prefix ~/opt/libcaf_gaspi
```

## Using

```bash
caf -O2 prog.f90 -o prog     # gfortran -fcoarray=lib ... -lcaf_gaspi
cafrun -n 4 ./prog           # 4 images on this machine
./prog                       # without a launcher: 1 image
```

`cafrun` starts all images on the local host and, unlike `gaspi_run`,
keeps the output of every image. On error stop it ends the other images
and returns the error stop code; an image killed by a signal counts as a
failed image and the others keep running. For several hosts, use
`gaspi_run -m machinefile ./prog`.

Environment variables (kept to a minimum on purpose):

| Variable | Meaning |
|---|---|
| `CAF_GASPI_HEAP_SIZE` | Memory for coarrays per image, e.g. `1G` (default `256M`) |
| `CAF_GASPI_DEBUG` | `1`: report the set-up of every image on stderr |

GPI-2's own variables (e.g. `GASPI_TRACE`) work as usual.

## PRIF

`libprif_gaspi` is built for one Fortran compiler at a time, because
the `prif` module (`.mod` file and procedure names) is
compiler-specific:

```bash
source scripts/env.sh
# gfortran (PRIF tests that call prif_* directly), alongside libcaf_gaspi:
cmake -S . -B build -DGPI2_ROOT=$GPI2_ROOT -DCAF_GASPI_PRIF=ON
# flang or LFortran: PRIF only, with the matching C compiler
CC=clang FC=flang cmake -S . -B build-flang -DGPI2_ROOT=$GPI2_ROOT \
  -DCAF_GASPI_GFORTRAN_ABI=OFF -DCAF_GASPI_PRIF=ON
```

Compile a program against `build/src/prif/mod`, link `-lprif_gaspi` and
run it with `cafrun`, e.g. for LFortran:

```bash
lfortran --coarray=true --separate-compilation -I build-lf/src/prif/mod \
  prog.f90 -L build-lf/lib -lprif_gaspi -o prog
cafrun -n 4 ./prog
```

All PRIF 0.8 procedures are implemented. Coindexed accesses are
one-sided `gaspi_read` / `gaspi_write`; `prif_allocate` memory comes
from a second, non-symmetric heap (a quarter of `CAF_GASPI_HEAP_SIZE`).
Caffeine's PRIF test suite (`-DCAF_PRIF_CAFFEINE_TESTS=ON`, fetched at
a pinned commit) passes except its `prif_stop` tests, which need fpm.
Design and status: [docs/prif.md](docs/prif.md).

## Development

See [CONTRIBUTING.md](CONTRIBUTING.md) for the code style and test
conventions.

The library is written in C++20 in GNU style. Formatting and static
analysis are checked by [pre-commit](https://pre-commit.com/):

```bash
pre-commit install            # once per clone
pre-commit run --all-files    # clang-format, clang-tidy, whitespace checks
```

clang-tidy reads `build/compile_commands.json`, so configure the build
first. Configure with `-DCAF_GASPI_WERROR=ON` to make the strict warning
set (`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion` and more)
fatal; GCC and Clang builds are warning-free.

## License

libcaf_gaspi is free software under the GNU General Public License,
version 3 or later, with the GCC Runtime Library Exception, version 3.1
(see `COPYING` and `COPYING.RUNTIME`), like GCC's own libgfortran. The
exception lets you link programs against the library without placing
them under the GPL.

Note that libcaf_gaspi links against GPI-2, which is licensed under the
GPL version 3 only, without such an exception. A program linked with
libcaf_gaspi therefore also links GPI-2 and is subject to its license;
for other terms, contact GPI-2's developers at Fraunhofer ITWM.

The portable Fortran test programs (`tests/fortran`, `tests/prif`) and
the compiler bug reproducers (`docs/compiler-issues/reproducers`) are
under the BSD 3-Clause license (see the `LICENSE` file in each
directory), so other coarray implementations can use them too.
`tests/fortran/co_scan_tree.f90` is adapted from Neil N. Carlson's
coarray-collectives and stays under its MIT license
(`tests/fortran/LICENSE.coarray-collectives`).
