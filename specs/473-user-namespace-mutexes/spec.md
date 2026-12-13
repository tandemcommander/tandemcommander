# Feature Specification: Another user cannot hang or misguide the program's start through its shared kernel objects

**Feature Branch**: `473-user-namespace-mutexes`
**Created**: 2026-12-13
**Status**: Draft
**Input**: User description: "Backlog item global-mutex-squatting-hangs-start-on-shared-hosts - implement exactly what it describes." From backlog item global-mutex-squatting-hangs-start-on-shared-hosts.

## Clarifications

### Session 2026-12-13

- Q: The item allows two designs - a private namespace bounded by the user's SID, or opening the old global names and checking their owner. Which? → A: The private namespace. Measured at cae5f3ca: creating a namespace whose boundary holds a SID the token does not have is refused (error 5), so another user cannot create the objects first at all; an owner check would still need a fallback after a squat (no lock), and must read the descriptor of an object the other user controls (autonomous run: item - its first option, and conservative - it removes the attack instead of detecting it).
- Q: How long does the configuration lock wait before it tells the user, and what can the user do? → A: 20 seconds; then a box with *Retry* (wait again) and *Cancel* (continue without waiting; the box says that settings saved by both copies at the same moment can mix). After *Cancel*, later waits of the same program are short (1 second) and silent until the lock is obtained again, so the user is not asked again for every settings read of the same start (autonomous run: conservative - the default answer keeps waiting as before; continuing is the user's explicit choice).
- Q: Is the box shown while the program closes for an installer's update (unattended close, features 080 / 088)? → A: No; it keeps waiting as before (autonomous run: rule - an unattended close shows nothing).
- Q: What if the private namespace cannot be created or opened (an API failure)? → A: The configuration lock and the legacy-session mark fall back to names in the session's own namespace (`Local\`), which other users cannot create; the first-instance mark fails closed - the program does not count as the first copy, so it never offers to clean the shared TEMP folder of another copy's files (autonomous run: conservative).
- Q: An older version (0.6.0 or earlier) still running in another session of the same user uses the old global names: does the new version share the lock with it? → A: No - the two versions do not lock each other out while both run; this is the transitional state of an update (the installer closes the copies of its own session). Taking the old global names too would bring the hang back (autonomous run: conservative - the item's main point).
- Q: Is the program's appearance or any text other than the new box changed? → A: No. One new string (the box text); before the language module is loaded the box uses the English text built into the program, as the start-up registry errors already do (autonomous run: rule - existing pattern `regwork.cpp`).

- Q: Which window does the lock box belong to, and may a thread other than the main one show it? → A: Any thread that waits shows it itself, without an owner window (the main window may not exist yet), modal for that thread's windows and above the splash screen; nothing else of the program changes while it is open (autonomous run: conservative - no cross-thread messaging is added to a lock path).
- Q: Is anything recorded when the namespace or the lock fails? → A: Only the program's existing debug trace (`TRACE_E` / `TRACE_I`); no new file, no new registry value (autonomous run: rule - `PRIVACY.md` stays valid, nothing new is stored).

### Maintainer decisions

None (the item has no `## Decisions`).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Another user cannot hang my start (Priority: P1)

On a shared host (Remote Desktop Services, Citrix, AVD, fast user switching) another user creates the name of my configuration lock first and holds it. I start Tandem Commander.

**Why this priority**: The defect of the item. Measured at cae5f3ca: the program showed no window within 40 s - it waited forever in the first configuration read.

**Independent Test**: The probe creates `Global\TandemCommanderLoadSaveRegistry_<SID>` (Everyone descriptor, owned) and starts the program.

**Acceptance Scenarios**:

1. **Given** the old global name of the configuration lock is created and held by another process, **When** the program starts, **Then** the main window appears as without it, and no lock box appears.
2. **Given** another user, **When** they try to create the program's namespace for my account, **Then** Windows refuses it.

---

### User Story 2 - The first-copy and the legacy-configuration marks cannot be faked (Priority: P1)

Another user creates the names of the first-instance mark or of the legacy-configuration session mark first.

**Why this priority**: The same pattern (item *Problem*). Measured at cae5f3ca: a faked first-instance mark suppressed the offer to clean the TEMP folder; a faked legacy mark made a fresh profile run and save its settings on the 0.1.x registry root instead of `Settings`.

**Independent Test**: The probe creates the two global names; a leftover `%TEMP%\SALF473A.tmp` makes the TEMP question observable; a normal close shows where the settings were saved.

**Acceptance Scenarios**:

1. **Given** `Global\TandemCommanderFirstInstance_<SID>` exists and a leftover temporary folder of the program is in TEMP, **When** the program starts as the only copy of the user, **Then** it offers to delete the leftover folder (answered *No* by the probe).
2. **Given** `Global\TandemCommanderLegacyCfgSession_<SID>` exists and the profile is fresh, **When** the program starts and is closed normally, **Then** its settings are saved under `HKCU\Software\Tandem Commander\Settings` and nothing is written under `...\0.1`.

---

### User Story 3 - A copy of my own that does not finish no longer hangs the next start silently (Priority: P2)

Another copy of Tandem Commander of my own account holds the configuration lock and does not release it (not responding).

**Why this priority**: The item's *Expected*: "the wait has a timeout with a message".

**Independent Test**: The probe opens the program's namespace as the same user, holds the configuration lock there and starts the program.

**Acceptance Scenarios**:

1. **Given** the lock is held by another process of the same user, **When** the program starts, **Then** after 20 s a box explains the wait and offers *Retry* and *Cancel*.
2. **Given** the box, **When** the user chooses *Cancel*, **Then** the program continues its start and shows the main window without asking again in the same start.
3. **Given** the box, **When** the user chooses *Retry* and the other copy releases the lock, **Then** the program continues with the lock.

---

### Edge Cases

- Two copies of the same user in different sessions (console + RDP, fast user switching): they still share the configuration lock and the first-instance mark (the namespace is not per session).
- An elevated and a normal copy of the same user: both can create and open the namespace and its objects (the descriptor grants the user's SID, not a group the normal token lacks).
- The holder ends without releasing (crash): the wait ends at once (an abandoned lock is taken), as before.
- A nested settings read on the same thread: never waits on itself; the lock is released when the outermost read ends.
- While the box is open, the same thread reads settings again (a message handled by the box's loop): that read does not wait and does not ask again.
- The portable edition: its configuration lock keeps its per-copy scope inside the namespace.
- The namespace cannot be created or opened: fallbacks of the Clarifications; nothing is shared with other users.
- Threads of one program stay serialized among themselves in every case, also after *Cancel* (review S1): only waiting for another process is bounded.
- An older version running at the same time (review S2): besides the lock, it does not see the new copy's first-instance mark nor the new copy its - a new copy started next to a running 0.4-0.6 portable copy counts as the first and offers to delete that copy's leftover-looking disk-cache folders (only if the user answers Yes); a 0.2-0.6 copy that runs on the 0.1.x root after a failed move in another session is not seen, so a new start may move the configuration under it. Both are the transitional state of an update; the item places all three objects in the namespace (taking the old global names too would bring the squatting back).
- One copy without the namespace (fallback) and another with it do not lock each other out (review N2); only an API failure leads there.
- *Cancel* while the other copy is stuck in the middle of a save: this copy may find the configuration marked as being saved and offer its existing damaged-configuration handling (review N3).
- *Cancel* while the holder's save runs (its "Save In Progress" mark in the configuration): the mark is not damage - the configuration is loaded as it is, never renamed or offered for removal (review 2 S1; probe row SAVING).
- *Cancel* and then a read of the configuration without the lock (the holder may be in the middle of its save, a section cleared and not yet rewritten): the session never writes the configuration back - neither its own save nor the plug-ins' - and tells the user once (review 3 M1; probe row SAVEDROP).
- A thread killed inside a section (forced `TerminateThread` of a plug-in thread) blocks the other threads of the process for good - the per-process lock has no abandonment (review 2 N1).
- The user's SID cannot be read: no inter-process lock at all, only the threads of one process are serialized (review 2 N2).
- The box is open when an installer's unattended close arrives: the box stays until answered (review N4; the close waits for it like for any other modal box of the program).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The configuration lock, the first-instance mark and the legacy-configuration session mark MUST be created in a namespace that only processes of the same user account can create or open, and MUST NOT be created or opened under the old `Global\TandemCommander*_<SID>` names any more.
- **FR-002**: Objects in the namespace MUST be usable by every process of the same user account across sessions and elevation, and by no other account (except the system).
- **FR-003**: Waiting for the configuration lock MUST NOT be endless while the user can be asked: after 20 s the user MUST see a box with *Retry* and *Cancel*; *Retry* waits again; *Cancel* continues without the lock.
- **FR-004**: After *Cancel*, further waits of the same program MUST be short (1 s) and silent until the lock is obtained again.
- **FR-005**: Nested entries on one thread MUST NOT wait; the lock MUST be released only when the outermost entry of the thread leaves; an entry while the same thread shows the box MUST NOT wait or ask.
- **FR-006**: During an unattended close (installer update) the box MUST NOT be shown; the wait continues as before.
- **FR-007**: When the namespace is unavailable, the configuration lock and the legacy-session mark MUST use session-local names with a descriptor for the user only, and the first-instance mark MUST report "not the first copy".
- **FR-008**: The box text MUST be translated through the program's language modules; before a module is loaded the built-in English text is used.
- **FR-009**: The rules of FR-003 to FR-005 MUST be pure decisions with unit checks (`saltests`).
- **FR-010**: The box MUST be shown by the waiting thread itself, without an owner window, modal for that thread's windows and on top of the splash screen.
- **FR-012**: When this program entered without the lock (Cancel), a "save in progress" mark of the configuration MUST NOT lead to renaming it or offering to remove it.
- **FR-013**: A session that read the configuration in a section entered without the lock (Cancel) MUST NOT write the configuration (the program's or a plug-in's) for the rest of the session, and MUST tell the user once, when the main window is free.
- **FR-011**: Debug builds MUST offer a seam (environment variable `TC_PROBE_NO_USERNS=1`) that treats the namespace as unavailable, so the fallback of FR-007 can be probed.

### Key Entities

- **User namespace**: a private object namespace identified by the boundary name `TandemCommanderUser` with the user's SID and the alias `TandemCommander`; held open by every running copy.
- **Configuration lock state**: per thread - depth of entries, whether this thread owns the lock, whether it is asking the user; per program - whether the user chose to continue without waiting.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: With the old global configuration-lock name held by another process, the main window appears within the same time as without it (probe row LOADSAVE: before - no window in 40 s; after - PASS).
- **SC-002**: With the old first-instance and legacy names created by another process, the program behaves as without them (rows FIRST and LEGACY PASS; controls FIRSTCTL and LEGACYCTL PASS before and after).
- **SC-003**: With the lock held by another process of the same user, the box appears within 25 s and *Cancel* leads to the main window (row TIMEOUT PASS).
- **SC-004**: Creating the namespace with another account's SID is refused (row NSFOREIGN PASS).
- **SC-005**: Every unit check of the wait rules passes; the encoding guard reports 0 findings.

## Assumptions

- Assumption (autonomous run): private namespaces are shared by all sessions of the machine (they are looked up by boundary and alias, not per session); confirming two sessions of one user on a real RDS host is a person check of the release checklist.
- Assumption (autonomous run): an elevated copy's objects carry no integrity label above medium unless one is set, so a normal copy opens them by the descriptor; confirming an elevated and a normal copy together is a person check.
- Assumption (autonomous run): the probe process stands in for "another user": it creates the old global names itself; a real second account cannot be driven in the run.
- `PRIVACY.md` is not affected: no network, no stored data, no change to what is written where.
