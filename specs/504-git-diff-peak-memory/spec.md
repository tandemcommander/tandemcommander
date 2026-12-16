# Feature Specification: Git Client - a very large diff stays within its memory bound again

**Feature Branch**: `504-git-diff-peak-memory`
**Created**: 2026-12-16
**Status**: Draft
**Input**: User description: "Backlog item git-client-a-170-mb-diff-grows-the-peak-working-set-by-262 - implement exactly what it describes." From backlog item git-client-a-170-mb-diff-grows-the-peak-working-set-by-262.

## Clarifications

### Maintainer decisions

- Stability and security come first; no regression is acceptable: test the fix explicitly and in detail - every case of Expected measured before and after the fix, the regression probes of the whole area (every earlier feature's probe that touches the changed code), negative controls, and an independent review that re-runs the measurements and looks for regressions; each result recorded in the fix-log - the maintainer's request (2026-12-15) - binding

### Session 2026-12-16 (autonomous run)

- Q: What did the measurement at 249e9dcc find? → A: The defect is present (455's row: +261 MB). Its fixture is one line of about 85 MB per version; the cause, bisected over plug-in builds, is 458 review round 2 (commit 1ffac1b9): the command log's excerpt of a run's output takes the text to the end of the line its 16 KiB limit falls in and redacts all of it - for one line of 32 MiB, the whole 32 MiB, copied by every redaction pass (+70 MB before it, +198 MB after it, +262 MB after later rounds added passes) (autonomous run: item - "the cause is named").
- Q: What does the command log keep of a line longer than the excerpt can read safely? → A: The line is left out of the log's excerpt whole (the excerpt ends before it, marked as cut); it is never cut through - a cut through an address leaves its token's start (458 V2-4) - and never read whole (autonomous run: rule - security before readability, 458; conservative: over-hiding a log line of hundreds of KB is accepted).
- Q: Is the message of a failed run (the same whole-text redaction of its output) bounded too? → A: Yes, by the same excerpt bound: it shows at most 64 KiB of the start of the text anyway (autonomous run: rule 11 - a finding of the same cause, severity 4, fixed in the feature).
- Q: A failed run whose stderr is empty and whose stdout is longer than about 1.06 MiB (64 KiB + the 1 MiB look-ahead): its message is now read from a shortened (cut) text, so 458's rule hides its lines that are not Git's own - is that acceptable? → A: Yes - it is the rule the command log already applied to such an output before 504 (458 round 17: a cut text ends as if a shell's echo marker followed it); reading the whole text instead is the memory cost this feature removes. Git writes most failures to stderr, but a merge, a pull's merge step, a cherry-pick or a rebase writes its `Auto-merging` / `CONFLICT` lines to stdout with stderr empty: such a run with more than about 10,000 conflicts (1.06 MiB of stdout) now shows `***` lines in its message instead of the first 64 KiB of them - fails closed; the progress window's output still shows Git's lines; within the bound the message is byte-identical (review 2, NOTE 1) (autonomous run: rule - security before readability, 458).
- Q: Does the diff window's own bound (32 MiB, 500,000 lines, the too-large notice) change? → A: No (autonomous run: conservative - the item asks for 455's bound to hold again, not for a new one).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Opening a huge diff does not eat the computer's memory (Priority: P1)

A user opens the diff of a file whose change is huge (a data file, a minified or generated file of
tens of MB, often one very long line). The Git Client shows that the diff is too large to show,
quickly, and the program's memory grows only modestly while it reads - as feature 455 made it.

**Why this priority**: it is the item: a bound 455 established and a later change undid; a larger
diff could make the program run short of memory.

**Independent Test**: probe row P8 (455's 170 MB diff, one line per version) on the hidden desktop:
the peak working set grows by less than 150 MB and the window shows one notice row; with the plug-in
before the fix the same row fails.

**Acceptance Scenarios**:

1. **Given** a tracked file of about 85 MB on one line, changed in the work tree, **When** the user opens its unstaged diff, **Then** the window shows the too-large notice and the program's peak working set grows by less than 150 MB.
2. **Given** the same change staged, as an untracked file, or committed (opened from History), **When** the user opens its diff, **Then** the same holds.
3. **Given** the same change written as 1.7 million short lines, **When** the user opens its diff, **Then** the same holds.

---

### User Story 2 - Everything else about diffs and the command log stays as it was (Priority: P1)

A small diff is shown whole as before; the command log still shows the start of what Git printed,
with every secret hidden as features 457 / 458 hide it; the message of a failed run is unchanged.

**Why this priority**: the maintainer's decision: no regression is acceptable.

**Independent Test**: saltests of the excerpt (the 458 checks and the 8,107-run matrix unchanged,
new checks of the bound) and the regression probes of the area (449, 451, 455, 457, 458 ... that
drive runs, diffs, the command log and failure messages).

**Acceptance Scenarios**:

1. **Given** a small change, **When** the user opens its diff, **Then** all its lines are shown.
2. **Given** a run whose output has lines of ordinary length, **When** the command log records it, **Then** it records exactly what it recorded before the change.
3. **Given** a run whose output holds an address with a token near the log's limit, **When** the log records it, **Then** the token is hidden as before.

### Edge Cases

- One line longer than the excerpt's bound right at the start of the output: the log keeps nothing of that output (marked as cut); nothing of the line can leak.
- Output with a line end just inside the bound: the excerpt reads to it, as before.
- Output shorter than the limit plus the bound: read whole, as before (stderr, at most 1 MiB, always is).
- A huge line in another run's output (not a diff - up to 256 MiB of any run): the log's excerpt is bounded the same way.
- A failed run with a huge output: its message is built from the bounded start of the output.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Opening the diff of a change of about 170 MB (one line per version, or many lines) MUST grow the program's peak working set by less than 150 MB and show the too-large notice - for unstaged, staged, untracked and committed diffs.
- **FR-002**: The command log's excerpt of a run's output MUST read at most a bounded amount of the output (the limit plus a fixed look-ahead and a fixed line allowance), whatever the output's size or line lengths.
- **FR-003**: A line that the bounded read cannot reach the end of MUST be left out of the excerpt whole and the excerpt MUST be marked as cut (it ends as if a shell's echo marker followed it, as 458 round 17 does for a cut text); it MUST never be cut through.
- **FR-004**: For every output whose line ends fall within the bound (every stderr of the plug-in; every ordinary output), the excerpt MUST be byte-identical to what it was before the change.
- **FR-005**: The message of a failed run MUST be built from the same bounded start of the run's output; for outputs within the bound it MUST be byte-identical to before.
- **FR-006**: The command log of a run that is not a configuration read MUST not copy the run's whole output.
- **FR-007**: The bound MUST be a pure rule with saltests checks, including a check that the memory taken while making the excerpt of a 32 MiB line stays small (it failed before the fix).
- **FR-008**: Small diffs, the diff window's 32 MiB / 500,000-line bound and its too-large notice MUST stay as they are.

### Key Entities

- **Command log excerpt**: what the Git window's command log keeps of a run's output - at most 16 KiB of stdout and 64 KiB of stderr, redacted.
- **Run message**: the text shown for a failed run, built from its stderr or stdout, redacted, at most 64 KiB.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Probe row P8 of 455 (`probe455_e.ps1`) passes: growth < 150 MB (261 MB at 249e9dcc).
- **SC-002**: The feature's probe passes for all its cases (unstaged one-line, many lines, staged, untracked, commit, small diff), and with the plug-in built before the fix the one-line rows fail (negative control).
- **SC-003**: saltests pass with the new checks, and the new memory check fails against the old excerpt.
- **SC-004**: Every regression probe of the area passes as it did before the change (a row that failed before fails for the same recorded reason, not newly).

## Assumptions

- Assumption (autonomous run): the look-ahead allowance for a long line is 1 MiB (the size of 458's existing look-ahead); with the 16 KiB stdout limit the excerpt reads at most about 2 MiB.
- Assumption (autonomous run): the memory still taken by a huge diff (the 32 MiB the diff window keeps, the pipe reads) is 455's accepted cost.
- Assumption (autonomous run): the 455 probe row's fixture (one line) is kept as it is; the feature's own probe adds the many-lines form.
