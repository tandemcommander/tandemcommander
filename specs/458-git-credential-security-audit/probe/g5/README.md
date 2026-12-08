# G5 before / after harnesses (the Sign In dialog, the sign-in question, the Git window)

Private Git environment (`GIT_CONFIG_NOSYSTEM=1`, `HOME` / `USERPROFILE` in the work folder,
`GIT_TERMINAL_PROMPT=0`); no server; the real Git Credential Manager is never run (the R4-3 case lists
Git's reading order with `git config --includes` instead of running `credential fill`). Work folders and
build outputs stay in scratch.

- `si.cpp`: loads a **Debug** `gitclient.spl` and calls its test export `GcTest458SignIn`
  (`gcsignin.cpp`, Debug only): the Sign In dialog's own functions without the window - `remotes`,
  `fill` / `approve` / `reject <url>`, `gcm <global|local>[,apply]`, `storage <helper value>`,
  `readconfig` (the command log's output). `GC458_LIMITMS` overrides the 30 s limit,
  `GC458_FAILWRITE` makes Git refuse the write of Use Git Credential Manager (R4-8 fault).
  Build: `cl /nologo /EHsc /std:c++latest si.cpp`.
- `fixture.sh <plug-in folder> <work folder> [cases]`: d (R4-1), a (R4-3), a2 (R4-8), c / wt (R4-7),
  remotes (R4-9 / R6-7), inline (R6-6), limit (R7-1: a `store` helper whose file is a pipe that never
  answers); review round 1: wb (V1-1, ops `wbapprove` / `wbfill`: the dialog's approve and fill through
  `GcRunWaitBox` with a hidden owner window, the freed blocks holding the secret counted) and case
  (N4: a remote whose host has capitals - what Git's store helper keeps and whether Git's own fetch
  finds it); review round 2: failcase (V2-5, op `failure`: the outcome text of a refused run for a remote
  written `https://Example.com/...` with `credential.Example.com.helper` - does it name that helper); review
  round 3: cfgscan (H, op `cfgscan`: the dialog's configuration reads - its records, the helpers for the
  remote, the user's levels, the Git Credential Manager plan - with an inline helper that embeds a password,
  the freed blocks holding it counted; `results.log` of `../r3`). Needs `si.exe` and `mark.exe` (`evidence/R4/mark.cpp`) in `<work folder>/../bin`.
- R8-1: `../g4/fixture.sh ... t13` (G4's seam, new flag 64: the Git window's cleanup of a clone that did
  not finish, `GcCloneRemoveLeft`, after a clone whose ssh question was cancelled).
- `results.log`: before (the plug-in at `0e88d2f5` with the seam and the refactor only) and after.
