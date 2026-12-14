# gfortran: MODULE PROCEDURE rejects a dummy procedure whose interface is BIND(C)

Status: **not filed yet** (draft for GCC Bugzilla, component `fortran`).
Reproducer: [`reproducers/gfortran-modproc-bindc-dummy.f90`](reproducers/gfortran-modproc-bindc-dummy.f90).

**Cross-check:**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | FAIL | compile error |
| gfortran 16.2 + libcaf_shmem | FAIL | compile error |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | compile error |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

Found while writing the PRIF stubs (`src/prif/prif_stub_s.F90`): the
`final_proc` dummy of `prif_allocate_coarray` is declared with
`procedure(prif_coarray_cleanup_interface), pointer`, and that abstract
interface is `bind(C)`.  Workaround used in libcaf_gaspi: write the body as
`module subroutine name(args)` with the full interface repeated, instead of
`module procedure name`.

---

## Bugzilla fields

- **Component:** fortran
- **Version:** 16.2.0 (also seen on trunk r16-8100)
- **Keywords:** rejects-valid
- **Summary:**
  `[13/14/15/16/17 Regression] MODULE PROCEDURE: bogus "Interface of 'p' must be explicit" for dummy procedure with BIND(C) interface`

(The regression tag in the title is our guess from the bisection below; a
maintainer may adjust it.)

## Description

A separate module procedure defined with the `MODULE PROCEDURE name` form is
rejected when one of its dummy arguments is a dummy procedure (pointer or
not) declared with `PROCEDURE(iface)`, where `iface` has `BIND(C)`.  The same
code is accepted when the body is written as `MODULE SUBROUTINE s(p)` with
the declarations repeated, or when `BIND(C)` is removed from the interface.
No submodule is needed: the separate module procedure can be in the module's
own `CONTAINS` section.

### Reproducer (`pr.f90`)

```fortran
module m
  implicit none
  abstract interface
    subroutine cb() bind(c)
    end subroutine cb
  end interface
  interface
    module subroutine s(p)
      procedure(cb) :: p
    end subroutine s
  end interface
end module m

submodule (m) sm
contains
  module procedure s
  end procedure s
end submodule sm
```

### Command and actual output

```
$ gfortran -c pr.f90
pr.f90:16:20:

   16 |   module procedure s
      |                    1
Error: Interface of 'p' at (1) must be explicit
```

### Expected output

The file compiles without diagnostics.

### Variants checked (gfortran 16.2.0)

| Variant | Result |
| --- | --- |
| as above | error |
| `procedure(cb), pointer, intent(in) :: p` (the original case) | error |
| `cb` with arguments, body calls `p` | error |
| `cb` a non-abstract `interface` body with `bind(c)` | error |
| separate module procedure in the module's own `contains` (no submodule) | error |
| `bind(c)` removed from `cb` | OK |
| body written as `module subroutine s(p)` + `procedure(cb) :: p` | OK |

### Other compilers and versions

| Compiler | Result |
| --- | --- |
| gfortran 9.5.0 | OK |
| gfortran 11.5.0 | error |
| gfortran 13.3.0 | error |
| gfortran 15.2.0 | error |
| gfortran 16.2.0 | error |
| gfortran 16.0.1 20260315 (trunk r16-8100-g3aca3bae8ee) | error |
| LLVM flang 23.1.6 | OK |
| nvfortran 24.1 | OK |

### Why the code is valid (F2023, 24-007)

- 15.6.2.5 p3: the interface of a procedure defined by a
  *separate-module-subprogram* "is explicitly declared by the
  *mp-subprogram-stmt* to be the same as its module procedure interface body".
  So `p` in the body has the same characteristics as in the interface body.
- 15.4.3.6 p2: when *proc-interface* is an *interface-name*, it "specifies an
  explicit specific interface" for the declared entities.  `p` therefore has
  an explicit interface in both places.
- `BIND(C)` without `NAME=` is allowed on an abstract interface body
  (C1561 only forbids `NAME=` there).

### Probable cause

The error comes from the check added for PR fortran/85877 (ChangeLog
2023-03-19) at the end of `resolve_fl_procedure` in `resolve.cc`:

```c
  /* F2018:15.4.2.2 requires an explicit interface for procedures with the
     BIND(C) attribute.  */
  if (sym->attr.is_bind_c && sym->attr.if_source == IFSRC_UNKNOWN)
```

For `MODULE PROCEDURE s`, `gfc_match_submod_proc` (`decl.cc`) builds the
body's dummies with `gfc_copy_dummy_sym` (`symbol.cc`).  That copies the
attributes, including `is_bind_c` inherited from `cb`, but the copy of the
dummy procedure `p` keeps `if_source == IFSRC_UNKNOWN` (and no
`ts.interface`), so the new check treats it as a BIND(C) procedure with an
implicit interface.  The `MODULE SUBROUTINE s(p)` form declares `p` afresh
from `procedure(cb)`, so it is not affected.  gfortran 11.5.0 also fails,
which suggests the PR 85877 change was backported to the 11 and 12 branches.

### Duplicates searched

GCC Bugzilla (component `fortran`): comment text containing
"must be explicit", the open submodule bugs under meta-bug PR 121381
(93424, 104630, 121204, 121379 and the fixed ones), and summaries matching
"bind(c) interface", "BIND(C) procedure", "bind(c) dummy" and "abstract
interface".  No report matches.  Related but different:

- PR 85877: introduced the check that misfires here.
- PR 119078 (fixed in GCC 15): abstract BIND(C) interfaces and dummy
  arguments wrongly treated as global symbols.  Different symptom; GCC 15.2
  still shows this bug.
- PR 121204: wrong code for a dummy procedure in a submodule MODULE
  PROCEDURE (non-BIND(C) interface).
