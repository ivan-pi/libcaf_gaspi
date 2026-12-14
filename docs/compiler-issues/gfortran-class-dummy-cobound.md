# gfortran: coindexed access to a scalar `class(t)` coarray dummy goes to the wrong image

- **Affects:** gfortran 16.2, with every coarray library
- **Found by:** GCC's own `gfortran.dg/coarray/dummy_3.f90`, run with 1 image
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-class-dummy-cobound.f90`](reproducers/gfortran-class-dummy-cobound.f90)

**Cross-check:**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | FAIL | wrong result |
| gfortran 16.2 + libcaf_shmem | FAIL | wrong result |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | wrong result |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

For a scalar dummy `class(t) :: x[*]`, `x[n]` uses a wrong image index:
usually uninitialised garbage, sometimes `n + 1`. libcaf_gaspi reports an
invalid image index; libcaf_shmem and OpenCoarrays read garbage. It fails
with 1 and with 2 images. An array dummy `class(t) :: x(:)[*]` works.

**Workaround:** none in libcaf_gaspi (the library cannot tell). Avoid
scalar polymorphic coarray dummies.
