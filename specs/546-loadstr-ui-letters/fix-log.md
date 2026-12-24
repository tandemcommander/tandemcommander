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
