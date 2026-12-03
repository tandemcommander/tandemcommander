# Feature Specification: Git Client — a graphical Git client plug-in in its own window, laid out like SourceTree

**Feature Branch**: `449-git-client-plugin`
**Created**: 2026-12-03
**Status**: Clarified (2026-12-03, all 94 questions of `clarify-questions.md` answered) — ready for `/speckit-plan`
**Input**: User description: "Cilem noveho rozsireni je vytvoreni noveho pluginu: Git Client. Tento plugin bude grafickym Git klientem. V prehledu souboru zatim nebudou zadne vizualni zmeny, zatim budeme pracovat na samostatnem okne, ve kterem bude hlavni plugin Git klienta fungovat. Detailne analyzuj jak funguje SourceTree Git klient, viz screenshoty v ./temp/git_client - cilem je, aby mel novy plugin stejne UI rozverzeni, nebo alespon co nejvice presne tomotu skvelemu Git klientovi. Take bude vhodne vyresit ruzna nastaveni - napr. jaky git pouzit - preferoval bych, ze Git musi byt nainstalovany v systemu a dostupny prikazem Git. Take bude potreba podporovat git LFS. Bude take vhodne navrhnout vhodnou klavesovou zkratku, ktera otevre Git okno a take bude potreba doresit v jakem adresari bude mozne toto Git okno otevrit - nabizi se root Git repozitare - coz dava smysl, aby se otevrel dany projekt. Ostatnim ponecham na detailni analyze a priprave navrhu. Tato analyza bude soucasti nyni faze specify, kde se alokuje nekolik nezavyslych agentu a kazdy pripravi podklady pro planovani a narvh celeho fungovani tohoto noveho Git UI klienta jakozto plugin pro Tandem Commander. Vse musi byt funkci a detailne promyslene / jedna se o zasadni rozsireni. Vsechny otazky a nejasnosti budou reseny v POVINNE clarify fazi, ve ktere projdeme vsechny potrebne dotazy - tedy nebudeme se omezovat pouze na 5 moznych doplnujicich otazek, ale na fazi clarify priprav tolik otazek, kolik bude potreba vzhledem k tak rozsahle funkcionalite. Treba o 40 a vice... proste jak uznas za vhodne. Zaroven je potreba od zacatku planovat skvele propracovany design tak, aby sedel do aktualniho designu Tandem Commmander (fluet 2 ikony) a skvele fungovala i tmavy styl. Dej si zalezet, analyzuj a analyzuj a pripravuj velmi detailne."

## How to read this specification

- **What it is.** A new plug-in, **Git Client**, that opens its own window: a graphical Git
  client for the repository the user is working in. It copies SourceTree for Windows'
  layout and behaviour as closely as reasonable, uses Tandem Commander's Fluent 2 look and
  works in the Light and the Dark theme. The file panels do not change in this feature.
- **The research behind it.** Seven independent analyses wrote the material this
  specification is built on; they are in `research/` and carry the evidence (measurements on
  this repository, SourceTree 3.4.32's menus and dialogs, the plug-in interface, code
  references, contrast calculations):
  `01-sourcetree-ux-anatomy.md` (UX), `02-git-engine-and-lfs.md` (ENG),
  `03-plugin-integration-and-entry.md` (PLG), `04-visual-design-fluent-dark.md` (DSN),
  `05-workflows-operations-safety.md` (WF), `06-settings-privacy-security-quality.md` (SET),
  `07-history-graph-performance.md` (GR). Requirement texts below cite their source IDs in
  brackets, e.g. *[UX-R16]*.
- **Decisions.** Every behaviour not fixed by the maintainer's request was decided in the
  mandatory clarify phase from `clarify-questions.md` (94 questions Q001–Q094 plus 58 defaults
  settled without asking, S01–S58, which stand as written there); the answers are in
  `## Clarifications`, and requirements below cite the deciding question as *(Qnnn)* or
  *(Snn)*. Q001–Q053, Q072 and Q094 were answered one by one; for Q054–Q093 the maintainer
  took the recommended option.
- **Fixed by the maintainer** (not open to clarify unless the maintainer reopens them): a
  separate Git window, no visual change in the panels; SourceTree's layout as the model;
  Git must be installed in the system and reachable as the command `git`; Git LFS is
  supported; a keyboard shortcut opens the window; the window opens on the repository's
  root; Fluent 2 icons and a polished Dark theme from the start.

## Clarifications

### Session 2026-12-03

The maintainer answers the questions of `clarify-questions.md` one by one (Q001–Q094; the
settled defaults S01–S58 stand unless objected to).

- Q: Which increments does feature 449 itself deliver? (Q001) → A: I1–I4 (SourceTree
  daily-use parity); each increment its own `[449]` commit with its probes and review; every
  Phase 2 item becomes a backlog item with the clarify answers copied into its *Decisions*.
- Q: When does the plug-in get enabled in the default build? (Q002) → A: in the change that
  closes 449 (after I4), together with `PRIVACY.md` and the translations; off until then.
- Q: Does 449 extend the plug-in interface (110 → 111)? (Q003) → A: yes, one append-only
  contract 111 in 449 with five services: view a file (the user's F3 viewer), edit a file (F4
  editor), open the Command Shell in a folder, compare two files in File Comparator, report
  the active icon style.
- Q: Is any integration with hosting services in scope? (Q004) → A: none in 449 (no *Remote*
  toolbar button, no accounts); Phase 2: *Copy remote URL* and *Open remote in browser* on an
  explicit click only.
- Q: Are Git-flow, Custom Actions and a "Git" submenu in the panels' context menu left out?
  (Q005) → A: yes, all three Later (not planned); no Git-flow toolbar slot; interface 111 reserves
  nothing for the panel context menu.
- Q: Do squash merge, remote branch rename, *Clean* (remove untracked files), image diff and
  stash rows in the graph go to Phase 2? (Q006) → A: yes, all five Phase 2; stashes stay in the
  sidebar, images show "binary changed" with sizes in 449.
- Q: What are the plug-in's user-visible and internal names? (Q007) → A: "Git Client" /
  `gitclient` (folder, `.spl`, registry key, `plugins.cfg` entry).
- Q: Does the backlog get a new area for the Git Client's follow-up items? (Q008) → A: yes,
  `git-client`, added in 449 (backlog tool validation, contract, legend).
- Q: Which default shortcut opens the Git window? (Q009) → A: **Ctrl+Shift+G** (as VS Code);
  the browser-like tab mode's *Go to Shortcut* (feature 312, today Ctrl+Shift+G in that mode)
  moves to **Ctrl+Shift+L** — a core change in 449 (312's key table and its contract
  `tab-keys.md`, the reserved-key list, the keyboard-shortcuts help page, tests).
- Q: Repository tabs in one window, or one window per repository? (Q010) → A: one Git window
  with SourceTree-style repository tabs in 449 (one tab per working tree, identity-based, linked
  worktrees as their own tabs); *Open in New Window* in Phase 2.
- Q: What happens when Tandem Commander is closed while a Git write operation runs? (Q011) → A:
  ask "Wait for it / Cancel closing"; Git is never killed; an installer's unattended close is
  refused while a write runs.
- Q: What does the shortcut do for an archive panel or a plug-in file system? (Q012) → A:
  archive → the folder containing the archive (the Command Shell's rule); plug-in file system →
  a message offering *Open Recent Repository* / *Browse…*; the command stays always enabled.
- Q: Does a focused repository folder open when the panel's folder is in no repository?
  (Q013) → A: yes, but only when the panel folder itself is in no repository.
- Q: Which repository opens inside a submodule or nested repository? (Q014) → A: the innermost
  (as Git and SourceTree); the window offers *Open containing repository* when there is one.
- Q: What does the window offer outside a repository, and are Clone and Initialize in 449?
  (Q015) → A: a chooser *Recent* / *Browse* / *Initialize here* / *Clone into this folder*; Clone
  arrives with the remotes increment (I3); `git init` never runs without the user's click.
- Q: Where is an unfinished commit message kept? (Q016) → A: a file per repository in the
  plug-in's user-data folder, written when typing pauses, deleted after a successful commit;
  nothing in `.git/`; with the draft saved the window counts as "nothing to lose".
- Q: How many recent repositories, where listed, history semantics? (Q017) → A: 20, in the Git
  window's File menu, the Plugins submenu and the not-in-a-repository chooser; history semantics
  (*Clear History*, *Save history*); a pinned list in Phase 2; no bookmarks sidebar.
- Q: Is the *Search* view part of 449? (Q018) → A: no, Phase 2; in 449 the sidebar's WORKSPACE
  shows File Status and History, and the History filter bar covers author, message and SHA.
- Q: Where is the diff shown in the History view? (Q019) → A: the bottom-right pane is split —
  commit details on top (collapsible, height to content), the selected file's diff below.
  *Superseded by Q041: there is no diff pane; the bottom-right pane holds the commit details
  only, and a diff opens on request in its own window.*
- Q: Large SourceTree-style toolbar or Tandem's compact toolbar? (Q020) → A: large buttons
  (≈24 px icons, label below) in 449; a compact option in Phase 2.
- Q: Which toolbar buttons, and can users rearrange or hide them? (Q021) → A: the fixed
  SourceTree set (Commit, Pull, Push, Fetch | Branch, Merge | Stash, Discard, Tag … Refresh,
  Terminal, Show in Panel, Settings) **plus** hide / show of each button from the toolbar's
  context menu, remembered (no reordering).
- Q: What does the *Terminal* button open? (Q022) → A: the user's Tandem Command Shell (feature
  071 preset) in the repository root, through interface 111; no own terminal setting.
- Q: What replaces SourceTree's *Explorer* button? (Q023) → A: a *Show in Panel* button
  (active panel, the repository root or the selected item); *Open in Explorer* in the menu and on
  Shift+click.
- Q: How are running operations and their output presented? (Q024) → A: a non-modal progress
  strip (last line, *Show output*, *Cancel* where allowed); on failure an error panel with the
  full output; all output (also `remote:` and hook messages of successful operations) in the
  command log; one write operation per repository at a time.
- Q: Does the window have SourceTree's menu bar, and what does it hold? (Q025) → A: always
  visible, SourceTree's menu names and order, only implemented items (no dead entries).
- Q: Which shortcuts does the Git window use? (Q026) → A: SourceTree's set verbatim, plus History
  navigation (Alt+Down/Up parent/child, Alt+Left/Right selection history, Ctrl+J Jump to, Ctrl+C
  copy SHA), plus F3 / F4 (view / edit) in file lists; all window-local; no remapping.
- Q: Progressive collapse on narrow windows with a 720 × 480 DIP minimum? (Q027) → A: yes —
  toolbar labels, then the right toolbar group, then columns, then the sidebar, then the lower
  area stacks; tested at four widths.
- Q: Full lane graph in 449 or a simplified graph first? (Q028) → A: the full graph in 449
  (coloured lanes, merge lines; angular lines S46, colours by lane occupancy S47, per-theme
  palette S25).
- Q: How much history loads? (Q029) → A: streamed in the background up to 50,000 commits
  (setting), first rows painted at once, continued automatically on scrolling to the end, *Jump
  to* or *Load all*; a lazy per-row detail cache may be added by the plan behind the same UI.
- Q: What happens in a large repository without a commit-graph file? (Q030) → A: above a size
  threshold a hint with an *Optimize history loading* button; the file is written only on that
  click.
- Q: What are the History's default filters? (Q031) → A: SourceTree's — All Branches, Show
  Remote Branches on, Date Order — remembered per repository.
- Q: When do file history (*Log Selected*) and *Blame* come, and from where? (Q032) → A: Phase 2,
  from the Git window and from the panel (plug-in menu) for the file under the cursor.
- Q: How do ref badges look? (Q033) → A: typed colours + icons — current branch filled blue,
  local branch blue outline, remote branch grey, tag yellow, stash purple, detached HEAD red —
  contrast-checked in both themes.
