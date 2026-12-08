# Review round 10 harnesses (review round 9's findings: command keys Git runs, secret names, the line form, command lines, config read forms)

- `m.cpp`: the reviewer's harness of review round 9 (scratch `rv/m.cpp`), unchanged: command keys the list missed
  (`submodule.<name>.update`, `imap.tunnel`, `instaweb.httpd`, `sendemail.smtpServer` / `smtpServerOption`),
  secret names (`openai.key`, `foo.auth`, `foo.credentials`), the line form's key-like continuation, `-z` /
  `--show-origin` rows and command lines (`clone -c` / `--config`, a glued `-c`, `submodule foreach`). Prints
  `LEAK` / `ok` per row. Build: `cl /nologo /EHsc /std:c++latest /utf-8 /I <repo>\src\common m.cpp`.
- `h.cpp`: m.cpp's rows plus a row for every key whose value Git runs (the list of the fix-log, *Round 10*), the
  secret names' variants (any case, `-` / `_` forms) and 22 readable controls, the line form (N2: an open `{` /
  quote / `\`, the separator after a hidden value, a subsection with a space or `=`), command lines (N3: clone's
  `-c` / `--config` / `--config=`, a glued `-c`, options whose value is a command, `submodule foreach`,
  `bisect run`, 6 unchanged controls) and the config read forms (N4: what `GcConfigLogOut` keeps of `config list`,
  `config get [--all] [--regexp] [--show-names] [--url=]`, `--get-urlmatch`, `--name-only`). Output `fails=<n>`.
  Build as m.cpp; `/DBEFORE /I <HEAD's src\common>` first builds HEAD's headers and a copy of HEAD's
  `GcConfigLogOut`.
- `fixture.sh <plug-in folder> <work folder>`: end to end through the Debug `gitclient.spl`'s test seam
  (`seam.exe` - `probe/g4/seam.cpp` - with its `.manifest` in `<work folder>/../bin`): a local repository whose
  configuration holds round 10's keys, a multi-line alias whose next line looks like an entry and a subsection
  with a space, read the classic and Git 2.46's ways; clone's `-c` / `--config` / `--config=` and `submodule
  foreach` whose arguments carry a secret. `secrets-in-log` counts the secrets in the log's commands and outputs;
  the controls check that `user.name`, `user.email`, `remote.origin.url` and `branch.main.merge` stay readable.
  Private Git environment, no server; the clone ends with exit 128 (the seam's class 0 allows no transport) -
  its logged command is what is checked.
- `results.log`: before (HEAD `2bfdbdf5`; the plug-in of the round 9 tree) and after, and the regression runs.
