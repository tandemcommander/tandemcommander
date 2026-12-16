# Fix log - 506-undelete-item-names

Backlog item `undelete-a-crafted-deleted-file-or-folder-name-restores` (review:491). Main at start: 75d2f4c2.

## Maintainer decision (binding)

2026-12-15: stability and security first, no regression - every case of Expected measured before and after,
the regression probes of the whole area, negative controls, an independent review re-running the
measurements; each result recorded here. Followed: sections *Measurements*, *Regression probes*,
*Negative controls*, *Review*.

## Measurement before (75d2f4c2, Debug x64 build of HEAD)

New fixtures `probe/make_images506.py`: NTFS images (records by 489's writer), FAT12 images with long names
(114's writer; the short name's lost first byte chosen so that the plug-in links the long name back),
exFAT images. Each image: deleted folder `top` holding a deleted folder `wrap` (the case's crafted items
and `ok.txt`) and `zz.txt`. Probe `probe/undel506_probe.ps1`: Change Directory `del:<image>\top`, Select
All, Copy (F5) into `<case>\x\out`, every box answered (the name box with the case's button).

Command (PowerShell, repository root):
`powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\506-undelete-item-names\probe\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\506-undelete-item-names\probe\undel506_probe.ps1 -Expect before -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"`

Result `probe/result_before.txt`: PASS 99, FAIL 51, NOT DRIVEN 2; registry restored identical. On NTFS,
FAT and exFAT alike:

| case | before |
|---|---|
| fbs `..\..\tc506_fbs.txt` | written to `<case>\x\` (outside out) |
| ffs `a/../../../tc506_ffs.txt` | the same |
| dbs folder `..\..\tc506_dbs` + inner.txt | folder and file created in `<case>\x\` |
| ddots folder `..` > folder `..` > file | the file written to `<case>\x\` (each `..` one level up) |
| skipall (two crafted files) | both escaped, no box |
| cancel | escaped, no box; wrap\ok.txt and zz.txt written |
| fcolon `tc506_fc:x.txt` | file `wrap\tc506_fc` with a stream `x.txt` created |
| fdots file `..` | "This name has already been used for a directory." (the core's box) |
| dsp folder `.. ` | error 123 from the file system |
| ok (control) | restored, no box |

The first layout (crafted items directly in the listed folder) showed: a folder named `..` in the panel is
not selectable (the panel takes it as its up-dir), and every instance that listed it ended with Debug
"Detected memory leaks!" - LIST rows (`-Only *-list`, Debug build of HEAD): 3 FAIL (NTFS, FAT, exFAT).

## Findings on the way (measured)

- F1 (severity 2): a deleted folder named exactly `..` listed beside the plug-in's up-dir leaks memory and
  takes the up-dir's role (Enter would go up). Fixed: not listed.
- F2 (severity 3): `CopyFileList` always returned TRUE - Cancel (or any stop) inside a folder ended only
  that folder's list, the restore went on with the parent's next items. Fixed: the result reaches the
  top; the top level keeps its old handling.
- F3 (severity 4): the partial-recovery question's No returned the same FALSE as Cancel: the rest of the
  folder was silently not restored (with F2 fixed it would end the whole restore). Fixed: No skips only
  that file.
- F4 (severity 1): `CopyDir` left `SourcePath` extended after a cancelled damaged-name dialog. Fixed.

## Implementation

Commit 81e5a7ee (all in the plug-in and its header; no core change, plug-in interface unchanged):

- `src/common/salundeletedisk.h`: `SalUndeleteItemNameUsableU8` = feature 477's `SalCacheTmpNameIsOneComponentU8`
  (the header now includes `salcachename.h`).
- `src/saltests/undel506_tests.inc` (`TestUndeleteItemName506`): the probe's names, accepted real names, a
  765-byte name, and every name of up to 4 characters over `a . space \ / : 0xC4 $` against an independent
  oracle, against 477's rule, and against 491's stream rule (they differ exactly on the 30 dots-and-spaces
  names).
- `fs2.cpp` `CopyFile` (restore only; View unchanged) and `CopyDir`: the name as listed is checked before
  `FixDamagedName`, the chosen name after it; a refused item gets `SkipBadItemName` - `DialogError`
  Skip / Skip all / Cancel, the text `IDS_BADITEMNAME` (107, UTF-8 via `LoadStrU8`), the item shown as
  `<source folder>\<name>`; Skip adds the item's share of the total progress (file size + 1, a folder's
  `GetDirSize(r, 1)`) - nothing of it is created.
- `CFileList::RenameDuplicateFiles`: a refused name is never numbered.
- `CopyFileList` returns its result (F2); `CopyOrMoveFromFS` ignores it as before (it was always TRUE).
- The partial-recovery question's No: `skipThisFile`, the partial copy still removed, `CopyFile` returns
  TRUE (F3). View keeps its old answer handling.
- `CopyDir` restores `SourcePath` after a cancelled damaged-name dialog (F4).
- `ListCurrentPath` leaves out a folder named exactly ".." (F1).

Build: `.\build.cmd` BUILD SUCCEEDED (the one C4267 warning of fs2.cpp is the old `fd.NameLen = strlen(...)`
line, moved). saltests: 660,097 checks, 0 failed.

## Measurements after

Probe after (Copy, build of 81e5a7ee): `probe/result_after.txt` - PASS 161, FAIL 0, NOT DRIVEN 2; registry
restored identical. Every crafted case on NTFS, FAT and exFAT: exactly one box "This name is not a valid
file or folder name on Windows, so the item cannot be recovered." naming the item, nothing outside the
target, `wrap\ok.txt` and `zz.txt` restored with their data; cancel: nothing after the crafted item
(`wrap\ok.txt` and the later `zz.txt` absent); skipall: one box for two items; partial (NTFS): the
question answered No, `a_part.txt` absent, `wrap\ok.txt` and `zz.txt` restored; ok: no box; LIST rows
(a folder ".." in the listed folder): clean end, no leak report.

Probe before, re-run with the main plug-in (75d2f4c2's `undelete.spl` swapped into this build, then the
build's own put back, SHA-256 checked - session script `run_with_spl.ps1`): `probe/result_before.txt` -
PASS 106, FAIL 55, NOT DRIVEN 2: the 51 FAILs of the first measurement, 3 LIST leaks and the partial case
(`wrap\ok.txt` missing - F3 reproduced).

Move (F6): Undelete offers no Move (its file system has only "copy from"; the probe's Move run opened no
window for any row: `probe/result_move_not_offered.txt`); drag and drop calls the same `CopyFileList`.

## Negative controls

Plug-ins built from this branch with one part of the fix taken out, swapped into the build one at a time
(`run_with_spl.ps1`; the build's own plug-in put back and SHA-256 checked after each run):

- N1, the rule returns TRUE for every non-NULL name: `probe/result_neg_n1_rule_off.txt` - PASS 110,
  FAIL 51: no box for any crafted item on NTFS, FAT and exFAT; the escapes `x\tc506_*` come back for
  fbs, ffs, dbs, ddots, skipall and cancel; fcolon creates `wrap\tc506_fc_*` (a stream of the item);
  fdots and dsp end in the old "Error Creating File" box. The probe sees the defect when the rule is off.
- N2-N4, `CopyFileList` returns TRUE again, the listing keeps a ".." folder, the partial question's No
  returns FALSE again: `probe/result_neg_n234.txt` - PASS 154, FAIL 7: cancel CONTENT on all three
  file systems (`zz.txt` restored after Cancel), the three LIST rows (Debug "Detected memory leaks!" at
  exit), and ntfs-partial CONTENT (`wrap\ok.txt` missing). Each of the three parts is needed.

## Translations (stop-rules 2.13)

- Entries (`git diff 75d2f4c2 -- src/plugins/undelete/...`): one new string, `IDS_BADITEMNAME` (107); no
  changed text, no dialog change; no `english_fallback` rows before.
- `src\vcxproj\build_langs.cmd --export-templates --module undelete` → templates exported 1/1.
- Dry run (`--formality prefer_more`): 1 unique gap, ~89 chars in each of the 8 enabled languages.
- Real merge `--budget 3424`: DeepL characters sent 712; validation failures 0; duplicate accelerators 0.
  `git diff -- translations`: 16 files, one row each (`.slt` 107 and its `.origin`); no layout drift.
- Read back: cs, de, fr, nl, hu, ro, sk, es - formal or impersonal everywhere (de "Dieser Name ist unter
  Windows kein gültiger Datei- oder Ordnername ...", fr "Ce nom n'est pas un nom de fichier ou de dossier
  valide ...", nl "Deze naam is geen geldige bestands- of mapnaam ...", es "Este nombre no es válido como
  nombre de archivo o carpeta ..."); same words as the module's string 106 (feature 491). No pins.
- `python -m translate.slt --verify` → round-trip byte-exact for every file (306 files).
- `.\build.cmd full` → BUILD SUCCEEDED; the 8 language modules of the plug-in rebuilt.

## Regression probes of the area

Every earlier probe of the Undelete plug-in's restore and listing code, run with this branch's build and
again with the main plug-in (75d2f4c2) swapped in (session script `run_regress.ps1`, the build's plug-in put
back and SHA-256 checked after each swap); the row names and verdicts are identical between the two runs
of each probe (`diff` of the row columns):

| Probe | Branch | Main plug-in |
|---|---|---|
| 114 `undelnames_probe.ps1` (with 148's rows) | `result_regress_114_branch.txt` PASS 33, FAIL 0, ND 4 | `result_regress_114_main.txt` same |
| 115 `undelleft_probe.ps1` | `result_regress_115_branch.txt` PASS 23, FAIL 0, ND 2 | `result_regress_115_main.txt` same |
| 489 `undel489_probe.ps1` | `result_regress_489_branch.txt` PASS 130, FAIL 0, ND 2 | `result_regress_489_main.txt` same |
| 491 `undel491_probe.ps1` | `result_regress_491_branch.txt` PASS 54, FAIL 0, ND 2 | `result_regress_491_main.txt` same |

Registry restored identical after every run; no instance left running.

Feature 324 (named in spec User Story 3 / SC-004) has no GUI probe: its `probe/measure_volume.py`
measures the Win32 facts behind `UndPathsMayShareVolume` (fs2.cpp, the same-partition warning), which
this feature does not touch; its pure rule `salsamevolume.h` is checked by `saltests` (660,097 checks,
0 failed). So 324 has no row in the table (review 2, NOTE 2).

## Checks (step 6)

- `python tools/check_encoding.py --strict` → TOTAL: 0 finding(s).
- `.\build.cmd full` → BUILD SUCCEEDED (exit 0).
- `saltests.exe` → saltests: 660097 checks, 0 failed.
- Probe after: PASS 161, FAIL 0, NOT DRIVEN 2 (the full build changed only the language modules).
- Tasks T001-T018 done.

## Review

### Review 1 (independent agent, refute-first) - no MUST

Re-ran saltests (660,097 / 0) and the probe after (PASS 161, FAIL 0, ND 2), and built a negative control of
its own (the `CopyDir` checks off: folder cases dbs, ddots, dsp fail on all three file systems, fbs and ok
still pass). Callers enumerated (CopyFileList from CopyDir and CopyOrMoveFromFS - F5 and drag and drop; View
unchanged; restore.cpp walks live names; Debug-only sites; the plug-in's own virtual folder names pass the
rule). The binding decision followed.

- **S1 - FR-004, FR-005 and F4 not driven by any row.** Done: four cases added to the probe
  (`make_images506.py`, `undel506_probe.ps1` - `Drive` now answers FAT's "Damaged Filename" dialog, edit
  1301: the case's text typed, then OK / Cancel, counted apart from the boxes):
  - `dup` (NTFS, exFAT): two deleted files ".." in wrap - FR-005;
  - `fdmg` (FAT): a short-name-only file with its first byte lost, the dialog answered
    `..\..\tc506_dm_fat.txt` + OK - FR-004 in `CopyFile`;
  - `ddmg` (FAT): the same for a folder (`..\..\tc506_ddm_fat`) - FR-004 in `CopyDir`;
  - `dmgcancel` (FAT): a damaged folder, the dialog answered Cancel - the restore ends.

  Measured (`-Only *-dup,*-fdmg,*-ddmg,*-dmgcancel`):
  - branch: all 25 rows PASS (in the full run `result_after.txt`);
  - main plug-in: `result_before_review1.txt` PASS 16, FAIL 9 - dup: no box, `wrap\.. (1)` and
    `wrap\.. (2)` restored (NTFS, exFAT); fdmg: `x\tc506_dm_fat.txt` written outside the target; ddmg:
    `x\tc506_ddm_fat\inner.txt` outside; dmgcancel: `zz.txt` restored after Cancel;
  - N5 (the plug-in with `renumber[k] = TRUE` again): `result_neg_n5_numbered.txt` PASS 21, FAIL 4 - exactly
    the dup rows (`.. (1)`, `.. (2)` restored);
  - N6 (the check after the damaged-name dialog off in `CopyFile` and `CopyDir`):
    `result_neg_n6_typed_name.txt` PASS 21, FAIL 4 - exactly fdmg and ddmg (escapes written).

  F4 (`SourcePath` put back when the damaged-name dialog of a folder is cancelled): since Cancel now ends
  the whole restore (the result is passed up), the wrong `SourcePath` has no later item to show it - the
  `dmgcancel` row proves the Cancel itself; the reset stays as cheap hygiene, verified by reading.
- **NOTE 1 - a deleted file "NUL" feared to go into the null device.** Measured, not confirmed: case `fnul`
  (files "NUL" and "COM1.txt", all three file systems) - no box, both restored as ordinary files with
  their data (the core opens the target in the "\\?\" form), the same with the main plug-in
  (`result_review1_notes.txt`, `result_review1_notes_main.txt`: PASS 21, FAIL 0 each). The case stays in
  the probe.
- **NOTE 2 - an EFS error inside a folder now ends the whole restore.** Consistent with the top level (an
  OK-only error box ended it there already); nothing is lost. No change.
- **NOTE 3 - FAT numbers equal deleted names while it reads the volume.** Two FAT folders ".." become
  ".. (1)" / ".. (2)" before the plug-in's list; safe (ordinary names). FR-005 speaks of the plug-in's own
  numbering; the `dup` case is made for NTFS and exFAT only.
- **NOTE 4 - a folder whose name ends in a space or a dot.** Measured with a temporary case `dtrail`
  (folders "b " and "a." with a file each): on every file system one box per folder - "(123) The filename,
  directory name, or volume label syntax is incorrect", Retry / Skip / Skip all / Cancel - the folder and
  its files not restored, nothing written elsewhere; identical with the main plug-in
  (`result_review1_dtrail.txt`, `result_review1_dtrail_main.txt`). The cause is a deliberate rule of the
  core, not of Undelete: `CSalamanderSafeFile::SafeFileCreate` (src/safefile.cpp, "spaces and dots at the
  end of the directory name being created are undesirable") refuses such a folder with
  ERROR_INVALID_NAME for every caller (archive unpack too). Not a defect of this feature; no change. The
  case was taken out of the committed probe (it fails on both builds by that rule).
- **NOTE 5 - a FILE named ".." listed: not checked for leaks.** Rows `<fs>-listfile` added (fdots images,
  top\wrap listed): PASS on all three file systems with this build and with the main plug-in (clean END,
  no leak report).

After review 1: the probe with every case (39 images: 36 restore cases on NTFS, FAT and exFAT + LIST and
LISTFILE rows) on this branch's build, `probe/result_after.txt` - **PASS 207, FAIL 0, NOT DRIVEN 2**;
registry restored identical. (Before review 1 the same file held the 31-image run, PASS 161.)

### Review 2 (independent agent, refute-first, with review 1's findings) - no MUST

The reviewer re-ran saltests (660,097 checks, 0 failed), the full 506 probe (PASS 207, FAIL 0, ND 2,
identical to `result_after.txt`) and the 491 probe (PASS 54, FAIL 0, ND 2, row for row as
`result_regress_491_branch.txt`), and built its own negative controls in a worktree:

- main's plug-in (75d2f4c2): PASS 30, FAIL 20 - every row review 1 added (dup on NTFS and exFAT, fdmg,
  ddmg, dmgcancel) and cancel, fbs and ok fail, the crafted items written outside the target;
- M1, this branch with only `CopyFileList` reverted to `return TRUE`: exactly 4 FAIL (the CONTENT rows of
  ntfs/fat/exfat `cancel` and `fat-dmgcancel`, `zz.txt` present) - Cancel inside a folder ends the restore
  only because the result is now passed up.

It confirmed review 1's answers (S1 covered by failing rows; NOTE 4 is the core's rule,
`src/safefile.cpp` `SafeFileCreate`), enumerated the callers (`CopyFileList` from `CopyDir` and
`CopyOrMoveFromFS` - F5 and drag and drop; View (F3) keeps the core's rule of feature 477; the other
`SalPathAppend` sites on deleted names are navigation or Debug-only; `restore.cpp` works on live names) and
the stops that now end the whole restore from inside a folder (Cancel in the overwrite / create-error /
write boxes, the progress window's Cancel, Cancel in the damaged-name dialog, EFS errors) - no partial
copy is left behind differently than before. Process note: the reviewer wrote by mistake one line to this
tree's `fs2.cpp` (a relative path) and restored it at once with `git checkout --`; nothing was built from
it; `git status --short` was empty afterwards (checked by the run).

Findings and what was done:

- **NOTE 1 (severity 1, a regression of this feature - fixed):** at the top level a low-memory failure of
  `RenameDuplicateFiles` used to make `CopyFileList` FALSE and so set `cancelOrHandlePath` and skip the
  change notification; since `CopyFileList` reports a Cancel, the top level ignored its result, so that
  failure was no longer reported. Fix: `CopyFileList` gets an optional `BOOL* listFailed`, set only when
  the list could not be prepared; `CopyOrMoveFromFS` fails the operation on it exactly as before, a
  Cancel still does not. Not drivable (it needs an allocation failure); checked by reading - the old
  behaviour on that path is restored, every other path unchanged. After the fix: Debug build, the 506
  probe `result_after.txt` **PASS 207, FAIL 0, ND 2** again, registry identical; the area's regression
  probes re-run with this build (*After review 2* below). A narrow refute-first review of this fix alone
  (agent, by reading): no findings - main's low-memory handling at the top level restored exactly;
  Cancel, success, the folder caller `CopyDir` (default `NULL`) and drag and drop as at HEAD;
  `listFailed` set on every path; only two callers. Its NOTE, recorded: a low-memory failure of
  `RenameDuplicateFiles` *inside a subfolder* now ends the whole restore (on main it ended only that
  parent's list) - the same rule as a Cancel there (F2); at the top level the result is as on main.
- **NOTE 2 (documentation):** spec names 324 among the probes; the reason it has no row is added under
  *Regression probes of the area*.
- **NOTE 3 (severity 2, recorded):** two deleted files both named `..` in one folder are never offered,
  not even under a number - the spec's conservative choice (FR-005); the files' contents cannot be
  recovered by Undelete. To the Inbox (a round with only severity 1-3 findings):
  `undelete-cannot-recover-deleted-files-whose-names-are-not`.

### After review 2 (the NOTE 1 fix)

Debug build (BUILD SUCCEEDED); `probe/result_after.txt` PASS 207, FAIL 0, ND 2, registry identical; the
area's regression probes re-run with this build (session script `run_regress_branch.ps1`), row names and
verdicts identical to the earlier branch runs (and so to main's plug-in):
114 PASS 33 / FAIL 0 / ND 4, 115 23 / 0 / 2, 489 130 / 0 / 2, 491 54 / 0 / 2 - registry restored identical
after each; encoding guard TOTAL 0.
