# Review round 12 harnesses (review round 11's findings: the echo rules of round 11 hid readable errors, let a quoted command of several lines through and were quadratic)

- `o.cpp`, `w.cpp`, `p.cpp`, `l.cpp`, `f.err`: the reviewer's harnesses of review round 11 (scratch `rv12/`), unchanged.
  `o.cpp` - rows A-M through `SalGitLogExcerpt` (the command log), `SalGitRunMessage` (the message of a failed
  run) and `CSalGitOutputBuffer` (the progress window): ssh's message about its configuration file in a home
  folder with a space / Windows OpenSSH's backslashes (SHOULD 2), a hook's script in a folder with a space and
  under `C:\hooks` (SHOULD 1), a server's hook, a hook that could not start, Git's own submodule command,
  "external filter ... signaled that" (6), "unable to start 'show' for object" (SHOULD 5), controls; then the
  costs (SHOULD 3). `w.cpp` - the progress window over two steps (SHOULD 1) and a message start without its end
  (SHOULD 5). `p.cpp` - one long line of a commit body through the log excerpt (SHOULD 3). `l.cpp <f.err>` - Git
  2.51.1's stderr for `filter.x.clean = "sh -c 'cat >/dev/null'<LF>curl -s -u bob:SEKRET77 ..."` (SHOULD 4),
  `leaks: log= message= window=`. Build: `cl /nologo /EHsc /O2 /std:c++latest /utf-8 /I <repo>\src\common <x>.cpp`.
- `fixture.sh <plug-in folder> <work folder>`: end to end through the Debug `gitclient.spl`'s test seam (`seam.exe`
  - `probe/g4/seam.cpp` - with its `.manifest` in `<work folder>/../bin`), Git 2.51.1, private configuration,
  127.0.0.1 only: a clean filter of two lines with a quote on the first (SHOULD 4: `secrets-in-log`), a commit-msg
  hook whose script lies under `my repo` prints lint output and fails (SHOULD 1: the lint line, the script's path
  and error readable in the log and the message), ssh's "Bad configuration option" of `John Doe/.ssh/config`
  (SHOULD 2).
- `results.log`: before (HEAD `3faf0a9e`'s headers; the round 11 plug-in) and after, the saltests rows
  `TestGit458R12` compiled alone (Release, and their cost rows in Debug), and the regression runs.
