# Fix log - 546-loadstr-ui-letters

## Measured before (2026-12-23, HEAD 9c86ff311)

- `build.cmd full portable` at HEAD succeeded (21 plug-ins, 198 language modules).
- The English language modules were patched by `specs/527-plugin-utf8-services/probe/patch_slg.py` (e -> U+0436,
  o -> U+4E2D), so every text loaded through the code page shows `?`. `gui527_probe.ps1` on that tree, rows DB, REN,
  FC, CV: `Charact?r`, `D?n't chang?`, `L?w?r cas?`, `Fil? C?mparat?r C?nfigurati?n`, `Visual Studi? Light`, ...
  The defect is there (`BL verify`).
- The core compiled with the draft guard (`salnocptexts.h`): 340 refused code-page calls; 1,370 `LoadStr` calls in
  the core, about 1,750 in the 21 plug-ins.

## What was done, in order

1. **Contract** (`contracts/text-contract.md`): a text of the program is UTF-8 from `LoadStrU8` to the place that
   shows it; it is shown by the helpers of `src/common/saltextu8.h` (UTF-8 first, a torn last letter dropped, a text
   that is not UTF-8 read whole in the code page - older plug-ins give such texts).
2. **Core** (`edda9a9ff`) and **the 21 plug-ins** (`d72169edf`): every text-loading and text-showing place judged and
   moved; the list with a judgement for each of the 3,529 places of the base is `text-places.tsv`
   (`probe/list_places.py`). Services that older plug-ins call keep their code-page answers.
3. **Check** (`51a4a6b88`): the compiler refuses the code-page functions (`salnocptexts.h`), `tools/check_cp_texts.py`
   what the compiler cannot see; `build.cmd` runs it. An exception is marked `// code-page text: <reason>`.
4. **Controls keep their kind** (`1bdbbbff6`): a control subclassed with a code-page procedure painted its text through
   the code page and took it so from list boxes and edits. `CWindow` over a control, `AttachToControl` and
   `CreateEx` of a foreign class now use `AttachToWindowKeepKind` in both window libraries.
5. **Copyright texts** as UTF-8 (`SAL_U8_LITERAL`): a plain literal with the copyright sign is compiled in the code page of the
   computer that builds and made a whole composed text code-page text.
6. **Titles of dialogs** (found by the Windows Sandbox run, see below): Windows takes the title of a dialog made by
   `DialogBoxParamA` / `CreateDialogParamA` through the code page (`Zmenit atributy`), though the template is UTF-16.
   `SalDialogTitleFromTemplate` stores the title of the template again, first thing in `WM_INITDIALOG`: in `CDialog` and
   the property pages of both window libraries, and through `SalDialogBoxParamU8` / `SalCreateDialogParamU8` in ZIP,
   SFTP, UnCAB and PictView, which call Windows directly. The check refuses a new such call.

## Findings fixed on the way (severity 5 or less)

- Checksum: a cancelled calculation was compared with a text that could never be equal.
- Compress / Encrypt in a Debug build stopped on uninitialised locals (`fileswn5.cpp`, `ChangeAttr`).
- File Comparator: with low memory `LoadStrU8` called itself without end.
- The titles of the settings pages and of the settings window lost letters (`sheets.cpp`).

## Findings left as they are (severity 5 or less, not texts of the program)

- FTP: column names typed by the user into a server type are stored in the code page (a stored format).
- PE Viewer writes its text dump in the code page; the mask field of *Convert* is read in the code page.
- ZIP: the texts of a self-extracting archive are data of its format in the code page (marked); the stub `selfextr` is
  not built by the tree.
- FTP `IDS_PROXYERRUSERPASSAUTHUNSUP` in a language that is off is longer than its 300-byte buffer: it is shown up to a
  whole letter.
- `tserver` (the Debug trace window, not part of the build) does not compile at the base commit either: `handles.h`
  declares three wide functions twice in a UNICODE project (170, 520), and `sheets.cpp` needs `saldpi.cpp` (536). With the
  three declarations guarded its sources compile with the changed window library. `translator` builds.

## Measured after

- **Checks**: `check_cp_texts.py` 0 findings (99 marked places, 1,199 files), its self-test 42 / 0 failed, its negative
  control finds a planted text in all 23 parts of the tree; `check_encoding.py --strict` 0; `check_cp_calls.py` OK.
- **Builds**: `build.cmd full` (Debug), `build.cmd full release portable`: BUILD SUCCEEDED.
- **saltests**: 777,684 checks, 0 failed (171 of them `--texts546`; 161, those before review 1, also in Windows Sandbox under 1252 and 1250).
- **Letters outside the code page, host, ACP 1250** (`ui546_probe.ps1`, English modules changed by `patch_slg.py`, after the
  dialog titles also by `mkfix546.py dialogs`): before 156 rows FAIL (`probe/result_changed_letters_before.txt`), after 0 rows with a lost
  letter, 240 PASS (`result_changed_letters_after.txt`). Every plug-in of the 21 has rows in both.
