# Feature Specification: Plug-in encoding defects fixed and the strict plug-in scan in the build

**Feature Branch**: `522-plugin-encoding-strict`
**Created**: 2026-12-21
**Status**: Draft
**Input**: Backlog item `plugin-encoding-scan-strict-in-build` - "Plug-in encoding defects fixed and the
strict plug-in scan in the build" (with the four items merged into it: `dbviewer-field-length-separator`,
`renamer-wtf8-names-shown-as-mojibake`, `uniso-hfs-names-lossy-surrogates`,
`uniso-joliet-file-names-wtf8-garbled`). From backlog item plugin-encoding-scan-strict-in-build.

## Background (measured at c8d37d8f4)

The program's names are WTF-8 since feature 066: valid Unicode is plain UTF-8, and an unpaired UTF-16
surrogate (legal in an NTFS name) is carried as its 3-byte form. The core's encoding guard
(`check_encoding.py --strict`) fails the build on a new display-encoding defect; the plug-ins have only
a report (`--plugins`, feature 239), which never fails and which the build does not run.

- `python tools/check_encoding.py --plugins` reports **18 findings** and exits 0.
- In plug-ins that are shipped (`plugins.cfg` on): DB Viewer `dialogs.cpp` (the *Columns* dialog's
  length column), Renamer `preview.cpp` (the preview list), UnISO `uniso.cpp` (the name probe used on
  Joliet file names), UnISO `hfs.cpp` twice (HFS+ volume name and entry names), TAR `tardll.cpp` (the
  name probe; its own open backlog item `tar-wtf8-names-read-in-code-page`), Git Client
  `askpass/tcgitaskpass.cpp` twice (a helper added after feature 379 gave every finding a verdict).
- In plug-ins that are off: Automation 4, CheckVer 2, Multimedia Viewer 1, UnMIME 3.
- The four merged defects are unchanged at HEAD (by reading; reproduced by the probes of this feature
  before the fix, see `fix-log.md`).

## Clarifications

### Maintainer decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the same limits are the maintainer's instruction for this batch, which the run keeps

### Session 2026-12-21

- Q: The TAR plug-in (shipped) has the same strict-probe defect as UnISO's Joliet path, recorded as
  its own open item `tar-wtf8-names-read-in-code-page` that is not merged into this one. The gate must
  pass at the tree's state. Fix it here, or mark the site as allowed? → A: Fix it here with the same
  rule as UnISO (a name that is valid WTF-8 is kept byte for byte). A marker is for a site that is not
  a defect; marking a known real defect "allowed" would make the gate lie. The TAR item stays open on
  the backlog (a run does not change another item); a line in its log names this feature.
  (autonomous run: item - *Expected* "passes at the tree's state", stop-rules rule 11, severity 4)
- Q: The Git Client's askpass helper converts texts with a lenient UTF-16 to UTF-8 conversion
  (`ToU8`). Defect or false positive? → A: False positive, marked with a reason: its texts are the
  prompt shown to the user, the pipe name and token the program generated itself (ASCII), the
  credential operation word (`get`/`store`/`erase`) and a process image name compared with `ssh.exe`;
  none is used to find or create a file. (autonomous run: conservative)
- Q: Which files does the strict plug-in scan fail on? → A: On a file that a project of a shipped
  plug-in compiles in the x64 configurations (the same project data the code-page call check of
  feature 521 reads: `plugins.cfg`, `salamand.sln`, each project's compiled items, wildcards
  expanded), including its helper projects; a file under `shared/` counts only when such a project
  compiles it. Findings in other plug-in files (off plug-ins, files no shipped project builds) are
  still printed, as a report, and never fail. (autonomous run: item *Approach*)
