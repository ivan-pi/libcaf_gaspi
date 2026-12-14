# gfortran: nested submodule loses BIND(C) of C_FUNPTR read from the parent's .smod

Status: **not filed yet** (draft for GCC Bugzilla, component `fortran`).
Reproducer: [`reproducers/gfortran-smod-c-funptr-bindc.f90`](reproducers/gfortran-smod-c-funptr-bindc.f90).

**Cross-check:**

| Compiler + runtime | Result | Comment |
|---|---|---|
| gfortran 16.2 + libcaf_gaspi | FAIL | compile error |
| gfortran 16.2 + libcaf_shmem | FAIL | compile error |
| gfortran 16.2 + OpenCoarrays 2.11.0 | FAIL | compile error |
| ifx 2026.1 | PASS | |
| nagfor 7.2 | PASS | |

Found while implementing PRIF (`src/prif/`, commit 6263f7c).  A grandchild
submodule of `prif` (via `prif_common_s`) failed to compile once
`prif_common_s` used `c_null_funptr`.  Workaround in libcaf_gaspi: keep
`final_proc` as an `integer(c_intptr_t)` address and make every submodule
a direct child of `prif_common_s` without `c_null_funptr` there.

---

## Bugzilla fields

- **Component:** fortran
- **Version:** 16.2.0 (also 9.5, 11.5, 13.3, 15.2 and trunk r16-8100)
- **Keywords:** rejects-valid
- **Summary:**
  `Bogus "Derived type 'c_funptr' must have the BIND attribute" in nested submodule when parent submodule uses C_NULL_FUNPTR`

## Description

A module use-associates `C_FUNPTR` from `ISO_C_BINDING`, a submodule of it
use-associates `C_NULL_FUNPTR`, and a submodule of that submodule
(a grandchild of the module) is rejected: gfortran claims `c_funptr` is an
empty derived type without the BIND attribute.  The grandchild itself does
nothing with `C_FUNPTR`.

### Reproducer (`pr.f90`)

```fortran
module m
  use, intrinsic :: iso_c_binding, only: c_funptr
  implicit none
  interface
    module subroutine s()
    end subroutine
  end interface
end module m

submodule (m) parent
  use, intrinsic :: iso_c_binding, only: c_null_funptr
end submodule parent

submodule (m:parent) child
contains
  module subroutine s()
  end subroutine
end submodule child
```

### Command and actual output

```
$ gfortran -c pr.f90
pr.f90:14:19:

   14 | submodule (m:parent) child
      |                   1
Error: Derived type 'c_funptr' declared at (1) must have the BIND attribute to be C interoperable
pr.f90:14:19:

   14 | submodule (m:parent) child
      |                   1
Warning: Derived type 'c_funptr' with BIND(C) attribute at (1) is empty, and may be inaccessible by the C companion processor
```

The same happens when the three program units are in separate files
compiled one after another.

### Expected output

The file compiles without diagnostics.  The code is valid: each USE
statement accesses entities of the intrinsic module, and the submodules
access the module's entities by host association (F2023 11.2.3, 14.2.2).

### Variants checked (gfortran 16.2.0)

| Variant | Result |
| --- | --- |
| as above | error (BIND attribute) |
| `c_ptr` / `c_null_ptr` instead of `c_funptr` / `c_null_funptr` | error (BIND attribute, for `c_ptr`) |
| parent has `use iso_c_binding` without ONLY | error (BIND attribute) |
| parent uses `c_funloc` or `c_int` instead of `c_null_funptr` | OK |
| parent has no USE | OK |
| module does not use `c_funptr` | OK |
| `child` is a direct child of `m` | OK |
| only `m` and `parent` (no grandchild) | OK |

Two related variants fail with a different bogus error.  They may share a
cause, and flang and nvfortran accept both:

| Variant | gfortran 16.2.0 |
| --- | --- |
| parent uses `c_funptr` (same entity as the module) | `Symbol 'c_funptr' at (1) conflicts with the symbol at (2)` |
| module has `use iso_c_binding` without ONLY | `Symbol 'c_null_funptr' at (1) conflicts with the symbol at (2)` |

### Compilers and versions

| Compiler | Result |
| --- | --- |
| gfortran 9.5.0 | error |
| gfortran 11.5.0 | error |
| gfortran 13.3.0 | error |
| gfortran 15.2.0 | error |
| gfortran 16.2.0 | error |
| gfortran 16.0.1 20260315 (trunk r16-8100-g3aca3bae8ee) | error |
| LLVM flang 23.1.6 | OK |
| nvfortran 24.1 | OK |

This is not a regression within the versions tested.

### Probable cause

The parent's `m@parent.smod` writes `c_null_funptr` with its type pointing to
the wrong symbol.  Excerpt (`zcat m@parent.smod`):

```
(2 'C_funptr' '__iso_c_binding' '' 1 ((DERIVED ... IS_BIND_C IS_C_INTEROP PRIVATE_COMP) ...
16 'c_funptr' '__iso_c_binding' '' 1 ((PROCEDURE ... FUNCTION GENERIC IS_ISO_C ...
17 'c_null_funptr' '__iso_c_binding' '' 1 ((PARAMETER ... IS_BIND_C IS_C_INTEROP IS_ISO_C) () (
DERIVED 16 0 1 1 VOID ()) ...
```

Symbol 2 is the derived type `C_funptr`, and it carries `IS_BIND_C`.
Symbol 16 is the generic `c_funptr` name (the generic interface that shares
the type's name).  `c_null_funptr` is typed as `DERIVED 16`.  When the
grandchild reads the `.smod`, it takes symbol 16 as the derived type, which
has no components and no BIND attribute, and the check for C
interoperability fails.  `m.mod` (which has no `c_null_funptr`) is fine.

### Duplicates searched

GCC Bugzilla (component `fortran`): comment text containing "must have the
BIND attribute to be C interoperable" and "is empty, and may be
inaccessible", and summaries containing `c_funptr`, `c_ptr` or
`iso_c_binding`.  No report matches.  Related:

- PR 103931 (NEW, known to fail 9.2-9.4): `Type name "c_ptr" is ambiguous
  when iso_c_binding is imported both directly and indirectly`.  It is also
  about the generic `c_ptr` / `c_funptr` name and the derived type getting
  mixed up when read back from module files, through a chain of modules
  rather than submodules.  The two may share a root cause in `module.cc`;
  worth adding as "See Also".
- PR 114475 (fixed in 14): a different submodule plus `iso_c_binding` issue
  (specification expressions).
