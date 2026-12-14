# ifx: CO_MAX and CO_MIN leave a character argument unchanged

- **Affects:** Intel ifx 2026.1.0
- **Found by:** `tests/fortran/collectives_more_types.f90`
- **Upstream:** not reported yet
- **Reproducer:** [`reproducers/ifx-co-max-character.f90`](reproducers/ifx-co-max-character.f90)

`CO_MAX` and `CO_MIN` on a character variable return without changing
it. F2023 16.9.53 and 16.9.54 allow character arguments.

**Workaround:** none needed in libcaf_gaspi.