- Q: One chip or two for a local branch and its remote at the same commit; `origin/HEAD`? (Q034)
  → A: one chip with a small cloud glyph when in sync (the tooltip names both); a remote's `HEAD`
  pointer is hidden.
- Q: How are the Date and Author columns formatted? (Q035) → A: the locale's short date + time
  as in the panels; commit date by default (author date as an option); author name only, e-mail
  in the tooltip and details; `.mailmap` respected.
- Q: Are hunk and line staging / unstaging / discarding in 449? (Q036) → A: yes, both hunks and
  lines in 449; one pure patch builder for both, covered by `saltests` and probes (byte fidelity).
- Q: Which File Status modes exist? (Q037) → A: the split view (staged / unstaged) only in 449;
  *No staging* mode in Phase 2; no fluid mode.
- Q: Where is a missing identity stored, and can a repository have its own? (Q038) → A: ask;
  default "this repository only", a checkbox "for all repositories (global)"; the repository
  settings edit the repository's own identity.
- Q: What happens on commit with nothing staged? (Q039) → A: *Commit* is disabled with the reason
  in its tooltip; a separate *Stage all and commit* action with its own shortcut.
- Q: Which commit options are in 449? (Q040) → A: amend, sign-off (remembered per repository),
  push after commit, recent messages, bypass hooks (S12); signing follows the user's
  `commit.gpgsign` without a toggle; a per-commit author override in Phase 2.
- Q: Is the diff view a custom-drawn window or a web page? (Q041) → A: a custom GDI-drawn view —
  **but the diff is never shown or computed automatically**: selecting a file (in History or
  File Status) shows no diff. The diff is a separate function on request: *Show Diff* in the
  file's context menu (and Ctrl+D) opens it in a **separate window** for that one file. Hunk and
  line staging / unstaging / discarding happen in that window. Reason (maintainer): thousands of
  large serialized files whose diff is expensive and of no interest.
- Q: Unified diff only, or also side-by-side? (Q042) → A: both built into the diff window in 449
  (a toggle, remembered); hunk and line staging work in both views; *Compare in File Comparator*
  remains as well.
- Q: Which code page displays a file that is neither BOM-marked nor valid UTF-8? (Q043) → A: the
  system's ANSI code page by default, another one by setting, a per-file *Show as…* override;
  staged bytes are never changed.
- Q: Syntax highlighting in diffs? (Q044) → A: not in 449; a Phase 2 item.
- Q: Does the Git window fetch automatically? (Q045) → A: an option in 449, off by default;
  when on: every 10 minutes, non-interactive (no credential prompt; a failure shows a quiet
  indicator), only while the repository's tab is visible, never on a metered network.
