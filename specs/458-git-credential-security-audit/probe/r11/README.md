# Review round 11 harnesses (review round 10's findings: Git's echoes of a configured command, config's value options, the config log with Git's options first, short option clusters)

- `measure.sh`, `measure2.sh`, `measure3.sh <work folder>`: what Git 2.51.1 (Git for Windows, its bash as `sh`) prints
  on stderr when a configured command fails - credential helpers (a syntax error, a missing program, `quit`, a command
  of two lines), `core.sshCommand` / `GIT_SSH_COMMAND` / a `ProxyCommand` in it, `core.gitProxy`, clean / smudge /
  process filters, textconv, `diff.<driver>.command`, `diff.external`, `gpg.program`, `gpg.ssh.program`,
  `gpg.ssh.defaultKeyCommand`, `core.editor`, `core.fsmonitor`, a trailer command, a merge driver, `submodule
  foreach`, `submodule.<name>.update`, `remote.<name>.uploadpack` / `--upload-pack`, an alias, `rebase -x`; a hook's and
  a helper script file's own error; ordinary Git errors as controls. Private Git environment (`GIT_CONFIG_NOSYSTEM=1`,
  `HOME` / `GIT_CONFIG_GLOBAL` in the work folder), only 127.0.0.1 (a closed port), never the user's helpers.
- `measured.log`: their output, the work folder written `C:/work`, a carriage return written `<CR>` ("=== <name>",
  "E| <stderr line>", "O| <stdout line>").
- `t.cpp`: the reviewer's harness of review round 10 (scratch `rv11/t.cpp`), unchanged - prints `LEAK` / `ok` per row,
  `leaks=<n>`. Build: `cl /nologo /EHsc /std:c++latest /W3 /utf-8 /I <repo>\src\common t.cpp`.
- `h.cpp <measured.log> [-v]`: part 1 runs every block of `measured.log` through `SalGitLogExcerpt` (the command
  log), `SalGitRunMessage` (the message of a failed run) and `CSalGitOutputBuffer` (the progress window, line by
  line) and checks its secret `SEKnn` is gone - `control-*` blocks must come back unchanged; part 2 command lines
  (config's `--default` / `--value` / `--comment`, short option clusters of clone / rebase / difftool, controls);
  part 3 what `GcConfigLogOut` keeps with Git's options before `config`. Output `fails=<n>`. Build as t.cpp;
  `/DBEFORE /I <HEAD's src\common>` builds HEAD's headers and a copy of HEAD's `GcConfigLogOut` guard.
- `fixture.sh <plug-in folder> <work folder>`: end to end through the Debug `gitclient.spl`'s test seam (`seam.exe` -
  `probe/g4/seam.cpp` - with its `.manifest` in `<work folder>/../bin`): the plug-in's own command log ("  err:"
  since this round) and the message of a failed run ("message:") for a clean filter and a repository's
  `core.sshCommand` with a syntax error / a missing program, a credential helper that says `quit` and one with a
  syntax error (a local HTTP server on 127.0.0.1 answering 401); `-c <k>=<v> config --get`, `-c <k>=<v> config
  --list`, `-C <dir> config get`. `secrets-in-log` counts the secrets in the log and the message,
  `echoed-by-git` in Git's raw stderr (the row reaches the echo); controls: `user.name` and Git's "does not appear
  to be a git repository" stay readable.
- `results.log`: before (HEAD `dceddab8`) and after, and the regression runs.
