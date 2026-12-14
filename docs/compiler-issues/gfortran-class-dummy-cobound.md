# gfortran: coindexed access to a scalar `class(t)` coarray dummy goes to the wrong image

- **Affects:** gfortran 16.2, with every coarray library
- **Found by:** GCC's own `gfortran.dg/coarray/dummy_3.f90`, run with 1 image
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-class-dummy-cobound.f90`](reproducers/gfortran-class-dummy-cobound.f90)

**Cross-check:**

| gfortran+libcaf_gaspi | gfortran+libcaf_shmem | gfortran+OpenCoarrays | ifx 2026.1 | nagfor 7.2 |
|---|---|---|---|---|
| fail (wrong result) | fail (wrong result) | fail (wrong result) | pass | pass |

For a scalar dummy `class(t) :: x[*]`, `x[n]` uses a wrong image index:
usually uninitialised garbage, sometimes `n + 1`. libcaf_gaspi reports an
invalid image index; libcaf_shmem and OpenCoarrays read garbage. It fails
with 1 and with 2 images. An array dummy `class(t) :: x(:)[*]` works.

**Workaround:** none in libcaf_gaspi (the library cannot tell). Avoid
scalar polymorphic coarray dummies.
