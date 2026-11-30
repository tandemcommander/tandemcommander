# Fix log - 433 Portables file operations

Backlog item `portable-devices-file-operations` (GitHub issue #36). Branch `433-portables-file-ops`, from `main` at `2e06e1a5`.

## Measurement before (2e06e1a5, by reading)

- `src/plugins/portables/wpdfs.h`: `CWpdFS::SUPPORTED_SERVICES = 0U` - the plug-in advertises only
  `FS_SERVICE_GETFSICON`. The framework's `Delete`, `CopyOrMoveFromFS`, `CopyOrMoveFromDiskToFS`,
  `CreateDir`, `QuickRename` (`fxfs.cpp`) are `_ASSERTE(0); return FALSE;` stubs.
- Reachable from the user action: F5 in a disk panel with the device in the other panel →
  `src/fileswn8.cpp` finds no `FS_SERVICE_COPYFROMDISKTOFS`, leaves the target empty ("no copy/move from disk
  to FS") → the path error box of the issue's screenshot. In the device panel Copy / Move / Delete are
  disabled (`src/mainwnd1.cpp` asks the services).
- No WPD device on the build machine: `Get-PnpDevice -Class WPD` lists only "Unknown" (not present)
  entries; the session is not elevated (no VHD / removable volume can be attached). The probe therefore
  uses a simulated device built into the Debug plug-in (`contracts/fake-device.md`).
- The probe's "before" run on the unchanged build: see *Probe*.

## Decisions

- Scope (spec Clarifications): copy + move both ways, delete, create folder, quick rename on the device;
  device↔device copy, view, properties, attributes are not part of it.
- Safe replace on the disk: temporary file beside the target + `SalReplaceWithTempW` (105).
- Safe replace on the device: rename the old object aside → write the new one → delete the old by its id;
  a failed write renames it back.
- Move: the source goes only after a verified complete copy (sizes); a folder only when emptied.
- Delete: recursive by the plug-in, `PORTABLE_DEVICE_DELETE_NO_RECURSION` per object; a folder that cannot
  be listed whole is not deleted.
- Device names Windows cannot hold: refused (`SalIsValidFileNameComponent`), never altered.

## Work

- `src/common/salwpdrules.h` (+ `TestWpdRules433` in saltests): name equality (CompareStringOrdinal, any
  case), the move-removal rule, the parse of a typed `pd:` target, the aside name.
- `src/plugins/portables/wpdobjects.*`: the WPD primitives (list, info, find, read stream, create file +
  commit, create folder, delete one object without recursion, rename via `WPD_OBJECT_ORIGINAL_FILE_NAME`).
- `src/plugins/portables/wpdops.*`: the operations - copy / move device -> disk (temporary file +
  `SalReplaceWithTempW` for an existing file; the device's size checked; a move removes the source only
  when the device confirms the size again), copy / move disk -> device (an existing device file renamed
  aside, the new one written and committed, the old one deleted only when the new one's size is confirmed;
  a failed write renames it back; a folder merged; a linked local folder skipped), delete (recursive, a
  folder only when emptied, the non-empty question by `SALCFG_CNFRMNEDIRDEL`), create folder, rename
  (refused onto an existing name). Messages: the program's dialogs (overwrite, Skip / Skip all / Cancel,
  question), the wait window with Cancel.
- `src/plugins/portables/wpdfs.*`: `SUPPORTED_SERVICES` = copy/move from FS, copy/move from disk to FS,
  delete, create dir, quick rename; the five overrides; `WpdResolveFolder` walks `pd:\device\storage\...`.
- `src/plugins/portables/wpdfake.*` (Debug only) + `device.cpp`: the simulated device
  (`contracts/fake-device.md`).
- `precomp.h`: `_WIN32_WINNT` 0x0501 -> 0x0601 (the project's value; `salsafereplace.h` needs Vista APIs;
  the plug-in uses no version-sized structure - checked by grep).

## Findings fixed on the way

- `CWpdBaseContentItem` passed `WPDFS_LEVEL_CONTENT` to its base for every item, so a storage reported
  itself as content (severity 1: nobody asked before this feature; the operations need the level to refuse
  a storage). Now the level given. Probe row LEVEL: Delete on "Internal storage" is refused.

## Translations

- Module `portables`, 34 new strings (no changed ids). First dry run: 40 gaps + "discarded legacy: 48"
  - the ids 130-163 opened string bundles between existing ones and renumbered the later bundles (rule 084).
  Moved to 19472-19505 (bundles 1218-1220, after the last one, 1217): 34 gaps per language, 0 discarded.
- Real merge: 8 languages x 34, DeepL characters 15,752, validation failures 0.
- Read back: 31 pins in `translations/ui-overrides.json` (`_feature_433` notes): the stray spaces around the
  line break of IDS_ERRTARGETMASK (7 languages), French "périphérique" -> the module's "appareil" (16),
  Czech "z zařízení", Spanish IDS_WAITDELETE, Romanian "dosar"/"folder", Slovak "priečinok"/"zložka",
  Hungarian IDS_ERRRENAME. Second merge: 0 gaps; `slt --verify` byte-exact (298 files). Register formal
  (Sie / vous / u / usted). No dialog changed: no re-laid-out controls.

## Probe

`probe/wpd433_probe.ps1` on the hidden desktop. The normal edition's probe refuses to run while another
`tandemcommander.exe` runs (the maintainer's own instance ran, its path not readable): it shares the
registry key. The probe therefore runs a copy of the Debug **portable** edition (428: its own hive,
kernel objects scoped per copy), `-Portable`; the installed edition's key is only hashed before / after
(row REGISTRY) - never deleted or imported.

- Before (`2e06e1a5`): by reading (R1) - the services are absent; the simulated device does not exist in
  that build.
- `result_after1.txt`: 36 PASS / 5 FAIL - three probe bugs (`..` inside a `\\?\` path is not normalized,
  the reference copies were "missing"; the outcomes shown were right), DOWN-BADNAME hung the program (the
  simulated device opened its files without `\\?\`, so `bad.` could not be read and the listing failed).
- `result_diag.txt`: with the simulated device fixed DOWN-BADNAME passes; the new row LIST-FAIL (a device
  object whose properties cannot be read, seam `~failprops`) reproduces the hang: the core retries a path
  whose listing failed and the framework's `ChangePath` never shortens it. Pre-existing upstream framework
  code, severity 7 -> Inbox item `portables-a-device-object-whose-properties-cannot-be-read` (rule 11);
  the row runs only with `-Only LIST-FAIL`.
- `result_after2.txt`: **41 PASS, 0 FAIL** (20 rows RUN + 20 END + REGISTRY).

## Owed to a person

- A real Android phone (MTP): copy a photo to the disk and back, overwrite it (Yes), delete it, create and
  rename a folder, move a file each way - the simulated device follows the WPD contract as documented; a
  real driver's behaviour (the properties it needs for a new object, renames, sizes) is not proven here.

## Review

### Review 1 (independent agent, refute-first)

No MUST. Re-ran the probe (41/41), saltests, encoding guard; a negative control (a device file deleted
before its replacement is written) made UP-FAILWRITE FAIL as it should; extra failed-move rows passed.
- SHOULD-1 (fixed): every disk folder with a reparse point was refused as a link, also a OneDrive cloud
  placeholder (tag 0x9000601a). Now the listing's tag decides through `SalListedDirIsLink`
  (`salreparse.h`, 197/388): a junction / symbolic link / mount point is skipped, a placeholder is a
  folder. By reading (the probe cannot make a placeholder); a person check added.
- SHOULD-2 (fixed): a row that expects success now FAILs on any error box of the plug-in (the negative
  control had passed UP-OVR-YES with an error box shown).
- SHOULD-3 (fixed): rows MOVE-DOWN-FAIL and MOVE-UP-FAIL prove FR-006 (a failed move keeps its source and
  leaves nothing at the target).
- NOTEs done: the aside name keeps the file's extension (`~tcold-1a2b3c4d.jpg`; Android's media store ties
  the type to the extension), saltests extended; a device or storage item is refused before the core's
  question / dialog (mode 1); the stale `_WIN32_WINNT` comment and declaration removed from
  `salwpdrules.h`; the spec's depth edge case states what the code does. NOTEs left: system error texts in
  the Windows language (as everywhere in the program), a hidden / system file on the disk overwritten
  after the ordinary question only (the overwrite question is the program's standard one), the real-phone
  behaviours (delete of an emptied folder, sizes over 4 GB, identity across a rename) -> the person check.
- After the fixes: `result_after3.txt` **45 PASS, 0 FAIL**; saltests 287,792 checks, 0 failed.

### Review 2 (independent agent, refute-first)

No MUST; review-1 fixes confirmed (probe 45/45 re-run, Release build carries no simulated device).
- SHOULD-1 ("MUST if confirmed", fixed): Windows also lists USB mass-storage volumes as WPD devices; a
  Move from `pd:` onto the same file seen through its drive letter would replace the file with itself and
  then delete the source by its object id - possibly the only copy. Now a move from a device whose
  `WPD_DEVICE_PROTOCOL` starts with "MSC" (or cannot be read) never replaces an existing disk file: the
  item is refused with `IDS_ERRMOVEMSC`, both files stay (`CWpdObjects::IsMassStorage`). Row
  MOVE-MSC-EXISTS (protocol MSC via `TC_WPD_FAKE_PROTOCOL`) and the control MOVE-OVR (MTP: replaced,
  source removed).
- SHOULD-2 (fixed): the incomplete-transfer checks were unproven. New simulated-device seams `~shortread`
  (S_OK with no data after the first chunk) and `~badsize` (size one byte too big); rows DOWN-SHORTREAD,
  MOVE-DOWN-BADSIZE, UP-OVR-BADSIZE, MOVE-UP-BADSIZE.
- NOTE-2 (fixed): a replacement on the device whose committed size is wrong is now rolled back (the new
  object deleted - its source is still on the disk - and the old file renamed back); row UP-OVR-BADSIZE.
  The reports that name a kept file (aside name, temporary file) are shown even after Cancel / Skip all
  (`CWpdOp::ErrorAlways`).
- NOTE-1 (fixed): Create Directory outside a storage is refused before its dialog.
- NOTE-3 (fixed in the spec): the depth limit counts the selected folder (it and 127 below it).
- NOTE-4 (left): a typed `pd:` target and a drop onto the device panel are not probed (the parser is in
  saltests); added to the person checks.
- Translations: 1 new string (`IDS_ERRMOVEMSC`), 1 gap per language, 1,280 DeepL characters, 4 pins
  (French "appareil", Czech / Slovak wording, Hungarian verb form); `slt --verify` byte-exact.
- After the fixes: `result_after4.txt` **57 PASS, 0 FAIL**; saltests 287,792 / 0; `build.cmd full` SUCCEEDED;
  encoding guard TOTAL 0.

### Review 3 (independent agent, refute-first)

No MUST; review-2 fixes confirmed for files (probe 57/57 re-run). Its negative control put the disk panel on
the very folder the simulated MSC device presents (a USB stick through both faces): 10 PASS / 3 FAIL.
- SHOULD-1 (fixed): a Move of an EMPTY folder onto itself deleted it (device -> disk: `DeleteOne` of the
  folder; disk -> device: `RemoveDirectoryW` after the "merge"). Now a move from or to a mass-storage
  device never removes a source folder whose target folder already existed (`IDS_ERRMOVEMSC`).
- SHOULD-2 (fixed): the upload direction was safe only by a sharing violation, and the device-side
  replacement assumed that object ids survive a rename (unknown for the mass-storage driver). Now an
  existing file on a mass-storage device is never replaced (refused), and on any device the old file is
  deleted - or a wrong replacement taken back - only when the new object has an id of its own and the old
  one still answers to the aside name; otherwise both stay and the user is told (`ErrorAlways`).
- SHOULD-3 (fixed): a folder copied into itself nested 128 levels deep - the target folder was made
  before the source was listed. Both directions now list the source first.
- `IDS_ERRMOVEMSC` reworded for files, folders and replacements (a changed English text: the four pinned
  languages re-pinned, German / Dutch / Romanian / Spanish set to `english_fallback` and retranslated,
  816 DeepL characters, `slt --verify` byte-exact).
- The reviewer's six alias rows are in the probe (ALIAS-*). `result_after5.txt`: **69 PASS, 0 FAIL**;
  saltests 287,792 / 0; `build.cmd full` SUCCEEDED; encoding guard TOTAL 0.

### Review 4 (independent agent, refute-first)

No MUST; review-3 fixes confirmed by a negative control (both folder guards switched off -> the two
ALIAS-*-EMPTYDIR rows FAIL). Probe 69/69 re-run.
- SHOULD-1 (fixed): a folder copied or moved into one of its own SUBFOLDERS through a USB stick's two faces
  still nested to the depth limit (65 copies of a file, 130 levels) - each subfolder was listed only when
  the recursion reached it, after the operation had written into it. Now every selected tree is listed
  whole before anything is written, in both directions (`CDevNode` / `SnapDevTree`, `CLocNode` /
  `SnapLocalTree`).
- SHOULD-2 (fixed): a device folder was removed (after a move, and by Delete) trusting the driver to refuse
  a folder that is not empty. Now it is listed again right before `DeleteOne` and removed only when empty
  (`DeleteEmptyDeviceFolder`; a camera writing into it meanwhile, or a moved item that landed inside it,
  keeps it).
- NOTE-1 (fixed): a file this operation has just written is never replaced by it (two device names that
  differ only in case land on one disk file; after "All" a move would have removed both sources) -
  `CWpdOp::WasWritten`, refused with `IDS_ERREXISTS`.
- NOTE-2 (left): a drop onto an archive path is classified as a Windows path; the result is a plain
  "cannot be created" error, nothing changes.
- The reviewer's six REV4-* rows are in the probe (the two MOVE-INTO-SUB rows' own threshold corrected: the
  moved file lands once at `X\Y\X\f.txt`, which their depth function counts as level 4, as the copy rows
  show). `result_after7.txt`: **81 PASS, 0 FAIL**; saltests 287,792 / 0; encoding guard TOTAL 0.

### Review 5 (independent agent, refute-first, focused on the review-4 refactor)

No MUST; the refactor itself confirmed (depth, list failures, cancel, links / placeholders, MSC guards, error
reports unchanged; negative control: HEAD~1 makes REV4-DOWN-COPY-INTO-SUB FAIL with 65 copies 130 levels deep).
- SHOULD-1 (fixed): a Move to the device replaced a file the same move had just put there (two local names
  that differ only in case, in a case-sensitive folder; "bbb" lost after Yes or All). Now the objects this
  operation created are remembered (`CWpdOp::CreatedIds`) and never replaced by it (`IDS_ERREXISTS`).
- SHOULD-2 (fixed): the guard of review 4 compared path strings, so an 8.3 short name (`ABCDEF~1.TXT` on the
  device = the short name the disk gave `abcdef xyz.txt` just written) reached the written file; after All
  "LONG" was lost. Now the written files are remembered by the file system's identity
  (`SalGetFileIdentityW`, `salsamefile.h`, rule 103) and by path (no usable id), in hashed sets - which also
  removes the quadratic scan of NOTE-2; an existing target whose identity cannot be read counts as written
  (not replaced).
- NOTEs left: the link check now happens at listing time (a folder swapped for a junction during a long
  transfer would be followed - a deliberate concurrent change); no copying starts until all selected trees
  are listed; memory about 250 bytes per object. `DeleteEmptyDeviceFolder` failing closed on a device that
  errors on an empty folder's listing is added to the real-phone check.
- The reviewer's four reproduction rows (REV5-UP-CASE, REV5-UP-CASE-YES, REV5-DOWN-83B, REV5-DOWN-83C) are in
  the probe; they FAILed (contents lost) on the review-4 build by the reviewer's measurement and pass now -
  they are the negative control of these fixes. `result_after8.txt`: **89 PASS, 0 FAIL**; saltests
  287,792 / 0; encoding guard TOTAL 0.
- No review found a MUST in five rounds; the fixes of round 5 are proven by the reviewer's own rows, so no
  sixth round was run.
