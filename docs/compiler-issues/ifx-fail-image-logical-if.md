# ifx: `FAIL IMAGE` after a logical IF is rejected

- **Affects:** Intel ifx 2026.1.0 (`-coarray=shared`)
- **Found by:** `fail_image`, `access_failed`, `collective_failed`,
  `failed_atomics`, `barrier_failed` in `tests/fortran`
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/ifx-fail-image-logical-if.f90`](reproducers/ifx-fail-image-logical-if.f90)

**Cross-check:**

| gfortran+libcaf_gaspi | gfortran+libcaf_shmem | gfortran+OpenCoarrays | ifx 2026.1 | nagfor 7.2 |
|---|---|---|---|---|
| pass | fail (hang) | n/a | fail (compile error) | pass |

`if (cond) fail image` gives error #6343. FAIL IMAGE is an action
statement (F2023 R515), so it may follow a logical IF.

**Workaround:** none needed in libcaf_gaspi. Use an IF construct. The
failed-image tests do not apply to ifx anyway: it sets
`STAT_FAILED_IMAGE` to -15, meaning it cannot detect failed images.
