# Fix log - 523-regression-suite

Backlog item `long-path-and-unicode-regression-suite`. Branch `523-regression-suite`, from `main` ad107f3de.

## Measurement before (step 3, 2026-12-21)

- No whole-program suite exists at ad107f3de: `tools/` holds `create-test-fixtures.ps1` (feature 004 fixtures,
  no driver), `bin/` nothing; probes are per feature under `specs/NNN-*/probe/`.
- The attached driver (`suite.ps1`, `lib.ps1`) cannot run as-is: `lib.ps1` line 6 loads
  `C:\tools\sandbox\SbxNative.cs` (classes `LP`, `Win`), which was not attached.
- Why it reported the 515 crash as passed: `Finish` collects `r.Crash = Get-CrashEvents $t0` and `r.Close = Stop-App $app`,
  but `Classify` (suite.ps1 line 172) decides from `r.Alive`, `r.Notes`, `r.Errors` and the disk alone -
  a crash event or a kill at the close never changes `r.Auto`. In `deep_lp32000` the viewer was closed with
  `WM_CLOSE` while the long-line question was open (515's Q row) - the heap corruption fired during or after
  the close, so `Alive` was still true when the verdict was taken.
- Host: Windows Sandbox present (`wsb.exe`, `WindowsSandbox.exe`), no sandbox running; host
  `LongPathsEnabled` 1, ACP 1250. `build/tandemcommander-0.6.1-x64-portable.zip` (0.6.1, has the 515 crash) for
  the negative control.

## Decisions

- Maintainer decisions of the item are both procedural (never split; ten attempts / ten reviews) - kept as the
  batch's rules, marked "not followed (procedure)" in the spec as SKILL step 3.0 asks.
- Not added to the release steps; a `decision` item asks (item *Approach*).

## Work

### Build and first runs

- `build.cmd full release` at 443eda7f2: BUILD SUCCEEDED (`build\tandemcommander\Release_x64`, 0.6.1 (x64)).
- Generator on the host (files only, `%TEMP%\tc523gen`): 686 items, longest path 32,000 units, 3.7 s;
  `-Verify` OK=686; negative control (one item deleted, one stranger added) -> `EXTRA=1 MISSING=2`, Ok False.
  Cleaned with `-Clean` (marker file).
- Try 1 (`-States cp1250-lpe1 -Tests browse`): infrastructure works (start, shares, code page 1250 written,
  restart, user session on the hidden desktop); state measured ACP 1250 / OEM 852, LongPathsEnabled 1.
  16 PASS / 3 FAIL. `browse_c` and `browse_lf` failed because .NET `Clipboard.GetFileDropList` cuts names
  at MAX_PATH - a suite defect: replaced by a native CF_HDROP reader (`Tc523.Clip.Files`, `DragQueryFileW`
  at each name's real length). Host registry key and clipboard unchanged (hash before = after).
- Try 2 (one state, all groups, 20 min for 59 rows): 45 PASS / 14 FAIL, host unchanged. Each FAIL classified:

| Row | Cause | Kind | Done |
|---|---|---|---|
| `browse_s` | Ctrl+C on a selection with `CON`, `dot.`, `space `, `aux`... put nothing on the clipboard (no CF_HDROP, no format at all, no message) | product, severity 3 | fixed (below, P1) |
| `copy_unicode` | F5 of `s\dot.`, `s\space `: "Error Opening File (123)" - `worker.cpp` refuses a source name ending with a dot or space (`FileNameIsInvalid`), although `SalCreateFile` opens the extended form; folders and Move are fine | product, severity 4, but lifting a data-safety guard | Inbox `copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space`; KNOWN |
| `delete_unicode` | no window seen, the program did not end within 30 s of the close | suite: since 518 the Recycle Bin delete runs in the COM surrogate (`dllhost.exe`), its questions are dllhost windows the suite did not look at | `Get-Tops` serves the surrogates' windows too; the kill records every window |
| `delete_long` | after "Yes" to the permanent delete of the set-aside items: "These items were not deleted (1): C:\A\lp" | to be measured again with the surrogate's windows served | open |
| `find_name_surrogate` | the expectation counted the paired emoji (its first half equals the lone high surrogate) and compared the lone surrogate with the list's text, which shows it as U+FFFD by design (feature 042, `SalU8ToWDisplay`) | suite | expectation: a lone surrogate only; names compared in their shown form |
| `view_t_hled...`, `view_name_ja`, `view_name_surrogate`, `view_name_cjk255` | title read as `???` | suite: `WM_GETTEXT` sent to the viewer (a code-page window) converts through the code page; the title itself is exact (feature 100) | title read with `InternalGetWindowText` |
| `view_lp1000`, `view_lp32000` | the title is the first 259 bytes of the path - the file name is never in it | product, severity 2 (cosmetic) | fixed (P2) |
| `pack_unicode` | the extracted lone-surrogate names were `\uFFFD\uFFFD` | suite: .NET `ZipArchive` decodes a WTF-8 name with U+FFFD | own ZIP reader `Tc523.Zip` (WTF-8 names, stored / deflate, `\\?\` writes); tested on the generator's three archives: OK=22 / 12 / 3 |
| `pack_unicode` (the `c` part), `pack_long` | "Name ... with full path is too long" for items whose path relative to the packed folder reaches 259 bytes | known limit of the plug-in interface (`fileswn7.cpp` `ReportReadDirTreeTooLong`) | `c` packed in its own row `pack_c255`; KNOWN, slug `plug-in-interface-for-long-paths` |
| `unpack_browse_longpath` | the ZIP listing: "Cannot add 1 or more files to the list. The total path is too long" | known limit (same item) | KNOWN |

- `run-regression.ps1` started from PowerShell 7 (or a shell it started) stopped at `Get-FileHash` - a script
  cmdlet Windows PowerShell does not find when PSModulePath lists the 7.x Utility module first. Replaced by
  SHA-256 through .NET.
- Try 3 (one state, all groups, Release build with P1 / P2, suite fixes above): 54 PASS / 3 FAIL / 3 KNOWN, host
  unchanged. `browse_s` PASS (17 of 17 names, was 0), `view_*` all PASS (titles read exactly; `view_lp1000` /
  `view_lp32000` titles end with the file's name), `find_name_surrogate` PASS, `pack_unicode` PASS (63 OK, lone
  surrogates included), `copy_unicode` / `pack_long` / `unpack_browse_longpath` KNOWN. Left: `pack_c255`
  (the plug-in interface limit, KNOWN entry added), `delete_unicode` and `delete_long`.
- `delete_unicode` hung for the whole 600 s of the serve loop. A read-only diagnostic run inside the sandbox
  while it hung (`wsb exec`, a script listing the windows of `dllhost.exe` and the program with UI Automation)
  showed the shell's own window in the surrogate: `OperationStatusWindow` "Polozka nebyla nalezena" (Item
  not found: `s`), buttons Opakovat / Preskocit / Zrusit drawn in a `DirectUIHWND` - no Button children, so
  the serve loop took it for a progress window; and the sandbox's Windows speaks Czech (the host's
  language), the suite's answers were English only. Now: DirectUI buttons and texts through UI Automation
  (`Uia-Buttons`, `Uia-Texts`, invoke pattern), English and Czech answers and progress buttons
  (`$AnswerRx`, `$ProgressRx`), and a serve timeout records and captures every open window.

- Try 4 (`-Tests delete`): the DirectUI questions are answered (UIA "Preskocit" twice), but the serve loop took
  the shell's progress window ("Pozastavit operaci" / "Zrusit dlazdice" / "Dalsi podrobnosti") for an unknown
  question and closed it - the delete of `delete_long` was cancelled by the suite. Now an
  `OperationStatusWindow` is progress while none of its buttons is an answer; an error window is answered
  Skip-first, any other question Yes-first (the worker's "directory not empty, delete?" offers Yes / All / Skip /
  Skip all - Skip-first would have kept every folder). The delete reason names the top-level folders left.
- Try 5 (`-Tests delete`, four rows now: Recycle Bin and permanent): measured product behaviour -
  `delete_unicode` `disk: 24 items left [c, s]`: the shell stops at `s` ("Item not found", the names it trims),
  `c` (255-unit names) is set aside by 518's question, "Yes", then "These items were not deleted (2): C:\A\c
  (122) The data area passed to a system call is too small. C:\A\s"; `delete_long` `320 items left [lp]`
  ("These items were not deleted (1): C:\A\lp", no reason); `delete_perm_long` PASS (the worker deletes `lp`
  and the rest); `delete_perm_unicode` `3 items left [s]` (the worker refuses `s\dot.` with 123, the copy
  guard). Two Inbox items (below); KNOWN entries for the three rows.
- Host check of try 5: the registry hash unchanged, the clipboard hash changed. Checked read-only without
  showing the content: 99 characters, formats of a Chromium browser (HTML Format, Chromium internal source
  ...), no path of the suite - the person at the machine copied something. The summary now also names the
  program that owns the clipboard at the end.
- **Negative control (T009)**: `-Build` the 0.6.1 portable ZIP (`build\tandemcommander\tandemcommander-0.6.1-x64-portable.zip`,
  unpacked to `%TEMP%`), `-States cp1250-lpe1 -Tests view`: `view_lp32000` **FAIL** `crash: exit code
  0xC0000374; crash: event in the Application log` (Application Error 1000 `tandemcommander.exe` 0.6.1.200,
  module ntdll.dll, exception 0xc0000374; WER 1001 APPCRASH twice). The current build: `view_lp32000` PASS
  (try 3). The portable edition keeps its settings in its own folder, so it ran in Czech: every view row also
  failed its title check ("Prohlizec") - and its long-path titles show the first 259 bytes (P2 before).

- **Full run 1 (T011)**: `run-regression.ps1 -Out %TEMP%\tc523_full1` (all four states, all groups, Release at
  443eda7f2 + P1 / P2): 19:23:22 - 20:35:38 = **72 minutes** (SC-005: two hours), about 17 minutes per state plus
  the restarts. **218 PASS, 2 FAIL, 28 KNOWN** (`probe/full-run1-summary.txt`, `probe/full-run1-host.log`).
  Each state measured as asked: cp1250 states ACP / OEMCP 1250 / 852, UTF-8 states 65001 / 65001 (registry
  and process), LongPathsEnabled 1 / 0 (registry and `RtlAreLongPathsEnabled` of the process). The seven KNOWN
  rows are the same in all four states; `LongPathsEnabled` 0 changed no row (the program uses `\\?\` itself).
  The two FAIL rows: `unpack_legacy_cp852` in both UTF-8 states - P3 below. Host registry key unchanged; the
  clipboard hash changed - checked read-only without showing it: 17 characters of text from a Chromium
  browser, no path of the suite, no file list (the person at the machine; the sandbox has no clipboard
  redirection).
- **Negative control T010, KNOWN rule** (offline, `probe/nc_known.ps1`): the suite's `Save-Row` taken from
  `lib.ps1` by the PowerShell parser and fed seven rows - an entry matching every reason (`.*`) of a crash row
  leaves it FAIL; a disk row with one more missing item than its entry names is FAIL; a row with an extra
  reason is FAIL; an entry of another test does not apply. 7 of 7 as expected; the same script against a
  copy of `lib.ps1` without the crash guard (`if ($crash.Count -eq 0)` -> `if ($true)`) reports the crash
  row KNOWN (1 wrong) - the control sees the defect it guards against.

- **P3 after** (Release with the ZIP fix): `-States utf8-lpe1,utf8-lpe0 -Tests unpack` -> 8 PASS / 0 FAIL / 2 KNOWN
  (`unpack_legacy_cp852` PASS OK=3 in both UTF-8 states); `-States cp1250-lpe1 -Tests unpack` -> 4 PASS / 0 FAIL /
  1 KNOWN (`unpack_legacy_cp852` PASS - the legacy system is unchanged). Host registry unchanged in both.
- **Host clipboard during the runs**: full run 1 and the P3 re-run ended with another clipboard hash (text of
  a browser, then empty). A read-only watch of the clipboard sequence number and owner (no content,
  `GetClipboardSequenceNumber`, every 250 ms) during the next two runs (two sandboxes started, restarted
  and stopped, 20:45 - 20:52) saw no change at all, and their summaries say `unchanged: True`: the sandbox
  does not touch the host clipboard; the earlier changes were the person at the machine.
- **Negative control T010, disk** (`-States cp1250-lpe1 -Tests copy -Manifest C:\map\out\bad_manifest.csv`, the
  manifest of full run 1 plus one row `u\nc2_missing.txt` that is never created): `copy_unicode` **FAIL** `disk:
  HASH_MISMATCH=3 MISSING=3 OK=122 [MISSING s\dot.; MISSING s\space; HASH_MISMATCH z\unicode.zip; ...; MISSING
  u\nc2_missing.txt]` - the missing item is seen, and the row is no longer KNOWN (its entry names exactly the two
  known names). The three `HASH_MISMATCH` were a suite defect found by the control: `ZipArchive` stamps each
  member with the current time, so the generated archives differed from run to run. `make_testdata.ps1` now
  sets a fixed time; two generations give byte-equal archives. A manifest generated on the host under
  another root does not fit (lengths and texts depend on the root, `HASH_MISMATCH=77`, `EXTRA=44`) - README says
  to take the manifest of an earlier run. Repeated with the fixed generator and the manifest of a sandbox run
  made with it: `copy_unicode` **FAIL** `disk: MISSING=3 OK=125 [MISSING s\dot.; MISSING s\space; MISSING
  u\nc2_missing.txt]` - exactly the added item; `copy_long` PASS; the `manifest.csv` of the two sandbox
  generations byte-equal (`cmp`).

### Inbox items (stop-rules rule 11)

- `copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space` (bug, severity 4, file-ops) - Copy and the
  permanent delete refuse `dot.` / `space ` (the worker's `FileNameIsInvalid` guard, error 123). Not fixed here:
  lifting a guard against reading or writing another file needs an audit of every call of the worker on the
  names - a data-safety change of its own.
- `delete-to-the-recycle-bin-leaves-what-the-recycle-bin` (bug, severity 5, file-ops) - items 518 sets aside
  are deleted "permanently" through the same shell that refused them (`CShellDelete` SHDEL_PERMANENT): error
  122 for 255-unit names, nothing for the 32,000 chain; a folder with names the shell trims ends in "Item not
  found". Not fixed here: which engine permanently deletes the user's data after 518's question is a
  data-safety change of its own.
- `run-the-long-path-and-unicode-regression-suite-before-every` (decision, severity 5) - the item's *Approach*:
  the release steps change only after the maintainer agrees.
- `other-archive-plug-ins-read-legacy-names-as-utf-8-under-the` (bug, severity 4, archives, `leftover:523`) -
  P3 is fixed for ZIP, where it was measured; TAR, UnCAB, UnISO, UnMIME and UnRAR read legacy names in the
  system code page the same way (code at 523, not measured: the suite has no legacy sample of those formats).
  **Removed after review round 2** (SHOULD 3): the shipped TAR, UnCAB and UnISO are fixed here, with samples in
  the suite; UnMIME and UnRAR are off (`plugins.cfg`), recorded below and not changed.

### Findings fixed on the way (stop-rules rule 11)

- **P1 - Ctrl+C copies nothing for names the shell cannot parse** (severity 3, `src/shellsup.cpp`
  `ShellAction` copy/cut to the clipboard). Feature 027 builds its own wide CF_HDROP only for selections with
  a full name of MAX_PATH or more; otherwise the shell's "copy" verb is used, and `CreateIContextMenu2`
  gives no menu when one selected name is `dot.`, `space ` or a device name - nothing reached the clipboard,
  without a message. Now the own CF_HDROP is placed also when the shell route gives no menu. Before:
  `browse_s` FAIL (panel=0 of 17, clipboard empty). After: see try 3. Extended after review round 1 (SHOULD 3,
  below): such a selection never goes through the shell's parser, and a path a receiver would read as another
  item goes as `\\?\` - Ctrl+C of `twin.` beside `twin` put `twin` on the clipboard (older than 523).
- **P2 - the viewer's title of a long path** (severity 2, `src/viewer3.cpp` `SetViewerCaption`): the title
  was the first 259 bytes of the full name. Now a name of 259 bytes or more shows `...` and the end of the
  path (cut at a whole character), so the file's name is in the title. Before: `view_lp1000` /
  `view_lp32000` titles ending `...\D003_abcdefgh - Viewer`. After: see try 3.
- **P3 - a legacy ZIP's names under "Beta: Use Unicode UTF-8"** (severity 4: wrong names, a workaround is to
  switch the setting off; reach: a rare setting; found by full run 1, the item's UTF-8 states).
  `CZipCommon::ProcessName` (`src/plugins/zip/common.cpp`) reads a name without the UTF-8 flag in `CP_OEMCP`
  (or `CP_ACP`); with the setting both are 65001, so the CP852 names became U+FFFD for every Czech letter, and
  two names differing only in those letters would be one name (`EXTRA legacy\\uFFFDlu\uFFFDou\uFFFDk\uFFFD
  k\uFFFD\uFFFD.txt`, `MISSING legacy\\u017Elu\u0165ou\u010Dk\u00FD k\u016F\u0148.txt`). Now
  `SplLegacyNameCodePage` (new header-only `src/plugins/shared/spllegacycp.h`): when the system code page
  asked for is UTF-8 and the bytes are not valid UTF-8, the name is read in the system locale's legacy code
  page (`GetLocaleInfoEx(LOCALE_NAME_SYSTEM_DEFAULT, LOCALE_IDEFAULTCODEPAGE / LOCALE_IDEFAULTANSICODEPAGE)`,
  Czech: 852 / 1250); valid UTF-8 stays UTF-8 (a packer on a UTF-8 system writes UTF-8 without the flag),
  and a legacy system is unchanged. saltests `TestLegacyCp523` (the pure rule `SplLegacyCodePageChoose` and
  the system calls on this machine). Before: full run 1, FAIL in both UTF-8 states. After: below.

## Checks (step 6)

- T013: the `.ps1` / `.cs` files of `tools/regression` are UTF-8 with BOM and ASCII-only (Windows PowerShell 5.1
  reads a file without BOM in the code page); `README.md` and `known-failures.json` without BOM like the other
  Markdown and JSON files of the repository. `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`;
  `--plugins --strict` -> `SHIPPED: 0`; `python tools/check_cp_calls.py` -> OK.
- `.\build.cmd release` -> BUILD SUCCEEDED (with P3); `.\build.cmd` (Debug x64) -> exit 0, BUILD SUCCEEDED;
  saltests `662279 checks, 0 failed` (522: 662,259; +20 of `TestLegacyCp523`).
- The item's measurement repeated: full run 1 (218 PASS / 2 FAIL / 28 KNOWN, the FAIL = P3) and the P3 re-runs
  (both UTF-8 states and cp1250: `unpack_legacy_cp852` PASS); the negative controls T009 / T010 fail as they must.

## Review

### Round 1 (independent agent, refute-first) + read-only second opinion (codex; agy at its quota)

Reviewer: 2 MUST, 2 SHOULD, 6 NOTE; P1 / P2 / P3 and the maintainer decisions hold. Its measurements:
saltests 662,279 / 0 failed; `probe/nc_known.ps1` 7 of 7 and the mutant caught.

- **MUST 1 - a state that failed or stopped half-way reported 0 rows and exit 0** (`sbx-state.ps1` wrote `DONE`
  after any error, the suite's exit code was only logged, the host counted only the rows it found). Now:
  `DONE` carries `suite-exit=` and `error=`; the suite writes `groups.txt` (each group that ran to its end, with
  its row count; a group that gave no row adds a harness FAIL row) and `SUITE_DONE`; the host's `Check-State`
  fails a state without `DONE`, with a suite exit other than 0, a script error, no `SUITE_DONE`, a requested group
  missing - and (codex 7) crash evidence that no row names (Application Error events of the program, dumps,
  bug reports). Negative control `probe/nc_state.ps1` (the host's function on made-up state folders): 9 of 9;
  against a copy without the exit-code and the crash checks 5 wrong.
- **MUST 2 - every run left `WindowsSandboxRemoteSession.exe` on the host** (one per `wsb connect`, they outlive
  `wsb stop`): 13 processes, about 3 GB, all with ids of this run's sandboxes (checked against the `host.log`
  files; `wsb list` empty) - ended. Now the host ends the session clients whose command line holds the run's
  sandbox id after `wsb stop`, and the summary says `# host processes: no session client of the sandbox left`
  or fails `(host) (processes)`.
- **SHOULD 3 - Ctrl+C / Ctrl+X of `twin.` put `twin` on the clipboard when both exist** (older than 523: the shell's
  parser returns the trimmed name when that item exists - measured by the reviewer; codex 2: P1's plain
  `C:\A\dot.` would be read as `dot` by a receiver). Fixed here (severity 6 by the scale, but the same code as
  P1 and the exact route P1 already uses): a selection with an item Win32 would read as another (a name or
  folder ending with a dot or a space, a DOS device name - `salexactpath.h`, saltests `TestExactPath523`) never
  goes through the shell's parser; the program's own CF_HDROP carries such a path as `\\?\` (`\\?\UNC\`), so a
  receiver opens exactly that item or fails; the program's own paste stores it back as its plain path
  (`CCopyMoveRecord::AllocChars` -> `SalPathFromWAlloc`). Suite: category `p` (`twin.` beside `twin`, `gap `
  beside `gap`, other content), row `browse_p`, and every browse row fails a clipboard path a receiver would
  read as another item.
- **SHOULD 4 - the severity-5 Recycle Bin finding was sent to Inbox.** Kept as an item, reason made precise in
  the item: its fix changes the engine that permanently deletes the user's data in the flow of 518's standing
  rule ("a delete to the Recycle Bin goes through `CShellDelete` ... never destroyed without the user's Yes") -
  rule 11's exception "a fix that would bend a safety rule" - and the `s` case needs a pre-scan of a folder's
  content before the shell runs, a design of its own.
- NOTE 5 / codex 4 - KNOWN entries tightened: `copy_unicode` `OK=125`, `delete_unicode` `24 items left`, `pack_c255`
  names its four items to the end (`$`); checked against full run 1's reasons (7 of 7 still match).
- NOTE 6 - `contracts/command.md` brought in line (default `-Minutes` 240; exit 105 is for parameters only).
- NOTE 7 - the `TC523_ALLOW_OUTSIDE_SANDBOX` switch: see below.
- NOTE 8 - KNOWN rows leave the exit code: the item's decision item (`run-the-long-path-...`) asks the maintainer;
  every KNOWN row names its owning item in the summary.
- codex 1 (a legacy name that is valid UTF-8 by chance is read as UTF-8): not changed by P3 - on a UTF-8 system
  such bytes were read as UTF-8 before, and on a legacy system nothing changed; noted.
- codex 5 - `Verify -Only` now also reports items beside the checked folders and a checked folder under another
  spelling (`U` for `u`) as EXTRA.
- codex 6 - `LP.Tree` throws (or records `ENUM_ERROR`) when a folder cannot be listed or its listing stops
  early; a delete or move row can no longer count an unreadable folder as gone.
- codex 7 - `End-Row`: a program that ends before the suite's WM_CLOSE fails `crash: process ended before the
  close`; crash evidence after a row's window: `Check-State` above.
- codex 8 (the clipboard's preferred drop effect is set in a second open of the clipboard): older than 523, the
  long-path route of 027 does the same; noted.
- codex 9 - the code-page tests: the pure rule is checked exactly; the system part depends on the machine;
  the sandbox's UTF-8 states measured the fix end to end (P3 after).
- codex 10 - copy rows verify that the source is whole (`source disk:` reasons, never KNOWN).
- codex 11 - the suite's ZIP reader checks each entry's CRC-32.
- codex 12 - P2 checked out; a file name of more than 256 bytes shows its end - by design (never cut inside a
  letter).

### After round 1

- `.\build.cmd release` and `.\build.cmd` BUILD SUCCEEDED; saltests `662323 checks, 0 failed` (+44: `TestExactPath523`);
  `check_encoding.py --strict` TOTAL 0, `check_cp_calls.py` OK.
- **Full run 2** (`-Out %TEMP%\tc523_full2`, all four states, all groups): 21:31:41 - 22:44:05 = **72 minutes**;
  **224 PASS, 0 FAIL, 28 KNOWN**, exit 0 (`probe/full-run2-summary.txt`, `probe/full-run2-host.log`). Each state
  63 rows (`groups.txt` lists all ten groups, `SUITE_DONE`, `DONE` with `suite-exit=0` and no error); the same
  seven KNOWN rows in every state (the tightened entries); `browse_p` PASS (4 of 4, the trimmed names as `\\?\`),
  `browse_s` PASS (17 of 17), `unpack_legacy_cp852` PASS in all four states. Host: registry and clipboard
  unchanged; the two session clients of the run's sandbox ended by the run, `no session client of the sandbox
  left` (checked again afterwards: 0 such processes).
- `TC523_ALLOW_OUTSIDE_SANDBOX` removed (NOTE 7): `suite.ps1` started on the host with the variable set refuses
  (`NOT RUN`, exit 3, no folder made).
- **Negative control of SHOULD 3** (`-Build` the 0.6.1 portable, `-States cp1250-lpe1 -Tests browse`, scripts after
  the removal above): `browse_p` **FAIL** `names: disk=4 panel=4 missing=1` + `clipboard: 1 path(s) a receiver would
  read as another item` (notes `MISSING twin.`, `INEXACT C:\T\p\gap `) - 0.6.1 put `twin` on the clipboard for
  `twin.`; `browse_s` **FAIL** (`panel=0` of 17, P1 before); 18 other rows PASS; host unchanged, no session
  client left (`probe/nc3-061-browse-summary.txt`).

### Round 2 (independent agent, refute-first; codex not asked - no MUST to weigh)

Reviewer: **no MUST**, 3 SHOULD, 4 NOTE. Its measurements: saltests 662,323 / 0 failed; `nc_known.ps1` 7 of 7;
`nc_state.ps1` 9 of 9; its own run `-States cp1250-lpe1 -Tests browse` 20 PASS / 0 FAIL, host registry and
clipboard unchanged, no session client left (MUST 2 of round 1 holds); the shell's parser measured on build
26300 (`twin.` beside `twin` -> `twin`; a `\\?\` path is refused, never another item).

- **SHOULD 1 - the paste conversion made `\\?\Volume{GUID}\...` relative** (`CCopyMoveRecord::AllocChars` ->
  `SalPathFromWAlloc` strips `\\?\` from any path; the stripped `Volume{...}\x` resolved against the current
  directory). Only third-party sources produce such paths (Explorer cannot parse them); the result was a failed
  paste. Fixed: new `SalExactPathHasPlainForm` (`salexactpath.h`) - only `\\?\X:\` and `\\?\UNC\` are turned into
  the plain path; any other `\\?\` path is stored as it is, as before 523. saltests: `\\?\Volume{...}`,
  `\\?\GLOBALROOT\...`, `\\?\C:` (the volume), `\\?\unc\` (lower case: `SalPathFromWAlloc` strips only `UNC`)
  keep their form.
- **SHOULD 2 - the device-name rule flagged ordinary files of Windows 11.** Measured on this host (build 26300):
  `GetFullPathNameW` keeps `C:\x\nul.txt`, `C:\x\COM1.log`, `C:\x\aux.h`, `C:\x\CON .txt`, `C:\x\lpt1 .x`, even
  `C:\x\con`, `C:\x\aux`, `C:\x\COM1`; it changes `C:\x\nul` -> `\\.\nul` and `C:\x\nul ` -> `\\.\nul`; the
  reviewer measured `SHParseDisplayName` refusing a bare `con`. Ctrl+C of `nul.txt` went on the clipboard as
  `\\?\...`, which Explorer cannot parse - before 523 the plain path worked. Fixed: only a bare device name (the
  whole component: `CON`, `nul`, `COM1`, `LPT\xB3`, ...) is flagged; with a trailing dot or space the other rule
  flags it; `NUL.txt`, `COM1.log`, `CON .txt`, `aux.h` stay plain. saltests updated; the suite's `INEXACT` check
  uses the same rule (`^(CON|PRN|AUX|NUL|COM\d|LPT\d)$`).
- **SHOULD 3 - the severity-4 leftover (other archive plug-ins) went to Inbox with "not measured" as its only
  reason** - not one of rule 11's exceptions. Fixed here: the shipped TAR (`ConvertNameToU8`), UnCAB
  (`CabNameToU8`, a name without `_A_NAME_IS_UTF`) and UnISO (`EnsureU8Name`: ISO 9660 identifiers, Rock Ridge
  names, XDVDFS) read a legacy name in `SplLegacyNameCodePage(CP_ACP, ...)` - P3's rule. The off plug-ins UnMIME
  and UnRAR are not changed (not built or shipped, `plugins.cfg`; switching them on is the maintainer's). UnCAB's
  `CabPathToWExtAlloc` fallback is not changed: it decodes a whole path whose folder part is the program's
  UTF-8 and whose last part is the next cabinet's raw name - the locale's code page would mis-read the UTF-8
  part; the next-cabinet name itself goes through `CabNameToU8`. The suite has samples now:
  `make_testdata.ps1` writes `z\legacy_cp1250.tar` (ustar), `.cab` (one stored folder, no checksum, attributes
  0x20) and `.iso` (ISO 9660, no Joliet / Rock Ridge) byte for byte with two Czech names in CP1250 bytes; rows
  `unpack_legacy_cp1250_tar` / `_cab` / `_iso`. Checked on the host: `tar.exe` (bsdtar) lists and extracts all
  three, the extracted data equal the manifests' SHA-256. The Inbox item
  `other-archive-plug-ins-read-legacy-names-as-utf-8-under-the` is removed (fixed here).
- NOTE 1 (`pack_long` / `unpack_browse_longpath` KNOWN match on counts only): over six items the reason names
  none (`Verify-Disk` lists at most six); a swap of which items are missing keeps the count. Accepted: both are
  owned by `plug-in-interface-for-long-paths`, whose fix changes the counts, and a change of the count fails the
  row; noted in the README's KNOWN section.
- NOTE 2 (the state-level crash check sees only Application Error / WER 1000/1001 of level <= 3 and is skipped
  when a row already names a crash): a state with a crash still fails; noted.
- NOTE 3 (a portable `-Build` writes bug reports beside itself): the README already says portable runs serve the
  crash checks only; noted.
- NOTE 4 (`probe/nc_known.ps1` without BOM): ASCII only, harmless; given a BOM like the other scripts.

### After round 2

- `.\build.cmd` (Debug x64) and `.\build.cmd full release` BUILD SUCCEEDED; saltests `662340 checks, 0 failed`
  (+17); `check_encoding.py --strict` TOTAL 0, `check_cp_calls.py` OK.
- **Run 3** (`-Out %TEMP%\tc523_r3`, all four states, `-Tests browse,unpack`): 23:21:53 - 23:55:12; **108 PASS, 0
  FAIL, 4 KNOWN** (`unpack_browse_longpath` in each state), exit 0 (`probe/r3-browse-unpack-summary.txt`,
  `probe/r3-browse-unpack-host.log`). `browse_p`, `browse_s`, `unpack_legacy_cp852` and the new
  `unpack_legacy_cp1250_tar` / `_cab` / `_iso` PASS in all four states (both UTF-8 states included). Host
  registry and clipboard unchanged; no session client left.
- **Negative control NC4** (`-Build` the unpacked 0.6.1 portable, `-States utf8-lpe1 -Tests unpack`): the four
  legacy rows **FAIL** `disk: EXTRA=2 MISSING=2 OK=1` (the Czech names missing, `\uFFFD` names extra) - the
  samples catch the old reading in all three plug-ins; the other rows as in the current build
  (`probe/nc4-061-unpack-utf8-summary.txt`). Host unchanged.

### Round 3 (independent agent, refute-first)

Reviewer: **no MUST**, 2 SHOULD, 4 NOTE; the round-2 fixes hold. Its measurements: its own sandbox run
`-States utf8-lpe0 -Tests browse,unpack` on the current Release tree - 27 PASS, 0 FAIL, 1 KNOWN, exit 0 (the
legacy TAR / CAB / ISO rows, `browse_p`, `browse_s` PASS; ACP/OEMCP 65001, LongPathsEnabled 0); host registry and
clipboard unchanged, no session client left; the Recycle Bin route refuses `twin.`-like paths before the shell
(`ShellDeletePathIsExact`, 518).

- **SHOULD 1 - the tree view (454) still sent `twin.\x.txt` through the shell**: a tree row's name is relative to
  the tree's root, and `ClipboardSelectionNeedsExactPaths` checked it as one component (only its last character
  and whole-name device names) - a folder `twin.` on the way was not seen, and the shell bound
  `<root>\twin.\x.txt` to `<root>\twin\x.txt` (measured by the reviewer). Fixed: new `SalRelPathWin32Alters`
  (every component of a relative name) is used there; the exact route builds the full path and
  `SalExactPathU8Alloc` checks all of it. saltests: `twin.\x.txt`, `a\gap \b`, `a\nul\b.txt` alter;
  `twin\x.txt`, `NUL.txt\COM0`, `x..y\.z` do not; only `[s, end)` counts. The tree view itself is not driven
  by the suite (selecting inside an expanded tree and Ctrl+C there): the decision is the pure function, the
  call site is the one line changed.
- **SHOULD 2 - `COM0` / `LPT0` were flagged as devices**; measured by the reviewer: `SHParseDisplayName` returns
  `...\COM0` and `...\LPT0` exactly (and fails for `COM1`). Fixed: digits 1-9 only; saltests `COM0`, `lpt0`
  FALSE, `COM1` TRUE.
- NOTE 1 - drag and drop and the shell context menu's Copy / Cut / Properties bind `twin.` to `twin` the same way
  (older than 523, outside the item; a move can act on the other file) -> Inbox item
  `drag-and-drop-and-the-shell-context-menu-act-on-twin-when` (bug, severity 6, `review:523`).
- NOTE 2 - the suite did not catch over-flagging (a `\\?\` path that needs none, which Explorer cannot parse):
  every browse row now also fails `clipboard: N plain path(s) given as \\?\` (notes `NEEDLESS ...`), with the
  same rule as `salexactpath.h` (bare device names with digits 1-9 and the superscripts); the category `p` has
  a file `COM0` (an ordinary file, its path must stay plain beside `twin.`, which takes the exact route).
  Offline check of the rule: `COM0`, `twin`, `NUL.txt` -> plain; `twin.`, `CON`, `LPT1\inside.txt`, `COM` +
  superscript 1 -> exact.
- NOTE 3 - a ZIP name without the UTF-8 flag in WTF-8 bytes (a lone surrogate) is read in the locale's code page
  on a UTF-8 system (garbled instead of U+FFFD before): wrong either way, older than 523, and no packer writes
  such a name without the flag; noted.
- NOTE 4 - `SetViewerCaption` (P2) confirmed correct.

### After round 3

- `.\build.cmd` and `.\build.cmd full release` BUILD SUCCEEDED; saltests `662353 checks, 0 failed` (+13);
  `check_encoding.py --strict` TOTAL 0.
- **Run 4** (`-Out %TEMP%\tc523_r4`, `-States cp1250-lpe1,utf8-lpe0 -Tests browse`): **40 PASS, 0 FAIL**, exit 0
  (`probe/r4-browse-summary.txt`); `browse_p` `disk=5 panel=5` (with `COM0`), no `INEXACT`, no `NEEDLESS`;
  `browse_s` PASS (its `NUL.txt`, `COM1.log` plain beside `CON`, `aux`, `dot.` exact). Host registry and
  clipboard unchanged, no session client left.

### Round 4 (independent agent, refute-first) - closes the reviews

Reviewer: **no MUST, no SHOULD**, 3 NOTE (severity 1-3); the round-3 fixes hold. Its measurements: saltests
662,353 / 0 failed; its own sandbox run `-States utf8-lpe1 -Tests browse` 20 PASS / 0 FAIL / 0 KNOWN, exit 0
(`browse_p` `disk=5 panel=5`, no INEXACT / NEEDLESS); host registry and clipboard unchanged, no session client or
program left; on build 26300 `COM0` / `LPT0` are files (`RtlIsDosDeviceName_U` 0, the shell parses them),
`COM1`, `con`, `aux`, `PRN`, `COM` + superscript are refused by the shell, a bare `nul` opens the device - the
exact form of a bare device name names that file; the suite's rule checked offline (NEEDLESS / INEXACT /
neither, `\\?\UNC\` included); the tree-view call site reads names relative to `GetPath()` like
`TreeFullPath`, a selection spread over folders is refused earlier (`ShellItemsFolder`); the callers of the
clipboard route (`CM_CLIPCOPY` / `CM_CLIPCUT`, disk panels; ZIP returns earlier).

- NOTE 1 - `CONIN$` / `CONOUT$` (the shell refuses them like `COM1`) now reach the clipboard as plain paths via the
  `menu == NULL` fallback (before 523: nothing); the program's own paste opens the file - an improvement,
  nothing to fix.
- NOTE 2 (the tree view's call site is not driven by the suite) and NOTE 3 (no end-to-end negative control of the
  NEEDLESS check) -> Inbox item `regression-suite-ctrl-c-in-the-tree-view-and-an-end-to-end` (tech-debt,
  severity 2, `review:523`).

A round with only severity 1-3 findings closes the run (the maintainer's rule of 2026-12-06).