- Q: Is force push available, and how? (Q046) → A: yes, only the lease variant bound to the remote
  commit the user saw (safe against the window's own fetches); offered after a rejected push and
  in the push dialog; *Allow force push* on by default; never for protected branches.
- Q: Protected branches, and rewriting published commits? (Q047) → A: an editable protected list
  per repository (default `main;master;develop;release/*`) blocks force push and remote delete;
  rewriting commits already on a remote warns with the commit list and continues on
  confirmation.
- Q: How are passwords, SSH passphrases and host-key questions asked without a helper? (Q048) →
  A: in 449 the `git-askpass.exe` of the detected Git for Windows, only when the user has no
  askpass of their own; an own themed askpass in Phase 2.
- Q: Where does Pull's merge / rebase choice come from? (Q049) → A: the default follows the
  repository's effective Git configuration; the dialog checkbox changes only this pull; diverged
  branches with nothing configured → ask Merge / Rebase / Cancel, the answer remembered per
  repository in the plug-in's settings; nothing is written to the Git configuration.
- Q: Do Pull / Push / Fetch always open their dialogs? (Q050) → A: yes by default, as SourceTree;
  a setting "run without dialog" runs them at once with the defaults (force push and remote
  deletes still confirm).
- Q: Does *Push changes immediately* push without a dialog? (Q051) → A: yes — the current branch
  to its upstream without a dialog only when it is a fast-forward; otherwise it stops and says
  why.
- Q: How is content lost by a discard or another unrecoverable operation preserved? (Q052) → A:
  a snapshot commit made without touching anything (`git stash create`) before every such
  operation, restorable from the operation journal; the confirmation lists the files and
  *Cancel* is the default button.
- Q: Do discarded untracked files always go to the Recycle Bin? (Q053) → A: yes, always,
  regardless of the core's *Use Recycle Bin* setting; when the Recycle Bin cannot take a file the
  operation stops, and permanent deletion needs a second confirmation.
- Q: Where are safety snapshots kept, and for how long? (Q054) → A: private refs not pushed and
  hidden in the views, kept 30 days or the last 50 per repository (whichever keeps more;
  setting). A snapshot holds only the files the operation changes, so a hunk discard does not
  hash every other large modified file of the working tree (refinement after Q041).
- *The maintainer asked to take the recommended option for the remaining questions (Q054–Q094)
  and to be shown only the decisive ones; Q055–Q093 below are recorded that way.*
- Q: Operation journal and *Undo last operation* in 449? (Q055) → A: yes, for the operations 449
  delivers (grows with each increment); the *Recovery* view in Phase 2.
- Q: Which confirmations may be switched off? (Q056) → A: only where *Undo* exists or nothing is
  lost; never for discard, hard reset, clean, force push or remote delete.
- Q: May a stale lock file be removed? (Q057) → A: never automatically; after retries *Remove lock*
  is offered only when no Git process works in the repository and the lock is older than 60 s,
  with a warning.
- Q: Reset modes? (Q058) → A: Soft, Mixed (default), Keep, Hard; Hard lists the commits and files
  lost, *Cancel* default, snapshot taken.
- Q: Checkout refused because of local changes? (Q059) → A: *Stash and switch* or *Cancel*;
  discarding only through the normal Discard with its safety net.
- Q: Dirty working tree for pull, merge, rebase? (Q060) → A: ask "Stash changes, run, re-apply",
  remembered per repository.
- Q: Remote-changing operations (delete remote branch, push / remove tag, "also delete remote")?
  (Q061) → A: all available in I4; the confirmation names remote and branch, *Cancel* default;
  the checkbox in the local delete dialog unticked by default.
- Q: Recognise this project's backlog-loop run lock? (Q062) → A: no project-specific code; a
  generic warning when another Git process works in the repository; refusal when refs moved
  since the preview.
- Q: Stash functions? (Q063) → A: stash (message, keep staged, include untracked), list, view,
  apply, pop, delete.
- Q: Interactive rebase? (Q064) → A: Phase 2 item (pick, reword, squash, fixup, drop, reorder);
  stopping to edit a commit Later.
- Q: Submodules and worktrees? (Q065) → A: 449 shows submodule changes correctly (read-only entries
  with a summary) and clones recursively; sidebar sections and open / update / init in Phase 2;
  add / remove Later.
- Q: Conflict tools? (Q066) → A: Mine / Theirs for the whole file, Mark resolved / unresolved,
  Restart / Abort, external merge tool, view in File Comparator; per-block choice and a built-in
  three-way editor Later.
- Q: External tools and File Comparator? (Q067) → A: *Compare in File Comparator* through
  interface 111; *External diff* / *Launch merge tool* use the user's configured Git tools; the
  plug-in never writes Git's tool configuration (it shows the command). All on request only.
- Q: Repository uses LFS but Git LFS is missing? (Q068) → A: read-only mode with a banner on how to
  install it; writes disabled until it is installed.
- Q: Running the LFS installation? (Q069) → A: the repository-only installation after
  confirmation; the user-wide one only as an explicitly chosen second button.
- Q: LFS file locks? (Q070) → A: Phase 2; 449 explains why lockable files are read-only.
- Q: Diff of LFS files? (Q071) → A: the on-request diff window shows the size / object change and
  *Compare content* when both versions are local; downloading on demand in Phase 2; never
  automatic traffic.
- Q: Untrusted repository configuration? (Q073) → A: scan; when program-running keys or active
  hooks are found, list them and ask once per repository; until trusted, reads run with the file
  system monitor off.
- Q: "Dubious ownership"? (Q074) → A: explain; *Trust this folder* (adds exactly that path to the
  user's Git configuration after confirmation), *Open this time only* (writes nothing), *Cancel*.
- Q: Which Git? (Q075) → A: PATH only; the settings show the Git in use (path, version) and
  *Detect again*; an installation off PATH is only explained.
- Q: Minimum Git version? (Q076) → A: refuse below 2.41; a non-blocking warning once per Git
  version below a compiled-in security floor (now 2.45.1), kept current by `/tandem-release`.
- Q: "Filename too long"? (Q077) → A: offer to enable long paths for the repository after
  confirmation (repository-local write).
- Q: Plug-in options and Git configuration? (Q078) → A: plug-in behaviour options only; Git
  configuration is read, never written there (writes only through the confirmed actions of
  Q038, Q069, Q074, Q077, Q079).
- Q: Repository settings in 449? (Q079) → A: remotes (add / edit / remove) and the local identity;
  `.gitignore` / `.gitattributes` open in Tandem's editor.
- Q: Icon style Classic? (Q080) → A: the Git window always uses Fluent 2 (with dark variants).
- Q: Plug-in icon? (Q081) → A: Fluent `branch_fork` in blue duotone.
- Q: DPI awareness? (Q082) → A: per-monitor v2 on the Git window's thread, own owner-drawn menus.
- Q: Anti-aliased graph? (Q083) → A: GDI+ (system library, nothing vendored) for the graph cell
  and badges, in this plug-in only.
- Q: Selection colours? (Q084) → A: Windows blue (Dark 264F78), focused and unfocused variants.
- Q: Selected row over the graph? (Q085) → A: the fill starts after the graph; the graph cell
  gets the unfocused-selection tint.
- Q: Author avatars? (Q086) → A: a locally drawn initials disc in the commit details only; no
  network.
- Q: Clone URL with a password? (Q087) → A: warn and offer to clone without it (the credential
  helper asks); the history keeps the URL without the password.
- Q: Command log? (Q088) → A: per window, in memory, credentials redacted, *Copy* / *Save as*;
  cleared on close.
- Q: Git terms in translations? (Q089) → A: command names stay English (Commit, Push, Pull, Fetch,
  Merge, Rebase, Stash, Cherry-pick, Tag); established descriptive nouns translated; a glossary
  pinned per language.
- Q: Who confirms the glossary? (Q090) → A: the plan proposes a glossary table per language; the
  maintainer confirms it once in the plan phase; runs pin it.
- Q: When are translations made? (Q091) → A: each increment refreshes its own texts.
- Q: Documentation and Help menu? (Q092) → A: overview and configuration pages in the help
  sources; in-UI guidance; Help menu: About, Command log, Git / Git LFS documentation links
  (PRIVACY.md links updated).
- Q: Performance budgets? (Q093) → A: 100,000 commits: first page ≤ 500 ms, full graph ≤ 3 s in the
  background, the window never blocked > 100 ms; status of 200,000 files ≤ Git's own time +
  200 ms; probes on a generated large repository.
- Q: Does the window refresh automatically on file-system changes? (Q094) → A: yes; while not
  focused it only marks itself stale and refreshes on activation; on shares without change
  notifications it checks every 10 s while active only. No per-repository switch and no automatic
  fallback to manual refresh (option B was offered and not chosen).
- Q: Does staging a large file not tracked by LFS warn? (Q072) → A: yes, from 10 MB (setting), as
  **one** summary warning per staging action listing the files, with *Track this type in LFS* and
  *Don't warn again for these extensions in this repository* (stored per repository in the
  plug-in's settings, editable in the repository settings).

## Scope and delivery

The specification holds the **whole design**. Delivery is split into increments, each a
reviewable change that leaves a working plug-in. Every requirement is tagged with the
increment that delivers it.

| Increment | Content | Network use |
|-----------|---------|-------------|
| **I1 — Window and history** | Plug-in, menu and shortcut, start folder and repository discovery, git detection and safety checks, the window (tabs, toolbar, sidebar, menu bar, progress strip, command log), the History view with the commit graph, commit details and changed files, the on-request diff window (read-only), settings, theme and icons | none |
| **I2 — Working copy and commit** | File Status view, staging per file, hunk and line (hunks and lines in the diff window), discard with the safety net, the commit box (amend, guides, drafts, identity), operation journal and Undo | none |
| **I3 — Remotes and LFS** | Fetch, pull, push with progress, cancellation and credentials; Clone (Q015); ahead/behind; Git LFS detection, marking, track/untrack, LFS transfers | yes — `PRIVACY.md` |
| **I4 — Branches and repair** | Branches, checkout, merge, rebase (non-interactive), cherry-pick, revert, reset, tags, stashes, remotes, conflict handling, repository settings | yes |
| **Phase 2** (backlog items after 449) | own themed password / passphrase dialog (Q048), per-commit author override (Q040), *No staging* File Status mode (Q037), compact toolbar option (Q020), *Open in New Window* for a repository tab (Q010), pinned repositories (Q017), *Copy remote URL* / *Open remote in browser* (Q004), Search view, file history, blame, image diff (side-by-side is in 449, Q042), syntax colouring (Q044), LFS content download for diffs (Q071), interactive rebase, squash merge, remote branch rename, stash rows in the graph, patches, archive, LFS locks, submodules and worktree management, *Clean* of untracked files, Recovery view (Q006) | — |
| **Later** (not planned; Q005) | Git-flow, built-in three-way merge editor, syntax colouring, bisect, subtrees, custom actions, hosting integration, a Git submenu or status in the file panels | — |

**Scope of feature 449: I1–I4** (decided, Q001) — a client the maintainer can use every day
instead of SourceTree for the covered operations; each increment is its own `[449]` commit
with its probes and review. Phase 2 and Later become backlog items
(`leftover:449`, in the new backlog area `git-client` that 449 adds — Q008) that carry the
clarify answers in their `## Decisions`. The plug-in stays
off in the default build until the change that closes 449 (after I4); that change turns it
on together with `PRIVACY.md` and the translations *(Q002)*. *(Phase 2 / Later lists:
Q004–Q006.)*

## User Scenarios & Testing *(mandatory)*

### User Story 1 — Open the Git window for the project I am in (Priority: P1)

The user stands in a panel anywhere inside a project (a subfolder, the `.git` folder, an
archive inside the project) and presses the Git Client shortcut. The Git window opens on the
repository's root — or, if a tab for it is already open, comes to the front with that tab
active. Outside a repository the window offers to open a recent repository, browse for one,
clone into the folder or initialise a repository there.

**Why this priority**: Every other story starts here; it is also where the maintainer's
explicit requirements meet (shortcut, start directory, system Git).

**Independent Test**: With only I1 built, press the shortcut in `D:\Projects\tandemcommander\src\plugins`
and see the window open on `D:\Projects\tandemcommander` with its history.

**Acceptance Scenarios**:

1. **Given** the active panel shows `<repo>\src\plugins`, **When** the user presses the
   shortcut (default Ctrl+Shift+G), **Then** the Git window opens with a tab for `<repo>`
   showing its History, within 1 second.
2. **Given** a Git window already has a tab for `<repo>`, **When** the shortcut is pressed
   from another subfolder of `<repo>` or through a SUBST drive pointing to it, **Then** no
   second tab opens; the existing tab is activated and the window comes to the front.
3. **Given** the active panel shows `D:\Projects` (not a repository) and the focused item is
   the folder `tandemcommander` (a repository root), **When** the shortcut is pressed,
   **Then** the window opens on `D:\Projects\tandemcommander`.
4. **Given** the active panel is not inside any repository, **When** the shortcut is pressed,
   **Then** a chooser offers *Open Recent Repository*, *Browse…*, *Clone into This Folder…*
   and *Initialize a Repository Here*, and no repository is created unless the user clicks
   the last one.
5. **Given** the active panel shows an FTP or SFTP location, **When** the shortcut is pressed,
   **Then** a message explains that the Git window works with folders on a disk or network
   share and offers *Open Recent Repository* and *Browse…*; the shortcut never does nothing.
6. **Given** the active panel shows the inside of an archive stored in a repository,
   **When** the shortcut is pressed, **Then** the repository containing the archive file opens.
7. **Given** Git is not installed (or installed but not reachable as `git`), **When** the
   shortcut is pressed, **Then** a message says which of the two it is, where Git was looked
   for and what to do; nothing crashes and no empty window appears.
8. **Given** the panel is inside a submodule, **When** the shortcut is pressed, **Then** the
   submodule opens and the window offers a one-click switch to the containing repository.
9. **Given** a repository that was never opened before contains repository-local settings
   that would run programs when Git runs (for example a file-system monitor command or
   hooks), **When** it is opened, **Then** before any Git command runs the user sees the list
   of those programs and chooses *Open* or *Cancel*; the answer is remembered.

---

### User Story 2 — Browse the history with the commit graph (Priority: P1)

The user reads the project's history exactly as in SourceTree's History view: the graph with
coloured lanes, branch and tag badges, date, author and short SHA; selects a commit and sees
its changed files and its details; when they want, they open the diff of one file in its own
window.

**Why this priority**: It is the main view of the screenshot and the first thing the
maintainer sees; it is useful alone (a read-only history browser).

**Independent Test**: Open this repository; compare the visible rows with
`git log --branches --remotes --tags --date-order` and the graph with SourceTree's on the
same commits.

**Acceptance Scenarios**:

1. **Given** this repository (≈3,000 commits, ≈600 refs), **When** the History view opens,
   **Then** the first rows are painted within 0.3 s and the list keeps responding while the
   rest loads.
2. **Given** the filter bar, **When** the user switches *All Branches* ↔ *Current Branch*,
   *Show Remote Branches* on/off, or *Date Order* ↔ *Ancestor Order*, **Then** the list and
   the graph reload accordingly and the choice is remembered for this repository.
3. **Given** a merge commit of a feature branch, **Then** the feature branch's line runs in
   its own lane and colour from its first to its last commit and joins the merge commit; no
   line in the graph is broken or left open.
4. **Given** the working tree has changes, **Then** an *Uncommitted changes* row is shown at
   the top, connected to the HEAD commit.
5. **Given** a commit is selected, **Then** the lower-left pane lists its changed files (sorted
   by file status), the details show SHA, parents (clickable), author, date, committer, refs
   and the full message; selecting a file computes and shows no diff.
5a. **Given** a file of the selected commit, **When** the user chooses *Show Diff* in its context
   menu (or presses Ctrl+D), **Then** a separate diff window opens with that file's change in
   that commit.
6. **Given** two commits are selected, **Then** the files changed between them are listed.
7. **Given** the user types a SHA prefix, a branch or a tag into *Jump to*, **Then** that commit
   is selected and scrolled into view, loading further history if needed (with Cancel).
8. **Given** a new commit is made from a terminal while the window is active, **Then** it
   appears within 2 s, and the selected commit and scroll position stay where they were.

---

### User Story 3 — Review my changes and commit exactly what I want (Priority: P1)

In the File Status view the user sees *Staged files* above *Unstaged files* (as in the second
screenshot), stages whole files, opens the diff of a file on request in its own window to
stage single hunks or selected lines there, writes a commit message and commits — optionally
pushing right after. Nothing is diffed unless the user asks for it.

**Why this priority**: The daily loop of a Git client; line staging is the reason people
choose SourceTree.

**Independent Test**: In a fixture repository with two modified files and one untracked file,
stage one hunk and two lines, commit, and compare the commit with what `git add -p` would
have produced.

**Acceptance Scenarios**:

1. **Given** two modified files and one untracked file, **When** File Status opens, **Then**
   *Unstaged files (3 files)* lists them with modified / untracked glyphs, *Staged files
   (0 files)* is empty, and the Commit toolbar button shows 3.
2. **Given** file A's diff window is open (*Show Diff*), **When** the user clicks *Stage hunk*
   on its second hunk, **Then** only that hunk is staged, A appears in both lists and the diff
   window shows the remaining change.
2a. **Given** a repository with thousands of large changed files, **When** File Status opens and
   the user selects files, **Then** no diff is computed for any file.
3. **Given** three lines of a hunk are selected, **When** *Stage lines* is used, **Then**
   exactly those changes are staged; *Unstage lines* on them in the staged diff (the diff
   window of the staged file) returns them byte for byte.
4. **Given** a file with Windows line endings under automatic line-ending conversion, or a
   file in a non-UTF-8 code page, **When** some of its lines are staged and committed,
   **Then** no untouched line changes (line endings and bytes preserved).
5. **Given** a summary longer than 50 characters, **When** typing, **Then** a counter shows the
   length and the part past column 50 is marked; **When** *Commit* (or Ctrl+Enter) is
   pressed, **Then** the commit carries the message exactly as typed.
6. **Given** a pre-commit hook fails, **When** committing, **Then** its output is shown, no
   commit is created, and the staged state and the message stay as they were.
7. **Given** the user typed a message and closed the window (or the program crashed),
   **When** the repository is opened again, **Then** the message draft is back.
8. **Given** no user name / e-mail is configured, **When** the user commits, **Then** the
   window asks for them and offers to store them for this repository or for all repositories,
   naming where they will be written.

---

### User Story 4 — Throw changes away or undo a mistake without losing work (Priority: P1)

The user discards a file, a hunk or lines; resets the branch; deletes a branch — and can get
the work back when it was a mistake. Nothing is lost silently.

**Why this priority**: The project's standing rule *never lose the user's data*; SourceTree
deletes discarded untracked files permanently and this client must not.

**Independent Test**: Run every destructive operation on a fixture repository; for each,
recover the previous state from the journal / Recycle Bin and compare it byte for byte.

**Acceptance Scenarios**:

1. **Given** a modified tracked file, **When** *Discard* is chosen, **Then** a confirmation
   lists the file, says the change goes to a restorable snapshot, has *Cancel* as the default
   button; after confirming, the file equals the last commit and the journal offers *Restore*.
2. **Given** an untracked file, **When** it is discarded, **Then** it is in the Recycle Bin
   under its original path; **Given** the Recycle Bin cannot take it (network drive, size),
   **Then** the user is asked again with a text that says the deletion is permanent.
3. **Given** a commit was just made, **When** the branch is reset to its parent (*Mixed*),
   **Then** the changes are unstaged and *Undo* restores the commit.
4. **Given** uncommitted changes, **When** a *Hard* reset is chosen, **Then** the confirmation
   lists the commits leaving the branch and the files losing changes, default *Cancel*; after
   confirming, a safety snapshot restores those changes.
5. **Given** an unmerged branch, **When** it is deleted, **Then** the confirmation states how
   many commits exist only on it and requires a separate *Delete anyway*; *Undo* recreates it
   at the same commit.
6. **Given** another process moved the branch after a confirmation was shown, **When** the
   user confirms, **Then** the operation is refused and the preview refreshed — the client
   acts only on what it showed.

---

### User Story 5 — Sync with the team: fetch, pull and push (Priority: P1)

The user sees how many commits the branch is ahead / behind (badges on Pull and Push), fetches,
pulls and pushes with visible progress; authentication works through the user's existing Git
credential setup; nothing is ever force-pushed by accident.

**Why this priority**: Without it the client cannot replace SourceTree.

**Independent Test**: Against a local bare remote created by a script (no network), push a new
branch, pull a fast-forward, pull a diverged branch, and have a push rejected.

**Acceptance Scenarios**:

1. **Given** the branch is 2 behind and 0 ahead, **When** *Pull* is pressed, **Then** it
   fast-forwards without a question and the Pull badge clears.
2. **Given** 1 ahead and 3 behind and no configured pull mode, **When** *Pull* is pressed,
   **Then** the user chooses *Merge* or *Rebase*; nothing changes on *Cancel*.
3. **Given** a local branch without upstream, **When** *Push* is pressed, **Then** the dialog
   proposes the same name on `origin` with *Set upstream* ticked; afterwards ahead/behind is 0/0.
4. **Given** the push is rejected as non-fast-forward, **Then** the message explains it and
   offers *Pull*; no force push happens.
5. **Given** an HTTPS remote that needs sign-in, **When** fetching, **Then** the user's
   credential helper's window appears in front of the Git window; **Given** an SSH key with a
   passphrase or an unknown host key, **Then** the user is asked in a dialog instead of the
   operation hanging or failing silently.
6. **Given** a fetch is running, **When** the user presses *Cancel*, **Then** Git and every
   program it started stop, and any lock file left behind is reported.
7. **Given** a session in which the user starts no remote operation and background fetch is
   off, **Then** neither the plug-in nor Git started by it makes any network connection.

---

### User Story 6 — Work with Git LFS repositories (Priority: P1)

Repositories that store large files in Git LFS open, show their LFS files with real sizes,
download LFS content with progress, let the user track new file types, and explain clearly
when Git LFS is missing.

**Why this priority**: An explicit requirement of the maintainer.

**Independent Test**: A fixture repository with LFS files and a local LFS remote (file
transfer without network): clone, view, change, push, pull.

**Acceptance Scenarios**:

1. **Given** a repository whose attributes use LFS, **Then** LFS-tracked files are marked in
   every file list with their real size, and files whose content is not downloaded are marked
   and can be downloaded from there.
2. **Given** Git LFS is not installed and the repository uses it, **When** the repository
   opens, **Then** one visible explanation says what is wrong, what will fail and how to fix
   it — no cryptic error at the first checkout.
3. **Given** a changed LFS file, **When** its diff is requested, **Then** the change is described
   (old and new size, object identifiers) with a way to compare the contents, not as a
   meaningless pointer text diff.
4. **Given** the user stages several files above the large-file threshold that are not tracked
   by LFS, **Then** one warning lists them and offers to track their type in LFS or not to warn
   again for these extensions in this repository; **When** the second is chosen, **Then** staging
   such files later shows no warning.
5. **Given** a pull or push transfers LFS objects, **Then** the progress shows files and bytes.
6. **Given** LFS is not set up for this user, **Then** the client never runs a machine-wide or
   user-wide LFS installation without an explicit confirmation naming what will be written.

---

### User Story 7 — Branch, merge, rebase, tag and stash (Priority: P2)

From the toolbar, the sidebar and the commit context menu the user creates and checks out
branches (also from a remote branch), merges, rebases the current branch, cherry-picks,
reverts, tags and stashes — with SourceTree's dialogs and options.

**Why this priority**: Daily for many users, but the client is already useful without it.

**Independent Test**: Scripted fixture repositories for each operation, compared with the
command-line result.

**Acceptance Scenarios**:

1. **Given** `origin/feature` with no local branch, **When** it is double-clicked in the
   sidebar, **Then** a local `feature` tracking `origin/feature` is created and checked out.
2. **Given** uncommitted changes conflicting with the target branch, **When** checking out,
   **Then** the files are listed and *Stash and switch* / *Cancel* are offered; nothing is
   discarded.
3. **Given** branch X is checked out in another worktree, **When** X is checked out here,
   **Then** the client says "X is checked out in <path>" and does nothing.
4. **Given** three selected commits, **When** *Cherry-pick* is chosen, **Then** they are
   applied oldest first.
5. **Given** a stash saved with a message including untracked files, **When** *Pop* hits a
   conflict, **Then** the stash entry is kept and the user is told.
6. **Given** a merge commit, **When** *Reverse commit* is chosen, **Then** the user picks the
   mainline parent.

---

### User Story 8 — Resolve a conflict (Priority: P2)

When a merge, rebase, cherry-pick or revert stops in conflicts (started here or outside), a
persistent banner names it with *Continue* / *Abort* / *Skip*; conflicted files are grouped;
the user keeps one side, opens the configured merge tool or compares the sides, marks files
resolved and continues.

**Why this priority**: A client that cannot finish a conflicted pull is not a daily driver.

**Independent Test**: Fixture conflicts for merge and for rebase (where "ours" and "theirs"
are swapped).

**Acceptance Scenarios**:

1. **Given** a merge stopped in conflicts, **Then** a banner names it, the conflicted files are
   grouped at the top with their conflict kind, and *Continue* is disabled until all are
   resolved.
2. **Given** a rebase conflict, **When** the user picks *Keep the version from your commit*,
   **Then** the file holds the user's commit's version (labels name the branch or commit, not
   "mine/theirs").
3. **Given** a file still containing conflict markers, **When** *Mark resolved*, **Then** the
   client warns and asks.
4. **Given** *Abort*, **Then** the state before the operation is restored and the banner
   disappears.

---

### User Story 9 — Move between the Git window and Tandem Commander (Priority: P2)

From any file in the Git window the user shows it in a panel, views it in Tandem Commander's
viewer (also a historical version), edits it, compares two versions in File Comparator, or
opens a terminal in the repository root. After Git operations the panels show the new state.

**Why this priority**: The value of a Git client *inside* a file manager.

**Independent Test**: For a file of the working tree and a file of an old commit, each action
lands in the right place.

**Acceptance Scenarios**:

1. **Given** a file is selected in the Git window, **When** *Show in Panel* is chosen, **Then**
   the main window comes to the front with that file focused in the active panel.
2. **Given** a file of an older commit, **When** *View* is chosen, **Then** that version opens
   in the viewer.
3. **Given** a checkout changed files of a folder shown in a panel, **Then** the panel shows the
   new state without a manual refresh.

---

### User Story 10 — The window fits Tandem Commander in Light and Dark (Priority: P1)

The Git window uses the Fluent 2 icons of Tandem Commander, follows its theme (Default / Dark)
at once when the user switches it, and in Dark shows no light chrome anywhere — menus,
tooltips, scroll bars, list headers, dialogs, the diff and the graph included.

**Why this priority**: An explicit requirement of the maintainer ("polished design from the
start; the dark style must work perfectly").

**Independent Test**: A probe switches Default → Dark → Default with the window open and
measures painted pixels per region; contrast of every colour pair is checked by a test.

**Acceptance Scenarios**:

1. **Given** the Git window is open, **When** the program's theme is switched, **Then** every
   part of the window repaints in the new theme without reopening.
2. **Given** the Dark theme, **Then** no region of the window or of its dialogs shows light
   chrome (measured on painted pixels, also in menus, tooltips and drop-down lists).
3. **Given** either theme, **Then** every text meets a 4.5:1 contrast and every graph lane,
   badge border and status glyph 3:1 against the background it is drawn on, also on a
   selected row.
4. **Given** display scaling of 100–200 %, **Then** icons are sharp and nothing is clipped.

---

### User Story 11 — Set up and configure repositories (Priority: P3)

The user clones a repository (with LFS content), initialises one, adds an existing one,
manages remotes and the repository's user identity, opens `.gitignore` in the editor, and
finds recent repositories in the menu.

**Why this priority**: Less frequent than the daily loop; SourceTree has it, so parity needs it.

**Independent Test**: Clone from a local remote, cancel a clone, edit a remote.

**Acceptance Scenarios**:

1. **Given** a URL and an empty target folder, **When** *Clone* runs, **Then** progress is shown
   and the repository opens in a new tab; **When** it is cancelled, **Then** only the folder
   the client created is removed.
2. **Given** the user types a URL with an embedded password, **Then** the dialog warns and
   the password is never stored in a history or shown in the command log.
3. **Given** *Clear History* in Tandem Commander, **Then** the recent-repositories list is
   emptied, also in open windows.

---

### User Story 12 — Search, file history and blame (Priority: P3, Phase 2)

The user searches commits by message, author or changed content, shows the history of a file
across renames and its blame.

**Why this priority**: Valuable but not needed every day; delivered after 449's increments.

**Independent Test**: Search this repository for a known word; file history of a renamed file.

**Acceptance Scenarios**:

1. **Given** a content search, **Then** it shows progress, can be cancelled and never starts on
   every keystroke.
2. **Given** a renamed file, **When** *Log Selected* is used, **Then** its history before the
   rename is included.

---

### Edge Cases

**Repository kinds and states**
- Fresh repository with no commit yet (unborn branch): opens with an empty history and a
  commit box that creates the first commit.
- Detached HEAD: shown in a banner and in the badge; leaving it with commits on no branch
  warns with the count and offers to create a branch.
- Merge / rebase / cherry-pick / revert / bisect in progress started outside the client: the
  banner appears on open.
- Shallow clone: the boundary commit is distinguishable from a root commit; lines to missing
  parents end visibly. Partial clone: background reads never download objects.
- Bare repository: opens History only (no File Status) or is refused with an explanation (per clarify).
- Linked worktrees (this repository has 10): each opens as its own tab; refs and stashes are
  shared; a branch checked out elsewhere cannot be checked out here.
- Submodules and nested repositories: the innermost opens, with a switch to the outer one.
- A `.git` folder inside another `.git` folder (this repository's backlog worktree): decided by
  Git, never by matching path text.
- Sparse checkout: indicated; File Status shows only the checked-out part.

**Paths and names**
- File and folder names with `*`, `?`, `[`, `]`, a leading `-`, spaces, non-ASCII letters,
  emoji, names that are not valid UTF-8: shown visibly, and every action addresses exactly
  the selected files.
- 20,000 selected files staged or discarded in one action.
- Repository paths longer than 260 characters; paths through SUBST drives, junctions, mapped
  drives and UNC shares; different letter case of the same path.
- Network shares where change notifications do not work, or a server that stops answering:
  the window never freezes; refresh falls back to activation / manual refresh.
- "Dubious ownership" (a repository owned by another user, common on other drives and shares).

**Concurrency**
- Another program (an IDE, another Git client, the backlog loop) holds the index lock or moves
  refs while the window is open or while a confirmation is shown.
- Two write operations requested at once in the same repository: the second waits or is
  refused; reads continue.
- The program is closed, the plug-in unloaded or an installer update requested while a write
  operation runs: the user is asked (attended) or the close is refused (unattended); Git is
  never killed in the middle of a write.

**Environment**
- Git installed after Tandem Commander was started (stale PATH).
- Tandem Commander started from a tool that set `GIT_DIR` / `GIT_WORK_TREE`.
- Tandem Commander running as administrator (the title says so).
- Git older than the minimum version; Git LFS older or missing.
- User Git configuration that changes output (colours, pager, quoting, signature display,
  external diff, mnemonic prefixes): results are unaffected.
- Commit signing configured (GPG / SSH): signing prompts work or the failure is explained.
- Hooks that are slow, print output, or fail.
- Portable edition: two copies from different folders do not share windows or settings.

**Content**
- Binary files, LFS pointers, files above the large-diff threshold, a commit changing 1.7
  million lines (exists in this repository), a change of line endings only, files in a code
  page other than UTF-8, files without a final newline.
- Very large histories (a 1.3-million-commit repository) with and without a commit-graph file.

## Requirements *(mandatory)*

Increment tags: **[I1]**–**[I4]** as in *Scope and delivery*; **[P2]** = Phase 2 (after 449);
**[L]** = Later. Source IDs from the research documents in *italic brackets*.

### Functional Requirements

#### A. The plug-in and how the window is opened

- **FR-001** [I1] A new plug-in **Git Client** (internal name `gitclient`, Q007) MUST be part of the tree, built and shipped through
  the normal plug-in configuration, with language modules for every enabled language. It MUST
  NOT change anything visible in the file panels. *[PLG-R25]*
- **FR-002** [I1] The Plugins menu MUST contain a *Git Client* submenu with *Open Repository*,
  *Recent Repositories ▸*, *Clone…*, *Initialize Repository Here…* and the plug-in's
  configuration. *[PLG-R01]*
- **FR-003** [I1] *Open Repository* MUST have the default keyboard shortcut **Ctrl+Shift+G**,
  which after this feature no command of the program or of a shipped plug-in uses in any
  documented option combination; the user MUST be able to change it with the program's
  plug-in shortcut settings. *[PLG-R02]* *(Q009)*
- **FR-003a** [I1] In the browser-like tab-shortcut mode (feature 312) *Go to Shortcut* MUST
  move from Ctrl+Shift+G to **Ctrl+Shift+L**; the classic mode is unchanged (Ctrl+T). The
  key table, its contract, the program's reserved-key list, the keyboard-shortcuts help page
  and the tests MUST say so, and Ctrl+Shift+L MUST be free of every shipped plug-in.
  *(Q009)*
- **FR-004** [I1] The shortcut and the menu item MUST never do nothing silently: when the
  window cannot open for the active panel, a message MUST say why and offer alternatives.
  *[PLG-R04]*
- **FR-005** [I1] When the active panel shows a disk or UNC folder inside a working tree, the
  window MUST open on that working tree's root, from any subfolder and from inside the Git
  metadata folder. *[PLG-R05]*
- **FR-006** [I1] For a panel showing the inside of an archive, the folder containing the
  archive MUST be the start folder. *[PLG-R06]* *(Q012)*
- **FR-007** [I1] For a panel showing a plug-in file system (FTP, SFTP, …) the window MUST NOT
  open; a message MUST explain why and offer *Open Recent Repository* and *Browse…*; the
  panel's last disk path is not used. *(Q012)*
- **FR-008** [I1] When the start folder is not inside a working tree and the focused item is a
  folder that is a working-tree root, that working tree MUST open; inside a repository the
  focused item does not count. *[PLG-R07]* *(Q013)*
- **FR-009** [I1] When no working tree is found, the window MUST offer *Open Recent
  Repository*, *Browse…*, *Clone into This Folder…* and *Initialize a Repository Here*, and
  MUST NOT create a repository without an explicit click. *[PLG-R08]*
- **FR-010** [I1] Inside a submodule or nested repository the innermost one MUST open, with a
  one-click switch to the containing repository. *[PLG-R09]* *(Q014)*
- **FR-011** [I1] Opening a repository that is already open MUST activate its existing tab —
  also when reached through a SUBST drive, a junction, another drive mapping or another letter
  case. *[PLG-R10, UX-R35]*
- **FR-012** [I1] Each linked worktree MUST open as its own tab, labelled so it can be told
  from the main working tree. *[PLG-R11]*
- **FR-013** [I1] The Git window MUST be one top-level, non-modal window with its own taskbar
  button and a **repository tab strip** (tab with close button, *+* for a new tab, *▾* list of
  open tabs), as in SourceTree; the tabs open at the next start MUST be restored (default);
  the title shows the repository, branch and ahead/behind (S04).
  *[UX-R01, PLG R6]* *(Q010)*
- **FR-014** [I1] Browsing folders in panels, building menus and refreshing panels MUST NOT
  start Git; Git runs only for a repository whose window the user opened, for commands the
  user starts there, for refreshes of that window, and for background fetch if the user
  enabled it. *[ENG-R19, SET R4]*
- **FR-015** [I1] Paths of any length the panels support MUST open; a path that cannot be
  handled MUST be refused with a message, never shortened. Non-ASCII names MUST appear and
  work correctly everywhere. *[PLG-R12, PLG-R13, UX-R37]*
- **FR-016** [I1] Closing the program while the Git window is idle MUST close it. Closing the
  program normally while a Git write operation runs MUST ask *Wait for it* / *Cancel closing*
  and MUST NOT stop the running Git process *(Q011)*. An installer's update MUST close an idle window without a prompt
  and MUST be declined (without a prompt) while a write operation runs or an unsaved commit
  message exists. Unloading the plug-in MUST close the window cleanly or refuse with an
  explanation. *[PLG-R19, PLG-R20, PLG-R24]*
- **FR-017** [I1] The window MUST remember its placement, layout and view per monitor setup
  and restore it on the next open. *[PLG-R21, DSN-R14]*

#### B. Git installation, environment and safety of running Git

- **FR-018** [I1] The plug-in MUST use the Git installed in the system and reachable as the
  command `git` through the PATH; it MUST NOT ship its own Git. It MUST search only absolute
  PATH folders and start Git by its full path, never a `git.exe` from the current folder or a
  relative PATH entry. *[ENG-R01, SET F5]*
- **FR-019** [I1] When Git is not on the program's PATH, the plug-in MUST also look at the PATH
  currently defined for the user and the system (Git installed after the program started)
  before reporting Git as missing. *[ENG-R02]*
- **FR-020** [I1] When Git cannot be found, a message MUST say whether Git is installed but not
  reachable, or not installed, and what to do. *[ENG-R03]*
- **FR-021** [I1] The plug-in MUST refuse a Git older than the minimum version (default
  **2.41**, the version that gives ahead/behind of all branches in one query) and name the
  version and path found; below a known security floor (now 2.45.1) it MUST warn once per Git
  version without blocking; the options MUST show the Git path, Git version and Git LFS
  version in use. *[ENG-R04, ENG-R05, SET S1]* *(Q075, Q076)*
- **FR-022** [I1] No Git command started by the plug-in may show a console window, open an
  editor or pager, or wait for terminal input; a command that would need input MUST fail with
  an explanation instead of hanging. *[ENG-R06, ENG-R13]*
- **FR-023** [I1] Repository-redirecting environment variables inherited by the program MUST
  NOT reach Git: the window always shows the repository the user opened. *[ENG-R08]*
- **FR-024** [I1] Results MUST NOT depend on the user's Git configuration of colour, pager,
  quoting, prefixes, signature display or external diff tools, nor on Git's message language.
  *[ENG-R15]*
- **FR-025** [I1] Before the first Git command in a repository not opened before, the plug-in
  MUST detect repository-local configuration and hooks that run programs, list them and ask
  *Open* / *Cancel*; the answer MUST be remembered for that repository. *[ENG-R20, SET R5]*
  *(Q073)*
- **FR-026** [I1] When Git reports "dubious ownership", the window MUST explain it with the
  path and owner and let the user trust exactly that folder (persistently, after a
  confirmation naming the file that will be changed), open it this time only, or cancel.
  *[ENG-R21, PLG-R14]* *(Q074)*
- **FR-026a** [I1] When Git fails because a path in the working tree is too long, the window
  MUST explain it and offer to enable long paths for this repository only, after a
  confirmation. *(Q077)*
- **FR-027** [I1] The plug-in MUST NOT change the user's or the system's Git configuration,
  nor install hooks, without an explicit confirmation naming what will be written.
  *[ENG-R36]*
- **FR-028** [I1] Background reads (status, history, refs) MUST NOT modify the repository and
  MUST NOT take locks. At most one writing operation per repository MAY run at a time; reads
  MUST continue to work during a write. *[ENG-R09, ENG-R26]*
- **FR-029** [I1] When another program holds a lock, the plug-in MUST retry briefly, then tell
  the user, and MUST NEVER delete a lock file without the user's confirmation; removal is
  offered only when no Git process works in the repository and the lock is older than 60 s.
  *[ENG-R27, WF-R07]* *(Q057)*
- **FR-030** [I2] Every operation on selected files MUST act on exactly those files, whatever
  characters their names contain, and MUST work for any number of files in one action.
  *[ENG-R10, ENG-R11]*
- **FR-031** [I1] Changes made outside the window (an editor, a terminal, another client, the
  backlog automation) MUST appear within 2 s while the window is active and on the next
  activation otherwise; the window's own refreshes MUST NOT trigger further refreshes; a
  refresh MUST keep the selection and scroll position. *[ENG-R30, ENG-R31, UX-R27, GR-R18]*
- **FR-032** [I1] Success or failure of an operation MUST be decided by Git's result; warnings
  of a successful command MUST NOT be reported as errors. *[ENG-R29]*

#### C. Window layout (SourceTree's structure)

- **FR-033** [I1] The window MUST present, top to bottom: an always visible menu bar (File, Edit,
  View, Repository, Actions, Tools, Help — only implemented items, Q025), the repository tab strip, a toolbar with large labelled
  icons, and a body split into a left **sidebar** and a **main area** that shows the *File
  Status*, *History* or (P2) *Search* view; switching by the sidebar's WORKSPACE items and
  Ctrl+1 / Ctrl+2 / Ctrl+3. *[UX-R01, UX-R02, DSN-R13]*
- **FR-034** [I1] The toolbar MUST contain, in this order, **Commit, Pull, Push, Fetch |
  Branch, Merge | Stash, Discard, Tag** and right-aligned **Refresh, Terminal, Show in Panel
  (SourceTree's *Explorer*; *Open in Explorer* on Shift+click and in the menu), Settings**;
  each with a Fluent 2 icon, a label under it, a tooltip and an accessible name. Commands not
  applicable MUST stay visible and greyed. Git-flow and Remote are not in scope (Q004, Q005).
  *[UX-R03, DSN-R11]* *(Q020, Q021, Q023)*
- **FR-034a** [I1] The toolbar's context menu MUST let the user hide and show each button; the
  choice MUST be remembered; the order of the buttons is fixed; a hidden button's command stays
  available from the menu bar and its shortcut. *(Q021)*
- **FR-035** [I1/I3] Badges MUST show the number of pending files on Commit, the number of
  commits behind the upstream on Pull and ahead on Push, computed from local data, hidden when
  zero. *[UX-R04, DSN-R12]*
- **FR-036** [I1] The sidebar MUST show WORKSPACE (File Status with the pending count,
  History; Search in P2), a filter box, and the collapsible sections BRANCHES (a tree split on `/`,
  the checked-out branch marked, ↑ahead ↓behind), TAGS, REMOTES (each remote with its branches
  as a tree), STASHES and (P2) SUBMODULES; the filter box filters all of them by name.
  *[UX-R06, UX-R07]*
- **FR-037** [I4] Each sidebar item MUST have SourceTree's context menu (branch: Checkout,
  Merge into current, Rebase current onto, Pull, Push, Track remote branch, Rename, Delete,
  Copy name; remote branch: Checkout, Pull into current, Merge, Delete on remote; tag:
  Checkout, Push, Delete; remote: Fetch, Edit, Remove; stash: Apply, Pop, Delete, Show);
  double-clicking a local branch MUST check it out. *[UX-R08]*
- **FR-038** [I1] Inside the Git window SourceTree's keyboard shortcuts MUST work (F5 refresh,
  Ctrl+1/2/3 views, Ctrl+Shift+C commit, Ctrl+Shift+L pull, Ctrl+Shift+P push,
  Ctrl+Shift+F fetch, Ctrl+Shift+B branch, Ctrl+Shift+M merge, Ctrl+Shift+T tag,
  Ctrl+Shift+S stash, Ctrl+Enter commit, and the rest listed in research 01 R4) together with
  F3 / F4 (view / edit) in file lists; every command MUST be reachable by keyboard; F6 /
  Shift+F6 MUST cycle the panes. *[UX-R33, DSN-R21]* *(Q026)*
- **FR-039** [I1] A running operation MUST be shown in a non-blocking progress strip inside the
  window (what runs, its last output line, progress, *Cancel* where safe, *Show output*); a
  failed operation MUST show its complete output in an error panel; messages of successful
  operations (hooks, `remote:` lines) stay reachable in the command log. *[UX-R26, ENG-R28]* *(Q024)*
- **FR-040** [I1] A **command log** MUST list every Git command the window ran with time,
  result, the command line and the output, with passwords and tokens removed; it MUST be kept
  in memory only, per window, and saved or copied only on the user's request. *[SET R7]*
  *(Q088)*
- **FR-041** [I1/I4] Persistent, non-modal banners MUST show: an operation in progress (merge,
  rebase, cherry-pick, revert, bisect) with *Continue* / *Abort* / *Skip* where Git allows,
  the number of conflicted files, a detached HEAD, an unborn branch, a shallow / sparse /
  partial clone, and missing Git LFS. *[UX-R24, ENG-R22, DSN-R23]*
- **FR-042** [I1] Splitter positions, sidebar width, column widths, the current view and the
  view options MUST be remembered (per repository where repository-specific); the plug-in MUST
  NOT store anything inside the repository. *[UX-R36, SET R1]*

#### D. History view and commit graph

- **FR-043** [I1] The History view MUST show the columns **Graph | Description | Date | Author
  | Commit**, with ref badges before the subject in Description; columns MUST be resizable,
  reorderable and hidable (Description excepted). *[UX-R09, GR-R14]*
- **FR-044** [I1] The filter bar MUST offer *All Branches* / *Current Branch* (P2: a chosen
  branch), *Show Remote Branches*, *Date Order* / *Ancestor Order*, an author filter and *Jump
  to* (SHA prefix, branch or tag), *First Parent* and *Show tags*; under an author or message
  filter the Graph column shows commit dots only (no false lines); the choices MUST be
  remembered per repository. Defaults:
  All Branches, remote branches shown, Date Order (as the screenshot). *[UX-R11, GR-R21]*
  *(Q031)*
- **FR-045** [I1] The graph MUST show the commits of local branches, tags, HEAD and (when
  chosen) remote branches — never stashes, notes or internal references as lines — in the order
  Git produces for the chosen ordering. *[GR-R01, GR-R11]*
- **FR-046** [I1] The graph MUST be correct and stable: every line continuous across rows; a
  branch keeps its column and its colour from its first to its last row; adjacent lanes have
  different colours; a merge draws one line per non-first parent (an octopus merge *n − 1*);
  no lane stays open after a complete history; a line whose parent is not loaded ends with a
  visible "continues" mark and a shallow boundary differs from a root commit. Lines are angular
  as in SourceTree; a new line takes the next colour not used by its neighbours. *[GR-R02–R10]*
  *(Q028, S46, S47)*
- **FR-047** [I1] The HEAD commit MUST be drawn with a ring node and a bold row; with changes in
  the working tree an *Uncommitted changes* row MUST appear at the top, connected to HEAD with a
  distinct line. *[UX-R12, GR-R09]*
- **FR-048** [I1] Ref badges MUST distinguish the checked-out branch, local branches, remote
  branches, tags, a detached HEAD and stashes by colour **and** icon or weight; a local branch
  and its remote at the same commit MUST be shown as one badge with a cloud glyph whose tooltip
  names both; badges that do not
  fit MUST collapse into one "+N" badge whose tooltip lists them all; a remote's `HEAD`
  pointer is not shown as a badge. *[DSN-R16, GR-R12]* *(Q033, Q034)*
- **FR-049** [I1] Selecting one commit MUST show its changed files (lower left) and its details
  (SHA, parents as links that select the parent, author, date, committer, refs, full message)
  in the lower-right pane. Selecting a file MUST NOT compute or show a diff. *[UX-R13, WF-R52]*
  *(Q019, Q041)*
- **FR-049a** [I1] Lists of changed files (of a commit, between two commits, of the working
  tree) MUST show names and change kinds only; no line counts or other content comparison may
  be computed for them automatically. *(Q041)*
- **FR-050** [I1] Selecting two commits MUST list the files changed between them; a commit
  MUST also be comparable with the working copy. *[GR-R23, WF-R53]*
- **FR-051** [I4] The commit context menu MUST offer Checkout…, Branch…, Tag…, Merge…,
  Rebase…, Cherry-pick, Reverse commit…, Reset current branch to this commit (Soft / Mixed /
  Hard), Copy SHA, Copy short SHA, Copy message; (P2) Create patch…, Archive…. *[UX-R14]*
- **FR-052** [I1] History MUST load progressively: the first rows painted while loading, the
  window responsive (input handled within 0.1 s) during any load, loading capped (default
  50,000 commits) and continued on demand (scrolling to the end, *Jump to*, *Load all*)
  without reloading shown rows; a new load, a filter change, a refresh or closing MUST stop
  the previous load at once. *[GR-R15–R17]* *(Q029)*
- **FR-052a** [I1] In a large repository without a commit-graph file the window MUST offer, as a
  hint above a size threshold, an *Optimize history loading* action; it MUST NOT write that
  file without the user's click. *[GR-R20]* *(Q030)*
- **FR-053** [I1] Subjects and author names MUST be shown correctly for any Unicode text;
  invalid bytes MUST show as a visible replacement character; truncation MUST cut at a whole
  character with an ellipsis and give the full text in a tooltip. *[GR-R13, ENG-R14]*
- **FR-054** [I1] Keyboard navigation MUST move to the first parent (Alt+Down) and to a child
  (Alt+Up) of the selected commit and back / forward through the selection history
  (Alt+Left / Alt+Right); Ctrl+J focuses *Jump to*; Ctrl+C copies the SHA. *[GR-R22]* *(Q026)*
- **FR-055** [I1] The commit details MUST show the author with locally drawn initials in a
  coloured circle; no image is loaded from the network. *[UX-R28, DSN-R24]* *(Q086)*
- **FR-056** [I1] Dates MUST be shown in the program's locale short date and time (as the
  panels); the Date column MUST show the commit date by default (author date as an option);
  the Author column shows the name (e-mail in the tooltip and details), respecting the
  repository's author-name mapping. *(Q035)*

#### E. File Status, staging and committing

- **FR-057** [I2] The File Status view MUST show, across the main area (there is no diff pane),
  **Staged files (n)** above **Unstaged files (n)** with the buttons *Unstage All / Unstage Selected* and *Stage All / Stage Selected* and
  a per-row − / + button, multi-selection, Space or double-click toggling the staged state and
  Ctrl+Shift+Plus / Ctrl+Shift+Minus staging / unstaging the selection — as in the second
  screenshot. Untracked files are listed among unstaged files. *[UX-R16, UX-R17, WF-R10]*
- **FR-058** [I2] The file lists MUST offer *Show only* (Pending — default, Conflicts,
  Untracked, Ignored, Clean, Modified, All), sorting (file status — default, path, file name
  and their reverses), flat list (default) or tree, and a path filter. *[UX-R18]*
- **FR-059** [I2] The diff window of a working-tree file (staged or unstaged change) MUST allow
  staging, unstaging and discarding a single **hunk**; after the action it shows the remaining
  change. *[UX-R19, WF-R11]* *(Q036)*
- **FR-060** [I2] The diff window MUST allow staging, unstaging and discarding a **selection of
  lines**. *[WF-R12]* *(Q036)*
- **FR-061** [I2] Partial staging MUST leave every byte outside the selected lines unchanged,
  including line endings under automatic line-ending conversion, non-UTF-8 content and a
  missing final newline. *[WF-R13]*
- **FR-062** [I2] Partial staging MUST be disabled, with a visible reason, for binary, LFS,
  conflicted and submodule entries, for content not fully loaded and while whitespace is
  ignored in the view; hunk and line buttons MUST NOT change meaning while the diff scrolls.
  *[WF-R14, WF-R15]*
- **FR-063** [I2] The commit box MUST show the identity Git will use, a message field with
  guides at column 50 (summary) and 72 (body) and a summary length counter, the last 20
  messages of the repository, *Amend latest commit* (loads the last message; warns when the
  commit is already on a remote), *Sign off* (remembered per repository), *Push changes
  immediately to <upstream>* (off by default, remembered per repository; pushes without a
  dialog only when it is a fast-forward, otherwise stops and says why) and the *Commit* button
  (Ctrl+Enter). *Commit* MUST be disabled, with the reason in its tooltip, when nothing is
  staged; a separate *Stage all and commit* action exists. *Bypass commit hooks* is offered
  unchecked and never remembered (S12). Commit signing follows the user's
  Git configuration. *[UX-R21, WF-R16, WF-R17, WF-R19, WF-R20]* *(Q039, Q040, Q051)*
- **FR-064** [I2] The commit message MUST be recorded exactly as typed (any length, multi-line,
  UTF-8 without BOM, lines starting with `#` kept unless the user's Git configuration says
  otherwise). *[ENG-R12, WF-R18]*
- **FR-065** [I2] The message draft MUST survive closing the window, switching views, a failed
  commit and a crash of the program: it is kept in a file per repository in the plug-in's
  user-data folder, written when typing pauses and deleted after a successful commit
  *(Q016)*. *[WF-R09, SET R8]*
- **FR-066** [I2] When the identity is missing, committing MUST ask for name and e-mail and
  offer to store them for this repository or for all repositories, naming where they are
  written; the default is "this repository only". *[UX-R22]* *(Q038)*
- **FR-067** [I2] Hooks configured in the repository MUST run as on the command line; their
  output MUST be shown when they fail or print; a failed commit MUST leave the index and the
  message as they were. *[ENG-R41, WF-R21]*
- **FR-068** [I2] A commit that fails because signing failed MUST be explained (which program,
  what to configure). *[ENG-R42]*
- **FR-069** [I2] The file context menu MUST offer *Show Diff* (Ctrl+D), Stage / Unstage, Discard…, Remove…, Ignore…,
  Stop Tracking, Resolve Conflicts ▸ (I4), View, Edit, Show in Panel, Copy Path, Track in Git
  LFS (I3); (P2) Log Selected…, Blame Selected…. *[UX-R23]*

#### F. Diff viewer (on request, in its own window)

- **FR-069a** [I1] A diff MUST be computed only when the user asks for it: *Show Diff* in the
  context menu of a file (History file list, File Status lists, stash, conflict list) and its
  shortcut Ctrl+D open a **separate, non-modal diff window** for that one file and that context
  (a commit, two commits, staged change, unstaged change). Nothing else — selecting a file,
  opening a view, a refresh — computes a diff. The diff window follows the theme, closes with
  Esc and refreshes its content after a staging action made in it. *(Q041)*
- **FR-070** [I1] The diff MUST be shown unified (default) or side-by-side (FR-074a), split into hunks with headers, with two line-number
  gutters, `+` / `−` markers **and** tinted backgrounds for added and removed lines, changed
  words highlighted within a line, in a monospace font (default Consolas, configurable).
  *[DSN-R18]* *(Q041)*
- **FR-071** [I1] The diff MUST offer *Lines of context* (1, 3 — default, 6, 12, 25, 50, 100),
  *Ignore whitespace*, *Show whitespace* and a tab width (default 4). *[UX-R20, WF-R57]*
- **FR-072** [I1] Binary changes MUST show old and new sizes; LFS changes MUST be described
  (sizes, object identifiers) with a way to compare contents; renames, mode changes and
  changes of line endings only MUST be identified as such; a diff above the threshold
  (default 2 MiB of diff text or 5,000 changed lines; setting) *(S44)* MUST be replaced by a notice with *Show anyway*.
  *[UX-R20, WF-R58, WF-R59, WF-R61, ENG-R38]*
- **FR-073** [I1] Text MUST be shown in its detected encoding (byte-order mark, UTF-8, otherwise
  the system's ANSI code page by default, another one by setting) with a per-file *Show as…*
  override; staging never changes the bytes. *[WF-R60]* *(Q043)*
- **FR-074** [I1] Text in the diff and in the details MUST be selectable and copyable.
- **FR-074a** [I1] The diff window MUST offer a **side-by-side** view besides the unified one (a
  toggle, remembered): old and new text in two aligned columns with the same markers, tints,
  line numbers and intra-line highlights; hunk and line staging, unstaging and discarding MUST
  work in both views. *(Q042)*
- **FR-075** [P2] Image diff, word-diff mode, syntax colouring. *(Q044, Q006)*

#### G. Remotes and synchronisation

- **FR-076** [I3] *Fetch* MUST fetch all remotes with the remembered *prune* and *tags* options
  and MUST NOT prune local tags. *[WF-R22]*
- **FR-077** [I3] *Pull* MUST follow the repository's configured pull mode; when none is
  configured and the branches diverged it MUST ask *Merge* or *Rebase* (remembered per
  repository); a fast-forward MUST happen without a question. *[WF-R25]* *(Q049)*
- **FR-077a** [I3/I4] Pull, merge and rebase on a working tree with changes MUST ask whether to
  stash the changes, run, and re-apply them (remembered per repository). *(Q060)*
- **FR-078** [I3] *Push* MUST push the current branch (or chosen branches) and optionally tags;
  a branch without upstream MUST get the same name on `origin` proposed with *Set upstream*
  ticked; a rejected push MUST be explained with an offer to pull and MUST NOT be retried with
  force automatically. Pull, Push and Fetch MUST open SourceTree's dialog by default, with an
  option to run without it. *[WF-R26, WF-R27]* *(Q050)*
- **FR-079** [I3] A force push MUST always be confirmed naming the remote commits it replaces,
  MUST be the "with lease" kind bound to the remote state the user saw (also safe against the
  window's own fetches), and MUST NOT be offered for protected branches — a per-repository
  list, default `main`, `master`, `develop`, `release/*`, which also blocks deleting those
  branches on the remote. It is offered after a rejected push and in the push dialog; the
  option *Allow force push* is on by default. *[WF-R28, UX-R15]* *(Q046, Q047)*
- **FR-080** [I3] Clone, fetch, pull and push MUST show progress (phase, percentage, objects,
  transfer rate, LFS files and bytes) and MUST be cancellable; cancelling MUST stop Git and
  every program it started, and MUST report any lock file left behind. *[ENG-R24, ENG-R25,
  ENG-R39]*
- **FR-081** [I3] Authentication MUST be left to the user's Git credential setup (credential
  helper, SSH agent); a credential window MUST appear in front of the Git window; an SSH
  passphrase or an unknown host key MUST be asked in a dialog; the plug-in MUST NOT store,
  log or display passwords, tokens or passphrases, nor a password embedded in a remote URL.
  *[ENG-R16–R18]* *(Q048)*
- **FR-082** [I3] The window MUST show ahead/behind counts for the current branch (toolbar) and
  for each local branch with an upstream (sidebar). *[WF-R24]*
- **FR-083** [I3] Background fetch MUST be an option, **off by default**; when enabled it runs
  every 10 minutes (setting) only while the repository's tab is visible, never on a metered
  network, never shows a window or a credential prompt (a failure shows a quiet indicator) and
  never runs during a foreground operation. *[WF-R23, SET S7]* *(Q045)*

#### H. Branches, tags, stashes and remotes

- **FR-084** [I4] The user MUST be able to create a branch from HEAD or from any commit, branch
  or tag, with *Checkout new branch*. *[WF-R30]*
- **FR-085** [I4] Checking out a remote branch MUST create (or reuse, never reset) a local
  tracking branch; checking out with conflicting local changes MUST list the files and offer
  *Stash and switch* or *Cancel* (never discard in the first dialog); a branch checked out in
  another worktree MUST be refused with its path; leaving a detached HEAD with commits on no
  branch MUST warn with the count and offer to create a branch. *[WF-R31–R34, UX-R38]*
- **FR-086** [I4] Branches MUST be renamable and deletable; deleting an unmerged local branch
  MUST state how many commits exist only on it and require a separate *Delete anyway*;
  deleting a remote branch or tag MUST have its own confirmation naming the remote reference.
  *[WF-R35, WF-R36]*
- **FR-087** [I4] Merge MUST offer fast-forward-if-possible and always-create-a-merge-commit
  with an editable message, and MUST NOT start on a working tree with changes unless they are
  stashed first. *[WF-R37]*
- **FR-088** [I4] Rebasing the current branch onto another (non-interactive) MUST be available;
  [P2] interactive rebase. *[WF-R38]*
- **FR-089** [I4] Cherry-pick MUST apply several selected commits oldest first; reverting a
  merge commit MUST ask for the mainline parent. *[WF-R39, WF-R40]*
- **FR-090** [I4] Reset MUST offer Soft, Mixed (default), Keep and Hard with a one-line
  explanation each and MUST show the commits that leave the branch; Hard lists the files that
  lose changes and takes a safety snapshot first. *[WF-R41]* *(Q058)*
- **FR-091** [I4] Tags MUST be creatable (lightweight or annotated), pushable and deletable
  locally and on a remote. *[WF-R42]*
- **FR-092** [I4] Stash MUST support a message, *include untracked* and *keep staged*; Apply,
  Pop (entry kept on conflict), Delete with confirmation, and viewing a stash's diff including
  its untracked files. *[WF-R43]* *(Q063)*
- **FR-093** [I4] Remotes MUST be addable, editable and removable. *[WF-R44]*

#### I. Data safety (applies to every operation)

- **FR-094** [I2/I4] Every operation MUST belong to one safety class — read-only;
  local and recoverable from Git's own history; local and recoverable only through the
  plug-in's record; local and not recoverable by Git; remote-changing — and the class
  decides its guard. *[WF R-SAFE-1]*
- **FR-095** [I2] Confirmations of operations that lose data or change a remote destructively
  MUST list what will be lost (files, commits, remote commits), say how to get it back or that
  it cannot be, have *Cancel* as the default button and a verb on the affirmative button
  ("Discard 3 files"); they MUST NOT offer "don't ask again". Confirmations MAY be switched off
  only where *Undo* exists or nothing is lost. *[WF-R05]* *(Q056)*
- **FR-096** [I2] Before discarding tracked changes (file, hunk, lines), a hard reset, or
  restoring a file over local changes, the current content MUST be preserved in a restorable
  snapshot kept by the plug-in (not pushed, hidden in the views, kept 30 days or the last 50
  per repository, whichever keeps more); the snapshot holds only the files the operation
  changes; if the snapshot cannot be made the operation MUST NOT run. *[WF-R03]* *(Q052, Q054)*
- **FR-097** [I2] Discarded untracked files MUST go to the Recycle Bin; when that is impossible
  the user MUST be asked again with a confirmation saying the deletion is permanent.
  *[WF-R04]* *(Q053)*
- **FR-098** [I2] Every operation that changes branches, the index or the working tree MUST be
  recorded in a per-repository operation journal (kept by the plug-in, outside the repository)
  with the before/after state; the window MUST offer *Undo* of the last journaled operation
  where the inverse is safe and MUST refuse it, with the reason, when the state moved since;
  a Recovery view of the journal follows in P2. *[WF-R01, WF-R02]* *(Q055)*
- **FR-099** [I2] An operation MUST act on exactly the commits and files its confirmation
  showed; if they changed meanwhile (another program, a fetch) it MUST be refused and the
  preview refreshed; when another Git process works in the repository the user is told.
  *[WF-R06]* *(Q062)*
- **FR-100** [I4] Operations that rewrite commits already contained in a remote branch MUST
  warn before running that a force push will be needed, listing those commits. *[WF-R08]*
  *(Q047)*

#### J. Conflicts and external tools

- **FR-101** [I4] An operation in progress MUST be detected also when started outside the
  window, and shown by the banner of FR-041. *[WF-R46]*
- **FR-102** [I4] Conflicted files MUST be listed as a separate group with their conflict kind;
  keep-side actions MUST be labelled with the branch or commit they keep, correctly during a
  rebase. *[WF-R47, WF-R48]*
- **FR-103** [I4] The user's configured merge tool MUST be openable for a conflicted file (a tool
  with an empty command counts as not configured); the two sides MUST be viewable side by side
  in File Comparator; *Mark resolved* MUST warn when conflict markers remain; *Mark
  unresolved*, *Restart merge* and *Abort* MUST be available. The plug-in MUST NOT write
  diff- or merge-tool entries into the user's Git configuration. *[WF-R49–R51]* *(Q066,
  Q067)*

#### K. Git LFS

- **FR-104** [I3] The plug-in MUST detect whether a repository uses Git LFS without requiring
  Git LFS to be installed; when it does and Git LFS is missing, one visible explanation MUST
  say what is wrong, what fails and how to fix it, and the repository MUST open read-only
  (history, status, diff) with writing operations disabled until Git LFS is installed.
  *[ENG-R34, ENG-R35]* *(Q068)*
- **FR-105** [I3] LFS-tracked files MUST be marked in every file list with their real size;
  files whose content is not downloaded MUST be marked and downloadable from there.
  *[ENG-R37, UX-R31]*
- **FR-106** [I3] A *Git LFS* menu MUST offer *Initialize for this repository*, *Track /
  Untrack file patterns*, *Fetch*, *Pull*, *Checkout* and *Prune* LFS content, asking for the
  remote when there are several; *Initialize* writes only the repository's own setup unless
  the user explicitly chooses the user-wide installation. *[UX-R29]* *(Q069)*
- **FR-107** [I3] Staging files above the large-file threshold (default 10 MB; setting) that are
  not LFS-tracked MUST show **one** warning per staging action listing them, offering *Track this
  type in LFS* and *Don't warn again for these extensions in this repository*; extensions so
  excluded (per repository, plug-in settings, editable in the repository settings) never warn
  again. *[UX-R30]* *(Q072)*
- **FR-108** [I3] The plug-in MUST NOT run a user-wide or system-wide LFS installation without an
  explicit confirmation naming what will be written. *[ENG-R36]*
- **FR-109** [I4] Cloning a repository that uses LFS MUST download its LFS content as part of the
  clone with progress. *[ENG-Q26 default]*
- **FR-110** [P2] LFS locks MUST be listable; files MUST be lockable, unlockable and
  force-unlockable from the file lists with a *Locked by* indication; a read-only lockable
  file MUST explain why it is read-only (this explanation already in I3). *[ENG-R40]*
  *(Q070)*

#### L. Integration with Tandem Commander

- **FR-111** [I1] *Show in Panel* on a file or folder of the Git window MUST bring the main window
  to the front with the item focused in the active panel. *[PLG-R15]*
- **FR-112** [I1] A file of the working tree MUST be openable in the program's viewer and editor;
  [I2] a historical version MUST be openable in the viewer. *[WF-R62, WF-R63]*
- **FR-113** [I4] Two versions of a file MUST be openable in File Comparator. *[WF-R64]*
- **FR-114** [I1] *Terminal* MUST open the program's Command Shell (with the user's preset) in
  the repository root. *[WF-R65]* *(Q022)*
