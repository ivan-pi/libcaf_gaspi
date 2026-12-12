# Sanitizer builds

AddressSanitizer (all unit tests pass, no reports; leak checking is off
because GPI-2 keeps allocations until exit):

```bash
cmake -S . -B build-asan -DCAF_GASPI_ENABLE_ASAN=ON -DCAF_GASPI_ENABLE_LTO=OFF \
  -DCMAKE_BUILD_TYPE=Debug -DCMAKE_Fortran_FLAGS=-fsanitize=address \
  -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address
cmake --build build-asan -j8
ASAN_OPTIONS=detect_leaks=0 ctest --test-dir build-asan -L gaspi
```

ThreadSanitizer (with `tsan.supp`; see the comments there for why the
remaining reports are about coarray memory ordered by GASPI
synchronisation, which TSan cannot observe):

```bash
cmake -S . -B build-tsan -DCAF_GASPI_ENABLE_LTO=OFF -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS=-fsanitize=thread -DCMAKE_SHARED_LINKER_FLAGS=-fsanitize=thread \
  -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=thread -DCAF_TEST_SHMEM=OFF
cmake --build build-tsan -j8
TSAN_OPTIONS="suppressions=$PWD/tests/sanitizers/tsan.supp" ctest --test-dir build-tsan -L gaspi
```

Fortran test programs must not pass internal procedures as arguments
(e.g. to `CO_REDUCE`): that needs trampolines on an executable stack,
which sanitizer builds do not provide.
