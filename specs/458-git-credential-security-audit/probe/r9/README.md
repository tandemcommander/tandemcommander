# Review round 9 harnesses (review round 8's R8-S1: secrets in command values in the command log)

- `h.cpp`: the reviewer's harness of review round 8 (25 rows of a command under `alias.*` through the command
  log's path - `SalGitRedactConfigOutput` then `SalGitLogExcerpt`, the `-z` and the line listing) unchanged,
  plus the command line part: what the log shows of `-c <key>=<value>` and `config [set] <key> <value>`
  (`GcCommandText`: `SalGitRedactConfigArgs`, quoting, `SalGitRedact`) with 3 readable controls.
  Build: `cl /nologo /EHsc /std:c++latest /utf-8 /I <repo>\src\common h.cpp` (in a scratch folder); `/DBEFORE`
  builds HEAD's command line text (no `SalGitRedactConfigArgs`) against HEAD's headers. Output `fails=<n>`.
- `fixture.sh <plug-in folder> <work folder>`: end to end through the Debug `gitclient.spl`'s test seam
  (`seam.exe` - `probe/g4/seam.cpp` - with its `.manifest` in `<work folder>/../bin`): a local repository with
  the 15 forms under `alias.f1..f15` and `core.sshCommand`, read as the plug-in reads configuration
  (`config -z --list`, `--list`, `--get-regexp`, `--get`) and commands whose own arguments carry such a value;
  `secrets-in-log` counts the secrets in the log's commands and outputs; the controls check that `user.name`,
  `remote.origin.url` and `branch.main.merge` stay readable. Private Git environment, no server.
- `results.log`: before (HEAD `53dc69b2`; the plug-in of the round 8 tree - `src/` unchanged since `672d4046`)
  and after.
