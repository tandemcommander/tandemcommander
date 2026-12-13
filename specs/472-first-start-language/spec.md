# Feature Specification: First start without a matching language module starts in English, no blocking selector

**Feature Branch**: `472-first-start-language`
**Created**: 2026-12-13
**Status**: Draft
**Input**: User description: "Backlog item first-start-language-dialog-blocks-managed-profiles - implement exactly what it describes." From backlog item first-start-language-dialog-blocks-managed-profiles.

## Clarifications

### Session 2026-12-13

- Q: The item's *Expected* asks for "a machine default language (policy or HKLM preference) read before the user's locale". The product reads no policy of its own yet; the policy registry root and its semantics are an open maintainer decision (backlog item `enterprise-decide-policy-root-and-semantics`; `architecture/13-enterprise-readiness.md` §13 decision 3 - the root is a permanent identity customers' GPOs reference; §5.1 - never take a policy from the configuration root), and a new HKLM preference location is registry layout. Is it built here? → A: No. Both routes are maintainer-owned (stop-rules §1: *Stored data* - registry layout; *Recorded decisions*). The part is recorded as a deviation and an Inbox item that depends on the policy decision (stop-rules §2.14); the item's main point - no blocking selector - is built (autonomous run: rule).
- Q: When the Windows UI language has no module of its own, which module is used? → A: The same order the selector already pre-selects: a module of the exact UI language; else one of the same primary language (German - Austria → German); else English; else the first installed module. The selector is no longer opened at start-up (autonomous run: item - "starts in English silently"; the order is the existing `GetPreferredLanguageIndex` rule without its `exactMatch` refusal).
- Q: Should `config.reg` (the existing admin channel, imported after the language is chosen) be read before the language choice, so that its `Language` value applies already at the first start? → A: No, not in this feature: it changes the order of the start-up and the meaning of a documented file beyond what the item names in *Expected*; it is named in the Inbox item of the machine default as an option (autonomous run: conservative).
- Q: A remembered module that is gone shows the box "File ... was not found or is not valid language file" and then searched again with the selector. Is the box kept? → A: Yes; after it the start continues with the automatic choice above instead of the selector (autonomous run: conservative - the box is existing behaviour the item does not name).

- Q: Is the automatically chosen module remembered in the configuration like a module picked in the selector? → A: Yes, unchanged: the start-up stores the choice in the configuration as it did after the selector (saved with the configuration), so a persistent profile keeps it and a non-persistent one repeats the same silent choice (autonomous run: conservative - existing behaviour).

### Maintainer decisions

None (the item has no `## Decisions`).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A user with an unsupported Windows language gets the program, not a dialog (Priority: P1)

A user whose Windows display language has no shipped language module (Polish, Italian, Swedish, Japanese, Portuguese, Russian, Ukrainian, ...) starts Tandem Commander for the first time (or on a mandatory / non-persistent profile, at every logon).

**Why this priority**: This is the defect of the item. Measured at 2e6ac3b6: the program opens a modal "Select Language" window before its main window, and its *Exit* button ends the program; on non-persistent profiles this happens at every logon.

**Independent Test**: Start the program on a fresh profile with a UI language that has no module (a copy of the program without the module of this machine's language, or a Debug-only seam that supplies another UI language) and watch its windows.

**Acceptance Scenarios**:

1. **Given** a fresh profile and a Windows UI language without a shipped module (Polish), **When** the program starts, **Then** no language window appears, the main window opens and the English module is in use.
2. **Given** a fresh profile and Portuguese (Brazil) as the UI language, **When** the program starts, **Then** it starts in English without a question.
3. **Given** a copy of the program without the module of this machine's UI language, **When** it starts on a fresh profile, **Then** it starts in English without a question.

---

### User Story 2 - Users of shipped languages see no change (Priority: P1)

A user whose Windows language is shipped (exactly, or by its primary language such as German - Austria) or who already chose a language starts the program.

**Why this priority**: The change touches the start-up of every user; it must not change their language.

**Independent Test**: Same starts with Czech, German (Austria) and a stored German choice.

**Acceptance Scenarios**:

1. **Given** a fresh profile and Czech as the UI language, **When** the program starts, **Then** it uses the Czech module.
2. **Given** a fresh profile and German (Austria), **When** the program starts, **Then** it uses the German module.
3. **Given** a profile whose configuration names the German module, and Polish as the UI language, **When** the program starts, **Then** it uses German (a stored choice wins).

---

### User Story 3 - The language stays changeable (Priority: P2)

A user who started in English wants another installed language.

**Why this priority**: The silent choice must not take away the choice.

**Independent Test**: Options > Configuration > Languages still offers the installed modules (unchanged code path).

**Acceptance Scenarios**:

1. **Given** the program started in English by the automatic choice, **When** the user opens the Languages page of the configuration, **Then** every installed module can be chosen as before.

### Edge Cases

- The remembered module was removed: the existing "not found" box appears, then the program starts with the automatic choice (no selector).
- No English module installed (a reduced copy): the first installed module is used.
- No module at all: the existing "Unable to find any language file" error and exit (unchanged).
- A plug-in without the chosen language keeps its own existing selector for an alternative language (not touched).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: At start-up, when the configuration names no language module (or the named one cannot be loaded), the program MUST choose a module without asking: exact UI language, else same primary language, else English, else the first installed module.
- **FR-002**: The start-up MUST NOT open the language selector window; there MUST be no way the start-up language choice ends the program other than the existing "no language module at all" error.
- **FR-003**: A language stored in the configuration MUST keep precedence over the automatic choice (unchanged).
- **FR-003a**: The automatically chosen module MUST be stored in the configuration as a module chosen in the selector was (unchanged saving).
- **FR-004**: The language MUST stay changeable on the configuration's Languages page (unchanged).
- **FR-005**: The choice rule MUST be a pure rule with unit checks (exact, primary, English, first, empty list).
- **FR-006**: Debug builds MUST offer a probe seam that replaces the Windows UI language in this choice (an environment variable); Release builds MUST NOT read it.
- **FR-007**: A hidden-desktop probe MUST show the selector at HEAD (negative control) and its absence after the change, with an unsupported locale through the seam and through a copy without the machine's module.

### Key Entities

- **Language module**: an installed `.slg` file with its language identifier; one is chosen per start.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: On a fresh profile with an unsupported UI language, 0 windows appear before the main window and the main window opens (probe rows COPY, PL, PTBR).
- **SC-002**: Users of shipped languages and of a stored choice get the same module as before (probe rows CS, DEAT, KEPT: 3 of 3).
- **SC-003**: The choice rule passes all its unit checks.

## Assumptions

- Assumption (autonomous run): the machine default language (policy / HKLM preference) is a deviation by stop-rules §2.14 - it waits on the maintainer's policy-root decision and becomes an Inbox item (`leftover:472`).
- Assumption (autonomous run): the probe runs on the portable Debug edition (its own settings file under the copy) when an installed copy runs on the machine - the start-up language code is the same for both editions; an installed-edition run (HKCU backed up and restored) is possible when no copy runs.
- No UI string, dialog, configuration value, registry location, network use or plug-in interface changes; `PRIVACY.md` is unaffected.
