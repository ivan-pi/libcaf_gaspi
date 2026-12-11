# libcaf_gaspi

A GNU Fortran coarray runtime library built on
[GASPI](https://www.gaspi.de/) through
[GPI-2](https://github.com/cc-hpc-itwm/GPI-2). Programs compiled with
`gfortran -fcoarray=lib` link against `libcaf_gaspi` instead of
OpenCoarrays or GCC's own `libcaf_shmem`.

It implements the coarray ABI of GCC 16 and later
(`libgfortran/caf/libcaf.h`, vendored in `include/`). Older GCC
versions use a different ABI and are not supported.

**Status:** early development. Start-up, `this_image`, `num_images`,
`SYNC ALL`, `SYNC MEMORY`, `STOP`, `ERROR STOP`, coarray allocation,
coindexed reads and writes (scalars, sections, vector subscripts,
characters, derived types with allocatable components), `SYNC IMAGES`,
`LOCK`/`UNLOCK`, `CRITICAL`, events, atomic subroutines, collective
subroutines, `RANDOM_INIT`, teams and failed/stopped images
(`FAIL IMAGE`, `IMAGE_STATUS`, `FAILED_IMAGES`, `STOPPED_IMAGES`,
`STAT_FAILED_IMAGE` and `STAT_STOPPED_IMAGE` from image control
statements) work. Collectives and coindexed accesses involving a failed
image are not failure-tolerant yet. See the [project plan](docs/plan.md) for the milestones.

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

GPI-2's own variables (e.g. `GASPI_TRACE`) work as usual. A single
coindexed transfer is currently limited to 16 MiB; larger transfers will
be split into chunks.

## Development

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
