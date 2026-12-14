# gfortran: coindexed reference with a variable subscript to an allocatable coarray in a BLOCK ICEs

- **Affects:** gfortran 16.2, `-fcoarray=lib` (`-fcoarray=single` is fine)
- **Found by:** [komahanb/coarray-fortran](https://github.com/komahanb/coarray-fortran) 813e766 (`src/coarray_cg.f90`, `Atmp = A(1:npts,(me-1)*local_size+1:me*local_size)[1]`), 2026-12-14
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-block-coarray-coindex-ice.f90`](reproducers/gfortran-block-coarray-coindex-ice.f90)

**Cross-check (1, 2 and 4 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | FAIL | ICE |
| gfortran 16.2 + libcaf_shmem | FAIL | ICE |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | ICE |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

```fortran
integer :: m
m = this_image ()
block
  real, allocatable :: a(:)[:]
  real :: x
  allocate (a(8)[*])
  ...
  x = a(m)[1]        ! internal compiler error: in gimplify_var_or_parm_decl
end block
```

A coindexed reference to an allocatable coarray declared in a BLOCK
construct crashes the compiler when a subscript (or a section bound)
is not a constant: `a(m)[1]` and `a(m:m+1)[1]` fail, while `a(1:2)[1]`
compiles. The same declarations in the specification part of the
program or of a subroutine compile. The ICE on sections of allocatable coarray dummies
(`gfortran-alloc-coarray-dummy-section-ice`, PR #22) is related but has
a different trigger and crash site.

**Workaround:** declare the coarray in the enclosing scoping unit
instead of the BLOCK.
