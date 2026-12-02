# Feature Specification: A straightforward installer without the licence and AI-disclaimer pages, with a simple unattended install

**Feature Branch**: `447-installer-silent-simple`
**Created**: 2026-12-02
**Status**: Draft
**Input**: User description: "Analyzuj, prover a naplanuj upravu Inno Setup instalatoru tak dle kontextu, ze odstranime zcela zobrazeni a odsouhlaseni GPL licence a AI disclaimeru. Iinstalace tak bude v podstate velmi primocara a melo by jit velmi jednoduse spustit instalaci tichou / tedy s nejakym parametrem, ktery nainstaluje program zcela automaticky. V pripade tiche instalace na novem PC se tedy program asi nainstaluje v user rezimu (ne admin). V pripade, ze by tichou instalaci spustit admin, tak by se asi nainstalovala v admin rezimu. To prover a priprav do faze clarify pripadne dotazy na doreseni."

## Clarifications

### Session 2026-12-02

- Q: Which install mode does the installer use when no mode is chosen (no mode parameter, no previous installation, no interactive choice)? → A: keep the administrative (per-machine) default as today. A fully unattended install is `/VERYSILENT /ALLUSERS` from an elevated session or `/VERYSILENT /CURRENTUSER` from any session (no UAC); a silent run without a mode parameter from a normal session asks for elevation (UAC), which is documented. No change to the winget manifest or `PRIVACY.md` is needed for the mode. (maintainer)
- Q: How far is the rest of the wizard simplified? → A: remove the licence and disclaimer pages **and** the "Ready to Install" page; the install-mode choice, the destination folder (fresh installs only, as today) and the additional-tasks page (desktop icon) stay; the last page before the installation carries the localized *Install* button. (maintainer)
- Q: Is a per-user winget entry added in this feature? → A: no - out of scope; winget is only kept working with the installer as it is (the backlog item `winget-per-user-scope-entry` stays separate). (maintainer)
- Q: What does the installer do when a silent run names the opposite mode of an existing installation (e.g. `/CURRENTUSER` where Tandem Commander is installed for all users)? → A: Inno Setup's behaviour stays - an explicit mode switch makes a separate installation in that mode; no custom refusal or redirection. The documentation says that an update is run without a mode switch (the installer then keeps the existing installation's mode). (maintainer)

## Verified before writing (measured on the tree at `e51a781e` and the Inno Setup 7 documentation shipped with the compiler)

The maintainer's premise has two parts. Each was checked:

