# Feature Specification: The Git Client's trust decision follows a configuration changed in an open tab

**Feature Branch**: `493-git-trust-stale`  
**Created**: 2026-12-15  
**Status**: Draft  
**Input**: User description: "Backlog item git-client-trust-decision-goes-stale-when-the-config-changes - implement exactly what it describes." From backlog item git-client-trust-decision-goes-stale-when-the-config-changes.

## Background

The Git Client decides when a repository tab opens whether the repository's own programs (hooks,
filters, fsmonitor, textconv, ssh command, editors, credential helpers and the other program keys
the trust scan knows) may run: a repository without findings, or one whose findings the user
trusted before, opens trusted; otherwise the user is asked (*Open Safely* / *Trust and Open*).
That decision is never revisited while the tab stays open:

- a trusted tab (or one without findings) runs every later command without the untrusted
  switches - a program key added afterwards (for example `core.fsmonitor` in `.git/config`, or new
  keys in a trusted include of a work-tree file after a pull) runs at the next refresh, with no
  question;
- a tab opened safely is scanned again only when its configuration had an include - otherwise new
  filter, textconv or ssh command keys are not switched off;
- the band's *Trust* button shows and stores the findings of the opening, not the ones present now.

Measured at 7def073c (probe `probe/probe493.ps1`, `probe/result_before.txt`): a `core.fsmonitor`
marker program added to a trusted tab ran twice at the next refresh; a clean filter added to a tab
opened safely ran at the next refresh; the Trust question of that tab listed only the editor found
at the opening. 5 FAIL rows.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A program key added to a trusted tab never runs silently (Priority: P1)

A user has a repository open in the Git Client; it opened without a question (no findings) or the
user trusted its findings. Someone who can write the repository's `.git` folder (a shared or network
repository), or a pull that changes a trusted included file, adds a program key or a hook. At the
next refresh or command of the tab, the Git Client notices the change, finds the new program, and
switches the tab to *Open Safely* instead of running it; the band offers *Trust* with what it found.

**Why this priority**: this is the security gap: a program of someone else runs under the user's
account without any question.

**Independent Test**: open a repository without findings, write `core.fsmonitor = <marker>` into its
`.git/config`, refresh: the marker never runs and the tab shows the *Open Safely* band.

**Acceptance Scenarios**:

1. **Given** a tab opened trusted without findings, **When** `core.fsmonitor` naming a program is
   added to `.git/config` and the tab refreshes, **Then** the program does not run and the tab is
   in *Open Safely* mode with the band shown.
2. **Given** a tab opened trusted without findings, **When** a hook file is added to the hooks folder
   and the tab refreshes, **Then** the tab is in *Open Safely* mode (hooks are off).
3. **Given** a tab trusted with findings, **When** the configuration changes so that the findings
   differ from those the user trusted, **Then** the tab drops to *Open Safely* before its next
   command.
4. **Given** a trusted tab, **When** nothing in its configuration or hooks changes, **Then** it stays
   trusted and its commands run exactly as before (no band, no question).
5. **Given** a trusted tab, **When** the configuration changes but the program keys found are the
   ones the user trusted (or none), **Then** it stays trusted.

---

### User Story 2 - A tab opened safely switches off what appears later (Priority: P1)

A user opened a repository safely. Later a filter, textconv, ssh command or other program key is
added to its configuration (also without any include). Before the tab's next command the new key
is switched off like the ones found at the opening.

**Why this priority**: *Open Safely* promises that the repository's programs never run; a key added
later broke that promise.

**Independent Test**: open a repository with a finding safely, add `filter.y.clean = <marker>` and
`*.txt filter=y`, touch a tracked file, refresh: the marker never runs.

**Acceptance Scenarios**:

1. **Given** a tab opened safely whose configuration has no include, **When** a clean filter program
   is added and a tracked file is touched, **Then** the refresh does not run the filter.
2. **Given** a tab opened safely with an include, **When** an include comes into force later, **Then**
   its keys are switched off as before (the behaviour of feature 455 is kept).

---

### User Story 3 - The Trust button shows the current findings and stores exactly what it showed (Priority: P2)

