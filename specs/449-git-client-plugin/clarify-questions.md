# Feature 449 — Git Client plug-in: clarify questions

## Purpose and how to answer

This file consolidates the open questions of the seven research documents in
`specs/449-git-client-plugin/research/` (238 source questions: UX-Q01..42,
ENG-Q01..30, PLG-Q01..29, DSN-Q01..32, WF-Q01..45, SET-Q01..32, GR-Q01..28)
into **94 questions, one per real decision**. Duplicates asked from different
angles are merged; where the research documents recommended different answers,
the *Context* line says so and the recommendation explains the choice.
67 source questions with one sane answer (or an answer implied by another
question) are not asked; they are listed in *Settled without asking* at the
end with the default taken — object to any of them by its row number (S01…).

**How to answer**: one line per question, e.g. `Q001: A, Q002: B,
Q007: custom — "Git" / gitclient`. You may answer only some questions; an
unanswered question takes its recommended option **only if you say so**
(e.g. "all others: recommended").

**Terms used in the options**

- **449** / **MVP** — what feature 449 itself delivers; its extent is decided
  by Q001. The research documents use "MVP" for the first usable client; with
  Q001 = A (recommended) that is everything of I1–I4. If Q001 = B, an "MVP"
  answer for an operation of increment I4 (branches, merge, tags, stash,
  checkout, conflicts, reset) means "in the I4 follow-up item, with this
  decision copied into its *Decisions*".
- **Phase 2** — a planned follow-up backlog item. **Later** — not planned.
- **Interface 111** — the next plug-in interface version (the tree is at 110).

## Contents

| Theme | Questions | Count |
|--------|--------|--------|
| A. Scope, phases and delivery | Q001–Q008 | 8 |
| B. Opening the Git window | Q009–Q017 | 9 |
| C. Window layout and views | Q018–Q027 | 10 |
| D. History view and commit graph | Q028–Q035 | 8 |
| E. File Status, staging and committing | Q036–Q040 | 5 |
| F. Diff viewer | Q041–Q044 | 4 |
| G. Remotes and synchronisation | Q045–Q051 | 7 |
| H. Branches, merge, rebase, reset, stash, tags and data safety | Q052–Q065 | 14 |
| I. Conflicts and external tools | Q066–Q067 | 2 |
| J. Git LFS | Q068–Q072 | 5 |
| K. Git executable, environment and security | Q073–Q077 | 5 |
| L. Settings and stored state | Q078–Q079 | 2 |
| M. Visual design, theme and icons | Q080–Q085 | 6 |
| N. Privacy | Q086–Q088 | 3 |
| O. Translations, help and documentation | Q089–Q092 | 4 |
| P. Testing, performance and quality | Q093–Q094 | 2 |
| **Total** | | **94** |
| Settled without asking | S01–S58 | 58 rows, 67 source IDs |
| Source ID → question mapping | all 238 source IDs | |

## Top 15 decisions

Start here — these shape the scope, the safety model or the privacy claim of
the whole feature.

1. **Q001** — what feature 449 itself delivers (increment split).
2. **Q002** — when the plug-in is enabled in the default build (PRIVACY.md, shipping).
3. **Q003** — plug-in interface 111 (core services for F3/F4, Terminal, File Comparator).
4. **Q010** — repository tabs or one window per repository.
5. **Q009** — the default keyboard shortcut.
6. **Q036** — hunk and line staging in 449.
7. **Q041** — diff view technology (custom GDI vs WebView2).
8. **Q052** — safety net for discarded changes ("never lose the user's data").
9. **Q055** — operation journal with *Undo last operation*.
10. **Q045** — background fetch (network without user action).
11. **Q073** — trust check of an unknown repository's configuration (code execution).
12. **Q086** — avatars (third-party network requests).
13. **Q029** — how much history loads (memory and speed on big repositories).
14. **Q066** — conflict resolution tools.
15. **Q068** — repository uses LFS but Git LFS is missing.

## A. Scope, phases and delivery

