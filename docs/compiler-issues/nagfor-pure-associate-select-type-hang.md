# NAG: compiler hangs on SELECT TYPE of an ASSOCIATE name defined in a pure procedure

- **Affects:** NAG Fortran 7.2 (build 7225), with and without `-coarray`
- **Found by:** compiling [HASTY](https://github.com/szaghi/HASTY)
  (branch `feature/add-coarray-buckets`, `src/lib/hasty_dictionary_node.f90`),
  2026-12-14
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/nagfor-pure-associate-select-type-hang.f90`](reproducers/nagfor-pure-associate-select-type-hang.f90)

**Cross-check (compile only):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | PASS | |
| gfortran 16.2 + OpenCoarrays 2.11.0 | not run | |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | FAIL | hang (the compiler, `forcomp`, runs at 100% CPU; killed after 10 min on HASTY, 30 s on the reproducer) |

In a pure procedure, an ASSOCIATE name whose selector is a polymorphic
variable is used as the selector of SELECT TYPE, and the selected
variable is defined inside the type guard:

```fortran
pure subroutine p(c)
  class(*), intent(inout) :: c
  associate (a => c)
    select type (a)
    type is (integer)
      a = 1
    end select
  end associate
end subroutine p
```

The code is valid. All three conditions are needed: without `pure`,
without the definition of `a` (or of a component of it, or passing it
as an `INTENT(INOUT)` argument), or with `select type (a => c)` in place
of the ASSOCIATE, NAG compiles it at once. The selector being a dummy
argument, an allocatable component or a pointer component makes no
difference.

**Workaround:** use `select type (a => c)` without the enclosing
ASSOCIATE, or drop `pure`. Nothing to do in libcaf_gaspi; this is not a
coarray issue.
