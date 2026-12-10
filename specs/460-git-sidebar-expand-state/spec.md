# Feature Specification: Git Client — the sidebar remembers per repository which groups are expanded

**Feature Branch**: `460-git-sidebar-expand-state`
**Created**: 2026-12-10
**Status**: Draft
**Input**: User description: "Potřebuji rozšířit Git Client UI o možnost, že si program bude pro jednotlivé repozitáře pamatovat, jak má uživatel aktuálně rozbalené nebo sbalené v levém panelu Branches, Tags, Remote Branches, Stashes atd. Pokud se nemýlím, program defaultně zobrazuje Branches a Remote Branches rozbalené, ale já si je vždy upravím, něco pozavírám, něco otevřu a chci, aby když si daný repozitář otevřu příště, aby si to pamatovalo, jak jsem to měl minule. Navíc výchozí rozbalené budou pouze Branches, tedy lokální, vše ostatní bude sbalené. Detailně analyzuj, jak to je, abys případně potvrdil/vyvrátil mé domněnky, a navrhni a implementuj tuto úpravu."

## How to read this specification

- **What it is.** A change of the Git Client window's sidebar (feature 449). The sidebar lists the
  groups WORKSPACE (*File Status*, *History*), BRANCHES (local branches, nested in folders
  `a/b/…`), TAGS, REMOTES (one group per remote, e.g. `origin`, with its branches) and STASHES.
  Each section, each branch folder and each remote is a group the user can expand or collapse
  (a click on its header, or Left / Right on the keyboard).
- **What it is today (measured in the code, `gcviews.cpp`, `gcframe.h`).**
  - The maintainer's assumption is **confirmed**: a repository opens with BRANCHES and REMOTES
    expanded — and also WORKSPACE; TAGS and STASHES are collapsed. Inside an expanded section
    every branch folder and every remote is expanded.
  - The groups the user folds are kept **only in the memory of the open tab**. Switching between
    tabs keeps them, but closing the tab or the Git window, or ending the program, forgets them:
    the next opening of the repository starts from the defaults again. Nothing about the sidebar
    is saved.
  - A section with nothing in it (no tags, no stashes) is always shown collapsed, whatever the
    user chose.
  - While the branch filter holds text, every group is shown expanded so that matches are seen.
- **What changes.**
  1. The state of every group (sections, branch folders, remotes) is remembered per repository
     and restored the next time the repository opens — in this or a later run of the program.
  2. New defaults for a repository without a remembered state: WORKSPACE and BRANCHES expanded;
     TAGS, REMOTES and STASHES collapsed.
  3. A click (or Left / Right) on a group that cannot show its fold — an empty section, any group
     while the filter holds text — no longer silently flips the remembered state.
- **What does not change.** How a group is expanded or collapsed; the empty-section and filter
  display rules; the sidebar's look; the other per-repository settings.

## Clarifications

### Maintainer decisions

- Remember per repository which sidebar groups are expanded or collapsed and restore it the next time the repository opens (2026-12-10) - binding
- The default for a repository without a remembered state: only local BRANCHES expanded among the ref sections; TAGS, REMOTES and STASHES collapsed (2026-12-10) - binding
- WORKSPACE (File Status, History) stays expanded by default - it is the view switch and shows the count of changes (2026-12-10, question in the session) - binding

### Session 2026-12-10

- Q: Should WORKSPACE be collapsed by default too ("everything else collapsed")? → A: No, WORKSPACE stays expanded by default; only TAGS, REMOTES and STASHES are collapsed (maintainer).
- Q: Which groups are remembered — only the five sections, or also branch folders and the remotes inside REMOTES? → A: every group the user can fold: sections, branch folders and remotes (informed default — the user folds them the same way and expects them back).
- Q: What is the default of a branch folder or a remote that has no remembered state? → A: expanded, as today; collapsing REMOTES as a whole already hides them (informed default).
- Q: When is the state remembered? → A: at the moment the user changes it, as part of the repository's settings; it reaches the next run of the program when the program saves its configuration, as every other per-repository setting (informed default).
- Q: Does it follow *Save history*? → A: yes, it lives with the repository's entry in the recent-repository list, which follows *Save history* and *Clear History*, and is forgotten with *Remove from List* (informed default — consistent with the other per-repository settings, PRIVACY.md *Git Client*).

## User Scenarios & Testing *(mandatory)*

### User Story 1 — the sidebar comes back as the user left it (Priority: P1)

The user opens a repository, collapses BRANCHES' folder `feature`, expands TAGS and collapses
REMOTES' `upstream`. They close the tab (or the Git window, or end the program). Next time they
open the same repository, the sidebar shows TAGS expanded, `feature` and `upstream` collapsed —
exactly as they left it.

**Why this priority**: the main point of the request; today the user rearranges the sidebar on
every opening.

**Independent Test**: open a repository with tags, a branch folder and two remotes, change the
fold of three groups, close the tab, open the repository again — the three groups are as left;
repeat after ending and starting the program.

**Acceptance Scenarios**:

1. **Given** a repository whose TAGS the user expanded, **When** the tab is closed and the
   repository opened again, **Then** TAGS is expanded.
2. **Given** a repository whose BRANCHES the user collapsed, **When** the program is ended and
   started again and the repository opened, **Then** BRANCHES is collapsed.
3. **Given** two repositories A and B with different folds, **When** both are opened, **Then**
   each shows its own folds (the state is per repository, not shared).
