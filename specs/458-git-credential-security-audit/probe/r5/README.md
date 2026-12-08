# Review round 5 harnesses (review round 4's findings V4-3 .. V4-5)

Private Git environment (`GIT_CONFIG_NOSYSTEM=1`, `HOME` / `GIT_CONFIG_GLOBAL` in the work folder,
`GIT_TERMINAL_PROMPT=0`), the SSH server is the audit's logging server on 127.0.0.1
(`evidence/R5/sshsrv.py`, port 22959); work folders and build outputs stay in scratch.

- `fixture.sh <plug-in folder> <work folder> [tests]`: v44fg / v44bg (V4-4: a fetch with `core.sshCommand ssh`
  whose sign-in channel's server is stopped once Git is admitted - seam flag 8192 - so the askpass cannot reach
  it; the empty passwords the server got), v43 (V4-3: the merge tool's run without a job - Debug fault 16 - so
  only Git is ended by the Cancel and the tool saves into the file 2 s later: its BACKUP must stay), v43held
  (measure: a tool's shell whose exit a debugger holds for 8 s - what the job counts), v43c (control: the job
  empties at once, the BACKUP goes), v45 (V4-5: the folder listings of a run of five files in two folders).
  Review round 8: v44fgenv / v44bgenv - v44fg / v44bg with `SSH_ASKPASS_PROMPT=confirm` inherited from the
  user's environment (it switched V4-4 off: 6 empty attempts each before the fix, 0 after).
  Needs `seam.exe` (`probe/g4/seam.cpp`) with its `.manifest` and `holder.exe` in `<work folder>/../bin`.
- `holder.cpp`: a debugger that attaches to the process whose id a file names and holds its exit for a while.
  Build: `cl /nologo /EHsc /std:c++latest holder.cpp`.
- The trust scan's freed copies (round 4's leftover): `probe/r4/fixture.sh <plug-in> <work> na`.
- `results.log`: before (HEAD `fd587f45` + the round's Debug seams only, with HEAD's `tcgitaskpass.exe`) and after.
