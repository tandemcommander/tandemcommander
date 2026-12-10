# Data model: 460 Git Client sidebar fold state

## Group key

One foldable group of the sidebar.

| Kind | Key | Example | Default without a state |
|------|-----|---------|-------------------------|
| section | `S:<name>`, name ∈ `workspace`, `branches`, `tags`, `remotes`, `stashes` | `S:tags` | workspace, branches expanded; tags, remotes, stashes collapsed |
| branch folder | `F:<folder path>` (local branch name without its last part) | `F:feature/ui` | expanded |
| remote | `R:<remote name>` (remote-tracking name before its first `/`) | `R:origin` | expanded |

Validation (`SalGitSidebarKeyOk`): prefix `S:` / `F:` / `R:`, at least one byte after it, at most
1024 bytes, no `\n`, `\r`, NUL. Names are UTF-8 bytes, compared byte for byte.

## Fold state (per repository)

- **In a tab**: `CGcTabRepo::SidebarCollapsed` — the set of collapsed keys (what the sidebar
  draws from, `CGcSidebar::Rebuild`).
- **Stored**: `CGcRepoSettings::Sidebar` — its encoded form (`contracts/sidebar-state.md`);
  `""` = never stored.
- **Identity**: the repository's recent entry (`GcSameRepo`: identity = volume serial + file id
  when both known, else the top-level path).

## Lifecycle

```text
open tab ──GcAddRepoTab──▶ decode(Settings.Sidebar) ok? ─yes─▶ SidebarCollapsed = stored set
                                                     └─no──▶ SidebarCollapsed = defaults
toggle (click / Left / Right, allowed by SalGitSidebarCanToggle)
   ──▶ flip key ──▶ prune (only if Loaded && RefsOk) ──▶ Settings.Sidebar = encode(set)
   ──▶ GcRepoSetSidebar(identity, path, encoded)   (entry updated in place)
GcRepoTouch(copy)  ──▶ entry replaced, but an existing entry's Sidebar kept
core saves configuration ──▶ Recent\<n>\Sidebar (only with Save history on, only if not empty)
Remove from List / Clear History / trimmed from the recent list ──▶ state gone (defaults next time)
```

## Display rules (unchanged)

- An empty section is drawn collapsed whatever its state.
- While the branch filter holds text every group is drawn expanded.
- In both cases a click / Left / Right on the group does not change its state (FR-007).

## Bounds

- At most 256 keys stored (sections first); a decoded state is cut at 256 keys.
- A stored value above 1 MiB is not read (`GcGetU8`) → defaults.
