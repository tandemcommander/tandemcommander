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
