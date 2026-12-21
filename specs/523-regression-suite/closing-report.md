# Closing report - 523-regression-suite
Backlog item: long-path-and-unicode-regression-suite - Repeatable test of long paths and Unicode names in the running program
Outcome: closed

## What changed

- **The suite** (`tools/regression/`, README there): `run-regression.ps1` runs browse, copy, move, delete,
  rename, find, view, compare, pack and unpack of the program in Windows Sandbox over prepared names
  (accented, Chinese, emoji, NFD, unpaired surrogates, special names, pairs a plain Win32 path confuses,
  255-unit components, long UTF-8) and paths of 259 / 260 / 300 / 1,000 / 32,000 characters, in four states:
  code page 1250 or "Beta: Use Unicode UTF-8", each with `LongPathsEnabled` 1 and 0. One full run takes about
  72 minutes. The attached `suite.ps1`, `lib.ps1` and `make_testdata.ps1` are reused and extended; the sandbox
  states follow feature 464 (`sbx464.ps1`).
- **Verdicts:**
  - A row fails on any crash evidence: the process ended, is unresponsive, a crash window, the exit code, a
    bug report, a WER dump, an Application-log event (read after the suite closed the program).
  - A row also fails on the disk: a manifest of every item with its SHA-256, never the absence of a message.
  - A state fails when it did not finish, its suite did not end normally, it skipped a group, or it left
    crash evidence that no row names.
  - The host's registry key and clipboard are checked before and after, and the sandbox's session clients
    are ended.
  - Dumps and the event log are kept outside the sandbox.
  - KNOWN rows (`known-failures.json`) name their owning backlog item.