- **FR-115** [I2] After an operation that changed the working tree, panels showing folders of that
  working tree MUST show the new state without a manual refresh. *[PLG-R16, WF-R66]*

#### M. Repositories: clone, init, settings, recent list

- **FR-116** [I3] *Clone* MUST take a URL and a target folder, show progress, open the result in
  a new tab, and on cancel remove only the folder the plug-in created; a URL containing a
  password MUST trigger a warning and the password MUST NOT be stored or shown. *[WF-R45,
  SET R7]*
- **FR-117** [I1] *Initialize* and *Add existing repository* MUST be available. *[WF-R45]*
  *(Q015)*
- **FR-118** [I4] A *Repository Settings* dialog MUST manage remotes and the repository's own
  user identity (or "use global"), and open `.gitignore`, `.gitattributes` and the repository
  configuration in the program's editor; changes are written only on OK. *[UX-R34, SET R1]*
  *(Q079)*
- **FR-119** [I1] The recent-repositories list MUST hold up to 20 entries and follow the
  program's history rules: *Clear History* empties it (also in open windows) and with history
  saving off it is not saved; it is offered in the Git window's File menu, the Plugins
  submenu and the not-in-a-repository chooser. *[PLG-R23, SET S25]* *(Q017)*

#### N. Search, file history, blame (Phase 2)

