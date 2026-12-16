# Feature Specification: Git Client - a tab read in the background shows its History when the user returns to it

**Feature Branch**: `508-git-history-background-tab`
**Created**: 2026-12-16
**Status**: Draft
**Input**: User description: "Backlog item git-client-tab-loaded-in-background-shows-empty-history - implement exactly what it describes." From backlog item git-client-tab-loaded-in-background-shows-empty-history.

## Clarifications

### Maintainer decisions

- none (the item has no `## Decisions` section)

### Session 2026-12-16

- Q: Load the skipped history when the tab is activated, or start it at once in the background? → A: when the tab is activated (the item's first Approach); no `git log` runs for a tab nobody looks at, so restoring many tabs costs nothing more at start-up (autonomous run: item - its Approach names this first and asks to measure the cost of the other before choosing it)
- Q: A tab switch clears the program's history filter (author / message) but not the two filter fields, and the tab the user returns to keeps the list that was filtered (measured: the field still shows `nobody-508` on the other tab, which lists unfiltered commits) - in scope? → A: yes, fixed here as a finding of the measurement (severity 3, stop-rules rule 11): it is the same symptom (an empty or partial History with no filter shown and no reload) at the same place (the tab switch); a tab whose list was loaded with a filter that is no longer in force loads its history again when it is activated (autonomous run: rule)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A tab whose first read ended in the background shows its commits (Priority: P1)

A user opens a repository in a new Git Client tab and switches to another tab before the first one has
finished reading. Later they return to the first tab: its History lists the commits, without F5,
without closing and reopening the tab.

**Why this priority**: the defect - an empty History with no way back except F5 or reopening.

**Independent Test**: two repositories; the first tab's read made slow; the switch to the other tab
happens while it runs; back to the first tab after the read ended - every commit is listed.

**Acceptance Scenarios**:

1. **Given** a tab whose first read ended while another tab was active, **When** the user switches to it, **Then** its History lists all its commits.
2. **Given** a tab whose first read is still running when the user switches back to it, **When** the read ends, **Then** its History is loaded (as today).
3. **Given** a tab with its History loaded and nothing changed, **When** the user switches to it, **Then** the History is not read again (the selection and the focused commit stay as they were).

---

### User Story 2 - Tabs restored at the start show their History (Priority: P1)

The user starts the Git Client at the panel's repository with tabs restored from the last session. A
restored tab is shown first and the panel's repository replaces it as the active tab a moment later,
before the restored tab's read ends. When the user switches to the restored tab, its History is there.

**Why this priority**: the maintainer's report (screenshot in the item).

**Independent Test**: a saved tab whose read is slow; the window opened at another repository whose
look-up ends after the restored tab was shown; back to the restored tab - every commit is listed.

**Acceptance Scenarios**:

1. **Given** a restored tab read in the background at the start, **When** the user switches to it, **Then** its History lists all its commits.

---

### User Story 3 - Switching tabs does not leave another tab's text or filter behind (Priority: P2)

The changed-files header ("2 files") belongs to the commit selected in the tab the user leaves; after
the switch it is empty until something is selected in the new tab. The History filters are cleared by a
switch; the tab the user returns to then shows its whole history, not the list that was filtered.

**Why this priority**: the same switch, smaller harm (a wrong count, a list that looks empty).

**Independent Test**: a tab with a commit selected (header shows a count) and a tab without commits:
switching to the second (also a second time, when it is not read again) leaves the header empty; a tab
filtered by an author nobody has (0 rows), to another tab and back: the filter is empty and every commit
is listed.

**Acceptance Scenarios**:

1. **Given** the header shows the selected commit's file count, **When** the user switches to a tab where nothing gets selected, **Then** the header is empty.
2. **Given** a tab whose History is filtered, **When** the user switches to another tab, **Then** the filter fields are empty there; **and when** the user switches back, the fields are empty and the History lists every commit.

### Edge Cases

- The tab is closed while its read runs in the background: nothing is loaded, nothing fails.
- A tab whose repository has no commit: the History stays empty without an error (nothing to load is not a failure).
- The skipped history load is asked for again by another read (a refresh queued behind the running one): the wish is kept until the tab is shown, never lost and never loaded twice at once.
- A history load already running for the tab when it is activated: it is not restarted, unless a read that ended in the background asked for the history again or the list is a filtered one (then the newer load replaces it - a load is never doubled, the replaced one is cancelled).
- A read of the background tab that finds the references changed (another program committed): the history is loaded when the user returns, not before.
- A tab that is stale (changed while in the background) and has a skipped history load: the one read on activation also loads the history.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: When a tab's read asks for its history (the user's refresh, a first read, a change of the references) and the tab is not the active one when the read ends, the history load MUST be remembered for that tab instead of being dropped.
- **FR-002**: When the user activates a tab with a remembered history load, its history MUST be loaded (by the read that activation starts, or directly when no read is needed), once.
- **FR-003**: A tab whose history was loaded and has no remembered load MUST NOT be read again only because it was activated (today's behaviour kept).
- **FR-004**: Switching tabs MUST clear the changed-files header together with the changed-files list.
- **FR-005**: A tab switch MUST clear the history filter fields together with the filter it already clears, and a tab whose history list was loaded with a filter MUST be loaded again without it when the user activates it.
- **FR-006**: A history load MUST be started only for the shown tab (today's rule: a load never runs for a tab that is not shown, so it never touches the view of the shown one); the remembered load of FR-001 keeps it so.
- **FR-007**: No new user-visible text, setting or stored value; no change of what the program runs for tabs nobody looks at.

### Key Entities

- **Repository tab**: its references, status, history list and the new remembered "history wanted" state; the filter its history list was loaded with.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In the probe's switch scenario, the returning user sees all 5 of 5 commits (before: 0).
- **SC-002**: In the probe's start-up scenario (the maintainer's report), the restored tab lists all 5 of 5 commits (before: 0).
- **SC-003**: After a switch to a tab where nothing is selected, the changed-files header shows no text, also the second time (before: the previous tab's count).
- **SC-004**: After a filtered tab is left and re-entered, the History lists all 3 of 3 commits and the filter is empty (before: 0 rows).
- **SC-005**: No memory leaks, crashes or bug reports in the probe runs; the other Git Client probes of the area keep their results.

## Assumptions

- Assumption (autonomous run): the Approach's alternative "load the history of every background tab at once" is not taken - it would run `git log` for every restored tab at start-up; the item asks to measure its cost first, and the chosen way makes it unnecessary.
- Assumption (autonomous run): the reproduction uses the probe seam of feature 455 (a slow Git wrapper chosen by the Git path option of the probe's own configuration), no new seam in the product.
- The negative control is the code of the item's measurement commit `4a6fbb65` (the item names `55cb1f11`; the sites are unchanged between them).
