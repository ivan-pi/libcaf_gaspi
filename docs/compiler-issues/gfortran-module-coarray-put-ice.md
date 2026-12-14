# gfortran: coindexed write to a module coarray ICEs or does not link

- **Affects:** gfortran 16.2 and the 16-20260315 snapshot, `-fcoarray=lib` (`-fcoarray=single` is fine)
- **Found by:** [CloverLeaf_CAF_buffers](https://github.com/UK-MAC/CloverLeaf_CAF_buffers)
  (halo exchange `chunks(chunk)[receiver]%right_rcv_buffer(1:size) = ...`
  and `totals(parallel%image)[1] = value`) and
  [matcha](https://github.com/BerkeleyLab/matcha) (`halo_x(east,:,:)[me-1] = ...`
  on a submodule coarray), 2026-12-14
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-module-coarray-put-ice.f90`](reproducers/gfortran-module-coarray-put-ice.f90)

**Cross-check (compile only):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | FAIL | ICE |
| gfortran 16.2 + libcaf_shmem | FAIL | ICE |
| gfortran 16.2 + OpenCoarrays 2.11.0 | not run | (same compiler front end) |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

```fortran
module m
  implicit none
  real, allocatable :: t(:)[:]
contains
  subroutine s(i, v)
    integer :: i
    real :: v
    t(i)[1] = v        ! internal compiler error: in make_decl_rtl, at varasm.cc:1491
  end subroutine
end module m
```

A coindexed assignment (put) to a coarray declared in a module or
submodule, from a procedure of that module. gfortran references a static
variable `__caf_send_to_remote_fn_index_N` that holds the accessor's
index, but never emits it. With a non-constant subscript this is the ICE
above; with constant subscripts (`t(1)[me-1] = v`, or a section such as
`halo_x(east,:,:)[me-1] = ...`) the object file compiles, and the link
fails with `undefined reference to '__caf_send_to_remote_fn_index_0.1'`.
Allocatable and explicit-shape coarrays both trigger it. A coindexed
read (`v = t(i)[1]`, the getter's index variable is emitted) and the same
put on a coarray of the main program (host association) work.

**Workaround:** pass the module coarray to a procedure with a coarray
dummy and do the put there:

```fortran
call put(t, i, v)
...
subroutine put(a, i, v)
  real :: a(:)[*]
  integer :: i
  real :: v
  a(i)[1] = v
end subroutine
```
