# Feature Specification: Git Client shows Git LFS progress printed on standard output

**Feature Branch**: `510-lfs-progress-stdout`
**Created**: 2026-12-17
**Status**: Draft
**Input**: User description: "Backlog item git-client-lfs-progress-on-stdout-not-shown - implement exactly what it describes." From backlog item git-client-lfs-progress-on-stdout-not-shown.

## Background

While the Git Client downloads Git LFS content, its progress window says *Connecting to the remote
repository...* / *Connecting to <remote>...* for the whole download, with an activity bar instead of
a percentage, although the window's *Details* (the output) shows Git LFS's progress lines. The later
`git lfs checkout` step shows only *Working...* the same way. Reported by the maintainer on
2026-12-16.

Cause (measured at 6e655f1c with Git 2.51.1.windows.1 and git-lfs 3.7.1): Git LFS prints its
progress meter ("Downloading LFS objects: 33% (1/3), 0 B | 0 B/s", "Checking out LFS objects:
100% (3/3), 15 MB | 0 B/s, done.", "Uploading LFS objects: ...") on **standard output**; the Git
Client takes a progress line for the window's status only from standard error. A `git push` whose
LFS pre-push hook uploads objects prints the upload meter on standard output too. `git clone` and a
fetch + merge that smudge LFS files print no meter; `git lfs prune` prints a line that is not a
progress meter ("3 local objects, 3 retained, done.").

## Clarifications

### Session 2026-12-17

- Q: Which standard-output lines may become the window's status? → A: only a line in Git's exact
  progress form (the 458 round 16 rule) whose phase is one of Git LFS's own meters (*Downloading
  LFS objects*, *Uploading LFS objects*, *Checking out LFS objects*), from any step - so the push's
  LFS upload is covered too, and a command's ordinary output (a commit subject such as "Fix: 12")
  never becomes a phase (autonomous run: conservative).
- Q: Is a "remote: "-prefixed line on standard output accepted? → A: no - Git's server lines arrive
  on standard error; on standard output only the LFS meter without a prefix counts (autonomous run:
  conservative).
- Q: What does the new phase say? → A: *Checking out Git LFS files*, in the style of the existing
  *Downloading Git LFS files* / *Uploading Git LFS files* (autonomous run: item).

### Maintainer decisions

None (the item has no `## Decisions`).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The LFS download shows its progress (Priority: P1)

A user runs *Fetch LFS Content* or *Pull LFS Content* in a repository with large LFS files. While
Git LFS downloads, the progress window, its strip in the Git window and the taskbar button show the
phase *Downloading Git LFS files*, the bar shows the percentage Git LFS prints, and the detail line
shows the counts, the amount and the rate.

**Why this priority**: this is the reported defect; a long download that says "Connecting..." for
minutes looks hung.

**Independent Test**: a local LFS remote (file URL) with a slowed transfer; run *Fetch LFS Content*
and read the window's phase, bar and detail while it runs.

**Acceptance Scenarios**:

1. **Given** a repository whose LFS objects are not yet downloaded, **When** the user runs *Fetch
   LFS Content*, **Then** while the download runs the phase reads *Downloading Git LFS files*, the
   bar shows a value (not the activity bar) once Git LFS printed a percentage, and the detail line
   shows "n of m" counts.
2. **Given** the same, **When** the download runs, **Then** the phase never reads *Connecting...*
   after Git LFS's first meter line has arrived.

---

### User Story 2 - The LFS checkout shows its progress (Priority: P2)

A user runs *Checkout LFS Files* or the second step of *Pull LFS Content*. The window shows
*Checking out Git LFS files* with its percentage instead of *Working...*.

**Why this priority**: the same defect in the shorter, local step.

**Independent Test**: the pure rule's test (the meter line gives the new phase and its counts); a
GUI read of the phase where the checkout lasts long enough to be seen.

**Acceptance Scenarios**:

