# NAG: scalar assigned to an array component of a coarray: generated C does not compile

- **Affects:** NAG Fortran 7.2 (build 7225), `-coarray`
- **Found by:** [MHD-3dmlw](https://github.com/takuya4880/MHD-3dmlw) (`initial_jet.f90`: `box%rovx = 0.`, and `FORALL` assignments to `box%bx(:,:,i)`), 2026-12-14
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-coarray-component-scalar-assign.f90`](reproducers/nagfor-coarray-component-scalar-assign.f90)

**Cross-check (compile only):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | PASS | |
| gfortran 16.2 + OpenCoarrays 2.11.0 | not run | |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | FAIL | compile error (in the generated C) |

```fortran
subroutine s(box)
  type cell
    double precision :: x(2,2,3)
  end type
  type(cell) :: box[*]
  box%x = 0.      ! error: invalid type argument of '->' (have '__NAGf90_CoDope1')
end subroutine
```

The C compiler that NAG runs on its output rejects the code it generated
for the assignment. Any coarray of derived type triggers it, a dummy or
a main-program variable, with one or more codimensions, for components
of rank 2 or more. `box%x(:,:,:) = 0.` fails the same way. A rank-1
component, an array expression on the right (`box%x = box%x * 0.`), or a
plain coarray array (`x(2,2,3)[*]`, `x = 0.`) compile.

**Workaround:** use an array expression on the right-hand side, such as
`box%x = 0. * box%x` (beware NaN/Inf), or a DO loop over the last dimension.