- **FR-120** [P2] A *Search* view MUST find commits by message, author and changed content; a
  content search MUST show progress, be cancellable, never start on every keystroke and never
  download objects. *[GR-R25, WF-R55]* *(Q018)*
- **FR-121** [P2] *Log Selected* MUST show a file's history across renames; *Blame* MUST show
  the last commit of every line; both also reachable from the panel through the plug-in
  menu. *[WF-R54]* *(Q032)*

#### O. Settings and stored state

- **FR-122** [I1] One *Git Client Options* dialog, reachable from the Git window and from the
  Plugins Manager, MUST show the Git installation in use (path, Git and Git LFS versions,
  credential helper, read-only, with *Detect again*) and the plug-in's settings (refresh,
  diff, dates, author display, confirmations of harmless operations, large-file and
  large-diff thresholds, recent-list size, force push, protected branches, background
  fetch). Git's own configuration is only read there, never written. *[SET R1, SET R2]*
  *(Q078)*
- **FR-123** [I1] The plug-in's settings and state (recent repositories with their view state,
  trust decisions, drafts, message history, journal) MUST be stored in the program's own
  configuration and user-data folder — in the portable edition inside the portable copy — and
  nowhere else; nothing MUST be written into repositories. *[SET R3, PLG-R22]*
- **FR-124** [I1] Stored settings MUST be versioned, validated on load, and a value stored by a
  later version MUST be kept untouched. *[SET R3]*
