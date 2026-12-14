# gfortran: two CO_BROADCAST calls on a type with an allocatable component ICE

- **Affects:** gfortran 16.2
- **Found by:** `tests/fortran/broadcast_alloc_comp.f90`
- **Upstream:** not filed yet
- **Reproducer:** [`reproducers/gfortran-co-broadcast-ice.f90`](reproducers/gfortran-co-broadcast-ice.f90)

Two `CO_BROADCAST` calls on a derived type with an allocatable component
in one scope crash the compiler (internal compiler error in
`gimplify_var_or_parm_decl`).

**Workaround:** put each `CO_BROADCAST` in its own procedure.
