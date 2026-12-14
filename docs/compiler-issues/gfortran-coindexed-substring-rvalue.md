# gfortran: coindexed substring as an rvalue does not compile

- **Affects:** gfortran 16.2 (`-fcoarray=lib`)
- **Found by:** `tests/fortran/derived_type_access.f90`
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-coindexed-substring-rvalue.f90`](reproducers/gfortran-coindexed-substring-rvalue.f90)

**Cross-check:**

| gfortran+libcaf_gaspi | gfortran+libcaf_shmem | gfortran+OpenCoarrays | ifx 2026.1 | nagfor 7.2 |
|---|---|---|---|---|
| fail (compile error) | fail (compile error) | fail (compile error) | pass | pass |

A coindexed substring used as an rvalue, such as `name[i](1:5)`, fails with
"size of variable 'caf_res' is too large". The same substring as an
lvalue (`name[i](6:8) = 'xyz'`) works.

**Workaround:** copy the whole variable first (`got = name[i]`) and take
the substring of the copy. The test does this.