- **FR-125** [I1] Two portable copies running from different folders MUST NOT share or take
  over each other's Git window. *[PLG-R27]*
- **FR-126** [I1] When the program runs as administrator the Git window's title MUST say so.
  *[SET R5]*

#### P. Visual design, theme and icons

- **FR-127** [I1] The Git window MUST use the Dark look exactly when the program's Dark theme is
  active, the Light look in the Default theme and system colours under Windows High Contrast;
  it has no theme setting of its own. *[DSN-R01, PLG-R17]*
- **FR-128** [I1] A theme switch in the program MUST repaint every open Git window and its
  dialogs completely without reopening. *[DSN-R02, UX-R32]*
- **FR-129** [I1] In the Dark theme no region of the window or of its dialogs (title bar, menus,
  tab strip, toolbar, sidebar, filter bar, list headers, lists, scroll bars, splitters,
  details, diff, commit box, progress strip, tooltips, drop-down lists) may show light chrome.
  *[DSN-R03, DSN-R25]*
- **FR-130** [I1] The window MUST have the same chrome, sizes and layout in both themes; nothing
  is hidden or resized in one theme only. *[DSN-R04]*
- **FR-131** [I1] Every text MUST reach a contrast of at least 4.5:1 against its background in
  both themes (secondary and disabled text at least 3:1); graph lanes, nodes, badge borders,
  status glyphs and the focus rectangle at least 3:1 against every background they are drawn
  on, including hover and selected rows. *[DSN-R05–R07]*
