# libcaf_shmem: crashes at start-up when its shared heap cannot be mapped

- **Affects:** gfortran 16.2 + libcaf_shmem
- **Found by:** running [MHD-3dmlw](https://github.com/takuya4880/MHD-3dmlw) under `ulimit -v 2G`, 2026-12-14
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-shmem-mmap-failed.f90`](reproducers/gfortran-shmem-mmap-failed.f90)

**Cross-check (`ulimit -v 2000000`, 1 image):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | PASS | |
| gfortran 16.2 + libcaf_shmem | FAIL | crash (SIGSEGV) |
| gfortran 16.2 + OpenCoarrays 2.11.0 | not run | Intel MPI itself cannot start under this limit (it cannot allocate its shared-memory segment) |
| ifx 2026.1 | FAIL | hang (Intel MPI under the address-space limit) |
| nagfor 7.2 | not run | |

Without `GFORTRAN_SHARED_MEMORY_SIZE`, libcaf_shmem maps a 16 GiB shared
segment on 64-bit systems (`supervisor.c`, `1 << 34`). Under an
address-space limit smaller than that, the `mmap` fails:

```
mmap(NULL, 17179869184, PROT_READ|PROT_WRITE, MAP_SHARED, 3, 0) = -1 ENOMEM
```

`shared_memory.c` checks the result against `NULL` (`!mem->glbl.base`),
but `mmap` reports failure with `MAP_FAILED` (`(void *) -1`). The
"mmap failed" message is never printed; the library goes on with base
address -1 and crashes with SIGSEGV.

**Workaround:** set `GFORTRAN_SHARED_MEMORY_SIZE` below the limit (for
example `256M`). The fix in libgfortran is to compare with `MAP_FAILED`.
