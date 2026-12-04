# Contract: the Git window's anatomy, look and keys (feature 449)

Binding for the window code and the visual review. Base: `research/04-visual-design-fluent-dark.md`
**Rec2** (token table), **Rec3** (content background), **Rec4** (layout and sizes in DIP), **F6**
(lane, chip, diff, tile and banner colours with computed contrast), Rec5–Rec17; and
`research/01-sourcetree-ux-anatomy.md` R1–R14. This file lists the **deltas** that the clarify
answers made, and the parts the code must follow exactly.

## Deltas from research 04 Rec4 (clarify answers win)

1. **No diff pane anywhere** (Q041). History: lower area = changed files (left, 40 %) and
   commit details (right, 60 %, full height, no diff below). File Status: the main area holds
   *Staged files* above *Unstaged files* across the full width, the commit box below; no right
   pane. A diff opens only in the **diff window** (below).
2. **Toolbar** (Q020, Q021, Q023): `Commit, Pull, Push, Fetch | Branch, Merge | Stash, Discard,
   Tag` left, `Refresh, Terminal, Show in Panel, Settings` right; no Git-flow, no Remote. Large
   style (24 px icon, label below, 56 DIP high). Each button can be hidden from the toolbar's
   context menu; order fixed.
3. **Status bar**: branch with ↑/↓, number of loaded commits, Git version, LFS version, the
   running operation or "idle" (Rec4).
4. **Sidebar**: WORKSPACE (File Status *n*, History), filter box, BRANCHES, TAGS, REMOTES,
   STASHES; no Search, no SUBMODULES section in 449 (Q018, Q065).
5. **Badges** (Q033, Q034): current branch filled blue, local branch blue outline, remote grey
   (with cloud), tag yellow, stash purple, detached HEAD red; local + remote at the same commit
   = one badge with a cloud glyph; `+N` overflow; remote `HEAD` hidden.
6. **Selection** (Q084, Q085): `sel.focus` / `sel.nofocus` tokens; on a selected history row
   the fill starts after the Graph column, the graph cell gets the `sel.nofocus.bg` tint.
7. **Commit box**: a ruler strip (6 DIP high) above the message edit marks columns 50 and 72
   of the summary line in the edit's font (constitution VI: the edit is not subclassed); the
   summary counter shows `n / 50` and turns `text.warning` above 50, `text.error` above 72.

## Diff window (Q041, Q042)

- Separate non-modal top-level window (owned by the Git window, its own taskbar entry off),
  default 1000 × 700 DIP, remembered placement; title `<file> — <context> — Git Client`.
- Header band (28): file path, change kind (modified / added / renamed from … / mode / binary /
  LFS), *Unified | Side by side* toggle, ⚙ menu (Lines of context 1/3/6/12/25/50/100,
  Ignore whitespace, Show whitespace, Tab width, *Show as…* code page), *Open in File
  Comparator*, *Refresh*.
- Body: hunks with a header row (`@@ … @@` text, right-aligned buttons *Stage hunk* /
  *Unstage hunk* / *Discard hunk* for working-tree contexts); lines with two number gutters (36
  DIP each), a marker column (`+` / `−`), tinted backgrounds (F6 diff table), word highlights;
  side-by-side = old | new with the same features. Line selection by click / Shift+click /
  drag in the marker or number gutters; selected lines show `sel.nofocus` / `sel.focus` tint
  and the band shows *Stage lines (n)* / *Unstage lines (n)* / *Discard lines (n)*.
- Keys: Esc close, F5 refresh, Ctrl+C copy selected text, Ctrl+A select all text, Alt+Down /
  Alt+Up next / previous hunk, Space stage the selected lines (working-tree contexts).

## Window keys (Q026, research 01 R4) — window-local accelerators

