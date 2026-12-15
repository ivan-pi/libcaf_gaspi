# ifx: OpenMP WORKSHARE plus a coindexed read in one procedure ICEs

- **Affects:** Intel ifx 2026.1, `-coarray=shared -qopenmp` (any `-O`)
- **Found by:** [cofortran](https://github.com/takuya4880/cofortran) (`detdt.f90`), 2026-12-14
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/ifx-openmp-workshare-coindexed-ice.f90`](reproducers/ifx-openmp-workshare-coindexed-ice.f90)

**Cross-check (compile only, with OpenMP enabled):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | `-fopenmp` |
| gfortran 16.2 + libcaf_shmem | PASS | `-fopenmp` |
| gfortran 16.2 + OpenCoarrays 2.11.0 | PASS | `-fopenmp` |
| ifx 2026.1 | FAIL | ICE (error #5623, internal abort) |
| nagfor 7.2 | not run | NAG rejects `-openmp` together with `-coarray` |

In a procedure with a coarray dummy of derived type, an OpenMP `PARALLEL
WORKSHARE` that assigns an allocatable local array from a component of
the coarray, followed by a coindexed read of that component:

```fortran
type(cell) :: box[*]
real, allocatable :: v(:)
...
!$omp parallel workshare
v = box%x
!$omp end parallel workshare
y = box[1]%x(1)        ! error #5623: Internal compiler error: internal abort
```

All parts are needed: without `-qopenmp`, with a non-allocatable `v`, or
without the coindexed read, it compiles.

**Workaround:** compile without `-qopenmp`, or use an explicit-shape
local array.
