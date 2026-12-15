# ifx: CO_REDUCE with a COMPLEX operation gives a wrong result

- **Affects:** Intel ifx 2026.1.0 (`-coarray=shared`)
- **Found by:** a local coarray test program, `cray_reductions_complex.f90` (2026-12-14)
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/co-reduce-complex.f90`](reproducers/co-reduce-complex.f90)

**Cross-check (2 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | FAIL | wrong result, see [gfortran-shmem-co-reduce-complex.md](gfortran-shmem-co-reduce-complex.md) |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | runtime error ("Data type not yet supported for co_reduce") |
| ifx 2026.1 | FAIL | wrong result |
| nagfor 7.2 | PASS | |

`CO_REDUCE` on `complex(real64)` with a pure function returning `a * b`
returns the value of the last image, `(1, 2)`, instead of the product
`(-1, 3)` (2 images). Arrays behave the same. This is the same symptom
as libcaf_shmem, which calls the operation as if it returned a pointer;
ifx may have the same calling-convention mismatch.

The regression test `tests/fortran/co_reduce_types.f90` (complex(real32)
and complex(real64) operations) goes further: with 2 and 4 images every
image dies with SIGSEGV inside `PMPI_Allreduce` called from
`for_rtl_ICAF_USER`, yet the job ends with exit status 0. When
cross-checking with ifx, read the program's own output rather than the
exit status.

**Workaround:** none needed in libcaf_gaspi.