- **FR-132** [I1] Every icon of the window MUST come from the Fluent 2 icon style of the program
  with a dark variant (also when the main window uses the Classic icon style) *(Q080, Q081)*;
  the plug-in MUST have its own Fluent 2 icon with a dark variant in the
  program's icon set; icons MUST be sharp at 100–200 % display scaling. *[DSN-R08–R10]*
- **FR-133** [I1] File states (added, modified, deleted, renamed, copied, untracked, ignored,
  conflicted, type change, LFS, locked) MUST each have a distinct glyph, distinguishable without
  colour, and be available as text (tooltip, accessible name). *[DSN-R17]*
- **FR-134** [I1] The window MUST adapt to the monitor's display scaling when moved between
  monitors, without blur or clipping. *[DSN-R20]* *(Q082)*
- **FR-135** [I1] On a narrow window the layout MUST collapse progressively (labels, right
  toolbar group, history columns, sidebar) down to a minimum size of 720 × 480 at 100 %,
  without overlapping controls or cutting text mid-character. *[DSN-R15]* *(Q027)*
- **FR-136** [I1] Dialogs of the plug-in MUST follow the program's dialog house style and MUST NOT
  change the look of controls elsewhere in the program. *[constitution VI]*
- **FR-137** [I1] Selection MUST use a focused colour in the focused pane and a distinct
  unfocused colour in the others; on a selected history row the graph cell keeps a lighter
  tint so the lanes stay legible. *[DSN-R22]* *(Q084, Q085)*

