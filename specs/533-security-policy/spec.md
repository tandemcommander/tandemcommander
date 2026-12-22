# Feature Specification: Security policy and private vulnerability reporting

**Feature Branch**: `533-security-policy`
**Created**: 2026-12-22
**Status**: Draft
**Input**: From backlog item security-policy-and-private-vulnerability-reporting. "There is no `SECURITY.md`, no supported-versions statement and no private channel for vulnerability reports; the only contact is the public issue tracker. Corporate procurement checks this first." Expected: "`SECURITY.md` states the supported versions (per the decision), how to report privately (GitHub private vulnerability reporting), what happens after a report and how advisories are published; `README.md` links it; the maintainer has switched private reporting on in the repository settings (the person's part)."

## Clarifications

### Maintainer decisions

- "This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)" - binding
- "Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)" - not followed (procedure) as an item decision; the same limits apply through the maintainer's `CLAUDE.local.md`
- "Supported versions: the latest MINOR version; the previous MINOR gets fixes of serious security defects for 30 days after the newer MINOR is released; no long-term line (option A of `enterprise-decide-update-defaults-and-support-window`, 2026-12-20)" - binding

### Session 2026-12-22 (autonomous run)

- Q: Private reporting is still off (`enabled: false`) and `main` is pushed before the maintainer can switch it on. What does the policy tell a reporter who finds no form? → A: to open a public issue that asks for a private contact and holds no details (autonomous run: conservative - the text is true before and after the switch)
- Q: Does the policy promise response or fix times? → A: no, it says that there are none (autonomous run: conservative - nobody decided such a promise)
- Q: A table of version numbers, or the rule? → A: the rule, with one dated example of releases that already happened; a table would be wrong after the next release (autonomous run: conservative)
- Q: What is a "serious" security defect? → A: the maintainer decides case by case; the policy gives examples, not a score (autonomous run: conservative - the decision names no measure)
- Q: Is every PATCH version of a supported MINOR supported? → A: no; a fix comes in a new version and published ones are not changed: the user installs the newest one. For the latest MINOR that can be a PATCH or the next MINOR version, for the previous MINOR it is a PATCH (autonomous run: rule - `backlog/RELEASE.md` *Version numbering*; corrected by review 1)
- Q: Does `PRIVACY.md` get a second contact line? → A: no; feature 083's contract C7 allows it only once the setting is on, and the item `github-repo-housekeeping-091-083` holds it (autonomous run: rule)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A researcher reports a vulnerability privately (Priority: P1)

Someone who found a vulnerability opens the repository, finds the policy and learns where to report it without publishing it, what to include and what happens next.

**Why this priority**: today the only channel is public, so a report exposes users.

**Independent Test**: read the policy from the front page of the repository and follow its reporting steps.

**Acceptance Scenarios**:

1. **Given** the repository's front page, **When** the reader looks for security, **Then** a section links the policy.
2. **Given** private reporting is on, **When** the reader follows the policy's link, **Then** the private report form opens.
3. **Given** private reporting is not on, **When** the form is missing, **Then** the policy names a way that reveals no details.

### User Story 2 - A procurement reviewer checks the support policy (Priority: P1)

A reviewer finds which versions get security fixes, for how long, and how fixes are announced.

**Why this priority**: it is the first check of a corporate review.

**Independent Test**: for any version and date, the reader can tell from the policy and the changelog whether it gets fixes.

**Acceptance Scenarios**:

1. **Given** 0.6.0 was released on 2026-12-12, **When** the reader asks about 0.5.0, **Then** the policy gives 2027-01-11 as its last day.
2. **Given** a fixed vulnerability, **When** the reader asks where it is announced, **Then** the policy names the place.

### User Story 3 - The maintainer publishes a fix of the previous MINOR (Priority: P3)

The release procedure says how such a fix is released, because the normal preparation refuses a lower version.

**Why this priority**: the policy promises it; it is rarely needed.

**Independent Test**: read the procedure against the behaviour of the release tool, the update check and the winget workflow.

**Acceptance Scenarios**:

1. **Given** 0.6.1 is out, **When** the maintainer prepares 0.5.1, **Then** the procedure covers the branch, the records, the build number and publishing it without making it the latest release.

### Edge Cases

- The reporter has no GitHub account: the form and the issue tracker both need one; the policy says so.
- The defect is in a bundled library, not in the program's own code.
- A user of the previous MINOR relies on the update check: it offers only the newest version.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: `SECURITY.md` in the repository root MUST state the supported versions exactly as the maintainer decided, and that a fix comes in a new version.
- **FR-002**: It MUST link the private report form and name the way to use when the form is not offered.
- **FR-003**: It MUST say what a report should contain, what happens after it, and that no response time is guaranteed.
- **FR-004**: It MUST say where advisories are published.
- **FR-005**: Every statement MUST be true at the time `main` is published, also while private reporting is off.
- **FR-006**: `README.md` MUST link the policy.
- **FR-007**: `backlog/RELEASE.md` MUST describe a security fix of the previous MINOR and the publication of an advisory.
- **FR-008**: The maintainer's steps MUST be recorded: switching private reporting on, checking the form, and optionally `security.txt`.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A reader reaches the private reporting instructions in one click from the front page.
- **SC-002**: For every published version, the policy gives one unambiguous answer about its support on a given date.
- **SC-003**: No statement of the policy goes stale with the next release.

## Assumptions

- Assumption (autonomous run): GitHub shows a root `SECURITY.md` on the repository's *Security* tab; nothing else has to register it.
- Assumption (autonomous run): the product, its network communication and `PRIVACY.md` do not change.
- Switching the setting on belongs to the maintainer (the item's *Expected*); the run does not do it.
