# Fix log - 479 UnCAB unsafe member and next-cabinet names

Backlog item `uncab-a-member-named-with-dotdot-is-extracted-outside-target` (severity 8, area other-plugins,
source analysis:2026_12_13, TC-SEC-002). Maintainer decisions: none.

## Measurement before (HEAD 1f4c7f56, Debug x64 build of that commit)

Fixture `probe/mkcab479.py` (stored MS-CAB writer built on 381's `cab381.py`, the cabinets accepted by
Windows' `expand.exe -D`); probe `probe/cab479_probe.ps1` on the hidden desktop:

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log ... -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File <probe> -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label before"
```

Result `probe/result_before.txt`: **9 FAIL / 15 PASS** (11 RUN rows + 11 END rows; END rows all PASS):

| Row | Before |
|---|---|
| DOTDOT-UNP (Alt+F9) | `..\..\esc.txt` -> `<row>\a\esc.txt`, `sub\..\..\up.txt` -> `<row>\a\b\up.txt` - **written outside the target**, no window |
| DOTDOT-COPY (F5 from the opened cabinet) | the same escape |
| STREAM-UNP / -COPY | `a.txt:s` wrote the NTFS stream `a.txt:s` |
| DEV-UNP | `CON`, `x\nul.txt`, `t.txt.` created under those names |
| DRIVE-UNP | `C:\drv.txt` -> "Error Creating Directory (123)" box, nothing extracted |
| NEXT-UNP | next cabinet `..\evil.cab` (a valid second cabinet lying there): `c.txt` extracted, then "Unable to create or open file" + appended system text (123). The `..` file is **not read**: `Open` uses the `\\?\` form, which keeps `..`; `SalGetFileAttributes` (normalized) did see it |
| NEXTDISK-UNP | next disk `..\D2` accepted, the whole set extracted |
| NEXT-OPEN | opened in the panel: the same box + "Cabinet not found.", the panel inside the cabinet |
| NEXTOK-UNP, MAKECAB-UNP, NEXTOK-OPEN | controls: PASS |

Probe trap met while measuring: `Home, End` focused the **last** file of src - the second volume of a set
(`MAKECAB-UNP` then asked "continued from a previous volume"); the probe now uses `Home, Down` (after `..`).

Reachability: UnCAB is `on` in `plugins.cfg`; Unpack (Alt+F9) on a `.cab` -> `UnpackWholeArchive` ->
`FDICopy` -> `Notify(fdintCOPY_FILE)` -> `UnpackFile` -> `SalPathAppend(TargetDir, name)` ->
`SafeFileCreate`; F5 from the panel -> `UnpackArchive` -> the same callback; listing -> `ListArchive` ->
`Notify` -> `ListFile`.

## Decisions (spec Clarifications)

- Names cleaned once, where `Notify` decodes them (listing, matching and extraction see one name).
- An unsafe next cabinet / disk refuses the whole cabinet (as the too-long refusal does).
- The disk name is checked only when a next cabinet is named.
- MEDIUM C1 of analyze accepted: two stored names cleaning to one name meet the existing Overwrite
  question (087's behaviour); no probe row.

## Implementation

- `src/plugins/uncab/cabname.h`: `CabNextNameIsPlain` (C1) and `CabNextNameAccepted` (C2).
- `src/plugins/uncab/uncab.cpp`: `CabMemberNameToU8` (decode + `SalArcCleanItemPath`) used by
  `fdintCOPY_FILE` and `fdintPARTIAL_FILE` - one safe name for the listing, `DoThisFile` and `UnpackFile`;
  `CabNextNamesSafe` checked at every `fdintCABINET_INFO` and at `fdintNEXT_CABINET` (`fdie == NONE`)
  before anything is opened -> `SetLastError(ERROR_SUCCESS)`, `Error(IDS_UNSAFENEXTCAB)`, -1.
  `SetLastError` because `Error()` appends the system text of the last error (the measured box showed
  "Unable to create or open file.<system text>").
- `src/plugins/uncab/uncab.h`: `U8_MAX_CAB_ITEM` = 2 x `U8_MAX_CAB_NAME`; `UnpackOneFile` (check, `rootDir`)
  and `UnpackFile` (`message`, `nameInArc`) take it, so a cleaned (grown) listed name is never refused.
- `IDS_UNSAFENEXTCAB` 1044 (the free slot of the 1040-1055 bundle) in `uncab.rh2` / `lang/lang.rc2`.

## Checks

- Encoding guard `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` and `.\build.cmd full` -> `BUILD SUCCEEDED` (no new warning in uncab / saltests).
- saltests -> `saltests: 658265 checks, 0 failed` (`TestCabNames479`: C1 lists, C2 readings, an oracle over
  all 1,554 names of 1-4 characters from { a . space \ / : } - every accepted name joined to a folder
  names one item directly in it by `GetFullPathNameA`, 90 accepted, 0 escapes - the probe's member names
  through `SalArcCleanItemPath`, the growth bound). First run: 1 failed - my expectation `accepted > 100`
  was wrong (90 is exact: 120 names of { a . space } less 30 of dots / spaces only); fixed to `== 90`.
- **Negative control (saltests)**: `CabNextNameIsPlain` returning true for any non-empty name ->
  `saltests: 658265 checks, 21 failed` (16 refused names, the oracle `escapes == 0` and its count, 3 C2
  checks); rule restored, 0 failed.
- **Probe after** `probe/result_after.txt`: **24 PASS / 0 FAIL** (all 11 RUN rows; the 9 rows failing
  before pass; the 3 controls unchanged). NEXT-UNP / NEXTDISK-UNP / NEXT-OPEN show exactly one box
  "The cabinet names its next volume with a path instead of a plain file name. The cabinet was refused.",
  nothing extracted, the panel not inside the cabinet (it shows the last saved left path of the probe's
  previous row - the command line's path failed to open).
- **Negative control (probe)**: `probe/result_before.txt` is the same probe on the build of HEAD 1f4c7f56
  (the old `uncab.spl`): the same 9 rows fail.
- Regression: `specs/381-uncab-wtf8-name/probe/cab381_probe.ps1` -> 18 PASS / 0 FAIL
  (`probe/regress_cab381.txt`) - the WTF-8 names, the refused flagged names (silent, unchanged).

## Translations (stop-rules §2.13)

- Step 0: one new entry, `IDS_UNSAFENEXTCAB` (STRINGTABLE, id 1044) of module `uncab`; no changed entry.
- `build_langs.cmd --export-templates --module uncab`; dry run: 1 gap per language (~100 chars) x 8.
- Merge `--formality prefer_more --budget 3600`: DeepL characters sent 800; validation failures 0.
- Read-back: DeepL named the cabinet otherwise than the module's texts (1028/1031/1037): cs/sk "Archiv",
  de "Cabinet" (module: "CAB-Datei", a volume "Teilarchiv") + wrong gender "seinen nächsten Volume",
  es "archivo CAB" (module: "fichero cabinet"), hu "CAB-tárhely" (= storage; module "Cabinet fájl"),
  fr / nl / ro "cabinet" without the module's "fichier" / "bestand" / "fișierul". All 8 pinned in
  `translations/ui-overrides.json` (module `uncab`, symbol key `IDS_UNSAFENEXTCAB`, note `_feature_479`);
  register formal / impersonal everywhere; no `%` arguments. Merge again: 0 gaps; `translate.slt --verify`
  -> `round-trip byte-exact for every file` (306 files).
- Layout drift committed with the feature (pipeline output): de 2 rows, fr 1, nl 1, ro 1, es 1 (the
  "Don't display this message" check box widths); cs, hu, sk 0. VERSION rows 185 -> 199 in all 8.
- `.\build.cmd full` -> `BUILD SUCCEEDED`.

## Review

### Review 1 (refute-first, independent agent)

- **MUST-1 - valid makecab sets with an empty disk label were refused.** `CabNextNamesSafe` checked the
  disk name whenever a next cabinet was named, and `CabNextNameIsPlain("")` is false; makecab writes an
  empty next-disk name when `DiskLabelTemplate` is empty. Reviewer's rows on the build of bc78a2fc:
  `MKNODISK-UNP` 0 of 2 files + the refusal box, `MKNODISK-OPEN` the box, panel outside. My own spec had
  added "non-empty" for the disk name, which the item's *Expected* does not ask.
  **Fixed**: the pair rule moved into `cabname.h` as `CabNextNamesAccepted` (contract C3, saltests 10
  checks: no next cabinet -> accepted whatever the label; an empty label accepted; a path in either refused;
  an undecodable name refused); `uncab.cpp` `CabNextNamesSafe` only decodes and calls it. Probe rows
  `MKNODISK-UNP` and `MKNODISK-OPEN` added (makecab set with `.Set DiskLabelTemplate=`): PASS.
- **SHOULD-2 - a disk label with `:` or `/` refuses a valid set** (`Setup: Disk */3`, reviewer's
  `MKCOLON-UNP`). The check follows the item's *Expected* to the letter (disk name "only as a plain file
  name"); dropping it contradicts *Expected* -> a maintainer question: Inbox `decision` item
  `uncab-should-the-next-disk-label-of-a-cabinet-header-be` (recommendation: check only the next-cabinet
  name). Its second half (the message spoke only of the "next volume") **fixed**: the English now reads
  "The cabinet names its next volume or disk with a path instead of a plain name. The cabinet was refused.";
  the 8 pins rewritten in the module's terms (de "Datenträger", fr "disque", es "disco", nl "disk",
  hu "lemez", ro "disc", cs/sk "disk"); merge 0 gaps, 0 DeepL characters, `slt --verify` byte-exact.
- NOTE-3 (two names cleaning to one meet the Overwrite question): 087's behaviour, already recorded.
- NOTE-4 (a later volume refusing after earlier volumes were extracted): consistent with the spec's
  "refuse the cabinet" decision; nothing outside the target. Kept.
- NOTE-5: the rest confirmed (one name at the decode point, `fileName + RootLen` safe, the growth bound,
  both readings of the next name, the outer loops' `NextCAB` checked before use, slot 1044, pins).

After the fixes: `.\build.cmd full` -> BUILD SUCCEEDED; saltests -> `658275 checks, 0 failed`; encoding
guard TOTAL 0; probe `probe/result_after.txt` -> **28 PASS / 0 FAIL** (13 RUN rows incl. MAKECAB-UNP,
MKNODISK-UNP / -OPEN), registry restored identical.

### Review 2 (refute-first, independent agent)

- No MUST. The reviewer re-ran the probe plus 5 rows of its own (`ODD-UNP` / `-COPY`: members `..`,
  `.\dot.txt`, `/fwd/a.txt`, `a/../../b.txt`, a flagged `..\é.txt` -> `_`, `dot.txt`, `fwd\a.txt`,
  `a\b.txt`, `é.txt`; `CHAIN-UNP` / `-OPEN`: a valid second volume whose own header names `..\evil.cab` -
  refused with the one box, the first volume's file kept; `SUBDIR-COPY`: F5 from `dotdot.cab\sub`) - 38 / 0
  on the branch build; **negative control** with `uncab.spl` built from 1f4c7f56 in its own worktree: 14 FAIL
  (the 9 original rows and all 5 of its rows; `SUBDIR-COPY` wrote `a/up.txt` outside the target).
- SHOULD-1 - spec FR-004 and contract C3 still described the disk name as "non-empty" and the old use:
  **fixed** (FR-004 and C3 rewritten to `CabNextNamesAccepted`; the never-happening cleaning failure is
  described as the -1 it is).
- NOTE-2 - *Expected* says "again in `UnpackFile`": the name is cleaned once at the decode point in `Notify`,
  and `UnpackFile` (its only caller is `Notify`) receives only the cleaned name - the same effect, one name
  for listing, matching and extraction (spec *Clarifications*).
- NOTE-3 - "no `..`" in a next name is implemented as "not only dots and spaces": `..a` and `a..b.cab` are
  plain names; the saltests oracle (`GetFullPathNameA`) finds no accepted name that leaves the folder. Kept.
- NOTE-4 - the message says "with a path" also for a dot-only name or `:`: wording only. Kept.
- NOTE-5 - pre-existing (feature 104's fallback), severity 2: `CabPathToWExtAlloc` decodes the whole
  joined path in the code page when the next-cabinet name is not UTF-8. Round with only severity 1-3
  findings -> Inbox `uncab-a-code-page-next-cabinet-name-makes-the-whole-cabinet`, no further fixing.
