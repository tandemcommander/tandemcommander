# Closing report - 506-undelete-item-names
Backlog item: undelete-a-crafted-deleted-file-or-folder-name-restores - Undelete: a crafted deleted file or folder name restores outside the target folder
Outcome: closed

## What changed

- A deleted file or folder whose name, as read from the volume (NTFS, FAT, exFAT), is not one name on
  Windows - `..\..\x`, `a/../../x`, `x:y`, `..`, `.. ` - is no longer restored outside the target folder or as
  a stream of another file. Each such item gets one box "This name is not a valid file or folder name on
  Windows, so the item cannot be recovered." (`IDS_BADITEMNAME` 107, 8 languages) with Skip / Skip all /
  Cancel; nothing of it is written; the well-named items around it are restored as before.
- The rule is feature 477's one-name rule: `SalUndeleteItemNameUsableU8` (`src/common/salundeletedisk.h`) =
  `SalCacheTmpNameIsOneComponentU8`, with `saltests` checks (`TestUndeleteItemName506`).
- `src/plugins/undelete/fs2.cpp`: `CopyFile` (restore only - View is already covered by 477) and `CopyDir`
  check the name as read and again the name typed in FAT's "Damaged Filename" dialog;
  `RenameDuplicateFiles` never numbers a refused name (`.. (1)` would be another, valid name); a deleted
  folder named exactly `..` is left out of the listing; `CopyFileList` reports a Cancel to its caller
  (optional `listFailed` keeps the top level's old low-memory handling).
- Probe `specs/506-undelete-item-names/probe/` (generator `make_images506.py`, 39 images; driver
  `undel506_probe.ps1`).

## Measurements (before / after, commands)

- Before (75d2f4c2): `probe/result_before.txt` - PASS 106, FAIL 55: the crafted items written two folders up,
  into the target's parent, as streams; the `..` folder listed beside the up-dir with a memory leak.
- After: `probe/result_after.txt` - PASS 207, FAIL 0, NOT DRIVEN 2 (raw volume and EFS), registry restored
  identical. Command: `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\506-undelete-item-names\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\506-undelete-item-names\probe\undel506_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"`.
- Negative controls (each a plug-in built with one part of the fix removed): N1 rule off 51 FAIL; N2-N4 7
  FAIL; N5 refused names numbered 4 FAIL; N6 typed name unchecked 4 FAIL; main's plug-in on the review-1
  cases 16 / 9; review 2's M1 (`CopyFileList` back to `return TRUE`) 4 FAIL.
- Every case of *Expected* measured before and after: `fix-log.md`, *Measurement before* and *Measurements
  after*.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL 0.
- `.\build.cmd full`: BUILD SUCCEEDED; `.\build.cmd` after the review-2 fix: BUILD SUCCEEDED.
- `saltests`: 660,097 checks, 0 failed.
- Translations: 1 new string in 8 languages, `slt --verify` byte-exact.
- Regression probes of the area (114 with 148, 115, 489, 491): identical rows with the branch's build and
  with main's plug-in; re-run after the review-2 fix (`fix-log.md`, *After review 2*). Feature 324 has no
  GUI probe (its rule is in `saltests`).

## Reviews (findings and what was done)

- Review 1: no MUST. S1 (FR-004, FR-005 and F4 not driven) - probe cases dup, fdmg, ddmg, dmgcancel, fnul
  and the listfile rows added, failing with main's plug-in and with mutants N5 / N6; NOTEs measured (a
  file "NUL" is restored as an ordinary file; a folder ending in a space or dot is refused by the core's
  `SafeFileCreate` for every caller - not this feature's; a listed file `..` is clean).
- Review 2: no MUST; re-ran the measurements and built its own negative controls. NOTE 1 (severity 1, a
  regression: the top level ignored a low-memory failure) fixed and reviewed again by a narrow review (no
  findings); NOTE 2 (324 not explained) documented; NOTE 3 (severity 2) to the Inbox.

## Owed to a person (the lines added to the release checklist)

- One line in `manual-checks-owed-before-the-next-release`: Undelete with a crafted deleted name on a
  real volume (as administrator), by drag and drop, and an EFS file - the run drove disk images only.
- The CHANGELOG entry below (no `## [Unreleased]` section exists; versions are the maintainer's).

CHANGELOG entry:

```text
- **Undelete could restore a crafted deleted file or folder outside the target folder** (feature 506): a
  deleted item whose name, as stored on a damaged or crafted NTFS, FAT or exFAT volume, was not a valid
  Windows name (for example `..\..\x` or `x:y`) was written two folders up, into the target's parent or as
  a hidden stream of another file. Such an item is now refused with one message (Skip / Skip all /
  Cancel) and nothing of it is written; every other item is restored as before. Cancel inside a folder
  now ends the whole restore. Still open: such an item cannot be recovered under another name.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- F1: a deleted folder named exactly `..` was listed beside the panel's up-dir and leaked memory (Debug
  "Detected memory leaks!") - now left out of the listing.
- F2: Cancel inside a folder did not end the restore (`CopyFileList` always returned TRUE).
- F3: "No" to the partial-recovery question ended the rest of the folder - now skips only that file.
- F4: `SourcePath` not reset after a cancelled damaged-name dialog of a folder.
- Review 2 NOTE 1: the top level's low-memory failure reported again as before.

## New Inbox items (slug - title)

- undelete-cannot-recover-deleted-files-whose-names-are-not - Undelete cannot recover deleted files whose
  names are not one name, not even under a number
