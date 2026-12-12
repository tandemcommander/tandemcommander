# Feature Specification: Git Client probe I2 - diff rows that do not depend on the tester's settings

**Feature Branch**: `466-i2-probe-diff-rows`
**Created**: 2026-12-12
**Status**: Draft
**Input**: User description: "Backlog item git-client-probe-449-i2-staging-one-line-and-discarding-hunk - implement exactly what it describes (full input: the item's Problem, Evidence, Expected and the measurement at 37a59df4)." From backlog item git-client-probe-449-i2-staging-one-line-and-discarding-hunk.

## Background

The Git Client's diff window lets a person select single lines or a whole hunk of a file's changes
and stage, unstage or discard exactly those. Feature 449's GUI probe I2 checks this with byte
fidelity: it clicks rows of the diff window at fixed row numbers (row 13 = `-line 40`, row 14 =
`+line 40 changed` of `crlf.txt`; the second hunk header of `nofinal.txt`) and compares the index
or the file with what `git add -p` / `git checkout -p` produce.

In feature 461's regression (2026-12-10) the rows LINE-PLUS, LINE-MINUS and DISCARD-HUNK failed on
the 461 build and on the base build alike. The backlog item asked whether the probe's row map is
stale or whether the diff window stages / discards other lines than the selected ones (which would
put wrong content into a person's index or discard the wrong change).

Measured at 37a59df4 (Debug x64, hidden desktop):

- The full probe I2 passes with 0 FAIL (LINE-PLUS, LINE-MINUS and DISCARD-HUNK included).
- The diff window's row height, its hit test and the `TcGit.RowH` test seam are unchanged since 449.
  A click scan over every pixel row of the body and every row the probe clicks confirms the probe's
  row map exactly (`probe/measure_rows_ctx3.txt`).
- The probe runs with the product's real registry key and never pins the Git Client's diff options.
  With *context lines* = 2 written into the key, LINE-PLUS and LINE-MINUS fail with exactly the
  index blobs of the 461 run (`b834ee9ec3` = HEAD without `line 50`, `bfb94b4d6f` = HEAD). Under 2
  context lines row 14 is the header of the third hunk, whose only change is `-line 50`, and row 13
  is a context line (`probe/measure_rows_ctx2.txt`): the product staged exactly what the click
  selected.
- DISCARD-HUNK of 461 is not reproduced by that option. All three 461 rows together match a probe
  that computed its clicks with a row height of 34 px (the diff row height at 144 DPI) against body
  rows of 22 px (96 DPI). The key and the display of 2026-12-10 differed from today's (one 96 DPI
  monitor now); this cannot be reproduced on the machine today.
- Found on the way: probes I1-I4 never clear the Git Client's saved tabs (`OpenTabs`). The
  maintainer's key holds a saved repository, which a probe opens next to the fixture whenever the
  tester's `RestoreTabs` is on (whether the measuring runs opened it is not known: the review found
  `RestoreTabs` 0 in the key; the repository was checked afterwards, read-only: unchanged). Feature
  461 recorded the same hazard.

Conclusion: the product is right; the probe is fragile. The feature changes only the probes.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The maintainer's own settings do not break probe I2 (Priority: P1)

The maintainer runs probe I2 (alone or in a regression of later Git Client features) on a machine
where they set their own diff preferences (context lines, side-by-side view, whitespace options, a
saved diff window size). The probe gives the same verdicts as with default settings, and the
maintainer's settings are back afterwards.

**Why this priority**: A tester's context-lines setting reproduces the LINE-PLUS / LINE-MINUS
failures byte for byte (a reproduced trigger; only a 34 px / 22 px row-height mismatch also explains
461's DISCARD-HUNK - User Story 2 covers that); a probe
that fails on settings sends the next feature chasing a product defect that does not exist.

**Independent Test**: Write *context lines* = 2 (or side-by-side on) into the key, run the probe:
all rows PASS, and the key afterwards is byte-identical to the key before.

**Acceptance Scenarios**:

1. **Given** the diff context is 2 in the person's settings, **When** probe I2 runs, **Then**
   LINE-PLUS, LINE-MINUS and DISCARD-HUNK pass and the registry is restored identical.
2. **Given** side-by-side view is on, **When** probe I2 runs, **Then** the same rows pass.
3. **Given** the old probe (before this feature) and context 2, **When** it runs, **Then** LINE-PLUS
   and LINE-MINUS fail (negative control).

---

### User Story 2 - A wrong click is reported as a probe fault, never as a product verdict (Priority: P2)

When the probe's click coordinates do not land on the row it means (a row height that differs from
what the window reports, a different display scaling), the probe measures the real row layout of
the window and clicks the intended row; when it still cannot select the intended row, the row
fails with a message that names the probe's click, not a staged or discarded result that looks
like a product defect.

**Why this priority**: Explains and guards against the unreproduced DISCARD-HUNK pattern of 461.

**Independent Test**: The probe records the row height it measured and the one the window
reported; each LINE / DISCARD row records the selection it obtained before acting and refuses to
act when the selection is not the intended one.

**Acceptance Scenarios**:

