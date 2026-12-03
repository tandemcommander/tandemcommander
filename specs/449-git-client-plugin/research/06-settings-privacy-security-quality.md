# 449 research 06 — Settings, privacy, security, translations, help, testing and quality

Prefix: `SET`. Author: research agent 6 of feature 449 (read-only research,
2026-12-03). Sources are cited as `file:line` (repository) or URL (web).

## Scope of this research

Everything about the Git Client plug-in that is not the window layout, the
git engine internals or the workflows themselves: the **settings model**
(global plug-in settings, per-repository settings, git's own configuration and
whether the plug-in ever writes it; a full inventory with defaults; storage,
versioning, export/import, the portable edition), **privacy** (what
`PRIVACY.md` must say once a Git client ships, network behaviour, avatars,
footprint), **security** (running git in untrusted repositories, when git may
run at all, executable resolution, credentials, redaction of the command log,
crash safety, elevated Tandem Commander), **translations** (string count,
DeepL budget, Git terminology per language, register pins, git's own output
language), **help and documentation**, the **testing strategy** (saltests
pure rules, fixture repositories, hidden-desktop probes, dark-theme pixel
checks, performance, reviews), the **constitution check**, and how a feature
of this size should be **delivered in increments** under this project's
process. It ends with candidate requirements and the open questions for the
clarify phase.

## Findings

### F1. The machine and the repository (measured, read-only)

| Measurement | Value | Command |
|---|---|---|
| git | `git version 2.51.1.windows.1` | `git --version` |
| git-lfs | `git-lfs/3.7.1 (GitHub; windows amd64; go 1.25.1)` | `git lfs version` |
| Commits (all refs) | 3,053 | `git rev-list --count --all` |
| Refs | 607 | `git for-each-ref \| wc -l` |
| Tracked files | 13,065 | `git ls-files \| wc -l` |
| Pack size | 136 MiB | `git count-objects -vH` |
| LFS files in this repo | 0 | `git lfs ls-files` |
| `git status --porcelain=v2 -z --branch` | 0.074 s wall | `time` |
| `git log --all --date-order --format=<NUL-separated> -n 1000` | 0.099 s wall | `time` |
| `git log --all --format=%H` (all 3,053) | 0.075 s wall | `time` |

- **Configuration seen on this machine** (names only, `git config --list
  --show-scope --show-origin --name-only`): system config (`C:/Program
  Files/Git/etc/gitconfig`) sets `filter.lfs.*`, `core.autocrlf`,
  `core.fscache`, `http.sslbackend`, `init.defaultbranch`, `pull.rebase`;
  the **global** `~/.gitconfig` holds `user.name`, `user.email`,
  `credential.helper`, `filter.lfs.*`, `safe.directory` (several explicit
  WSL-share entries, not `*`), and **`difftool.sourcetree.*` /
  `mergetool.sourcetree.*`** — i.e. SourceTree *does* write the user's global
  git config (its "Allow Sourcetree to modify your global Git config files"
  option). The repository's local config has `extensions.worktreeconfig`
  and `lfs.repositoryformatversion`.
- `credential.helper` resolves to **`wincred`** here, not Git Credential
  Manager (GCM), although GCM is installed
  (`mingw64/bin/git-credential-manager.exe`). A Git client must work with
  any helper; with `wincred` and no stored credential, git has to *prompt*
  — and without a console that prompt needs an askpass program (see F6).
- Git for Windows ships `mingw64/bin/git-askpass.exe` (a GUI password
  prompt) and `libexec/git-core/git-gui--askpass`.
- **No message catalogs are installed** (`mingw64/share/locale` does not
  exist), so git's messages are English on this machine although
  `LANG=cs_CZ.UTF-8` is set in Git Bash. Upstream git has translations for
  de, es, fr (and others) but **none for cs, sk, nl, hu, ro**
  (https://api.github.com/repos/git/git/contents/po — 22 `.po` files).
  Other git builds (Scoop/MSYS2) may carry catalogs, so English output cannot
  be assumed without forcing it.
- The machine's git-lfs binary contains the built-in standalone transfer
  agent `lfs-standalone-file` (`grep -a lfs-standalone-file git-lfs.exe` → 5
  hits); `git lfs help config` documents `lfs.standalonetransferagent`
  (line 155). This is what makes **LFS fixtures without a network**
  possible: a bare repository reached by a `file://` URL serves LFS objects
  through that agent (to be confirmed by the fixture script in the plan).

### F2. How a plug-in stores settings today

- A plug-in that declares `FUNCTION_LOADSAVECONFIGURATION` gets
  `LoadConfiguration(parent, regKey, registry)` / `SaveConfiguration(...)`
  with a key under `<config root>\Plugins Configuration\<plugin>`
  (`src/mainwnd2.cpp:658`, `:1913`). Pattern to copy:
  `src/plugins/codeview/config.cpp:146-241` — a `Config Version` DWORD,
  every value read through `registry->GetValue`, **every value clamped**
  after reading ("Corruption tolerance", `:185-208`), a stored
  `WINDOWPLACEMENT` validated by its length (`:201-204`), a one-time
  migration of an untouched old default (`:179-183`).
- Plug-in settings are saved **only when the core saves its
  configuration** (on exit with *Save configuration on exit*, on by default,
  or on an explicit save; `PRIVACY.md:38-40`). Settings changed in a
  plug-in window are lost if the program crashes before that.
- The core's registry facade is UTF-8 (WTF-8) for `REG_SZ` (feature 004 /
  066 contracts), so repository paths in a recent list are stored without
  loss — but only through `LoadStrU8`-style UTF-8 handling everywhere.
- **Portable edition** (feature 428, `specs/FEATURE-HISTORY.md:7177`;
  `architecture/06-plugin-architecture.md:306-319`): the core maps a private
  hive in place of `HKEY_CURRENT_USER`, so `Load/SaveConfiguration` work
  unchanged; a plug-in must never open `HKEY_CURRENT_USER` itself, must put
  any file into `GetUserDataFolderW(SALUSERDATA_LOCAL)`
  (`spl_gen.h:3597`), must scope shared kernel objects with
  `GetInstanceScopeSuffix()` (`:3604`), and can ask `IsPortableEdition()`
  (`:3591`). `tools/check_portable_regsites.py` enforces the registry part
  for the tree.
- **Export / Import Configuration** writes the whole configuration key, so
  the plug-in's subtree (and any repository paths and URLs in it) lands in
  the exported `.reg` (`PRIVACY.md:65-67`). The settings import from
  Altap / Open Salamander (245, interface 108) is irrelevant — no
  predecessor has a Git plug-in — so the plug-in registers no import handler.
- **History hooks** the plug-in must honour: `ClearHistory(HWND)`
  (`spl_base.h:715-722`: everything that "arises automatically from values
  the user entered" must be gone from the registry after the next save, and
  from open windows' combo boxes) and `SALCFG_SAVEHISTORY`
  (`spl_gen.h:437`: "may history related data be stored to configuration?").
  A recent-repositories list, clone-URL history and recent commit messages
  are history by that definition; user-made lists (bookmarks) are not.
- `PLUGINEVENT_CONFIGURATIONCHANGED`, `PLUGINEVENT_COLORSCHANGED`
  (`spl_base.h:481-500`) tell a plug-in window to follow the app's theme
  and settings live; `AcceptChangeOnPathNotification` (`spl_base.h:728`)
  delivers the core's change notifications for a path (useful for
  auto-refresh).

### F3. What `PRIVACY.md` says today and what a Git client touches

- Summary (`PRIVACY.md:5-17`): no telemetry; "With one exception it uses the
  network only as a result of something you do"; the exception is the
  update check. Network section (`:263-267`, `:355-400`): every other use is
  started by the user and is **listed per kind** (FTP, SFTP, Markdown
  images, network drives, links, e-mail). *Components governed by others*
  (`:402-425`) lists Windows, shell extensions, WebView2, external
  archivers. *Portable edition* (`:435-494`) claims "Nothing in the
  registry" and "Files go into `settings` too". *Installing and
  uninstalling* (`:496-518`) lists what uninstall leaves.
- The update rule (`CLAUDE.md` *Public claims*;
  `architecture/12-project-reference.md:214-224`): `PRIVACY.md` changes **in
  the same change** as new or changed network communication (also a new URL
  the program opens), **a plug-in enabled in the default build**, a change
  to what is stored or where, or to the installer footprint. Claims must cite
  *reachable* code (083, `FEATURE-HISTORY.md:528-552`: the first draft's
  false claims were about unreachable code).
- 083's evidence method: `dumpbin /imports` of every shipped module — only
  ftp, sftp, mdview and the exe import network-capable APIs
  (`FEATURE-HISTORY.md:532-537`). A Git plug-in that only starts `git.exe`
  imports no network API itself; the network traffic is git's.
- What a Git client adds to the privacy picture: (1) git, git-lfs, ssh and
  credential helpers contact the repository's remotes when the user starts
  Fetch / Pull / Push / Clone, LFS transfers, `ls-remote`, lock queries;
  (2) an automatic background fetch would be a **second activity "on its
  own"** — the Summary's "With one exception" sentence would no longer be
  true unless it is off by default or worded as a user's opt-in; (3)
  avatars: SourceTree (screenshot `git_client.png`, Commit message window,
  photo at top right) loads **Gravatar** images, which sends a hash of each
  author's e-mail address to a third party; (4) links: commit-text links
  (issue numbers → tracker URLs) and "open remote in browser" are new URLs
  the program opens; (5) stored data: recent repository paths, clone URLs
  (risk of embedded passwords), commit-message history, per-repository view
  state, possibly commit drafts; (6) git's own footprint outside the
  program's folder (`~/.gitconfig`, `.git/` of each repository, Windows
  Credential Manager entries written by GCM / wincred).

### F4. Security: what repository-local configuration can execute