### Q001 — What feature 449 itself delivers
**Sources**: SET-Q26
**Question**: Which increments does feature 449 deliver, and which become follow-up backlog items?
**Context**: SET proposes four increments. **I1**: plug-in skeleton, settings, git detection, repository discovery, open command + shortcut, window shell (tabs, toolbar, sidebar), read-only History (log, graph, details, changed files, diff), command log, trust prompt. **I2**: File Status (stage/unstage file/hunk/line, discard, commit, amend, draft, identity prompt). **I3**: remotes (fetch/pull/push, progress, credentials, LFS transfers, error classification — the first network use, so a PRIVACY.md change). **I4**: branches, merge, tags, stash, checkout, conflict states, reset, revert, cherry-pick. The backlog splits an item only in extreme cases, so the split must be fixed now; every later "MVP" in this file means "delivered by 449" as decided here.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 449 = I1–I4 (SourceTree daily-use parity), each increment its own `[449]` commit with its probes and review; every Phase 2 item becomes a backlog item with these answers copied into its *Decisions* | One delivery brings a complete daily-driver client; a long feature with four review rounds |
| B | 449 = I1–I3; I4 and every Phase 2 item become backlog items | A usable client (browse, commit, sync) sooner; a conflicted pull, a checkout or a stash still needs a terminal or SourceTree until I4 lands |
| C | 449 = I1 only (read-only History); each later increment its own item | Smallest risk per step; long road to a useful client |
**Recommendation**: A (changed from SET's I1–I3 when the spec was written). The maintainer asked for a major, fully functional extension; without I4 a pull that stops in conflicts cannot be finished in the client, so it cannot replace SourceTree. I4's data-safety surface (theme H) is the reason to do it with the safety model of I2 already in place, not a reason to postpone it; the backlog splits an item only in the extreme case, so the increments stay commits of one feature.

### Q002 — Enabled in the default build
**Sources**: PLG-Q03, SET-Q25
**Question**: When does `plugins.cfg` get `gitclient=on` (built, shipped in the installer, portable ZIP and winget, loaded for everyone)?
**Context**: `off` plug-ins are not compiled, so code kept `off` on `main` rots unbuilt. `on` requires, in the same change, PRIVACY.md (a newly enabled plug-in, network operations) and all 8 enabled languages. PLG recommends `off` during development and `on` in the release that completes the MVP ("no half-finished plug-in ships"); SET recommends `on` from the first shippable increment. Both positions meet if 449's delivered scope (Q001) is that first shippable increment.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | `on` in the change that closes 449 (the scope of Q001), together with PRIVACY.md and translations | Only a complete delivered scope ships; nothing sits unbuilt on `main` |
| B | `on` from the first commit that lands on `main` | A release in between ships an incomplete client; PRIVACY.md changes early |
| C | `off` until I4 (SourceTree parity) is also done | Shipping waits for another feature; 449's code stays unbuilt on `main` meanwhile |
**Recommendation**: A reconciles PLG and SET: a finished scope ships, and it is built from the moment it lands.

### Q003 — Plug-in interface 111 in this feature
**Sources**: PLG-Q13
**Question**: Does 449 extend the plug-in interface (110 → 111) with core services the Git window needs?
**Context**: Today a plug-in cannot open a file in the user's F3 viewer / F4 editor by the program's associations, start the user's configured Command Shell (feature 071), compare two files in File Comparator unless it is loaded (fcremote), or read the *Icon style* / *Tab style* settings. Workarounds: `ViewFileInPluginViewer`, Windows association for edit, fcremote only when loaded, no Terminal. The ABI is append-only; a change needs a contract in `specs/449-*/contracts/` and `spl_vers.h` history. PLG's question recommends one contract with five services, while its own Recommendation 12 lists the interface as Phase 2 — the document is inconsistent.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | One contract 111 in 449: `ViewFileW`, `EditFileW`, `OpenCommandShellW`, `CompareFilesW`, `GetIconSet` | Clean F3/F4, Terminal and Compare from the start (Q022, Q026, Q067, Q080); core change and review inside 449 |
| B | 111 with `ViewFileW` / `EditFileW` only; the rest later | Smaller core change; Terminal and Compare use workarounds or wait; a second bump later |
| C | No interface change in 449 | Plug-in-only feature; F3/F4, Terminal and Compare weaker or missing |
**Recommendation**: A — one append-only contract is cheaper than two successive bumps, and Terminal and F3/F4 are daily buttons that should follow the user's own configuration.

### Q004 — Hosting integration (Remote button, pull requests, accounts)
**Sources**: UX-Q37
**Question**: Is any integration with hosting services (GitHub, GitLab, Bitbucket) in scope?
**Context**: SourceTree's toolbar has *Remote* (opens the hosting web page), plus *Create pull request* and account management (OAuth). Each URL the program opens is a "link in the program" for PRIVACY.md; accounts need credential storage and provider APIs. UX recommends none, at most *Copy remote URL* / *Open remote in browser* on an explicit click in Phase 2.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | None in 449; Phase 2: *Copy remote URL* and *Open remote in browser* on an explicit click, no accounts; no *Remote* toolbar button | Provider-neutral; a small PRIVACY.md "links" line in Phase 2 |
| B | A + *Create pull request* via provider URL patterns in Phase 2 | Convenience; per-provider URL rules to maintain |
| C | Accounts like SourceTree | Large: OAuth, credential storage, provider APIs, privacy text |
**Recommendation**: A keeps the plug-in provider-neutral and the privacy claim simple.

### Q005 — Features left out of the plan (Later)
**Sources**: UX-Q08, WF-Q27, UX-Q38, PLG-Q23
**Question**: Do you confirm that Git-flow, Custom Actions and a "Git" submenu in the panels' context menu are not part of 449 and not planned (Later at most)?
**Context**: Git-flow needs the `git flow` extension (or a reimplementation), a menu and three dialogs; few users rely on it — UX and WF both say Later and omit its toolbar slot. Custom Actions (user scripts with $REPO/$FILE/$SHA) overlap Tandem's user menu. A panel context-menu submenu needs a new core API (plug-ins cannot add items there today). Any single item can be pulled in by answering "custom".
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | All three Later; no Git-flow toolbar slot | Smaller scope; no dead toolbar buttons |
| B | Git-flow as a Phase 2 item (using an installed `git flow`), the others Later | Extension detection; one more toolbar button later |
| C | A, but reserve the panel context-menu API in interface 111 now | Bigger 449 review; avoids a later ABI bump |
**Recommendation**: A — none is needed for daily Git work, and each brings its own dependency or core API.

### Q006 — Smaller features deferred to Phase 2
**Sources**: WF-Q24, WF-Q22, WF-Q38, WF-Q41, GR-Q08
**Question**: Do you confirm that these become Phase 2 items rather than part of 449: squash merge, renaming a branch on the remote, *Clean* (remove untracked files), visual image diff, stashes as rows in the History graph?
**Context**: Squash merge leaves the branch looking unmerged (deleting it then needs `-D`). Remote rename = push new + delete old + set upstream (contains a remote delete). Clean: build outputs are ignored files and cleaning can be huge; the proposal is untracked only, with a preview and the Recycle Bin, never ignored files. Image diff: WIC side-by-side preview, useful for this project's own icon work. Stash rows: SourceTree lists stashes only in the sidebar. Every research document recommends Phase 2 for each; answer "custom" to pull single items into 449.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | All five Phase 2 | Smaller 449; stashes still in the sidebar; images show "binary changed" with sizes |
| B | Image diff in 449, the rest Phase 2 | Visible benefit for icon work; one more viewer component in 449 |
| C | All five in 449 | Larger 449 |
**Recommendation**: A — each is self-contained and can follow without reworking 449's design.

### Q007 — Plug-in name
**Sources**: PLG-Q02
**Question**: What are the user-visible name and the internal (folder / DLL / registry key) name?
**Context**: The internal name is permanent (`src/plugins/<name>`, `<name>.spl`, registry key, `plugins.cfg` entry). The display name appears in menus, the Plugins Manager, the taskbar and translations (pinned).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | "Git Client" / `gitclient` | Matches the request; neutral |
| B | "Git" / `git` | Shortest; a `git` folder is easily confused with the tool in paths and logs |
| C | "Tandem Git" / `tandemgit` | Branded; translation pin needed |
**Recommendation**: A uses the maintainer's own wording and cannot be confused with git itself.

### Q008 — Backlog area for follow-up items
**Sources**: SET-Q27
**Question**: Should the backlog get a new area `git-client` for the Git Client's follow-up items?
**Context**: With Q001, Q005 and Q006 as recommended there will be about ten follow-up items. Without a new area they go under `other-plugins`; a new area changes the backlog format (feature 242 contract, `bin/backlog.sh` validation, legend).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, `git-client`, added (tool, contract, legend) in 449 | Clean filtering in the backlog app |
| B | Use `other-plugins` | No tool change |
| C | `other-plugins` now, a new area once more than 10 items exist | Decision deferred; re-tagging later |
**Recommendation**: A — the follow-up list is already known to be long.

## B. Opening the Git window (shortcut, start folder, repository discovery, tabs/windows, lifetime)

### Q009 — Default keyboard shortcut
**Sources**: PLG-Q01
**Question**: Which default shortcut opens the Git window?
**Context**: Ctrl+Shift+G (VS Code's Source Control) belongs to the core in browser-like tab mode (*Go to Shortcut*, feature 312, `saltabs.cpp:209`, handled before plug-ins); the Plugins Manager refuses it, and with that mode on it would silently do Go to Shortcut. Alt+Shift+G is free in the program and every plug-in and works from the panel and the command line, but is typed into quick search while *Alt+letter starts quick search* is on (default off). Ctrl+Shift+Y / K have no conflict but no mnemonic. Users can rebind in Plugins Manager ▸ Keyboard Shortcuts.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Alt+Shift+G | No core change; mnemonic; with Alt+letter quick search on, use Ctrl+I or the menu |
| B | Ctrl+Shift+G, moving 312's *Go to Shortcut* to another key | VS Code habit; core, help and tests change; browser-mode users relearn |
| C | Ctrl+Shift+Y (or K) | Fits the in-tree Ctrl+Shift convention; no caveats; no mnemonic |
| D | No default; the user assigns one | Nothing to defend; poor discoverability |
**Recommendation**: A — the only mnemonic key that needs no core change, with a caveat only in a non-default mode.

### Q010 — Repository tabs or one window per repository
**Sources**: UX-Q01, PLG-Q04
**Question**: Does one Git window host several repositories as SourceTree-style tabs, or does each repository get its own window?
**Context**: The screenshot shows repository tabs (`tandemcommander × + ▾`). UX recommends one window per repository first (no tab strip, New-tab page or tab persistence) and tabs in Phase 2; PLG recommends one window with tabs from the start (one UI thread, one placement, tab identity = git's toplevel compared with `salsamefile.h`, linked worktrees as separate tabs) and *Open in New Window* in Phase 2. SET's I1 also lists tabs in the window shell.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | One window with repository tabs in 449; *Open in New Window* in Phase 2 | SourceTree layout; tab strip and persistence to build; one taskbar button |
| B | One window per repository in 449; tabs in Phase 2 | Smallest first step; many taskbar buttons; lifetime and threading redone later |
| C | Tabs that can be torn off into their own windows from the start | Most flexible; most work |
**Recommendation**: A (PLG) — the maintainer asked for SourceTree's layout, the tab strip is in the reference, and starting with separate windows would mean redoing lifetime and threading when tabs come.

### Q011 — Closing Tandem Commander while a git operation runs
**Sources**: PLG-Q18
**Question**: What happens when the user closes Tandem Commander while a push, pull, rebase or commit runs in the Git window?
**Context**: A killed git leaves `index.lock` or a half-done operation. Project close rules (080, 088, 118, 143): decide at the question without side effects; a window with nothing to lose declares `SetWindowClosesUnattended`; an installer's unattended close is refused while work runs. Local writes are never cancelled (settled, S11).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Ask "Wait for it / Cancel closing"; never kill git; an unattended close is refused while a write runs | Safe; exit may be delayed |
| B | Close the window and let git finish unseen | Fast exit; output and credential prompts lost |
| C | Refuse to close until the operation ends | Simple; annoying |
**Recommendation**: A follows the project's close rules and never leaves a repository half-written.

### Q012 — Start folder when the panel is not a plain disk folder
**Sources**: PLG-Q05, PLG-Q10
**Question**: What does the shortcut do when the active panel shows the inside of an archive, or a plug-in file system (FTP, SFTP, …)?
**Context**: The Command Shell already uses "the folder containing the archive" (`cmdshell.cpp:72-77`). For a plug-in file system the panel's last disk path (`GetLastWindowsPanelPath`) exists but may lead to an unrelated repository. The command stays always enabled (a disabled item swallows its hot key silently) and explains every refusal.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Archive → its containing folder; plug-in file system → a message offering *Open Recent Repository* / *Browse…* | Consistent with the Command Shell; honest for remote file systems |
| B | Refuse both with a message | Strict; one more "nothing happened" |
| C | Archive → containing folder; plug-in file system → the panel's last disk path, silently | Never refuses; may open an unexpected repository |
**Recommendation**: A reuses an existing program rule and never opens something the user did not point at.

### Q013 — Cursor on a repository folder
**Sources**: PLG-Q06
**Question**: When the panel's folder is in no repository but the focused item is a folder that is a repository root, does the Git window open that repository?
**Context**: The common case is standing in `D:\Projects` with the cursor on a project folder. Always preferring the focused folder would open a nested repository even from inside an outer one.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, but only when the panel folder itself is in no repository | Fast and unsurprising |
| B | Yes, always prefer the focused folder when it is a repository root | Surprising inside an outer repository |
| C | No, only the panel folder counts | Simplest; extra navigation |
**Recommendation**: A covers the common case without changing behaviour inside a repository.

### Q014 — Nested repositories and submodules
**Sources**: UX-Q41, PLG-Q08
**Question**: When the start folder is inside a submodule or a nested independent repository, which repository opens?
**Context**: git's own answer (`rev-parse --show-toplevel`) is the innermost repository, and SourceTree does the same; `--show-superproject-working-tree` tells whether it is a submodule. UX and PLG agree.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | The innermost; the window offers *Open containing repository* when there is one | Same as git and SourceTree; one click to the outer project |
| B | The outermost (superproject) | Surprising inside an independent nested repository |
| C | Ask whenever it is ambiguous | Extra prompt |
**Recommendation**: A — predictable and identical to the command line.

### Q015 — Start folder in no repository: Initialize and Clone
**Sources**: UX-Q33, PLG-Q09
**Question**: What does the Git window offer when the start folder is in no repository, and are Clone and Initialize part of 449?
**Context**: SourceTree has a New-tab page (Clone / Add / Create). UX recommends *Initialize repository here* first and Clone in Phase 2; PLG recommends a chooser with *Recent* / *Browse* / *Clone into this folder* / *Initialize here* in the MVP. Clone needs URL input, credentials, progress and LFS handling — the same machinery as I3 (remotes). `git init` never runs without the user's click.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Chooser: Recent / Browse / Initialize here / Clone into this folder; Clone delivered with the remotes increment (I3) | Every start covered; Clone reuses I3's progress and credential code |
| B | Recent / Browse / Initialize in 449; Clone in Phase 2 | Smaller 449; users clone in a terminal |
| C | A plain message | Least useful |
**Recommendation**: A (PLG) — once fetch/pull/push exist, Clone costs little more, and a dead end at "not a repository" would be the first impression.

### Q016 — Unfinished commit message
**Sources**: PLG-Q19, SET-Q14
**Question**: Where is a typed but not yet committed commit message kept, per repository?
**Context**: A message held only in the window is "work to lose", which blocks unattended close for installer updates (080, 118). PLG recommends a file per repository in `GetUserDataFolderW(SALUSERDATA_LOCAL)`, deleted after a successful commit; SET recommends the plug-in's configuration with the recent-repository entry, saved when typing pauses. Both reject writing into `.git/`. PRIVACY.md mentions drafts either way.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | A file per repository in the plug-in's user-data folder, written when typing pauses, deleted after a successful commit | Survives crashes without a configuration save; the window can declare "nothing to lose" |
| B | In the plug-in's configuration (registry or portable hive) with the recent entry | No files to clean; safe only after a configuration save |
| C | Not kept; an unsaved message blocks unattended close and asks on a normal close | Nothing stored; installer updates wait |
**Recommendation**: A (PLG) — a crash or an update must not lose a long message, and the configuration is saved only at certain moments.

### Q017 — Recent repositories
**Sources**: UX-Q34, PLG-Q21, SET-Q18
**Question**: How many recent repositories are kept, where are they listed, and do they behave as history?
**Context**: Tandem's panels, hot paths and directory history already lead to repositories, so SourceTree's bookmarks sidebar (Ctrl+B) would duplicate them. UX: a recent list in the File menu. PLG: 10 entries in the Plugins submenu and the "not in a repository" chooser. SET: 20 entries with history semantics (*Clear History* clears them, *Save history* off does not store them); pinned repositories as a Phase 2 user list.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 20 recent, in the Git window's File menu, the Plugins submenu and the chooser; history semantics; pinned list Phase 2 | Consistent with the core's history rules |
| B | 10 recent, same places and semantics | Shorter menus |
| C | SourceTree bookmarks sidebar + recent, not cleared by *Clear History* | Duplicates Tandem features; contradicts the history contract |
**Recommendation**: A — the history semantics follow the plug-in API contract; 20 (SET) suits someone switching among many repositories and still fits a menu.

## C. Window layout and views (toolbar, sidebar, menus, panes)

### Q018 — Search view
**Sources**: UX-Q02, WF-Q39
**Question**: Is SourceTree's third view, *Search* (commit messages, file changes = pickaxe, authors), part of 449?
**Context**: File Status and History cover daily work. Pickaxe search (`-S` / `-G`) took 4.0–6.6 s on this 3,053-commit repository and needs streaming and cancel. The History's filter bar already filters by author, message and SHA. UX and WF both recommend Phase 2.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Phase 2; the sidebar shows File Status and History in 449 | Smaller 449; History filters cover the common searches |
| B | Search view in 449 for messages and authors; pickaxe in Phase 2 | A third view early that adds little beyond the History filter |
| C | Full Search view incl. pickaxe in 449 | Parity; async search machinery in 449 |
**Recommendation**: A — both documents agree, and the History filter covers the common searches.

### Q019 — Where the diff lives in the History view
**Sources**: UX-Q05, DSN-Q25
**Question**: In the History view, where is the diff of the selected file shown?
**Context**: The screenshot's bottom-right pane shows the commit details (SHA, parents, author, message, avatar) with diff chrome (⚙, •••) above them; SourceTree switches that pane between details and diff. UX and DSN both recommend splitting the bottom-right pane.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Bottom-right split: details on top (collapsible, auto height), diff below | Everything visible at once; one more splitter |
| B | Bottom-right toggle or tabs *Details* / *Diff* | More room for the diff; an extra click |
| C | Three columns: files / diff / details | Needs a wide screen |
**Recommendation**: A — both documents agree and nothing is hidden.

### Q020 — Toolbar style
**Sources**: DSN-Q02
**Question**: Large SourceTree-style toolbar buttons (≈24 px icons with labels below) or Tandem's compact toolbar?
**Context**: The toolbar is the most visible part of "the same layout as SourceTree". The core's `CGUIToolBar` cannot put labels below icons, so the large style is a custom toolbar window (≈56 DIP high); the compact style (≈28 DIP) is cheap.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Large with labels below; a compact option in Phase 2 | Looks like SourceTree; custom toolbar (medium effort) |
| B | Compact only (16 px, core toolbar) | Cheapest; looks like Tandem rather than SourceTree |
| C | Large only, never compact | No compact mode for small screens |
**Recommendation**: A — it is the defining look of the reference; small screens get the compact mode later.

### Q021 — Toolbar buttons and customisation
**Sources**: UX-Q09, DSN-Q03
**Question**: Which buttons does the toolbar have, and can users rearrange or hide them?
**Context**: SourceTree: Commit, Pull, Push, Fetch | Branch, Merge | Stash, Discard, Tag … Git-flow, Remote, Terminal, Explorer, Settings. Git-flow and Remote depend on Q005 and Q004, Terminal and Explorer on Q022 and Q023. Customisation needs a dialog, persistence and translations; the core's toolbar customisation cannot be reused (no labels below). Unavailable commands are greyed with the reason in the tooltip (settled, S38).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Commit, Pull, Push, Fetch, Branch, Merge, Stash, Discard, Tag … Terminal, Show in Panel, Settings, plus Refresh; fixed set | Every button works offline; smallest scope |
| B | A + hide/show per button from the toolbar's context menu | Small persistence work |
| C | Full customisation like Tandem's toolbars | Large; nothing reusable |
**Recommendation**: A — a fixed SourceTree set is what the maintainer described; customisation can follow if asked for.

### Q022 — Terminal button
**Sources**: UX-Q10, PLG-Q14, WF-Q34
**Question**: What does the *Terminal* button open (in the repository root)?
**Context**: SourceTree opens Git Bash. Tandem has a configurable Command Shell (feature 071, presets) that a plug-in cannot start today (needs `OpenCommandShellW`, Q003). The documents disagree: UX — the terminal Tandem uses for its command line; PLG — the user's Command Shell via interface 111; WF — an own setting (Git Bash / Windows Terminal / PowerShell / cmd / custom), default Git Bash.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | The user's Tandem Command Shell (071 preset) in the repository root, via `OpenCommandShellW` | One terminal configuration in the program; needs Q003 = A |
| B | Git Bash of the detected git installation, always | SourceTree-like; ignores the user's 071 choice |
| C | Own setting in the Git Client (Git Bash / Windows Terminal / PowerShell / cmd / custom), default Git Bash | Flexible; duplicates 071's configuration |
**Recommendation**: A (UX, PLG) — the user already chose a shell in Tandem and a second configuration would drift; if Q003 is not A, C with default Git Bash is the fallback.

### Q023 — Explorer button and Show in Panel
**Sources**: UX-Q10, PLG-Q15
**Question**: What replaces SourceTree's *Explorer* button?
**Context**: Tandem is itself a file manager. UX: navigate the active panel to the repository root, Shift+click = Windows Explorer. PLG: *Show in Panel* as the button (focuses the repository root or the selected file via `FocusNameInPanel` / `ChangePanelPath`), *Open in Explorer* in the menu. The receiving panel is the active one (settled, S19).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Button *Show in Panel*; *Open in Explorer* in the menu and on Shift+click | Native to the host; Explorer still one step away |
| B | Two buttons, *Show in Panel* and *Explorer* | More toolbar width |
| C | Explorer only, as SourceTree | Ignores the host |
**Recommendation**: A merges both proposals; the link to the panels is the plug-in's main advantage over SourceTree.

### Q024 — Progress and output of operations
**Sources**: UX-Q26, ENG-Q18
**Question**: How are running operations and their git output presented?
**Context**: SourceTree's modal progress dialog blocks the window (a known weakness). UX recommends a non-modal progress strip with *Show output* / *Cancel* and one write operation at a time; ENG recommends a progress dialog with the last lines that stays open with the full output on failure, plus a session *Output log*. Hook output and `remote:` messages (e.g. pull-request links) matter even on success.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Non-modal progress strip (last line, *Show output*, *Cancel* where allowed); on failure an error panel with the full output; all output in the command log (Q088); one write per repository at a time | Window stays usable; nothing lost |
| B | Modal progress dialog with the last lines, open on failure (SourceTree, ENG) | Simpler concurrency; window blocked |
| C | Status bar text only, output only on failure | Little feedback; `remote:` messages lost |
**Recommendation**: A (UX) with ENG's failure handling — a long push does not block the window, and the command log keeps every success message.

### Q025 — Menu bar
**Sources**: DSN-Q29, UX-Q40
**Question**: Does the Git window have SourceTree's menu bar (File / Edit / View / Repository / Actions / Tools / Help), and what does it contain before every function exists?
**Context**: A menu bar gives F10/Alt keyboard access and discoverability for ≈20 DIP. DSN recommends always visible; UX recommends SourceTree's names and order with only implemented items (no dead entries).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Always visible; SourceTree's menu names and order; only implemented items | Familiar structure; no dead items |
| B | Always visible; full SourceTree tree with unimplemented items disabled | Shows the roadmap; confusing |
| C | Hidden, shown on Alt | Saves 20 DIP; less discoverable |
**Recommendation**: A — familiar and honest.

### Q026 — Keyboard map inside the Git window
**Sources**: UX-Q11, GR-Q20, WF-Q33
**Question**: Which shortcuts does the Git window use?
**Context**: SourceTree: Ctrl+1/2/3 (views), F5, Ctrl+Shift+C/L/P/F/B/M/T/S/R/U (the toolbar actions: commit, pull, push, fetch, branch, merge, tag, stash, …), Ctrl+D (diff), Ctrl+Enter (commit). GR adds for History: Alt+Down/Up (parent/child), Alt+Left/Right (selection history), Ctrl+J (Jump to), Ctrl+C (copy SHA). WF adds Tandem's F3 (view; historical versions via a temporary file) and F4 (edit; working file only) in file lists. All keys are window-local.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | SourceTree's set verbatim + GR's History navigation + F3/F4 in file lists | No relearning for SourceTree users; panel habits kept; documented in help |
| B | Tandem-style keys (F-keys like a commander) | A new mapping to learn |
| C | A + user remapping | Extra configuration UI |
**Recommendation**: A — the three sets do not collide and serve both kinds of users.

### Q027 — Small windows
**Sources**: DSN-Q24
**Question**: Is a progressive collapse for narrow windows acceptable, with a minimum size of 720 × 480 DIP?
**Context**: A laptop at 150 % scaling has ≈1280 × 800 DIP. DSN proposes collapsing in steps: toolbar labels → right toolbar group → columns → sidebar → stacked lower area. SourceTree simply clips.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Progressive collapse, minimum 720 × 480 DIP | More layout code, tested at 4 widths |
| B | Fixed larger minimum (1024 × 640), no collapse | Simpler; unusable on small screens |
| C | Scrollable window | Unusual for a desktop tool |
**Recommendation**: A keeps the window usable on laptops at high scaling.

## D. History view and commit graph

### Q028 — Commit graph in 449
**Sources**: UX-Q06
**Question**: Is the full lane graph (coloured lanes, merge lines) required in 449, or is a simplified graph acceptable first?
**Context**: The graph is SourceTree's visual signature and one of the larger custom-drawing tasks (lane algorithm, per-theme palette, anti-aliasing — Q083). Settled details: angular lines as SourceTree (S46), colours by lane occupancy (S47), per-theme palette (S25).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Full graph in 449 | Looks like SourceTree from day one |
| B | Dots and parent lines without colours first | Faster; a visible gap to the reference |
| C | No graph in 449 | Contradicts "the same layout" |
**Recommendation**: A — the graph is what makes the History look like SourceTree.

### Q029 — How much history loads
**Sources**: UX-Q29, ENG-Q21, GR-Q06
**Question**: Does the History load all commits, a capped number, or batches?
**Context**: Measured: this repository has 3,053 commits; the topology (`rev-list --parents`) is 82 B/commit and 71–75 ms; full rows cost ≈130–224 B/commit; the Linux kernel (1.3 M commits) would need ≈200 MB and tens of seconds. UX recommends the topology of all commits with details loaded lazily per visible row; ENG streams the whole history (first screen after ~200 commits); GR caps at 50,000 rows (≈10 MB, configurable) and continues automatically on scroll / Jump to / *Load all*. SourceTree loads batches ("log rows per load").
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Stream in the background up to 50,000 commits (setting); continue automatically on scroll, Jump to or *Load all*; first rows painted at once | Whole history of almost every repository; bounded memory on giant ones |
| B | Topology of all commits + details lazily per visible row | Correct graph and Jump to everywhere; a more complex cache |
| C | Stream everything, always | Simplest; ≈200 MB on Linux-size repositories |
| D | Batches of N rows (SourceTree) | Simple; graph and Jump to limited to loaded rows |
**Recommendation**: A (GR) — complete for repositories of any normal size and bounded for giant ones; B's lazy detail cache remains an optimisation the plan may add behind the same UI.

### Q030 — Repository without a commit-graph file
**Sources**: GR-Q18
**Question**: When a large repository has no commit-graph file (history loads slowly), what does the plug-in do?
**Context**: Linux kernel: 7–11 s to the first rows without a commit-graph, 0.03 s with one. Writing it (`git commit-graph write --reachable --changed-paths`) changes the user's repository (`git gc --auto`, `git maintenance` and `fetch.writeCommitGraph` write it too). GR's requirement: never written without an explicit user action.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | A hint with an *Optimize history loading* button, only above a size threshold | The user decides; one click |
| B | Write it automatically in the background | Always fast; a silent write into the repository |
| C | Do nothing, show progress | No write; slow repositories stay slow |
**Recommendation**: A — the gain is large, but writes into the user's repository happen only on request.

### Q031 — History default filters
**Sources**: UX-Q28, GR-Q03, GR-Q04
**Question**: What are the History's default filters: branch scope, *Show Remote Branches*, order?
**Context**: SourceTree defaults: All Branches, Show Remote Branches on, Date Order. This repository has 139 local and 453 remote branches, so "all + remote" is busy. Date and Ancestor order cost the same with a commit-graph (measured). Filters are remembered per repository, column layout globally (settled, S45).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | SourceTree defaults (All Branches, remote on, Date Order), remembered per repository | Familiar |
| B | Current Branch, remote off, Date Order | Quieter on big repositories |
| C | All Branches, remote off, Ancestor Order | Calmer graph |
**Recommendation**: A — UX and GR agree; each repository can change it once.

### Q032 — File history and Blame
**Sources**: UX-Q19, WF-Q40
**Question**: When do *Log Selected* (file history) and *Blame / Annotate* come, and are they also offered from the panel for the file under the cursor?
**Context**: Blame is cheap (0.24 s for 5,371 lines here) but needs its own view; file history reuses the History list and follows renames by default (settled, S57). Offering both from the panel (plug-in menu) is an integration only a file manager can give. UX and WF both say Phase 2.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Phase 2, from the Git window and from the panel (plug-in menu) | Strong differentiation; smaller 449 |
| B | File history in 449 (Git window only), Blame in Phase 2 | File history reuses the History view cheaply |
| C | Both in 449 | Larger 449 |
**Recommendation**: A — both documents agree; the panel entry point makes it worth designing as its own item.

### Q033 — Ref badge style
**Sources**: DSN-Q11
**Question**: How do branch and tag badges ("chips") in the Description column look?
**Context**: SourceTree uses mostly one light-blue chip, the type shown by an icon. DSN proposes typed colours with icons, contrast-checked in both themes: current branch filled blue, local branch blue outline, remote grey, tag yellow, stash purple, detached HEAD red.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Typed colours + icons | Scannable; contrast-checked |
| B | SourceTree-uniform light-blue chips, type only by icon | Closer to SourceTree; types harder to tell apart |
| C | Text prefixes without chips | Cheapest; cramped |
**Recommendation**: A — with hundreds of refs the type must be visible at a glance.

### Q034 — Local and remote branch at the same commit
**Sources**: DSN-Q12, GR-Q13, GR-Q17
**Question**: When `main` and `origin/main` point at the same commit, is that one combined chip or two, and is `origin/HEAD` shown?
**Context**: With 139 local and 453 remote refs, duplicates dominate the column. DSN recommends one `main` chip with a small cloud glyph ("in sync with origin"; the tooltip lists both); GR recommends two chips as SourceTree. GR recommends hiding `origin/HEAD`, which duplicates `origin/main` almost everywhere.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | One chip with a cloud glyph when in sync; `origin/HEAD` hidden | Saves width; the tooltip keeps the information |
| B | Two chips as SourceTree; `origin/HEAD` hidden | Faithful; wider |
| C | A user option between both | Two designs to test |
**Recommendation**: A (DSN) — with 453 remote branches the saved width is real, and nothing is lost.

### Q035 — Date and Author columns
**Sources**: UX-Q39, GR-Q10, GR-Q11, GR-Q12
**Question**: How are the Date and Author columns formatted, and which date is shown?
**Context**: SourceTree shows `d MMM yyyy H:mm`, `Name <email>` and the commit date. UX recommends SourceTree's format through the Windows locale and the author name only; GR recommends the locale's short date + time as the panels show it (`3. 12. 2026 16:25`), commit date by default (it matches Date Order) with author date as an option, name only with the e-mail in the tooltip and details, `.mailmap` respected.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Locale short date + time as in the panels; commit date (author date as an option); author name only, e-mail in tooltip and details, `.mailmap` respected | Consistent with Tandem; compact |
| B | SourceTree style with month abbreviation (`3 pro 2026 16:25`); `Name <email>` | Matches the screenshot; wider |
| C | Relative dates ("2 hours ago") with the exact date in a tooltip, switchable | Modern; one more setting |
**Recommendation**: A (GR) — the same date look as the panels beside it; the difference to SourceTree is cosmetic.

## E. File Status, staging and committing

### Q036 — Hunk and line staging
**Sources**: UX-Q04, WF-Q01
**Question**: Are staging, unstaging and discarding of hunks and of selected lines part of 449?
**Context**: Partial staging builds a patch from the diff and applies it with `git apply --cached`; line staging needs line selection in the diff view and exact byte fidelity (CRLF, no newline at end, encodings) — the riskiest code. UX recommends hunks first and lines in Phase 2; WF recommends both at once (SourceTree's signature feature), with a pure patch builder covered by `saltests` and probes.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Hunks and lines in 449; pure patch builder + saltests + probes | Daily-driver parity with SourceTree; the diff view's selection model is designed once |
| B | Hunks in 449, lines in Phase 2 | Smaller; the diff view is reworked later |
| C | Whole files only | Far simpler; not a SourceTree replacement |
**Recommendation**: A (WF) — the same patch builder serves hunks and lines, and adding line selection later would rework the diff view.

### Q037 — Staging modes
**Sources**: UX-Q03
**Question**: Which File Status modes exist: split view (staged / unstaged lists, screenshot 2), no staging (one checkbox list), fluid?
**Context**: Each mode changes the File Status layout and commit semantics. The screenshot shows the split view; fluid is rarely used.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Split view only in 449; *No staging* in Phase 2 | One layout to build and test |
| B | Split view + *No staging* in 449 | Users who never stage are served sooner |
| C | All three as SourceTree | Most work |
**Recommendation**: A — the reference screenshot's layout first.

### Q038 — Missing identity and per-repository identity
**Sources**: SET-Q03, WF-Q14
**Question**: When `user.name` / `user.email` are not set at the first commit, where is what the user types stored, and can a repository have its own identity?
**Context**: SourceTree writes `~/.gitconfig` by default, which changes every other git tool. WF recommends a per-repository identity in the repository settings (`git config --local user.*`).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Ask; default "this repository only" (`--local`), checkbox "for all repositories (global)"; repository settings edit the local identity | No silent global change |
| B | Default global, local as an option | SourceTree convenience; writes outside the repository by default |
| C | Refuse and show the terminal command | No writes; poor experience |
**Recommendation**: A — no global write without a deliberate tick.

### Q039 — Commit with nothing staged
**Sources**: WF-Q10
**Question**: What happens when the user commits with nothing staged?
**Context**: git gui offers to stage everything; SourceTree disables Commit. Staging everything automatically can commit unintended files.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Commit disabled (tooltip says why); a separate *Stage all and commit* action and shortcut | Explicit |
| B | Ask "Stage all modified files and commit?" | Convenient; may commit unintended files |
| C | Always commit all tracked changes | Not SourceTree-like |
**Recommendation**: A — explicit and safe.

### Q040 — Commit options
**Sources**: UX-Q27, WF-Q12, WF-Q14
**Question**: Which commit options are in 449?
**Context**: SourceTree offers amend, bypass hooks, push immediately, alternative author, message history and GPG signing; it lacks sign-off on Windows. Bypass hooks is settled (offered, unchecked, never remembered — S12). WF recommends sign-off at once (trivial; DCO projects need it) and a per-commit author override in Phase 2; UX includes the alternative author at once.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Amend, sign-off (remembered per repository), push after commit (Q051), recent messages; signing follows `commit.gpgsign` silently; per-commit author override in Phase 2 | Daily needs; small |
| B | A + per-commit author override + an explicit *Sign commit* toggle in 449 | Fuller parity |
| C | Amend and push after commit only | Minimal |
**Recommendation**: A (WF) — the author override is rare, and the per-repository identity (Q038) covers the common need.

## F. Diff viewer

### Q041 — Diff view technology
**Sources**: DSN-Q16
**Question**: Is the diff view a custom GDI window or a WebView2 page (as the Code Viewer)?
**Context**: The diff is the single most expensive UI part, and hunk/line staging needs exact line hit-testing and selection. WebView2 brings syntax highlighting cheaply but also the binding contract (`architecture/11`), the 424 DPI-mode trap, a slower start and script lockdown. RichEdit gives poor control over gutters and tints and has Dark quirks.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Custom GDI window | Exact colours, fast, no WebView2 constraints; all behaviour hand-written |
| B | WebView2 page | Syntax highlighting cheap; contract 11 constraints; slower start |
| C | RichEdit | Cheap start; weak control; Dark quirks |
**Recommendation**: A — precise selection for line staging and predictable theming outweigh the cost.

### Q042 — Side-by-side diff
**Sources**: UX-Q31, WF-Q42
**Question**: Unified diff only (SourceTree) or also side-by-side?
**Context**: Side-by-side is a clear improvement but roughly doubles the rendering work; partial staging is simplest in unified. UX: unified first, a side-by-side toggle in Phase 2. WF: unified + *Compare in File Comparator* at once, built-in side-by-side in Phase 2 (File Comparator depends on Q003 and Q067).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Unified in 449, *Compare in File Comparator* as the side-by-side route; built-in side-by-side toggle in Phase 2 | Parity first; side-by-side still reachable |
| B | Unified and side-by-side built in, in 449 | Larger diff control |
| C | Unified only, ever | Simplest |
**Recommendation**: A — both documents agree on unified first; the File Comparator bridges the gap.

### Q043 — Files that are not UTF-8
**Sources**: WF-Q43
**Question**: For a file without a BOM that is not valid UTF-8, which code page does the diff view use for display?
**Context**: This repository has 72 such files (legacy Czech sources). The display code page never changes the bytes that are staged (patches use the original bytes). The project's `CP_ACP` ban concerns paths and names, not displayed file contents.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | The system ANSI code page by default, a setting for another, a per-file *Show as…* override; staging bytes untouched | Legacy files readable |
| B | Tandem viewer's auto-detection (shared core code) | Consistent with F3; needs core code the plug-in API does not offer |
| C | Always UTF-8 with replacement characters | Simplest; legacy files unreadable |
**Recommendation**: A — readable by default and correctable per file.

### Q044 — Syntax highlighting in diffs
**Sources**: UX-Q32, DSN-Q17
**Question**: Are diff lines syntax-highlighted?
**Context**: A GDI diff needs a tokenizer and a per-theme syntax palette that keeps contrast on four backgrounds (added/removed tints in both themes). UX says Later (reuse a highlighter if one exists); DSN says Phase 2 if wanted.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Not in 449; a Phase 2 item | Bounded diff scope |
| B | In 449 for common languages | Nicer diffs; tokenizer and palette in 449 |
| C | Never | Plain diffs |
**Recommendation**: A — worth having, but not at the cost of the core diff work.

## G. Remotes and synchronisation (fetch/pull/push, background fetch, credentials)

### Q045 — Background fetch
**Sources**: UX-Q13, ENG-Q14, PLG-Q25, WF-Q15, SET-Q08
**Question**: Does the Git window fetch remotes automatically, and with which default?
**Context**: SourceTree checks remotes every 10 minutes to update the Pull/Push counters. PRIVACY.md says network communication happens only as a result of something the user does; an automatic fetch also brings credential prompts at unexpected moments. All five documents recommend off by default; SET would add the option only in Phase 2. When on: non-interactive (`GCM_INTERACTIVE=0`, ssh `BatchMode=yes`), a failure shows a quiet indicator, only while the repository's tab is visible, not on metered networks.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Option in 449, off by default; when on: every 10 min, non-interactive, only while the tab is visible, never on metered networks | PRIVACY.md: "only if you turn it on"; counters show local knowledge until a fetch |
| B | On by default every 10 min (SourceTree) | Fresh counters; PRIVACY.md summary changes; unexpected prompts |
| C | Never; manual Fetch only | Simplest; no option |
| D | The option arrives in Phase 2 (off by default) | Smaller 449 |
**Recommendation**: A — every document agrees on off by default, and the option is small once fetch exists.

### Q046 — Force push
**Sources**: WF-Q18
**Question**: Is force push available in 449, and how is it reached?
**Context**: Needed after amending or rebasing a pushed branch; the most dangerous remote operation. SourceTree hides it until *Allow force push* is enabled and offers a *safe* variant (`--force-with-lease`). WF proposes only `--force-with-lease=<ref>:<shown SHA>` with `--force-if-includes`, offered after a rejected push or in the push dialog, never for protected branches (Q047).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Available as lease + includes with the remote SHA shown; after a rejected push or in the push dialog; setting *Allow force push* on by default except for protected branches | Usable and guarded |
| B | Hidden until *Allow force push* is enabled (SourceTree) | Safer default; users reach for a terminal |
| C | Not offered | A terminal after every rewrite |
**Recommendation**: A — the lease on the shown SHA means a force push can only overwrite what the user saw.

### Q047 — Protected branches and rewriting published commits
**Sources**: WF-Q20, WF-Q21
**Question**: Does the plug-in protect branch patterns against force push and remote delete, and what happens when amend/reset/rebase would rewrite commits already on a remote?
**Context**: Server-side protection may not exist. WF proposes an editable list per repository, default `main;master;develop;release/*`, and a warning listing the published commits before a rewrite; refusing rewrites of protected branches is the stricter alternative.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Protected list per repository (default `main;master;develop;release/*`) blocks force push and remote delete; rewriting published commits warns with the commit list and continues on confirmation | Prevents the worst mistakes; stays flexible |
| B | A, but rewriting published commits of a protected branch is refused | Stricter |
| C | No protection; rely on the server | Simplest |
**Recommendation**: A — guards the irreversible remote cases without blocking local work.

### Q048 — Credential and passphrase prompts
**Sources**: ENG-Q07, SET-Q09
**Question**: How are passwords, SSH passphrases and host-key questions asked when no credential helper answers?
**Context**: git runs without a console; without an askpass program SSH passphrases and new host keys fail ("terminal prompts disabled"). Git Credential Manager handles HTTPS with its own dialogs, made modal to the Git window (settled, S07); this machine uses `wincred`. Git for Windows' `git-askpass.exe` works but is not themed and asks the host-key question as free text ("yes"). An own askpass is a new executable with IPC and secrets passing through Tandem code (crash-report rules).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 449: Git for Windows' `git-askpass.exe` next to the resolved git, only when the user has none set; Phase 2: own themed askpass | Works now; consistent look later |
| B | Own themed askpass in 449 | Consistent; extra executable and security review |
| C | No askpass; require ssh-agent / a helper | SSH keys with passphrases fail |
**Recommendation**: A — ENG and SET agree.

### Q049 — Pull: merge or rebase
**Sources**: WF-Q17, SET-Q10
**Question**: Where does Pull's merge/rebase choice come from, and what happens when the branches diverged and git has no `pull.rebase` / `pull.ff` setting?
**Context**: git refuses a diverged pull without configuration. This machine has `pull.rebase=false` in the system config. SourceTree keeps its own "rebase instead of merge" option. SET: take the repository's effective git config every time; the dialog checkbox changes only this pull. WF: when unconfigured and diverged, ask Merge / Rebase / Cancel with "remember for this repository" stored in the plug-in (nothing written to git config).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Default from the effective git config; the checkbox changes only this pull; diverged + unconfigured → ask Merge / Rebase / Cancel, remembered per repository in the plug-in's settings | One source of truth; no git config writes |
| B | Own plug-in setting "Rebase instead of merge" (SourceTree) | May contradict the command line |
| C | Always fast-forward only; ask when not possible | Safe; frequent dialog |
| D | Write the answer into `git config pull.rebase` | Same as the terminal afterwards; changes repository config |
**Recommendation**: A combines SET and WF: the command line and the window behave the same.

### Q050 — Dialogs before Pull, Push and Fetch
**Sources**: UX-Q12
**Question**: Do Pull / Push / Fetch always open their dialogs (SourceTree), or run at once with defaults (dialog via ▾ or Shift+click)?
**Context**: Daily friction against safety and discoverability of the options. Force push and remote deletes confirm in any case (Q046, Q061).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Dialog by default (SourceTree), with an option "run without dialog" | Familiar and safe |
| B | One click with defaults; dialog via ▾ / Shift+click | Faster; differs from SourceTree |
| C | Pull and Fetch one click, Push always with a dialog | Mixed |
**Recommendation**: A — familiar to SourceTree users; the option removes the friction for those who want it.

### Q051 — Push after commit
**Sources**: WF-Q44
**Question**: With *Push changes immediately* ticked in the commit options, does the plug-in push without a dialog?
**Context**: SourceTree's checkbox pushes silently and is easy to leave ticked.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Push the current branch to its upstream without a dialog when it is a fast-forward; otherwise stop and show why | Fast and guarded |
| B | Always show the push dialog | An extra click |
**Recommendation**: A — the common case is fast, the risky case stops.

## H. Branches, merge, rebase, reset, stash, tags and data safety

### Q052 — Safety net for discarded changes
**Sources**: UX-Q17, WF-Q02
**Question**: When the user discards changes of a tracked file (whole file, hunk or lines), or runs another operation git cannot undo (reset --hard, restoring a file over local changes), how is the lost content preserved?
**Context**: git cannot recover discarded work-tree changes; the project's rule is "never lose the user's data". SourceTree only confirms. WF: a snapshot commit made with `git stash create` (touches nothing, exact, works for hunks), restorable from the operation journal. UX: Recycle Bin or a stash-like backup. A Recycle Bin copy restores the whole file version, not a single hunk.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Snapshot via `git stash create` before every such operation, restorable from the journal (Q054, Q055); the confirmation lists the files, *Cancel* is default | Exact and cheap; restorable only inside the plug-in |
| B | Copy the file to the Recycle Bin before restoring it | Windows-native undo; a hunk discard restores the whole file |
| C | Both A and B | Belt and braces; clutter |
| D | Confirmation only (SourceTree) | Contradicts the project rule |
**Recommendation**: A (WF) — exact for hunk and line discards, which are the common case.

### Q053 — Discarding untracked files
**Sources**: WF-Q06
**Question**: Do discarded untracked files always go to the Recycle Bin, or follow the core's *Use Recycle Bin* setting?
**Context**: Untracked files have no other copy. The core setting (`SALCFG_USERECYCLEBIN`) may be off or limited by masks. WF: if the Recycle Bin cannot take a file (network drive, too large), the operation stops and asks again with "will be deleted permanently" (fails closed).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Always the Recycle Bin for Git discards; permanent deletion only after a second confirmation | Strongest protection |
| B | Follow the core setting (as F8 Delete) | Consistent with Delete; may delete permanently |
| C | Own plug-in setting, default Recycle Bin | Flexible |
**Recommendation**: A — these files exist nowhere else.

### Q054 — Where safety snapshots live, and for how long
**Sources**: WF-Q03, WF-Q04
**Question**: Where are the snapshot commits of Q052 kept, and for how long?
**Context**: Refs inside the repository are visible to other tools (`git for-each-ref`) and keep objects from garbage collection. A SHA only in the plug-in's journal is a dangling commit that `gc` may prune after two weeks (`gc.pruneExpire`). Normal stash entries are visible in every client but clutter the stash list and can be dropped by accident.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Private refs `refs/tandem/safety/<n>` (not pushed, hidden in the UI); kept 30 days or the last 50 per repository, whichever keeps more; setting | Survive gc; bounded growth; refs written into the user's repository |
| B | Normal stash entries ("Tandem: before discard of x"), same retention | Restorable from any client; clutters the stash list |
| C | Only the SHA in the journal | Nothing in the repository; may be pruned after two weeks |
**Recommendation**: A — reliable and invisible in normal work; the retention matches git's own unreachable-reflog horizon.

### Q055 — Operation journal and Undo
**Sources**: WF-Q37
**Question**: Is an operation journal with *Undo last operation* part of 449?
**Context**: WF classifies operations: C1 recoverable through the reflog (commit, amend, reset soft/mixed, merge, rebase…), C2 recoverable only because the plug-in records it (branch/tag delete, stash drop), C3 not recoverable by git (discard, reset --hard, clean), C4 remote-changing. The journal (per repository, in the plug-in's user-data folder) records refs before/after and the safety-net handle; Undo uses compare-and-swap (`update-ref <ref> <new> <old>`) and refuses when refs moved since. A *Recovery* view (journal + reflog) is Phase 2.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Journal + *Undo last operation* in 449 for the operations 449 delivers (it grows with I4); Recovery view in Phase 2 | The main safety net at moderate cost |
| B | Journal and Undo in Phase 2 | 449 relies on confirmations only |
| C | Journal only (no Undo command) in 449 | Restoring means copying SHAs by hand |
**Recommendation**: A — the safety model of every later operation rests on it.

### Q056 — Switching off confirmations
**Sources**: WF-Q05, SET-Q11
**Question**: Which confirmations may the user switch off ("Don't ask again")?
**Context**: Frequent confirmations train click-through; switching them off removes the guard. WF: only confirmations of operations Undo can revert (C1/C2, e.g. deleting a merged branch, dropping a stash), never C3 or force/remote delete. SET: destructive ones never; harmless ones (stage all, push) switchable.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Switchable only where Undo exists or nothing is lost; never for C3 (discard, hard reset, clean), force push or remote delete | Fewer dialogs where an undo exists |
| B | Never switchable | Safest; more clicks |
| C | All switchable (SourceTree) | Risk |
**Recommendation**: A merges both: whatever cannot be undone is always confirmed.

### Q057 — Stale lock files
**Sources**: ENG-Q15, WF-Q35, SET-Q12
**Question**: When `index.lock` (or another `*.lock`) blocks git, may the plug-in remove it, and under which conditions?
**Context**: Removing a lock that a live git holds (terminal, IDE, the backlog loop, agents) corrupts the index; leaving it blocks every write. ENG: offer after automatic retries when the lock is older than 60 s, with a confirmation naming the risk. WF: offer only when no git.exe works in this repository and the lock is older than N minutes; never delete a lock automatically. SET: remove automatically a lock the plug-in can prove is its own (its cancelled operation, process gone), otherwise *Remove* after a warning.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Never automatic; after retries offer *Remove lock* only when no git process works in this repository and the lock is older than 60 s, with a warning; otherwise explain | Practical recovery; fails closed |
| B | Never offer; explain how to remove it | No risk; frustrating |
| C | Remove the plug-in's own lock automatically, otherwise offer with a warning (SET) | Fewer prompts; "proving ownership" is fragile |
**Recommendation**: A combines ENG's and WF's conditions; SET's automatic removal conflicts with WF's "never automatically".

### Q058 — Reset modes and the hard-reset guard
**Sources**: WF-Q08, WF-Q09
**Question**: Which modes does "Reset current branch to this commit" offer, and how strong is the guard for Hard?
**Context**: SourceTree offers Soft, Mixed, Hard. *Keep* (`reset --keep`) moves the branch but refuses to overwrite local changes — a safe alternative to Hard. With Q052 a snapshot is taken before Hard anyway.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Soft, Mixed (default), Keep, Hard; Hard confirms with the lists of commits and files lost, *Cancel* default, snapshot taken | A safe mode available; Hard recoverable |
| B | Soft, Mixed, Hard (SourceTree), same guard | Familiar |
| C | A + Hard requires ticking "I understand uncommitted changes will be discarded" | Slower, more deliberate |
**Recommendation**: A — *Keep* covers most "go back" needs without risk, and Hard stays recoverable.

### Q059 — Checkout with conflicting local changes
**Sources**: WF-Q07
**Question**: What does the checkout dialog offer when git refuses because local changes would be overwritten?
**Context**: SourceTree's old "Discard local changes" checkbox destroyed work in one click.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | *Stash and switch* (re-apply afterwards optional) or *Cancel*; discarding only through the normal Discard with its safety net | No one-click loss |
| B | A + *Discard and switch* behind a second confirmation (with snapshot) | Faster for experts |
| C | *Cancel* only | Annoying |
**Recommendation**: A — nothing is lost and the common way out is one click.

### Q060 — Dirty work tree for pull, merge and rebase
**Sources**: WF-Q26
**Question**: When pull, merge or rebase needs a clean work tree, does the plug-in autostash automatically or ask?
**Context**: Re-applying an autostash can conflict (git warns about it).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Ask "Stash changes, run, re-apply", remembered per repository | Transparent |
| B | Always autostash silently | Convenient; surprising conflicts |
| C | Refuse on a dirty tree | Safest; more clicks |
**Recommendation**: A — the user knows a stash is involved before a conflict can appear.

### Q061 — Operations that change the remote
**Sources**: UX-Q42, WF-Q23
**Question**: Are deleting a remote branch, pushing a tag, removing a tag from remotes and "also delete the remote branch" in the local-branch delete dialog available?
**Context**: These affect other people. SourceTree offers all of them, including the checkbox in the local delete dialog. Protected branches (Q047) block remote deletes.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | All available (in I4; a follow-up item if Q001 = B); the confirmation names the remote and branch, *Cancel* default; the checkbox in the local delete dialog unticked by default, with its own confirmation line | Parity; safe |
| B | Only from the remote branch's or tag's own menu (no checkbox in the local delete) | Safer; less convenient |
| C | Phase 2 | Smaller |
**Recommendation**: A — parity with explicit naming of what changes on the server.

### Q062 — Other programs working in the same repository
**Sources**: WF-Q36
**Question**: Should the plug-in recognise this project's backlog-loop run lock and warn before checkout, reset or rebase in the primary working tree?
**Context**: A branch change during a backlog run breaks the run (feature 371). The plug-in is general-purpose. WF proposes a generic warning when another git process works in the repository and a refusal when refs moved since a confirmation's preview (preview-to-action consistency).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | No project-specific code; generic warning when another git process works in the repository; refusal when refs changed since the preview | General; protects the loop indirectly |
| B | A + recognise the backlog loop's run lock and warn explicitly | Helps the maintainer; couples a public plug-in to the project's tooling |
**Recommendation**: A — the generic checks catch the same situation without coupling.

### Q063 — Stash functions
**Sources**: UX-Q21
**Question**: Which stash functions are in scope (in I4; a follow-up item if Q001 = B)?
**Context**: Stash button, STASHES sidebar section, apply / pop / drop and the stash view. Stashing selected files needs `git stash push -- <paths>` UI. Dropping a stash is journaled (C2, Undo).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Stash (message, keep staged, include untracked), list, view, apply, pop, delete | SourceTree's daily use |
| B | A + stash selected files | More UI |
| C | Stash in Phase 2 | Toolbar button disabled at first |
**Recommendation**: A — SourceTree parity for daily use.

### Q064 — Interactive rebase
**Sources**: UX-Q18, WF-Q25
**Question**: When does interactive rebase (reorder, squash, fixup, reword, drop) come?
**Context**: A complex dialog and a long-running state machine with conflicts; SourceTree's version has many bug reports. UX: Later. WF: Phase 2 with pick, reword, squash, fixup, drop and reorder; stopping to edit a commit Later.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | A Phase 2 item: pick, reword, squash, fixup, drop, reorder; edit-stop Later | Covers most use; its own review |
| B | Later (not planned) | Shorter roadmap |
| C | In 449 | Big |
**Recommendation**: A (WF) — a frequently used SourceTree feature belongs on the planned roadmap, but not in 449.

### Q065 — Submodules and worktrees
**Sources**: UX-Q20, WF-Q28
**Question**: How are submodules and linked worktrees shown, and when can they be managed?
**Context**: Each submodule is its own repository; ignoring them shows a wrong File Status. SourceTree does not support worktrees. Linked worktrees open as separate tabs (Q010).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 449: submodule changes shown correctly (read-only entries with a summary), Clone with `--recurse-submodules`; Phase 2: SUBMODULES and WORKTREES sidebar sections, open / update / init; Later: add / remove | Correct display early |
| B | Full submodule actions (add, update, delete) in 449 | Larger |
| C | Ignore both | Broken views in repositories that use them |
**Recommendation**: A — UX and WF agree.

## I. Conflicts and external tools

### Q066 — Conflict resolution
**Sources**: UX-Q22, WF-Q29, WF-Q30
**Question**: Which conflict-resolution tools are offered (in I4; a follow-up item if Q001 = B)?
**Context**: A built-in three-way merge editor is a large project; File Comparator is two-way and read-only. SourceTree offers *Resolve using Mine / Theirs* for the whole file, *Mark resolved / unresolved*, *Restart merge*, and launches an external merge tool. Choosing a side per conflict block needs a conflict-aware view. UX and WF agree on the recommended set.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Mine / Theirs for the whole file, Mark resolved / unresolved, Restart / Abort, external merge tool (git's `merge.tool`, Q067), view in File Comparator; per-block choice and a built-in three-way editor Later | SourceTree parity; small |
| B | A + per-block "use this side" in the diff view | Better than SourceTree; bigger |
| C | Extend File Comparator into a three-way merge tool (a separate feature) | Native experience; large |
**Recommendation**: A — parity at small cost; the better tools can follow as their own features.

### Q067 — External diff and merge tools, File Comparator
**Sources**: UX-Q23, SET-Q29, PLG-Q17
**Question**: How are external diff/merge tools and Tandem's File Comparator used, and may the plug-in write git's tool configuration?
**Context**: SourceTree keeps its own tool list and writes `difftool` / `mergetool` into the global git config. File Comparator can be driven today only through fcremote while it is loaded; `CompareFilesW` (Q003) removes that limit. UX: use git's `diff.tool` / `merge.tool` and offer to set them from the options (a global write). SET: use git's `merge.tool` if configured, write nothing, Phase 2. WF: external tool and File Comparator at once. PLG: File Comparator in Phase 2 through interface 111.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | *Compare in File Comparator* via `CompareFilesW` (with Q003 = A); *External diff* / *Launch merge tool* use git's configured `diff.tool` / `merge.tool`; the plug-in never writes git config (it shows the command to set one) | Integration without global writes |
| B | Own tool list in the plug-in's settings (path + arguments) | Flexible; duplicate configuration |
| C | A, but the options can write `diff.tool` / `merge.tool` into the global config (UX) | Convenient; writes `~/.gitconfig` |
**Recommendation**: A (SET) — reuses the user's git setup and Tandem's comparator without touching global config; it arrives with Q003 and the conflicts increment.

## J. Git LFS

### Q068 — Repository uses LFS, Git LFS missing
**Sources**: ENG-Q23
**Question**: When a repository uses LFS and Git LFS is not installed, are commits, checkouts and pushes still allowed?
**Context**: Without LFS a commit can store large files directly in git (permanent history bloat), a checkout produces pointer files and a push fails. The repository is recognised by `filter=lfs` in `.gitattributes`.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Read-only mode (history, status, diff) with a banner explaining how to install Git LFS; writes disabled until it is installed | Prevents damage to the repository |
| B | Allow everything with a warning | Freedom; risk of committing binaries into git |
**Recommendation**: A — the damage of B is permanent and shared with everyone who clones.

### Q069 — Running `git lfs install`
**Sources**: ENG-Q22, SET-Q05
**Question**: May the plug-in run `git lfs install` globally, or install the LFS hooks and filters for one repository?
**Context**: A global install writes `~/.gitconfig` (Git for Windows' system config usually has the filters already). Missing hooks make pushes fail on the server (GH008) and leave lockable files writable. ENG: never global; offer the repository-only install (`git lfs install --local` / `git lfs update`) after confirmation. SET: offer `--local` by default and global as an explicit choice.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Offer the repository-only install after confirmation when the repository uses LFS and the hook or filter is missing; a global install only as an explicitly chosen second button | Fixes the real failure; global write only by choice |
| B | Repository-only, never global (ENG) | No global writes; machines never set up for LFS need a terminal |
| C | Explain only | Users must use a terminal |
**Recommendation**: A (SET) — the explicit global button helps a machine where LFS was never set up, and nothing global happens without a deliberate click.

### Q070 — LFS file locks
**Sources**: UX-Q24, ENG-Q24
**Question**: Is LFS file locking (lock, unlock, force unlock, "locked by" column) part of 449?
**Context**: SourceTree does not support it. Lock-based workflows (game assets, CAD) depend on it; it needs the server's lock API, credentials and a lockable-pattern UI. 449 can still explain why lockable files are read-only.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Phase 2; 449 explains read-only lockable files | Smaller 449 |
| B | In 449 | Ahead of SourceTree; more UI and tests |
| C | Not planned | SourceTree parity only |
**Recommendation**: A — UX and ENG agree.

### Q071 — Diff of LFS files
**Sources**: ENG-Q25
**Question**: For a changed LFS file, does the plug-in download missing versions to compare the contents?
**Context**: Downloading means network traffic and time; the pointer diff shows only size and object id.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 449: show the size / oid change; *Compare content* when both versions are local; download on demand in Phase 2 | No hidden traffic |
| B | Download automatically when the file is selected | Convenient; surprise traffic |
**Recommendation**: A — no network traffic the user did not ask for.

### Q072 — Large file not tracked by LFS
**Sources**: UX-Q25
**Question**: Does staging a large file that is not LFS-tracked warn, and from which size?
**Context**: SourceTree warns. A large binary committed into git bloats the history permanently.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Warn from 10 MB with a *Track this type in LFS* action; threshold configurable | Helpful default |
| B | Warn only in repositories that already use LFS | Less nagging |
| C | No warning | Simplest |
**Recommendation**: A — the mistake is cheap to prevent and expensive to undo.

## K. Git executable, environment and security

### Q073 — Untrusted repository configuration
**Sources**: ENG-Q11, ENG-Q12, SET-Q06
**Question**: Before the first git run in a repository, does the plug-in check its configuration for program-running keys and active hooks and ask?
**Context**: Tandem users open extracted archives and shared folders. `git status` alone can execute `core.fsmonitor`, clean/smudge filters and other configured commands; git's ownership check does not help for files the user owns. ENG and SET: scan `.git/config` with a pure rule (LFS allow-listed), list what was found and ask once per repository; until trusted, reads run with `-c core.fsmonitor=false`. SET's stronger variant neutralises every read (no external diff, no filters) and asks only before writes. SourceTree and the git CLI do no such check.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Scan; if anything is found, list it and ask once per repository (the answer stored with the recent entry); until trusted, reads run with `core.fsmonitor=false` | Real protection; one dialog for unusual repositories |
| B | Always neutralise reads (fsmonitor off, `--no-ext-diff`, no filters except LFS) and ask before the first write | Strongest; changes behaviour of repositories relying on fsmonitor or filters |
| C | No check (as git and SourceTree) | Simplest; code from a downloaded repository can run on open |
**Recommendation**: A — real protection with friction only for unusual repositories.

### Q074 — "Dubious ownership"
**Sources**: ENG-Q13, PLG-Q11, SET-Q04
**Question**: When git refuses a repository because of its owner (network shares, WSL paths, another user's folder), what does the Git window offer?
**Context**: The persistent fix adds the path to `safe.directory` in `~/.gitconfig` (a security decision; never `*`). `-c safe.directory=<path>` on the command line also works (protected configuration) without writing anything, but the user's terminal git still refuses the repository. The maintainer's own config already has such entries for WSL shares. ENG: explain + *Trust this folder* (global, after confirmation) + *Open once* (this session) + Cancel; PLG and SET: offer the global entry after confirmation.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Explain; *Trust this folder* (adds exactly that path globally, after confirmation), *Open this time only* (`-c safe.directory` for the session), Cancel | Both needs covered; global write only on a click |
| B | Explain and show the command only | No writes; a terminal needed |
| C | *Open this time only* only, never write global config | No global write; asks every session |
**Recommendation**: A (ENG) — a superset of PLG and SET with a path that writes nothing.

### Q075 — Which git: PATH only, or an override
**Sources**: ENG-Q02, ENG-Q03, SET-Q01
**Question**: Must git be found only as `git` on PATH, or may the plug-in also use a Git for Windows installation from the registry, or a path the user enters?
**Context**: The maintainer prefers PATH. Git for Windows' "Git Bash only" PATH option and PortableGit leave `git` off PATH; `where git` shows two gits on this machine. An override stores a path (portable edition: relative to the program?) and is a second trust decision. All three documents recommend PATH only (process, then registry environment), with path and version shown in the settings and *Detect again*; an installation off PATH is detected only to explain the fix.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | PATH only; settings show the git in use (path + version) and *Detect again*; an off-PATH installation only explained | Matches the preference; the same git as the terminal |
| B | A + fall back to Git for Windows' registry `InstallPath` | Works more often; the window's git may differ from the terminal's |
| C | A + an optional override field (empty = PATH) | Supports PortableGit; path storage and validation |
**Recommendation**: A — the maintainer's stated preference, and all three documents agree.

### Q076 — Minimum git version and security floor
**Sources**: ENG-Q01, ENG-Q04, SET-Q02
**Question**: Which git version is the minimum, and does the plug-in warn about versions with known security problems?
**Context**: ENG recommends 2.41 (June 2023): ahead/behind for all branches in one process (`for-each-ref` `%(ahead-behind)`); below it a per-branch fallback takes ~4.6 s here. SET recommends refusing below 2.26 (porcelain v2, `--pathspec-from-file`, `switch`/`restore`) and warning once below a security floor such as 2.45.1 (2024 clone/symlink fixes). A baseline compiled into the plug-in goes stale between releases; an online check would be new network use. This machine has 2.51.1.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Refuse below 2.41; a non-blocking warning (once per git version) below a compiled-in security floor (now 2.45.1), kept current by `/tandem-release` | One code path; no network |
| B | Refuse below 2.26; warn below the floor (SET) | Old corporate installs work; slow fallback code to maintain and test |
| C | Refuse below the security floor (2.45.1) | Simplest and safest; locks out some users |
**Recommendation**: A — ENG's minimum avoids a slow fallback path, and SET's warning adds the security note without any network use.

### Q077 — "Filename too long"
**Sources**: ENG-Q28
**Question**: When an operation fails with "Filename too long", does the plug-in offer to set `core.longpaths=true` for the repository?
**Context**: Tandem supports long paths; git on Windows does not by default. The fix writes the repository's own config.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Offer it (repository-local write) after confirmation | Fixes the failure |
| B | Explain only | No writes |
**Recommendation**: A — a confirmed local write is the expected fix.

## L. Settings and stored state

### Q078 — Plug-in options and git configuration
**Sources**: UX-Q16
**Question**: Which global options does the plug-in's Options dialog offer, and does it write git configuration?
**Context**: SourceTree's options include git-config-backed settings (identity, `push.default`, `pull.rebase`, `autocrlf`, fetch prune/tags) written to the global config. UX proposes plug-in behaviour options only (refresh, background fetch, log size, diff limits/whitespace/context, external tools, force push, push-after-commit default, column guide); git config is read, not written. The dialog is reachable from the Git window and from the plug-in's Configure (settled, S02).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Plug-in behaviour options only; git config is read, never written here (the only writes are the explicit, confirmed ones of Q038, Q069, Q074, Q077, Q079) | Small and safe; git config stays the user's |
| B | Also git-config-backed settings (identity, `push.default`, `pull.rebase`, `autocrlf`, fetch prune/tags) | Closer to SourceTree; writes global config |
| C | Full SourceTree list minus Mercurial and hosting | Largest |
**Recommendation**: A — the user's git configuration is shared with every other tool.

### Q079 — Repository settings in 449
**Sources**: SET-Q28
**Question**: Which repository settings are editable in 449?
**Context**: Each writes git configuration or committed files. SourceTree's Repository Settings: remotes, identity, LFS track/untrack, ignore helpers ("Ignore this file").
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Remotes (add / edit / remove) and local identity; `.gitignore` / `.gitattributes` open in Tandem's editor | Common needs; minimal writes |
| B | A + LFS track/untrack + "Ignore this file" helpers | Parity; more code |
| C | Read-only display | No writes |
**Recommendation**: A — covers the common needs with the fewest writes.

## M. Visual design, theme and icons

### Q080 — Icon style "Classic"
**Sources**: PLG-Q12, DSN-Q04
**Question**: When the user's *Icon style* is Classic, what does the Git window show?
**Context**: The plug-in cannot read the setting without `GetIconSet` (Q003), and no Classic Git glyphs exist. The plug-in's identity icon follows the active set anyway (417 rules: Fluent 2 file + dark variant, `SalIconSetPluginId`). PLG and DSN agree.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Always Fluent 2 (with dark variants) inside the Git window | No new artwork; Classic users see a style mix |
| B | Follow the set: Classic = monochrome rendering of the same glyphs (needs `GetIconSet`) | A second rendering path |
| C | Draw a Classic-like Git set | Large art work for a minority setting |
**Recommendation**: A — both documents agree; Classic has nothing to match.

### Q081 — Plug-in icon
**Sources**: DSN-Q05
**Question**: Which icon represents the Git Client (Plugins bar, menu, Plugins Manager)?
**Context**: Fluent `branch_fork` fits the set (417 duotone style). The Git logo (Jason Long, CC BY 3.0; "Git" is a trademark of the Software Freedom Conservancy) is instantly recognisable but needs attribution and does not match the set.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Fluent `branch_fork` in blue duotone | Consistent; recognisable as branches |
| B | The Git logo restyled flat | Recognition; licence attribution; style mismatch |
| C | `branch_fork` with a small Git-orange (F05032) badge | Recognition + consistency; must pass `check_iconset` |
**Recommendation**: A — consistent with the set and free of trademark questions.

### Q082 — DPI awareness
**Sources**: DSN-Q21
**Question**: Is the Git window per-monitor v2 DPI aware (as the viewers since 424) or system-aware like the main window?
**Context**: Per-monitor v2 is sharp on mixed-DPI setups but cannot use the core's system-DPI menus and toolbar, so the plug-in draws its own menus (darkmenu technique).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Per-monitor v2 on the Git window's thread; own owner-drawn menus | Sharp everywhere; own menu code |
| B | System-aware; core menus and services | Less code; blurry on a monitor with another scale |
**Recommendation**: A — a window used side by side on a second monitor must stay sharp.

### Q083 — Anti-aliased graph drawing
**Sources**: DSN-Q07
**Question**: How are graph lines, nodes and chips anti-aliased?
**Context**: Plain GDI draws jagged 2 px diagonals. The project uses no GDI+ or Direct2D today; nanosvg is vendored (404's tab technique).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | GDI+ (system `gdiplus.dll`, no vendoring) for the graph cell and chips | Smooth; simple; a new system dependency in this plug-in only |
| B | Direct2D DC render target | Fastest; more code (COM, device loss) |
| C | nanosvg rasterised into a DIB + AlphaBlend | No new dependency; heavier per row |
| D | Plain GDI, no anti-aliasing | Cheapest; jagged |
**Recommendation**: A — the simplest route to a smooth graph, confined to the plug-in.

### Q084 — Selection colours in lists
**Sources**: DSN-Q09
**Question**: Do the Git window's lists use the Windows/Explorer blue selection or Tandem's panel colour scheme (grey focus bar, red selected names)?
**Context**: The panel scheme is user-configurable (a Norton-blue scheme would make the Git window navy). SourceTree and Tandem's dialogs use the Windows highlight.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Windows blue (COLOR_HIGHLIGHT, Dark 264F78), focused and unfocused variants | Matches SourceTree and Tandem's dialogs |
| B | The panels' colour scheme | Feels like the panels |
| C | Blue in Light, panel colours in Dark | Inconsistent |
**Recommendation**: A — independent of the panel scheme and familiar from SourceTree.

### Q085 — Selected row over the graph
**Sources**: DSN-Q08
**Question**: On the selected row, does the blue fill also cover the graph cell?
**Context**: Measured: light lane colours reach only 1.16–1.38:1 on 0078D7, i.e. they vanish. SourceTree fills the whole row.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | The fill starts after the graph; the graph cell gets the unfocused-selection tint | Lanes stay continuous (≥ 4.1:1); slightly different from SourceTree |
| B | Full-row fill; lanes and nodes get a 1 px white halo | SourceTree-like; halo on every selected row |
| C | Full-row fill, no treatment | Lanes vanish on the selected row |
**Recommendation**: A — keeps the graph readable on the row the user looks at.

## N. Privacy

### Q086 — Author avatars
**Sources**: UX-Q07, DSN-Q13, GR-Q09, PLG-Q26, SET-Q07
**Question**: What does the author picture slot show (SourceTree loads Gravatar images)?
**Context**: Gravatar sends a hash of every author's e-mail to a third party: new network communication, a PRIVACY.md change, a cache folder and offline handling. All five documents recommend a locally drawn initials disc (colour from an e-mail hash, lane palette) without network; DSN and GR place it in the commit details only.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Local initials disc in the commit details only; no network | No privacy change |
| B | A + Gravatar as an opt-in setting (off by default) | PRIVACY.md section, cache in user data, offline handling |
| C | No picture | Simplest |
**Recommendation**: A — unanimous; the slot keeps SourceTree's look without any network request.

### Q087 — Clone URL with an embedded password
**Sources**: SET-Q32
**Question**: When the user types a clone URL with `user:password@`, what happens?
**Context**: git stores the URL as typed in `.git/config`; Tandem's histories never keep a typed password (085, `salurlpwd.*`).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Warn and offer to clone without the password (the credential helper asks); history keeps the URL without the password | The password is stored neither by Tandem nor in `.git/config` |
| B | Clone as typed; only the history copy is cleaned | The password lands in `.git/config` |
| C | Refuse URLs with a password | Strict; some servers need it |
**Recommendation**: A — the password never lands on disk in plain text.

### Q088 — Command log
**Sources**: SET-Q13
**Question**: Is there a log of git commands and their full output, and is it persisted?
**Context**: Useful for users and bug reports; it may contain URLs, file names and hook output. PRIVACY.md already describes in-memory logs of FTP/SFTP. Q024 sends all output here.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Per window, in memory, credentials redacted, *Copy* / *Save as*; cleared on close | Matches the existing logs in PRIVACY.md |
| B | A + a persistent log file in the user-data folder | Survives crashes; PRIVACY addition; disk growth |
| C | No log; only the last error | Harder support |
**Recommendation**: A — helpful for support without storing anything.

## O. Translations, help and documentation

### Q089 — Git terms in translations
**Sources**: SET-Q19
**Question**: Which Git terms stay English in the eight enabled languages?
**Context**: DeepL mixes both without pins (`translations/ui-overrides.json`). Upstream git translations exist for de/fr/es (French "pousser/valider" may confuse), none for cs/sk/nl/hu/ro.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Command names on buttons and menus stay English (Commit, Push, Pull, Fetch, Merge, Rebase, Stash, Cherry-pick, Tag); descriptive nouns translated where established (branch, remote, working tree, staged); glossary pinned per language | Commands match git and its documentation |
| B | Follow upstream git translations where they exist, English loanwords elsewhere | Inconsistent across languages |
| C | Everything translated | Natural text; hard to match with documentation |
**Recommendation**: A — the commands users type and read about stay recognisable.

### Q090 — Who confirms the glossary
**Sources**: SET-Q20
**Question**: Is the per-language glossary fixed now (by the maintainer, from Q089's rule), or does the implementing run decide?
**Context**: The stop-rules make "a new term that replaces an established one" the maintainer's decision; a new module has no established terms yet.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | The plan proposes a glossary table per language from Q089's rule; the maintainer confirms it once in the clarify/plan phase; the run pins it | Runs never stop on terms |
| B | The run decides by Q089's rule; the maintainer reviews cs/sk afterwards | Faster; risk of rework |
| C | A translation review item per language | Slow |
**Recommendation**: A — one confirmation up front instead of stops later.

### Q091 — When translations are made
**Sources**: SET-Q21
**Question**: Is every increment translated as it lands, or everything once before the plug-in is enabled?
**Context**: The module may need 300–400 k DeepL characters (twice that as budget). New strings break `build.cmd full` until the `.slt` refresh runs, and the standing rule says the feature's own run does it.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Each increment refreshes its own texts (the standing rule), within the monthly quota | Always buildable |
| B | English only while `off`; translate once before `on` | Fewer re-translations |
| C | cs/sk first, others before release | Violates "all enabled languages" |
**Recommendation**: A — follows the standing rule and keeps `build.cmd full` green.

### Q092 — Documentation and the Help menu
**Sources**: PLG-Q24, SET-Q22, SET-Q23
**Question**: What documentation does 449 deliver, and what does the Git window's Help menu contain?
**Context**: The build compiles no `.chm` today and *Help > Contents* ends in an error box (an open decision item); 071 still wrote `help/src/hh/salamand/configuration_cmdshell.htm`. PLG: an overview page and a configuration page (shortcut, start-folder rules). SET: one page plus in-UI guidance (empty states, hints, trust-prompt text); a Help menu with *About Git Client*, *Command log* and links to the git / git-lfs documentation (new URLs → PRIVACY.md "links in the program").
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Overview and configuration pages in `help/src/hh/salamand/`; in-UI guidance; Help menu: About, Command log, git / git-lfs documentation links (PRIVACY.md links updated) | Ready when the manual ships; help available now |
| B | In-UI guidance only; pages once the help decision is made; Help menu without links | Less work |
| C | A without the documentation links | No PRIVACY.md change |
**Recommendation**: A — documents the shortcut and the start-folder rules, and the in-UI guidance helps today.

## P. Testing, performance and quality

### Q093 — Performance budgets
**Sources**: SET-Q24
**Question**: Which performance budgets bind the History and File Status views?
**Context**: This repository (3,053 commits, commit-graph present) is too small to reveal problems. GR's measured budgets: ≤ 300 ms to the first rows up to 100 k commits with a commit-graph, ≤ 500 ms at Linux size, progress within 200 ms without a commit-graph, ≤ 200 B per loaded row.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 100 k commits: first page ≤ 500 ms, full graph ≤ 3 s in the background, UI never blocked > 100 ms; status of 200 k files ≤ git's own time + 200 ms; probes on a generated large repository | Virtual lists and streaming designed in |
| B | Only "the UI thread never waits for git" | Easier; vague |
| C | Measure on this repository only | Hides problems |
**Recommendation**: A — numbers the plan can design for and probes can assert.

### Q094 — Automatic refresh
**Sources**: UX-Q14, ENG-Q20
**Question**: Does the window refresh on file-system changes, also while not focused, and what about shares without change notifications?
**Context**: SourceTree refreshes automatically (default on). Each refresh is a `git status` (70 ms here, more on big trees or slow shares); WSL and some NAS shares send no change notifications. UX: on; while unfocused only mark stale and refresh on activation. ENG: on shares without notifications refresh on activation and every 10 s while active.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | On; unfocused → mark stale, refresh on activation; without notifications poll every 10 s while active only | Fresh when looked at; bounded load |
| B | On always, also unfocused | SourceTree behaviour; more load |
| C | Manual (F5) only | Feels stale |
**Recommendation**: A — UX and ENG combined.

## Settled without asking

These source questions have one sane answer, or their answer follows from a
question above. The default below is taken unless you object (e.g.
"S22: no — just raise the window").

| Row | Sources | Default taken | Why |
|--------|--------|--------|--------|
| S01 | UX-Q36, DSN-Q01 | The Git window follows Tandem's theme (Default / Dark; High Contrast wins), switching live; no own theme option | Both agree; one theme system in the program (constitution: UI consistency) |
| S02 | UX-Q15 | One Options dialog, reachable from the Git window (Tools ▸ Options) and from Plugins ▸ Configure | No downside; discoverable from both sides |
| S03 | UX-Q30 | Flat single-column file lists in 449 (as the screenshot); multi-column and tree views Phase 2 | Matches the reference; tree staging is a known SourceTree bug area |
| S04 | UX-Q35 | Window title "<repository> (<branch> ↑n ↓m) — Git Client" | Several windows/tabs stay distinguishable on the taskbar |
| S05 | SET-Q17 | Elevated Tandem: "(Administrator)" title suffix as the main window, no restrictions | Same as the main window; restrictions would surprise |
| S06 | ENG-Q05 | Start the `git.exe` PATH gives (Git for Windows' `cmd\` shim) | Same environment for hooks and LFS as the command line; ~10 ms per call is acceptable; follows the PATH preference |
| S07 | ENG-Q06 | Git Credential Manager dialogs made modal to the Git window (`GCM_MODAL_PARENTHWND`) | Otherwise the sign-in opens behind the window and the operation looks hung |
| S08 | ENG-Q08 | The ssh client is left to the user's git config; diagnostics show which one is used | Choosing would write global config and change known_hosts / agent behaviour |
| S09 | ENG-Q09 | Repository-redirecting `GIT_*` variables (GIT_DIR, GIT_WORK_TREE, GIT_INDEX_FILE, …) removed; GIT_SSH*, GIT_ASKPASS, GIT_CONFIG_GLOBAL / NOSYSTEM and proxy variables kept | Never act on another repository; deliberate ssh set-ups still work |
| S10 | ENG-Q10, SET-Q15 | git always runs with English messages; known errors are explained in the UI language | Error recognition needs stable text; Git for Windows is English anyway; both agree |
| S11 | ENG-Q16, WF-Q45 | Cancel only for network transfers, hooks and searches; local write phases cannot be cancelled; git is never killed | A killed local write leaves locks and half states; both agree; consistent with Q011 |
| S12 | ENG-Q17, WF-Q13, SET-Q30 | *Bypass hooks* (`--no-verify`) offered in the commit options, unchecked, never remembered; hook output goes to the command log | All three agree: an escape hatch for broken hooks without becoming a habit |
| S13 | ENG-Q19 | Line-ending warnings ("LF will be replaced by CRLF") hidden in reads, kept in the command log of writes | Normal with `core.autocrlf=true`; changing git's behaviour (`safecrlf=false`) rejected |
| S14 | ENG-Q26 | Clone runs internally in two steps (skip smudge, then `git lfs pull` with its own progress) | Same result, faster and with better progress |
| S15 | ENG-Q27 | Commit message cleanup follows the user's git config (default `whitespace`) | Same result as the command line |
| S16 | ENG-Q29 | Per-repository state (trust answer, filters, drafts, journal) kept outside the repository, in the plug-in's configuration / user-data folder (the safety refs of Q054 are the only exception) | Project rules (`SalCfgBaseKey`, `GetUserDataFolderW`, portable edition); no user data written into repositories |
| S17 | ENG-Q30 | At most 4 git processes overall and 1 write per repository; inactive tabs do not refresh | Prevents process storms; "unlimited" has no benefit worth the risk |
| S18 | PLG-Q07 | Selected repository folders are ignored in 449 (one repository opens) | Simple; batch opening can follow |
| S19 | PLG-Q16 | *Show in Panel* targets the active panel | As Checksum and Disk Map do |
| S20 | PLG-Q20 | Independent top-level window with its own taskbar button (as File Comparator), not owned by the main window | Works side by side on another monitor; not minimised with the main window |
| S21 | PLG-Q22 | Identity icon on the Plugins bar by default | Standard for plug-ins with `SetPluginMenuAndToolbarIcon` |
| S22 | PLG-Q27 | Pressing the shortcut again activates the repository of the current panel (existing tab or a new one) and raises the window | "Always the repository I am in" |
| S23 | PLG-Q28 | The same shortcut inside the Git window returns to the main window — Phase 2 | Convenience, not needed in 449 |
| S24 | PLG-Q29 | Plug-in catalog category "Developer tools" (`architecture/09`) | Documentation only; room for later tools |
| S25 | DSN-Q06 | Per-theme 10-hue lane palette, fixed order, lane 0 = blue | A shared palette measured only ~3:1 on Dark and below 3:1 on hover |
| S26 | DSN-Q10 | Dark backgrounds: lists 202020 (as panels), diff 1E1E1E (as viewers), inputs 383838 | Matches the panels and viewers |
| S27 | DSN-Q14 | The proposed per-theme diff palette, not configurable in 449 | File Comparator's colours are not theme-aware (Dark mismatch) |
| S28 | DSN-Q15 | Diff font Consolas at the panel font size, configurable | Same reasoning as the Code Viewer (ClearType hinting) |
| S29 | DSN-Q18 | One density (history rows 20 DIP, file rows 22 DIP) in 449; Compact / Comfortable Phase 2 | One metric set to test |
| S30 | DSN-Q19 | UI font = the program's GUI font (Segoe UI 9 pt) | Identical to Tandem's dialogs and tabs |
| S31 | DSN-Q20 | Repository tabs drawn by the plug-in in Tandem's Square style (`saltabs` rules) | The native tab control has light-only parts in Dark; following *Tab style* needs an ABI getter |
| S32 | DSN-Q22 | High Contrast: system colours only, monochrome icons, outlines | Accessibility; Light tokens can be unreadable on HC black |
| S33 | DSN-Q23 | File states as filled 16 px tiles with a cut-in glyph (SourceTree-like); conflict as a triangle | Familiar from the reference |
| S34 | DSN-Q26 | Sidebar icons in neutral ink; colour only for state (current branch, ahead/behind) | Calm, SourceTree-like; colour keeps a meaning |
| S35 | DSN-Q27 | Repository states (merge/rebase in progress, conflicts, detached HEAD) as an inline banner under the toolbar with Continue / Abort / Resolve | A status-bar text is easy to miss; a modal dialog interrupts |
| S36 | DSN-Q28 | Standard DWM title bar (dark in Dark), no Mica, no custom title bar | Consistent with the main window; custom non-client work is large and risky |
| S37 | DSN-Q30, SET-Q31 | Commit box: subject counter (hint at 50, warning at 72), faint guide at column 72; switchable | Both agree; the git convention |
| S38 | DSN-Q31 | Unavailable toolbar commands greyed with the reason in the tooltip; the layout never moves | Layout stability (the spirit of 418) |
| S39 | DSN-Q32, GR-Q14 | Ref chips capped at ~50 % of the Description column; long names ellipsized in the middle; the rest as "+N" with a tooltip | Both agree; the subject stays readable |
| S40 | WF-Q11 | One multi-line commit box, first line = summary | SourceTree's layout was requested |
| S41 | WF-Q16 | Fetch honours `fetch.prune`; if unset, the Fetch dialog's *Prune* defaults on | Removes only remote-tracking refs (453 here), never local branches |
| S42 | WF-Q19 | Push sends only explicitly selected tags, or all with *Push all tags* ticked; `push.followTags` honoured | Predictable; `--tags` would push experiments |
| S43 | WF-Q31 | 3 context lines, tab width 4; both settings | git's and common defaults |
| S44 | WF-Q32 | "Large diff — Show anyway" above 5,000 changed lines or 2 MiB of diff text; setting | Responsiveness (a 222,876-line file exists here) |
| S45 | SET-Q16, GR-Q28 | Column layout and splitters global; filters, scope and order per repository | Both agree; SourceTree remembers filters per repository |
| S46 | GR-Q01 | Angular graph lines (short straight diagonals) as SourceTree | Matches the screenshot; simplest to rasterise and probe |
| S47 | GR-Q02 | Lane colours by occupancy (a new line takes the next colour not used by its neighbours and keeps it) | SourceTree behaviour; neighbours always differ |
| S48 | GR-Q05 | Branch scope: All Branches / Current Branch | Exactly SourceTree; picking a single branch can follow |
| S49 | GR-Q07 | *Uncommitted changes* pseudo-row at the top, only when there are changes | SourceTree parity |
| S50 | GR-Q15, GR-Q23 | HEAD row bold with a ring node; merge commits get the same dot | SourceTree parity |
| S51 | GR-Q16 | 449: *First Parent* and *Show tags*; Phase 2: *Hide merges*, *Author date order* | SourceTree has First Parent |
| S52 | GR-Q19 | Under an author/message filter the Graph column shows dots only, with a tooltip | git does not rewrite parents for these filters; lines would be false |
| S53 | GR-Q21 | Two selected commits show `git diff A B` (older → newer) files and diffs | Clear semantics |
| S54 | GR-Q22 | Graph column first, auto-sized to the visible lanes, user maximum, fade at the clip | SourceTree-like |
| S55 | GR-Q24 | HEAD takes lane 0 where the algorithm gives it (with the uncommitted row); an explicit lane-0 reservation is Phase 2 | Parity first |
| S56 | GR-Q25 | *File changes* search uses `-S` (literal); `-G` when *Regex* is ticked | SourceTree parity plus power (applies when Search arrives, Q018) |
| S57 | GR-Q26 | File history follows renames (flat list), toggle to "graph, this path only" | Complete history by default (applies with Q032) |
| S58 | GR-Q27 | Searches run to completion, streaming results, always cancellable | Simple and complete; Cancel bounds the cost |

## Source ID → question mapping

Every source question of the seven research documents, with the question (Qnnn) or the settled row (Snn) that answers it.

| Source ID | Answered by | Source ID | Answered by |
|--------|--------|--------|--------|
| UX-Q01 | Q010 | DSN-Q19 | S30 (settled) |
| UX-Q02 | Q018 | DSN-Q20 | S31 (settled) |
| UX-Q03 | Q037 | DSN-Q21 | Q082 |
| UX-Q04 | Q036 | DSN-Q22 | S32 (settled) |
| UX-Q05 | Q019 | DSN-Q23 | S33 (settled) |
| UX-Q06 | Q028 | DSN-Q24 | Q027 |
| UX-Q07 | Q086 | DSN-Q25 | Q019 |
| UX-Q08 | Q005 | DSN-Q26 | S34 (settled) |
| UX-Q09 | Q021 | DSN-Q27 | S35 (settled) |
| UX-Q10 | Q022, Q023 | DSN-Q28 | S36 (settled) |
| UX-Q11 | Q026 | DSN-Q29 | Q025 |
| UX-Q12 | Q050 | DSN-Q30 | S37 (settled) |
| UX-Q13 | Q045 | DSN-Q31 | S38 (settled) |
| UX-Q14 | Q094 | DSN-Q32 | S39 (settled) |
| UX-Q15 | S02 (settled) | WF-Q01 | Q036 |
| UX-Q16 | Q078 | WF-Q02 | Q052 |
| UX-Q17 | Q052 | WF-Q03 | Q054 |
| UX-Q18 | Q064 | WF-Q04 | Q054 |
| UX-Q19 | Q032 | WF-Q05 | Q056 |
| UX-Q20 | Q065 | WF-Q06 | Q053 |
| UX-Q21 | Q063 | WF-Q07 | Q059 |
| UX-Q22 | Q066 | WF-Q08 | Q058 |
| UX-Q23 | Q067 | WF-Q09 | Q058 |
| UX-Q24 | Q070 | WF-Q10 | Q039 |
| UX-Q25 | Q072 | WF-Q11 | S40 (settled) |
| UX-Q26 | Q024 | WF-Q12 | Q040 |
| UX-Q27 | Q040 | WF-Q13 | S12 (settled) |
| UX-Q28 | Q031 | WF-Q14 | Q038, Q040 |
| UX-Q29 | Q029 | WF-Q15 | Q045 |
| UX-Q30 | S03 (settled) | WF-Q16 | S41 (settled) |
| UX-Q31 | Q042 | WF-Q17 | Q049 |
| UX-Q32 | Q044 | WF-Q18 | Q046 |
| UX-Q33 | Q015 | WF-Q19 | S42 (settled) |
| UX-Q34 | Q017 | WF-Q20 | Q047 |
| UX-Q35 | S04 (settled) | WF-Q21 | Q047 |
| UX-Q36 | S01 (settled) | WF-Q22 | Q006 |
| UX-Q37 | Q004 | WF-Q23 | Q061 |
| UX-Q38 | Q005 | WF-Q24 | Q006 |
| UX-Q39 | Q035 | WF-Q25 | Q064 |
| UX-Q40 | Q025 | WF-Q26 | Q060 |
| UX-Q41 | Q014 | WF-Q27 | Q005 |
| UX-Q42 | Q061 | WF-Q28 | Q065 |
| ENG-Q01 | Q076 | WF-Q29 | Q066 |
| ENG-Q02 | Q075 | WF-Q30 | Q066 |
| ENG-Q03 | Q075 | WF-Q31 | S43 (settled) |
| ENG-Q04 | Q076 | WF-Q32 | S44 (settled) |
| ENG-Q05 | S06 (settled) | WF-Q33 | Q026 |
| ENG-Q06 | S07 (settled) | WF-Q34 | Q022 |
| ENG-Q07 | Q048 | WF-Q35 | Q057 |
| ENG-Q08 | S08 (settled) | WF-Q36 | Q062 |
| ENG-Q09 | S09 (settled) | WF-Q37 | Q055 |
| ENG-Q10 | S10 (settled) | WF-Q38 | Q006 |
| ENG-Q11 | Q073 | WF-Q39 | Q018 |
| ENG-Q12 | Q073 | WF-Q40 | Q032 |
| ENG-Q13 | Q074 | WF-Q41 | Q006 |
| ENG-Q14 | Q045 | WF-Q42 | Q042 |
| ENG-Q15 | Q057 | WF-Q43 | Q043 |
| ENG-Q16 | S11 (settled) | WF-Q44 | Q051 |
| ENG-Q17 | S12 (settled) | WF-Q45 | S11 (settled) |
| ENG-Q18 | Q024 | SET-Q01 | Q075 |
| ENG-Q19 | S13 (settled) | SET-Q02 | Q076 |
| ENG-Q20 | Q094 | SET-Q03 | Q038 |
| ENG-Q21 | Q029 | SET-Q04 | Q074 |
| ENG-Q22 | Q069 | SET-Q05 | Q069 |
| ENG-Q23 | Q068 | SET-Q06 | Q073 |
| ENG-Q24 | Q070 | SET-Q07 | Q086 |
| ENG-Q25 | Q071 | SET-Q08 | Q045 |
| ENG-Q26 | S14 (settled) | SET-Q09 | Q048 |
| ENG-Q27 | S15 (settled) | SET-Q10 | Q049 |
| ENG-Q28 | Q077 | SET-Q11 | Q056 |
| ENG-Q29 | S16 (settled) | SET-Q12 | Q057 |
| ENG-Q30 | S17 (settled) | SET-Q13 | Q088 |
| PLG-Q01 | Q009 | SET-Q14 | Q016 |
| PLG-Q02 | Q007 | SET-Q15 | S10 (settled) |
| PLG-Q03 | Q002 | SET-Q16 | S45 (settled) |
| PLG-Q04 | Q010 | SET-Q17 | S05 (settled) |
| PLG-Q05 | Q012 | SET-Q18 | Q017 |
| PLG-Q06 | Q013 | SET-Q19 | Q089 |
| PLG-Q07 | S18 (settled) | SET-Q20 | Q090 |
| PLG-Q08 | Q014 | SET-Q21 | Q091 |
| PLG-Q09 | Q015 | SET-Q22 | Q092 |
| PLG-Q10 | Q012 | SET-Q23 | Q092 |
| PLG-Q11 | Q074 | SET-Q24 | Q093 |
| PLG-Q12 | Q080 | SET-Q25 | Q002 |
| PLG-Q13 | Q003 | SET-Q26 | Q001 |
| PLG-Q14 | Q022 | SET-Q27 | Q008 |
| PLG-Q15 | Q023 | SET-Q28 | Q079 |
| PLG-Q16 | S19 (settled) | SET-Q29 | Q067 |
| PLG-Q17 | Q067 | SET-Q30 | S12 (settled) |
| PLG-Q18 | Q011 | SET-Q31 | S37 (settled) |
| PLG-Q19 | Q016 | SET-Q32 | Q087 |
| PLG-Q20 | S20 (settled) | GR-Q01 | S46 (settled) |
| PLG-Q21 | Q017 | GR-Q02 | S47 (settled) |
| PLG-Q22 | S21 (settled) | GR-Q03 | Q031 |
| PLG-Q23 | Q005 | GR-Q04 | Q031 |
| PLG-Q24 | Q092 | GR-Q05 | S48 (settled) |
| PLG-Q25 | Q045 | GR-Q06 | Q029 |
| PLG-Q26 | Q086 | GR-Q07 | S49 (settled) |
| PLG-Q27 | S22 (settled) | GR-Q08 | Q006 |
| PLG-Q28 | S23 (settled) | GR-Q09 | Q086 |
| PLG-Q29 | S24 (settled) | GR-Q10 | Q035 |
| DSN-Q01 | S01 (settled) | GR-Q11 | Q035 |
| DSN-Q02 | Q020 | GR-Q12 | Q035 |
| DSN-Q03 | Q021 | GR-Q13 | Q034 |
| DSN-Q04 | Q080 | GR-Q14 | S39 (settled) |
| DSN-Q05 | Q081 | GR-Q15 | S50 (settled) |
| DSN-Q06 | S25 (settled) | GR-Q16 | S51 (settled) |
| DSN-Q07 | Q083 | GR-Q17 | Q034 |
| DSN-Q08 | Q085 | GR-Q18 | Q030 |
| DSN-Q09 | Q084 | GR-Q19 | S52 (settled) |
| DSN-Q10 | S26 (settled) | GR-Q20 | Q026 |
| DSN-Q11 | Q033 | GR-Q21 | S53 (settled) |
| DSN-Q12 | Q034 | GR-Q22 | S54 (settled) |
| DSN-Q13 | Q086 | GR-Q23 | S50 (settled) |
| DSN-Q14 | S27 (settled) | GR-Q24 | S55 (settled) |
| DSN-Q15 | S28 (settled) | GR-Q25 | S56 (settled) |
| DSN-Q16 | Q041 | GR-Q26 | S57 (settled) |
| DSN-Q17 | Q044 | GR-Q27 | S58 (settled) |
| DSN-Q18 | S29 (settled) | GR-Q28 | S45 (settled) |