1. **Given** LFS objects downloaded but not in the working tree, **When** *Checkout LFS Files*
   runs, **Then** Git LFS's "Checking out LFS objects" meter is shown as *Checking out Git LFS
   files* (translated), with its percentage and counts.

---

### User Story 3 - A push that uploads LFS objects shows the upload (Priority: P3)

A user pushes a branch whose new commits add LFS files; Git LFS's pre-push hook uploads them and
prints its meter on standard output. The window shows *Uploading Git LFS files* with its
percentage.

**Why this priority**: the same cause on another route ("any other step that prints Git LFS's
meter").

**Independent Test**: the pure rule's test with the measured push line; the push route is covered
by the same code path as the download.

**Acceptance Scenarios**:

1. **Given** a push that uploads LFS objects, **When** the meter arrives on standard output,
   **Then** the phase reads *Uploading Git LFS files*.

### Edge Cases

- A standard-output line that has the progress shape but names another phase (a commit subject
  "Fix: 12", "Counting objects: 3" printed by a script) never becomes the status.
- A standard-output line not in Git's exact form (free text after the counter) never becomes the
  status (458 round 16).
- A "remote: " prefixed meter-like line on standard output is not the status.
- An LFS meter line that has trailing padding spaces and ends with a carriage return is read the
  same as on standard error.
- The bar of a step restarts from 0 % for the LFS activity and never goes back within it (503).
- A step after the LFS step starts with no progress line (the next step's own text).
- Output of commands outside the progress window (history, status reads) is unaffected.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: A standard-output line of a running step MUST become the progress window's status
  line when, and only when, it is in Git's exact progress form (the 458 round 16 strict check) and
  its phase is a Git LFS meter phase (*Downloading LFS objects*, *Uploading LFS objects*, *Checking
  out LFS objects*), without a "remote: " prefix.
- **FR-002**: Standard-error lines MUST keep today's rule unchanged.
- **FR-003**: "Checking out LFS objects" MUST be a known phase shown as *Checking out Git LFS
  files* (a new UI string, translated for every enabled language).
- **FR-004**: The window, its strip and the taskbar MUST show the LFS phase's percentage on the
  bar and its counts, amount and rate in the detail line, the same as for Git's own phases.
- **FR-005**: While an LFS meter line is the status, the window MUST NOT show the connecting or
  working text.
- **FR-006**: The output (*Details*) MUST be unchanged: every line still appears there as today.
- **FR-007** (found on the way, severity 5): *Checkout LFS Files* and the checkout step of *Pull LFS
  Content* MUST put the LFS files into the working tree: `git lfs checkout` / `git lfs pull` without a path
  run without Git's `--literal-pathspecs` (which git-lfs reads as `GIT_LITERAL_PATHSPECS=1` and then checks
  out nothing); every other command keeps it.

### Key Entities

- **Progress line**: the parsed status of a step (phase, percent, counts, amount, rate), taken from
  a line of the step's output.
- **Phase**: the named activity of a progress line; Git LFS's meters are three phases.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: During a slowed *Fetch LFS Content* of at least five seconds, every sample of the
  window's phase taken after the first meter line reads *Downloading Git LFS files* (0 samples with
  the connecting text); on the build before the change the same samples read the connecting text.
- **SC-002**: The bar shows a value (not the activity bar) during that download.
- **SC-003**: The pure rule accepts the three measured LFS meter lines from standard output and
  rejects every non-LFS progress-shaped line and every free-text line tested (unit checks, 0
  failed).
- **SC-004**: No regression in the area's probes and unit checks.

## Assumptions

- Assumption (autonomous run): the slowed download for the probe uses a custom standalone transfer
  agent of Git LFS configured in the fixture repository (local, no network), throttling each
  object.
- Assumption (autonomous run): the checkout and push routes are proved by the pure rule's checks
  on the measured lines; the GUI probe drives the download route (the item's named test).
- Git LFS's meter format is the one of git-lfs 3.7.1 (measured); other versions print the same
  phase names.
