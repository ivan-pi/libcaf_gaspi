# ifx: LOCK of a lock held by a failed image gives the wrong STAT

- **Affects:** Intel ifx 2026.1.0
- **Found by:** `tests/fortran/failed_holder.f90`
- **Upstream:** not reported yet (low priority)

LOCK of a lock held by a failed image sets `STAT_LOCKED_OTHER_IMAGE`
instead of `STAT_UNLOCKED_FAILED_IMAGE` (F2023 11.7.10). Moot in
practice, since ifx does not detect failed images.

**Workaround:** none needed in libcaf_gaspi.
