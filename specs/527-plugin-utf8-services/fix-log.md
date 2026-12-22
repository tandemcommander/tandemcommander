# Fix log - 527-plugin-utf8-services

Backlog item `plugin-ansi-services-interface-decision`. HEAD at the start: 8e30da73b.

## Measured before the change

A probe plug-in (`probe/svcprobe.cpp`) calls every service of the item and writes the answers as bytes.
`probe/build_svcprobe.ps1 -Sdk old` compiles it with the plug-in SDK of 8e30da73b, so `svcold.spl` is the
**plug-in built before the change**. It ran in a copy (`%TEMP%\tc527\base*`) of the portable Debug edition built from
8e30da73b, in three languages: English, Czech, and English with letters outside the code page
(`probe/patch_slg.py`: every `e` is U+0436, every `o` U+4E2D). System code page 1250. The answers are
kept in `probe/before/old_en.txt`, `old_cs.txt`, `old_x.txt` (700 lines each).

| Service | Czech | letters outside 1250 |
|---|---|---|
| `PrintDiskSize` | UTF-8 spaces between digits and code-page words in one text (`18<C2 A0>446... bajt<F9>`) | `0 byt?s` |
| `PrintTimeLeft` | (words are ASCII in Czech) | `0 s?c` |
| `ExpandPluralFilesDirs` | code page | `1 fil?` |
| `ExpandPluralBytesFilesDirs` | UTF-8 (since 157) | right |
| `GetGFNErrorText` | code page, cut at a byte | `A s?rv?r nam? is missing` |
| `EnumConversionTables` | bytes of convert.cfg (8 names not ASCII) | the same |
| `GetSalamanderCommand`, `EnumSalamanderCommands` | code page | `&Vi?w<TAB>F3` |
| `GetTargetDirectory` | code page | a picked `C:\<Greek> <Chinese>` comes back as `C:\?<DF>? ??` = another folder |

The defect is present: the interface has no other variant and plug-ins repair the texts on their own
(`fieldlen.h` in DB Viewer, conversions in the Code Viewer, `FTPTextToU8` around results in the FTP client).

## The program's side (T004-T011)

- `svcold.spl` (built with the SDK of 8e30da73b, not rebuilt) in the new program, `svc_probe.py compare` with `probe/before/`:
  English, Czech, letters outside 1250 - **0 different** each (654 lines and 41 module texts; the module list is compared by its texts).
- `svcnew.spl` (`probe/svcnew.inc`), `svc_probe.py check`: 498 texts, 358 of them with letters outside the code page, **0 wrong**; every rule
  (exact fit, one byte less, size 0 and -1, NULL, another thread, stored names) holds in all three languages.
- `saltests` `TestConvName527`: one expectation was wrong (the length counts the terminator), corrected; the rule itself was right.
- Trap: the probe's own rule "a `?` in a text is a loss" was wrong for two expressions whose English text holds a `?` ("?+* follows nothing").

## The plug-ins (T012-T020)

Moved: FTP, DB Viewer, File Comparator, Registry Editor, Batch Rename, Code Viewer, Undelete, SFTP, Checksum, PictView, UnCAB,
ZIP; switched off or samples: Automation, Checkver, DemoPlug, MMViewer, UnMIME, UnRAR. All eleven switched-off plug-ins compile
(each built once by msbuild; they are not in the solution build).

`probe/gui527_probe.ps1` (hidden desktop, a portable copy with a private configuration, languages patched so that every `e` is U+0436
and every `o` U+4E2D): **32 PASS, 0 FAIL** on the build after review 2 (23 of 23 before review 1, without the REGLEN rows) - `probe/result_gui_after.txt`. The same probe on the program before
the change: **4 FAIL** - `probe/before/gui_base.txt`:

| Row | Before | After |
|---|---|---|
| DB Viewer, file information | size `1<C2 A0>133 byt?s` (the separator shown as two letters) | `1 133 byt<U+0436>s` |
| DB Viewer, field length | `1 024 byt?s` | right |
| Batch Rename, count | `2 fil?s and 1 dir?ct?ry` | right |
| FTP operation window | `time left: 16 s?c` | right |

Weak spots of the negative control: only the language modules of the core, DB Viewer and Batch Rename were patched in the old tree, so
the FTP row fails partly because of unpatched texts (`s?c` is the real part). File Comparator and Code Viewer pass on both:
their own conversions were right before, the feature removed them.

