# ifx: an internal WRITE to a coindexed variable is lost

- **Affects:** Intel ifx 2026.1, `-coarray=shared`
- **Found by:** two example programs in Thomas Koenig's
  [coarray tutorial](https://github.com/tkoenig1/coarray-tutorial/blob/main/tutorial.md), 2026-12-14
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/coindexed-internal-write.f90`](reproducers/coindexed-internal-write.f90)

**Cross-check (1, 2 and 3 images):** as in
[the gfortran report](gfortran-coindexed-internal-write.md): ifx FAIL
(wrong result from 2 images), gfortran with OpenCoarrays FAIL (the same),
nagfor PASS.

`write (s[other], fmt) ...` leaves `s` on image `other` unchanged; the
written text never reaches that image. The code is valid
(R1203 allows any character variable as an internal file).

**Workaround:** write into a local variable and assign it to `s[other]`.