| Key | Command | Increment |
|---|---|---|
| F5 | Refresh | I1 |
| Ctrl+1 / Ctrl+2 | File Status / History (Ctrl+3 Search is P2, not bound) | I1 / I2 |
| Ctrl+Shift+C | Commit (focus the commit box) | I2 |
| Ctrl+Enter | Commit (in the commit box) | I2 |
| Ctrl+Shift+Enter | Stage all and commit (Q039) | I2 |
| Ctrl+Shift+L / P / F | Pull / Push / Fetch | I3 |
| Ctrl+Shift+B / M / T / S | Branch / Merge / Tag / Stash | I4 |
| Ctrl+Shift+R | Discard selected | I2 |
| Ctrl+Shift+U | Checkout | I4 |
| Ctrl+Shift+, | Repository settings | I4 |
| Ctrl+Shift+Plus / Minus | Stage / unstage selected | I2 |
| Ctrl+D | Show Diff of the selected file (Q041) | I1 |
| F3 / F4 | View / Edit the selected file (interface 111) | I1 |
| Ctrl+Del | Remove (git rm) | I2 |
| Shift+Alt+T | Terminal | I1 |
| Ctrl+Shift+O | Open repository… | I1 |
| Ctrl+T / Ctrl+W / Ctrl+Tab / Ctrl+Shift+Tab | New tab / close tab / next / previous tab | I1 |
| Alt+Down / Alt+Up | First parent / child of the selected commit (Q026) | I1 |
| Alt+Left / Alt+Right | Back / forward in the selection history | I1 |
| Ctrl+J | Focus *Jump to* | I1 |
| Ctrl+C | Copy SHA (History list) / copy path (file lists) | I1 |
| Ctrl+Z | Undo last operation (journal, Q055) | I2 |
| F6 / Shift+F6 | Next / previous pane | I1 |
| Esc | Close the progress / error panel, leave a filter box | I1 |

## Menus (Q025 — only implemented items; each increment adds its own)

- **File**: New Tab, Open Repository…, Recent Repositories ▸, Clone… (I3), Initialize
  Repository…, Close Tab, Close Window.
- **Edit**: Undo last operation (I2), Copy, Select All, Find (= focus *Jump to*), Options…
- **View**: File Status, History, Refresh, Show Remote Branches, Date Order / Ancestor Order,
  First Parent Only, Show Tags, Sidebar, Toolbar Labels, Command Log.
- **Repository**: Refresh remote status (I3), Fetch / Pull / Push (I3), Branch…, Merge…,
  Rebase…, Tag…, Stash…, Reset… (I4), Git LFS ▸ (I3), Optimize history loading, Repository
  Settings… (I4), Show in Panel, Open in Explorer, Terminal.
- **Actions**: Commit, Stage all and commit, Stage / Unstage / Discard selected, Show Diff,
  View, Edit, Continue / Abort / Skip operation (I4), Resolve conflicts ▸ (I4).
- **Tools**: Options…, Command Log, Detect Git again.
- **Help**: Git Client Help, Git documentation (link), Git LFS documentation (link), About Git
  Client.

## Collapse steps (Q027, Rec4)

Widths in DIP at which the next step applies: < 1000 toolbar labels hidden; < 920 right toolbar
group folded into the *More* button (Fluent "More horizontal" `…`, V2-19); < 880 History columns hide Author, then Date (< 820), then Commit (< 780);
< 860 sidebar hidden (View ▸ Sidebar shows it as an overlay); < 760 lower area stacked
vertically. Minimum window 720 × 480. Probes capture 1280, 1000, 860 and 720.

## Glossary proposal (Q089, Q090 — confirmation owed to the maintainer)

Command names stay English in all languages: **Commit, Push, Pull, Fetch, Merge, Rebase,
Stash, Cherry-pick, Tag, Checkout, Reset, Revert, Clone, Git LFS, HEAD, SHA**. Descriptive nouns
are translated where established:

| English | cs | sk | de | fr | es | nl | hu | ro |
|---|---|---|---|---|---|---|---|---|
| branch | větev | vetva | Branch | branche | rama | branch | ág | ramură |
| remote | vzdálený repozitář | vzdialený repozitár | Remote | dépôt distant | remoto | remote | távoli tároló | depozit la distanță |
| repository | repozitář | repozitár | Repository | dépôt | repositorio | repository | tároló | depozit |
| working tree | pracovní strom | pracovný strom | Arbeitsverzeichnis | arbre de travail | árbol de trabajo | werkmap | munkakönyvtár | arbore de lucru |
| staged / unstaged | připravené / nepřipravené | pripravené / nepripravené | vorgemerkt / nicht vorgemerkt | indexé / non indexé | preparado / no preparado | gestaged / niet gestaged | előkészített / nem előkészített | pregătit / nepregătit |
| history | historie | história | Verlauf | historique | historial | geschiedenis | előzmények | istoric |

(The table is pinned by the closing change's translation step; the maintainer's confirmation
is a release-checklist line.)
