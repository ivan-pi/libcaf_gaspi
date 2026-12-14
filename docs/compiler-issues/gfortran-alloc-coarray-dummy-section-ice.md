# gfortran: a section of an allocatable coarray dummy with variable bounds ICEs

- **Affects:** gfortran 16.2 and the 16-20260315 snapshot, `-fcoarray=lib` (`-fcoarray=single` is fine)
- **Found by:** CASUP 5 (`cgca_m2stat.f90`, `cgca_m3nucl.f90`, `cgca_m3clvg.f90`), 2026-12-14
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-alloc-coarray-dummy-section-ice.f90`](reproducers/gfortran-alloc-coarray-dummy-section-ice.f90)

**Cross-check (compile only):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | FAIL | ICE |
| gfortran 16.2 + libcaf_shmem | FAIL | ICE |
| gfortran 16.2 + OpenCoarrays 2.11.0 | not run | (same compiler front end) |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

```fortran
subroutine s(c, n)
  integer, allocatable, intent(in) :: c(:)[:]
  integer :: n, l, u
  l = 2; u = 3
  n = size(c(l:u))      ! internal compiler error: Segmentation fault
end subroutine
```

A section with non-constant bounds of an `ALLOCATABLE` coarray dummy
argument crashes the compiler when the section is the argument of
`SIZE` or an actual argument of a procedure (explicit-shape or
assumed-shape dummy alike), for example `call q(c(i,:))`. The same
section in an assignment (`tmp = c(i,:)`) or in `SUM`, a non-allocatable
coarray dummy (`c(:)[*]`), or an allocatable coarray of the main program
compiles.

**Workaround:** copy the section into a local array and pass that (copy
back afterwards for `INTENT(OUT)`), or compute the extent from the
bounds instead of calling `SIZE`.
