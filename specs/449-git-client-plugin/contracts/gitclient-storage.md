# Contract: what the Git Client stores, and where (feature 449)

Binding; `PRIVACY.md` (closing change) describes exactly this.

## Registry (through `CSalamanderRegistryAbstract`, the plug-in key "Git Client")

In the portable edition the same values live in the portable copy's private hive (428).

| Value / key | Type | Content |
|---|---|---|
| `Version` | DWORD | 1. A higher value written by a later version → the plug-in loads what it knows and never rewrites values it does not know (FR-124) |
| `Options` key | values | refresh, diff (context, whitespace, tab width, font, code page, thresholds), dates (commit / author), confirmations of harmless operations, large-file threshold, recent-list size, *Allow force push*, background fetch (on/off, minutes), *Run Pull/Push/Fetch without dialog*, snapshot retention (days, count), history cap, toolbar hidden mask |
| `Window` key | values | placement per monitor layout (`Place_<hash>`), sidebar width, split ratios, column order / widths / hidden mask, diff window placement, side-by-side toggle |
| `Recent\<n>` (0…19) | key | `Path` (UTF-8), `Identity` (volume serial + file id, hex), `LastUse` (FILETIME), `Trust` (hash of the trust findings the user accepted, or empty), `View` (File Status / History), `Filters` (branch scope, remote, order, first parent, tags), per-repository answers (`PullMode`, `StashBeforePull`, `SignOff`, `PushAfterCommit`, `Protected` patterns, `NoLargeWarn` extensions, `CommitDate`); `Sidebar` (feature 460: the sidebar's collapsed groups, UTF-8 `1\n<key>\n...`, keys `S:<section>` / `F:<branch folder>` / `R:<remote>`, at most 256; absent = the defaults; changed only by `GcRepoSetSidebar`) |
| `OpenTabs` | string list | top levels of the tabs to restore at the next open (FR-013) |
| `WarnedGitVersions` | string | Git versions already warned about (security floor, Q076) |

With *Save history* off (`SALCFG_SAVEHISTORY`), `Recent` and `OpenTabs` are not saved and are
deleted when saving; `ClearHistory` empties them in memory, in open windows and in the stored
configuration (FR-119).

## Files (`GetUserDataFolderW(SALUSERDATA_LOCAL)\Git Client\`)

| File | Content | Lifetime |
|---|---|---|
| `repos\<identity>\draft.txt` | the unfinished commit message (UTF-8) | deleted after a successful commit (Q016) |
| `repos\<identity>\messages.txt` | the last 20 commit messages of the repository | kept; history rules as `Recent` |
| `repos\<identity>\journal.log` | operation journal (data-model.md) | last 500 entries |

`<identity>` = hex of the repository identity (no path text in the folder name). Nothing is
written into the repository by the plug-in except:

## Inside a repository (only on the user's action)

| What | When |
|---|---|
| `refs/tandem/safety/<UTC time>-<n>` (private refs, never pushed, never shown) | before a discard, a hard reset or a restore over local changes (Q052, Q054); pruned at 30 days beyond the newest 50 |
| what the user's Git operations write | the operations the user starts |
| `.git/config` entries | only through a confirmation naming them: local identity (Q038), long paths (Q077), remotes (Q079), LFS local install (Q069) |

## Outside (user-wide, only after a confirmation naming the file)

| What | When |
|---|---|
| `~/.gitconfig` `user.name` / `user.email` | identity dialog with "for all repositories" ticked (Q038) |
| `~/.gitconfig` `safe.directory=<path>` | *Trust this folder* (Q074) |
| `git lfs install` (user-wide filters) | the explicit second button (Q069) |

## Never stored

Passwords, tokens, passphrases, URLs with an embedded password (redacted / refused, Q087), the
command log (memory only, Q088), avatars or any downloaded image (Q086).
