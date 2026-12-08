# Review round 16 harnesses (review round 15's findings: an echo whose $0 is empty, a shell's name, a placeholder, `environment`, a script path or ssh's configuration file skipped the backward hiding; the maintainer's final rule)

- `m.sh`, `h.cpp`: the reviewer's harnesses of review round 15, with the E1 - E4 cases added and
  `GIT_SSH_VARIANT=ssh` set by the fixer (without it Git refuses a port for a command whose first word is not ssh's,
  "ssh variant 'simple' does not support setting port", and D2 / D6 / D13 / E3 never run the command). Run
  `m.sh <work> </dev/null` - D3 / D4 / D13 / E4 end in a shell that reads its standard input. Its output - Git
  2.51.1 for Windows' stderr of D1 - D13 and E1 - E4, private configuration, MSYS path conversion off - is in `err/`.
  `h.cpp file <files>` - each file through the redaction (`SalGitRedact`), the command log (`SalGitLogExcerpt`), the
  message of a failed run (`SalGitRunMessage`) and the progress window (`CSalGitOutputBuffer`): `leak redact= log=
  msg= win=` and the sinks' text; `h.cpp cost` - adversarial inputs.
- `p16.cpp`: the final rule's costs through the four sinks, the window fed by the plug-in's reader
  (`CSalGitLineBuffer`): a 1 MiB line and a 1 MiB `$0`, 100,000 lines before one echo, 1 MiB of echoes whose `$0`
  is empty / `bash` / a script path, 1 MiB of CR-ended progress lines, CR-in-line echoes, 100,000 markers in a row.
  Build: `cl /nologo /EHsc /O2 /std:c++latest /utf-8 /I <repo>\src\common p16.cpp` (also `h.cpp`).
- The matrix of round 13 (`probe/r13/matrix.sh`, `mkmatrix.py`, `matrix.cpp`) is extended here - see its header:
  `hidden_r16` - a command whose last line is empty, CRLF-empty, `bash`, `/usr/bin/bash`, `/bin/sh`,
  `exec /bin/bash`, `environment`, `--`, `-`, `_`, `/usr/bin/true` or `/usr/bin/false get` after a line that
  fails four ways (not found, `|| exit 1`, `set -u`, a read-only variable); a program that prints lines of Git's
  look-alike forms (diffstat, `rename`, `Total`, `Updating`, `Your branch`, `Switched to`, ...) before failing;
  leading empty lines. Readable additions: ssh's configuration with two bad options, a nested `bash -c`, Git's own
  lines before a hook's error. `matrix.cpp` counts the final rule's cost: lines before the last echo marker that
  are not of Git's own form, kept / hidden, and the readable cases without a marker (asserted whole).
- `results.log`: before (HEAD `ea2cec8e`'s headers) and after - the reviewer's measured cases, the costs, the
  matrix, the round's saltests rows compiled alone, the earlier rounds' harnesses and the plug-in fixtures.
