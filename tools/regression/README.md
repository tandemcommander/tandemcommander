# Long-path and Unicode regression suite (feature 523)

One command runs the main operations of Tandem Commander over long paths and foreign names in Windows
Sandbox, in four Windows states, and reports every test as PASS, FAIL or KNOWN. It is meant to be run before a
release (whether it becomes a release step is the maintainer's decision) and after changes to file operations,
names or paths.

```text
build.cmd full release
powershell -NoProfile -ExecutionPolicy Bypass -File tools\regression\run-regression.ps1
```

Help: `Get-Help tools\regression\run-regression.ps1 -Full`. One state takes about 20 minutes, a full run (four
states, two sandbox restarts) about 1.5 hours.

## What it needs

- Windows 11 with the **Windows Sandbox** feature (its command line `wsb.exe`), no other sandbox running.
- A **Release** tree (`build.cmd full release`). A Debug tree does not start in the sandbox (no debug runtime
  there). An unpacked portable ZIP (`-Build`) runs too, but it keeps its settings in its own folder: the suite
  cannot set English and a fresh configuration for it, so its rows that read the program's texts (the viewer's
  title) fail - it serves the crash checks (the negative control below).

## What it does

1. Starts a sandbox without a window: no network, no clipboard / printer / audio / video redirection. Shares the
   repository and the build read-only and the output folder (`-Out`) writable. Opens the sandbox's user session
   on a hidden desktop (`tools\run_on_hidden_desktop.ps1` + `wsb connect`). Nothing on the host changes: the
   summary ends with a hash of the host's `HKCU\Software\Tandem Commander` key and of the clipboard text,
   before and after, and the name of the program that owns the clipboard at the end (a person working at the
   machine changes the clipboard; the sandbox cannot).
2. For each code page (1250, then 65001 = "Beta: Use Unicode UTF-8") writes ACP / OEMCP / MACCP and restarts
   the sandbox (feature 464: GDI decodes with the code page of the boot); for each state sets
   `LongPathsEnabled` (read by every new process).
3. In the sandbox (`sbx-state.ps1`): copies the build to `C:\TC`, generates the test data in `C:\T`
   (`make_testdata.ps1`, ~690 items), starts the program once for a fresh configuration (English, no exit
   question) and keeps a copy of it - every test starts from that copy - then runs `suite.ps1`.
