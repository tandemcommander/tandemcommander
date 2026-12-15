# Fix log - 491-undelete-stream-names

Backlog item `undelete-a-crafted-ntfs-stream-name-writes-outside-the-cache` (source review:477, severity 6).
Maintainer decisions: none.

## Measurement before (main 8ce80b3f)

Build: `build\tandemcommander\Debug_x64` (undelete.spl built 2026-12-15 04:30, after the last Undelete
commit 04:15). New probe `probe/undel491_probe.ps1`, fixtures `probe/make_images491.py` (NTFS images
written byte by byte on feature 489's `make_images489.py`; one deleted file `ntthird.txt` with its own
data, a crafted named stream, then a stream `Zone.Identifier`).

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\491-undelete-stream-names\probe\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\491-undelete-stream-names\probe\undel491_probe.ps1 -Expect before -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
```

Result `probe/result_before.txt`: PASS 19, FAIL 13, NOT DRIVEN 2; registry restored and identical.

- stream `\..\..\tc491_esc_bs.txt`: F3 wrote `%TEMP%\tc491_esc_bs.txt` (the cache copy was
  `%TEMP%\SAL767.tmp\ntthird.txt`); Copy into `<root>\c_bs\x\out` wrote `<root>\c_bs\x\tc491_esc_bs.txt`.
  No box either time.
- stream `/../../tc491_esc_fs.txt`: the same.
- stream `:$DATA` (= the file's unnamed stream): a false "file exists, overwrite?" box about the file the
  restore had just written; after Yes the stream `Zone.Identifier` was missing.
- stream `.. `: copied without any box (trimmed by Windows).
- control (only `Zone.Identifier`): F3 and Copy fine.

Reachability: Undelete is `on` in `plugins.cfg`; Change Directory `del:<image>\{All Deleted Files}`
(no elevation for an image), F3 = `ViewFile` -> `CopyFile(view=TRUE)` into the disk-cache name;
F5 = `CopyOrMoveFromFS` -> `CopyFileList` / `CopyDir` -> `CopyFile(view=FALSE)`.

## Sites at HEAD

- `src/plugins/undelete/fs2.cpp` `CPluginFSInterface::CopyFile`: the stream loop "append stream names"
  (`*pathend = ':'; lstrcpyn(pathend + 1, stream->DSName, 3 * MAX_PATH)`).
- `src/plugins/undelete/fs2.cpp` `TestUndeleteOnExistingFile` (_DEBUG menu command only, read-only
  `_wfopen(..., "rb")` of `<path>:<stream>`).
- `src/plugins/undelete/library/stream.h` `EFIC_CONTEXT::EncryptedFileImportCallback`: writes the stream
  names into the raw EFS data handed to `WriteEncryptedFileRaw` (encrypted files only).
- `src/plugins/undelete/library/ntfs.h` (the `$DATA` attribute): `DSName` from the attribute, unchecked.
- Other `DSName` consumers (listing size, memory count, debug dumps, `StrICmp` lookups): no path built.

## Implementation

- `src/common/salundeletedisk.h`: `SalUndeleteStreamNameUsableU8(name)` - refused: NULL, empty, `\`, `/`,
  `:`. (First implemented as feature 477's `SalCacheTmpNameIsOneComponentU8`, which also refused names
  only of dots and spaces; changed by review 1 S2, see *Review*.)
- `src/plugins/undelete/fs2.cpp` `CopyFile`: every named stream is decided while the streams are
  collected, before anything of the file is written. Refused -> `SkipBadStreamName` (new member):
  `DialogError(hErrParent, BUTTONS_SKIPCANCEL, "<source>:<stream>", IDS_BADSTREAMNAME)` unless
  `SkipAllBadStreamNames`; Skip / Skip all leave it out (its size added to the total progress), Cancel
  returns FALSE (nothing of the file written, no cleanup needed). No stream left after a skip: nothing
  written, F3 returns FALSE (no viewer; `FreeFileNameInCache` with newFileOK FALSE), a restore TRUE (goes
  on). The write loop is unchanged: the file times are set on the last kept stream as before.
- `SkipAllBadStreamNames` (`undelete.h`) is reset where `SkipAllLongPaths` is (start of Copy / Move out
  of Undelete) and at the start of F3's copy.
- `library/stream.h` `EncryptedFileImportCallback`: refused names left out of the raw EFS data streams
  (the `$EFS` stream itself is found by its own loop, unchanged) - CopyFile asked about them before.
- `fs2.cpp` `TestUndeleteOnExistingFile` (_DEBUG only): refused names skipped with a trace.
- New string `IDS_BADSTREAMNAME` 106 (`undelete.rh2`, `lang/lang.rc2`; a free slot of the bundle 96..111):
  "The name of this stream is not valid on Windows, so the stream cannot be recovered."
- saltests `TestUndeleteStreamName491` (`src/saltests/undel491_tests.inc`): 30 checks - the probe's names,
  real NTFS names (`Zone.Identifier`, `$EFS`, `\x05SummaryInformation`, UTF-8, WTF-8, a 765-byte name), and
  every name of up to 4 characters over `a . space \ / : 0xC4 $` (4,681 names) equal to an independent
  oracle and to the 477 rule.

## Checks

- Encoding guard: `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- Build: `.\build.cmd` -> BUILD SUCCEEDED; `.\build.cmd full` -> BUILD SUCCEEDED.
- saltests: 659,322 (at 490) -> `saltests: 659352 checks, 0 failed`.
- Negative control of saltests: the rule replaced by `return name != NULL;` -> `659352 checks, 18 failed`,
  all in `undel491_tests.inc`; restored -> 0 failed.