- **"Remove the licence and disclaimer pages"**: confirmed possible and self-contained. The licence page exists only because the installer script names a licence file; the AI disclaimer page is the only custom wizard page and its only localized strings. Nothing else in the repository depends on either page: no probe, check script, test or `PRIVACY.md` claim refers to them; `tools/winget/README.md` describes the disclaimer page in two places (history and the "no disclaimer page" test note). The GPL is not lost to the user: since feature 441 the installer copies `LICENSE.txt`, the third-party notice and every licence text into the installation folder, which is what GPLv2 §1 asks of a distributor (a copy of the licence along with the program); GPLv2 does not require the user to accept it in order to install or run (§5). `README.md` already states, in two paragraphs, that the product is developed with agentic AI.
- **"A silent install on a new PC installs per user; started by an administrator it installs per machine"**: **refuted for the installer as it is, and not available as such in Inno Setup.**
  - Today the installer's default is the *administrative* install mode (per machine, `Program Files`), with the user's choice of mode allowed (interactive dialog and the `/ALLUSERS` / `/CURRENTUSER` switches, feature 072). A silent install started without a mode switch from a normal (non-elevated) session therefore **asks for elevation (UAC)** and, when granted, installs per machine; it is not fully unattended. Started elevated it installs per machine without a prompt. `/CURRENTUSER` installs per user without elevation (measured in feature 072).
  - Inno Setup offers exactly two defaults: *administrative* (always elevate) or *lowest* (never elevate, **always per user even when started by an administrator / elevated**). There is no built-in "per machine when elevated, per user otherwise". A per-machine install from a *lowest* default needs `/ALLUSERS` (or the interactive dialog's choice).
  - Whatever the default, an update of an existing installation keeps that installation's mode (the installer looks for the previous installation and uses its mode without asking). Every installation made by 0.1.0–0.4.0 without a switch is per machine, so their updates stay per machine.
- **Other consumers of the installer's defaults** (must keep working):
  - The in-app update (features 420–422) starts the installer silently and always passes the mode explicitly (`/ALLUSERS` when the program's uninstall entry is in the machine registry, `/CURRENTUSER` when in the user's), so a change of the default does not change it.
  - The winget manifest declares **one** installer, `Scope: machine`, **with no switch**, relying on the installer's administrative default. If the default became per user, a winget install would land per user while the catalogue claims per machine, unless the manifest passes `/ALLUSERS`. (Moot after clarification: the default stays per machine, so the manifest stays as it is.) Adding a per-user winget entry is a separate open backlog item (`winget-per-user-scope-entry`, "prove it in Windows Sandbox first").

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Install without reading and accepting legal pages (Priority: P1)

A user runs the installer interactively. They are no longer shown the GPL licence page with its "I accept" choice, nor the AI disclaimer page with its mandatory checkbox. The wizard goes straight from start to the remaining steps and installs the program.

**Why this priority**: this is the change the maintainer asked for; it shortens every interactive installation and removes a page whose mandatory checkbox once broke every unattended install (feature 072).

**Independent Test**: run the interactive installer on a clean machine and an upgrade over 0.4.0; count the pages; confirm that no licence or disclaimer page appears and that the installation folder still contains the licence texts.

**Acceptance Scenarios**:

1. **Given** a machine without Tandem Commander, **When** the user runs the installer interactively in any of its eight languages, **Then** no licence-agreement page and no disclaimer page is shown, and no step asks the user to accept anything.
2. **Given** any completed installation, **When** the user opens the installation folder, **Then** `LICENSE.txt`, `doc\third_party.txt` and the `doc\license` texts are there, exactly as with 0.4.0.
3. **Given** an existing 0.4.0 installation, **When** the user upgrades interactively, **Then** the upgrade completes without the two pages and the installation stays in its folder and mode.

---

### User Story 2 - Install fully unattended with one documented parameter (Priority: P1)

An administrator, a deployment script or a power user installs Tandem Commander without any interaction by running the installer with a documented set of parameters. The installer shows no wizard and no message box, needs no answer, does not start the program afterwards, and reports success through its exit code.

**Why this priority**: the second half of the request - "start the installation silently with a parameter that installs the program completely automatically".

**Independent Test**: run the installer with the documented unattended parameters from (a) an elevated shell and (b) a normal shell, on a clean machine and over an existing installation; check exit code 0, the log line "Installation process succeeded", the installation folder, the uninstall entry, and that nothing waited for input.

**Acceptance Scenarios**:

1. **Given** a clean machine and the documented unattended command line for the per-user mode, **When** a normal (non-elevated) user runs it, **Then** the program is installed for that user without any window, prompt or elevation request and the installer exits with code 0.
2. **Given** a clean machine and the documented unattended command line for the per-machine mode, **When** it is run from an elevated session, **Then** the program is installed for all users without any window or prompt and the installer exits with code 0.
3. **Given** an existing installation in either mode, **When** the unattended command line is run without a mode parameter, **Then** the existing installation is updated in its own mode and folder.
4. **Given** the documented unattended command line, **When** the installation fails (for example a file in use that cannot be closed), **Then** the installer exits with a non-zero code and leaves no half-installed state (rollback), as today.

---

### User Story 3 - The default install mode stays per machine and is documented (Priority: P2)

When neither the user nor the command line chooses the mode, the installer keeps today's per-machine default. The documentation says plainly which command line installs per user without any prompt and which installs per machine, and that a silent run without a mode parameter from a normal session asks for elevation.

**Why this priority**: it decides what an unattended install without a mode parameter does; keeping it unchanged keeps winget, the in-app update and `PRIVACY.md` valid as they are.

**Independent Test**: run the installer silently without a mode parameter from an elevated session on a clean machine (installs per machine, no prompt); from a normal session (UAC prompt appears - recorded, not answered on the hidden desktop); with `/CURRENTUSER` from a normal session (per user, no prompt).

**Acceptance Scenarios**:

1. **Given** a clean machine, **When** the installer runs silently without a mode parameter from an elevated session, **Then** it installs per machine without any prompt, exactly as with 0.4.0.
2. **Given** a clean machine, **When** it runs silently with `/CURRENTUSER` from a normal session, **Then** it installs per user without elevation or any prompt.
3. **Given** an interactive run on a clean machine, **When** the wizard starts, **Then** the user can still choose between "for me only" and "for all users".

---

### User Story 4 - winget keeps installing and upgrading correctly (Priority: P2)

`winget install tandemcommander` and `winget upgrade tandemcommander` keep working and install in the scope the catalogue declares.

**Why this priority**: winget is the product's published distribution channel; its validation pipeline rejects a package whose silent install misbehaves (072).

**Independent Test**: generate the manifests for the new installer with `tools/winget/publish.ps1` (dry run, local file) and run the README's pre-submission silent-install check; the catalogue's sandbox test (`SandboxTest.ps1`) is optional and, needing Windows Sandbox, may be a person's step.

**Acceptance Scenarios**:

1. **Given** the generated manifests, **When** winget installs the package with its declared scope, **Then** the program lands in that scope and winget finds it afterwards (list / upgrade / uninstall).
2. **Given** a machine with a per-machine installation from 0.4.0, **When** `winget upgrade` runs, **Then** the installation is upgraded in place, per machine.

### Edge Cases

- A silent run with a mode switch **opposite** to an existing installation (e.g. `/CURRENTUSER` over a per-machine installation) creates a separate installation in that mode; the installer adds no check of its own (Inno Setup's behaviour, clarified). The plan measures that the switch indeed wins over the previous installation's mode and records the result.
- A machine that has **both** a per-user and a per-machine installation: an update without a mode parameter updates the one Inno Setup's previous-installation lookup finds; the plan measures which one and the documentation names it; such a run never creates a third installation.
- A silent run without a mode parameter from a **normal** session: the per-machine default needs elevation, so the UAC prompt appears; it is documented that such a run is not fully unattended and that `/CURRENTUSER` (or an elevated session with `/ALLUSERS`) is the unattended form.
- Without the "Ready to Install" page the last page before the installation must not read *Next*: Inno Setup does not relabel it by itself. On a fresh install and on an upgrade (where the folder page is skipped) that last page is the additional-tasks page; its button reads the localized *Install* in all eight languages. If no wizard page at all is shown before it, Inno Setup shows the Ready page anyway (documented behaviour), which is acceptable.
- A silent run from an **elevated** session in the per-user mode installs into the elevated account's profile. When "elevated" means another account (over-the-shoulder UAC with a different administrator's credentials), the program ends up in that account's profile, not the logged-on user's. This is the reason winget's validation failed the per-user entry (winget-pkgs issue 72224) and must be stated in the documentation.
- The **in-app update** of an existing installation (always passes the mode explicitly) must behave exactly as with 0.4.0.
- The **portable edition** is not built by the installer and is not affected.
- A per-user installation started from an elevated session: Inno Setup then marks the uninstaller as requiring administrator rights; acceptable, but documented.
- `/SUPPRESSMSGBOXES` answers "Abort" to a file-in-use situation; the Restart Manager closing of the running program (080, 088, 118) must still be what avoids that.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The installer MUST NOT show a licence-agreement page and MUST NOT require the user to accept the licence in any mode (interactive, silent, very silent), in any of its eight languages.
- **FR-002**: The installer MUST NOT show the AI disclaimer page or its acceptance checkbox; the disclaimer's localized strings are removed with it.
- **FR-003**: The installer MUST keep installing the licence texts (`LICENSE.txt`, the third-party notice and every licence it refers to) into the installation folder and the uninstaller MUST keep removing them (feature 441; `tools/check_licence_files.py` keeps passing).
- **FR-004**: The installer MUST support a fully unattended installation: with the documented parameters it shows no wizard page, no progress window (very silent) or only a progress window (silent), no message box and no question; it does not start the program afterwards; and its exit code tells success (0) from failure (non-zero) as Inno Setup documents.
- **FR-005**: The unattended command lines MUST be documented for the user (per-user and per-machine variant, with the log option), in a place a user finds: `README.md` and the release's changelog entry, plus the maintainer's `tools/winget/README.md`. The documentation MUST say that an update is run without a mode switch, and that a mode switch opposite to an existing installation creates a second, separate installation.
- **FR-006**: When no mode is chosen (no mode parameter, no previous installation, no interactive choice), the installer MUST keep today's default: the per-machine (administrative) mode, which asks for elevation when not already elevated. The documented unattended forms are `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER` (per user, no elevation, from the user's own session) and the same with `/ALLUSERS` from an elevated session (per machine).
- **FR-007**: An update of an existing installation without a mode parameter MUST keep that installation's mode and folder (no migration of existing per-machine installations to per-user).
- **FR-008**: The interactive installer MUST keep offering the choice "for me only" / "for all users" (the install-mode dialog that winget's switches depend on, `PrivilegesRequiredOverridesAllowed=dialog`, 072). The "Ready to Install" page MUST NOT be shown; the remaining wizard pages are the install-mode choice (fresh install), the destination folder (fresh install, as today), the additional-tasks page (desktop icon) and the finishing page. The last page before the installation MUST carry the localized *Install* button, not *Next*.
- **FR-009**: The in-app update (features 420–422) MUST keep installing updates in the installation's own mode with its current command line, unchanged.
- **FR-010**: The winget manifests MUST keep installing in the scope they declare (one `Scope: machine` entry, no switch); since the default mode does not change, the manifest template stays as it is. A per-user winget entry is out of scope (backlog item `winget-per-user-scope-entry`).
- **FR-011**: `PRIVACY.md` *Installing and uninstalling* MUST be checked in the same change; with the default mode unchanged nothing the installer writes or removes changes, so no claim is expected to change (the check is recorded).
- **FR-012**: The rationale comments that explain the removed page (feature 072's silent-install trap) MUST leave the installer script with the page; `tools/winget/README.md` MUST stop describing a disclaimer page as current behaviour (history may stay as history).
- **FR-013**: The change MUST be recorded as a user-visible change of the installer (constitution II: a deliberate, documented change of installer behaviour): under `## [Unreleased]` of `CHANGELOG.md` when the tree has that section; it has none (0.4.0 is tagged and versions are the maintainer's), so the entry text goes into `closing-report.md` with a step for the maintainer (`/tandem-backlog-implement` step 5, as 441 did).

### Key Entities

- **Install mode**: per user (no elevation, `%LOCALAPPDATA%\Programs\Tandem Commander`, uninstall entry under the user's registry) or per machine (elevation, `Program Files`, uninstall entry under the machine registry). Chosen by command-line parameter, interactive dialog, previous installation, or the default.
- **Unattended command line**: the documented parameter set that installs without interaction, in a per-user and a per-machine variant.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: An interactive fresh installation shows three fewer pages than with 0.4.0 (licence, disclaimer, Ready to Install) and needs zero "accept" actions.
- **SC-002**: The documented unattended command line completes with exit code 0 and no window needing input in 100% of the four measured cases: per-user from a normal session, per-machine from an elevated session, update of a per-user and of a per-machine 0.4.0 installation.
- **SC-003**: After any installation, the same set of licence texts is in the installation folder as with 0.4.0 (file-by-file comparison).
- **SC-004**: The pre-submission check of `tools/winget/README.md` (elevated `/VERYSILENT` install: exit code 0, "Installation process succeeded") passes on the new installer, and `publish.ps1` generates and validates the unchanged manifests against it (dry run, local file).
- **SC-005**: An in-app update of a per-machine and of a per-user installation behaves as with 0.4.0 (same mode, same folder, program restarted).

## Assumptions

- The AI-development disclosure stays where it already is - `README.md` (and the website); the installer carries none. No legal requirement for an install-time disclosure was found (the maintainer accepts this; not legal advice).
- GPLv2 compliance is met by the installed `LICENSE.txt` (feature 441); no acceptance step is required by the licence.
- `setup/license.txt` (the licence page's source) is no longer needed by the installer; whether it is deleted or kept as the GPL text for other uses is a plan decision (nothing else references it).
- "Silent" means Inno Setup's `/VERYSILENT` (no progress window) for deployment; `/SILENT` (progress window) stays available; both with `/SUPPRESSMSGBOXES /NORESTART` (`/SP-` is accepted but has no effect: the installer has no start-up prompt, so the documentation leaves it out).
- Real installs on a clean machine, the elevated cases and the winget sandbox test touch the maintainer's machine or need Windows Sandbox: they are measured on the hidden desktop / in a sandbox where possible, otherwise recorded as steps owed to a person (CLAUDE.md working method).
- Inno Setup 7 is the compiler (`build_setup.cmd` prefers it); its documentation was read for the facts above.
