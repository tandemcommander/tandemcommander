# Review round 14 harnesses (review round 13's findings: a phrase of Git's on a line of the command, a phrase's start on a line of the command, a program's own diagnostic before the echo, a placeholder for $0, the alias of "while expanding alias", the matrix's clang-format and machine paths)

- `h.cpp`, `m.sh`, `m2.sh`, `cmp.py`: the reviewer's harnesses of review round 13 (scratch `rv14/`), unchanged.
  `m.sh <work>` / `m2.sh <work>` - Git 2.51.1's stderr of the L1 - L11, O1 - O3 and P1 - P3 cases (private
  configuration, MSYS path conversion off; `m2.sh` puts a `vault13` program that prints its own diagnostic on the
  PATH); their output is in `err/` (`L4.err`'s scratch folder written `/tmp/scratch`, a rooted path as measured).
  `h.cpp file <files>` - each file through the redaction (`SalGitRedact`), the command log (`SalGitLogExcerpt`), the
  message of a failed run (`SalGitRunMessage`) and the progress window (`CSalGitOutputBuffer`), `leak redact= log=
  msg= win=` and the sinks' text; `h.cpp` alone - the reviewer's hand rows; `h.cpp cost` - adversarial inputs.
  `cmp.py <committed .inc> <new .inc>` - compares two generated matrices (its regex is slow on the 2.5 MB matrix of
  this round: `cmp2.py <old .inc> <new .inc>` does the same linearly - review round 15, 6). Build: `cl /nologo /EHsc /O2 /std:c++latest /utf-8
  /I <repo>\src\common h.cpp`.
- The matrix of round 13 (`probe/r13/matrix.sh`, `mkmatrix.py`, `matrix.cpp`) is extended here - see its header and
  `results.log`: a program's own diagnostic before the echo (1 / 3 lines, with and without `error:` / `warning:`, on
  a line of its own or on the shape's first line) at every shape; phrase-like lines of the command (`Executing: `,
  `error: ... '`, `external filter '`, `textconv command '`, `fatal: `, `hint: `, `remote: `, `From `, `To `, a progress
  line; `echo <text> >&2` or a here-document's line) before / after the secret's line; hooks that run `bash -c
  '<cmd>' --`, `sh -c '<cmd>' _`, `xargs sh -c '<cmd>' _`, `find -exec sh -c '<cmd>' {}`, `sh -c '<cmd>' sh`, `bash
  -c '<cmd>' bash` after their lint output. The generated `src/saltests/git458_matrix.inc` is wrapped in
  `// clang-format off` / `// clang-format on`.
- `results.log`: before (HEAD `378e2900`'s headers) and after, the matrix's counts, the regression runs.
