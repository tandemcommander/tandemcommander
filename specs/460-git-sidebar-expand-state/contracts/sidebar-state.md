# Contract: the Git Client's sidebar fold state (feature 460)

Internal to the plug-in `gitclient`; no plug-in interface change. Pure rules in
`src/common/salgitsidebar.h` (header-only), checked by `src/saltests/git460_tests.inc`.

## Stored form

Registry value `Sidebar` (`REG_BINARY`, UTF-8 bytes) in the plug-in's
`Recent\<n>` key (full storage contract: `specs/449-git-client-plugin/contracts/gitclient-storage.md`).

```text
1\n<key>\n<key>\n...
```

- The first line `1` is the format version. Any other start, or an empty / absent value, means
  *no state*: the defaults apply. Nothing is reported to the user.
- Keys as in `data-model.md`; sections first, then the other keys in byte order.
- `1\n` alone is a stored state with every group expanded (not the same as *no state*).
- Written only when not empty; obeys *Save history* with the rest of `Recent`.

## Rules (`salgitsidebar.h`)

| Function | Contract |
|----------|----------|
| `SalGitSidebarDefaultCollapsed()` | `{S:remotes, S:stashes, S:tags}` |
| `SalGitSidebarKeyOk(k)` | prefix `S:` / `F:` / `R:`, 3..1024 bytes, no `\n` `\r` NUL |
| `SalGitSidebarEncode(set)` | `1\n` + valid keys, sections first, at most `SALGIT_SIDEBAR_MAX_KEYS` (256) |
| `SalGitSidebarDecode(s, &set)` | false and `set` untouched when `s` does not start with `1\n`; else the valid keys (at most 256), true |
| `SalGitSidebarPrune(set, locals, remotes)` | keeps `S:*`; keeps `F:p` iff some local branch starts with `p/` and is longer; keeps `R:r` iff some remote-tracking short name starts with `r/` and is longer |
| `SalGitSidebarCanToggle(filtering, isSection, count)` | false while filtering or on a section with `count == 0` (WORKSPACE has `-1`) |

## Plug-in obligations

- `GcAddRepoTab` sets `SidebarCollapsed` from `Decode`, else the defaults.
- A toggle allowed by `CanToggle` prunes (only when the tab's refs were read: `Loaded && RefsOk`),
  encodes into `Settings.Sidebar` and calls `GcRepoSetSidebar`.
- `GcRepoTouch` never changes the `Sidebar` of an existing recent entry.

## Probe seam (window properties of the Git window)

- `TcGit.SideFold`: bit 0..4 = section workspace / branches / tags / remotes / stashes drawn
  collapsed; plus `count << 8` of collapsed branch folders and remotes drawn; 0 without a
  repository.
- `TcGit.SideSection`: the focused section 1..5, 0 when the focused row is not a section.
- Both removed at `WM_DESTROY`.