4. **Given** a collapsed branch folder `feature` whose branch set changes (a new
   `feature/x` arrives by a fetch), **When** the sidebar refreshes or the repository is opened
   again, **Then** `feature` stays collapsed.

---

### User Story 2 — a new repository opens with only BRANCHES expanded (Priority: P1)

The user opens a repository for the first time (or one whose sidebar state was never
remembered). The sidebar shows WORKSPACE and BRANCHES expanded; TAGS, REMOTES and STASHES are
collapsed (their headers still show).

**Why this priority**: the second decision of the request; the defaults decide the first look of
every repository.

**Independent Test**: open a repository not in the recent list that has tags, a remote and a
stash — exactly WORKSPACE and BRANCHES are expanded.

**Acceptance Scenarios**:

1. **Given** a repository never opened before, **When** it opens, **Then** WORKSPACE and BRANCHES
   are expanded and TAGS, REMOTES, STASHES collapsed.
2. **Given** a repository opened with an earlier version (it has saved settings, but no sidebar
   state), **When** it opens, **Then** the new defaults apply.
3. **Given** the new defaults, **When** the user expands REMOTES, **Then** every remote in it is
   expanded (a remote without a remembered state is expanded).

---

### User Story 3 — a fold that cannot be seen is not changed by accident (Priority: P3)

While the branch filter holds text every group is shown expanded, and an empty section always
looks collapsed. A click on such a header changes nothing the user could see; today it still
flips the hidden state, and with this feature that surprise would be remembered.

**Why this priority**: a small trap that remembering would make lasting.

**Independent Test**: type a filter, click TAGS, clear the filter — TAGS has its fold from before
the filter; with no stashes, click STASHES, create a stash — STASHES has its remembered fold.

**Acceptance Scenarios**:

1. **Given** the filter holds text, **When** the user clicks a section header or presses Left /
   Right on a group, **Then** no group's remembered fold changes.
2. **Given** a section with nothing in it, **When** the user clicks its header, **Then** its
   remembered fold does not change.

### Edge Cases

- A branch folder or remote that no longer exists (deleted branches, removed remote): its
  remembered state is forgotten, so the stored state does not grow without limit; a later
  folder of the same name starts expanded.
- A branch folder collapsed inside another collapsed folder keeps its own state (it is not
  forgotten because it cannot be seen).
- The repository falls out of the recent-repository list (more than its size, at most 20) or is
  removed from it: its sidebar state goes with its entry; it opens with the defaults.
- *Save history* off: the state is kept while the program runs (like the other per-repository
  settings) and not saved for the next run.
- The same repository open in two Git windows: each window shows its own folds; the last change
  is what is remembered.
- A stored state that cannot be read (damaged, from a later version): the defaults apply; the
  program does not fail.
- A repository that is bare: WORKSPACE shows only *History*; the rules are the same.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The Git Client MUST remember, per repository, whether each sidebar group is
  expanded or collapsed: the sections WORKSPACE, BRANCHES, TAGS, REMOTES, STASHES, every branch
  folder and every remote.
- **FR-002**: When a repository opens (any route: the panel, the recent list, the New Tab page,
  a tab restored at the start, a clone or create that opens it), its sidebar MUST show the
  remembered folds.
- **FR-003**: A change of a fold MUST be remembered at once (closing the tab, the window or the
  program afterwards keeps it), with the repository's other settings.
- **FR-004**: A repository without a remembered state MUST open with WORKSPACE and BRANCHES
  expanded and TAGS, REMOTES and STASHES collapsed.
- **FR-005**: A branch folder or a remote without a remembered state MUST be expanded.
- **FR-006**: The remembered state of a branch folder or remote that no longer exists in the
  repository MUST be dropped when the state is next remembered; the remembered state MUST stay
  bounded in size.
- **FR-007**: While the branch filter holds text, and on a section with nothing in it, a click on
  a group header or Left / Right MUST NOT change a remembered fold.
- **FR-008**: The state MUST be stored with the repository's entry in the recent-repository list:
  it follows *Save history*, is removed by *Clear History* and by *Remove from List*.
- **FR-009**: A stored state that cannot be read MUST be ignored (defaults apply) without a
  message.
- **FR-010**: The display rules stay: an empty section is shown collapsed; while the filter holds
  text every group is shown expanded.

### Key Entities

- **Sidebar fold state**: per repository, the set of collapsed groups, each named by its kind and
  name (section key, branch-folder path, remote name); "no state" means the defaults.
- **Repository settings entry** (existing, recent-repository list): gains the fold state.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: After changing the fold of any group and reopening the repository (tab, window or
  program restart), 100 % of the groups show the fold the user left.
- **SC-002**: A repository opened for the first time shows exactly 2 expanded sections
  (WORKSPACE, BRANCHES) of 5.
- **SC-003**: The user needs 0 clicks to get back the sidebar arrangement of the last session of a
  repository.
- **SC-004**: Clicking group headers while the filter holds text changes 0 remembered folds.

## Assumptions

- "Remote Branches" in the request is the REMOTES section (the remotes and their branches).
- The fold state is a per-repository setting like the view or the pull mode; it shares their
  storage, lifetime and privacy rules (PRIVACY.md *Git Client* covers "per-repository settings";
  its wording is extended to name the sidebar state).
- Existing users see the new defaults once per repository (no stored state yet); nothing is
  migrated.
- No new UI text; no plug-in interface change.
