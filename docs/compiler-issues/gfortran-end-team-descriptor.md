# gfortran: the library gets no descriptor at END TEAM or MOVE_ALLOC

- **Affects:** gfortran 16.2
- **Found by:** `tests/fortran/teams.f90`, `tests/fortran/move_alloc_coarray.f90` (PR #6)
- **Upstream:** not filed yet (enhancement)

At END TEAM, the coarrays allocated in the team must be deallocated
(F2023 11.1.5.2), but gfortran leaves that to the library and does not
pass the variables' descriptors. MOVE_ALLOC hands a token to another
variable without telling the library. So the library cannot nullify a
scalar coarray allocated in a team, nor the target of a MOVE_ALLOC done
inside a team.

**Proposal:** pass the descriptor, or let gfortran deallocate team
coarrays itself at END TEAM.

**Workaround:** at DEALLOCATE, libcaf_gaspi nullifies the descriptor
recorded at registration only if it still points at the coarray's memory.