- Probe after (`probe/result_after.txt`): PASS 53, FAIL 0, NOT DRIVEN 2 (EFS, raw volumes); registry
  restored and identical. The five cases of the measurement before (bs, fs, colon, dots, ok) went from
  13 FAIL to 0: no file outside the cache or the target, one box naming the stream on F3 and on restore,
  own data and `Zone.Identifier` restored (colon: no false overwrite question any more). Added after the
  first run: skipall (Skip all on the first of two crafted streams: one box), cancel (Cancel: no viewer,
  nothing written), only (a record of only a crafted stream: after Skip no viewer, nothing written) - new
  behaviour, the old build has no such box; their escape rows are the same route as bs.

## Translations (stop-rules §2.13)

- Entries (step 0): one new STRINGTABLE id, `IDS_BADSTREAMNAME` 106 (key `STRINGTABLE:6:106`); no changed
  entries.
- `src\vcxproj\build_langs.cmd --export-templates --module undelete` -> exported 1/1; `english_fallback`
  rows before: 0 in every language.
- Dry run: 1 unique gap per language (cs, de, fr, nl, hu, ro, sk, es), ~83 chars each.
- Merge `--formality prefer_more --budget 3328`: DeepL characters sent 664; validation failures 0;
  duplicate accelerators 0; controls widened to fit 66 (layout drift, the pipeline's normal output: 1-2
  rows per language, e.g. es `1104` / `1101` widths); `VERSION` row updated.
- Read-back: no informal register. The machine text named the stream otherwise than the module's
  existing string 92 ("default stream of the file $Bitmap") in five languages - pinned in
  `translations/ui-overrides.json` module `undelete` (`_feature_491` note): de `Strom`, hu `fajlfolyam`,
  ro `curs`, sk `stream`, es `corriente`. cs `proud`, fr `flux`, nl `stream` already matched.
  Merge again -> the pins applied as `human`; only the intended rows changed.
- `python -m translate.slt --verify` -> round-trip byte-exact for every file (306 files).
- `.\build.cmd full` -> BUILD SUCCEEDED.
- Regression of feature 489 (listing and restoring 42 NTFS / FAT / exFAT images, crafted and healthy):
  `specs\489-undelete-disk-structures\probe\undel489_probe.ps1` on this build ->
  `probe/result_489_regression.txt` PASS 130, FAIL 0, NOT DRIVEN 2; registry restored and identical.

