# Contributing

## Code style

- C++20 in GNU style, enforced by clang-format (`.clang-format`) and
  clang-tidy (`.clang-tidy`) through pre-commit: run
  `pre-commit install` once and `pre-commit run --all-files` before
  pushing.
- Prefer range-based `for` loops wherever they fit, and structured
  bindings for working with structs and pairs (e.g. map entries).
- Mark functions that return a value or a status `[[nodiscard]]`.
- Keep variables `const`; use an immediately-invoked lambda when the
  initialisation needs several statements.
- Small hot helpers used across files go `inline` in `src/caf_gaspi.h`;
  otherwise rely on link-time optimisation rather than `inline`.
- Do not use `std::ranges` or `std::cmp_*`: NVIDIA nvc++ 24 lacks them,
  and the library must also build with nvc++ and Clang.
- Only the `_gfortran_caf_*` entry points are exported (hidden
  visibility); everything else lives in namespace `caf_gaspi`.
- Builds must be warning-free with `-DCAF_GASPI_WERROR=ON`.

## Tests

- Every feature gets a self-checking Fortran program in
  `tests/fortran`, registered with `caf_test` in `tests/CMakeLists.txt`.
  It runs on 1, 2, 4 and 7 images, and against GCC's libcaf_shmem unless
  the test is libcaf_gaspi-specific or shmem is known to differ
  (`docs/shmem-differences.md`).
- Check semantics against the Fortran 2023 standard (J3/24-007).
- Larger suites: `tests/gcc/run-gcc-coarray-tests.sh` and
  `tests/opencoarrays/run-opencoarrays-tests.py`.
