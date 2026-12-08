# G6 before / after harness (secrets do not linger: R6-1, R6-2)

Private Git environment (`GIT_CONFIG_NOSYSTEM=1`, `HOME` / `GIT_CONFIG_GLOBAL` in the work folder,
`GIT_TERMINAL_PROMPT=0`); the runs are `git config` reads only - no credential helper, no server, the
real Git Credential Manager is never run. Work folders and build outputs stay in scratch.

- `sec.cpp`: loads a **Debug** `gitclient.spl` and calls its test exports. `GcTest458Secrets`
  (`gcform.cpp`, Debug only): `control` (a copy freed unwiped - the scan must find 1), `conv` (`GcU8` /
  `GcW` of a password), `form` (a real `CGcForm` with a user field and a password field in a hidden
  window: the password typed key by key, each key followed by what EN_CHANGE runs - an OnChange reading
  the user field and `UpdateRequired` - then `Secret()`, the closing button's `Store()` and the form's
  end: the password field's text reads and the freed copies of each step), review round 2: `pull` (V2-6,
  `GcPullConfigOf` of `gccommands.cpp` reading a listing with the password in an inline helper and in an
  insteadOf address). `GcTest458Run` flag 128
  (`gcprocess.cpp`): a credential (`Secret`) run whose stdout holds the secret named by `GC458_SECRET`.
  The measure is the debug heap's allocation hook (`_CrtSetAllocHook`, `GcTestFreedScanBegin`): every
  block freed or moved while it runs is searched for the password (UTF-8 and UTF-16) before the debug
  heap fills it. (A scan of live memory finds nothing in a Debug build either way - the debug heap fills
  freed blocks; `utf8-copies-after-form` is reported for completeness.)
  Build: `cl /nologo /EHsc /std:c++latest sec.cpp`.
- `fixture.sh <gitclient.spl> <work folder>`: all cases (needs `sec.exe` in `<work folder>/../bin`).
- `results.log`: before (the plug-in at `e304b66c` with the seams only) and after.