Stored names (rows STORED): a table name saved by an older version is checked in the Code Viewer's menu, shown by File Comparator, and
still in the settings after three sessions. DB Viewer paints its cells itself: the bytes 91 A9 of the fixture are shown as
U+017E U+0159 (the stored table), not as the characters of code page 1250 (read from the picture).

## The guards (T021-T024)

- `tools/check_plugin_services.py`: 0 findings in 1599 files, self-test 25 cases, run by `build.cmd`. Negative control: a call of
  `SG->PrintDiskSize` added to `regedt/fs3.cpp` -> 1 finding, exit 1; removed -> 0.
- SDK headers: 326 comments `// encoding:`; only comments changed (checked on the diff).
- `check_encoding.py --strict` TOTAL 0; `--plugins --strict` shipped plug-ins 0 (9 report-only findings in switched-off plug-ins, as before).
- `build.cmd` and `build.cmd portable` succeed; `saltests` 663102 checks, 0 failed.
- `svcold.spl` (built before the change, never rebuilt) in the final build: 0 different in three languages; `svcnew.spl` 498 texts, 0 wrong
  (`probe/result_services_after.txt`).

## Findings fixed on the way (severity 5 or less)

- Automation (off): a script folder picked with up to 779 bytes was copied into 260 bytes - the list, the scripts
  found there, the script's `Path` and Run Focused Script hold it now (the last one refuses a path that does not fit).
- Multimedia Viewer (off): the header (a UTF-8 file name) was painted through the code page; the message about a file that cannot be opened
  mixed code page and UTF-8 (the parked item `mmviewer-open-error-name-mojibake` describes it, status not changed).

- FTP: the target path of an operation and the path of the free-space thread were cut to MAX_PATH bytes; the caption of the Operations
  window was read and written in the code page. A target path that older versions cannot read is stored as *Target Path Long*.
- MMViewer (off): exported and opened names went through code-page calls and a long name was copied into a MAX_PATH buffer.
- Automation (off): the list of script folders in its settings was code page. UnRAR (off): the volume field.
- UnRAR did not compile after the move (`SplFileDlgDetail::SplShowNameTooLong`), found by building the switched-off plug-ins.

## NOT DRIVEN

