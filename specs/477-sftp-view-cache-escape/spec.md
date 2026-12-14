# Feature Specification: SFTP view never writes outside the disk cache

**Feature Branch**: `477-sftp-view-cache-escape`
**Created**: 2026-12-14
**Status**: Draft
**Input**: Backlog item `sftp-viewing-a-file-named-with-dotdot-writes-outside-cache` - "SFTP: viewing a file whose name climbs with .. writes outside the disk cache". From backlog item sftp-viewing-a-file-named-with-dotdot-writes-outside-cache.

## Clarifications

### Session 2026-12-14

- Q: What does the user see when the core refuses a name that is not one component (a plug-in other than SFTP passes `a\..\b`)? → A: the existing box "Unable to put file to temporary directory." (`IDS_VIEWFILEFAILED`), nothing is written; no new UI string (autonomous run: conservative - no new text, no translation change; the SFTP route never reaches the refusal because it passes a cleaned name)
- Q: Does the core clean (rewrite) such a name or refuse it? → A: refuse (autonomous run: item - *Expected* says "the core refuses")
- Q: Beyond a separator, `:`, `.` and `..`, which names count as "not one component"? → A: also an empty name and a name made only of dots and spaces (`...`, `.. `), because Windows trims trailing dots and spaces from the last path component and such a name resolves to the cache folder itself or to its parent (autonomous run: conservative - refuses rather than guesses)

- Q: Should the core rule also refuse characters Windows forbids in a name but that cannot climb out of the folder (`*`, `?`, `<`, `>`, `|`, `"`, control characters)? → A: no - the rule refuses only what changes the folder (separators, `:`, names of dots and spaces); the file system refuses the others itself and nothing is written (autonomous run: conservative - changes least for callers that worked before)

### Maintainer decisions

- (none - the item has no `## Decisions` section)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Viewing a file of a hostile SFTP server stays in the cache (Priority: P1)

A user connects to an SFTP server they do not control (a shared host, a compromised server). The
server lists a file whose name holds backslashes and `..` (for example `x\..\..\Startup\run.bat`) -
a legal name on a POSIX server, where only `/` is reserved. The user presses F3 on it. The file's
content is shown in the viewer from a copy inside the program's disk cache; nothing is created,
overwritten or later deleted outside the cache folder.

**Why this priority**: today the server chooses where the content lands (any folder the user can
write, e.g. the Startup folder) and can overwrite an existing file, which the cache then deletes
when it releases the entry - a remote write and a data loss from one key press.

**Independent Test**: the probe `sftp477_probe.ps1` with its test server `dotsftp.py`: F3 on
`x\..\..\tc477\escaped.txt`, on `v\..\..\tc477\victim.txt` over an existing file, and on
`a\b\..\..\..\tc477\deep.txt`; the fixture folder `%TEMP%\tc477` (the cache folder's `..\tc477`)
is checked right after the view and after the program closed.

**Acceptance Scenarios**:

1. **Given** an SFTP folder listing `x\..\..\tc477\escaped.txt`, **When** the user presses F3 on it,
   **Then** the viewer shows the server's content from a file inside the cache folder, and
   `%TEMP%\tc477\escaped.txt` never exists.
2. **Given** `%TEMP%\tc477\victim.txt` exists with the user's content and the server lists
   `v\..\..\tc477\victim.txt`, **When** the user presses F3 and later closes the program, **Then**
   the user's file keeps its content and still exists.
3. **Given** an ordinary file `ok.txt`, **When** the user presses F3, **Then** it is viewed as before
   under its own name.

---

### User Story 2 - The disk cache refuses a name that is not one name, for every plug-in (Priority: P2)

Any plug-in (Undelete with a crafted volume, a third-party file system plug-in) that hands the disk
cache a "name in the cache" holding a path - a separator `\` or `/`, a `:`, or a name that is `.`,
`..` or only dots and spaces - is refused: nothing is created on disk, the user sees the existing
"Unable to put file to temporary directory." box, and the program goes on.

**Why this priority**: a defence in depth; the plug-in interface already says the name in the
cache is "the last part of the original file's name", but nothing enforced it.

**Independent Test**: `saltests` checks of the pure rule (accepted and refused names); the
refusal at the cache's single entry point is shown by the rule's checks and by code reading (the
SFTP route no longer reaches it).

**Acceptance Scenarios**:

1. **Given** a name in the cache `a\..\b.txt`, `a/b`, `a:b`, `.`, `..`, `...`, `.. ` or an empty
   name, **When** a plug-in or the core asks the cache for a copy under it, **Then** the cache
   refuses and creates nothing.
2. **Given** an ordinary name (also with Unicode letters, inner dots, a leading dot as in
   `.bashrc`, spaces inside), **When** asked, **Then** the cache behaves as before.

### Edge Cases

- A name that starts with `.` is a hidden file to the SFTP plug-in and the default panel hides it;
  with hidden files shown, F3 on `..\x` behaves as in User Story 1 (the cleaned name).
- A cleaned name can match another cleaned name (`a\b` and `a_b`): the cache key is the full
  remote path, so the two are distinct entries; a clash of the copy's file name is handled by the
  cache's existing rule (it picks another cache folder).
- A remote name that does not fit the cleaning buffer is refused with the existing "too long" box
  (never cut, feature 131).
- Reserved device names (`CON`, `nul.txt`) are disarmed by the SFTP cleaning as for downloads.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: SFTP View (F3) MUST pass to the disk cache the remote name cleaned by the same rule
  that downloads use (one component: separators, `:` and Windows-invalid characters replaced,
  `.` / `..` and trailing dots / spaces disarmed, reserved device names disarmed).
- **FR-002**: The remote path that is read, the cache key and every message keep the real remote
  name; only the copy's local file name is cleaned.
- **FR-003**: The disk cache MUST refuse a name in the cache that is empty, contains `\`, `/` or
  `:`, or consists only of dots and spaces - before it looks at or creates anything on disk.
- **FR-004**: The refusal MUST be reported to the caller as an error (no copy, nothing to free);
  the plug-in service `AllocFileNameInCache` shows its existing failure box.
- **FR-005**: The rule of FR-003 MUST be a pure function in `src/common` checked by `saltests`.
- **FR-006**: Names that were accepted before and are one component (letters of any script, inner
  dots, a leading dot, spaces inside) MUST still be accepted.

### Key Entities

- **Name in the cache**: the file name of the cached copy inside a cache folder
  (`%TEMP%\SALnnnn.tmp\<name>`), chosen by the caller.
- **Cache key**: the caller's unique name of the original (for SFTP the full remote path with the
  user, host and port); unchanged by this feature.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The probe rows ESC, VICTIM and DEEP go from FAIL to PASS: 0 files appear in the
  fixture folder outside the cache, the pre-existing file keeps its exact content after the view
  and after the program closed.
- **SC-002**: The control row CTL stays PASS (an ordinary file is viewed under its own name).
- **SC-003**: `saltests` passes with new checks for every refused and accepted class of FR-003 /
  FR-006; a negative control (the rule removed) makes them fail.

## Assumptions

- Assumption (autonomous run): Undelete (on by default) passes a name read from the volume;
  normal NTFS / FAT names cannot hold `\`, `/` or `:`, and a crafted volume is covered by the
  core's refusal (FR-003) - Undelete itself is not changed.
- Assumption (autonomous run): the core's own F3 / F4 of archive members pass names already
  cleaned at listing (feature 087) or made valid (`SalMakeValidFileNameComponent`), so the refusal
  does not change them for archives the program lists.
- No UI string, dialog or translation changes; no change of the plug-in interface (the existing
  contract already asks for "the last part of the name").