- Q: The DB Viewer length column uses the core's size text, whose unit word comes from the core in
  the code page and whose number carries the locale separator as UTF-8. Change the plug-in interface,
  add a plug-in string, or recompose? → A: Recompose in the plug-in: the number part is read as UTF-8
  and the rest as the code page, and the whole text is handed to the list as UTF-16. No new UI string,
  no interface change. (autonomous run: conservative - the plug-in interface is the maintainer's)
- Q: A long non-ASCII HFS+ volume name does not fit the 128-byte buffer of its label today (no label
  is shown). → A: The buffer holds the whole name (up to 255 UTF-16 units as WTF-8); the label is never
  cut. A label that would not fit the listing's path is refused as before (the part is shown as
  `HFS` without a label). (autonomous run: rule "a path or name is never cut") Made precise by the
  reviews of 522: before 522 a name that failed the old buffer left the root record an entry, so the
  part was `\HFS\<name>\...` (the name as a folder); a refused label now does the same (the root
  stays an entry, `hfslabel.h`) - the name is never cut and never dropped, and a label takes the same
  room as that folder (two bytes more).
- Q: Should every build print the off plug-ins' findings? → A: No. `build.cmd` shows the scan's output
  only when it fails, as it does for the core's guard; the whole report (off plug-ins included) stays
  available with `check_encoding.py --plugins`. (autonomous run: conservative - the build's output
  stays as it is)
- Q: Which source files does the strict plug-in mode read? → A: The same as the report: `.cpp` files
  under `src/plugins` without the vendored third-party folders; headers stay out (item
  `check-encoding-skips-header-files`, parked). (autonomous run: item *Evidence*)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A name with an unpaired surrogate inside an ISO or TAR image keeps its name (Priority: P1)

A user opens a disc image or a TAR archive holding a file whose name contains an unpaired surrogate
(as NTFS allows). The listing shows the name as the program shows such names on disk, and unpacking
creates the file under exactly that name - not a name with U+FFFD, not a name re-read in the code page
with every other accented letter garbled.

**Why this priority**: a different name on extraction is a wrong result of a file operation (two names
can even become one).

**Independent Test**: hidden-desktop probe: unpack fixture images (HFS+, Joliet) and a fixture TAR and
compare the names on disk byte for byte.

**Acceptance Scenarios**:

1. **Given** an HFS+ image holding `Lone<U+D800>.txt`, **When** it is unpacked, **Then** the file on
   NTFS is named with that lone surrogate.
2. **Given** a Joliet image holding the file `a<U+D800>č.txt`, **When** it is unpacked, **Then** the
   file has exactly that name.
3. **Given** a TAR whose entry name holds the bytes `ED A0 80` (WTF-8 of U+D800), **When** it is
   unpacked, **Then** the file is named with U+D800 and the other letters unchanged; a name in the
   code page (not UTF-8) is still converted from the code page.

### User Story 2 - Texts shown correctly in DB Viewer and Renamer (Priority: P2)

With a Czech locale (no-break space as thousands separator), DB Viewer's *Columns* dialog shows a
field length of 1024 as `1 024` followed by the unit word, without stray characters. The Batch
Renamer's preview shows a name with an unpaired surrogate as the panel shows it.

**Independent Test**: `saltests` checks of the text composition; a hidden-desktop probe of the Renamer
preview with a lone-surrogate fixture file.

**Acceptance Scenarios**:

1. **Given** a CSV column longer than 999, **When** the *Columns* dialog is open, **Then** the length
   text holds the locale separator as one character.
2. **Given** a selected file `Lone<U+D800>.txt`, **When** the Renamer preview lists it, **Then** the old
   and new names show the lone surrogate and the rest of the name unchanged (no mojibake).

### User Story 3 - The build refuses a new encoding defect in a shipped plug-in (Priority: P1)

A developer adds a line that hands a UTF-8 name to a code-page list view in a shipped plug-in.
`build.cmd` fails with the finding; at the tree's state it passes. A finding in an off plug-in is still
printed but does not fail.

