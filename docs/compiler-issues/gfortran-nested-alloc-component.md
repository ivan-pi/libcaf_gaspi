# gfortran: allocatable component of a nested component of a coarray is never registered

- **Affects:** gfortran 16.2 (`-fcoarray=lib`)
- **Found by:** an external coarray test suite run locally, 2026-12-14
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-nested-alloc-component.f90`](reproducers/gfortran-nested-alloc-component.f90)

**Cross-check (1, 2 and 3 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | FAIL | crash (SIGSEGV in `caf_register`) |
| gfortran 16.2 + libcaf_shmem | FAIL | runtime error ("Error in free_memory_with_id") |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | runtime error (exit status 255) |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

A derived-type coarray whose component is of a derived type with an
allocatable component:

```fortran
type inner
  integer, allocatable :: a(:)
end type
type outer
  type(inner) :: in
end type
type(outer), allocatable :: x[:]
allocate (x[*])
allocate (x%in%a(4))         ! crashes
```

`x%in%a` is a subobject of the coarray `x` and can be referenced on
another image as `x[i]%in%a` (F2023 5.4.7, 9.6).

**Cause:** when `x` is allocated, gfortran registers each allocatable
component of `outer` itself with `CAF_REGTYPE_COARRAY_ALLOC_REGISTER_ONLY`,
which creates the component's token, but it does not recurse into
`outer%in`. The later `ALLOCATE (x%in%a(4))` then calls
`_gfortran_caf_register` with `CAF_REGTYPE_COARRAY_ALLOC_ALLOCATE_ONLY`
and the token field of `x%in%a`, which was never set: the default
initialisation of `x` copies an uninitialised token from a temporary
(`-fdump-tree-original` shows only the `data` field of that
temporary being set). The library then follows a garbage pointer. With a component
one level up (`type outer; integer, allocatable :: a(:)`) the
`REGISTER_ONLY` call is emitted and the program works.

**Workaround:** none in the library, which cannot tell a garbage token
from a real one. Programs can move the allocatable component one level
up, or make it a component of a separate coarray.
