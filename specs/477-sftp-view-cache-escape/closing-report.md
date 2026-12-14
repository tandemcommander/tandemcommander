# Closing report - 477-sftp-view-cache-escape
Backlog item: sftp-viewing-a-file-named-with-dotdot-writes-outside-cache - SFTP: viewing a file whose name climbs with .. writes outside the disk cache
Outcome: closed

## What changed

- `src/plugins/sftp/fs.cpp` `ViewFile`: the copy's name in the disk cache is `SanitizeLocalName`
  of the remote name (512 bytes as the downloads; a name that does not fit → the existing "too long
  path" box, never cut). The remote path, the cache key and the messages keep the real name.
- `src/plugins/sftp/operats.cpp` / `operats.h`: `SanitizeLocalName` no longer `static`, declared.
- `src/common/salcachename.h`: pure rule `SalCacheTmpNameIsOneComponentU8` (NULL, empty, `\`, `/`,
  `:`, only dots and spaces → not one name).
- `src/cache.h` / `src/cache.cpp`: `DCGNE_INVALIDNAME`; `CDiskCache::GetName` refuses such a name
  for a new entry before `ContainTmpName` touches the disk; `CCacheDirData::GetName` refuses again
  before the join. Every caller already treats the answer as a fatal error.
- `src/saltests/saltests.cpp`: `TestCacheTmpName477` (34 checks).
- No UI string, dialog, translation, plug-in interface, `PRIVACY.md` or installer change.

## Measurements (before / after, commands)

- Probe `specs/477-sftp-view-cache-escape/probe/sftp477_probe.ps1` with the paramiko server
  `dotsftp.py`, on the hidden desktop (`tools\run_on_hidden_desktop.ps1`, command in `quickstart.md`).
- Before (HEAD0 2f09921a, `result_before.txt`): CTL PASS; ESC FAIL (the server's content written to
  `%TEMP%\tc477\escaped.txt`); VICTIM FAIL (an existing file overwritten, then deleted when the
  program closed); DEEP FAIL.
- After (`result_after.txt`, run `after-review1`): PASS 8, FAIL 0 - the viewer shows the cleaned copy
  inside the cache (`SAL….tmp\x_.._.._tc477_escaped.txt`), the victim file keeps its content after
  the view and after the close.
- Negative controls: SFTP cleaning removed → the core alone refuses with "Unable to put file to
  temporary directory." and nothing is written (`result_negative_core.txt`); the rule switched off →
  saltests 20 failed (exactly the refusal checks).

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`.
- `.\build.cmd` → `BUILD SUCCEEDED` (Debug x64).
- `saltests.exe` → `saltests: 658157 checks, 0 failed`.
- Probe 477: 8 / 0; registry restored identical.

## Reviews (findings and what was done)

- Review 1 (independent agent, refute-first): no MUST. S1 - Undelete appends an NTFS stream name
  after the cache's name, which the core cannot see (the fix-log had claimed Undelete covered):
  claim corrected; severity 6 → Inbox. S2 - the probe passed on a refusal box alone: rows now also
  require the viewer of the cleaned copy in the cache; re-run 8 / 0. N1-N5: nothing to change.

## Owed to a person (the lines added to the release checklist)

- No check of the release checklist: the probe drove every row on the build.
- `CHANGELOG.md` has no `## [Unreleased]` section: add this entry under the next release's heading:

  ```text
  - **Viewing a file on a hostile SFTP server could write a file anywhere on your computer** (feature 477).
    - **Before:** a server could list a file whose name holds backslashes and `..` (for example `x\..\..\Startup\run.bat` - a legal name on a Linux server). Pressing F3 on it wrote the server's content where that name pointed outside the program's temporary folder - for example into the Startup folder - overwriting a file already there, and that file was deleted later when the program cleaned its temporary files.
    - **Now:** the viewed copy always stays in the program's temporary folder under a cleaned name (`x_.._.._Startup_run.bat`), as downloads already did. In addition the temporary-file store refuses any name with a path from any plug-in ("Unable to put file to temporary directory."). Limit: Undelete's restore of a named NTFS stream from a crafted disk is a separate open item.
  ```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Review 1 S2 (the probe's rows did not require the viewer) - fixed in the probe.

## New Inbox items (slug - title)

- undelete-a-crafted-ntfs-stream-name-writes-outside-the-cache - Undelete: a crafted NTFS stream name writes outside the cache or the restore target
