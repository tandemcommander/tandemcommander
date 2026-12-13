# Feature Specification: The Registry Editor plug-in honours the DisableRegistryTools policy

**Feature Branch**: `474-regedt-registry-policy`
**Created**: 2026-12-13
**Status**: Draft
**Input**: User description: "Backlog item registry-editor-ignores-disableregistrytools - implement exactly what it describes." From backlog item registry-editor-ignores-disableregistrytools.

## Clarifications

### Session 2026-12-13

- Q: What do the values 1 and 2 of `DisableRegistryTools` mean, and what does the plug-in refuse for each? → A: Under Windows' own Registry Editor both 1 and 2 stop its interactive window; they differ only in whether `regedit /s` (a silent, windowless import of a `.reg` file) is stopped too (sources disagree which of the two is which; the item asked to confirm "regedit's meaning"). The plug-in has no silent mode - browsing, editing, Find and Export are all interactive - so with either value it refuses all of them; 0 or no value allows everything as today (autonomous run: item - "regedit's meaning", confirmed; the item's guess that 2 refuses only edits and imports does not hold).
- Q: Any other non-zero value (3, 0xFFFFFFFF)? → A: Treated as a block (autonomous run: conservative - an administrator's non-zero restriction is never read as "allowed").
- Q: Which hives are read? → A: The user's policy key (`HKCU\Software\Microsoft\Windows\CurrentVersion\Policies\System`, where the Group Policy setting *Prevent access to registry editing tools* writes it) and the same path under HKLM; the plug-in is refused when either says so (autonomous run: conservative - a machine-wide value set by an administrator is honoured too; nothing is allowed that one of them forbids).
- Q: A value of another type (a string, a binary of other than 4 bytes)? → A: Ignored, as if absent - a `REG_DWORD` or a 4-byte `REG_BINARY` is a value (the form Windows' policy readers accept, as the Explorer policies of `CSystemPolicies` already do) (autonomous run: conservative - keeps today's behaviour for a case the item does not name).
- Q: When is the policy read? → A: At every entry into the registry: every path change of the plug-in's file system (open, typed path, history, refresh after an operation) and every plug-in command (Find, New Key, New Value, Export) and a Find search start. A policy that arrives while the program runs is honoured from the next such step; no restart is needed (autonomous run: conservative - one registry read per user action costs nothing and never lets a stale "allowed" through).
- Q: How is it refused? → A: A message box "Registry editing has been disabled by your administrator (the Windows policy DisableRegistryTools)." - exactly one box per refused action, the panel stays where it was (or leaves the registry for a disk, as for any file system that cannot list any path), and nothing is read from or written to the registry (autonomous run: item - "refuses to open the registry with a message").
- Q: How do the probes drive it, given that a standard user cannot write the policy key and setting it would block the maintainer's own regedit? → A: A Debug-only seam: environment variables naming a scratch key under HKCU that stands in for the user's and for the machine's policy key (precedent `TC_PROBE_POLICIES_KEY`, feature 445). Release builds never read them (autonomous run: item - "probes through a seam").
- Q: Are the plug-in's menu items and its Change Drive menu entry hidden or greyed while the policy blocks? → A: No - they stay as they are and refuse with the message when chosen, so the user learns why (autonomous run: item - "refuses ... with a message"; conservative - no change to the menus' layout or to the plug-in interface).
- Q: Does the core's Windows-policy reader (`CSystemPolicies`) change? → A: No - the plug-in reads the policy itself; the core's Explorer policies and the program's own policy layer are separate backlog items (autonomous run: conservative).

### Maintainer decisions

None (the item has no `## Decisions`).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - An administrator's block keeps the user out of the registry (Priority: P1)

An administrator sets *Prevent access to registry editing tools* (`DisableRegistryTools` = 1 or 2) for a user. The user opens the Registry Editor plug-in from the Change Drive menu, types a `REG:` path, picks one from the history or a hot path, or starts the program with a panel last left in the registry.

**Why this priority**: The defect of the item: today the plug-in browses and writes the registry regardless.

**Independent Test**: Through the Debug seam the probe sets the value and asks the program to change a panel to `REG:\HKEY_CURRENT_USER`.

