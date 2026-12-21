# Closing report - 522-plugin-encoding-strict
Backlog item: plugin-encoding-scan-strict-in-build - Plug-in encoding defects fixed and the strict plug-in scan in the build
Outcome: closed

## What changed

- `src/plugins/shared/splnameread.h` (new): `SplStoredNameIsU8` - stored name bytes that are ASCII, UTF-8
  or WTF-8 are kept byte for byte. Used by TAR `ConvertNameToU8` and UnISO `EnsureU8Name` (Joliet, ISO
  9660 / UDF 8-bit, XDVDFS) instead of the strict UTF-8 probe that re-read a WTF-8 name in the code page.
- UnISO HFS+ (`hfs.cpp`): file and volume names converted with `SplWToU8` (an unpaired surrogate kept,
  was U+FFFD). The volume name is read whole (`HFS_ROOT_NAME_U8`) and becomes the `\HFS (<name>)` label
  when the folder part fits the listing's limit (`hfslabel.h`); otherwise the volume is the folder
  `\HFS\<name>` as before 522 - never cut, never dropped.
- Renamer preview (`preview.cpp`): `SplU8ToW` (a lone-surrogate name was mojibake).
- DB Viewer *Columns* (`dialogs.cpp`, new `fieldlen.h` `DbvSizeTextToW`): the length text is recomposed -
  the number as UTF-8, the words in the code page - and handed to the list as UTF-16 (`1Â 024` before).
  No new string, no plug-in interface change.
- Git Client askpass: the lenient conversion is a marked false positive (prompt display only).
- `tools/check_encoding.py`: `--plugins --strict` fails on a finding in a source a shipped plug-in
  compiles (the shipped set from `check_cp_calls.guarded_projects`, compared without case; a missing
  project or unreadable item fails closed); off plug-ins stay `[report only]`; `--self-test-plugins`.
  `tools/check_cp_calls.py` reads `plugins.cfg` in any case, as the build does.
- `build.cmd`: runs the strict plug-in scan after the core encoding guard; output only on failure.
- saltests: `src/saltests/enc522_tests.inc` (`TestEncoding522`).

## Measurements (before / after, commands)

- `python tools/check_encoding.py --plugins --strict`: main's tree (new script) `SHIPPED: 8`, exit 1 ->
  branch `SHIPPED: 0`, `TOTAL: 10` (off plug-ins only), exit 0, about 4.3 s.
- Probe `specs/522-plugin-encoding-strict/probe/enc522_probe.ps1` (hidden desktop): before PASS 9 /
  FAIL 5 (`result_before.txt`) -> after PASS 14 / FAIL 0 (`result_after.txt`), registry restored and
  identical.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- `--self-test-plugins` PASS (4 / 4); `check_cp_calls --self-test` 79 checks, 0 failed; `check_cp_calls` OK.
- `.\build.cmd` -> BUILD SUCCEEDED (the new gate passes); a planted sink line in a shipped plug-in ->
  build exit 1 "Plug-in encoding guard FAILED"; in an off plug-in -> report only.
- `saltests: 662259 checks, 0 failed`; mutation of the stored-name rule -> 3 failed (reverted).
- Probe PASS 14, FAIL 0, NOT DRIVEN 0. Not driven: an HFS+ volume name too long for the label (cannot be
  made by the fixture's byte patch; the rule is in saltests, the refused path is the pre-522 one).

## Reviews (findings and what was done)

- Second opinion (codex, read-only): 3 findings - case-sensitive shipped set, `plugins.cfg` case, HFS+
  label length; all fixed (the third reworked after round 2).
- Round 1: MUST shipped files missed by a case difference (fixed); SHOULD a missing project did not fail
  closed (fixed); SHOULD no real HFS+ label test (fixed); NOTE uninitialised `rootName` (fixed).
- Round 2: no MUST; SHOULD the round-1 HFS+ budget rested on a wrong premise (fixed: label when it fits,
  else the volume as a folder as before); SHOULD the probe guarded the shared registry key only at the
  start (fixed: before every row and before the restore).
- Round 3: no MUST, no SHOULD; four NOTEs of severity 1-3 recorded in `fix-log.md` (run closes).

## Owed to a person (the lines added to the release checklist)

- No GUI check owed (every row was driven).
- The CHANGELOG has no `## [Unreleased]` section: add this entry under the next release's section:

  - **Names with an unpaired surrogate in ISO and TAR images, Renamer's preview and DB Viewer's field
    length showed or stored the wrong text** (feature 522). UnISO now keeps such a name exactly in HFS+
    (it became U+FFFD) and in Joliet / ISO 9660 / UDF / XDVDFS names and TAR entries (they were re-read
    in the code page and garbled); Renamer's preview shows the name as it is; DB Viewer's *Columns*
    dialog shows a length of 1000 or more with the real thousands separator (it showed `1Â 024` in
    locales whose separator is a no-break space). A long HFS+ volume name is no longer refused: it
    becomes the part's label when it fits, otherwise the volume is a folder as before. The build now
    fails when a shipped plug-in passes a name to a code-page sink or reads it with a lossy conversion
    (`check_encoding.py --plugins --strict`); plug-ins that are off stay a report.

- Backlog item `tar-wtf8-names-read-in-code-page` is fixed by this feature (its site,
  `ConvertNameToU8`, now keeps WTF-8 names; probe row U-TAR); the run did not change its status - close it.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- None outside the review findings above.

## New Inbox items (slug - title)

- None.