4. Collects per state the Application event log (`Application.evtx`, `events.txt`), WER crash dumps
   (`dumps\`, LocalDumps for `tandemcommander.exe`) and the program's bug reports (`reports\TC*.TXT`).
5. Stops the sandbox (also after an error or the time limit) and writes `summary.txt`.

States: `cp1250-lpe1`, `cp1250-lpe0`, `utf8-lpe1`, `utf8-lpe0` (`-States`).

## The tests (`-Tests`)

| Group | Rows |
|---|---|
| browse | the names the panel holds (select all + Copy, read as CF_HDROP) equal the disk, for Unicode (`u`), unpaired surrogates (`x`), NFC/NFD (`n`), best-fit (`w`), special (`s`), pairs a plain Win32 path confuses (`p`: `twin.` beside `twin`, `gap ` beside `gap`), 255-unit components (`c`), long UTF-8 (`b`), texts (`t`), long file names (`lf`) - and every clipboard path that a receiver would read as another item (a name ending with a dot or a space, a bare device name such as `NUL`; `NUL.txt` is an ordinary file on Windows 11) must come in its `\\?\` form; Enter down chains of 300 / 1,000 / 949 / 32,000-character paths, 150 levels, Unicode 300 (location checked through Change Directory); start paths with Chinese, emoji, NFD and a lone surrogate |
| copy, move | F5 / F6 of the Unicode group and the long group to the other panel, verified against the manifest (copy: the source whole, `source disk:` reasons; move: the source empty) |
| delete | F8 of both groups to the Recycle Bin (the default; since 518 the shell's operation in `dllhost.exe`) and permanently (Configuration *Use Recycle Bin* off: the program's own delete); the questions answered Yes; nothing may be left |
| rename | accented -> mixed scripts, emoji -> mixed, NFC -> NFD, to a lone surrogate, a file in a 300-character folder |
| find | names with Chinese, Czech, emoji, a lone surrogate, NFD, `F32000_*`, `F1000_*`; content in UTF-8 / UTF-16 / cp1250 / cp1251 / cp932 |
| view | F3 on UTF-8 / UTF-16 / cp1250 texts, Chinese, surrogate and 255-unit names, the 1,000- and 32,000-character files (one line over 10,000 characters); the viewer is closed by `WM_CLOSE` while its question may be open (the close that crashed 0.6.1, feature 515) |
| compare | Ctrl+F10 in a Unicode folder and in 300 / 1,000-character folders with one changed file: exactly that file selected |
| pack | Alt+F5 of the Unicode group, the 255-unit names and the long group into ZIP; extracted by the suite's own reader (WTF-8 names kept - .NET turns a lone surrogate into U+FFFD) and verified |
| unpack | Alt+F9 of `unicode.zip`, `longpath.zip`, `legacy_cp852.zip` (OEM names) and `legacy_cp1250.tar` / `.cab` / `.iso` (ANSI names of the TAR, UnCAB and UnISO plug-ins); Enter into a ZIP and F5 out; verified |

## What fails a test

(`specs/523-regression-suite/contracts/results.md`)

- **a crash**: the program ended before the suite closed it, did not answer `WM_NULL` within 10 s, showed its
  crash / run-time window, did not end within 30 s of the close or ended with a code other than 0, wrote a bug
  report or a WER dump, or the Application log holds an Application Error / Hang / WER event naming
  `tandemcommander.exe` - all read **after** the suite closed the program;
- **the disk**: an item missing, of another size or content, or an unexpected (mangled) item; the program's
  message never turns a missing item into a pass;
- a timeout, a missing window, or the test's own check (find results, compare selection, viewer title);
- **the harness** (a row `(state)` in the summary): a state without `DONE`, whose suite did not end normally
  (`suite-exit=` other than 0, a script error, no `SUITE_DONE`), that skipped a requested group (a group that
  gave no row fails as `<group>_harness`), or whose Application log, dumps or bug reports hold a crash no row
  names; a folder that cannot be listed fails the verification instead of counting as empty; the suite's ZIP
  reader checks every entry's CRC-32;
- **the host** (a row `(host)`): a remote-session client of the run's sandbox still running after the end.

A message box is recorded (`Dialogs` of the row, captures in `shots\`) and answered, never a verdict by itself:
an error with Skip all / Skip / OK, a question with Yes to all / Yes. The shell's own windows (the Recycle Bin
operation in `dllhost.exe`) draw their buttons in a `DirectUIHWND`; they are read and pressed through UI
Automation, and they speak the language of Windows (the sandbox has the host's): English and Czech buttons
are recognised, a window with other buttons is closed and recorded. A window still open when the serve loop
gives up is described and captured in the row.

**KNOWN**: `known-failures.json` lists failures an open backlog item owns (a limit by design or a defect left
for its own feature):
`{ "test": "<id>", "states": ["*"] or [...], "match": "<regex over the reasons>", "slug": "<backlog slug>",
"why": "<text>" }`. A row is KNOWN only when every reason matches and none is a crash. The exit code counts FAIL
rows only (at most 100); 101-106 mean the run could not start or the sandbox did not become ready. A disk
reason names up to six differing items, so an entry can match exactly them; over six it gives the counts only
(`pack_long`, `unpack_browse_longpath`): another set of missing items with the same count stays KNOWN there,
a changed count fails. The entries of feature 523:

| Rows | Owner |
|---|---|
| `copy_unicode`, `delete_perm_unicode` (`s\dot.`, `s\space `) | `copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space` |
| `delete_unicode` (`c`, `s`), `delete_long` (`lp`) | `delete-to-the-recycle-bin-leaves-what-the-recycle-bin` |
| `pack_c255`, `pack_long`, `unpack_browse_longpath` | `plug-in-interface-for-long-paths` |

When the owning item is done, its entries are removed in the same change.

## Reading the results

- `summary.txt` - one line per row and state, the measured state of each code page, the host check (registry
  key, clipboard and its owner, leftover session clients), totals.
- `<state>\results.jsonl` - one JSON object per row: `Verdict`, `Reasons`, `Crash` (events, dumps, reports,
  crash windows), `Exit`, `Disk` (verification summary), `Dialogs`, `Notes`.
- `<state>\suite.log`, `state.log`, `verify\<test>.csv` (every manifest item with its status), `shots\`,
  `manifest.csv` (the data the rows were verified against).

A single group is repeated with `-States <state> -Tests <group>`. Negative controls (feature 523): the 0.6.1
portable build fails `view_lp32000` with `crash: exit code 0xC0000374` and Application-log events (the heap
corruption fixed by 515); `-Manifest C:\map\out\bad_manifest.csv` (a `manifest.csv` of an earlier run with one
added row, put into the empty `-Out` folder) fails the copy rows with `disk: MISSING`. The test data is the
same in every sandbox run (the ZIP members carry a fixed time), but it depends on its root folder (`C:\T`:
the lengths of the long paths, the text of the files), so a manifest generated on the host elsewhere does
not fit - take it from an earlier run's `<state>\manifest.csv`.

## Files

`run-regression.ps1` (host), `sbx-state.ps1` (one state in the sandbox), `suite.ps1` (tests), `lib.ps1`
(window driving, crash evidence, verdicts), `native.cs` (Win32 helpers), `make_testdata.ps1` (data, manifest,
verification), `known-failures.json`. `lib.ps1` and `sbx-state.ps1` refuse to run outside the sandbox.
