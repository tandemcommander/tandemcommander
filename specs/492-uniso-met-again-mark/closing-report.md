# Closing report - 492-uniso-met-again-mark
Backlog item: iso-plug-in-an-iso-9660-folder-met-again-is-listed-empty-and - ISO plug-in: an ISO 9660 folder met again is listed empty and the image deleted
Outcome: closed

## What changed

- `src/common/salisowalk.h`: `SalIsoMetAgainMarks(bool quietWalk)` - a folder a walk met before (the
  same block and length, 401's key) marks the listing incomplete only in a walk that is not quiet.
- `src/plugins/uniso/iso9660.cpp` `CISO9660::ListDirectoryRe`: a folder met again (a hard-linked folder,
  a loop) is still listed empty and not descended, and now the listing walk marks the listing incomplete
  (`Image->ListingLeftOut.SetIncomplete()`), as the UDF and Xbox walks do since feature 400 - a whole
  Unpack fails and "Delete archive after unpacking" keeps the image; the quiet fit walk and the Rock
  Ridge count walks (`FitCheck`) never mark. No window, no new text.
- `src/saltests/saltests.cpp`: `TestIsoWalk492` (19 checks) - the rule and a model of the listing walk
  with 328's count walks sharing its visited set.
- Probe `specs/492-uniso-met-again-mark/probe/iso492_probe.ps1` (401's five rows, IS-LOOP / IS-HLINK now
  expecting the image kept, + JO-HLINK on a Joliet image by `probe/img492.py`); a note in 401's probe
  that those two rows fail there by design since 492.

## Measurements (before / after, commands)

- Before (7da5092f, 401's probe `-Only IS-HLINK,IS-LOOP`): both images deleted after a whole Unpack with
  "Delete archive after unpacking", B / A/L/L never extracted.
- `iso492_probe.ps1` on the hidden desktop (`tools\run_on_hidden_desktop.ps1`): before 8 / 2
  (`probe/result_before.txt`; JO-HLINK on main's `iso9660.cpp`: FAIL, `probe/result_before_jo.txt`) ->
  after 12 / 0 (`probe/result_final.txt`).
- Negative control: only the quiet walks mark (`FitCheck == FALSE`) -> 11 / 1, JO-HLINK image deleted
  (`probe/result_negctl_inverted.txt`).

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- `.\build.cmd` -> BUILD SUCCEEDED.
- saltests 659,354 (main) -> 659,373 checks, 0 failed; mutants of the rule: always marks 3 failed,
  never marks 7 failed.
- Regression probes on the feature's build: 328 20 / 0, 400 48 / 0, 368 24 / 0 / 1 NOT DRIVEN (G-BIG:
  the 4 GiB seed made only in WSL is absent - a multi-extent file row), 403 16 / 0, 326 28 / 0, 327 77 / 0.
- No UI text, dialog or menu changed - no `.slt` refresh.

## Reviews (findings and what was done)

- Review 1: no MUST. SHOULD - 401's probe fails IS-LOOP / IS-HLINK by design: note in 401's probe, the
  history entry names the replacement probe. NOTE - no test showed a count walk staying quiet, two wrong
  test comments: comments fixed, a case added (removed again after review 2). NOTE - silent failure of
  the whole unpack (FR-003, as UDF / Xbox): recorded. NOTE - Rock Ridge decide mode + hard link not
  driven: recorded.
- Review 2: no MUST. SHOULD - the probe could not tell the listing walk from the quiet walks (a product
  mutant marking only in quiet walks passed 10 / 0): Joliet row JO-HLINK added, the mutant now fails it.
  SHOULD - review 1's added case was unreachable in the plug-in: removed, comment says why the quiet rule
  is pinned by the rule's own checks. NOTE - clang-format of the test lines: fixed. NOTE - history entry
  owed at closing: written.

## Owed to a person (the lines added to the release checklist)

- No check owed: every row was driven on the hidden desktop.
- `CHANGELOG.md` has no unreleased section (versions are the maintainer's): add this entry under the
  next release's heading:

  ```text
  - **A whole Unpack of a crafted or damaged disc image with "Delete archive after unpacking" deleted
    the image although one of its folders was never extracted** (feature 492). When two folders of an
    ISO 9660 image name one directory, or a folder names its own parent folder, the ISO plug-in shows the
    second one empty; the unpack now fails and the image is kept, as for UDF and Xbox images since
    feature 400. The unpack still says nothing about why the image was kept.
  ```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- 401's probe expected the image deleted for two rows the item changes on purpose - a note in its
  header names `iso492_probe.ps1` (review 1 SHOULD, severity 2).
- The plain-image probe could not tell which walk marks - the Joliet row JO-HLINK (review 2 SHOULD,
  severity 3), proven by the inverted product mutant (11 / 1).

## New Inbox items (slug - title)

- none