**Acceptance Scenarios**:

1. **Given** the value is 1, **When** the user opens the registry in a panel, **Then** a message says registry editing is disabled by the administrator and the panel does not show the registry.
2. **Given** the value is 2, **When** the same, **Then** the same.
3. **Given** the value is 0 or absent, **When** the same, **Then** the registry opens as today.
4. **Given** the machine-wide value is 1 and the user's is absent or 0, **When** the same, **Then** it is refused.

---

### User Story 2 - The plug-in's commands that reach the registry from any panel are refused (Priority: P1)

Find in the registry and Export are offered in the plug-in's menu in every panel; New Key and New Value in its own.

**Why this priority**: Find reads the whole registry and Export writes it into a file without the panel ever opening the registry.

**Independent Test**: With the value set, the probe runs the plug-in's Find and Export commands and looks for their windows / the export file.

**Acceptance Scenarios**:

1. **Given** the policy blocks, **When** the user runs Find, **Then** the message appears and no Find window opens.
2. **Given** the policy blocks, **When** the user runs Export, **Then** the message appears, no save dialog opens and no file is written.
3. **Given** the policy allows, **When** the user runs them, **Then** they work as today.

---

### User Story 3 - A policy that arrives while the program runs (Priority: P2)

Group Policy refreshes while the registry is open in a panel or the Find window is open.

**Independent Test**: The probe opens the registry, then sets the value through the seam and refreshes the panel.

**Acceptance Scenarios**:

1. **Given** the registry is shown in a panel, **When** the value appears and the panel changes path or refreshes, **Then** the message appears and the panel leaves the registry.
2. **Given** the Find window is open, **When** the value appears and the user starts a search, **Then** the message appears and nothing is searched.

### Edge Cases

- A value of another type or size is ignored (as absent).
- A policy key that cannot be read (missing, access denied) counts as absent for that hive; the other hive still decides.
- The Release build ignores the seam variables entirely.
- An operation already running when the policy arrives (a copy of many keys, an open value-edit dialog) finishes; the next step is refused.
- The portable edition reads the real policy keys of the Windows user (the policy is a property of the account, not of the program's configuration).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The plug-in MUST refuse to open, list or change into any registry path while the policy blocks (a `DisableRegistryTools` value that is non-zero in the user's or the machine's policy key).
- **FR-002**: The plug-in's Find, New Key, New Value and Export commands MUST be refused while the policy blocks, before they read the registry, open a window or write a file; a Find search MUST check again when it starts.
- **FR-003**: A refusal MUST tell the user, once per action, that registry editing has been disabled by the administrator and name the policy.
- **FR-004**: With the value 0, absent, or of another type than a 4-byte number, the plug-in MUST behave exactly as before.
- **FR-005**: The decision (which value blocks, how the hives combine) MUST be a pure rule with unit checks.
- **FR-006**: Debug builds MUST offer a seam that substitutes scratch keys under HKCU for the two policy keys; Release builds MUST NOT read it.
- **FR-007**: The new message MUST be translated into every enabled language (the module's `.slt` refresh).
- **FR-008**: The plug-in's manual MUST say that the administrator's policy turns it off.

### Key Entities

- **Registry-tools policy value**: per hive (user, machine): absent / a 32-bit number; blocks when non-zero.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: With the value 1 or 2 (user or machine), 0 of the routes of User Stories 1-2 show registry content, open Find or write an export file; each shows the message.
- **SC-002**: With 0 or no value, every route works as before (probe rows identical to the old build).
- **SC-003**: The pure rule's checks pass, and fail against a rule that ignores the policy (negative control).

## Assumptions

- Assumption (autonomous run): the policy is advisory in the sense of `architecture/13-enterprise-readiness.md` §6.1 - the user can still use other tools the administrator did not block; the plug-in only follows what Windows' Registry Editor does.
- Assumption (autonomous run): reading the real HKLM value cannot be driven by a probe (a standard user cannot write it); its handling is the same code path as the user's hive and the pure rule covers the combination; a check on a machine with the real policy is owed to a person.
