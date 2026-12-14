# ifx: `FAIL IMAGE` after a logical IF is rejected

- **Affects:** Intel ifx 2026.1.0 (`-coarray=shared`)
- **Found by:** `fail_image`, `access_failed`, `collective_failed`,
  `failed_atomics`, `barrier_failed` in `tests/fortran`
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/ifx-fail-image-logical-if.f90`](reproducers/ifx-fail-image-logical-if.f90)

**Cross-check:**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | FAIL | hang |
| gfortran 16.2 + OpenCoarrays 2.11.0 | not run | no failed-image support in this build |
| ifx 2026.1 | FAIL | compile error |
| nagfor 7.2 | PASS | |

`if (cond) fail image` gives error #6343. FAIL IMAGE is an action
statement (F2023 R515), so it may follow a logical IF.

**Workaround:** none needed in libcaf_gaspi. Use an IF construct. The
failed-image tests do not apply to ifx anyway: it sets
`STAT_FAILED_IMAGE` to -15, meaning it cannot detect failed images.