The band's *Trust* button of a tab in *Open Safely* mode lists the findings present now, not those
of the opening; pressing *Trust* trusts exactly the listed set. If the findings changed while the
question was open, the tab is not trusted for findings the user never saw.

**Why this priority**: the user's decision must be about the programs that will actually run.

**Independent Test**: in the tab of story 2, press the band's *Trust*: the list holds the filter and
the editor; *Trust* makes the tab trusted and the filter runs at the next refresh.

**Acceptance Scenarios**:

1. **Given** a tab dropped to *Open Safely* by a later finding, **When** the user presses *Trust* on
   the band, **Then** the question lists the later finding.
2. **Given** a tab opened safely to which a key was added, **When** the user presses *Trust*, **Then**
   the question lists both the opening's and the later findings, and after *Trust* the tab runs
   trusted.
3. **Given** the Trust question is open, **When** the findings change before the user answers
   *Trust*, **Then** the tab stays in *Open Safely* mode and the band offers the new findings.

### Edge Cases

- A change during a running operation (a job of several Git steps): the next step runs with the
  new decision.
- Several commands of the same tab start at once (a refresh and a diff load): the change is scanned
  once; none of them runs before the decision for the changed configuration is known.
- The scan is cancelled (the user stops the reads): the run is not treated as trusted, and the
  change is scanned again at the next command.
