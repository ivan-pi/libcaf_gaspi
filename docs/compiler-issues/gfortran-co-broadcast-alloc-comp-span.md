# gfortran: CO_BROADCAST of allocatable components passes a descriptor with uninitialised span and offset

- **Affects:** gfortran 16.2
- **Found by:** CI crash on PR #5 (`broadcast_alloc_comp`)
- **Upstream:** not filed yet; fix to propose in `trans-array.cc`
- **Reproducer:** [`reproducers/gfortran-co-broadcast-alloc-comp.f90`](reproducers/gfortran-co-broadcast-alloc-comp.f90)
  (the crash depends on stack contents)

**Cross-check:**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | FAIL | runtime error |
| gfortran 16.2 + libcaf_shmem | FAIL | crash |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | crash |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

libcaf_gaspi stops with its diagnostic (the workaround).

For each allocatable component, the code generated for `CO_BROADCAST`
(`BCAST_ALLOC_COMP` in `trans-array.cc`) builds a rank-1 descriptor and
passes it to `_gfortran_caf_co_broadcast`. Its `span` and `offset` fields
are never set, so the library reads stack garbage.

**Workaround:** libcaf_gaspi trusts a span only if it is consistent with
the element size and, for lower bound 1 and stride 1, with offset -1;
otherwise it takes the elements to be contiguous (`element_span` in
`src/caf_gaspi.h`, PR #5).
