# Feature 449 — Git Client plug-in: brief for the research agents

This file is the shared brief for the independent research agents of the
*specify* phase of feature 449. Each agent writes ONE research document in
this folder (`specs/449-git-client-plugin/research/`), named in its own task.

## The maintainer's request (translated from Czech, complete)

> The goal of the new extension is a new plug-in: **Git Client**. The plug-in
> will be a graphical Git client. There will be no visual changes in the file
> panels for now; we will work on a **separate window** in which the main Git
> client works. Analyse in detail how the **SourceTree** Git client works —
> see the screenshots in `./temp/git_client` — the goal is for the new
> plug-in to have the same UI layout, or at least as close as possible to
> this great Git client. Various settings should be solved too — e.g. which
> git to use — *I would prefer that Git must be installed in the system and
> available as the command `git`*. **Git LFS must be supported.** Propose a
> suitable **keyboard shortcut** that opens the Git window, and settle **in
> which directory the Git window can be opened** — the root of the Git
> repository suggests itself, which makes sense so that the given project
> opens. The rest is left to detailed analysis and design. Several
> independent agents each prepare material for planning and the design of
> the whole working of this new Git UI client as a plug-in for Tandem
> Commander. Everything must be functional and thought through in detail —
> this is a **major extension**. All questions and unclear points will be
> resolved in a MANDATORY *clarify* phase — not limited to 5 questions;
> prepare as many as needed (40 or more is fine). From the start, plan a
> polished design that fits the current Tandem Commander design (**Fluent 2
> icons**) and works perfectly in the **dark style** too. Take care, analyse
> and prepare in great detail.

## Screenshots (read them with the Read tool — they are images)

- `temp/git_client/git_client.png` — SourceTree for Windows, History view of
  this very repository. The maintainer annotated the regions in red:
  *control panel* (toolbar: Commit, Pull, Push, Fetch | Branch, Merge |
  Stash, Discard, Tag … Git-flow, Remote, Terminal, Explorer, Settings),
  left sidebar (WORKSPACE: File Status / History / Search; search box;
  BRANCHES, TAGS, REMOTES, STASHES), *Branches commits view* (filter bar:
  All Branches ▾, ☑ Show Remote Branches, Date Order ▾; Author Name search,
  Jump to:; columns Graph | Description (with ref badges) | Date | Author |
  Commit), bottom-left *Changed files window* (Sorted by file status ▾,
  list/tree mode ▾, "(6 files)", search; file header with gear ▾ and •••
  menus), bottom-right *Commit message window* (Commit SHA, Parents link,
  Author, Date, Committer, message, avatar). Repository tabs at the top
  (`tandemcommander ×  +  ▾`), menu bar File/Edit/View/Repository/Actions/
  Tools/Help.
- `temp/git_client/git_client_file_changes.png` — the File Status view's
  staging area: *Staged files (1 files)* [Unstage All] [Unstage Selected],
  per-row "−"; *Unstaged files (1 files)* [Stage All] [Stage Selected],
  per-row "+"; status glyphs (green + added, purple ? untracked).

## The project (read `CLAUDE.md` in the repository root; it is binding)

Tandem Commander — two-panel file manager for Windows derived from Open
Salamander; pure WinAPI C++20, MSVC, no MFC/Qt; plug-ins are `.spl` DLLs +
`.slg` language modules; plug-in interface version 110 in the tree.
Key rule sources: `CLAUDE.md` *Standing rules*, `architecture/06-plugin-architecture.md`
(plug-in API), `architecture/09-plugin-catalog.md`, `architecture/12-project-reference.md`,
`.specify/memory/constitution.md` (v4.0.0), `specs/FEATURE-HISTORY.md`
(search `^- NNN-`; index by area at the top — read the entries of the areas
you touch). `PRIVACY.md` is a public claim. Paths/names are UTF-8 (WTF-8).
The maintainer works on this machine: **git 2.51.1.windows.1** and
**git-lfs 3.7.1** are installed (`C:\Program Files\Git\cmd\git.exe`).

## Rules for every research agent

1. **Read-only.** Do not modify, create or delete any file except your own
   research document in this folder. No builds, no `git` commands that write
   (no checkout, commit, fetch, pull, gc, config writes, lfs install…), no
   network git commands. Read-only git commands (`git log`, `git status`,
   `git rev-list --count`, `git for-each-ref`, timings with `time`) on this
   repository are allowed and encouraged for measurement.
2. You may use web search / web fetch for public documentation (SourceTree,
   Git, Git LFS, Fluent 2, Win32). Never send anything about the user or the
   project to an outside service; search with generic terms only.
3. Write in **English**. Be concrete and detailed — this material feeds the
   specification, the clarify phase and the plan of a major feature.
4. Your document MUST have these sections:
   - `## Scope of this research` (one paragraph)
   - `## Findings` — what you found, with sources (file:line for the repo,
     URLs for the web) and measurements.
   - `## Recommendations` — what the plug-in should do, with the reasoning.
     Mark each recommendation **MVP** / **Phase 2** / **Later**.
   - `## Candidate requirements` — testable, user-visible statements
     ("The Git window MUST …"), numbered with your prefix (e.g. `UX-R01`).
   - `## Risks and traps` — what can go wrong, incl. the project's own
     standing rules that apply.
   - `## Open questions for the clarify phase` — as MANY as genuinely
     needed (no upper limit), each numbered with your prefix (e.g. `UX-Q01`)
     and in this format:

     ```
     ### UX-Q01 — <short topic>
     **Question**: <one precise question for the maintainer>
     **Why it matters**: <impact on scope / safety / UX>
     | Option | Answer | Implications |
     |--------|--------|--------------|
     | A (recommended) | … | … |
     | B | … | … |
     | C | … | … |
     ```
     Ask only real decisions (scope, behaviour, safety, look); where a sane
     default exists say so and still list it if the maintainer may want a
     say. Do not ask what the code or documentation already answers.
5. Your final message (the report back) must be SHORT: the path of your
   document, a summary of at most 250 words, the number of candidate
   requirements and of open questions. The document carries the detail.
