# Fix log - 521 plugin code-page calls

Backlog item `forbid-code-page-windows-file-calls-in-plug-ins`. Stop limits of this batch: ten
attempts / ten review rounds (CLAUDE.local.md, the item's procedure decisions).

## Measurement before (main 4fb089cbe)

- No plug-in source or project includes `salnocpcalls.h`; `tools/check_cp_calls.py` scans the core only.
- Text scan (guard's names + un-suffixed macros, call-shaped) over the shipped plug-ins: about 280 uses.
- Compiler (branch, guard appended to the 21 shipped plug-ins' `precomp.h`, `build.cmd` Debug x64,
  log `%TEMP%\tc521\build_measure_debug.log`): **183 distinct C4995 sites**, list
  `evidence/c4995_debug_before.txt` (per plug-in in `research.md` R3). Lower bound: plug-ins whose
  precompiled header failed (undelete `library/os.h`, diskmap headers) did not compile further.

## Work