- SFTP item menu (needs a server), ZIP and UnCAB messages about a changed disk, PictView's message, copies to the clipboard (no clipboard on
  the hidden desktop), the FTP folder picker and the file dialogs of Registry Editor (the system's own dialogs), the switched-off plug-ins
  at run time. The rows a person can judge are lines of the release checklist.
- Registry Editor's menu: the probe takes a picture only; it is partly painted on both builds (menu animation).

## Work log

- The labels, buttons and titles of the plug-ins' own dialogs still show `?` with the patched languages: `LoadStr` is code page. Recorded as
  `plug-in-captions-and-column-names-only-in-the-code-page` (Inbox).
- Known and left alone: `screen-readers-get-garbled-names-from-the-core-path-labels` (a static text answers WM_GETTEXT with UTF-8 bytes) and
  `registry-wide-deletevalue-and-key-names` (key names of the registry service are code page) - both have their items; a change
  of the answers of frozen services did not belong here.
- Items this feature covers in passing, status not changed: `geterrortext-utf8-contract` and
  `plug-in-interface-does-not-say-that-column-names-are-code` ask for what the `// encoding:` comments now say.
- Trap: the first start of the Code Viewer shows an information box; its remembered table is used only for a file that is not UTF-8.

- Trap: the working folder of the Bash tool stays where a `cd` left it; relative paths of the next command failed.
- Trap: a portable copy takes the language of `Configuration\Language` only when `Version\Configuration` is
  stored too; without it the first start picks the language of Windows and the measurement was Czech twice.

## Review

### Contract, before any code (2026-12-22)

One independent reviewer (refute-first): 2 MUST, 9 SHOULD, 10 NOTE; `agy` was asked too and was at its usage limit (no answer).
All worked into `contracts/plugin-api-112.md`:

- **M1** a stored conversion name made on a 932/936/949/950 system could not be recognised by converting it back (measured: 5-8 of
  8 names lose letters) -> the raw names are converted forward and compared.
- **M2** code-page *content* sent through UTF-16 to the clipboard would lose bytes -> the old copy service stays for content, marked.
- S1-S9: built-in tables without convert.cfg, `*enabled` always written, NULL rules, the third FALSE of the folder picker and
  the size for `MAX_PATH` units, `SafeGet*W` follow Windows on FALSE, `GetColumn`, exceptions of "UTF-8 already", a NULL
  name is always a separator, which characters a comparison skips.

Second reading of the revised contract by the same reviewer: no MUST; 2 SHOULD and 5 NOTE (wording) worked in.

### The whole feature, round 1 (2026-12-22)

One independent reviewer: 1 MUST, 1 SHOULD, 5 NOTE; `codex` (read-only, input only): 8 claims; `agy` at its usage limit.

- **M1** (also codex 4) Registry Editor refused an exported file or an external editor of more than 259 *bytes* of UTF-8 - fixed: file, last folder,
  editor, arguments and folder hold MAX_PATH UTF-16 units; the fields take MAX_PATH - 1 units; a value older versions cannot read is
  stored as *Command Long*, *Arguments Long*, *InitDir Long*, *Last Export Directory Long* ("the program clears the key before
  each save" was wrong, see round 2). Probe rows REGLEN: a key exported into a folder of 100 Chinese letters - before the fix "file name too long", nothing
  written; after it the file is there and the next start shows the folder whole. A name that `.reg` makes too long is refused with a message.
- **S1** the comment of `CheckAndCreateDirectory` says that the text for a too long `dir` is code page (the answer of the old service is unchanged).
- **N1** the DB Viewer row of STORED is honest now (picture, a fixture whose letters differ). **N2** accepted: these File Comparator rows prove
  only that no broken letters appear. **N3** UnRAR (off): bounded by its library. **N4** closing step.
- codex 1, 5, 6 confirmed, fixed (see *Findings fixed on the way*). Not followed, reachable only with a hand-written `convert.cfg` or a
  foreign translation file: 2 (two table names of 199 bytes that differ in the last byte), 3 (an encoding name over 100 bytes is cut by the
  recogniser, as in the old service), 7 (a plural text over 1500 bytes), 8 (a regular-expression error over 599 bytes shows no text).
- Dialogs that ask for a file or folder through the older helper `SplGetFileNameU8` / `SplBrowseForFolderU8` with a buffer of MAX_PATH bytes
  (FTP logs and server types, PictView, Undelete, Batch Rename) refuse such a path as before; they call no service of this feature. They belong to
  the open item `folder-picker-other-dialogs-refuses-over-259-bytes`, which got a log line naming them.

### The whole feature, round 2 (2026-12-22)

A new reviewer: 1 MUST, 3 NOTE.

- **M1** the fix of round 1 never forgot a long value: `CPlugins::Save` clears the list of plug-ins, not the settings of a plug-in, so
  *Last Export Directory Long* (and the three others) stayed beside a newer short value and was read first. Fixed: a save deletes the
  other value of the pair, a load reads the short name first (an older version writes only that one). FTP's *Target Path Long* is not affected:
  its list clears the key itself. Probe rows `stored short` and `after an older version`: FAIL on the build of round 1, PASS now.
- **N1** Automation: two more places hold the longer script path; item and panel paths there are as before. **N2** the Multimedia Viewer's stack
  buffer of a viewed name has its own parked item (`mmviewer-a-file-path-over-259-bytes-overflows-a-stack-buffer`). **N3** closing step.

### The whole feature, round 3 (2026-12-22)

A new reviewer: **no MUST**, 1 SHOULD, 5 NOTE, the highest severity 3.

- **S1**, **N5** the commented examples of DemoPlug and one comment of Checkver still named the old services - corrected (the item asks that the
  sources show the right way). Only comments; not compiled as code.
- **N3**, **N4** `architecture/06` names `CSalamanderREGEXPSearchData` and, like `doc/plugin-vnext-migration.md`, says which texts are still code page.
- **N1**, **N2** `check_plugin_services.py` can overlook a call after `L' '` and in a macro; nothing is hidden today (all files scanned
  again by the reviewer) - Inbox item `the-plug-in-service-check-can-overlook-a-call-after-a-wide`.

### Probe note: the FTP case and Windows Firewall

The FTP case ran in active mode, so the program listened for the data connection, and Windows showed its firewall question on the
maintainer's desktop for every new path of the exe. The case now sets *Passive Mode* in the probe's private settings and has a row
`passive` that counts the listening sockets of the program during the download. Run alone on the build of review 2 at a path used
before: 4 PASS, 0 FAIL, 0 listening sockets seen. `probe/result_gui_after.txt` is the earlier full run (active mode, without this row).
No firewall rule was changed.