From the git 2.51.1 manual installed with Git for Windows
(`mingw64/share/doc/git-doc/git-config.html`, `githooks.html`):

- `safe.directory`: "By default, Git will refuse to even parse a Git config
  of a repository owned by someone else, let alone run its hooks"; the key
  "is only respected in protected configuration" (system, global, command
  line) so a repository cannot whitelist itself; `*` opts out completely.
- `core.fsmonitor`: a boolean for the built-in daemon, "Otherwise, this
  variable contains the pathname of the "fsmonitor" hook command" — run by
  ordinary commands such as `git status`. A repository's own `.git/config`
  can therefore make **`git status` run an arbitrary program**.
- Other repository-config keys that run programs during commands a GUI
  issues routinely: `filter.<driver>.clean/smudge/process` (with
  `.gitattributes` — `status` may run the clean filter for racily-clean
  files; checkout runs smudge), `diff.external` and `diff.<driver>.textconv`
  (honoured by porcelain `git diff`, `git log -p`, `git show` unless
  `--no-ext-diff` / `--no-textconv`), `core.sshCommand` / `GIT_SSH*`,
  `core.hooksPath` and hooks (commit, merge, checkout, push, rebase),
  `core.editor`/`sequence.editor` (rebase -i), `credential.helper`
  (`!command` form), `uploadpack`/`receivepack` for local clones,
  `core.pager`, `gpg.program` (with `log.showSignature` / `commit.gpgSign`).
- **The ownership check does not protect a user who downloads a repository**
  (a ZIP of a project including `.git`, a repository on a USB stick
  formatted NTFS and copied by the user): the files are owned by the user,
  so git trusts the config. The threat is "opening a repository in the Git
  window = running git there, with that repository's configuration".
- `protocol.allow`: http/https/git/ssh are "always", `ext` is "never",
  everything else (including `file`) is "user" (allowed when not from a
  submodule recursion) — relevant for clone of submodules.
- `transfer.credentialsInUrl` (`warn`/`die`): git can refuse
  `remote.<name>.url` values with an embedded password, but "it won't detect
  credentials in `remote.<name>.pushurl`".

### F5. Security: how `git` would be found — a binary-planting trap

- The maintainer wants git "installed in the system and available as the
  command `git`" (`BRIEF.md:16-17`). Starting `CreateProcessW(NULL, L"git
  ...")` searches **the application's directory, then the parent process's
  current directory**, then system folders, then `PATH`.
- Tandem Commander changes its process current directory to panel paths in
  many places: `src/fileswn3.cpp:139`, `src/fileswn6.cpp:589,897,900,1502,
  1505,1573`, `src/fileswn7.cpp:1419,2058`, `src/fileswn8.cpp:129,854`,
  `src/fileswna.cpp:729`, `src/salamdr3.cpp:1188,1253,4076`,
  `src/shellsup.cpp:2471-2475`; it resets to System32 elsewhere
  (`SetCurrentDirectoryToSystem`, `src/salamdr3.cpp:1005`). So at the
  moment the plug-in starts git, the current directory may be **a folder the
  user is browsing** — a `git.exe` planted in a downloaded folder would run
  instead of the real git. `SearchPathW(NULL, ...)` (used by the archiver
  check, `src/pack3.cpp:654`) has the same current-directory order.
- Cure (pure rule, testable): resolve git **once** by walking the `PATH`
  entries in order, accepting only absolute, existing directories, never
  `.`/relative entries, never the current directory or the program's
  folder; require `git.exe` (not `git.cmd`/`.bat`: `CreateProcess` cannot
  run a batch file directly and a batch file would reopen argument-quoting
  problems); then always start that full path as `lpApplicationName` with
  `lpCurrentDirectory` = the repository root. Show the resolved path and
  version in the settings (the maintainer's request).
- Paths given to git must be protected from **pathspec magic** and option
  injection: a file literally named `*` or `:(top)x` would widen
  `git add -- <name>` to other files; a file named `-f` without `--` is an
  option. Remedies: `GIT_LITERAL_PATHSPECS=1` (or `--literal-pathspecs`),
  always `--` before paths, and pass many paths through stdin with
  `--pathspec-from-file=- --pathspec-file-nul` (the Windows command line is
  limited to 32,767 characters; staging 5,000 files would not fit).

### F6. Credentials, prompts and secrets in output

- GCM documents `GCM_MODAL_PARENTHWND` ("Specify the parent window handle
  (HWND) for modal dialogs on Windows"), `GCM_INTERACTIVE` (`false`/`0`
  disables interaction), `GCM_GUI_PROMPT`, `GCM_TRACE` (a file path appends
  logs)
  (https://raw.githubusercontent.com/git-ecosystem/git-credential-manager/main/docs/environment.md).
  Setting `GCM_MODAL_PARENTHWND` to the Git window makes GCM's sign-in
  dialogs modal to it instead of appearing anywhere.
- Without a console git cannot prompt on a terminal; `GIT_TERMINAL_PROMPT=0`
  makes it fail fast instead of hanging; `GIT_ASKPASS` / `core.askPass` /
  `SSH_ASKPASS` name a program that asks. Git for Windows' own
  `git-askpass.exe` exists next to git (F1) — pointing `GIT_ASKPASS` and
  `SSH_ASKPASS` (+ `SSH_ASKPASS_REQUIRE=force` for OpenSSH ≥ 8.4) at it keeps
  passwords **out of Tandem Commander's process** (no crash-report exposure,
  compare `PRIVACY.md:578-579`, the ZIP password in a crash report).
- `src/common/salurlpwd.*` (085) strips `user:password@` from history copies
  (`SalStripUrlPasswords`, `SalStripCommandLinePasswords`,
  `SalStripAddressPassword`; `salurlpwd.h:37-62`). **It keeps the user
  part.** Git hosting tokens are commonly written in the user position
  (`https://<token>@github.com/...`) or as `x-access-token:<token>` /
  `oauth2:<token>`; a user-only form would survive that rule. A command
  log needs a stricter rule: **drop the whole userinfo** of every URL it
  shows (`https://***@host/...`).
- Git output can contain URLs with credentials (`git remote -v`, error
  messages quoting the remote, `fatal: unable to access 'https://u:p@...'`),
  and the user's environment may carry `GIT_TRACE*`/`GIT_CURL_VERBOSE`
  (verbose transfer logs on stderr). The command log must redact both the
  command line and the output, and the plug-in should remove `GIT_TRACE*`,
  `GIT_CURL_VERBOSE`, `GCM_TRACE` from the child environment.
- Precedent for logs: FTP/SFTP connection logs are "kept in memory only and
  disappear when the program closes, unless you save or copy a log
  yourself" (`PRIVACY.md:141-143`).

### F7. Crash safety and long operations

- Feature 084 starts external archivers in a **kill-on-close job object**
  behind a wait window with Cancel (`FEATURE-HISTORY.md:561-566`,
  `src/pack3.cpp:1648`). The same pattern prevents orphaned git processes
  when Tandem Commander crashes — but killing git mid-write can leave
  `.git/index.lock` (and `HEAD.lock`, `refs/...lock`, a half-done rebase /
  merge state). After that, every later git command fails with "Unable to
  create '.../index.lock': File exists".
- Rule "A *safe to delete?* check fails closed" (098) applies to offering to
  remove a lock file: only when the plug-in can prove the lock is its own
  (created after the operation started, no process of its job still alive)
  — otherwise tell the user and require explicit confirmation.
- Closing for an installer's update (080/088/118, `architecture/06:336-363`):
  a window whose work could be lost is not declared
  `SetWindowClosesUnattended`; a running git write operation, a typed but
  uncommitted commit message, or a merge-conflict session are "work".
  `salloopclose.h` (143): a plug-in window is never destroyed inside its own
  menu / box. Rule 421: "is the program idle?" decisions belong to the idle
  part of the main loop (affects any background-fetch scheduler that wants to
  avoid busy periods).
- `GIT_OPTIONAL_LOCKS=0` (or `git --no-optional-locks`) lets background
  `status` refreshes avoid taking `index.lock`, so the window's auto-refresh
  never collides with git commands the user runs in a terminal.

### F8. Elevated Tandem Commander

- The core knows `RunningAsAdmin` (`src/salamdr1.cpp:182`, `:4184`) and puts
  "(Administrator)" into the main window title (`src/mainwnd1.cpp:2013`);
  there is no plug-in API for it (a plug-in can read its token elevation).
- An elevated Tandem Commander starts an elevated git: hooks, filters and
  `core.fsmonitor` programs of the repository run elevated; files git
  creates may get another owner (depends on the Windows policy *Default
  owner for objects created by members of the Administrators group*), after
  which a non-elevated git may report "detected dubious ownership" — to be
  measured, not assumed. Credentials stored by GCM / wincred are per user
  and still found when elevated (same user profile).

### F9. Translations

- 8 enabled languages besides English: cs, de, fr, nl, hu, ro, sk, es;
  ru, uk, zh-CN off (`translations/languages.cfg`, `enabled` lines).
- The run's own job (`.claude/skills/tandem-backlog-implement/stop-rules.md`
  §2.13, lines ~176-310): build, export the template, mark changed English
  as `english_fallback`, dry run (gap count must match), real merge with
  `--formality prefer_more --budget <2x estimate>`, **read back every new
  text in all languages**, pin in `translations/ui-overrides.json` anything
  informal (de/fr/nl/es), anything naming a thing otherwise than the module's
  existing texts, changed placeholders, duplicate accelerators; `slt
  --verify`; `build.cmd full`. Layout drift is committed with the feature.
- A new module needs a one-line domain description in
  `tools/translate/uicontext.py:57-80` (`_DOMAINS`, e.g. `"sftp": "an
  SFTP/SSH file-transfer client …"`); DeepL then gets per-section context
  built from the `.rh` symbols. There is **no glossary support** in
  `tools/translate/deepl.py` (only formality + context), so consistent Git
  terms must come from pins (`#<English text>` keys apply to every row with
  that text in the module) or from a new glossary feature of the tool.
