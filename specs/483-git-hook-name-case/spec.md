# Feature Specification: Git Client trust scan sees hooks named in any letter case

**Feature Branch**: `483-git-hook-name-case`
**Created**: 2026-12-14
**Status**: Draft
**Input**: User description: "Backlog item git-client-trust-scan-misses-a-hook-named-in-another-case - implement exactly what it describes." From backlog item git-client-trust-scan-misses-a-hook-named-in-another-case.

## Clarifications

### Maintainer decisions

- none (the item has no `## Decisions` section)

### Session 2026-12-14

- Q: Should the scan report every non-sample file of the hooks folder (the analysis report's wider
  suggestion), or only files whose name is a Git hook name in any letter case? → A: only Git hook
  names in any letter case - a file Git never runs (`README`, `notes.txt`) brings no question, as
  before (autonomous run: item - its *Expected* names hook names; conservative)
- Q: Should `mergetool.guiDefault` be a finding although its value names no program? → A: yes, with
  `merge.guitool` and `diff.guitool` - the item's rider names all three (autonomous run: item)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A repository with a mixed-case hook asks before it opens (Priority: P1)

A user receives a repository together with its `.git` folder (an archive, a copied folder, a network
share). Its hooks folder holds `Post-Checkout` - a hook Git for Windows runs as the post-checkout hook,
because the file system does not distinguish letter case. When the user opens the repository in the
Git Client, the trust question lists that hook, so the user can choose Open Safely and the hook never
runs.

**Why this priority**: today the repository opens trusted without any question and the hook runs at
the next Switch, Commit or Pull - the protection the trust question promises fails. This is the whole
item.

**Independent Test**: open a repository whose only hook is `.git/hooks/Post-Checkout`; the trust
question appears and names the hook.

**Acceptance Scenarios**:

1. **Given** a repository whose hooks folder holds `Post-Checkout`, **When** the user opens it in the
   Git Client, **Then** the trust question appears and lists the hook `Post-Checkout`.
2. **Given** a repository whose hooks folder holds `PRE-COMMIT.EXE`, **When** the user opens it,
   **Then** the trust question appears and lists that hook.
3. **Given** a repository whose hooks folder holds `post-checkout` (lower case), **When** the user
   opens it, **Then** the trust question appears exactly as before.
4. **Given** a repository whose hooks folder holds only sample files, also with an upper-case suffix
   (`pre-commit.SAMPLE`), **When** the user opens it, **Then** no trust question appears for them.

---

### User Story 2 - Program-choosing GUI tool keys are findings too (Priority: P3)

A repository's own configuration that chooses the graphical merge or diff tool (`merge.guitool`,
`diff.guitool`) or makes the GUI tool the default (`mergetool.guiDefault`) is listed by the trust
question, like `merge.tool` and `diff.tool` already are.

**Why this priority**: an optional completeness rider of the item (severity 1, no reachable exploit):
the program itself is configured by keys that are findings already.

**Independent Test**: the trust findings of a configuration holding `merge.guitool = x` contain that key.

**Acceptance Scenarios**:

1. **Given** a repository configuration with `diff.guitool = mytool`, **When** the trust scan runs,
   **Then** the key is a finding.

---

### Edge Cases

- A hook name with an upper-case `.EXE` suffix (`Pre-Commit.Exe`) - a finding (Git for Windows runs
  `<hook>.exe`).
- A file named like a hook in upper case with the sample suffix in upper case (`POST-CHECKOUT.SAMPLE`)
  - not a finding: Git never runs a `.sample` file.
- Look-alike letters outside ASCII (U+017F long s, U+0131 dotless i) - not folded: NTFS does not fold
  them to ASCII and Git did not run such a file (measured in the item), so they stay non-findings.
- A file in the hooks folder that is not a hook name in any case (`README`, `notes.txt`) - not a
  finding, as before (Git never runs it).
- A repository already trusted whose hooks include a mixed-case hook - its set of findings grows, so
  its stored trust value no longer matches and the trust question comes again (the intended effect).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The trust scan MUST treat a hooks-folder file as a hook when its name, compared ASCII
  case-insensitively, is one of Git's hook names, with or without an extension.
- **FR-002**: The sample-file exclusion MUST compare the `.sample` suffix ASCII case-insensitively.
- **FR-003**: Letters outside ASCII MUST NOT be folded (no change for look-alike letters).
- **FR-004**: The finding MUST keep the file's name as it is on disk (the trust question shows
  `Post-Checkout`, not a rewritten name).
- **FR-005**: The configuration keys `merge.guitool`, `diff.guitool` and `mergetool.guiDefault`
  (in any letter case, as all keys) MUST be trust findings.
- **FR-006**: The rule MUST be covered by unit checks for mixed-case hook names, an upper-case
  `.SAMPLE` suffix and an `.exe` suffix in both cases, and the three keys of FR-005.
- **FR-007**: Everything else the trust scan reports MUST stay as it is (lower-case hooks, sample
  files, other keys, the format of a finding).

### Key Entities

- **Trust finding**: a key and a value describing something in a repository that makes Git run a
  program; a hook's key is `hook:` plus the file's name on disk.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A repository whose only hook is `Post-Checkout` brings the trust question every time it
  is opened untrusted (before: 0 of 1 opens asked; after: 1 of 1).
- **SC-002**: All unit checks of the hook and key rules pass, including the new mixed-case rows, and
  the checks for the old cases are unchanged.
- **SC-003**: A repository holding only the default sample hooks still opens without a trust question.

## Assumptions

- Assumption (autonomous run): ASCII folding is enough - NTFS folds only by its upcase table, and the
  item's measurement showed the non-ASCII look-alikes are not run by Git.
- Assumption (autonomous run): Git for Windows runs a hook as `<name>` or `<name>.exe`; the existing
  rule already treats any extension after the hook name as a hook (over-reporting is the safe side),
  and that stays.
- Assumption (autonomous run): no new UI text is needed - a hook and the GUI tool keys are shown by
  the existing finding texts.
- The related item (the trust value is a 32-bit hash; a hook is identified by size and time) is out
  of scope.