1. **Given** the diff window, **When** the probe opens it, **Then** it measures the body's real row
   height and records it next to the reported one.
2. **Given** a click that selects another number of lines than intended, **When** a LINE or
   DISCARD row runs, **Then** it does not post the stage / discard command and fails with
   "selection not as intended".

---

### User Story 3 - Probes never touch the tester's saved repositories (Priority: P2)

Probes I1-I4 run with no saved Git Client tabs, so every operation acts on the fixture only; the
saved tabs are back after the run.

**Why this priority**: Data safety of the tester's own repositories (461 incident).

**Independent Test**: With a saved tab in the key, run a probe: the probe's log says the saved
tabs were set aside, the restored key holds them again, and the saved repository is unchanged.

**Acceptance Scenarios**:

1. **Given** `OpenTabs` holds a repository, **When** I1, I2, I3 or I4 starts, **Then** the saved
   tabs are removed for the run and restored with the key at its end.

### Edge Cases

- The key has no Git Client options at all (fresh configuration): pinning creates them for the run;
  the restore removes them again (the key is restored to the backup).
- The probe is interrupted: the registry backup in `%TEMP%` restores the person's settings as for
  every probe (stop-rules 2.8).
- A hunk header click selects all changes of the hunk: the intended count for a header is the
  hunk's change count, for a line row 1.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Probe I2 MUST run with fixed diff options for the Git Client - 3 context lines,
  unified view, whitespace neither ignored nor shown, tab width 4 - and without a saved diff
  window placement, whatever the person's settings are (the code page choice is not stored; every
  diff window starts with "automatic").
- **FR-002**: Probes I1-I4 MUST run without the Git Client's saved tabs (`OpenTabs`,
  `OpenTabsActive`).
- **FR-003**: The person's settings MUST be restored after the run exactly (the existing backup and
  restore, hash compared).
- **FR-004**: Probe I2 MUST derive its click positions from the diff body's measured row height
  (calibrated on the open window), record the measured and the reported height, and use the
  measured one.
- **FR-005**: Before posting a stage / unstage / discard command, each row that clicks in the diff
  window (HUNK-<file>, LINE-PLUS, LINE-MINUS, UNSTAGE-HUNK, DISCARD-HUNK) MUST check that the
  selection holds the intended number of lines, and the LINE / DISCARD rows also that the
  neighbouring rows select what the row map says (a count alone cannot tell one 1-line row from
  another - in 461 a wrong row also selected 1 line); otherwise the row fails with a probe message
  and posts nothing.
- **FR-006**: The product MUST NOT change (no source change in `src/`).
- **FR-007**: The negative control MUST show the old probe failing under context 2 and the new
  probe passing under context 2 and under side-by-side view.

### Key Entities

- **Probe environment**: the registry values the probe sets for its run (diff options, no saved
  tabs, no diff placement) - all restored from the backup.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Probe I2 reports 0 FAIL with default settings, with context lines 2 and with
  side-by-side view on.
- **SC-002**: The old probe under context 2 reports LINE-PLUS and LINE-MINUS FAIL (control).
- **SC-003**: After every run the registry is identical to the backup (hash compared) and a saved
  repository named in `OpenTabs` is unchanged.
- **SC-004**: Probes I1, I3 and I4 still report 0 FAIL after the change.

## Clarifications

### Session 2026-12-12

- Q: The item's Expected asks for a person's click to decide whether the product stages exactly the
  selected line - is a person step owed? → A: No; the run decides it by measurement: the hit-test /
  paint / seam code is unchanged since 449, the row scan maps every row, and under context 2 the
  product staged exactly the clicked row's change. A person's click on a real screen adds nothing
  the measurement does not show; the confirmation of the 150 % display case becomes one line of
  the release checklist (autonomous run: conservative).
- Q: Fix the product or the probe? → A: The probe (autonomous run: item - "update probe_i2's row
  map so I2 passes again"; the measurement found no product defect).
- Q: Clear saved tabs in I1, I3, I4 too (not only I2)? → A: Yes, a severity-5 finding on the way,
  fixed here (autonomous run: rule - stop-rules rule 11).
- Q: Does the selection check of FR-005 apply to every row that clicks in the diff window, or only
  to LINE-PLUS / LINE-MINUS / DISCARD-HUNK? → A: Every clicking row - HUNK-<file>, LINE-PLUS,
  LINE-MINUS, UNSTAGE-HUNK, DISCARD-HUNK (autonomous run: recommended - the same fault would
  otherwise mislead in the other rows).
- Q: Does probe 451 need the saved-tabs fix too? → A: No; measured: probe451.ps1 writes `OpenTabs`
  with its own fixture repository before it starts the program, so the person's saved tabs never
  open there (autonomous run: item - scope limited to I1-I4).

### Maintainer decisions

The item has no `## Decisions` entries.

## Assumptions

- Assumption (autonomous run): the 461 DISCARD-HUNK pattern came from a mixed-DPI display state
  of that day; it is not reproducible on a single 96 DPI monitor, so the row-height calibration
  (FR-004) is checked by recording the measured height and by the control under context 2, and
  the 150 % case is a person check.
- The probes keep sharing the product's registry key (the project's method); only their own
  values for the run change.
