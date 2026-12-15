# NAG: assigning an integer to a real coarray of rank 2 or more sets only the first column

- **Affects:** NAG Fortran 7.2 (build 7225)
- **Found by:** an external coarray test suite run locally, 2026-12-14
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-real-coarray-integer-assign.f90`](reproducers/nagfor-real-coarray-integer-assign.f90)

**Cross-check (1, 2 and 3 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | PASS | |
| gfortran 16.2 + OpenCoarrays 2.11.0 | PASS | |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | FAIL | wrong result |

```fortran
real :: r(2,3)[*]
r = 1          ! or r = k with an integer k
```

sets `r(:,1)` and leaves the other columns zero. The assignment needs
a type conversion: `r = 1.0` works, and so do `integer :: r(2,3)[*]`
with `r = 1`, a non-coarray `real :: r(2,3)`, and a rank-1 coarray.
With `real :: r(3,2)[*]` three elements are set, with `r(2,2,2)[*]`
two: only the extent of the first dimension is converted.
`double precision` behaves the same.

**Workaround:** write the right-hand side with the type of the
variable (`r = real (k)`).
