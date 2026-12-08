# Review round 15 harnesses (review round 14's findings: the line that failed and the pair of echoes un-hid a secret, a CR at the end of $0's lines, line 1 with the failed word on the last line; the maintainer's decision "security before readability")

- `m.sh`, `m2.sh`, `h.cpp`, `rv.cpp`: the reviewer's harnesses of review round 14 (scratch `rv15/`), unchanged.
  `m.sh <work>` / `m2.sh <work>` - Git 2.51.1's stderr of the A1 - A4 (an indirect program on an earlier line, the
  literal word on the last line), B1 - B6a (two configured commands in one run that end in the same line), C1 - C17
  (bash's line numbers of compound commands, here-documents, CRLF command text, eval, a function, line 1 with the
  literal word last) cases (private configuration, MSYS path conversion off); their output is in `err/`.
  `h.cpp file <files>` - each file through the redaction (`SalGitRedact`), the command log (`SalGitLogExcerpt`), the
  message of a failed run (`SalGitRunMessage`) and the progress window (`CSalGitOutputBuffer`): `leak redact= log=
  msg= win=` and the sinks' text; `h.cpp` alone - hand rows, `h.cpp cost` - adversarial inputs. `rv.cpp` - ordinary
  output through the redaction and the window (`stars` = how many `***`), `rv.cpp cost` - the costs of round 14's
  rules (kept as guards). Build: `cl /nologo /EHsc /O2 /std:c++latest /utf-8 /I <repo>\src\common h.cpp`.
- The matrix of round 13 (`probe/r13/matrix.sh`, `mkmatrix.py`, `matrix.cpp`) is extended here - see its header: at
  every source an indirect program (`command X`, `"${V:-X}"`, `P=X; $P`, `eval`, a function) with `|| exit 1`,
  `|| true` or no fallback and the literal word on a later line; the shapes with every line ending in CR (the last
  too); a command whose last line runs a script (`./check13.sh`, a folder, a bare name) after a line that fails;
  a source `multi` - two credential helpers, an alias with a credential helper, an alias with `core.sshCommand` -
  whose commands are the same, share their last lines, one a suffix of the other, or differ; on the readable side
  hooks / an alias that run `bash lint13.sh` (no folder: over-hidden, a documented limit, Exempt `*`) or `bash
  ./lint13.sh`. `matrix.cpp` also counts the accepted cost: a program's own lines before an echo (`locked13`) kept.
- `results.log`: before (HEAD `08b55e1a`'s headers) and after - the matrix, the reviewer's harnesses, the round's
  saltests rows compiled alone, the earlier rounds' harnesses and the plug-in fixtures.
