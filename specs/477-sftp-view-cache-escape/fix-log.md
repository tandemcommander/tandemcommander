# Fix log - 477 SFTP view never writes outside the disk cache

Backlog item `sftp-viewing-a-file-named-with-dotdot-writes-outside-cache` (severity 8, source
analysis:2026_12_13, TC-SEC-007). No maintainer decisions.

## Measurement before (HEAD0 2f09921a)

- `.\build.cmd` → BUILD SUCCEEDED (Debug x64 at HEAD).
- New probe `probe/sftp477_probe.ps1` + server `probe/dotsftp.py` (paramiko, a virtual read-only
  file system; names with `\` and `..` are single SFTP names, as on a POSIX server). The cache
  folder is `%TEMP%\SALnnnn.tmp\`, so `x\..\..\tc477\escaped.txt` is `%TEMP%\tc477\escaped.txt`,
  the probe's fixture.

  ```text
  powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\477-sftp-view-cache-escape\probe\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\477-sftp-view-cache-escape\probe\sftp477_probe.ps1 -Label before -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
  ```

  `result_before.txt`: CTL PASS (viewer of `SAL49.tmp\ok.txt`); **ESC FAIL** - F3 wrote
  `%TEMP%\tc477\escaped.txt` with the server's content, the viewer title was
  `...\Temp\tc477\escaped.txt - Viewer`; **VICTIM FAIL** - an existing `%TEMP%\tc477\victim.txt`
  (`VICTIM-ORIGINAL`) was overwritten with `OVERWRITTEN-BY-SERVER` and, when the program closed
  and the cache released the entry, **deleted**; **DEEP FAIL** - `a\b\..\..\..\tc477\deep.txt` the
  same. (The scratch run's first attempt was run from a temporary folder; its result was replaced
  by this run.)
- Reachability: SFTP is on by default (`plugins.cfg`), F3 on a listed file; a name starting with `.`
  is a hidden file to the plug-in and the default panel hides it - the server starts the name with
  a letter (the first scratch run with `..\tc477\...` names showed no F3 at all for that reason).

## Design

- SFTP `ViewFile` (`src/plugins/sftp/fs.cpp`): the name in the cache is `SanitizeLocalName`
  (the download rule, made non-static, declared in `operats.h`) of the remote name, into 512 bytes
  as the downloads (`CDownloadLevel::Safe`); a name that does not fit → the existing "too long path"
  box. The remote path, the cache key and the messages keep `file.Name`.
- Core: `SalCacheTmpNameIsOneComponentU8` (`src/common/salcachename.h`): NULL / "" / `\` / `/` /
  `:` / only dots and spaces → FALSE. `CDiskCache::GetName` refuses after the lookup of a known key,
  before `ContainTmpName` (which already searched the disk for the joined path);
  `CCacheDirData::GetName` refuses again before the join. New code `DCGNE_INVALIDNAME` (6),
  `exists = TRUE` (a fatal error, as the other refusals).
- No UI string: `AllocFileNameInCache` shows its existing `IDS_VIEWFILEFAILED` box.

## Callers of `DiskCache.GetName` (T008, enumerated by Grep)

| Caller | tmpName | Effect of the refusal |
|---|---|---|
| `zip.cpp` `AllocFileNameInCache` (plug-in F3: SFTP, FTP, Undelete, Registry Editor, ...) | the plug-in's | box "Unable to put file to temporary directory." (`DCGNE_TOOLONGNAME` line only for that code); NULL → the plug-in returns |
| `zip.cpp` `ViewFileInPluginViewer` | checked there for `\ / : < > | "` and controls, not for `.` / `..` | now also those: fatal (`error = 3`, the plug-in's file deleted as for every fatal error) |
| `zip.cpp` `MoveFileToCache` | checked there likewise | returns FALSE (fatal) |
| `zip.cpp` `GetFileFromCache` | NULL (lookup only) | unaffected (the test is after the `tmpName == NULL` return) |
| `fileswn5.cpp` core F3 of an archive member | `SalMakeValidFileNameComponent` when not valid | never refused (a valid component has no separator / `:` and does not end with a dot or space) |
| `fileswn6.cpp` core F4 of an archive member | `f->Name` raw | an invalid name is refused earlier with `IDS_UNABLETOEDITINVFILES` (`SalIsValidFileNameComponent`, which rejects `:` and a trailing dot / space) - never reaches the cache refusal |
| `mainwnd4.cpp` User Menu | `usermenu.bat` | unaffected |

Undelete (`undelete/fs2.cpp`) passes the name read from the volume as the name in the cache; a
crafted volume with `\`, `/` or `:` in a file name is now refused by the core with the box. **Not
covered** (review 1, S1): Undelete appends `':' + stream->DSName` (an NTFS stream name read from
the MFT unchanged) to the path *after* `AllocFileNameInCache` (`fs2.cpp:929-938`), so a crafted
stream name `\..\..\x` still leaves the cache folder (and a restore's target folder) - the core
sees only the base name. Severity 6, its own code and test: Inbox item
`undelete-a-crafted-ntfs-stream-name-writes-outside-the-cache` (`review:477`).

## Measurement after

- `.\build.cmd` → BUILD SUCCEEDED; `saltests.exe` → `saltests: 658157 checks, 0 failed` (34 new
  checks in `TestCacheTmpName477`); `python tools/check_encoding.py --strict` → `TOTAL: 0
  finding(s)`.
- Probe `result_after.txt`: CTL, ESC, VICTIM, DEEP all `ROW PASS`, every `END PASS`; the viewer
  shows `SAL739.tmp\x_.._.._tc477_escaped.txt`, `SAL617.tmp\v_.._.._tc477_victim.txt`,
  `SAL4B6.tmp\a_b_.._.._.._tc477_deep.txt`; victim.txt keeps `VICTIM-ORIGINAL` at the view and
  after the close; registry restored, identical.

## Negative controls

- **Core alone** (fs.cpp temporarily passing `file.Name` again, built, then restored from a copy):
  `probe/result_negative_core.txt` - ESC and VICTIM PASS with the box `Unable to put file to
  temporary directory.`; nothing in tc477; victim.txt unchanged. The core refusal holds on its own.
- **Rule off** (`SalCacheTmpNameIsOneComponentU8` temporarily `return TRUE`, built, restored):
  `saltests: 658157 checks, 20 failed` - exactly the 20 refusal checks. Restored, rebuilt:
  0 failed.
- The whole fix off = `result_before.txt` (ESC, VICTIM, DEEP FAIL).

## Notes

- `Debug note: monitored handles` in an END row appears whenever a viewer was opened (CTL had it
  before the fix too); a Debug-build note of the viewer, not of this change.
- A cleaned name can collide with an existing cached copy of another remote name (`a\b` and
  `a_b`): the keys differ, and the cache's existing `ContainTmpName` picks another `SAL*.tmp`
  folder for a clashing copy name - unchanged behaviour.

## Review

- Review 1 (independent agent, refute-first): no MUST.
  - S1 Undelete stream names leave the cache (the fix-log claimed Undelete covered) - the claim is
    corrected above; severity 6 → Inbox item `undelete-a-crafted-ntfs-stream-name-writes-outside-the-cache`.
  - S2 the probe's ESC / VICTIM / DEEP rows passed with only a refusal box (as in
    `result_negative_core.txt`) - fixed: they now also require the viewer of the cleaned copy
    inside the cache (`SALnnnn.tmp\x_.._.._tc477_escaped.txt`, ...). Re-run `after-review1`:
    `result_after.txt` PASS 8, FAIL 0, registry restored identical. (`result_negative_core.txt`
    was judged by the earlier rows; with the new rows its ESC / VICTIM would FAIL the viewer
    condition, which is right: there the SFTP layer was off and the core refused.)
  - N1-N5 notes: generic box for a refused name (as specified), device names accepted by the core
    rule (deliberate), no BOM in the SFTP sources (as on main), changelog / history entries owed
    at closing, BACKLOG.md renumbering by the tool. Nothing to change.

## Findings fixed on the way

- none.

## Translations

- No UI string, menu or dialog changed - no `.slt` refresh.