- **Not added to the release steps**: the decision item `run-the-long-path-and-unicode-regression-suite-before-every`
  asks the maintainer (the item's *Approach*).
- **Fixed in the program on the way:**
  - **P1 + round 1-3 of the review**: Ctrl+C / Ctrl+X of a selection with `dot.`, `space ` or `CON` put
    nothing on the clipboard, and with `twin.` beside `twin` (also below a folder `twin.` in the tree view)
    put `twin` there. Now a path Win32 would read as another item goes through the program's own CF_HDROP
    as `\\?\` (`src/common/salexactpath.h`). That covers a component ending with a dot or a space, and a bare
    device name `CON` / `nul` / `COM1`-`COM9` - not `NUL.txt` or `COM0`, which are ordinary files on
    Windows 11. The program's own paste takes back only `\\?\X:\` and `\\?\UNC\` (`src/shellib.cpp`).
  - **P2**: the viewer's title of a path of 259 bytes or more showed its first 259 bytes. Now it shows `...`
    and the end, cut at a whole character (`src/viewer3.cpp`).
  - **P3 + review round 2**: legacy archive names were read in the system code page, which is UTF-8 under
    "Beta: Use Unicode UTF-8", so every Czech letter became U+FFFD. Affected: ZIP without the UTF-8 flag,
    TAR, CAB without `_A_NAME_IS_UTF`, and ISO 9660. Now such names are read in the system locale's legacy
    code page (`src/plugins/shared/spllegacycp.h`; ZIP, TAR, UnCAB, UnISO).

## Measurements (before / after, commands)

- Before (ad107f3de): no whole-program suite. The attached driver could not run (`SbxNative.cs` missing), and
  its `Classify` ignored crash events and the close, so the 0.6.1 crash of F3 on a 32,000-character path
  passed.
- Full run 1 (`run-regression.ps1`, all states, all groups): 218 PASS / 2 FAIL / 28 KNOWN. The FAIL rows were
  the legacy ZIP in both UTF-8 states (P3).
- Full run 2 (after round 1): **224 PASS / 0 FAIL / 28 KNOWN**, exit 0, 72 minutes
  (`probe/full-run2-summary.txt`).
- Run 3 (after round 2: `-Tests browse,unpack`, four states): **108 PASS / 0 FAIL / 4 KNOWN**
  (`probe/r3-browse-unpack-summary.txt`).
- Run 4 (after round 3: `-Tests browse`, cp1250-lpe1 and utf8-lpe0): **40 PASS / 0 FAIL**
  (`probe/r4-browse-summary.txt`).
- The rounds 2-3 changed only the clipboard route, the paste of `\\?\` paths and the plug-ins' legacy names,
  so the groups that cover them were re-run.
- Negative controls (the 0.6.1 portable build):
  - `view_lp32000` FAIL, crash 0xC0000374 + Application Error event (`probe/nc1-061-view-summary.txt`);
  - `browse_p` FAIL (`twin` for `twin.`) and `browse_s` FAIL (empty clipboard) (`probe/nc3-061-browse-summary.txt`);
  - in a UTF-8 state the four legacy unpack rows FAIL, `EXTRA=2 MISSING=2` (`probe/nc4-061-unpack-utf8-summary.txt`).
- Further negative controls:
  - a manifest with one added item fails the copy row;
  - `probe/nc_known.ps1` (the KNOWN rule) 7 of 7, its mutant caught;
  - `probe/nc_state.ps1` (the state check) 9 of 9, its mutant 5 wrong.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`; `python tools/check_cp_calls.py` -> OK.
- `.\build.cmd` (Debug x64) and `.\build.cmd full release` -> BUILD SUCCEEDED.
- saltests `662353 checks, 0 failed` (522: 662,259; `TestLegacyCp523`, `TestExactPath523`).
- Every run left the host's registry key and clipboard unchanged, and no sandbox session client behind.

## Reviews (findings and what was done)

Four refute-first reviews by independent agents, plus a read-only second opinion (codex) in round 1; agy was at
its quota. Details: `fix-log.md`, section *Review*.

- **Round 1:** 2 MUST, both fixed.
  - A state that failed or stopped half-way reported 0 rows and exit 0. Now there are DONE / `suite-exit` /
    `groups.txt` / `SUITE_DONE` markers and `Check-State`.
  - Every run left `WindowsSandboxRemoteSession.exe` processes on the host. They are now ended and reported.
  - SHOULD: the `twin.` clipboard defect, fixed (`salexactpath.h`). The Recycle Bin item is kept as a safety
    exception.
  - NOTEs and codex: the KNOWN entries were tightened; plus other fixes.
- **Round 2:** no MUST; 3 SHOULD, all fixed: the `\\?\Volume` paste, Windows 11 device names, and the other
  archive plug-ins (with TAR / CAB / ISO samples).
- **Round 3:** no MUST; 2 SHOULD, both fixed: tree-view names, `COM0` / `LPT0`.
  - NOTE: drag and drop and the shell context menu bind `twin.` to `twin`. Inbox item, severity 6, older than
    523.
  - NOTE: the suite now fails a needless `\\?\` path.
- **Round 4:** no MUST and no SHOULD; 3 NOTEs of severity 1-3. The test-coverage notes went to the Inbox; this
  closes the run (the maintainer's rule for severity 1-3).

## Owed to a person (the lines added to the release checklist)

- Add the CHANGELOG entry below (`CHANGELOG.md` has no unreleased section; versions are the maintainer's).
- Decide whether the suite joins the release steps: decision item
  `run-the-long-path-and-unicode-regression-suite-before-every`.

CHANGELOG entry (for the next release's section):

```text
- **Copying a name ending with a dot or a space, or a device name, to the clipboard copied nothing or the
  wrong item** (feature 523): Ctrl+C / Ctrl+X of `name.` or `name ` put nothing on the clipboard, and with
  `twin.` beside `twin` the other item - a paste then copied or moved `twin`. Such an item now goes on the
  clipboard in its exact form, so a receiver gets exactly that item or refuses it. Drag and drop and the
  shell's context menu still pass the trimmed name (to be fixed separately).
- **Archives made on older systems showed question marks instead of accented letters with "Beta: Use Unicode
  UTF-8"** (feature 523): names in ZIP archives without the UTF-8 flag, TAR archives, cabinets and ISO 9660
  images are now read in the legacy code page of the system's language, as on a system without that setting.
- **The viewer's title of a very long path showed its beginning** (feature 523): it now shows `...` and the
  end of the path, so the file's name is visible.
- **A regression suite for long paths and foreign names** (feature 523, `tools/regression`): runs the main
  operations in Windows Sandbox under four Windows settings and fails on any crash or item missing on the
  disk.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- P1 (severity 3): Ctrl+C of names the shell cannot parse copied nothing.
- P2 (severity 2): the viewer's title of a long path.
- P3 (severity 4): legacy ZIP names under the UTF-8 code pages. Extended in review 2 to TAR, UnCAB and UnISO.
- Review round 1 SHOULD 3: the `twin.` clipboard (older than 523).
- Review rounds 2-3: as above.

## New Inbox items (slug - title)

- `copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space` - Copy and permanent delete refuse a file whose
  name ends with a dot or a space (bug, severity 4, measure:523; a safety exception: lifting the worker's
  guard needs an audit of its own).
- `delete-to-the-recycle-bin-leaves-what-the-recycle-bin` - Delete to the Recycle Bin leaves what the Recycle
  Bin refuses although the user chose to delete it permanently (bug, severity 5, measure:523; it changes the engine of 518's standing-rule flow).
- `run-the-long-path-and-unicode-regression-suite-before-every` - Run the long-path and Unicode regression
  suite before every release (decision, severity 5).
- `drag-and-drop-and-the-shell-context-menu-act-on-twin-when` - Drag and drop and the shell context menu act on
  twin when twin. is selected (bug, severity 6, review:523).
- `regression-suite-ctrl-c-in-the-tree-view-and-an-end-to-end` - Regression suite: Ctrl+C in the tree view and
  an end-to-end control of the needless exact-path check (tech-debt, severity 2, review:523).
- `other-archive-plug-ins-read-legacy-names-as-utf-8-under-the` was created and removed in this run (fixed
  here after review 2).
