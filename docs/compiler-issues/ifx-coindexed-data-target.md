# ifx: a coindexed component is accepted as a pointer target

- **Affects:** Intel ifx 2026.1 (`-coarray=shared`)
- **Found by:** an external coarray test suite run locally, 2026-12-14
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/ifx-coindexed-data-target.f90`](reproducers/ifx-coindexed-data-target.f90)

**Cross-check (2 and 3 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | PASS | |
| gfortran 16.2 + OpenCoarrays 2.11.0 | PASS | |
| ifx 2026.1 | FAIL | no diagnostic |
| nagfor 7.2 | PASS | |

The program is invalid, so PASS here means the compiler rejects it.
`q => a[1]%x` violates C1029 ("A data-target shall not be a coindexed
object", F2023 10.2.2.2). gfortran and NAG reject it; ifx rejects
`q => x[1]` for a plain coarray (error #8571) but compiles and runs the
form with a component (each image then prints the value of image 1).

**Workaround:** not needed for valid programs.