- A file changes while it is being scanned: the next command notices the change and scans again.
- The findings of a tab opened safely disappear (the key was removed): the tab stays in *Open
  Safely* mode for the rest of the session (it was the user's choice); *Trust* still works.
- The user dismissed the *Open Safely* band of a tab and new findings appear: switching off is
  unaffected; the dismissed band stays dismissed (existing band rule).
- A submodule's configuration or hooks change: they are part of the scan (feature 455 S1) and are
  watched the same way.
- A configuration file larger than 1 MiB: watched by its size and times only (no long read before
  every command).
- A drop never changes the stored trust value; the next opening of the repository asks as today.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Every repository tab MUST keep a stamp of what its last trust scan read: the
  repository's configuration files (`config`, `config.worktree`), the hooks folder Git uses, and the
  same for each submodule configuration the scan read and the folders under `.git/modules` it
  walked.
- **FR-002**: Before every Git command of a tab (refresh reads, job steps, diff loads, Undo,
  history, background fetch and every other run built from the tab's context), the stamp MUST be
  compared with the files now - by sizes, times and folder entries before a command, also by the
  configuration files' content at the start of a refresh, job step, diff load and Undo; a command
  that starts within 250 ms of the tab's last check (the commands of one batch) relies on that
  check. On any difference the whole trust scan MUST run again before the command starts.
- **FR-003**: A tab whose scan found an include MUST notice a change of what the include brings
  before every refresh, job step, diff load and Undo (feature 455 D-F1), whether it is trusted or
  opened safely: the files the repository's own configuration includes (also those not in force or
  missing) and, for an `onbranch:` condition, the current branch are part of the stamp, stamped
  before the configuration the decision rests on is read; an include the stamp cannot follow (a
  `hasconfig:` or unknown condition, a `~` or `%(prefix)` path, `onbranch:` in a reftable
  repository, an include in a submodule's configuration, a listing that failed or changed while it
  was stamped) keeps the full scan at every batch start. (Amended by reviews 1 and 2 of the run:
  the full scan per batch cost about 200 ms in Debug for every trusted tab with an include.)
- **FR-004**: When a trusted tab's new scan finds program keys or hooks whose set differs from the
  set the user trusted (the stored trust value), the tab MUST switch to *Open Safely* before the
  command runs: hooks, fsmonitor and the `ext` transport off, every found key switched off, no
  credential helper for its runs - exactly as a tab opened safely.
- **FR-005**: When a trusted tab's new scan finds nothing, or exactly the trusted set, the tab MUST
  stay trusted.
- **FR-006**: A tab in *Open Safely* mode MUST switch off every key a later scan finds, in addition
  to those switched off before (never switched on again in the session without the user's *Trust*).
- **FR-007**: The window MUST show the new state without the user's action: the band of the active
  tab appears (or shows the new findings) as soon as a command noticed the change.
- **FR-008**: The band's *Trust* question MUST list the tab's current findings; *Trust* MUST store the
  value of exactly the listed set and make the tab trusted only when that set is still the current
  one; otherwise the tab stays in *Open Safely* mode.
- **FR-009**: A scan that was cancelled MUST NOT update the stamp or the decision, and the command
  that started it MUST NOT run trusted on a configuration that was not scanned.
- **FR-010**: Tabs whose configuration and hooks do not change MUST behave as before: no question,
  no band, the same Git command lines.
- **FR-011**: The pure decision (the new state of a tab after a scan; the outcome of *Trust*) MUST be
  a header-only rule under `src/common/` with `saltests` checks.

### Key Entities

- **Tab trust state**: shared by every command of a tab: trusted or *Open Safely*, the trusted value,
  the current findings, the keys switched off, whether every batch rescans (includes), the stamp of
  the files the last scan read, a change counter for the window.
- **Stamp**: per watched file its existence, size, times and (for a configuration file up to a size
  limit) a digest of its content; per watched folder its entries with sizes and times.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In the probe, a program added after the opening (fsmonitor in a trusted tab, a filter in
  a tab opened safely) runs 0 times (before: 2 and 1 runs).
- **SC-002**: The Trust question lists 100 % of the findings present when it opens (before: only the
  opening's).
- **SC-003**: A tab whose configuration does not change keeps the same behaviour: the control rows
  (stays trusted; after *Trust* the filter runs) pass before and after.
- **SC-004**: The change check adds no noticeable delay to a refresh: on a repository with
  submodules, a refresh without a configuration change takes no more than 5 % longer than before
  (measured).

## Assumptions

- Assumption (autonomous run): a tab cannot ask a question from a worker; a change found during a
  command drops the tab to *Open Safely* (the item allows "drop the tab to Open Safely or bring the
  question back"), and the band's *Trust* is the question.
- Assumption (autonomous run): the index (which gitlinks exist) is not part of the stamp - the
  status refresh rewrites it constantly; a submodule that appears later is scanned at the next scan
  triggered by another change, by a tab whose includes the stamp cannot follow, or at the next opening. Out of scope: the
  strength of the trust value and hook identity by size and time (item
  `git-client-trust-value-is-a-32-bit-hash-and-a-hook-is`), a cut or failed configuration read
  (item `git-client-review-round-4-leftovers-cut-output-temp-copies`).
- No new UI string: the existing band, its *Trust* button and the trust question are reused.

## Clarifications

### Maintainer decisions

- none (the item has no `## Decisions`)

### Session 2026-12-15

- Q: When a trusted tab's command finds new program keys, should the window ask at once or drop the tab to Open Safely and show the band? → A: drop to Open Safely, show the band with *Trust* (a command runs on a worker and cannot ask; a question popping up during an automatic refresh would interrupt the user; the item allows either) (autonomous run: recommended)
- Q: Does a drop change the stored trust value of the repository? → A: no - the stored value stays; the next opening compares the findings with it as today and asks (autonomous run: conservative)
- Q: Does a tab opened safely whose findings later disappear become trusted by itself? → A: no - it stays in Open Safely mode until the user presses *Trust* (FR-006) (autonomous run: conservative)
- Q: Up to which size is a configuration file's content digested for the stamp? → A: 1 MiB; a larger file is watched by size, write time and creation time only (a real configuration is a few KB; FR-001) (autonomous run: conservative)
- Q: Which commands check the stamp? → A: every Git run built from a tab's context (FR-002), plus the full rescan of tabs with includes at the starts of refresh, job step, diff load and Undo as in 455 (FR-003) (autonomous run: item)
- Q: (implementation, measured) How often is the stamp compared within one batch of commands? → A: a refresh, job step, diff load and Undo begin with the full stamp (content digests); a command within 250 ms of the tab's last check relies on it, a later one compares sizes, times and folder entries; measured cost about 1.4 % of a refresh with 5 submodules in the Debug build (research R6) (autonomous run: conservative - the cost target SC-004 with every batch still checked)
