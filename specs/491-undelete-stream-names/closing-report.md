# Closing report - 491-undelete-stream-names
Backlog item: undelete-a-crafted-ntfs-stream-name-writes-outside-the-cache - Undelete: a crafted NTFS stream name writes outside the cache or the restore target
Outcome: closed

## What changed

- `src/common/salundeletedisk.h`: `SalUndeleteStreamNameUsableU8` - a named NTFS stream's name is usable
  unless it is NULL, empty or holds `\`, `/` or `:`.
- `src/plugins/undelete/fs2.cpp` `CopyFile` (F3 into the disk cache, Copy / Move restore, also inside
  folders): every named stream is decided before anything of the file is written; an unusable one gets the
  core's Skip / Skip all / Cancel box (`SkipBadStreamName`, flag `SkipAllBadStreamNames` per operation).
  Skip keeps the file's own data and its other streams; Cancel writes nothing of the file; a record left
  with no stream writes nothing (F3: no viewer).
- `library/stream.h`: the encrypted-file (EFS raw) route leaves the same names out; the _DEBUG test
  command skips them.
- New string `IDS_BADSTREAMNAME` (106): "The name of this stream is not valid on Windows, so the stream
  cannot be recovered." - translated into the 8 enabled languages, 5 pinned to the module's established
  word for "stream".
- On the way: the module's two Skip / Skip all / Cancel boxes now get UTF-8 text (`LoadStrU8`).

## Measurements (before / after, commands)

`powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\491-undelete-stream-names\probe\result_<label>.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\491-undelete-stream-names\probe\undel491_probe.ps1 [-Expect before] -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"`

- Before (main 8ce80b3f, `result_before.txt`): PASS 19, FAIL 13 - a stream `\..\..\tc491_esc_bs.txt` was
  written to `%TEMP%\tc491_esc_bs.txt` on F3 and to `<target>\..\tc491_esc_bs.txt` on Copy (also with
  `/`); `:$DATA` raised a false overwrite question and lost `Zone.Identifier`.
- After (`result_after.txt`): PASS 54, FAIL 0, NOT DRIVEN 2 (EFS, raw volumes) - cases bs, fs, colon,
  dots, ok, skipall, cancel, only; nothing written outside the cache or the target; own data and
  well-named streams restored; `.. ` kept as a stream.
- Feature 489's probe on this build (`result_489_regression.txt`): PASS 130, FAIL 0, NOT DRIVEN 2.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd full` -> BUILD SUCCEEDED.
- saltests -> `saltests: 659354 checks, 0 failed` (`TestUndeleteStreamName491`); negative controls: the
  rule off -> 18 failed, feature 477's rule -> 7 failed.
- Translations: 1 gap per language, 664 DeepL characters, 0 validation failures, 5 pins,
  `slt --verify` byte-exact.
- Probes as above.

## Reviews (findings and what was done)

- Review 1: no MUST. S1 (a crafted deleted file / folder name restores outside the target) -> Inbox;
  S2 (dots-and-spaces names refused on a wrong premise) fixed; N1 (code-page box texts) fixed; N2 fixed;
  N3 accepted (translation layout drift); N4 pre-existing, unchanged.
- Review 2: no MUST, no SHOULD. N1 / N2 (stale record texts) corrected; N3 (severity 1, file progress
  bar after a skip) -> Inbox. Review rounds ended (only severity 1-3 left).

## Owed to a person (the lines added to the release checklist)

- No release-checklist lines: the NOT DRIVEN routes (an encrypted deleted file, a raw volume) need a
  crafted EFS record or admin rights and run through the same `CopyFile` decision; feature 489 left the
  same routes undriven for the same reason.
- Add the CHANGELOG entry below. `CHANGELOG.md` has no unreleased section, and versions are the
  maintainer's:

  > - **Undelete no longer writes a deleted file's stream outside the chosen folder** (feature 491) - a
  >   crafted disk image could name an NTFS stream of a deleted file `\..\..\x`, and viewing (F3) or
  >   restoring the file wrote that stream's data two folders above the temporary folder or the target
  >   folder. Now a stream whose name holds `\`, `/` or `:` is reported with Skip / Skip all / Cancel and
  >   never written; the file's own data and its other streams are restored. Limit: a crafted name of the
  >   deleted file itself is still to be fixed (backlog).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The module's Skip / Skip all / Cancel boxes (`IDS_PATHTOOLONG` and the new text) were loaded through
  the code page into a box that shows UTF-8 - now `LoadStrU8` (review 1 N1; severity 2).
- A stream named `:$DATA` raised a false overwrite question and lost the file's other streams - now the
  stream is refused (part of the item's rule; probe colon rows).

## New Inbox items (slug - title)

- undelete-a-crafted-deleted-file-or-folder-name-restores - Undelete: a crafted deleted file or folder name restores outside the target folder
- undelete-the-file-progress-stops-short-of-100-when-a-stream - Undelete: the file progress stops short of 100% when a stream is skipped