## Review

### Review 1 (refute-first agent, at 05c958e4): no MUST

- **S1** a crafted deleted file / folder *name* (not a stream) restores outside the target folder
  (`..\..\x.txt` measured; F3 refused by the core, 477). Outside this item (the file's own name, not
  `"<file>:<stream>"`), severity 6 -> Inbox `undelete-a-crafted-deleted-file-or-folder-name-restores`
  (source review:491).
- **S2** names only of dots and spaces were refused on a wrong premise ("Windows trims it"): every write
  opens the stream in the extended-length form (core `SafeFileCreate` -> `SalPathToWExtAlloc`: collapses
  only whole `.` / `..` components, trims nothing; plug-in `SplU8ToWExtAlloc`), the measurement before
  restored the `.. ` stream as a stream without a box, and NTFS stores `...`, ` `, `. .`. Severity <= 5,
  fixed: `SalUndeleteStreamNameUsableU8` refuses only NULL, empty, `\`, `/`, `:` (the item's own list;
  `salcachename.h` no longer included); spec Q2 / edge case / FR-001 / FR-005, contract, research, plan
  updated; saltests: the dots names accepted, the exhaustive loop compares with an oracle and with the 477
  rule except names only of dots and spaces; probe case dots now expects no box and the `.. ` stream kept
  (row KEPT). Negative control: the rule switched back to the 477 rule -> `659354 checks, 7 failed` (the
  six dots names + the exhaustive comparison).
- **N1** the box texts were loaded through the code page (`String<char>::LoadStr`) into `DialogError`,
  which shows UTF-8 (Romanian "s-comma" lost under 1250). Fixed for both boxes of the module
  (`IDS_BADSTREAMNAME`, and `AppendPath`'s `IDS_PATHTOOLONG`, finding on the way): new static
  `LoadStrU8` in `fs2.cpp` (UTF-16 resource -> UTF-8, code-page fallback as `FormatResU8`). Not driven in
  another language (the probe runs English).
- **N2** `SkipAllBadStreamNames` not set in the constructor - set there now (harmless before: reset on
  both routes before it is read).
- **N3** layout drift of the translation merge (1-2 widened controls per language): the pipeline's normal
  output (stop-rules §2.13), accepted.
- **N4** `CopyFileList` returns TRUE after Cancel - pre-existing, its callers stop on the per-file
  result; not changed.

After the fixes: `.\build.cmd full` BUILD SUCCEEDED; saltests `659354 checks, 0 failed`; probe
`probe/result_after.txt` PASS 54, FAIL 0, NOT DRIVEN 2 (dots: no box, `.. ` kept); encoding guard below.

### Review 2 (refute-first agent, at c1d5bbea): no MUST, no SHOULD

Re-ran saltests (`659354 checks, 0 failed`) and the probe (PASS 54, FAIL 0, NOT DRIVEN 2; registry
identical). Accepting dots-and-spaces names confirmed safe on every route: `\\?\<file>:<name>` created
streams `..`, `.. `, ` `, `...`, `. .`, `.`, `$DATA`, `$I30`, `x.`, `x ` by those exact names with the file's
own data untouched; every `SafeFileCreate` call goes through `SalPathToWExtAlloc` (no non-`\\?\`
fallback), whose canonicaliser removes only whole `.` / `..` components (the last component always holds
the `:`); EFS writes the name into the raw backup data, never as a Win32 path; the _DEBUG command opens
through `SplU8ToWExtAlloc`.

- **N1** the *Implementation* bullet of this fix-log still described the rule before review 1 - corrected
  (record text).
- **N2** the probe's synopsis still said dots-and-spaces names are skipped - corrected (record text).
- **N3** (severity 1) the current file's progress bar stops short of 100% when a stream is skipped
  (`FileTotal` still counts it) - by the maintainer's rule for a round of severity 1-3 only, not fixed:
  Inbox `undelete-the-file-progress-stops-short-of-100-when-a-stream` (source review:491).

Review rounds end here (only severity 1-3 left).
