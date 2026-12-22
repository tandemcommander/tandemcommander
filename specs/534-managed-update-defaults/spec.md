# Feature Specification: Update defaults of managed installations and no downgrade over a newer version

**Feature Branch**: `534-managed-update-defaults`
**Created**: 2026-12-22
**Status**: Draft
**Input**: From backlog item enterprise-decide-update-defaults-and-support-window. "The default update level downloads the installer and offers *Install Now*, also to standard users of a per-machine install, who cannot pass the UAC prompt, and to every session of a multi-session (RDS) host. The installer also lets an older version replace a newer one silently." Expected: "A per-machine install used by a non-administrator, and any install on a multi-session host, defaults to notify only: the program says that a new version exists and offers no download or *Install Now*. An MSI install never updates itself (when the program is installed from an MSI; if there is no MSI yet, the rule is written where the MSI work will find it). The installer refuses a silent downgrade; an older version is installed only after an uninstall. An administrator's policy still overrides the default; per-user installs behave as today. `architecture/13-enterprise-readiness.md` and the admin documentation state the defaults."

## Clarifications

### Maintainer decisions

- "Option A: notify only for per-machine installs used by a non-administrator and on multi-session hosts; MSI installs never update themselves; the latest MINOR version is supported and the previous MINOR gets serious security fixes for 30 days; a downgrade only by uninstall and install (2026-12-21)" - binding
- "This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)" - binding
- "Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)" - not followed (procedure) as an item decision; the same limits apply through the maintainer's `CLAUDE.local.md`

### Session 2026-12-22 (autonomous run)

