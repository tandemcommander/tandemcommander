# Review round 17 harnesses (review round 16's findings: a cut text that ends inside a shell's echo before its marker)

- `m.sh`, `m2.sh`, `h.cpp`: the reviewer's harnesses of review round 16, unchanged. `m.sh <work> </dev/null` - Git
  2.51.1's stderr of G1 - G6 (private configuration, MSYS path conversion off); `m2.sh <work>` - G6b, 400 files through
  the failing two-line filter `export TOKEN=S3CRET<1500 J><LF>nosuch17 x` (1,879,200 bytes of stderr). `err/` holds
  G1 - G5; G6 (2.4 MB) and G6b (1.9 MB) are not committed - rerun the scripts. `h.cpp file <files>` - the four sinks;
  `h.cpp cap <file>` - the cuts GcRun can make (every 7 bytes over +-4 KiB around 1 MiB) through the message and the
  log WITHOUT the cut flag (the finding).
- `h17.cpp`: the same cuts with the flag the plug-in now passes (`CGcResult::ErrCut` / `OutCut` ->
  `SalGitRunMessage`, `SalGitLogExcerpt`), as stderr and as stdout, and `SalGitLogExcerpt`'s own cut of the whole
  stream: `h17 cut <file>`, `h17 sweep` (a generated fixture of the reviewer's stream, byte-identical in size to
  G6b), `h17 cost` (a 64 MiB cut text, 100k lines, a 1 MiB line, 100k markers). Build: `cl /nologo /EHsc /O2
  /std:c++latest /utf-8 /I <repo>\src\common h17.cpp` (also `h.cpp`).
- `fe.sh <work>` (the fixer's, met on the way, NOT fixed - the same family as MUST 3): a filter command whose own line
  ends in Git's end text exactly (a here-document's `x' failed`) ends Git's quoted phrase there; the command's later
  lines (`export T=S3CRET`) follow as ordinary lines and no echo marker comes - `err/F1.err` leaks in all four sinks.
- `results.log`: before (HEAD `90cb99ea`'s headers) and after.
- Left by the maintainer's decision of 2026-12-08 (severity 1 - 3 go to the backlog's Inbox, not fixed in this run):
  MUST 2 (G3, a `remote: ` last line of `$0`), MUST 3 (G5, the phrase's end inside double quotes) and the NOTE (G1, a
  Git-own-form line after a hidden one; the status line) - `err/G1.err`, `G3.err`, `G5.err` still leak (see
  `results.log`).
