# G1 before / after harnesses

- `drv.cpp` + `mk.cmd <old|new>`: compiles `src/saltests/git457_tests.inc` and `git458_tests.inc`
  with a stand-alone `CHECK` against the HEAD header copies (`old\`, made with
  `git show 1d45df16:src/common/<salgitcred.h|salgitrules.h|salgitparse.h>`) or the tree's headers
  (`new`). `before_rows.log`: 342 checks, 35 failed (all 458 rows); `after_rows.log`: 436 checks, 0 failed.
- `before_b.cpp` + `mkb.cmd`: the old behaviour behind the rules that are new functions (R5-5 SSH
  host compare, R6-3 erase leaving a secret copy) against `old\`; output `before_newrules.log`.
- Build outputs and `old\` stay out of the repository (run from a scratch copy of this folder).