**Independent Test**: run the scan in strict plug-in mode at the tree's state (exit 0), with one planted
sink line in a shipped plug-in (exit 1, the line named) and in an off plug-in (exit 0, reported).

**Acceptance Scenarios**:

1. **Given** the tree, **When** `build.cmd` runs, **Then** the plug-in scan passes.
2. **Given** a planted `ListView_SetItemText(h, i, 0, fileName)` in a shipped plug-in's compiled source,
   **When** the strict plug-in scan runs, **Then** it exits 1 naming that line.
3. **Given** the same line in an off plug-in, **Then** it is printed as a report and the exit code is 0.

### Edge Cases

- Code-page bytes in an ISO 9660 / UDF 8-bit / XDVDFS / TAR name that happen to form a WTF-8 surrogate
  sequence are now kept as bytes - as already happens for code-page bytes that form valid UTF-8.
- A name that is neither UTF-8 nor WTF-8 keeps the code-page fallback unchanged.
- An HFS+ volume name of 255 non-ASCII units: the label does not fit the listing's limit - refused
  whole, the part is `HFS` with the volume as a folder (as before 522); never cut.
- A plug-in project that the check cannot read (a compiled item in an unreadable form) fails the check
  closed, as in feature 521.
- A file compiled by both a shipped and an off plug-in's project counts as shipped.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The UnISO HFS+ reader MUST convert entry names and the volume name from UTF-16 to WTF-8
  without loss (an unpaired surrogate kept), and MUST never cut the volume name.
- **FR-002**: The UnISO name probe used for Joliet file names (and its other 8-bit callers) MUST keep a
  name that is valid WTF-8 byte for byte; other non-UTF-8 bytes keep the code-page conversion.
- **FR-003**: The TAR plug-in's name probe MUST keep a name that is valid WTF-8 byte for byte; other
  non-UTF-8 bytes keep the code-page conversion.
- **FR-004**: DB Viewer's *Columns* dialog MUST hand the length text to the list as UTF-16 composed from
  the UTF-8 number and the code-page unit word.
- **FR-005**: The Renamer preview MUST decode its UTF-8 item texts with the WTF-8 decoder and keep the
  code-page fallback for texts that are not WTF-8 (resource strings).
- **FR-006**: `check_encoding.py` MUST offer a strict plug-in mode that exits 1 when a file compiled by
  a shipped plug-in's project (helper projects included; `shared/` files only when so compiled) has an
  unannotated finding, and prints the other plug-in findings as a report without failing.
- **FR-007**: `build.cmd` MUST run the strict plug-in mode next to the core's scan and fail the build on
  its exit 1, at every build; its output is shown only when it fails.
- **FR-008**: The Git Client askpass sites MUST carry an `encoding-check: allow` marker with the reason.
- **FR-009**: Each of the four merged defects and the TAR defect MUST have a test (a `saltests` check of
  a header-only rule and/or a probe row) that fails before the fix.
- **FR-010**: At the tree's state the strict plug-in mode MUST report 0 findings in shipped plug-ins;
  findings of off plug-ins stay listed.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The plug-in scan reports 0 findings in shipped plug-ins (from 8) and `build.cmd` passes.
- **SC-002**: A planted defect line in a shipped plug-in fails the build (negative control); the same
  line in an off plug-in does not.
- **SC-003**: Every lone-surrogate fixture (HFS+, Joliet, TAR) is extracted under its exact name in the
  probe (before: a different name).
- **SC-004**: The new `saltests` checks fail on the old rules and pass on the new ones.

## Assumptions

- Assumption (autonomous run): the probe of the DB Viewer dialog text is covered by `saltests` of the
  composition rule; driving the dialog on the hidden desktop with a Czech locale is not possible
  without changing the user's locale - a person check line is added if the GUI row cannot be driven.
- Assumption (autonomous run): header files stay outside the scan (item
  `check-encoding-skips-header-files`, parked).
- Assumption (autonomous run): the off plug-ins' findings keep their own (parked) items.
