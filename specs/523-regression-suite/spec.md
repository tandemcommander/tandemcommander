# Feature Specification: Repeatable test of long paths and Unicode names in the running program

**Feature Branch**: `523-regression-suite`
**Created**: 2026-12-21
**Status**: Draft
**Input**: User description: "Backlog item long-path-and-unicode-regression-suite - implement exactly what it describes." From backlog item long-path-and-unicode-regression-suite.

## Clarifications

### Session 2026-12-21

### Maintainer decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - not followed (procedure): it governs how a run works (splitting and stopping), not what is built; the run keeps it anyway, as stop-rules §3 row 5 and the batch's local rules say the same.
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): it sets the run's stop limits, not the product; the run applies the same limits because the batch's local instructions of 2026-12-20 give them.

### Choices of the run

- Q: Where does the suite live and how is it started? → A: a new folder `tools/regression/` with one host command `run-regression.ps1` (PowerShell, `--help`-style help through `Get-Help`), its in-sandbox parts, the test-data generator and a README (autonomous run: conservative - a tool of the repository, not a product file, nothing shipped).
- Q: Which build does it test? → A: a Release tree (default `build\tandemcommander\Release_x64`, any tree through `-Build`): Windows Sandbox has no debug runtime (feature 464 trap) (autonomous run: rule).
- Q: What counts as a crash? → A: the program's process ended during or at the end of a test other than by the suite's own close, the program stopped answering, a "bug report" / run-time window of the program appeared, a new bug report file of the program, a Windows Error Reporting dump, or an Application-log event (Application Error, Application Hang, Windows Error Reporting) naming the program's executable - each fails the test on its own (autonomous run: item, *Expected* and *Evidence*).
- Q: Does a refusal with a message count as a pass when items are missing on the disk? → A: no - the disk decides; a missing item fails the test whatever the program said; the message is recorded (autonomous run: item, *Approach* "verify results on the disk, not by the absence of a message").
- Q: Is the run added to the release steps? → A: no; a `decision` item asks the maintainer (autonomous run: item, *Approach*).
- Q: Which tests of the attached driver are kept? → A: the ten operations the item names (browse - with the walk down a long chain and the command line -, copy, move, delete - including the Recycle Bin -, rename, find, view, compare, pack, unpack - including browsing a ZIP); the attachment's other groups (configuration persistence, startup time, 20,000-file folder, external editor, shortcut target, fcremote, Save dialog, paste) are left out (autonomous run: conservative - the item's scope).
- Q: How is a failure the program has by design (a documented limit with an open backlog item) shown, so the suite is not permanently red and nothing is hidden? → A: such a row is `KNOWN` with the backlog slug that owns the limit, listed in the summary next to PASS / FAIL; the exit code counts FAIL rows only; a `KNOWN` entry matches one test id in one state set and only that failure text, so any other failure of the row stays FAIL; crashes are never `KNOWN` (autonomous run: recommended - the usual expected-failure practice, the list lives in the repository and is reviewed).
- Q: How long may one test wait for the program? → A: an operation up to 10 minutes (copying the 32,000-character tree), a dialog up to 10 s to appear, a viewer up to 15 s; a test over its limit is FAIL with `timeout` (autonomous run: conservative).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - One command before a release finds crashes and lost files (Priority: P1)

The maintainer (or a run of the backlog loop) starts one command with a Release build of the program.
The command prepares test names and paths, runs the main operations of the program over them in an
isolated Windows Sandbox and reports, test by test, PASS or FAIL with the reason. Nothing on the
maintainer's desktop, registry or clipboard changes.

**Why this priority**: this is the item: a regression or crash with long or foreign names must not
be found by chance.

**Independent Test**: run the command with the current Release build; it ends with a summary of
rows and an exit code equal to the number of failed rows; the output folder holds per-state results,
the event log and any dumps.

**Acceptance Scenarios**:

1. **Given** a Release build, **When** the command runs, **Then** browse, copy, move, delete, rename, find, view, compare, pack and unpack each run over the prepared names (accented, Chinese, emoji, decomposed, unpaired surrogate) and paths (259, 260, 300, 1,000, 32,000 characters) and each row says PASS or FAIL with facts.
2. **Given** the command finished, **When** the maintainer opens the output folder, **Then** the Application event log of each state and every crash dump and bug report written in the sandbox are there, outside the sandbox.
3. **Given** the maintainer's own Tandem Commander runs on the host, **When** the command runs, **Then** the maintainer's configuration, clipboard and desktop are untouched (the sandbox has its own registry, clipboard and session).

---

### User Story 2 - A crash is never reported as passed (Priority: P1)

The fork-comparison driver of 2026-12-20 reported a test that had crashed the program as passed. The
suite must fail a row when the program ends, stops answering, shows its crash window, writes a bug
report or dump, or when the Application log of the sandbox records a crash of the program - also
when the crash happens while the suite closes a window or the program after the operation.

**Why this priority**: a suite that hides crashes is worse than none.

**Independent Test**: run the suite against the 0.6.1 build (which still has the crash fixed by
feature 515): the view row of the 32,000-character path fails with the crash named; the same row
passes with the current build.

**Acceptance Scenarios**:

1. **Given** the 0.6.1 build, **When** the view test of the long-line file runs, **Then** the row is FAIL and names the crash (process ended / event / dump).
2. **Given** the current build, **When** the same test runs, **Then** the row is PASS.

---

### User Story 3 - The same tests in four Windows states (Priority: P2)

The command runs the whole set in four states of the sandbox: `LongPathsEnabled` 1 and 0, each under
code page 1250 and under "Beta: Use Unicode UTF-8" (code page 65001), every code page with a restart
of the sandbox after it is set, as feature 464 measured that GDI decodes with the code page of the boot.

