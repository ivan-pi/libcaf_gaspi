# ifx: CO_REDUCE with a COMPLEX operation gives a wrong result

- **Affects:** Intel ifx 2026.1.0 (`-coarray=shared`)
- **Found by:** `cray_reductions_complex.f90`, a coarray rewrite of `smaf/shmem_{sum,prod,...}_to_all_{all,even}.F90` from [tests-cray](https://github.com/openshmem-org/tests-cray) (commit fca777b, BSD-3-Clause, Copyright Cray Inc.), one of the coarray test programs adapted from OpenSHMEM, BSP and MPI RMA tests and parallel kernels (2026-12-14)
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/co-reduce-complex.f90`](reproducers/co-reduce-complex.f90)

**Cross-check (2 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | FAIL | wrong result, see [gfortran-shmem-co-reduce-complex.md](gfortran-shmem-co-reduce-complex.md) |
| ifx 2026.1 | FAIL | wrong result |
| nagfor 7.2 | PASS | |

`CO_REDUCE` on `complex(real64)` with a pure function returning `a * b`
returns the value of the last image, `(1, 2)`, instead of the product
`(-1, 3)` (2 images). Arrays behave the same. This is the same symptom
as libcaf_shmem, which calls the operation as if it returned a pointer;
ifx may have the same calling-convention mismatch.

**Workaround:** none needed in libcaf_gaspi.
