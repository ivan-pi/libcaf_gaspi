# gfortran: coindexed access to a `class(t)` coarray dummy goes to the wrong image

- **Affects:** gfortran 16.2
- **Found by:** GCC's own `gfortran.dg/coarray/dummy_3.f90`, run with 1 image
- **Upstream:** not filed yet
- **Reproducer:** `dummy_3.f90` in the GCC testsuite

For a dummy `class(t) :: x(:)[*]`, `x(:)[n]` is sent to image `n + 1`: the
generated code uses a lower cobound of 0 instead of 1. GCC's testsuite does
not notice, because it runs `dummy_3.f90` with 8 images that all hold the
same data. With 1 image, both libcaf_shmem and libcaf_gaspi report an
invalid image index.

**Workaround:** none in libcaf_gaspi (the library cannot tell). Avoid
polymorphic coarray dummies.
