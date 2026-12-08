# Review round 13 harnesses (review round 12's findings: the echo rules of rounds 11 / 12 missed bash's reading of a word, a syntax error on line 1, parentheses in a script's folder, a stdout line between the command's stderr lines, the log excerpt's cut, the 64-line caps)

- `h.cpp`, `h2.cpp`, `h3.cpp`, `p2.cpp`, `measure.sh`, `over.sh`: the reviewer's harnesses of review round 12 (scratch
  `m/`), unchanged. `measure.sh <work>` / `over.sh <work>` - Git 2.51.1's stderr of the T1-T8 commands and the O1-O6
  ordinary failures (private configuration); their output is in `err/` (T*.err, O*.err). `h.cpp <files>` - each file
  through the command log (`SalGitLogExcerpt`), the message of a failed run (`SalGitRunMessage`) and the progress
  window (`CSalGitOutputBuffer`), `leaks: log= message= window=`, `total-leaks=`. `h2.cpp` - the excerpt's cut, a
  stdout line between the command's stderr lines in the window, the 64-line caps, a quoted command's line that
  starts like a line of Git's own. `h3.cpp` - progress lines and a step boundary in the window. `p2.cpp` - the costs
  (1 MiB lines, 100,000 lines) through the three sinks. Build: `cl /nologo /EHsc /O2 /std:c++latest /utf-8 /I
  <repo>\src\common <x>.cpp`.
- `matrix.sh <work> [source ...]`: the generated matrix, measured with real bash (Git for Windows' bash 5.2) and Git
  2.51.1 - private HOME / GIT_CONFIG_GLOBAL / XDG_CONFIG_HOME in the work folder, GIT_CONFIG_NOSYSTEM=1, no askpass,
  no credential helper but the case's own (never `manager`), ssh only to 127.0.0.1 (the configured command fails
  before anything connects; ssh's own runs read only the case's `-F` file), MSYS path conversion off. Hidden side,
  every combination: the source (credential.helper `!`, core.sshCommand, GIT_SSH_COMMAND, a clean filter, textconv,
  an alias `!`) x the shape (14: one line; 2 / 3 lines with the secret first / middle / last; a quoted secret; an inner
  quote on line 1; a `\` continuation; a function body; parentheses on one line / over two lines; the same program
  again on a later line) x the failure (7: command not found; a directory; permission denied; a missing input file;
  non-zero exit with the program's own output; a syntax error on line 1; on the last line) x the program word (7:
  bare, `~/`, `C:/`, `C:\`, an escaped space, a quoted path with a space, a quoted path with parentheses). Readable
  side: a hook, a script run by an alias (by its path and by `sh <path>`) and a credential helper that is a script,
  under `my repo`, `Program Files (x86)/Tool`, `project (1)`, `OneDrive - Contoso/repo`, `plain`, `John Doe/x (old)`
  (mixed and Windows paths), printing lint output and failing four ways; ssh's configuration error under such homes;
  ordinary Git errors (not a repository, a pathspec, a revision, a missing remote, a refused ssh connection, prompts
  disabled, a conflict, a rejected push, a server's hook, a bad config line). Writes `<work>/<source>/cases/<id>.err`
  and `manifest.tsv`.
- `mkmatrix.py <work> <repo>\src\saltests\git458_matrix.inc` (with `TEMP_MIXED` = the Windows temp folder in mixed
  form, for bash's `/tmp/...` spelling): the measured stderr as saltests data - the work folder's path written as
  `C:/W` in every spelling (`C:\W`, `C:\\W`, `/c/W`, `/tmp/W`, bash's `C:W`), identical texts merged.
- `matrix.cpp`: the matrix through the check of `src/saltests/git458_matrix_check.inc` (the same check saltests'
  `TestGit458R13` runs) with counts by sink and dimension; `SHOW=<id prefix>` prints the sinks' text. Build with `/I
  <headers>\src\common /I <repo>\src\saltests` (`<headers>` = HEAD's copy for "before").
- `results.log`: before (HEAD `61e1b309`'s headers) and after, the regression runs.
- Extended in review rounds 14 and 15 (`probe/r14/README.md`, `probe/r15/README.md`): a program's own diagnostic,
  phrase-like lines, placeholders; indirect programs, CRLF command text, a script as the last line, several
  commands in one run (source `multi`), scripts named without a folder (Exempt `*`). 7,648 measured cases in round 15.
- Extended in review round 16 (`probe/r16/README.md`): a command whose last line is empty, a shell's name, a
  placeholder, `environment` or a path, lines of Git's look-alike forms before an echo, leading empty lines; the
  check allows the final rule's cost (a line before the last marker that is not of Git's own form, hidden) and
  `mkmatrix.py` also writes Git's textconv temporary files as `git-blob-XXXXXX` and the temp folder's Windows and
  mixed spellings as `C:\T` / `C:/T`. 8,107 measured cases, 6,211 distinct texts in round 16.

Regenerate: `bash matrix.sh <work>` (about a minute per source; the sources run in parallel), then `TEMP_MIXED=<temp>
python mkmatrix.py <work> src/saltests/git458_matrix.inc`, rebuild saltests.
