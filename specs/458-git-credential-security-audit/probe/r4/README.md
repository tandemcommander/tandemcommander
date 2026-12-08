# Review round 4 harnesses (review round 3's findings V3-1 .. V3-3, notes a and b)

Private Git environment (`GIT_CONFIG_NOSYSTEM=1`, `HOME` / `GIT_CONFIG_GLOBAL` in the work folder,
`GIT_TERMINAL_PROMPT=0`), the SSH server is the audit's logging server on 127.0.0.1
(`evidence/R5/sshsrv.py`); work folders and build outputs stay in scratch.

- `fixture.sh <plug-in folder> <work folder> [tests]`: v31fg / v31bg (V3-1: a foreground / background fetch
  with `core.sshCommand` and no sign-in session - run with a plug-in folder **without** `tcgitaskpass.exe`),
  v31chan (the same with the askpass present and the channel's server failing, seam flag 1024), v31own /
  v31userask (controls: Git's own ssh keeps batch mode; the user's own `SSH_ASKPASS` still runs), v31retry
  (`GcCredServerEnsure` after a failed start), v33 / v33b (V3-3: a merge tool that sleeps, cancelled through
  the seam's flag 2048; a pre-existing untracked file of the pattern kept; a backup whose file the tool
  changed kept), na (note a: `config -z --list` past 64 KiB, seam flag 4096, and the trust scan), nb (note
  b: `GcGitOwnSsh` with a Git shim that does not answer once). Needs `seam.exe` (`probe/g4/seam.cpp`),
  `chain.exe` (`probe/g4/chain.cpp`) and `r4.exe` with their `.manifest` files in `<work folder>/../bin`
  (copy the manifests before the first run: Windows caches an exe's missing manifest - the plug-in then
  fails to load with error 182), the shim's `git.exe` in `<work folder>/../shim`.
- `r4.cpp`: calls an (op, arg) test export of the Debug plug-in - `GcTest458Chan` (`failstart`, `start`,
  `sleep`, `ownssh`, `ownsshretry`) or `GcTest458Trust` (`trustscan`) - for each pair in one process.
  Build: `cl /nologo /EHsc /std:c++latest r4.cpp`.
- `hangshim.cpp`: a `git.exe` outside the Git folder that does not answer once (the file `hang` next to
  it). Build: `cl /nologo /EHsc /std:c++latest /Fe:git.exe hangshim.cpp`.
- `results.log`: before (HEAD `498a7daf` + the round's seams) and after, and the reviewer's `redact.cpp`
  (review 3) against HEAD's and the tree's headers.