- Size reference: `translations/czech/ftp.slt` 2,028 lines, `sftp.slt` 257,
  `codeview.slt` 135, `mdview.slt` 94. A SourceTree-like client is closer
  to FTP than to SFTP.
- Git terminology in upstream git translations:
  - **de** (git `po/de.po`): Commit, Branch, Merge/mergen, Rebase, Stash/
    stashen, Pull/Pullen, Cherry-Picken, HEAD, Upstream-Branch, Remote-
    Repository kept as loanwords; push → *versenden*, fetch → *abrufen*,
    working tree → *Arbeitsverzeichnis*, staging area → *Staging-Area*.
  - **fr** (`po/fr.po` header table): commit → *commit* (verb *valider*),
    merge → *fusion*, rebase → *rebaser*, push → *pousser*, fetch →
    *récupérer*, stash → *remisage/remiser*, tag → *étiquette*, remote →
    *distante*, working tree → *arbre de travail*, cherry-pick → *picorer*,
    upstream → *amont*.
  - **es** (`po/es.po`): commit, stash, rebase, pull, fetch kept English
    ("hacer commit", "hacer stash"), branch → *rama*, remote → *remoto*,
    working tree → *árbol de trabajo*, staging → *área de stage* — and it
    uses the **informal** register ("tienes"), which this project's corpus
    forbids (stop-rules §2.13 step 5).
  - cs, sk, nl, hu, ro: no upstream git translation exists.
- The DeepL register trap is documented many times in `ui-overrides.json`
  (features 079, 084, 101, 245, 421, 428 notes, lines ~775-868).

### F10. Help and documentation

- **The product ships no manual**: `help/` is not in the Release tree or the
  installer; *Help > Contents* ends in a *Help Error* box; open decision item
  `backlog/items/help-contents-fails-no-manual-shipped/desc.md` (row 18 of
  *Next*, `backlog/BACKLOG.md:165`). Item
  `the-manual-has-no-page-for-the-markdown-viewer` is parked
  (`BACKLOG.md:306`).
- Sources: `help/src/hh/salamand/*.htm` (242 pages, `salamand.hhp`;
  plug-in pages `plugins_*.htm`); older plug-ins have their own HTML Help
  projects (`src/plugins/ftp/help/ftp.hhp`); the newer ones (codeview,
  mdview, sftp, portables) have none. Recent features update the manual
  source anyway ("the manual describes it", 417; first rebranded page in 071,
  `FEATURE-HISTORY.md:241-243`).
- `architecture/09-plugin-catalog.md` is a historical analysis (states 36
  plug-in directories; codeview/mdview/sftp absent); `architecture/06` has
  the plug-in inventory and the interface table (`:277-294`).
- `CHANGELOG.md` has no `## [Unreleased]` section at the moment (first
  heading `## [0.4.0] — 2026-11-26`, line 13); `backlog/RELEASE.md:58`
  says finished work adds entries under `## [Unreleased]`.
- `specs/FEATURE-HISTORY.md` gets a `- 449-…` entry at the end and the
  number in its *Index by area* (a new area row "Git Client" is the natural
  choice); `CLAUDE.md` gets at most one or two lines of *Standing rules*.

### F11. Testing infrastructure

- `saltests` (`src/saltests/saltests.cpp`, 30,397 lines; ~287,000 checks
  at 417) tests pure rules in `src/common/*.h` (e.g. `salurlpwd`,
  `salfindsort`, `saliconset`, `salupdcheck` with a captured fixture
  `src/saltests/updcheck123_fixture.inc`). It must not depend on git being
  installed: parsers are tested on captured output.