- Q: Does "offers no download" include the browser *Download* of the notification and the About box? → A: yes; both offer the release notes instead (autonomous run: item - *Expected* says "offers no download or Install Now"; the user cannot run what the browser would download)
- Q: May a user of such an installation raise the level, or does a level stored earlier count? → A: no; the choice is disabled and the stored value is kept and shown, as for a copy not installed by the installer (autonomous run: item - only an administrator's policy overrides)
- Q: Who is an administrator? → A: a user whose account is a member of the local Administrators group, also while the program runs without elevation (autonomous run: conservative - such users confirm the prompt themselves today)
- Q: What if membership cannot be read? → A: notify only (autonomous run: conservative - refuse rather than guess)
- Q: What is a multi-session host? → A: Windows that allows several users to work at once: a server with the Remote Desktop Session Host role and Windows Enterprise multi-session; not a server with only the two administrative sessions (autonomous run: conservative)
- Q: Is only a silent downgrade refused? → A: no, every run of an older installer over a newer version; silently with an exit code and a log line, otherwise with a message (autonomous run: item - "an older version is installed only after an uninstall")
- Q: An uninstall entry of a newer version whose program is gone? → A: the older version installs; there is nothing to downgrade and nothing to uninstall with (autonomous run: conservative - no dead end)
- Q: An all-users and a per-user installation side by side? → A: each is compared only with the installation of its own kind; they are separate copies (autonomous run: rule - `specs/447-installer-silent-simple/contracts/installer-command-line.md`)
- Q: Does `PRIVACY.md` change? → A: yes, only to say where the program now downloads nothing; the decision states exactly this behaviour (autonomous run: rule - `CLAUDE.md`, the privacy statement moves with the network behaviour)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A standard user of a managed computer (Priority: P1)

A user without administrator rights uses an all-users installation. A new version is published. The program says so and that the administrator of the computer installs it. Nothing is downloaded, and nothing is offered that ends in a password prompt the user cannot answer.

**Why this priority**: it is the default experience in every company deployment today.

**Independent Test**: an all-users installation with a simulated standard user and a published newer version.

**Acceptance Scenarios**:

1. **Given** the default level, **When** the start-up check finds a newer version, **Then** the notification appears without *Install Now*, *Download & Install* and *Download*, and no installer is downloaded.
2. **Given** a stored level "install automatically", **When** the check finds a newer version, **Then** the same happens, and the stored level is not changed.
3. **Given** an update planned earlier, **When** the program starts, **Then** it is not installed.
4. **Given** the settings page and the notification, **When** the user looks at the level, **Then** it is disabled.
5. **Given** the About box and a known newer version, **When** it opens, **Then** it links the release notes, not the installer.

### User Story 2 - A multi-session host (Priority: P1)

On a Remote Desktop host no session downloads or installs an update, whoever uses it and however the program is installed.

**Independent Test**: as story 1 with a simulated multi-session host and an administrator, for both kinds of installation.

**Acceptance Scenarios**:

1. **Given** a multi-session host, **When** a newer version is found, **Then** every user, also an administrator, gets the notify-only window.

### User Story 3 - No downgrade over a newer version (Priority: P1)

An old deployment package or an old download is started where a newer version is installed. The newer version stays.

**Independent Test**: installers of two versions, run silently and interactively.

**Acceptance Scenarios**:

1. **Given** 0.10.0 is installed, **When** 0.9.0 is installed silently, **Then** nothing changes, no window waits, and the exit code is not 0.
2. **Given** the same, **When** 0.9.0 is started by hand, **Then** a message in the installer's language names both versions and says to uninstall first.
3. **Given** the newer version was uninstalled, **When** 0.9.0 is installed, **Then** it installs.
4. **Given** the same or an older version is installed, **When** the installer runs, **Then** it updates as before.

### User Story 4 - An administrator reads the defaults (Priority: P2)

**Acceptance Scenarios**:

1. **Given** the project's documentation, **When** an administrator looks for updates, **Then** it says when the program only notifies, that a downgrade needs an uninstall, its exit code, and which versions get security fixes.
2. **Given** the MSI and policy work of later features, **When** it starts, **Then** the rules for an MSI installation and for a policy are written in the enterprise analysis and next to the decision in the code.

### Edge Cases

- An administrator of an all-users installation and a per-user installation on an ordinary PC behave as today.
- The portable edition and unpacked copies behave as today.
- Leftover downloads of an installation that became notify only are removed once the installed version has reached them.
- The update test mode offers no installation there either.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: An all-users installation used by a non-administrator MUST be notify only.
- **FR-002**: Any installation on a multi-session host MUST be notify only.
- **FR-003**: A notify-only installation MUST NOT download, offer, plan or start an installer, at any stored level, from any route (start-up, Help, About, settings, notification, test mode, a plan made earlier).
- **FR-004**: Its notification MUST name the new version, say that the computer's administrator installs it, and link the release notes.
- **FR-005**: The level choice MUST be disabled there and the stored level kept.
- **FR-006**: The installer MUST refuse to replace a newer version of the same kind of installation, silent or not, before anything is changed, with a non-zero exit code and a log line; a silent run MUST show no window.
- **FR-007**: The interactive refusal MUST be shown in each of the installer's languages.
- **FR-008**: An MSI installation never updates itself: the rule MUST be recorded where the MSI work reads it. The notify-only decision MUST be one place that a policy can override.
- **FR-009**: Administrators of all-users installations and per-user installations on other systems MUST see no change.
- **FR-010**: The administrator documentation, the enterprise analysis, the manual pages and the privacy statement MUST state the defaults.

## Success Criteria *(mandatory)*

- **SC-001**: In every simulated managed case, 0 installer downloads and 0 installer starts.
- **SC-002**: 0 of the silent and interactive downgrade runs change the installed version.
- **SC-003**: The existing checks of the update feature for ordinary installations pass unchanged.

## Assumptions

- Assumption (autonomous run): no policy layer exists yet (`policy-layer-foundation`), so "a policy overrides the default" is delivered as the single decision place and the written rule; the policy itself is the open item `policy-update-check-and-install`.
- Assumption (autonomous run): installers already published (up to 0.6.1) do not know the rule and can still replace a newer version.
- The support window of the decision was written into `SECURITY.md` by feature 533; this feature links it.