#### Q. Privacy, translations and documentation

- **FR-138** [I1] The plug-in itself MUST make no network connection; network traffic happens only
  through Git commands the user starts (and background fetch when enabled); no telemetry, no
  images from the internet. *[UX-R28]*
- **FR-139** [I4] `PRIVACY.md` MUST describe the Git Client's network use and stored data in the
  same change that enables the plug-in in the default build. *[ENG-R43, PLG-R26, SET R9]*
- **FR-140** [I1] Every UI text MUST be translated into the enabled languages with Git terms
  kept consistent by a per-language glossary confirmed by the maintainer (Git command names on
  buttons and menus stay English); Git's own messages are shown as Git produced them.
  *[SET R10]* *(Q089–Q091)*
- **FR-141** [I1] The plug-in MUST be listed in the plug-in catalogue documentation, the changelog's
  unreleased section and the feature history, and MUST have overview and configuration help
  pages; the Git window's Help menu offers About, the command log and links to the Git and
  Git LFS documentation (links named in `PRIVACY.md`). *(Q092)*

### Key Entities

- **Git installation** — the Git and Git LFS programs found on the system: path, versions,
  credential helper in effect; detected, never bundled.
- **Repository** — a working tree (or bare repository) identified by its root; kind (main
  working tree, linked worktree, submodule, nested), state (clean, changes, operation in
  progress, detached, unborn, shallow, sparse, partial), LFS use, trust decision.
- **Repository tab** — an open repository in the Git window with its view, selection and
  view options.
- **Reference** — local branch (with upstream and ahead/behind), remote branch, tag
  (lightweight / annotated), HEAD, stash entry.
- **Commit** — identifier, parents, author, committer, dates, message, references pointing at it.
- **Graph row** — one commit's place in the history view: its lane, the lines passing through
  and joining, their colours.
- **Working-tree change** — a file with its staged and unstaged state, status kind, LFS flag,
  size, conflict kind.
- **Hunk / line selection** — the part of a file's change the user stages, unstages or discards.
- **Operation** — a user-started Git action with its safety class, preview, progress, output
  and result.
- **Journal entry / safety snapshot** — the record of an operation's before/after state and the
  preserved content that makes Undo and Restore possible.
- **Remote** — name, URLs (never with a password), its branches.
- **LFS object / lock** — a large file stored outside the repository history, downloaded or
  not; a lock held by a user.
- **Command log entry** — one Git command run by the window: time, command line, result, output
  (secrets removed).
- **Recent repository entry** — path, last use, view state, trust decision, message draft and
  history.
- **Plug-in settings** — the options of the Git Client.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: From a panel inside this repository, the shortcut opens the Git window with
  history rows visible within 1 s; the first rows appear within 0.3 s after the window is
  shown.
- **SC-002**: In a repository of 1.3 million commits that has a commit-graph file, the first
  rows appear within 0.5 s and scrolling stays fluid while the rest loads; without a
  commit-graph file, a progress indication appears within 0.2 s and the window never stops
  responding.
- **SC-003**: Scrolling the history paints a full page (≈60 rows with graph and badges) within
  16 ms; 50,000 loaded commits occupy no more than about 10 MB.
- **SC-004**: The daily loop — review changes, stage two files, one hunk and three lines (in the
  diff window opened on request), write a message, commit, push — is completed without a
  terminal,
  in under 1 minute for a practised user.
- **SC-005**: Across the destructive-operation test suite, 100 % of losses are either restorable
  (byte-identical) from the journal, a snapshot or the Recycle Bin, or were confirmed by the user
  in a dialog that said they are permanent.
- **SC-006**: Partial staging produces byte-identical results to Git's own interactive staging
  on 100 % of the fixture files (CRLF, code page 1250, missing final newline, Unicode names).
- **SC-007**: The graph has no broken or left-open line on the golden examples and on randomized
  histories of 100,000 commits, in both orderings and with any load chunk size.
- **SC-008**: During a session of browsing panels without opening the Git window, zero Git
  processes are started.
- **SC-009**: In a session without remote operations and with background fetch off, zero
  network connections are made by the program or by Git on its behalf.
- **SC-010**: Changes made outside the window appear in it within 2 s while it is active.
- **SC-011**: Cancelling a network transfer, a hook or a search stops Git and all programs it
  started within 1 s (a history load within 0.1 s); local write phases are not cancellable and
  Git is never killed in the middle of a write (S11).
- **SC-012**: In the Dark theme a pixel probe finds no light chrome in any region of the window
  and its dialogs; 100 % of the colour pairs meet the contrast thresholds of FR-131.
- **SC-013**: All Git Client texts exist in the 8 enabled languages and the full build passes.
- **SC-014**: The maintainer can carry out a week of normal work on this repository (commit,
  branch, merge, pull, push, resolve a conflict, LFS in a test repository) in the Git window
  without needing SourceTree or a terminal for any operation in increments I1–I4.
- **SC-015**: In a repository with 5,000 changed files of 10 MB or more, opening History and File
  Status and moving the selection through every file starts zero diff computations; a diff is
  computed only after *Show Diff*, for that one file. *(Q041)*

## Assumptions

- Git for Windows (2.41 or newer) is installed by the user and reachable as `git`; the
  maintainer's machine has Git 2.51.1 and Git LFS 3.7.1. The installer does not install Git.
- Credentials are handled by the user's existing Git setup (credential helper — on this machine
  the Windows credential store, or Git Credential Manager —, SSH agent); the plug-in adds no
  credential storage.
- The window is native Windows UI (not web-rendered), so no web-view rules apply.
- Tandem Commander does not yet offer plug-ins four services this feature needs: opening a
  file with the user's chosen viewer / editor, opening the Command Shell in a folder, asking
  File Comparator to compare two files, and reporting the active icon style. Decided (Q003):
  one append-only plug-in interface addition (version 111) in this feature, with its contract
  in `contracts/`.
- Git's messages are shown in English (Git is run with English output for reliable parsing).
- Measurements were taken on this repository (≈3,050 commits, ≈600 refs, ≈13,000 files) on the
  maintainer's machine; performance targets for other repositories are extrapolated from
  published figures.
- SourceTree 3.4.32 (installed on the maintainer's machine) is the reference for layout,
  labels and behaviour; deviations are deliberate improvements listed in the research
  (non-blocking progress, persistent banners, Recycle Bin for discards, journal and Undo,
  no Gravatar, LFS locks, local avatars).
- Out of scope for feature 449: any visual change in the file panels (Git status badges,
  a Git submenu in the panel context menu), Mercurial, Git-flow, hosting-service integration
  (accounts, pull requests, remote repository browser — Q004), custom actions, a built-in three-way
  merge editor, bisect, subtrees.

## Dependencies

- Tandem Commander's plug-in interface (version 110 in the tree; 111 added by this feature
  per Q003), its theme services for
  plug-ins, its icon set (Fluent 2 and dark variants), its configuration storage (also the
  portable edition), its translation pipeline and its build configuration.
- File Comparator plug-in (two-way comparison), the internal viewer, the Command Shell.
- External programs governed by others: Git, Git LFS, credential helpers, SSH, GPG.
- `PRIVACY.md` (public claim) — updated in the change that enables the plug-in.
