# OpenCoarrays: `teams_num_images` and `teams_this_image` pass a child team to NUM_IMAGES and THIS_IMAGE

- **Affects:** OpenCoarrays 2.11.0 test suite (`src/tests`)
- **Found by:** running the tests with gfortran 16.2 (libcaf_gaspi and
  libcaf_shmem), ifx 2026.1 and NAG 7.2
- **Upstream:** not filed yet (draft GitHub issue for
  sourceryinstitute/OpenCoarrays below)
- **Workaround:** none; libcaf_gaspi follows the standard here, so the
  test fails with it (as with ifx or NAG).

**Title:** `teams_num_images` / `teams_this_image`: TEAM argument must identify the current or an ancestor team

Files: `src/tests/unit/teams/teams_num_images.f90`,
`src/tests/unit/teams/teams_this_image.f90`.

Both tests form a team and then, still in the initial team, ask about the
new (child) team:

```fortran
form team(MOD(me, 2) + 1, team)
j2 = num_images(team)            ! teams_num_images.f90
j3 = num_images(MOD(me, 2) + 1)  ! teams_num_images.f90
```

```fortran
form team(1, team, new_index=...)
j3 = this_image(team)            ! teams_this_image.f90, before CHANGE TEAM
res = this_image(caf, team)
j4 = this_image(caf, 1, team)
```

The standard does not allow these references:

- 16.9.156 NUM_IMAGES: "TEAM shall be a scalar of type TEAM_TYPE ... with
  a value that identifies the current or an ancestor team." and
  "TEAM_NUMBER ... shall identify the initial team or a sibling team of the
  current team." In the initial team, the number of a child team is neither.
- 16.9.208 THIS_IMAGE: TEAM "shall be a scalar of type TEAM_TYPE ... whose
  value identifies the current or an ancestor team."

A team formed by FORM TEAM is a child of the current team until CHANGE
TEAM makes it current, so these calls are invalid. NAG stops with "TEAM
argument to NUM_IMAGES does not identify the current team or an ancestor
team" (and the same for THIS_IMAGE); ifx stops with "Image 8 was given a
bad team ID". gfortran accepts them.

**Suggested fix:** ask about the child team inside `CHANGE TEAM (team)`,
where `num_images()`, `this_image()` and `num_images(team_number)` for a
sibling are valid; the checks after `change team` in
`teams_this_image.f90` already do this. Outside, query only the current
team or `get_team(initial_team)`.
