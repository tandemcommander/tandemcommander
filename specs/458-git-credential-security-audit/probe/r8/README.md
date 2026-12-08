# Review round 8 harnesses (review round 7's findings)

- `fakessh.cpp` (N2): what `tcgitaskpass.exe` does with each reply of its channel for an SSH password question.
  It stands in for ssh: a copy of itself named `ssh.exe`, in a job, serves a pipe of the channel's name shape (its
  own pid, so the askpass's F2 check passes) that writes one fixed reply, and starts the askpass with
  `alice@127.0.0.1's password: `. `ssh-ended=1` = the askpass ended its ssh parent (exit code 1 of the copy).
  Build: `cl /nologo /EHsc /std:c++latest fakessh.cpp` (in a scratch folder); run:
  `fakessh.exe <tcgitaskpass.exe> refuse bad empty junk refusemore answer nosrv`.
- SHOULD 1 (an inherited `SSH_ASKPASS_PROMPT`): rows `v44fgenv` / `v44bgenv` of `probe/r5/fixture.sh`.
- SHOULD 2 (secrets in config values): the reviewer's harness (`h.cpp`, 2 x 25 rows through
  `SalGitRedactConfigOutput` / `SalGitLogExcerpt`) and saltests `TestGit458R8`.
- `results.log`: before (HEAD `d2f0c8c2`, the plug-in built of `61fee0cb` - the askpass and `GcEnvironment` are
  unchanged since) and after.
