# gfortran: ISO_FORTRAN_ENV has no STAT_UNLOCKED_FAILED_IMAGE

- **Affects:** gfortran 16.2
- **Found by:** `tests/fortran/failed_holder.f90`
- **Upstream:** not filed yet

`STAT_UNLOCKED_FAILED_IMAGE`, added in F2018, is missing
from gfortran's ISO_FORTRAN_ENV, so a program that uses it does not compile.
libcaf_gaspi returns 6002 (`GFC_STAT_UNLOCKED_FAILED_IMAGE` in libgfortran)
for LOCK of a lock held by a failed image.

**Workaround:** `tests/fortran/failed_holder.f90` hard-codes 6002.
