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

## Checks (step 6)

- `python tools/check_encoding.py --strict` → TOTAL: 0 finding(s).
- `.\build.cmd full` → BUILD SUCCEEDED (exit 0).
- `saltests.exe` → saltests: 660097 checks, 0 failed.
- Probe after: PASS 161, FAIL 0, NOT DRIVEN 2 (the full build changed only the language modules).
- Tasks T001-T018 done.
