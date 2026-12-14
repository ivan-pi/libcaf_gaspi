# gfortran: components allocated by assignment are registered as coarrays

- **Affects:** gfortran 16.2
- **Found by:** `tests/fortran/component_assign.f90` (PR #6)
- **Upstream:** not filed yet; fix to propose in `trans-array.cc`

When intrinsic assignment (realloc on assignment, `trans-array.cc`
around line 12724) or a deep copy (around lines 10176 and 10213)
allocates an allocatable component of a derived-type coarray, gfortran
calls `_gfortran_caf_register` with `CAF_REGTYPE_COARRAY_ALLOC` and a
per-image size. That type means "allocate a coarray", which is
collective and must have the same size on every image. The right type
is `GFC_CAF_COARRAY_ALLOC_ALLOCATE_ONLY`.

**Workaround:** libcaf_gaspi treats `CAF_REGTYPE_COARRAY_ALLOC` on a
token that was registered with `REGISTER_ONLY` (a component) as
`ALLOCATE_ONLY`.
