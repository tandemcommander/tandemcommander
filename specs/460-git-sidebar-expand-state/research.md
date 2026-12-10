# Research: 460 Git Client sidebar fold state per repository

No `NEEDS CLARIFICATION` remained in the technical context; the research is the measurement of
today's behaviour and the choices of the design.

## R1. What does the sidebar do today? (measured in the code, `main` bffe8ceb)

- **Decision**: treat the folds as already modelled — persist the existing structure.
- **Findings**:
  - `gcframe.h` `CGcTabRepo::SidebarCollapsed = {"S:tags", "S:stashes"}`: a set of collapsed
    group keys `S:<section>`, `F:<folder path>`, `R:<remote>`, one per tab, created with the
    tab and never stored. Defaults therefore: WORKSPACE, BRANCHES, REMOTES expanded, TAGS,
    STASHES collapsed, folders and remotes expanded — the maintainer's assumption confirmed.
  - `gcviews.cpp` `CGcSidebar::Rebuild`: an empty section shows collapsed (`count == 0`); while
    the filter holds text `collapsed()` is false for every key (all expanded).
  - `ListClick` / `ListKey` → `GcToggleCollapsed` flip the key even when the row cannot show it
    (empty section, filter) — a hidden flip (finding on the way, severity 3, fixed: FR-007).
  - `gcconfig.*` `CGcRepoSettings` holds the per-repository settings (view, filters, pull mode,
    protected patterns ...) in the recent list, stored under `Recent\<n>` and obeying *Save
    history*; nothing about the sidebar.
- **Alternatives considered**: none — the key scheme already names every foldable group.

## R2. Where to store the state

- **Decision**: a new field `Sidebar` of `CGcRepoSettings` (registry `Recent\<n>\Sidebar`,
  UTF-8 `REG_BINARY`, written only when not empty).
- **Rationale**: the same identity (volume serial + file id, else the path), lifetime (*Save
  history*, *Clear History*, *Remove from List*, the recent list's size) and privacy statement as
  every other per-repository setting; no new key, file or migration.
- **Alternatives considered**:
  - a file in `GcRepoDataFolder(identity)` (`%LOCALAPPDATA%\...\repos\<id>`) — survives the
    recent list's trimming, but adds a file per repository, its own cleanup and a separate
    privacy claim; rejected as heavier than the need;
  - a global (not per-repository) state — rejected: the request is per repository.

## R3. The stored form

- **Decision**: text `1\n<key>\n<key>\n...` (version line, then the set in order, sections
  first); `""` / absent = never stored → defaults; any other first line → defaults; unreadable
  keys skipped; at most 256 keys of at most 1024 bytes.
- **Rationale**: an explicit "stored, everything expanded" (`1\n`) must differ from "never
  stored" (defaults); a version line lets a later format be refused cleanly (FR-009); keys never
  contain a line break (Git ref and remote names cannot), so `\n` separates safely; bounds keep a
  damaged or huge value harmless.
- **Alternatives considered**: storing the *expanded* set (would need every default-collapsed
  key listed and breaks when defaults change); a bit mask of sections (cannot hold folders and
  remotes).

## R4. When to write

- **Decision**: at every toggle, into the configuration in memory (`GcRepoSetSidebar`, updates
  the entry in place without moving it in the recent list); the registry gets it when the core
  saves the configuration (as every setting).
- **Rationale**: closing the tab does not write per-repository settings (`CloseTab`), so a
  write at window close only would lose a tab closed earlier; `GcRepoTouch` would reorder the
  recent list on every click.
- **Review MUST-1**: `GcRepoTouch` replaces the whole entry with the caller's copy (window
  close, splitter drag, settings dialog, the trust box) — a stale copy moved an older state back.
  Now `GcRepoTouch` keeps an existing entry's `Sidebar`; only `GcRepoSetSidebar` changes it.

## R5. Forgetting groups that are gone

- **Decision**: at each toggle, drop `F:` keys with no local branch under the folder and `R:`
  keys with no remote-tracking branch of the remote; sections always stay; only when the tab's
  refs were read successfully (`CGcTabRepo::RefsOk`, review SHOULD-1).
- **Rationale**: bounded state (FR-006) without a separate cleanup; nested collapsed folders
  stay because the rule tests every branch, not the visible rows.
- **Alternatives considered**: pruning at load (refs not known yet); never pruning (unbounded).

## R6. Defaults

- **Decision**: collapsed `S:tags`, `S:remotes`, `S:stashes`; WORKSPACE and BRANCHES expanded;
  folders and remotes without a state expanded.
- **Rationale**: maintainer decision (WORKSPACE asked in the session: it is the view switch and
  shows the count of changes).