- **Windows Sandbox, Czech** (`sbx546.ps1`): under 1252 the build before has 139 windows with a lost letter
  (`result_1252_before.txt`), the new one none (`result_1252_1250_after.txt`). `same546.py`: 212 of 214 windows show the same texts under
  1252 and 1250; the two others are not texts (no printer driver was ready in one start; a question that came later).
  Under 1250 the build before showed names with Czech and Japanese letters as mojibake in 8 windows (the panel title in an archive,
  the overwrite question, the FTP download): right now too.
- **An older plug-in** (`svcprobe` of 527, built with the interface before): 654 lines and 41 module texts the same in the old and the
  new program (`result_old_plugin.txt`).
- **NOT DRIVEN**: the settings of plug-ins that have none; the folder history of an empty session; PictView *Page*, *Delete*, *Copy To*; RegEdit
  *Edit value*, *Properties*; the end of an FTP connection that is refused (it needs Esc on a real keyboard; the same before). Their texts take
  the same helpers and are judged in `text-places.tsv`.

The first Sandbox run found the titles of dialogs (point 6): the probe on the host had not seen them, because
`patch_slg.py` changes the strings and leaves the dialogs alone. The probe changes both now, and it then found one more
place: a title read back from a code-page dialog to be composed (`(C:) Driv? Inf?rmati?n`, *Drive information*).
`SalGetWindowTextU8` / `SplGetWindowTextU8` read the stored title of such a window.

## Review

**Round 1** (independent, refute-first): 2 MUST, 0 SHOULD, 4 NOTES. Decisions followed; 294 unbounded copies of a text compared with
their buffers in all languages; its own probe run 37 PASS / 0 FAIL (build before: 23 FAIL).

| Finding | Severity | Done |
|---|---|---|
| MUST: PictView copied the tip of the zoom tool into `buff[255]`; in Russian and Ukrainian (languages that are off) it has 302 / 304 bytes of UTF-8 | 4 | the tip is shown without a copy (`statsbar.cpp`) |
| MUST (regression): UnISO's information file has UTF-8 sentences now, but the labels of the image were written as their raw bytes; one byte that is not UTF-8 made the viewer read the whole file in the code page | 4 | the labels are converted (`ViewerStrNcpy`, `CLabelU8`); probe row *the information file* |
| NOTE: names of fonts from `LOGFONTA` stood in UTF-8 sentences | 2 | converted in the four places |
| NOTE: DB Viewer left a cell out of the clipboard text with low memory | 1 | the message about low memory, no copy |
| NOTE: names of columns copied without a limit into 30 bytes | 1 | `SalCopyTextU8` (whole letters, unit tests); `AddStrToStr` cuts at whole letters too |
| NOTE: `CStaticText::SetText` showed a text with a torn last letter in the code page | 1 | the torn letter is dropped, as in the other helpers |

A second opinion was asked of `codex` twice for the whole diff: the first run gave nothing, the second was refused by its content filter.
Its earlier opinion on the dialog titles found no defect.

Repeated after the fixes: both builds, `saltests` 777,684 / 0, all source checks 0 findings, all four probe groups on fresh trees: 0 rows with
a lost letter, 0 FAIL. In that run UNISO and VIEW (beside the unit tests, slow machine) met their windows late and left rows NOT DRIVEN;
repeated alone they passed. The new row: the build before `the information file FAIL not UTF-8, 347 bytes`, now `PASS UTF-8`.

**Round 2** (independent, 84b65defb): 0 MUST, 1 SHOULD of severity 3, 3 NOTES of severity 1-2; the fixes of round 1 hold; its probe run 64 PASS / 0 FAIL,
the build before 23 FAIL. A round with only severity 1-3 findings closes the run (a rule of the maintainer); its findings:

- SHOULD, 3: PictView's Exif *Copy* reads a UTF-8 value in the code page while the list now shows it right -> Inbox
  `pictview-exif-copy-puts-another-text-on-the-clipboard`.
- NOTE, 2: `mkfix546.py data` makes no table for the DB Viewer case -> Inbox `window-probe-of-546-the-db-viewer-case-has-no-table`.
- NOTE, 1: FTP and SFTP copy a few column names with `lstrcpyn` (bounded; a torn letter is dropped where it is shown) - left.
- NOTE, 1: DB Viewer searches logical values by their code-page text - marked, left on purpose.
