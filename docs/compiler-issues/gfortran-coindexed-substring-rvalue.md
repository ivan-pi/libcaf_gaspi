# gfortran: coindexed substring as an rvalue does not compile

- **Affects:** gfortran 16.2 (`-fcoarray=lib`)
- **Found by:** `tests/fortran/derived_type_access.f90`
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-coindexed-substring-rvalue.f90`](reproducers/gfortran-coindexed-substring-rvalue.f90)

**Cross-check:**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | FAIL | compile error |
| gfortran 16.2 + libcaf_shmem | FAIL | compile error |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | compile error |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

A coindexed substring used as an rvalue, such as `name[i](1:5)`, fails with
"size of variable 'caf_res' is too large". The same substring as an
lvalue (`name[i](6:8) = 'xyz'`) works.

**Workaround:** copy the whole variable first (`got = name[i]`) and take
the substring of the copy. The test does this.
