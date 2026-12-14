# Closing report - 479-uncab-dotdot-name
Backlog item: uncab-a-member-named-with-dotdot-is-extracted-outside-target - UnCAB: a member named with .. is extracted outside the target folder
Outcome: closed

## What changed

- `src/plugins/uncab/uncab.cpp`: every member name decoded in `Notify` (`fdintCOPY_FILE`,
  `fdintPARTIAL_FILE`) is made safe by `SalArcCleanItemPath` (feature 087) in `CabMemberNameToU8`; the
  listing, `DoThisFile` and `UnpackFile` (the join to the target) use only that name. The next-cabinet /
  next-disk names of every cabinet header are checked at every `fdintCABINET_INFO` and at
  `fdintNEXT_CABINET` (`CabNextNamesSafe` -> `CabNextNamesAccepted`); a path in them refuses the cabinet with
  the new message `IDS_UNSAFENEXTCAB` ("The cabinet names its next volume or disk with a path instead of a
  plain name. The cabinet was refused."). Buffers holding a listed name take `U8_MAX_CAB_ITEM`.
- `src/plugins/uncab/cabname.h`: `CabNextNameIsPlain`, `CabNextNameAccepted`, `CabNextNamesAccepted`
  (contract `contracts/name-rules.md` C1-C3). `uncab.h`: `U8_MAX_CAB_ITEM`. `uncab.rh2` / `lang/lang.rc2`:
  string 1044.
- `src/saltests/saltests.cpp`: `TestCabNames479`.
- Translations: module `uncab`, 8 languages, the new string pinned in the module's terms
  (`translations/ui-overrides.json`, `_feature_479`).

## Measurements (before / after, commands)

Probe `probe/cab479_probe.ps1` via `tools\run_on_hidden_desktop.ps1` (fixture `probe/mkcab479.py`, makecab
sets): before (HEAD 1f4c7f56) 9 FAIL / 15 PASS - `..\..\esc.txt` and `sub\..\..\up.txt` written outside the
target by Alt+F9 and by F5, `a.txt:s` wrote a stream, `CON` / `t.txt.` created, `C:\drv.txt` an error box,
`..\evil.cab` / disk `..\D2` accepted (the former failing with a confusing box); after: 28 PASS / 0 FAIL
(`probe/result_after.txt`). Details: `fix-log.md`.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- `.\build.cmd full` -> BUILD SUCCEEDED.
- saltests -> 658,275 checks, 0 failed; negative control (rule off) 21 failed.
- Probe 28 / 0; negative control = the same probe on the old build (9 FAIL), and review 2's own build of the
  old plug-in (14 FAIL of its 19 rows). Regression probe 381: 18 / 0.
- Translations: 800 DeepL characters, 8 pins, `slt --verify` byte-exact.

## Reviews (findings and what was done)

- Review 1: MUST - a valid makecab set with an empty disk label was refused -> fixed (`CabNextNamesAccepted`,
  saltests, probe rows MKNODISK-UNP / -OPEN). SHOULD - a disk label with `:` refuses a valid set -> kept as
  the item's *Expected* asks, decision item for the maintainer; the message now names the disk.
- Review 2: no MUST; SHOULD (spec FR-004 / contract C3 outdated) fixed; NOTE-5 (pre-existing, severity 2)
  to the Inbox; other NOTEs recorded.

## Owed to a person (the lines added to the release checklist)

- None for the release checklist (every row was driven on the hidden desktop).
- The CHANGELOG has no `## [Unreleased]` section (the tree is prepared for 0.6.0); the entry to add under
  the next version's heading:

  ```text
  - **Unpacking a .cab file could write files outside the chosen folder** (feature 479).
    - **Before:** the UnCAB plug-in used the names stored in a cabinet as they were; a file named `..\..\Startup\run.bat` was written two folders above the target, without a question (Unpack and Copy alike). Names with `:` were written into a hidden NTFS stream of another file, and names ending in a dot or named `CON` created files other programs cannot open. A cabinet could name its next volume by a path.
    - **Now:** every name inside a cabinet is made a safe Windows name inside the target (`..` parts are dropped, `a:b` becomes `a_b`, `t.txt.` becomes `t.txt_`, `CON` becomes `_CON`). A cabinet naming its next volume or disk with a path is refused with a message. Limits: two names that become the same meet the usual overwrite question; a multi-volume set whose disk label contains a colon is refused too (a question for the maintainer).
  ```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The plug-in's `Error()` appended the system text of a stale last error to its message (seen as "Unable to
  create or open file.<system text>"): the new refusal clears it first (`SetLastError`). The existing
  messages keep their behaviour.

## New Inbox items (slug - title)

- `uncab-should-the-next-disk-label-of-a-cabinet-header-be` - UnCAB: should the next-disk label of a cabinet header be checked at all (decision)
- `uncab-a-code-page-next-cabinet-name-makes-the-whole-cabinet` - UnCAB: a code-page next-cabinet name makes the whole cabinet path decoded in the code page