**Why this priority**: the program must behave the same in all four; the earlier suite ran only under 1250.

**Independent Test**: the summary lists every row once per state, and each state's results record
the code page and `LongPathsEnabled` the program saw.

**Acceptance Scenarios**:

1. **Given** the command with default options, **When** it ends, **Then** results exist for the four states, each stating the measured ACP and `LongPathsEnabled`.
2. **Given** `-States` naming one state, **When** the command runs, **Then** only that state runs.

---

### Edge Cases

- A name with an unpaired surrogate cannot be written to a UTF-8 text file: the manifest stores names in an escaped form and the verification compares UTF-16 units.
- The 32,000-character path is close to the Windows limit: the generator builds it through `\\?\` paths; the suite reaches it by walking down from a short start folder (the command line refuses a start path over `MAX_PATH`, feature 515).
- The Recycle Bin cannot hold some long items: the program asks before deleting them permanently (feature 518); the suite answers Yes and checks the disk.
- An operation that opens no dialog, a dialog the suite does not know, or a hang: the row times out, the dialog is recorded with a capture, and the row fails.
- Windows Sandbox already runs (only one instance is possible) or is not installed: the command refuses with a clear message and exit code, changing nothing.
- The sandbox does not become ready or does not come back after a restart: the command reports the state as not run (FAIL) and stops the sandbox.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: One host command MUST run the whole suite: start an isolated Windows Sandbox (no network, no clipboard or printer redirection), map the build read-only and an output folder writable, run the states, collect the results and stop the sandbox.
- **FR-002**: The suite MUST generate its test data inside the sandbox: names with accented letters, Chinese, emoji (surrogate pairs), decomposed (NFD) forms and an unpaired surrogate; files whose full paths have 259, 260, 300, 1,000 and 32,000 characters; folders over 260 characters; content for find and view; ZIP archives with such names; and a manifest of every item (kind, size, hash).
- **FR-003**: The suite MUST run, through the program's own commands, the operations browse, copy, move, delete, rename, find, view, compare, pack and unpack over those names and paths.
- **FR-004**: Each test MUST fail when the program's process ended other than by the suite's own close, when it stopped answering, when a crash or run-time error window of the program appeared, when a new bug report or crash dump was written, or when the sandbox's Application log holds a crash or hang event of the program - checked after the program has been closed at the end of the test, so a crash at the close counts.
- **FR-005**: A test with a disk outcome MUST fail when an expected item is missing, has another size or content, or an unexpected item appears (a mangled name); a message of the program does not turn a missing item into a pass.
- **FR-006**: The command MUST run four states by default - `LongPathsEnabled` 1 and 0 under code page 1250, and the same under code page 65001 - restarting the sandbox after each code-page change, and MUST record the code page and `LongPathsEnabled` measured in each state.
- **FR-007**: The command MUST keep outside the sandbox: per-state result files (one line per test with PASS/FAIL and facts), the suite's log, captures of unexpected dialogs, the Application event log of each state, crash dumps and the program's bug reports.
- **FR-008**: The command MUST end with a summary of passed and failed rows per state and an exit code equal to the number of failed rows (and a distinct non-zero code when it could not run at all).
- **FR-009**: The command MUST NOT change the host: no host registry, clipboard or desktop change; the sandbox session runs on a hidden desktop; when a sandbox already runs the command refuses.
- **FR-010**: The command MUST allow choosing states and tests (`-States`, `-Tests`) and the build (`-Build`), so a single failing row can be repeated.
- **FR-012**: A failure the program has by design and that an open backlog item owns MAY be listed as known (test id, states, failure text, owning slug); the row is then `KNOWN`, shown in the summary, not counted in the exit code; a crash (FR-004) is never known.
- **FR-011**: The suite's parts MUST be documented (README: what it tests, how to run, what fails a test, how long it takes, how to read the results) and be pure ASCII or UTF-8 with BOM like the rest of the repository.

### Key Entities

- **State**: a combination of code page (1250 / 65001) and `LongPathsEnabled` (1 / 0) in which every test runs.
- **Test row**: one operation over one data group in one state; verdict PASS / FAIL / KNOWN, facts, crash evidence, disk verification summary.
- **Manifest**: the list of generated items (relative path in escaped form, kind, size, SHA-256) used to verify results on the disk.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: One command, started with a build folder, produces results for all ten operations in all four states without any further input.
- **SC-002**: Against the 0.6.1 build the row that reproduces the 515 crash fails, naming the crash; against the current build it passes (negative control).
- **SC-003**: Every test that leaves items missing on the disk fails, shown by a deliberately broken verification input (a manifest with an extra item) that turns the row to FAIL.
- **SC-004**: The host is unchanged after a run: the maintainer's registry key, clipboard and visible desktop are the same before and after.
- **SC-005**: A full run of the four states finishes within two hours on the maintainer's machine.

## Assumptions

- Assumption (autonomous run): Windows Sandbox and its `wsb` command line are available on the machine that runs the suite (Windows 11 Pro / Enterprise with the feature on); without it the command refuses.
- Assumption (autonomous run): the suite tests a Release tree as built by `build.cmd full release` (or an unpacked portable ZIP); a Debug tree does not start in the sandbox.
- Assumption (autonomous run): failures the suite finds in the program at HEAD are findings of this feature: severity 5 or less are fixed here, 6 or more become Inbox items; the suite is not weakened to hide them.
- Assumption (autonomous run): the run is not added to the release steps (`backlog/RELEASE.md`); a `decision` item asks the maintainer.
- Assumption (autonomous run): the attached driver is input, rewritten in English and fixed (its native helper file was not attached; its verdict ignored crash events).
