# G4 before / after harnesses (process, SSH, the one refusal)

All runs use a private Git environment (`GIT_CONFIG_NOSYSTEM=1`, `GIT_CONFIG_GLOBAL` and `HOME` in
the work folder, `GIT_TERMINAL_PROMPT=0`) and servers on 127.0.0.1 only; work folders and build
outputs stay in scratch, never in the repository.

- `seam.cpp`: loads a **Debug** `gitclient.spl` stand-alone and calls its test export
  `GcTest458Run` (Debug only, `gcprocess.cpp`): one run through the plug-in's own `GcRun` - session,
  ssh handling, arguments, environment - and prints the exit, the sign-in outcome, the questions a
  "Git window" saw and the command line / environment of every Git process the plug-in started.
  Flags: 1 background, 2 untrusted, 4 a Git window that cancels every question, 8 / 16 the R8-4
  fault seams (the process cannot be put in its job / no job), 32 (G2, R1-4) the session token's
  UTF-16 copies left in memory when the run ends, 256 (review round 1, V1-3) the run's question
  marked cancelled before the clone cleanup, 512 (N6) a command log whose kept output is printed; review
  round 4 (`probe/r4`): 1024 the sign-in channel's server cannot start, 2048 the run is cancelled after
  `GC458_CANCELMS` ms, 4096 the freed-block scan of 128 for a run that is not Secret.
  `async.cpp` (review round 1, V1-4): `GcTest458Async` - a busy-flag caller of `GcAsync` whose worker
  cannot be made (Debug fault seam `GC458_FAILASYNC`); review round 2: modes 2 / 3, a caller without a busy
  state (`GcAsyncSay`: the amend's message, a branch's unmerged count, the reset's question, a file viewed
  or compared, Jump To) - told the system's text or not. Build:
  `cl /nologo /EHsc /std:c++latest seam.cpp`.
- `chain.cpp`: an `SSH_ASKPASS` that logs its ancestor chain (pid, image, creation time) to
  `CHAINLOG` and answers nothing - the MSYS fork-stub measurement of T014.
- `fixture.sh <plug-in folder> <work folder> [t1 .. t11 t10head]`: Git fixtures against the audit's
  logging SSH server (`evidence/R5/sshsrv.py`, port 22958); counts the empty passwords the server
  received and checks for a left `index.lock`. t1 checkout in a partial clone, t2 reset in an LFS
  clone, t3 background fetch with `core.sshCommand`, t4 pull with a cancelled LFS question, t5
  checkout with a cancelled question, t6 mergetool environment, t7 R4-4 (`r4_7.sh`), t8 ssh_config
  alias in a private `~/.ssh/config`, t9 `git credential reject`, t10 / t11 R8-4 fault seams,
  t10head the environment HEAD gave a run without a job, t12 (G2, leftover L2) a fetch with
  `core.sshCommand` whose job cannot be made; review round 1: t14 (N2) Use Git Credential Manager's
  config write - no session, t15 (V1-3) a finished clone whose question was cancelled is kept, t16 (N6)
  the command log of `config --list` / `--get-regexp` with an inline helper's password and an
  `http.extraHeader` token; review round 2: t17 (V2-1) a token in a `url.<base>.insteadOf` /
  `pushInsteadOf` key and an API key's value in the command log of `config -z --list`, `--list`, `--get-regexp`. Needs `seam.exe` and `chain.exe` /
  `mark.exe` (from `evidence/R4/mark.cpp`) in `<work folder>/../bin`.
- `r4_7.sh`: `evidence/R4/test7.ps1` through the seam - an untrusted switch whose `.lfsconfig` names
  a local 401 server; the user's credential helper and `GIT_ASKPASS` are marker programs.
- `https_bg.sh`: an https question refused without the user (background / untrusted fetch) keeps
  Git's own "could not read Username for '...'" message (457's failure note names the server from it).
- `timing.sh <plug-in folder> <work folder> [N]`: stage and commit wall time through the seam.
- `pure/drv.cpp` + `mk.cmd <before|after>`: `git457_tests.inc` + `git458_tests.inc` with a
  stand-alone `CHECK` against `src/common`; `before_rows.log` (header at `08247846`): 446 checks,
  3 failed (leftover B rows); `after_rows.log`: 554 checks, 0 failed. Review round 1 ran the same rows
  with HEAD's headers (V1-5 / N4 rows: 35 failed of 757; N6's rows need the new functions, left out)
  and the tree's (778 checks, 0 failed): `pure/r1_before_rows.log`, `pure/r1_after_rows.log`.
- `results.log`: the RESULT lines before (the plug-in at `08247846` + the seam) and after.
