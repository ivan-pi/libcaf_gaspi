# ifx: CO_REDUCE on INTEGER(INT64) combines only the low 32 bits

- **Affects:** Intel ifx 2026.1.0 (`-coarray=shared`), at `-O0` and `-O2`
- **Found by:** `cray_reductions_int16_int64.f90`, a coarray rewrite of `smaf/shmem_{and,or,xor}_to_all_{all,even}.F90` from [tests-cray](https://github.com/openshmem-org/tests-cray) (commit fca777b, BSD-3-Clause, Copyright Cray Inc.), one of the coarray test programs adapted from OpenSHMEM, BSP and MPI RMA tests and parallel kernels (2026-12-14): its `iand`, `ior` and
  `ieor` reductions on 64-bit values fail, the product of small values
  passes
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/ifx-co-reduce-int64.f90`](reproducers/ifx-co-reduce-int64.f90)

**Cross-check (2 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | PASS | |
| ifx 2026.1 | FAIL | wrong result |
| nagfor 7.2 | PASS | |

`CO_REDUCE` of `y = 2**33 * this_image() + 1` (integer(int64)) with a
function returning `a + b` gives 17179869186 (`2**34 + 2`) instead of
25769803778 (`3 * 2**33 + 2`): the low 32 bits are added, the high 32
bits are those of one operand. Scalars and arrays behave the same.

**Workaround:** none needed in libcaf_gaspi.
