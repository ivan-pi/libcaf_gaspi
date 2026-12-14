# gfortran: an internal WRITE to a coindexed variable is lost

- **Affects:** gfortran 16.2 with `-fcoarray=lib` (any library)
- **Found by:** two example programs in Thomas Koenig's
  [coarray tutorial](https://github.com/tkoenig1/coarray-tutorial/blob/main/tutorial.md)
  (`write (unit=greetings[you], fmt=...)`), 2026-12-14
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/coindexed-internal-write.f90`](reproducers/coindexed-internal-write.f90)

**Cross-check (1, 2 and 3 images):**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | FAIL | wrong result from 2 images (the variable is unchanged) |
| gfortran 16.2 + libcaf_shmem | PASS | by accident, see below |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | wrong result from 2 images |
| ifx 2026.1 | FAIL | wrong result from 2 images ([ifx report](ifx-coindexed-internal-write.md)) |
| nagfor 7.2 | PASS | |

A coindexed character variable used as the internal file of a WRITE:

```fortran
character(len=8) :: s[*]
...
write (s[other], '(a,i0)') 'from ', this_image()
```

This is valid: an internal file is a `char-variable` (R1203), and nothing
excludes a coindexed one. The write must define `s` on image `other`.

gfortran fetches `s[other]` with `_gfortran_caf_get_from_remote` into a
local temporary, performs the WRITE into that temporary, and never sends
it back (`-fdump-tree-original` shows no `_gfortran_caf_send_to_remote`).
With libcaf_shmem it happens to work: the getter returns a pointer into
the shared segment instead of copying, so the WRITE goes straight into
the other image's memory. With libcaf_gaspi the getter runs on the owning
image and its result is copied, so the written text is discarded.

**Workaround:** write into a local variable and assign it:
`write (buf, ...) ...; s[other] = buf`. libcaf_gaspi cannot fix this: it
never receives a put.
