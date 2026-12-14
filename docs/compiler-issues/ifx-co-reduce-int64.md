# ifx: CO_REDUCE on INTEGER(INT64) combines only the low 32 bits

- **Affects:** Intel ifx 2026.1.0 (`-coarray=shared`), at `-O0` and `-O2`
- **Found by:** a local coarray test program, `cray_reductions_int16_int64.f90` (2026-12-14): its `iand`, `ior` and
  `ieor` reductions on 64-bit values fail, the product of small values
  passes
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/ifx-co-reduce-int64.f90`](reproducers/ifx-co-reduce-int64.f90)

**Cross-check (2 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | PASS | |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | wrong result (same low-32-bit sum as ifx) |
| ifx 2026.1 | FAIL | wrong result |
| nagfor 7.2 | PASS | |

`CO_REDUCE` of `y = 2**33 * this_image() + 1` (integer(int64)) with a
function returning `a + b` gives 17179869186 (`2**34 + 2`) instead of
25769803778 (`3 * 2**33 + 2`): the low 32 bits are added, the high 32
bits are those of one operand. Scalars and arrays behave the same.

**Workaround:** none needed in libcaf_gaspi.
