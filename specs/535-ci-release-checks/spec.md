# Feature Specification: The server checks every change, and releases can be verified

**Feature Branch**: `535-ci-release-checks`
**Created**: 2026-12-23
**Status**: Draft
**Input**: From backlog item ci-builds-only-debug-and-runs-none-of-the-build-checks. "The pull-request build builds Debug only; Release x64 (what ships) and the guards of the build never run on the server. Releases are published without hashes, one CI action is pinned to a branch. The update check accepts only pinned signer certificates and the renewal is not planned; the comment next to the pin has day and month swapped. Two stray files are tracked in the repository root." Expected: "A Release x64 leg and the guards; CI actions pinned by commit SHA; SHA-256 of every release asset published in the release notes; `backlog/RELEASE.md` has a dated renewal step; the comment is correct; the admin guide documents the exact AppLocker/WDAC publisher rule and what changes at renewal; both stray files are removed after a check that nothing uses them, and `.gitignore` covers stray object files in the root."

## Clarifications

### Maintainer decisions

- "This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)" - binding
- "Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)" - not followed (procedure) as an item decision; the same limits apply through the maintainer's `CLAUDE.local.md`
- "The run does the technical part (CI on every push to main with a Release x64 leg, the guards of build.cmd and saltests, pinned actions, published hashes) and may write the certificate renewal steps into `backlog/RELEASE.md`; what only the maintainer can do (buying the certificate, GitHub settings, attestations that need his account) becomes lines of the release checklist, never a stop (2026-12-20)" - binding

### Session 2026-12-23 (autonomous run)

- Q: Do the Win32 leg and "every warning is an error" stay? → A: no; measured, both fail on `main` today (Win32 does not compile the core, x64 stops at 78 warnings), the product is x64 only, and the check must do what the maintainer's build does (autonomous run: conservative - a check that is always red checks nothing)
- Q: May a newer push to `main` cancel the running check of an older one? → A: no, only a newer push to the same pull request (autonomous run: item - "a run on every push to `main`")
- Q: What builds on the server? → A: the same command as on the maintainer's machine, `build.cmd`, so its guards run there and no second list of them exists (autonomous run: item)
- Q: How do hashes get into the release text, when they exist only after the build? → A: a command makes the text to publish from the prepared notes and the finished files; the tracked notes stay as prepared (autonomous run: conservative)
- Q: Does the update check start asking for certificate revocation? → A: no; it stays as decided in feature 420, and the consequence is documented (autonomous run: rule - new network communication is the maintainer's)
- Q: Are pins moved to SHA-256, and are bit-identical builds introduced? → A: no; the item calls both optional, the second is the open item `builds-not-bit-reproducible` (autonomous run: conservative)
- Q: Where is the publisher rule written, when no administrator guide exists? → A: in `architecture/13-enterprise-readiness.md`, the source of the planned guide; its home is the open decision `enterprise-decide-admin-guide-home` (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Every change is checked on the server (Priority: P1)

The maintainer pushes to `main` or somebody opens a pull request. The server builds what ships, runs the build's guards and the unit checks, and shows a failure.

**Why this priority**: today no check runs at all, and the existing one could not pass.

**Independent Test**: run the commands of the check in a fresh clone; break a guard, a unit check and the compilation in turn.

**Acceptance Scenarios**:

1. **Given** a push to `main`, **When** the server receives it, **Then** a Debug build with the unit checks and a complete Release x64 build run.
2. **Given** a source that violates a guard, **When** the check runs, **Then** it fails and names the violation.
3. **Given** a failing unit check, **When** the check runs, **Then** it fails.
4. **Given** two quick pushes to `main`, **When** the second arrives, **Then** the check of the first still finishes.

### User Story 2 - The checks run known code (Priority: P2)

Every outside action is fixed to one commit, and an unpinned one cannot return unnoticed.

**Independent Test**: change one pin to a tag or a branch; the build refuses it.

**Acceptance Scenarios**:

1. **Given** the workflows, **When** they are listed, **Then** every action is named by a full commit SHA with its version beside it.
2. **Given** an action named by tag or branch, **When** the build runs, **Then** it fails and names file and line.
3. **Given** a newer version of an action, **When** it is published, **Then** an update is proposed.

### User Story 3 - A download can be verified (Priority: P2)

A user or administrator compares the SHA-256 in the release text with the downloaded file.

**Independent Test**: make the release text of the published 0.6.1 from the archived files and compare the hashes with those GitHub reports.

**Acceptance Scenarios**:

1. **Given** the finished release files, **When** the release text is made, **Then** it holds the prepared notes and the SHA-256 of both files.
2. **Given** a missing or unsigned file, **When** the text is requested, **Then** it is refused and nothing is written.

### User Story 4 - The certificate is renewed without breaking updates (Priority: P2)

The maintainer finds dated steps, and an administrator finds the exact publisher rule and what a renewal changes.

**Acceptance Scenarios**:

1. **Given** `backlog/RELEASE.md`, **When** the maintainer reads it, **Then** it says by which date to order the certificate, ship its thumbprint and first sign with it, and what to do when a key is stolen.
2. **Given** the enterprise document, **When** an administrator reads it, **Then** the publisher values are those Windows reports for the released files.

### Edge Cases

- A pull request from a fork: a read-only token and no secret.
- The renewed certificate has another subject: rules by publisher change too.
- An action referenced from a folder of the repository has no commit to pin.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The check MUST run on every push to `main`, on every pull request and by hand.
- **FR-002**: It MUST build Debug x64 with all guards and run the unit checks; any failure MUST fail it.
- **FR-003**: It MUST make the complete unsigned Release x64 build.
- **FR-004**: A run for `main` MUST NOT be cancelled by a later push.
- **FR-005**: Every outside action in every workflow MUST be pinned by a full commit SHA with its version as a comment; every checkout MUST NOT keep credentials.
- **FR-006**: The build MUST refuse a violation of FR-005.
- **FR-007**: Updates of the pins MUST be proposed automatically.
- **FR-008**: One command MUST produce the text of the GitHub release with the SHA-256 of both files, and refuse when a file is missing or invalid; the release procedure MUST use it.
- **FR-009**: `backlog/RELEASE.md` MUST hold dated renewal steps and the procedure for a stolen key, including that revocation does not reach installed copies.
- **FR-010**: The comment next to the pinned certificate MUST state the certificate's real end date.
- **FR-011**: The exact AppLocker and App Control publisher values and the effect of a renewal MUST be documented as measured.
- **FR-012**: `True` and `probe.obj` MUST be removed, and stray object files in the root ignored.
- **FR-013**: What only the maintainer can do MUST be lines of the release checklist.

## Success Criteria *(mandatory)*

- **SC-001**: In a fresh clone, 100 % of the commands of the check succeed on `main`; before, 0 of 2 did.
- **SC-002**: A broken guard, a broken unit check and an unpinned action each fail the check (3 of 3).
- **SC-003**: 0 unpinned actions (10 before).
- **SC-004**: For 0.6.1 the produced hashes equal those GitHub reports for both files.
- **SC-005**: The certificate dates in all documents equal those of the certificate.

## Assumptions

- Assumption (autonomous run): nothing is pushed by the run, so the first real run on GitHub is a check owed to the maintainer.
- Build attestations need a build on the server with cloud signing; they stay with the maintainer.
