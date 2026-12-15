# gfortran: a derived-type name is accepted in a MODULE PROCEDURE statement

- **Affects:** gfortran 16.2 (also with `-std=f2018`; not coarray specific)
- **Found by:** [komahanb/coarray-fortran](https://github.com/komahanb/coarray-fortran) 813e766 (`src/coarray_conjugate_gradient.f90`), 2026-12-14
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-module-procedure-type-name.f90`](reproducers/gfortran-module-procedure-type-name.f90)

**Cross-check (compile only):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | FAIL | no diagnostic |
| gfortran 16.2 + libcaf_shmem | FAIL | no diagnostic |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | no diagnostic |
| ifx 2026.1 | PASS | error #7407 |
| nagfor 7.2 | PASS | "T is not a module procedure" |

The program is invalid, so PASS here means the compiler rejects it.

```fortran
type :: t
  integer :: i
end type t
interface g
  module procedure t     ! t is a type, not a procedure
end interface g
```

C1507 (F2023 15.4.3.2) requires each name in a `MODULE PROCEDURE`
statement to denote a module procedure. gfortran compiles the module
without a message, so code like this builds with gfortran only and
fails with every other compiler.

**Workaround:** not needed for valid programs.