- Plug-in-local tests exist too (`src/plugins/codeview/test/` with
  `run_tests.cmd`, corpus and harness; mdview's htmlgen test count in 085).
- GUI probes: PowerShell scripts in `specs/NNN-*/probe/`, run through
  `tools/run_on_hidden_desktop.ps1` (no real keyboard/mouse; "Probes that
  post or send window messages are not affected", lines 1-30); the
  reference style is `specs/241-pack-long-nested-folder/probe/pack241_probe.ps1`
  with `specs/098-long-path-overruns/probe/fix_probe_lib.ps1` (`Backup-Reg` /
  `Restore-Reg`, `Serve`, `Row`, refusal when the program already runs).
  Rows that need a real keyboard, clipboard or a credential prompt are NOT
  DRIVEN and become lines of the *Manual checks owed before the next
  release* item (stop-rules §2 rule 9).
- A credential prompt (GCM window, `git-askpass.exe`) on the hidden desktop
  would be **invisible and wait forever**; probes must start Tandem
  Commander with `GIT_TERMINAL_PROMPT=0`, `GCM_INTERACTIVE=0`, a fixture
  `GIT_CONFIG_GLOBAL` (never the maintainer's `~/.gitconfig`),
  `GIT_CONFIG_NOSYSTEM=1` with the LFS filter in the fixture config, and only
  `file://` remotes.
- Dark theme: list headers are painted by the program and a probe must check
  painted pixels, not bits (407, `FEATURE-HISTORY.md:6573-6578`); icon
  probes compare PrintWindow crops against a negative control on the build
  of `main` (416/417, `:6802-6866`).
- Reviews: refute-first independent review rejected fixes that built and
  tested green in 075, 085, 087, 093, 098, 109, 111, 117 (`CLAUDE.md`
  *Working method*).

### F12. Constitution and process

- `.specify/memory/constitution.md` is **v4.1.0** (line 311; `CLAUDE.md`
  still says v4.0.0 — a documentation drift worth one line in the closing).
- Principles touched: I (build reproducibility, `:106-117`), II (backward
  compatibility, `:119-156`), III (incremental modernization, `:158-170`),
  IV (Windows, GPLv2-compatible deps, `:172-183`), V (plug-in architecture,
  `:185-196`), VI (UI consistency: `DIALOGEX` + `DS_SHELLFONT`, `FONT 8, "MS
  Shell Dlg"`, no `ICC_STANDARD_CLASSES`, no own manifest, no restyling
  subclass of edits, `:198-219`); Development Workflow (one concern per PR,
  `:235-243`; CHANGELOG rules `:245-289`).
- Backlog process (`backlog/BACKLOG.md:1-12`, `CLAUDE.md` *Working method*):
  agents only add to *Inbox*; the maintainer orders; one item per
  autonomous run; findings ≤ 5 fixed inside the feature, ≥ 6 to *Inbox*;
  "an item is split only in the extreme case". An item's `## Decisions`
  bind every run (429). The backlog has **no area for a Git client**
  (`BACKLOG.md:404-422`); the closest are `other-plugins` and
  `privacy-security`.

## Recommendations

### R1. Settings model — three layers, the plug-in owns only the first

1. **Plug-in settings** (Tandem Commander's configuration, registry through
   the plug-in API, portable-safe): behaviour, appearance, window state,
   recent repositories. Edited in a *Git Client Options* dialog reachable
   from the Git window (Tools > Options, toolbar Settings) **and** from the
   Plugins Manager's *Configure* (`FUNCTION_CONFIGURATION`) — the same
   dialog. **MVP**.
2. **Per-repository settings that are git's** (remotes, `user.name` /
   `user.email` for this repository, LFS tracking, `.gitignore`,
   `core.autocrlf` display): a *Repository Settings* dialog that **writes
   through git commands** (`git remote add/set-url/remove`, `git config
   --local`, `git lfs track`) only when the user presses OK, and shows the
   effective value with its origin (`git config --show-origin`).
   `.gitignore` and `.gitattributes` are ordinary files edited by the user
   (open in TC's editor/viewer) — the plug-in never rewrites them silently.
   Remotes + identity **MVP**; LFS track/untrack and ignore helpers
   **Phase 2**.
3. **Git's global and system configuration**: the plug-in **reads** it (for
   defaults such as `pull.rebase`, `fetch.prune`, `push.default`,
   `init.defaultBranch`) and **never writes it on its own**. It writes the
   global file only when the user explicitly asks in a dialog that names the
   file (see SET-Q03, SET-Q04, SET-Q05). Unlike SourceTree it does not
   install `difftool`/`mergetool` entries. **MVP**.

Per-repository *UI state* (last view, branch filter, open tab order) is kept
inside the plug-in's recent-repositories entries (bounded by the list size)
— **never written into the repository** (`.git/`), so opening a repository
leaves no trace in it beyond what git itself writes. **MVP**.

### R2. Settings inventory (defaults proposed)

| # | Setting | Layer | Proposed default | Phase | Notes |
|---|---|---|---|---|---|
| S1 | Git executable | info | resolved from `PATH` by the safe rule (F5); shown read-only with version, git-lfs version, credential helper in effect | MVP | No override field unless SET-Q01 decides otherwise; "Detect again" button |
| S2 | Minimum git version | fixed | warn below a floor (SET-Q02), refuse below the version that has porcelain v2 + `--pathspec-from-file` (2.26) | MVP | Pure version compare in `src/common` |
| S3 | Git LFS present | info | detected (`git lfs version`); a repository using `filter=lfs` without git-lfs shows a warning bar | MVP | |
| S4 | LFS filters not installed | action | offer `git lfs install --local` for this repository; global `git lfs install` only on explicit choice | MVP | SET-Q05 |
| S5 | Skip LFS download on checkout/pull | plug-in | off (download as git does) | Phase 2 | `GIT_LFS_SKIP_SMUDGE=1` when on |
| S6 | Refresh when files change | plug-in | on, 500 ms debounce, also on window activation | MVP | Change notifications of the repository root only while the window is open |
| S7 | Automatic background fetch | plug-in | **off**; when on: every 10 min, only while the Git window shows that repository, not on a metered connection | Phase 2 | SET-Q08; PRIVACY |
| S8 | Fetch: prune, tags | dialog | from git config (`fetch.prune`, default tags behaviour) | MVP | Checkbox state remembered per session only |
| S9 | Pull mode (merge / rebase / ff-only) | dialog | from the repository's effective `branch.<b>.rebase` / `pull.rebase` / `pull.ff` | MVP | SET-Q10 |
| S10 | Push: set upstream on first push | dialog | on | MVP | |
| S11 | Push tags with the branch | dialog | off (follows `push.followTags`) | MVP | |
| S12 | Force push | dialog | only `--force-with-lease`; always confirmed, cannot be switched off | Phase 2 | |
| S13 | Diff context lines | plug-in | 3 (git's default) | MVP | `-U<n>` |
| S14 | Ignore whitespace in diff | plug-in | off | MVP | `-w` / `--ignore-space-change`; hunk staging disabled while on |
| S15 | Show whitespace / line endings | plug-in | off | Phase 2 | |
| S16 | Diff font | plug-in | the Code Viewer's default family (Consolas) at the panel font size | MVP | Monospaced only |
| S17 | Tab width | plug-in | 4 (same as Code Viewer, `codeview/config.cpp:196`) | MVP | |
| S18 | Large diff threshold | plug-in | 2 MB or 20,000 lines → "Show anyway" | MVP | Binary detection by git (`-z --numstat`) |
| S19 | Confirmations | plug-in | always on for destructive actions (discard, reset --hard, delete unmerged branch, drop stash, clean untracked, force push); switchable for harmless ones (stage all, push) | MVP | SET-Q11 |
| S20 | Date format | plug-in | absolute, system locale short date + time (as the panels) | MVP | relative ("2 hours ago") option Phase 2 |
| S21 | Author display | plug-in | name; e-mail in the tooltip and details pane | MVP | option "name <e-mail>" |
| S22 | Avatars | plug-in | initials in a coloured circle, made locally | MVP | Gravatar: SET-Q07 |
| S23 | Commit message guides | plug-in | subject length hint at 50 (warning at 72), body guide line at 72, fixed-width font on | MVP | |
| S24 | Bypass hooks (`--no-verify`) | commit dialog | off, per commit | Phase 2 | |
| S25 | Recent repositories | plug-in | 20 entries; history semantics (cleared by *Clear History*, not saved when history saving is off) | MVP | Path identity by `SalPathEqualOrdinalCI` |
| S26 | Reopen the previous repository tabs | plug-in | on | MVP | |
| S27 | Window placement, splitters, column widths | plug-in | saved on close, validated on load (length, monitor) | MVP | `WINDOWPLACEMENT` pattern |
| S28 | View options: branch filter, show remote branches, order | plug-in | All branches, remote branches shown, **date order** (as screenshot) | MVP | ancestor (topo) order selectable |
| S29 | Changed files: list/tree, sort | plug-in | list, sorted by file status (as screenshot) | MVP | |
| S30 | Theme | — | **no setting**: follows the app's theme and icon set live | MVP | `PLUGINEVENT_COLORSCHANGED` |
| S31 | Command log size | plug-in | last 1,000 commands / 4 MB in memory; never written to disk unless the user saves or copies it | MVP | SET-Q13 |
| S32 | Commit-text links (issue patterns) | per repository | none | Later | New URLs → PRIVACY |
| S33 | External diff / merge tool | plug-in | none: built-in diff; "Open in File Comparator" | Phase 2 | git's configured `difftool` optionally |
| S34 | Git output language | fixed | English (forced), no setting | MVP | SET-Q15 |
| S35 | Spell check of commit messages | plug-in | — | Later | |
| S36 | Commit message history | plug-in | last 10 messages, history semantics | Phase 2 | |

### R3. Storage, versioning, export

- Everything in R2 marked "plug-in" lives in `Plugins Configuration\<Git
  Client>` through `Load/SaveConfiguration`, with a `Config Version`
  DWORD, clamping of every value, a stored value of a later version kept
  untouched (416's rule), `REG_SZ` UTF-8 for paths. **MVP**.
- No direct `HKEY_CURRENT_USER`, no file outside `GetUserDataFolderW`
  (`check_portable_regsites.py` must pass). **MVP**.
- Because plug-in settings are saved only with the core's configuration,
  the Options dialog's OK should ask the core to save the configuration (or
  the plan finds the existing service for it) so that a crash does not lose
  them — to be checked in the plan; not a reason for a new ABI entry.
  **MVP**.
- Export/Import Configuration carries the plug-in's settings automatically;
  nothing extra. No settings-import handler (108). **MVP**.

### R4. When git runs

- **Never while the user merely browses panels.** No git process is started
  by a path change, a panel refresh or a menu being built. **MVP**.
- Whether the *Open Git window* command applies to the current panel is
  decided by a **pure, filesystem-only rule** (`src/common`): walk up from
  the panel path looking for `.git` (directory, or file with `gitdir:`),
  bounded in depth, never on a path the core treats as slow (network/UNC
  handled lazily — decide only when the command is invoked). **MVP**.
- git starts only (a) when the user opens the Git window for a repository,
  (b) for commands the user starts in it, (c) for read-only refreshes of
  the open window (status, log, refs) — with `--no-optional-locks`, and
  (d) background fetch only if the user enabled it (S7). **MVP** (d: Phase 2).

### R5. Untrusted repositories

- Before the first git command in a repository not yet in the recent list,
  a **pure scanner** reads `.git/config` (and `config.worktree`, and the
  files it `[include]`s) as text and lists keys that run programs
  (`core.fsmonitor` other than `true/false`, `core.sshCommand`,
  `core.hooksPath`, `core.editor`, `core.pager`, `diff.external`,
  `diff.*.textconv`, `filter.*.{clean,smudge,process}` other than git-lfs's
  own, `credential.helper`, `gpg.program`, `uploadpack`/`receivepack`,
  `merge.*.driver`) plus executable hooks in `.git/hooks` without the
  `.sample` suffix. If any is found the window shows them and asks *Open* /
  *Cancel*; the answer is remembered with the recent entry. **MVP** if the
  maintainer agrees (SET-Q06).
- Diffs the plug-in parses always use `--no-ext-diff --no-textconv
  --no-color` (needed anyway: a textconv'd diff cannot be applied for
  partial staging). **MVP**.
- "Detected dubious ownership" is shown as git says it, with an explanation
  and (SET-Q04) the option to add *exactly that path* to `safe.directory` in
  the global config after explicit confirmation. **MVP**.
- Elevated Tandem Commander: the Git window's title carries the same
  "(Administrator)" suffix as the main window; nothing else is restricted
  (SET-Q17). **MVP**.

### R6. Process start, environment, arguments

- One process runner (job object with kill-on-close, `CREATE_NO_WINDOW`,
  stdin from a pipe or NUL, stdout/stderr pipes read on a worker thread,
  UTF-8 decoding with WTF-8 tolerance, cancel = terminate the job). **MVP**.
- Environment added for every git: `GIT_TERMINAL_PROMPT=0`,
  `GIT_LITERAL_PATHSPECS=1` (or per-command `--literal-pathspecs` where a
  glob is intended, e.g. never), `LC_ALL`/`LANG` = English (SET-Q15),
  `GCM_MODAL_PARENTHWND=<Git window>`, `GIT_ASKPASS`/`SSH_ASKPASS` per
  SET-Q09; removed: `GIT_TRACE*`, `GIT_CURL_VERBOSE`, `GCM_TRACE`,
  `GIT_DIR`/`GIT_WORK_TREE`/`GIT_INDEX_FILE` inherited from the user's
  environment (they would redirect every command). **MVP**.
- Per-invocation `-c` overrides that make parsing deterministic regardless
  of the user's config: `-c color.ui=false -c core.quotepath=false -c
  log.showSignature=false -c i18n.logOutputEncoding=UTF-8`, machine formats
  only (`status --porcelain=v2 -z`, `log -z --format=` with `%x00`,
  `for-each-ref --format=`, `diff -z --numstat`). **MVP**.
- Paths are passed after `--`, many paths via `--pathspec-from-file=-
  --pathspec-file-nul` on stdin; arguments are quoted by one tested rule
  (Windows `CommandLineToArgvW` escaping: backslashes before quotes, trailing
  backslash). **MVP**.

### R7. Credentials and the command log

- The plug-in **never asks for, stores or logs a password or token**.
  Credentials are git's business: the user's credential helper (GCM,
  wincred), ssh-agent / Pageant, or an askpass program (SET-Q09). The
  plug-in does not use the core's Password Manager for git. **MVP**.
- URLs the plug-in stores (clone history, recent entries showing the
  remote) go through the 085 rule (`SalStripUrlPasswords`) — and through a
  new stricter rule for display in the command log (whole userinfo
  replaced). The Clone dialog warns when a typed URL contains a password and
  suggests the credential helper. **MVP**.
- **Command log** ("Show full output" in SourceTree): every git command the
  window ran, with time, exit code, redacted command line and redacted
  output; in memory only, *Copy* / *Save as* by the user; cleared when the
  window closes (SET-Q13). **MVP**.

### R8. Crash safety

- Kill-on-close job: no orphaned git after a crash or a plug-in unload.
  Closing the Git window (or unloading the plug-in, or the installer's
  update) while a **write** operation runs asks the user (attended) or
  refuses (unattended); read-only refreshes are cancelled silently.
  **MVP**.
- After a cancelled or failed operation, the plug-in checks for lock files
  and in-progress states (`MERGE_HEAD`, `rebase-merge/`, `CHERRY_PICK_HEAD`,
  `REVERT_HEAD`, `BISECT_LOG`) and shows them in a status bar with the
  continuing actions (*Continue*, *Abort*). A stale `index.lock` is removed
  only after the user confirms (SET-Q12). **MVP**.
- A typed commit message survives closing the window and a crash: draft kept
  per repository in the recent entry (SET-Q14). **MVP**.

### R9. Privacy statement

- The change that sets the plug-in `on` in `plugins.cfg` updates
  `PRIVACY.md` in the same commit (rule). Proposed additions:
  1. *Other network use* — a **Git Client** bullet: the program runs Git
     (installed separately), which connects to the repository's remote
     servers when you choose Clone, Fetch, Pull, Push (and LFS transfers,
     lock queries…), and — only if you turn on automatic fetch — every N
     minutes while a Git window shows that repository; what is sent is what
     Git sends; the program itself makes no connection.
  2. *Components governed by others* — Git, Git LFS, Git Credential
     Manager / other credential helpers and SSH are separate programs with
     their own configuration and storage (`%USERPROFILE%\.gitconfig`,
     Windows Credential Manager); hooks and filters configured in a
     repository run when Git runs there.
  3. *What the program stores* — under the plug-in's settings: recent
     repository folders, view state, commit-message drafts and history,
     clone addresses (never a password); history semantics.
  4. *Portable edition* — the plug-in's settings follow the settings file;
     Git's own files and credentials are outside the portable folder (what
     the plug-in writes there only on the user's explicit request).
  5. *Links* — new URLs if commit links / "open remote in browser" ship.
  6. Avatars — "no images are loaded from the internet" (unless SET-Q07
     decides otherwise).
  **MVP** (with the change that enables the plug-in).
- Evidence for the statement as 083 did: `dumpbin /imports gitclient.spl`
  shows no network-capable import; a claim map in `fix-log.md`. **MVP**.

### R10. Translations

- Add `"gitclient": "a graphical Git version-control client (commits,
  branches, staging, fetch, pull and push)"` to `_DOMAINS`. **MVP**.
- Decide a **per-language glossary** in the clarify phase (SET-Q19) and pin
  it through `ui-overrides.json` under `_feature_449` notes; recommended
  baseline: the *names of git commands on buttons and menus* stay English in
  every language (Commit, Push, Pull, Fetch, Stash, Rebase, Merge,
  Cherry-pick, Tag) because users match them with the command line and
  documentation, while *descriptive* nouns are translated where an
  established term exists (de keeps Branch; cs *větev*, sk *vetva*, fr
  *branche*, es *rama*, nl *branch*, hu *ág*, ro *ramură*; working tree, staged
  / unstaged, remote, upstream translated). Formal register everywhere.
  **MVP**.
- Estimate: MVP 450–650 UI rows (menus ~120, toolbar/labels ~60, ~12
  dialogs ~180, messages/errors ~150, headers/status ~60); full scope
  900–1,200 rows. At ~35 characters per row, MVP ≈ 20 k characters per
  language ≈ 160 k for 8 languages; full ≈ 320–420 k (twice that as the
  `--budget`). The DeepL plan's monthly quota must cover this — plan
  increments accordingly (SET-Q21). **MVP**.
- Git's own messages are shown as git wrote them (English, forced) inside a
  translated frame ("Push failed:" + git's text); the plug-in classifies a
  few known failures (non-fast-forward, authentication, dubious ownership,
  conflicts, lock file) and adds a translated explanation. **MVP**.
- Consider a glossary feature in `tools/translate` (DeepL supports
  glossaries) as a separate backlog item if pins become numerous. **Later**.

### R11. Help and documentation

- A manual page `help/src/hh/salamand/plugins_gitclient.htm` (+ TOC/index
  entries), rebranded footer as 071, describing opening the window,
  requirements (git on PATH, git-lfs), credentials, the trust prompt, LFS,
  and the security note (repository configuration runs programs). Because
  no manual ships (F10), the important parts must also be **in the UI**
  (empty-state text in the window when git is missing, tooltip/hint lines,
  the trust prompt's text). **MVP** (page + in-UI texts).
- `architecture/06-plugin-architecture.md` inventory row and, if a new
  interface version is needed, the version table and a contract;
  `architecture/09-plugin-catalog.md` update note; `CHANGELOG.md` entry under
  `## [Unreleased]` (create the section if missing) in the user's terms with
  the limitations stated; `specs/FEATURE-HISTORY.md` entry + index row;
  `README.md` feature list if it has one. **MVP**.

### R12. Testing strategy

1. **saltests pure rules** (header-only where the plug-in project cannot
   compile a `src/common` `.cpp`; the new plug-in should be set up to compile
   the shared `.cpp` files it needs, as FTP does with `salurlpwd.cpp`):
   - git executable resolution from a `PATH` string (F5);
   - git version parsing and comparison (`2.51.1.windows.1`);
   - repository-root detection (`.git` dir/file, `gitdir:` relative and
     absolute, worktrees `commondir`, submodules, bare, depth bound, UNC,
     `\\?\`, trailing separators) on a fake filesystem interface;
   - `status --porcelain=v2 -z --branch` parser (ordinary, rename/copy with
     score, unmerged `u` lines, untracked, ignored, branch headers, ahead/
     behind, unborn branch, submodule flags);
   - log record parser (NUL fields, merges, root commits, missing e-mail,
     non-UTF-8 author bytes);
   - commit-graph lane layout (linear, branch, merge, octopus, criss-cross,
     long-lived parallel lanes, 100 k commits timing);
   - ref name validation (`git check-ref-format` rules) for the Branch/Tag
     dialogs;
   - progress parsing (`\r`-separated `Receiving objects:  45% (x/y)`,
     `Resolving deltas`, LFS `GIT_LFS_PROGRESS` lines);
   - unified-diff hunk parser and **partial patch builder** (stage / unstage
     / discard selected lines or hunks, `\ No newline at end of file`, CRLF,
     added/deleted files, mode changes; property: applying the built patch
     with `git apply --cached --check` on the fixture succeeds — the latter in
     the fixture tests, not saltests);
   - Windows argument quoting; pathspec-file building;
   - URL redaction for the command log (userinfo removed, tokens in the user
     part, `%40`, IPv6 hosts, scp-like `user@host:path` left alone) and
     reuse of `SalStripUrlPasswords` for stored URLs;
   - untrusted-config scanner (includes, case-insensitive section/key names,
     subsections, quoted values, `[include] path`);
   - lock/in-progress state decision (what to show, when removal may be
     offered — fails closed);
   - recent list MRU with case-insensitive path identity, size cap,
     history clearing;
   - commit message guide (subject length in characters, not bytes; column
     72 by display width).
   **MVP**.
2. **Fixture repositories** created by a PowerShell script per test run
   under `%TEMP%\tc449\…` with an isolated environment
   (`GIT_CONFIG_GLOBAL`, `GIT_CONFIG_NOSYSTEM=1`, fixed `user.name/email`,
   fixed `GIT_AUTHOR_DATE`/`GIT_COMMITTER_DATE` for reproducible hashes):
   empty (unborn), linear, branches + merges, octopus, criss-cross,
   detached HEAD, merge conflict (both modified, delete/modify,
   rename/rename, binary), rebase in progress, cherry-pick conflict, stash
   list, tags (light/annotated), submodule, linked worktree, bare remote via
   `file://` (fetch/pull/push without network), **LFS with a `file://`
   remote through `lfs-standalone-file`** (push/pull/fetch of objects, a
   missing object, pointer-only checkout with `GIT_LFS_SKIP_SMUDGE`), names
   with CJK / NFD / emoji / leading `-` / `*` / `:`, long paths
   (`core.longpaths`), CRLF/autocrlf, executable bit, symlink, huge file,
   non-UTF-8 commit encoding, shallow clone, and a **hostile** repository
   whose `.git/config` sets `core.fsmonitor` to a script that writes a marker
   file (negative control: the marker must not appear before the user's
   consent). **MVP**.
3. **Large-repository performance**: a deterministic generator using `git
   fast-import` (e.g. 100 k commits, 2 k refs, 50 k files; and a 200 k-file
   working tree for status) measured for: first History page shown,
   scroll to the end, graph layout, status refresh, memory. Targets proposed
   in SET-Q24. **MVP** (generator + measurements), budgets enforced **Phase 2**.
4. **GUI probes** on the hidden desktop in the 241 style, the program
   started with the isolated environment above, registry backed up and
   restored: open the window from a panel inside a repository (root chosen
   correctly), History rows equal `git log` of the fixture, File Status
   lists equal porcelain, stage/unstage/commit by posted commands, discard
   confirmation, conflict state shown, LFS fixture push/pull, the trust
   prompt for the hostile fixture, no git process started while browsing
   (process-creation watch: count `git.exe` children while the probe changes
   panel paths through repositories — must stay 0), unattended close refusal
   during a write, Dark theme pixel checks of the graph, ref badges, headers
   with sort arrows and staged/unstaged glyphs (PrintWindow, negative control
   on `main`/Classic). NOT DRIVEN → release checklist: real keyboard
   shortcut, credential dialogs (GCM, askpass), SSH passphrase, a real
   GitHub remote, 125–200 % DPI, drag and drop. **MVP**.
5. **Review**: at least two independent refute-first reviews (security
   focus: F4–F6; data-safety focus: discard/reset/partial staging), and a
   reader test of the `PRIVACY.md` change against the code (083 method).
   **MVP**.

### R13. Delivery in increments

One specification **449** holds the whole design and all clarify answers
(the maintainer asked for a design thought through in detail); delivery is
split into increments, each a reviewable, revertable change (constitution
III and "one concern per PR"):

| Increment | Content | Network? | Shippable alone? |
|---|---|---|---|
| 449 I1 | plug-in skeleton, settings, git detection, root detection, open command + shortcut, window shell (tabs, toolbar, sidebar), **History** (log, graph, details, changed files, diff — read-only), command log, trust prompt | no | yes (a read-only history browser) |
| 449 I2 | **File Status**: stage/unstage (file, hunk, line), discard, commit (amend, message guides, draft), identity prompt | no | yes |
| 449 I3 | **Remotes**: fetch / pull / push, progress, credentials, LFS transfers, error classification | yes → PRIVACY | yes |
| 449 I4 | branches, merge, tags, stash, checkout, conflict resolution states, reset, revert, cherry-pick | partly | yes |
| Phase 2 items | clone/init, repository settings (remotes, LFS track), search, background fetch, file history / blame, external tools, interactive rebase | — | — |
| Later items | git-flow, submodule management, commit links, avatars (if decided), spell check | — | — |

Recommended: 449 implements I1–I3 (a usable client: browse, commit, sync)
— or I1–I4 if the maintainer wants SourceTree parity in the first release
(SET-Q26); each increment is committed on the 449 branch as its own
`[449] …` commit with its probe rows, and the remaining increments become
backlog items (type `feature`, source `leftover:449`, `depends-on`
449) whose `## Decisions` copy the clarify answers they need, so autonomous
runs are bound by them. The plug-in stays `off` in `plugins.cfg` until the
first increment that should ship; turning it `on` is the change that
updates `PRIVACY.md`. **MVP** (the plan follows it).

## Candidate requirements

Settings

- **SET-R01** The Git Client MUST keep all its own settings through the
  plug-in configuration API (`Load/SaveConfiguration`) and MUST NOT open
  `HKEY_CURRENT_USER` or any other registry root directly;
  `tools/check_portable_regsites.py` MUST pass.
- **SET-R02** Any file the plug-in keeps MUST be inside
  `GetUserDataFolderW(SALUSERDATA_LOCAL)`; in the portable edition nothing
  the plug-in writes on its own may appear outside the portable folder and
  `%TEMP%`.
- **SET-R03** Every stored setting MUST be validated on load (range clamp,
  enum check, `WINDOWPLACEMENT` length and on-screen check); a damaged or
  hand-edited value MUST NOT make the window unusable, and a value written
  by a later version MUST be kept unchanged unless the user changes it.
- **SET-R04** The settings MUST carry a configuration version; a later
  migration MUST change only values still equal to an old default.
- **SET-R05** The Options dialog MUST be reachable both from the Git window
  and from the Plugins Manager's *Configure*, and both MUST show the same
  values.
- **SET-R06** The Options dialog MUST show the git executable in use (full
  path), git's version, git-lfs's version (or "not installed") and the
  credential helper in effect.
- **SET-R07** The recent-repositories list, clone-URL history and
  commit-message history MUST be removed by *Clear History* (after the next
  save) and MUST NOT be saved while *Save history* is off.
- **SET-R08** Per-repository view state MUST NOT be written into the
  repository (`.git/` or the working tree).
- **SET-R09** The plug-in MUST NOT write the global or system git
  configuration without an explicit user action in a dialog that names the
  file and the exact key and value.
- **SET-R10** The Repository Settings dialog MUST write the repository's
  configuration only through git commands and only when the user confirms;
  Cancel MUST leave `.git/config` byte-identical.
- **SET-R11** The Git window MUST follow the application's Light/Dark theme
  and icon set without a restart and MUST offer no theme setting of its own.

When git runs

- **SET-R12** No git process MUST be started while the user browses panels,
  changes paths or opens menus; a probe watching process creation while the
  panels visit 20 repository folders MUST count zero `git.exe` starts.
- **SET-R13** Whether the current panel path belongs to a repository MUST be
  decided without starting git, by a filesystem-only rule tested in
  `saltests`.
- **SET-R14** Background refreshes MUST use `--no-optional-locks` and MUST
  NOT leave `index.lock` behind.
- **SET-R15** An automatic fetch MUST NOT happen unless the user enabled it;
  when enabled it MUST run only while a Git window shows that repository and
  MUST NOT run on a metered connection.

Security

- **SET-R16** git MUST be resolved from absolute `PATH` entries only, never
  from the process's current directory, the program's folder or a relative
  `PATH` entry, and MUST be started by its full path; a `git.exe` placed in
  the panel's folder MUST NOT be executed (probe negative control).
- **SET-R17** Every path handed to git MUST be passed after `--` with
  literal pathspecs; staging a file named `*` MUST stage only that file.
- **SET-R18** Commands with more paths than fit the command line MUST pass
  them through stdin (`--pathspec-from-file`), never truncate the list.
- **SET-R19** Diffs the plug-in parses or applies MUST be produced with
  `--no-ext-diff --no-textconv --no-color`.
- **SET-R20** Opening a repository whose configuration holds a key that
  runs a program (list in R5) or executable hooks MUST show those entries
  and ask before the first git command (if SET-Q06 = A); a hostile fixture's
  `core.fsmonitor` program MUST NOT run before the user agrees.
- **SET-R21** The child environment MUST NOT pass `GIT_DIR`,
  `GIT_WORK_TREE`, `GIT_INDEX_FILE`, `GIT_TRACE*`, `GIT_CURL_VERBOSE` or
  `GCM_TRACE` from Tandem Commander's environment to git.
- **SET-R22** git MUST never wait for terminal input: `GIT_TERMINAL_PROMPT=0`
  and stdin not a console; an operation needing credentials MUST either show
  the credential helper's / askpass window modal to the Git window or fail
  with a translated explanation — never hang.
- **SET-R23** The plug-in MUST NOT read, store or log a password, token or
  passphrase; Tandem Commander's crash report MUST NOT be able to contain one
  through the plug-in.
- **SET-R24** Every URL shown in the command log MUST have its whole userinfo
  replaced (`https://***@host/...`); every URL stored in a history MUST pass
  the 085 rule.
- **SET-R25** The command log MUST live in memory only; it MUST be written to
  a file only by the user's *Save as*.
- **SET-R26** When Tandem Commander runs elevated, the Git window's title
  MUST say so as the main window does.
- **SET-R27** "Detected dubious ownership" MUST be reported with git's text
  and an explanation; adding a `safe.directory` entry MUST require explicit
  confirmation and MUST add exactly the repository's path, never `*`.

Crash safety

- **SET-R28** Every git process MUST run in a kill-on-close job object; no
  git process MUST outlive a crashed or closed Tandem Commander.
- **SET-R29** Closing the Git window, unloading the plug-in or an
  installer's close MUST NOT interrupt a running write operation without the
  user's consent; an unattended close MUST be refused while one runs or while
  a typed commit message is not yet kept as a draft.
- **SET-R30** After a failed or cancelled operation the window MUST show
  leftover lock files and in-progress states with the matching *Continue* /
  *Abort* actions; a lock file MUST NOT be deleted without confirmation
  unless the plug-in proves it is its own.
- **SET-R31** A typed commit message MUST survive closing the window and a
  crash of Tandem Commander.

Privacy

- **SET-R32** The plug-in module MUST import no network-capable API
  (`dumpbin /imports` check in the closing evidence).
- **SET-R33** The plug-in MUST load no image or other resource from the
  internet (no Gravatar) unless the maintainer decides otherwise (SET-Q07).
- **SET-R34** `PRIVACY.md` MUST be updated in the same change that enables
  the plug-in in `plugins.cfg`, and in the same change as any later network,
  storage or link behaviour of the plug-in.
- **SET-R35** The installer and uninstaller footprint MUST stay as described
  in `PRIVACY.md` (plug-in files only; no git, no git configuration, no
  registration).

Translations and help

- **SET-R36** Every UI text of the plug-in MUST exist in all 8 enabled
  languages before closing (two-stage `.slt` refresh), in the formal
  register, with the glossary decided in the clarify phase pinned in
  `ui-overrides.json`.
- **SET-R37** One Git term MUST be rendered the same way throughout the
  plug-in in a language (read-back check of all rows containing the term).
- **SET-R38** git's own messages MUST be shown unaltered (English) inside a
  translated frame; known failures MUST additionally get a translated
  explanation.
- **SET-R39** When git is not found, the Git window MUST say so in the UI
  (what to install, that `git` must be on `PATH`, *Detect again*) instead
  of a generic error.
- **SET-R40** The manual source MUST get a Git Client page and the
  changelog an `[Unreleased]` entry stating the limitations.

Quality

- **SET-R41** The pure rules of R12.1 MUST be in `src/common` with
  `saltests` checks that do not require git to be installed.
- **SET-R42** Fixture repositories MUST be created by a script with an
  isolated git configuration; no test MAY read or write the user's
  `~/.gitconfig`, credentials or network.
- **SET-R43** Dark-theme rendering of the graph, badges, headers and status
  glyphs MUST be checked on painted pixels with a negative control.
- **SET-R44** The finished feature (and each increment) MUST pass an
  independent refute-first review, including a security review of process
  start, environment, arguments and redaction.
- **SET-R45** On the generated 100 k-commit repository the History view MUST
  show its first page within the budget decided in SET-Q24 and scroll to the
  last commit without freezing the window (UI thread never blocked by git).

## Risks and traps

- **Binary planting through the current directory** (F5) — the most
  concrete security defect a naive implementation would have, because the
  core really sets the current directory to panel folders.
- **Repository config executes programs** (F4) — safe.directory protects
  only against other owners; a downloaded repository is trusted by git.
  Any automatic git run while browsing would turn panel navigation into code
  execution; hence SET-R12.
- **Pathspec magic and option injection** — `*`, `:(glob)`, a leading `-`
  in file names silently widen staging/discard (discard = data loss).
  `CLAUDE.md` *Never lose the user's data* applies: discard is a delete.
- **Credential prompts that hang** — no console, no askpass → git waits or
  fails obscurely; on the hidden desktop a GCM window waits forever. The
  maintainer's own helper is `wincred` (F1), so a GCM-only design fails
  here.
- **Tokens in the user part of URLs** survive the 085 rule (F6).
- **User configuration breaking parsers** — `color.ui=always`,
  `core.quotepath`, `log.showSignature`, `diff.noprefix`, `status.short`,
  `i18n.logOutputEncoding`, translated messages; always pass machine formats
  and `-c` overrides.
- **Settings lost on a crash** — plug-in settings are saved only with the
  core's configuration (F2); *Save configuration on exit* off = never saved.
- **Portable edition claim** — "Nothing in the registry" stays true for the
  plug-in, but git/GCM write `~/.gitconfig` and Windows Credential Manager;
  if the plug-in offers to set identity or `safe.directory` globally, the
  portable section must say that this is git's file, written on request.
- **PRIVACY "With one exception"** sentence becomes false if background
  fetch is on by default.
- **Translations budget and quality** — a large module costs
  several hundred thousand DeepL characters across 8 languages; DeepL drifts
  to the informal register (de/fr/nl/es) and renders "commit"/"push"/"pull"
  /"stash" inconsistently (fr *valider* vs *commit*, de *versenden* vs
  *Push*); without a glossary, consistency rests on pins and the read-back.
- **Accelerator collisions** in big menus — `merge.py` reports duplicates;
  a SourceTree-sized menu bar in 8 languages will produce many.
- **String bundle renumbering** (rule 084) — later increments add strings;
  use free slots in existing bundles to avoid re-sending everything.
- **No manual ships** (F10) — help text that only lives in `help/src` never
  reaches users; in-UI guidance is the real documentation.
- **Hidden-desktop limits** — keyboard shortcut, credential windows, SSH
  passphrases, drag and drop, DPI are NOT DRIVEN; they must reach the
  release checklist, not be forgotten.
- **`SalamanderBusy` (421)** — a background-fetch timer that asks "is the
  program idle?" from a message handler always sees it busy.
- **`.gitattributes` `* text=auto` with `core.autocrlf=true`** rewrote
  attachments in 429 (`FEATURE-HISTORY.md` 429 entry) — fixtures that
  compare bytes must pin `core.autocrlf=false` in their isolated config.
- **Elevated git** can change ownership of files it creates (to be
  measured) and runs repository hooks elevated.
- **Constitution drift**: `CLAUDE.md` names v4.0.0, the file is v4.1.0.
- **Scope creep vs. "split only in the extreme case"** — the backlog rule
  discourages splitting, but a SourceTree-parity client in one autonomous
  run is not realistic; the split must be decided by the maintainer up front
  (SET-Q26) so later runs do not stop on it.

## Open questions for the clarify phase

### SET-Q01 — Git executable override
**Question**: Should the Options dialog allow choosing a git executable other than the one found on `PATH`?
**Why it matters**: The maintainer prefers git on `PATH`; an override helps users with portable git or several installations but adds a stored path (portable edition: absolute or relative to the program?) and a second trust decision.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | No override in 449: `PATH` only, path and version shown, *Detect again* | Simplest, matches the preference; users with git elsewhere add it to `PATH` |
| B | Optional override field (empty = `PATH`) | Supports portable git on a stick; must store a path (portable-relative rule) and validate it is `git.exe` |
| C | Override plus a fallback search of standard install folders (`Program Files\Git`) when `PATH` has none | Works for installs that did not add git to `PATH`; one more search rule to test |

### SET-Q02 — Minimum git version
**Question**: Which git version is the minimum, and what happens below it?
**Why it matters**: Parsing relies on features (porcelain v2 since 2.11, `--pathspec-from-file` since 2.25/2.26, `switch`/`restore` 2.23); older versions also miss security fixes (e.g. the 2024 clone/symlink fixes).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Refuse below 2.26; warn (once per session) below a current security floor, e.g. 2.45.1 | Works with old installs, tells about risk |
| B | Refuse below the security floor | Safer, may lock out users on old corporate images |
| C | No check | Obscure failures on old git |

### SET-Q03 — Missing identity on the first commit
**Question**: When `user.name`/`user.email` are not set, where should the commit dialog store what the user types?
**Why it matters**: Writing `~/.gitconfig` changes every other git tool's behaviour; SourceTree writes the global file by default.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Ask; default "this repository only" (`git config --local`), checkbox "for all repositories (global)" | No silent global change; one extra click for global |
| B | Default global, option local | SourceTree-like convenience; writes outside the program |
| C | Refuse to commit and explain how to set it in a terminal | No writes at all; poor UX |

### SET-Q04 — Dubious ownership (`safe.directory`)
**Question**: When git refuses a repository because of its owner (network shares, WSL paths, other users' folders), may the plug-in offer to add it to `safe.directory`?
**Why it matters**: It is the only way to work there, but it disables a security check for that path; the maintainer's own config already has such entries for WSL shares.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Offer, with a clear warning, adding exactly that path to the global config | Usable; explicit consent; never `*` |
| B | Only explain and show the command to run | No global writes; user must use a terminal |
| C | Run with `-c safe.directory=<path>` (the command line counts as protected configuration, so this works) after the user confirms once per session; nothing written | No global write; the check is bypassed only inside TC, and the user's terminal git still refuses the repository |

### SET-Q05 — `git lfs install` when the LFS filters are missing
**Question**: If a repository uses LFS but the LFS filters are not configured, should the plug-in run `git lfs install` (global) or `--local`?
**Why it matters**: Global install writes `~/.gitconfig` (and on Git for Windows the system config already has it); local writes `.git/config`.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Offer `--local` by default, global as an explicit choice | Minimal footprint |
| B | Offer global only (what most guides say) | One-time fix for all repositories; global write |
| C | Only explain | No writes; LFS files stay pointers until the user acts |

### SET-Q06 — Untrusted repository configuration
**Question**: Should the plug-in check a repository's configuration for program-running keys and hooks before running git there for the first time?
**Why it matters**: `git status` alone can execute `core.fsmonitor`/filters of a downloaded repository; git's ownership check does not help for files the user owns.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Scan (pure rule); if anything is found, list it and ask once per repository (answer stored with the recent entry) | Real protection, low friction; scanner to maintain |
| B | No check; document the risk in the help and PRIVACY/security notes | Same as git CLI and SourceTree; simplest |
| C | Always neutralise for read-only commands (`-c core.fsmonitor=false`, `--no-ext-diff`, no filters) and ask only before write commands | Strongest, but changes behaviour of repositories that rely on fsmonitor/filters (LFS must stay) |

### SET-Q07 — Avatars
**Question**: What should the author picture in the commit details (and optionally in the list) be?
**Why it matters**: Gravatar sends a hash of every author's e-mail to a third party — a new network use for PRIVACY.md.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Locally generated initials in a colour derived from the e-mail; no network | No privacy change |
| B | A, plus Gravatar as an opt-in setting (off) | PRIVACY must describe it; cache folder |
| C | No picture at all | Simplest; differs from SourceTree's look |

### SET-Q08 — Background fetch
**Question**: Should the Git window fetch remotes automatically, and if so with which default?
**Why it matters**: SourceTree checks remotes every 10 minutes; for TC it would be a second network activity the user did not start each time, and it touches the PRIVACY Summary.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Phase 2, setting off by default; when on: every 10 min, only while the window shows the repository, not on metered networks | PRIVACY wording "only if you turn it on" |
| B | On by default (SourceTree parity) | Summary sentence of PRIVACY must change; credential prompts may pop up unasked |
| C | Never; only a manual Fetch | No such setting at all |

### SET-Q09 — Credential prompts without a console
**Question**: How should passwords/passphrases be asked when the credential helper cannot (wincred, ssh keys with passphrase)?
**Why it matters**: Without an askpass program git fails ("terminal prompts disabled"); this machine uses `wincred`.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Point `GIT_ASKPASS`/`SSH_ASKPASS` at Git for Windows' own `git-askpass.exe` next to the resolved git, when it exists; set `GCM_MODAL_PARENTHWND` | No secrets in TC's process; look is Git for Windows', not TC's |
| B | Ship a small TC askpass helper (own exe, TC-styled dialog, dark theme) | Consistent look; a new executable, secrets pass through TC code (crash-report rules) |
| C | Rely on the configured helper only; fail with an explanation otherwise | Zero code; HTTPS with wincred and SSH passphrases do not work |

### SET-Q10 — Default pull mode
**Question**: Where does the Pull dialog's merge/rebase choice come from?
**Why it matters**: A plug-in default that differs from git's config surprises CLI users; this machine has `pull.rebase=false` in the system config.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | From the repository's effective git config each time; the checkbox changes only this pull | One source of truth |
| B | A plug-in setting "Rebase instead of merge" (SourceTree) | Independent of git config; may contradict CLI |
| C | Always fast-forward only, ask when not possible | Safest; extra dialog often |

### SET-Q11 — Which confirmations can be switched off
**Question**: May the user switch off confirmations of destructive actions?
**Why it matters**: Discard, reset --hard, clean, drop stash, delete unmerged branch and force push lose data; the project's rule is never to lose the user's data.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Destructive ones always confirmed (no "don't ask again"); harmless ones (stage all, push) switchable | Safe; a little more clicking |
| B | All switchable | SourceTree-like; risk |
| C | All always confirmed | Tedious for frequent safe actions |

### SET-Q12 — Stale lock files
**Question**: What should happen when `index.lock` (or another lock) blocks git after a cancelled or crashed operation?
**Why it matters**: Deleting a lock held by a running git (e.g. the user's terminal) corrupts the index; leaving it blocks every command.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Remove automatically only a lock the plug-in proves is its own (created during its cancelled operation, no job process alive); otherwise show it with *Remove* after a warning | Fails closed (098) |
| B | Always only explain; the user deletes it | No risk; poor UX |
| C | Always offer *Remove* with a warning | Simple; risk when another git runs |

### SET-Q13 — Command log
**Question**: Should there be a command log (git commands and their full output), and is it kept only in memory?
**Why it matters**: Helps users and bug reports; may contain URLs, file names, hook output.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, per window, in memory, redacted, *Copy*/*Save as*; cleared on close | Matches FTP/SFTP logs in PRIVACY |
| B | Yes, plus a persistent log file in the user-data folder | Survives crashes; PRIVACY addition; disk growth |
| C | No log; only the last error's output | Less to build; harder support |

### SET-Q14 — Commit message drafts
**Question**: Where is an unfinished commit message kept?
**Why it matters**: A typed message is user data (unattended close, crashes); git itself uses `.git/COMMIT_EDITMSG` only during a commit.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | In the plug-in's settings with the recent-repository entry, saved when typing pauses (with the core's configuration save) | No writes into the repository; PRIVACY mentions drafts |
| B | In a file in the user-data folder per repository | Survives crashes without a configuration save; files to clean |
| C | In `.git/` of the repository (e.g. `.git/TC_COMMIT_DRAFT`) | Travels with the repo; writes into the user's repository |

### SET-Q15 — Language of git's output
**Question**: Should git always run with English messages?
**Why it matters**: Classifying errors needs stable English text; users of de/es/fr git catalogs would otherwise see a mix; most enabled languages have no git translation at all.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Force English (`LC_ALL`/`LANG` English UTF-8) and add a translated explanation for known failures | Stable parsing; git text stays English |
| B | Leave the user's locale; parse only machine formats | Native messages where they exist; error classification fragile |
| C | English for parsing runs, user's locale for the output shown | Two runs or complex env handling |

### SET-Q16 — Per-repository UI state
**Question**: Should view options (branch filter, show remote branches, order, splitters) be remembered per repository or globally?
**Why it matters**: Per-repository memory is SourceTree-like but needs storage keyed by path.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Layout (splitters, columns) global; filter/order per repository in its recent entry | Bounded storage; familiar |
| B | Everything global | Simplest |
| C | Everything per repository | More storage, surprising when a new repo opens with defaults |

### SET-Q17 — Elevated Tandem Commander
**Question**: What should the Git window do when Tandem Commander runs as administrator?
**Why it matters**: Hooks and filters run elevated; files created may get another owner.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Title suffix "(Administrator)" as the main window; no restrictions | Consistent, informative |
| B | A, plus a one-time warning per session when opening a repository | More friction |
| C | Refuse write operations while elevated | Safe but surprising |

### SET-Q18 — Recent repositories size and history semantics
**Question**: How many recent repositories, and do they count as history (*Clear History*, *Save history* off)?
**Why it matters**: They are paths the user visited — the same category as working-directory history.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 20; history semantics; pinned/bookmarked repositories (Phase 2) are a user list not cleared | Consistent with the core |
| B | 20; never cleared by *Clear History* | Simpler; contradicts the API contract |
| C | Configurable 5–100 | One more setting |

### SET-Q19 — Git terminology in translations
**Question**: Which Git terms stay English in each language?
**Why it matters**: Consistency with the git CLI and docs vs. natural language; DeepL will mix both without pins.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Command names on buttons/menus stay English everywhere (Commit, Push, Pull, Fetch, Merge, Rebase, Stash, Cherry-pick, Tag); descriptive nouns translated where established (branch, remote, working tree, staged) | Familiar commands; glossary per language pinned |
| B | Follow upstream git translations where they exist (de/fr/es), English loanwords elsewhere | fr "pousser/valider" may confuse; cs/sk/nl/hu/ro undefined |
| C | Everything translated (DeepL + review) | Natural text, hard to match with documentation |

### SET-Q20 — Who reviews the glossary
**Question**: Will the maintainer (Czech, Slovak) or someone else confirm the glossary before the merge, or does the run decide by the rule of SET-Q19?
**Why it matters**: The stop-rules make "a new glossary term that replaces an established one" maintainer-owned; a new module has no established terms yet.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | The clarify phase fixes the glossary table per language now; the run pins it | Runs never stop on terms |
| B | The run decides; the maintainer reviews cs/sk after | Faster; risk of rework |
| C | A translation review item per language | Slow |

### SET-Q21 — Translation timing and budget
**Question**: Translate every increment as it lands, or once before the plug-in is enabled?
**Why it matters**: The full module may need ~300–400 k DeepL characters (twice that as budget); texts change during development.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Each increment refreshes its own texts (the rule), within the monthly quota | Always buildable with `build.cmd full` |
| B | English-only while `off`, translate once before `on` | Fewer re-translations; `build.cmd full` must still pass (gaps stay English) |
| C | Translate only cs/sk first, others before release | Partial; violates "all enabled languages" |

### SET-Q22 — Manual page
**Question**: Given that no manual ships, what documentation does 449 deliver?
**Why it matters**: Effort vs. reach.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | One page in `help/src` (rebranded) + in-UI guidance (empty states, hints, trust prompt text) | Ready when the manual ships; users get help now |
| B | In-UI guidance only; manual page when the help decision item is done | Less work now |
| C | A section on the website / README | Public doc; outside the program |

### SET-Q23 — Help button target
**Question**: Should the Git window have Help commands at all while *Help > Contents* fails?
**Why it matters**: The open decision item says Help ends in an error box.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Help menu with *About Git Client*, *Command log*, and links to git/git-lfs documentation opened in the browser on click | New URLs → PRIVACY "Links in the program" |
| B | No Help menu until the manual ships | Simpler |
| C | Help opens the manual page (fails today) | Inherits the known error |

### SET-Q24 — Performance budgets
**Question**: Which budgets bind the History and File Status views on a large repository?
**Why it matters**: Without numbers the plan cannot design caching/virtualisation nor the probe assert anything.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 100 k commits: first page ≤ 500 ms, full graph ≤ 3 s in the background, UI never blocked > 100 ms; status of 200 k files ≤ git's own time + 200 ms | Virtual list + streaming log |
| B | Only "no freezes" (UI thread never waits for git) | Easier, vaguer |
| C | Measure on this repository only (3 k commits) | Small repo hides problems |

### SET-Q25 — Enabled by default in `plugins.cfg`
**Question**: When the Git Client ships, is it `on` (installed and loaded for everyone) or `off`/shipped but not loaded?
**Why it matters**: `on` triggers the PRIVACY update; a plug-in that is loaded adds a menu command and possibly a shortcut for all users.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | `on` from the first shippable increment; the command does nothing until the user invokes it | Discoverable; PRIVACY updated then |
| B | `on` only when parity increments are done | Longer wait; partial code unbuilt while `off` (off plug-ins are not compiled) |
| C | Built and shipped, but not loaded until the user adds it in the Plugins Manager | Needs a new mechanism; PRIVACY still updated |

### SET-Q26 — Increment split
**Question**: Which increments does feature 449 itself deliver, and which become follow-up backlog items?
**Why it matters**: One autonomous run cannot build a SourceTree-parity client; the backlog rule splits items only in extreme cases, so the split must be decided now.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 449 = I1–I3 (history, file status + commit, fetch/pull/push + LFS); I4 and Phase 2 as backlog items with copied *Decisions* | A useful client in one feature; manageable reviews |
| B | 449 = I1 only (read-only), every later increment its own item | Smallest risk per step; long road to usefulness |
| C | 449 = everything up to I4 | SourceTree parity at once; very long feature, big reviews |

### SET-Q27 — Backlog area for the Git Client
**Question**: Should the backlog get a new area `git-client` for follow-up items?
**Why it matters**: Without it items scatter under `other-plugins`; adding an area changes the backlog format (feature 242 contract, tool validation).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, `git-client` (tool + contract + legend updated in 449) | Clean filtering in the backlog app |
| B | Use `other-plugins` | No tool change |
| C | Use `other-plugins` now, add the area when > 10 items exist | Deferred decision |

### SET-Q28 — Repository Settings scope in the first delivery
**Question**: Which repository settings are editable in the first delivery?
**Why it matters**: Each one writes git configuration or committed files.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Remotes (add/edit/remove) and local identity; `.gitignore`/`.gitattributes` opened in TC's editor | Covers common needs, minimal writes |
| B | A + LFS track/untrack + ignore-file helpers ("Ignore this file") | SourceTree parity; more code |
| C | Read-only display only | No writes |

### SET-Q29 — External diff/merge tools
**Question**: Should the plug-in offer external tools for diffs and conflicts?
**Why it matters**: SourceTree writes difftool/mergetool into the global config; TC has File Comparator.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Phase 2: "Open in File Comparator" for a file pair; "Launch merge tool" uses git's configured `merge.tool` if any; nothing written to git config | Integration without global writes |
| B | Own settings for external tools (path + arguments) | Flexible; more settings |
| C | None | Built-in only |

### SET-Q30 — Hooks
**Question**: Should the commit dialog offer *Bypass commit hooks* (`--no-verify`)?
**Why it matters**: Hooks can block commits (linters) or hang (waiting for input); bypassing defeats repository policy.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, per commit, unchecked, in an "Options" drop-down; hook output shown in the command log; Cancel kills a hanging hook | Users stay in control |
| B | No bypass | Users must use a terminal |
| C | Remember the bypass choice | Easy to forget it is on |

### SET-Q31 — Commit message conventions
**Question**: Which guides does the commit message box show?
**Why it matters**: Look and behaviour of the most used box.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Subject counter (hint at 50, warning at 72), guide line at column 72, fixed-width font; all switchable | Familiar to git users |
| B | No guides | Plain |
| C | Configurable columns | One more setting |

### SET-Q32 — Clone URL history and embedded passwords
**Question**: When a user types a clone URL with `user:password@`, what happens?
**Why it matters**: The URL ends up in `.git/config` (git stores it) and in TC's history.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Warn and offer to clone without the password (credential helper asks); history keeps the URL without the password (085 rule) | Password never stored by TC, not in `.git/config` |
| B | Clone as typed; only the history copy is cleaned | Password lands in `.git/config` (git's warning) |
| C | Refuse URLs with a password | Strict; some servers need it |

## Summary of counts

45 candidate requirements (`SET-R01`–`SET-R45`), 32 open questions
(`SET-Q01`–`SET-Q32`).
