# 449 research 02 — The git engine: driving the system's git, and Git LFS

Prefix: `ENG`. Author: research agent 2 (read-only research, 2026-12-03).

## Scope of this research

How the Git Client plug-in runs **the git installed on the system** (the
maintainer's preference: git must be installed and reachable as the command
`git`) and how it supports **Git LFS**: locating git safely on Windows, the
minimum version and what it gates, how each git process is started
(environment, window, handles, quoting, UTF-8/WTF-8, stdin), credentials and
prompts (GCM, SSH, askpass, signing), the machine formats the plug-in parses
and the pure parsers that belong in `src/common/`, long operations (progress,
cancellation, lock contention, concurrency), every repository state the engine
must recognise, the security of running git inside a repository the user did
not create, change detection, and the whole LFS surface (detection, missing
LFS, hooks, track, ls-files, fetch/pull/prune, locks, progress, diff, sizes,
skip-smudge, SSH vs HTTPS). It ends with measurements on this repository
(wall times, byte sizes) and the performance budgets derived from them. UI
layout, the SourceTree analysis, the window's place in Tandem Commander and
the keyboard shortcut belong to the other research documents; this one only
touches them where the engine constrains them.

## Findings

### F1. Measurements on this repository (read-only commands)

Machine: the maintainer's Windows 11 (10.0.26300), git **2.51.1.windows.1**,
git-lfs **3.7.1**, repository `D:\Projects\tandemcommander` on a local drive.
Each time is the wall time of a complete process start → exit measured with
PowerShell `Measure-Command` (5 runs, warm cache, min / median), output
discarded. The working tree had 1 modified file and 1 untracked folder.

Repository shape: **3,053 commits** (`rev-list --count --all`), 9 merges,
1 root; **607 refs** (139 `refs/heads`, 453 `refs/remotes`, 15 `refs/tags`,
no stash); **13,065 tracked files**, index 1.56 MB; 10 packs, 136 MB packed;
a **commit-graph file exists** (`.git/objects/info/commit-graph`, 166 KB —
generation numbers make `--topo-order` cheap); `.git/config` 13.7 KB with 277
`branch.*` lines; **10 worktrees** (9 detached; 8 of them under `%TEMP%`, one
is the backlog app's side worktree `.git/tandem-backlog-app/main-worktree`);
SourceTree writes `.git/sourcetreeconfig.json`.

| Command (all with `--no-optional-locks` unless noted) | min | median | output |
|---|---:|---:|---|
| `git version` through `C:\Program Files\Git\cmd\git.exe` (the PATH shim) | 25 ms | 25 ms | — |
| `git version` through `mingw64\bin\git.exe` directly | 15 ms | 15 ms | — |
| `rev-parse --git-dir --show-toplevel --is-bare-repository --is-shallow-repository HEAD` | 28 ms | 28 ms | — |
| `status --porcelain=v2 -z --branch` (**without** `--no-optional-locks`) | 64 ms | 65 ms | 5 records |
| `status --porcelain=v2 -z --branch --show-stash` | 66 ms | 67 ms | |
| same, `mingw64\bin\git.exe` directly | 54 ms | 55 ms | |
| `status … -uall` / `… -uno` | 63 / 58 ms | 64 / 58 ms | |
| `rev-list --count --all` | 60 ms | 61 ms | 3053 |
| `for-each-ref` (default format, all 607 refs) | 37 ms | 37 ms | |
| `for-each-ref` heads+remotes+tags with `%(upstream)`, `%(upstream:track,nobracket)`, `%(HEAD)`, `%(committerdate:unix)` | 62 ms | 73 ms | |
| `for-each-ref --format=%(refname)%00%(ahead-behind:HEAD) refs/heads` (139 refs) | 98 ms | 111 ms | |
| same for heads + remotes (592 refs) | 238 ms | 255 ms | |
| `rev-list --left-right --count HEAD...origin/main` (one pair) | 33 ms | 33 ms | → 139 × 33 ms ≈ **4.6 s** if done per branch |
| `stash list -z --format=%gd%x00%H%x00%s` | 30 ms | 33 ms | |
| `log --all --topo-order -z --format=<9 fields> -n 200` | 65 ms | 67 ms | |
| `log --all -z --format=<9 fields> -n 200` (no ordering option) | 60 ms | 61 ms | |
| `log --all --topo-order -z --format=<9 fields> -n 2000` | 78 ms | 83 ms | **444,722 B** |
| `log --all --date-order -z --format=<9 fields> -n 2000` | 78 ms | 79 ms | |
| `log --all --topo-order -z --format=<9 fields>` (all 3053) | 86 ms | 87 ms | **683,666 B** (≈ 224 B/commit) |
| `log --all --format=%H%x00%P` (all) | 68 ms | 69 ms | **250,675 B** (≈ 82 B/commit) |
| same with `--topo-order` / `rev-list --all --parents` | 66 / 68 ms | 67 / 68 ms | |
| `log --all --format=%B` (all full messages) | — | — | 956,799 B |
| `show --raw -z --format= -M --no-abbrev HEAD` | 34 ms | 37 ms | 7 records |
| `show --numstat -z --format= -M HEAD` | 35 ms | 57 ms | |
| `show -p --format= -M HEAD` | 38 ms | 39 ms | |
| `diff --stat HEAD~1` | 56 ms | 57 ms | 7 files, +376/−1 — **and a stderr warning** "in the working copy of '.specify/feature.json', LF will be replaced by CRLF the next time Git touches it" on every run |
| `git lfs version` | — | 186 ms | |
| `git lfs env` | — | 344 ms | |
| `git lfs ls-files` (repo has **no** LFS files) | — | 1,042 ms | 0 lines |

The 9-field format was
`%H%x00%P%x00%an%x00%ae%x00%at%x00%cn%x00%ct%x00%D%x00%s%x00`.

Observations:
- The **process floor** is ~15 ms (direct) / ~25 ms (through the `cmd\git.exe`
  shim, which starts `mingw64\bin\git.exe` as a child: +10 ms and a two-process
  tree). Any refresh is dominated by the number of git processes, not by
  their work, on a repository of this size.
- `--no-optional-locks` costs nothing measurable here (+2 ms) — the index was
  already fresh. Its value is correctness (no index write, no watcher feedback
  loop, no `index.lock` fights), not speed.
- **The whole history of this repository loads in under 90 ms** (684 KB). A
  2,000-commit first page costs the same as the full history here; paging
  only matters for much larger repositories (see F17 budgets).
- `%(ahead-behind:HEAD)` (git ≥ 2.41) for all 139 local branches costs one
  process and ~100 ms; doing it per branch would cost ~4.6 s.
- `git lfs` commands are slow (Go start-up + repository scan): **1 s** for
  `ls-files` on a repository without a single LFS file. LFS queries must never
  be on the first-paint path and must be skipped when the repository has no
  `filter=lfs` attribute.
- `core.autocrlf=true` (set at system and global level on this machine) makes
  git print CRLF warnings to **stderr with exit code 0** on reads (`diff`).
  Success must be decided by the exit code, never by "stderr is empty".
- `git log --all` includes every ref, not only branches and tags: `refs/stash`
  (a stash is a 2–3-parent commit), `refs/notes/*`, `refs/original/*`
  (filter-branch backups), `refs/pull/*`, `refs/prefetch/*` (git maintenance),
  and private refs of tools. SourceTree's "All Branches" corresponds to
  `--branches --remotes --tags HEAD`, not `--all`.

### F2. Locating git on Windows

**What is installed here** (measured): the machine `Path` (REG_SZ, 1,466
chars) contains only `C:\Program Files\Git\cmd`; the user `Path` has no git
entry. `HKLM\SOFTWARE\GitForWindows` holds `InstallPath = C:\Program Files\Git`,
`CurrentVersion = 2.51.1`, `LibexecPath`. `C:\Program Files\Git\cmd\` holds
`git.exe` (46 KB shim), `git-lfs.exe` (shim), `git-gui.exe`, `gitk.exe`,
`scalar.exe`, `tig.exe`, `start-ssh-agent.cmd`. The real binaries are in
`mingw64\bin\` (`git.exe` 4.3 MB, `git-lfs.exe` 12.7 MB,
`git-credential-manager.exe`, `git-askpass.exe`, `git-askyesno.exe`). In a Git
Bash shell `where git` lists `mingw64\bin\git.exe` first because Bash prepends
it — the environment a program inherits decides which git it finds.

**Git for Windows' PATH choices** (installer page "Adjusting your PATH
environment"): (1) *Use Git from Git Bash only* — nothing added to PATH, so
`git` is **not** a command although Git is installed; (2) the default — adds
`<Git>\cmd`; (3) adds `cmd`, `mingw64\bin` and `usr\bin` (Unix tools shadow
`find.exe`, `sort.exe`). Other distributions: **Scoop** puts a shim
`~\scoop\shims\git.exe` (a launcher that reads `git.shim` and starts the real
git — a process tree again), **Chocolatey** installs Git for Windows
(`<Git>\cmd`), **winget** `Git.Git` = Git for Windows, **PortableGit** = an
unzipped tree with no PATH change, **MSYS2/Cygwin git** = POSIX paths
(`/c/...`) in output — not compatible with a Windows GUI that passes Windows
paths, Visual Studio ships its own Git for Windows under
`Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\`
(not on PATH).

**How Windows searches** for a bare name:
- `CreateProcessW(NULL, L"git …")` searches: the directory of the **calling
  executable** (`tandemcommander.exe`'s folder), the **current directory**,
  System32, System, Windows, then PATH. Only `.exe` is appended. The current
  directory is searched unless `NoDefaultCurrentDirectoryInExePath` is set.
- `SearchPathW(NULL, …)` also searches the current directory (in "safe
  process search mode" after the system folders, but before PATH) — the
  existing precedent `src/pack3.cpp:654` (`RefreshAvailability` for the
  7-Zip/RAR consoles) uses `SearchPathW(NULL, name, L".exe", …)`.
- The **process current directory of Tandem Commander is not stable**: the
  core sets it to a panel's folder around operations (`SalSetCurrentDirectoryU8`,
  87 `SetCurrentDirectory*` sites, e.g. `src/fileswn6.cpp`, `src/salamdr3.cpp`)
  and back to System32 (`SetCurrentDirectoryToSystem`, `src/salamdr3.cpp:1005`).
  A git worker thread runs concurrently, so at the moment it starts git the
  current directory may be **the folder the user is browsing** — e.g. a
  download folder that contains a planted `git.exe`. A bare-name launch or a
  `SearchPathW(NULL, …)` lookup is therefore a binary-planting hole.
- Relative PATH entries (`.`, `bin`) are resolved against the current
  directory — the same hole through PATH.
- `cmd.exe`'s `where` honours `PATHEXT` (`.COM;.EXE;.BAT;.CMD;…`): a `git.cmd`
  or `git.bat` earlier on PATH is "git" to a console user. A batch file cannot
  be started by `CreateProcessW` without `cmd.exe /c`, whose quoting rules
  differ from argv rules (the "BatBadBut" class, CVE-2024-24576 in Rust):
  arguments with `&|<>^%"` become command injection.

**A stale PATH.** A program keeps the environment block it was started with.
Tandem Commander already handles this in the core: on `WM_SETTINGCHANGE`
with `lParam == "Environment"` (`src/mainwnd3.cpp:2072`) it calls
`RegenEnvironmentVariables()` (`src/salamdr7.cpp:162`) — the undocumented
`shell32!RegenerateUserEnvironment` plus re-adding the variables only the
launcher passed (feature 445, `src/common/salenvdiff.h`) — when
`Configuration.ReloadEnvVariables` is on (default TRUE,
`src/dialogs4.cpp:309`). Git for Windows' installer (Inno Setup,
`ChangesEnvironment`) and winget broadcast that message, so normally the
plug-in (same process) sees the new PATH. It does not when: the option is
off; the installer ran elevated in another session or did not broadcast; a
portable git was added by the user editing PATH in a tool that does not
broadcast; the broadcast came while the program was hung. The documented way
to read the current registry environment is
`CreateEnvironmentBlock(userToken, FALSE)` (userenv.dll), which builds the
user's environment from the registry (system + user + volatile variables)
without touching the process.

**What happens when git is missing**: `CreateProcessW` fails with
`ERROR_FILE_NOT_FOUND` (2) / `ERROR_PATH_NOT_FOUND` (3) — the same pattern
`PackRunArchiver` turns into `IDS_PACKERR_EXEMISSING` (`src/pack3.cpp:1678`).
With an explicit search the plug-in knows *before* starting anything and can
explain (not installed / installed but not on PATH / found but too old /
found but not runnable).

### F3. Minimum git version and what each version gates

Parse `git version` output: `git version 2.51.1.windows.1` (Git for Windows),
`git version 2.47.0.vfs.0.0` (Microsoft's VFS fork), `git version 2.39.3
(Apple Git-145)` (not Windows, but the parser should accept a trailing
suffix). Rule: prefix `git version `, then `major.minor[.patch]` digits, then
an optional `.windows.N` / `.vfs.…` / ` (…)` suffix — a pure parser with
saltests.

| Feature the plug-in wants | Git version |
|---|---|
| `status --porcelain=v2` (`1`/`2`/`u`/`?`/`!` records, `# branch.*` headers) | 2.11 |
| `--no-optional-locks` / `GIT_OPTIONAL_LOCKS=0` | 2.15 |
| `git switch` / `git restore` | 2.23 |
| `--end-of-options` | 2.24 |
| `--pathspec-from-file` + `--pathspec-file-nul` (reset, commit: 2.25; add, checkout, restore, rm, stash push: 2.26) | 2.25/2.26 |
| `GIT_CONFIG_COUNT` / `GIT_CONFIG_KEY_n` / `GIT_CONFIG_VALUE_n` (config through the environment, no command-line quoting) | 2.31 |
| `status --porcelain=v2 --show-stash` → `# stash <N>` header ([2.35.0 release notes](https://code.googlesource.com/git/+/HEAD/Documentation/RelNotes/2.35.0.txt)) | 2.35 |
| `safe.directory` (the "dubious ownership" check, CVE-2022-24765) | 2.35.2 |
| `worktree list --porcelain -z` | 2.36 |
| built-in `core.fsmonitor=true` on Windows | 2.37 |
| `merge-tree --write-tree` (conflict prediction without touching the tree) | 2.38 |
| `for-each-ref --format=%(ahead-behind:<ref>)` | 2.41 |
| `--no-lazy-fetch` (partial clone: never contact the server from a read) | 2.44 (to be verified) |
| fixes of the clone-time RCE classes (CVE-2024-32002 and friends) | 2.45.1 |
| fixes of CVE-2025-48384/48385/48386 etc. (9 CVEs, [Git for Windows 2.50.1, 2025-07-08](https://groups.google.com/g/git-packagers/c/tVQAefhrbW0); backports 2.43.7, 2.44.4, 2.45.4, 2.46.4, 2.47.3, 2.48.2, 2.49.1) | 2.50.1 |

Git for Windows 2.41 was released in June 2023; Git for Windows has a built-in
update notifier, so most installations are recent. 2.41 is the lowest version
that gives every machine format this plug-in needs in one process per
question (porcelain v2 with stash count, NUL-separated pathspec files,
ahead/behind for all branches).

### F4. How a git process is started (invocation)

**Window and console.** git is a console program. `CREATE_NO_WINDOW` gives it
a console **without a window**, and children (sh.exe running hooks, ssh,
git-lfs, credential helpers that are console programs) inherit that hidden
console — no flashing windows. `DETACHED_PROCESS` is the wrong choice: git has
no console, and every console child then **creates its own visible console
window**. `PackRunArchiver` uses `CREATE_NEW_CONSOLE` + `SW_HIDE` for
listings (`src/pack3.cpp:1620`), equivalent for the direct process.

**Handles.** `bInheritHandles=TRUE` inherits **every inheritable handle of the
whole Tandem Commander process**, including pipe ends another thread (another
git job, a plug-in, an archiver run) is using at that moment. The classic
failure: git A inherits git B's stdout write end, so B's reader never sees
end-of-file until A exits — a hang that appears only under concurrency. The
fix is `STARTUPINFOEXW` + `PROC_THREAD_ATTRIBUTE_HANDLE_LIST` listing exactly
the three standard handles (`EXTENDED_STARTUPINFO_PRESENT`). The pack code is
safe only because it runs modally.

**Pipes.** stdout and stderr must be drained concurrently (separate threads or
overlapped named pipes — anonymous pipes do not support overlapped I/O);
otherwise git blocks writing a full stderr pipe (64 KB) while the plug-in
waits on stdout. stdin is either `NUL` (git or a hook that asks reads EOF and
fails instead of hanging — the same idea as `src/pack3.cpp:1616`) or a pipe
the plug-in writes and closes (commit message, pathspec list).

**Start sequence.** `CREATE_SUSPENDED` → `AssignProcessToJobObject` →
`ResumeThread` (as `src/pack3.cpp:1592/1684/1690`), so no grandchild escapes
the job. `CREATE_UNICODE_ENVIRONMENT` with an explicit wide environment block.

**The command line.** `CreateProcessW` takes one string; git (MinGW CRT)
splits it with the Microsoft argv rules: backslashes are literal except
before a `"`; `2n` backslashes + `"` → `n` backslashes and a quote toggle;
`2n+1` backslashes + `"` → `n` backslashes and a literal `"`. A quoted path
ending in a backslash (`"C:\dir\"`) swallows the closing quote — the classic
trap. One pure quoting function (with saltests) for every argument. The
command line is limited to **32,767 characters** — this repository's tracked
paths total **615,429 bytes**, so "stage all selected" with paths on the
command line fails even on a modest repository. The current directory given
to `CreateProcessW` must be shorter than `MAX_PATH` (Windows refuses longer
ones for every program — recorded by feature 071 in
`specs/FEATURE-HISTORY.md` line ~246); `git -C <path>` passes the repository
path as an argument instead.

**The environment git sees** (measured, F1 machine). Started from a *clean*
environment, Git for Windows itself adds `HOME`, `LC_CTYPE=C.UTF-8`,
`MSYSTEM=MINGW64`, `PLINK_PROTOCOL=ssh`, `TERM=xterm-256color` for its
children, and `git var GIT_EDITOR` resolves to **`vi`**, `GIT_PAGER` to
`less`. It does **not** set `SSH_ASKPASS` or `DISPLAY`. The same commands run
from this agent's shell (started through Git Bash) inherited
`SSH_ASKPASS=C:/Program Files/Git/mingw64/bin/git-askpass.exe`,
`DISPLAY=needs-to-be-defined`, `GIT_EDITOR=true`, `GIT_TERMINAL_PROMPT=0`,
`LANG=cs_CZ.UTF-8`. **What git does depends on how Tandem Commander was
started** (Start menu vs a Git Bash prompt vs a script that set `GIT_DIR`).
Inherited `GIT_DIR`, `GIT_WORK_TREE`, `GIT_INDEX_FILE`, `GIT_OBJECT_DIRECTORY`,
`GIT_ALTERNATE_OBJECT_DIRECTORIES`, `GIT_CONFIG*`, `GIT_NAMESPACE`,
`GIT_CEILING_DIRECTORIES`, `GIT_EXTERNAL_DIFF`, `GIT_SSH*`, `GIT_TRACE*`,
`GIT_LITERAL_PATHSPECS`, `GIT_*_PATHSPECS` would silently redirect every
command to another repository or change its semantics — e.g. Tandem
Commander started from a git hook or from an IDE task inherits `GIT_DIR`.

**Locale.** Git for Windows 2.51 ships **no message catalogues**
(`mingw64\share\locale` does not exist): messages were English with
`LANG` unset, `cs_CZ.UTF-8` and `de_DE.UTF-8` (measured). Another build of
git (MSYS2, a future Git for Windows) may translate them. Progress labels
("Receiving objects") and the few error texts the plug-in must recognise are
English only when `LC_ALL`/`LANGUAGE` force it.

**User configuration that breaks machine output** (each documented in
`git-config(1)`): `color.ui=always` / `color.*` (ANSI escapes in output),
`log.showSignature=true` (gpg text inside `log` output), `diff.noprefix` /
`diff.mnemonicPrefix` (patch headers without `a/` `b/`), `diff.relative`
(paths relative to the current folder), `diff.external` and textconv drivers
(an external program's output instead of a patch), `diff.renames` (rename
detection on/off), `diff.submodule`, `status.showUntrackedFiles=no` (untracked
files disappear), `status.relativePaths`, `core.quotepath` (octal-quoted
non-ASCII names in messages; `-z` output is never quoted), `log.follow`,
`format.pretty` (overridden by `--format`), `core.abbrev` (overridden by full
hashes), `commit.cleanup`, `core.commentChar`, `advice.*`, `pager.*`. Each
parsed command must neutralise the ones that touch its output:
`--no-color`, `--no-show-signature`, `--no-ext-diff`, `--no-textconv`
(patch parsing), `--src-prefix=a/ --dst-prefix=b/`, `--no-relative`,
`-uall`/`-unormal` explicitly, `-c core.quotepath=false`, and `-c
color.ui=false` for commands without `--no-color`.

**Paths are pathspecs.** Every path given to git is a *pathspec*: a name
containing `*`, `?`, `[` is a glob, and a name starting with `:` is magic
(`:(exclude)…`, `:!x`). Staging `a[1].txt` stages `a1.txt` too. Remedies:
`--literal-pathspecs` (also exported to child git processes as
`GIT_LITERAL_PATHSPECS=1`, which may break a user's hook) or per-path magic
`:(top,literal)<path>` (root-relative and literal, independent of the current
directory). File names may start with `-` — always end options with `--`;
revisions after `--end-of-options`.

**Pathspec files.** `--pathspec-from-file=- --pathspec-file-nul` reads the
NUL-separated list from stdin: no length limit, no quoting, and **bytes are
passed exactly** — which matters because a path recorded on Linux may not be
valid UTF-8 and cannot be represented in a UTF-16 command line at all.

**Commit message.** `git commit -F -` (message on stdin) or `-F <file>`; with
`-F` the default cleanup is `whitespace` (keeps lines starting with `#`)
unless the user configured `commit.cleanup`; `--cleanup=verbatim` keeps
everything. No BOM (git keeps a BOM as part of the subject). A message is
never passed with `-m` (quoting, length, newlines).

**Editors and pagers.** Any command that may open an editor (`commit`
without `-m/-F`, `merge` without `--no-edit`, `rebase -i`, `tag -a` without
`-m`, `revert`, `cherry-pick -e`, `notes`) would start `vi` in the hidden
console and hang forever. `GIT_EDITOR=true` (accept the prepared message) or
a deliberate editor helper; `GIT_SEQUENCE_EDITOR` for interactive rebase
(the plug-in writes the todo list itself); `GIT_PAGER=cat` / `--no-pager`
(git does not page when stdout is a pipe, but `core.pager` with `!` commands
in a malicious config is a vector — see F10).

**Encoding into and out of git.** Git for Windows converts its wide argv to
UTF-8 (`wmain`), stores index paths as UTF-8 and prints them as raw bytes.
Commit messages are bytes in the commit's `encoding` header (default UTF-8);
`log` re-encodes to `i18n.logOutputEncoding` (default: the commit encoding,
normally UTF-8) — passing `-c i18n.logOutputEncoding=UTF-8` makes the output
encoding explicit, but a commit recorded with a wrong header or raw Latin-1
bytes still yields invalid UTF-8. Author names, ref names (refs are
file names: UTF-8 on Windows), stash messages: bytes. File **contents** in a
patch are whatever the file contains (UTF-16 files look binary to git unless
the `working-tree-encoding` attribute is set). The project rule
(`CLAUDE.md` *Text and names*, feature 066) is UTF-8, precisely **WTF-8**
inside the core (`SalWToU8`/`SalU8ToW`): a Windows file name with an unpaired
surrogate has a WTF-8 form but no UTF-8 form. How Git for Windows converts
such a name (refuse, U+FFFD, or WTF-8) is **not measured** here (it needs a
test file — a probe owed by the implementation).

### F5. Credentials, prompts and signing

- **HTTPS**: Git for Windows ships **Git Credential Manager** (GCM,
  `mingw64\bin\git-credential-manager.exe`) and configures it as the credential
  helper. GCM shows its own GUI (account picker, browser OAuth, device code,
  PAT entry). [GCM's environment documentation](https://github.com/git-ecosystem/git-credential-manager/blob/main/docs/environment.md)
  defines **`GCM_MODAL_PARENTHWND`** — "the parent window handle (HWND) for
  modal dialogs on Windows", intended for applications that call git — and
  `GCM_INTERACTIVE` (`0` = never prompt, fail instead) and `GCM_GUI_PROMPT`.
  With `GIT_TERMINAL_PROMPT=0`, git itself never asks for a user name or
  password on the (hidden) console: it fails with "could not read Username …:
  terminal prompts disabled" — the desired outcome when no helper is
  configured.
- **SSH**: git runs `ssh` (Git for Windows' `usr\bin\ssh.exe` by default, or
  Windows OpenSSH `C:\Windows\System32\OpenSSH\ssh.exe` when the user set
  `core.sshCommand`/`GIT_SSH`, or PuTTY `plink` with `GIT_SSH_VARIANT`). Both
  copies exist on this machine. Without a terminal, ssh asks through
  `SSH_ASKPASS` when it is set (OpenSSH ≥ 8.4 also needs
  `SSH_ASKPASS_REQUIRE=prefer|force` when `DISPLAY` is unset); otherwise a key
  passphrase prompt fails ("Permission denied (publickey)") and a **new host
  key** fails ("Host key verification failed."). Git for Windows ships a GUI
  askpass, `mingw64\bin\git-askpass.exe` (and `git-askyesno.exe`), but — as
  measured in F4 — **does not point `SSH_ASKPASS` at it** for a program that
  starts git outside Git Bash. ssh uses the askpass program also for the
  host-key question ("Are you sure you want to continue connecting
  (yes/no/[fingerprint])?"); the user must type `yes` into a text box. The
  agent differs too: Windows OpenSSH talks to the Windows `ssh-agent` service,
  Git for Windows' ssh does not; Pageant needs plink or a socket bridge.
- **`GIT_ASKPASS` / `core.askPass`**: git asks this program for HTTPS user
  name/password when no credential helper answers. With GCM present it is
  rarely reached.
- **Commit signing**: `commit.gpgsign=true` makes `commit`, `merge`, `tag -s`,
  `rebase`, `cherry-pick` run `gpg.program`. Git for Windows' bundled gpg uses
  a terminal pinentry → in a GUI-started git it fails ("gpg: signing failed:
  Inappropriate ioctl for device" / "No pinentry"). Users of GUI clients point
  `gpg.program` at Gpg4win (pinentry-w32 GUI). SSH signing (`gpg.format=ssh`)
  runs `ssh-keygen -Y sign` and needs the agent or askpass. X.509 (`gpgsm`)
  similar. The plug-in can only explain these failures.
- **Never storing secrets**: nothing in git's protocol requires the plug-in to
  see a secret if GCM / ssh-agent / askpass handle the prompts. A password
  embedded in a remote URL (`https://user:pass@host/…`) must not reach the
  plug-in's history or logs (project rule, `salurlpwd.*`, feature 085).

### F6. Machine formats and parsers

**`git status --porcelain=v2 -z --branch --show-stash [-uall|-unormal|-uno]
[--ignored=matching]`** (git-status(1) "Porcelain Format Version 2"):
- headers `# branch.oid <sha>|(initial)`, `# branch.head <name>|(detached)`,
  `# branch.upstream <ref>`, `# branch.ab +<ahead> -<behind>` (only with an
  upstream; absent when the upstream ref is gone), `# stash <n>` (2.35, only
  when non-zero). Measured: this branch has no upstream — only the first two.
- `1 <XY> <sub> <mH> <mI> <mW> <hH> <hI> <path>` ordinary change; `XY` =
  index/worktree status (`.` unchanged, `M A D R C T U`); `<sub>` = `N...` or
  `S<c><m><u>` (submodule: commit changed / tracked changes / untracked);
  modes octal (`100644`, `100755`, `120000` link, `160000` gitlink).
- `2 <XY> <sub> <mH> <mI> <mW> <hH> <hI> <X><score> <path>\0<origPath>` rename
  or copy (with `-z` the original path is the *next* NUL field).
- `u <XY> <sub> <m1> <m2> <m3> <mW> <h1> <h2> <h3> <path>` unmerged; `XY` ∈
  `DD AU UD UA DU AA UU`.
- `? <path>` untracked, `! <path>` ignored.
- Paths are relative to the **repository root** when run from the root;
  `-z` → no quoting, raw bytes.

**History**: `log -z --format=<fields NUL-terminated>` — with `-z` each record
ends with an extra NUL. `%H` full hash, `%P` parents (space-separated, empty
for a root and for a **shallow boundary** commit), `%an %ae %at` author,
`%cn %ce %ct` committer, `%D` decorations (but ref badges are better built
from one `for-each-ref` map so that all views agree), `%s` subject, `%B` raw
body, `%G?` signature status (expensive — runs gpg per commit; never in the
list query). Ordering: `--topo-order` (children before parents, branches not
interleaved — what a graph needs), `--date-order` (SourceTree's "Date Order"),
`--author-date-order`. Refs: `--branches --remotes --tags HEAD` instead of
`--all` (F1). With a commit-graph git streams the first commits quickly even
with `--topo-order`; without one, `--topo-order` must walk all reachable
commits before printing the first — on very large repositories that is
seconds.

**Refs**: `for-each-ref` (no `-z` option is used here: `%00` separates the
fields and a newline ends each record — ref names cannot contain NUL or
newline, but `%(subject)` must be the last field or be avoided) with
`%(refname)`, `%(objectname)`, `%(objecttype)`, `%(*objectname)` (peeled tag
target), `%(HEAD)`, `%(upstream)`, `%(upstream:track,nobracket)` ("ahead 2,
behind 1" / "gone"), `%(push)`, `%(committerdate:unix)`, `%(subject)`,
`%(worktreepath)` (branch checked out in another worktree — must not be
deleted/checked out), `%(ahead-behind:<ref>)` (`<ahead> <behind>`).

**Changes of a commit / diff**: `--raw -z --no-abbrev -M [-C]`:
`:<srcmode> <dstmode> <srcsha> <dstsha> <status>[score]\0<path>\0[<path2>\0]`
(status `A C D M R T U X`; `T` = type change, e.g. file ↔ symlink; mode
`160000` = submodule; `000000` + zero hash = absent side). `--numstat -z`
gives `added\tdeleted\t` per file, `-\t-\t` for **binary**. For merges:
`--first-parent` or `-m` or `--cc`/`--diff-merges=…` (git 2.31+) — SourceTree
shows a merge's changes against the first parent. Patch (`-p`): headers
`diff --git a/… b/…`, `old mode`/`new mode`, `new file mode`, `deleted file
mode`, `similarity index`, `rename from/to`, `copy from/to`, `index
<a>..<b> <mode>`, `Binary files … differ`, `\ No newline at end of file`,
`Subproject commit <sha>` (submodule), hunks `@@ -a,b +c,d @@ <context>`.
`--submodule=short|log|diff`. Large diffs: `core.bigFileThreshold` affects
packing, not diff — the plug-in must cap what it loads.

**Other**: `stash list -z --format=%gd%x00%H%x00%gs` ; `worktree list
--porcelain -z` (2.36); `rev-parse --show-toplevel` (forward slashes:
`D:/Projects/…`, UNC as `//server/share/…`), `--git-dir`, `--git-common-dir`,
`--git-path MERGE_HEAD` (resolves per-worktree files),
`--is-inside-work-tree`, `--is-bare-repository`, `--is-shallow-repository`,
`--show-superproject-working-tree`; `ls-files -z --stage`, `ls-files -z
':(attr:filter=lfs)'` (LFS-tracked files without running LFS);
`check-attr -z --stdin`; `cat-file --batch` (contents of many blobs through
one process); `config -z --list --show-origin --show-scope`.

**Progress** (with `--progress`, stderr, even when not a terminal): updates
end with `\r`, a finished phase with `\n`, e.g.
`Receiving objects:  45% (1234/2742), 1.20 MiB | 2.40 MiB/s\r`,
`Resolving deltas: 100% (812/812), done.\n`, `Updating files:  12% (…)\r`;
lines from the server are prefixed `remote: ` (counting/compressing on the
server, and free text such as pull-request links — **untrusted text**, may
contain control characters); LFS adds `Filtering content: …`,
`Downloading LFS objects: …`, `Uploading LFS objects: …` (see F13).

**Exit codes**: 0 success; 1 "not done / differences / conflicts" (`merge`
with conflicts, `commit` with nothing to commit, `diff --exit-code`,
`pull` with conflicts); 128 fatal (not a repository, dubious ownership, lock
exists, auth failure); 129 usage error. Warnings arrive on stderr with exit 0
(F1).

**Errors the plug-in must recognise** (English texts, F4): "detected dubious
ownership in repository at '<p>'", "Unable to create '<p>/index.lock': File
exists. Another git process seems to be running…", "Authentication failed",
"Permission denied (publickey)", "Host key verification failed.", "could not
read Username … terminal prompts disabled", "! [rejected] … (non-fast-forward)
/ (fetch first)", "refusing to merge unrelated histories", "Your local changes
to the following files would be overwritten by …", "Filename too long",
"git-lfs filter-process: git-lfs: command not found", "This repository is
configured for Git LFS but 'git-lfs' was not found on your path", "GH008: Your
push referenced at least N unknown Git LFS objects", "gpg failed to sign the
data", "does not have any commits yet".

The project's convention (`CLAUDE.md` *Working method*: "Put pure decisions in
a header under `src/common/` with `saltests` checks") fits all of these.
Plug-ins cannot compile a `.cpp` from `src/common` — shared rules for them are
**header-only** (`CLAUDE.md`, *Plugins and shared engines*).

### F7. Long operations: progress, cancellation, timeouts

- **Job object.** `PackRunArchiver` (`src/pack3.cpp:1642–1690`, feature 084)
  puts the archiver in a job with `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` and
  `TerminateJobObject`s on Cancel. For git the tree is: (shim) → git → git
  sub-commands (`git-remote-https`, `index-pack`, `fetch-pack`) → ssh /
  git-credential-manager → git-lfs → hooks (`sh.exe` → node/python…). Killing
  the job stops all of them. **Trap**: GCM opens the system browser for OAuth;
  a browser *started* by GCM is a member of the job and `KILL_ON_JOB_CLOSE`
  would close it — including the user's other tabs — when the plug-in closes
  the job handle after a normal end. (If the browser is already running, the
  URL is handed to the running instance and nothing happens.) To be measured;
  the safe design closes the job handle without the kill flag and calls
  `TerminateJobObject` only on an explicit cancel.
- **Hard kill leaves locks.** `TerminateProcess` runs no cleanup: an
  interrupted write leaves `.git/index.lock`, `.git/HEAD.lock`,
  `refs/heads/<b>.lock`, `.git/shallow.lock`, `packed-refs.lock`; a killed
  fetch may leave `objects/pack/tmp_pack_*`. Git removes its lock files in
  `atexit` handlers, which run on a normal exit — Git for Windows' own
  Ctrl+C handling for child processes injects a thread that calls
  `ExitProcess` so those handlers run (`compat/win32/exit-process.h`, to be
  verified against the current source). A gentle cancel (Ctrl+Break to the
  process group, or the same injection) followed by a hard kill after a grace
  period is possible but needs a probe.
- **What is safe to cancel**: reads (always); `fetch`, `clone` (delete the
  partial folder only if the plug-in created it), `push` (the remote either
  received the ref update or not), `lfs fetch/pull`. Risky: `checkout`,
  `merge`, `rebase`, `stash`, `commit` with a slow hook (the hook can be
  killed; git then aborts the commit cleanly because the hook "failed").
- **Timeouts**: network operations have no natural upper bound (a 20 GB LFS
  pull); git has `http.lowSpeedLimit`/`http.lowSpeedTime` and ssh
  `ServerAliveInterval`. A fixed timeout would kill legitimate work; a
  "still running — Cancel" affordance after N seconds does not.
- **`index.lock` contention**. Other tools read and write the same repository:
  VS Code's Git extension (periodic `status`), Visual Studio, Rider/IntelliJ,
  TortoiseGit's cache, SourceTree, the backlog app and loop of this project
  (side worktree, `git update-ref` compare-and-swap — feature 371), git
  maintenance tasks. `git status` *without* `--no-optional-locks` takes
  `index.lock` opportunistically to write a refreshed index — one more source
  of collisions; a write command that finds the lock fails at once with exit
  128 and the "Another git process seems to be running" text.
- **Concurrency inside git**: two writers in one repository serialise only
  through lock files (the second fails); readers never lock
  (`--no-optional-locks`); ref transactions are atomic per ref. Worktrees
  share refs/objects (common dir) but have their own index/HEAD.

### F8. Repository states and how to detect them

| State | Detection (no text parsing) |
|---|---|
| not a repository / inside `.git` | `rev-parse --is-inside-work-tree` exit 128 / `false`; walk-up search for `.git` (dir or file) |
| bare repository | `rev-parse --is-bare-repository` = `true` (no work tree: File Status, stage, checkout unavailable) |
| linked worktree | `.git` is a **file** `gitdir: <path>`; `--git-dir` ≠ `--git-common-dir`; per-worktree state files in `--git-dir`, refs/objects/config in `--git-common-dir` |
| submodule | `.git` file pointing into the superproject's `.git/modules/…`; `--show-superproject-working-tree` non-empty; status `S…` field |
| unborn branch (fresh `git init`) | `# branch.oid (initial)`; `rev-parse HEAD` fails; `log` fails "does not have any commits yet" (exit 128) |
| detached HEAD | `# branch.head (detached)` |
| merge in progress | `<git-dir>/MERGE_HEAD` (+ `MERGE_MSG`, `AUTO_MERGE`) |
| rebase (merge backend / interactive) | `<git-dir>/rebase-merge/` (`interactive` file, `head-name`, `onto`, `msgnum`/`end`) |
| rebase (apply backend) / `git am` | `<git-dir>/rebase-apply/` (`applying` → am) |
| cherry-pick / revert | `CHERRY_PICK_HEAD` / `REVERT_HEAD`; multi-commit: `<git-dir>/sequencer/` |
| bisect | `<git-dir>/BISECT_LOG` (+ `BISECT_START`) |
| conflicts | porcelain v2 `u` records |
| shallow | `rev-parse --is-shallow-repository`; `<git-dir>/shallow` lists boundary commits (they appear with no parents in `%P`) |
| partial clone | `remote.<r>.promisor=true`, `remote.<r>.partialclonefilter`; reads of missing blobs **contact the server** (lazy fetch) unless `--no-lazy-fetch` |
| sparse checkout | `core.sparseCheckout=true`, `<git-dir>/info/sparse-checkout`; `git sparse-checkout list` |
| `core.fsmonitor` / untracked cache / `feature.manyFiles` | `config --get`; respected as configured |
| line-ending normalisation | `core.autocrlf`, `core.eol`, `.gitattributes text/eol` — the CRLF warnings of F1 |
| `core.longpaths` | `config --get core.longpaths`; without it, paths ≥ 260 fail with "Filename too long" on checkout/add |
| hooks | `core.hooksPath` or `<common-dir>/hooks/*` without `.sample`; output of pre-commit / commit-msg / pre-push goes to stderr/stdout |
| dubious ownership | every command exits 128 with the F6 text; on Windows typical for other drives, network shares, `\\wsl.localhost\…` (this maintainer's global config holds three `safe.directory` entries for WSL paths, one in the `%(prefix)///wsl.localhost/…` form) and folders created by an elevated process or another account |

`safe.directory` is honoured only in *protected* configuration (system,
global, **command line**): `-c safe.directory=<path>` on one command works
for that command and does not persist.

### F9. Long paths, `-C`, and the path git reports

- `rev-parse --show-toplevel` prints forward slashes and may resolve the path
  differently from the panel's path: a mapped drive or `subst` drive may come
  back as its target, a junction as its target (Git for Windows uses
  `GetFinalPathNameByHandle` for real paths in some code paths). The plug-in
  must compare repository identity by its own rules (`salsamefile.h`,
  features 103/106/107/119), not by string.
- Paths ≥ `MAX_PATH`: Tandem Commander supports them (rule "A path or name is
  never cut", features 097/098/101/088). git needs `core.longpaths=true` for
  work-tree files beyond 260; the starting directory of `CreateProcessW` is
  limited to `MAX_PATH` (F4) — `git -C` avoids it.

### F10. Security of running git in a repository the user did not create

Repository-local configuration (`.git/config`, and files it includes) can name
programs that git runs **during ordinary reads**:

| Key | When it runs |
|---|---|
| `core.fsmonitor` (a command, not `true`/`false`) | every `status`, `diff`, `add` — reads |
| `filter.<d>.clean` / `.process` (with a matching `.gitattributes`) | `status`/`diff` of racily-clean or modified files — reads |
| `diff.external`, `diff.<d>.command`, `diff.<d>.textconv` | `diff`/`show`/`log -p` — reads |
| `core.pager`, `pager.<cmd>` | only when paging (not with pipes) |
| `core.sshCommand`, `core.gitProxy`, `remote.<r>.uploadpack/receivepack`, `credential.helper`, `core.askPass` | fetch/pull/push |
| `core.editor`, `sequence.editor`, `gpg.program`, `gpg.ssh.program`, `merge.<d>.driver` | commit, rebase, merge |
| `core.hooksPath` + hooks in `<common-dir>/hooks` | commit, checkout, merge, rebase, push, (post-checkout after clone) |
| `include.path`, `includeIf.*.path` | pull other files into the configuration |
| `alias.*` with `!` | only when invoked by name |

A repository obtained by `git clone` is safe from these (the clone writes its
own `.git/config`; hooks and config are never transferred) — but clone itself
had RCE bugs (F3). The dangerous case is a **`.git` folder that arrived as
files**: an extracted archive, a USB stick, a network share another user can
write, a repository in a shared folder. Git for Windows' `safe.directory`
check blocks only the case where the **owner differs** — an archive the user
extracted is owned by the user and is fully trusted by git. Tandem Commander
users browse untrusted folders all day (archives are opened and extracted by
the program itself). Reading `.git/config` (`git config --local -z --list`)
executes nothing (except that `include.path` reads further files).

### F11. Change detection

- `ReadDirectoryChangesW` recursive on the work-tree root sees work-tree and
  (for a normal repository) `.git` changes. Precedent in the tree:
  `src/plugins/mdview/viewer.cpp:887–917` (overlapped RDCW on a viewer
  thread); the core's panel monitoring uses `FindFirstChangeNotification`
  (`src/snooper.cpp`). A linked worktree or a submodule keeps its git
  directory elsewhere (`gitdir:` file, `--git-common-dir`) — two more watches.
- Noise sources: build output inside the work tree (this repository's
  `build\`, `node_modules`), IDE caches, `.git/objects/**` during fetch/gc,
  `.git/lfs/**`, `*.lock` create/delete pairs. Ignored files cannot be filtered
  cheaply without asking git (`check-ignore --stdin -z`), so the robust plan is:
  any event → debounce → one `status`.
- **Feedback loop**: a `status` without `--no-optional-locks` may rewrite
  `.git/index` → an event → another `status`. With
  `--no-optional-locks` reads write nothing.
- The plug-in's own write operations produce bursts of events; it refreshes
  after each write anyway.
- Buffer overflow (`ERROR_NOTIFY_ENUM_DIR`, or 0 bytes returned) → full
  refresh. Network shares: notifications work on SMB when the server supports
  them, with a 64 KB buffer limit; **WSL 9P shares give no notifications**
  (feature 372, `specs/FEATURE-HISTORY.md` ~5761), unreachable servers stall
  calls (feature 372 used a worker + generation number + 10 s abandon).
- Relevant `.git` files for "refs/HEAD changed" vs "index changed":
  `HEAD`, `index`, `packed-refs`, `refs/**`, `FETCH_HEAD`, `ORIG_HEAD`,
  `MERGE_HEAD`, `rebase-*`, `CHERRY_PICK_HEAD`, `REVERT_HEAD`, `sequencer/`,
  `logs/refs/stash` (stash changes), `config` (remotes/upstreams changed),
  `shallow`.

### F12. Git LFS — detection, missing LFS, install, hooks

- **Detection**: `git lfs version` → `git-lfs/3.7.1 (GitHub; windows amd64;
  go 1.25.1; git b84b3384)`; when LFS is absent: "git: 'lfs' is not a git
  command. See 'git --help'." (exit 1). git finds `git-lfs` through *its* PATH
  (the `cmd` shim adds `mingw64\bin`, where Git for Windows' bundled LFS
  lives); a separately installed git-lfs must be on the PATH of the child
  environment (stale PATH again, F2). `git lfs env` (344 ms) prints the LFS
  endpoint(s), storage dirs, `ConcurrentTransfers=8`, access modes
  (`AccessDownload=none` until a server answered), and the filter config.
- **Does the repository use LFS?** `git ls-files -z ':(attr:filter=lfs)'`
  (no LFS process needed), `.gitattributes` lines with `filter=lfs`,
  `.lfsconfig` (LFS endpoint overrides, versioned in the repository),
  `<git-dir>/lfs/`.
- **Global configuration on this machine**: the Git for Windows installer's
  *Git LFS* component writes `filter.lfs.clean/smudge/process` and
  `filter.lfs.required=true` into the **system** gitconfig (measured); the
  user's global `~/.gitconfig` has the same four lines (written by an earlier
  `git lfs install`). So on a typical Windows machine LFS works without the
  plug-in ever running `git lfs install`.
- **`git lfs install`** writes the four filter keys into `~/.gitconfig`
  (global; `--system`, `--local`, `--worktree` variants; `--skip-smudge`;
  `--skip-repo`) and, when run inside a repository, installs the hooks
  `pre-push`, `post-checkout`, `post-commit`, `post-merge` there. `git lfs
  update` installs or updates only the hooks; with an existing foreign hook
  (husky, pre-commit framework, `core.hooksPath`) it refuses and `--manual`
  prints what to add.
- **Hooks matter**: `pre-push` uploads LFS objects before the push (without it
  the server receives pointers to objects it does not have — GitHub rejects
  with "GH008: Your push referenced at least N unknown Git LFS objects");
  `post-checkout`/`post-commit`/`post-merge` keep **lockable** files read-only.
- **LFS absent but the repository uses it**:
  - with `filter.lfs.required=true` configured (system/global) and no
    `git-lfs` binary: checkout/clone/pull and some `status` runs fail with
    "git-lfs filter-process: git-lfs: command not found" followed by
    "fatal: the remote end hung up unexpectedly" / "external filter … failed";
  - with no filter configured at all: checkout succeeds and the work tree holds
    **pointer files** (`version https://git-lfs.github.com/spec/v1` /
    `oid sha256:<64 hex>` / `size <n>`) — silently wrong content;
  - push with an installed hook but no binary: "This repository is configured
    for Git LFS but 'git-lfs' was not found on your path. If you no longer
    wish to use Git LFS, remove this hook by deleting the 'pre-push' file in
    the hooks directory (set by 'core.hookspath'; usually '.git/hooks')."
    ([examples](https://support.atlassian.com/bitbucket-cloud/kb/pipelines-failing-with-this-repository-is-configured-for-git-lfs-but-git-lfs-was-not-found-on-your-path)).

### F13. Git LFS — the operations

- **track / untrack**: `git lfs track "<pattern>"` edits `.gitattributes`
  (`<pattern> filter=lfs diff=lfs merge=lfs -text`), `--lockable` adds
  `lockable`; `git lfs track` without arguments lists patterns (and their
  source file); `git lfs untrack`. Tracking a pattern does **not** convert
  files already committed (that is `git lfs migrate import`, which rewrites
  history — out of scope for MVP).
- **ls-files** ([doc](https://github.com/git-lfs/git-lfs/blob/main/docs/man/git-lfs-ls-files.adoc)):
  `<oid10> * <path>` = content present, `<oid10> - <path>` = **pointer only**;
  `-l` full OID, `-s` size, `-a` all history, `--deleted`, `-I/-X`,
  `-n` names, `-j/--json` (JSON for tools). 1 s on this repository with no
  LFS files.
- **fetch / pull / checkout / prune**: `git lfs fetch [--recent] [--all]
  [-I/-X]`, `git lfs pull` (= fetch + checkout), `git lfs checkout` (replace
  pointers by content already downloaded), `git lfs prune` (delete old local
  objects; `PruneOffsetDays=3`, `--verify-remote`), `git lfs fsck`,
  `git lfs status` (what would be pushed / committed as LFS).
  `lfs.fetchinclude`/`lfs.fetchexclude` limit downloads.
- **`GIT_LFS_SKIP_SMUDGE=1`** ([git-lfs-config](https://github.com/git-lfs/git-lfs/blob/main/docs/man/git-lfs-config.adoc)):
  checkout/clone leave pointers; a following `git lfs pull` downloads in one
  batch with its own progress — the recommended way to clone large LFS
  repositories (the old `git lfs clone` is deprecated).
- **Locks**: `git lfs locks [--json] [--verify] [--path] [--id] [--local]`,
  `git lfs lock [--json] <path>`, `git lfs unlock [--force] <path>|--id <n>`.
  Lockable files (attribute `lockable`) are made **read-only** in the work
  tree unless the user holds the lock (`lfs.setlockablereadonly`, default
  true). `lfs.locksverify` (`null`/`true`/`false`) controls the lock check
  before push. Locks need the LFS server's lock API (GitHub, GitLab, Bitbucket
  support it) — a network call, credentials needed.
- **Progress**: in human form on stderr (`Filtering content: 45% (9/20),
  12.30 MiB | 4.10 MiB/s`, `Downloading LFS objects: …`, `Uploading LFS
  objects: 100% (3/3), 25 MB | 3.1 MB/s, done.`); machine form:
  **`GIT_LFS_PROGRESS=<file>`** appends lines `<direction> <current>/<total
  files> <downloaded>/<total bytes> <name>` with direction `checkout`,
  `download`, `upload`.
- **Diff of LFS files**: git diffs the blobs, which are pointers — a change
  shows as a pointer diff (`oid`, `size` lines). The working-tree side is
  cleaned to a pointer before comparison. To compare **content** the plug-in
  needs both objects locally (`.git/lfs/objects/<2>/<2>/<oid>`, or
  `git lfs smudge < pointer` which downloads) and an external comparison
  (File Comparator plug-in, image viewer).
- **Sizes**: the pointer's `size` is the real size; `git lfs ls-files -s`
  reports it; the local store `.git/lfs/objects` can be large (prune).
- **Authentication**: LFS over HTTPS asks the git credential helper (GCM) —
  possibly a second prompt for the LFS endpoint; LFS over SSH runs `ssh <host>
  git-lfs-authenticate <path> download|upload` to obtain an HTTPS token, or the
  pure SSH protocol `git-lfs-transfer` (LFS 3.0+) — both need the SSH
  prompts of F5.
- **Push**: objects are uploaded by the `pre-push` hook (`git lfs pre-push`),
  i.e. inside `git push`; their progress appears on stderr of the push.

### F14. Performance budgets derived from F1

- Spawn floor ≈ 25 ms per git process (shim). A refresh that needs *k*
  sequential processes costs ≥ 25·*k* ms before any work; independent queries
  run in parallel.
- **First paint of a repository** (this repository): `rev-parse` (28 ms) then
  in parallel `status` (67), `for-each-ref` (73), `log -n 2000` (83),
  `stash list` (33) → **≈ 110–120 ms of git wall time**. Budget: **first
  paint ≤ 300 ms** for repositories up to ~10k commits / 20k files on a local
  SSD; a visible "loading" state at 100 ms for anything slower.
- **History**: load the full history at once when it is small (this repository:
  3,053 commits, 684 KB, 87 ms). For large repositories (Linux kernel ≈ 1.3 M
  commits → ≈ 290 MB at 224 B/commit in this format) read the pipe
  incrementally: paint the first screen after the first ~200 records,
  continue streaming on a worker, store hashes as 20 binary bytes and intern
  author names. Budget: first screen ≤ 300 ms when a commit-graph exists;
  ≤ 1 s without (and suggest `git commit-graph write` / `git maintenance`
  — never run it unasked).
- **Status refresh after a change**: ≤ 150 ms here; repositories with 100k+
  files take seconds — keep the previous state visible with a "refreshing"
  indicator, coalesce requests (at most one running + one pending per
  repository).
- **Ahead/behind**: one `for-each-ref … %(ahead-behind:HEAD) refs/heads`
  (111 ms / 139 branches), never per branch (4.6 s). Remote branches' counts
  lazily.
- **LFS**: off the first-paint path; only when the repository has
  `filter=lfs` paths (`ls-files ':(attr:filter=lfs)'` ≈ one git process).

## Recommendations

R01 **MVP** — **Find git by an explicit PATH walk, never by a bare name.** On
each need (cached per session, re-checked when a start fails): take PATH from
the current process environment; for each entry in order, skip empty and
**relative** entries, strip quotes, expand `%VAR%`, and test `<dir>\git.exe`
(a regular file). Record (diagnostics only) a `git.cmd`/`git.bat` that a
console would have found first. Start git with the **full path as
`lpApplicationName`** and a full-path `argv[0]`. Never use `SearchPathW(NULL,
…)` or `CreateProcessW(NULL, "git …")`. Reason: the process current directory
follows the panels (F2) — binary planting. Put the decision in a header-only
rule with an injectable probe (like `src/common/salshell.*`, feature 071).

R02 **MVP** — **If not found on the process PATH, try the registry
environment** (`CreateEnvironmentBlock(token, FALSE)`), and use that block's
PATH for the child as well (R06). Reason: a stale PATH after installing git
while Tandem Commander runs (F2) is the most likely first-run failure.

R03 **MVP** — **When still not found, explain, do not search the disk
silently**: if `HKLM/HKCU\SOFTWARE\GitForWindows\InstallPath` exists, say
"Git for Windows is installed in <path> but not available as the command
`git`" with the fix (re-run the installer, choose the PATH option "Git from
the command line and also from 3rd-party software"); otherwise "Git is not
installed" with a link to git-scm.com/winget command. Whether to offer "use
it anyway" / a custom path is Q ENG-Q02/Q03.

R04 **MVP** — **Minimum git 2.41** (refuse below, naming the found version and
path); **warn** (once per version, not blocking) when the version is below the
most recent security baseline the plug-in knows (2.50.1 at the time of
writing). Parse `git version` with a pure rule (F3). Reason: 2.41 gives
ahead/behind for all branches in one process; 2.35/2.36 give stash count and
`worktree -z`; security releases matter because the plug-in clones.

R05 **MVP** — **One process launcher** for the plug-in: `CreateProcessW`
with full path, `CREATE_NO_WINDOW | CREATE_SUSPENDED |
CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT`,
`PROC_THREAD_ATTRIBUTE_HANDLE_LIST` with only the three std handles, a job
object per operation, stdout/stderr drained concurrently, stdin = `NUL` or a
plug-in-owned pipe, current directory = a short safe folder (System32 or the
repository root when < MAX_PATH) **and** `git -C <root>`. Reason: F4.

R06 **MVP** — **Build the child environment explicitly**: start from the
process (or registry, R02) environment; **remove** every `GIT_*` variable
except an allow-list the user may legitimately set globally
(`GIT_SSH_COMMAND`? — Q ENG-Q09), and remove `LANG`/`LC_*`? (Q ENG-Q10); then
set: `GIT_TERMINAL_PROMPT=0`, `GIT_OPTIONAL_LOCKS=0` for reads,
`GIT_EDITOR=true` (or the plug-in's editor helper), `GIT_SEQUENCE_EDITOR`
(plug-in-controlled), `GIT_PAGER=cat`, `PAGER=cat`, `LC_ALL=C.UTF-8` or
`LANGUAGE=C` for commands whose output is parsed, `GCM_MODAL_PARENTHWND=<Git
window HWND>` (so GCM dialogs are modal to the Git window, F5),
`NoDefaultCurrentDirectoryInExePath=1` (defense in depth for helpers that use
`CreateProcess` search), and — for SSH prompts — `SSH_ASKPASS` +
`SSH_ASKPASS_REQUIRE=prefer` + `DISPLAY` (pointing to Git for Windows'
`git-askpass.exe` in MVP; Q ENG-Q07). Pass configuration overrides through
`GIT_CONFIG_COUNT/KEY_n/VALUE_n` rather than `-c` (no quoting). Put the
block builder in a pure rule with saltests (the scrub list is security
relevant).

R07 **MVP** — **Hardened arguments for every parsed command** (F4):
`--no-optional-locks` (reads), `--no-pager`, `-c color.ui=false`,
`-c core.quotepath=false`, `-c i18n.logOutputEncoding=UTF-8`,
`--no-show-signature`, `--no-ext-diff`, `--no-textconv`,
`--src-prefix=a/ --dst-prefix=b/`, `--no-relative`, explicit `-u` mode,
`--end-of-options` before revisions, `--` before paths. One argument builder,
one test per flag.

R08 **MVP** — **Paths always through a NUL-separated pathspec list on stdin**
(`--pathspec-from-file=- --pathspec-file-nul`), each entry
`:(top,literal)<path>` as the **original bytes** git reported. Commands that do
not accept a pathspec file get paths after `--` with the same magic, split
into batches below the 32,767 limit. Reason: glob characters in names,
command-line limit, non-UTF-8 names (F4, F1: 615 KB of paths here).

R09 **MVP** — **Commit message via stdin** (`git commit -F - [--cleanup=…]`),
UTF-8 without BOM; never `-m`. Commands that could open an editor always get
`--no-edit` or a prepared message.

R10 **MVP** — **Output decoding**: treat git output as bytes; split by NUL;
convert a path/name to the program's internal UTF-8/WTF-8 only for display
and keep the original bytes for every command that refers back to it. Invalid
UTF-8 shown with a visible replacement, never "repaired" into another name.
Name comparisons by the project's rules (`SalNameEqualOrdinalCI` etc., 092),
same-repository decisions by identity (`salsamefile.h`).

R11 **MVP** — **Pure parsers (header-only, `src/common/`, saltests)**:
`git version`; porcelain v2 status (all record kinds, rename pairs, submodule
field, `# branch.*`, `# stash`); log records (fixed field count, NUL);
for-each-ref records; raw diff + numstat; unified patch headers (rename, copy,
mode, binary, submodule, no-newline); progress lines (`\r`/`\n`, percent,
counts, throughput; `remote:` passthrough with control characters stripped);
LFS pointer (≤ 1 KB, strict); `git lfs ls-files` lines; `GIT_LFS_PROGRESS`
lines; repository state from a set of present files; error classifier (F6
list). Fuzz each parser with truncated/garbage input in saltests.

R12 **MVP** — **Credentials are git's job**: rely on the configured credential
helper (GCM) for HTTPS, pass `GCM_MODAL_PARENTHWND`; never prompt for,
store, log or echo a password or token; strip `user:password@` from any URL
the plug-in shows or keeps (rule `salurlpwd.*`).

R13 **MVP** — **SSH prompts**: in MVP point `SSH_ASKPASS` at Git for Windows'
`git-askpass.exe` (path derived from `git --exec-path` → `..\..\bin`) when the
user has not set `SSH_ASKPASS`, so passphrases and new host keys are asked in
a GUI instead of failing. **Phase 2**: the plug-in's own askpass helper
(themed dialog, dark style, parent = Git window; host-key question as
Yes/No with the fingerprint; IPC over a named pipe with a `SalGenRandom`
name) — Q ENG-Q07.

R14 **MVP** — **Never run git on a folder the user merely browses.** Decide
"is this inside a repository?" (for menus, the shortcut, the window's title)
by an **in-process walk-up for `.git`** (dir or `gitdir:` file; the
window-location research decides which folder it opens). git runs only
after the user explicitly opens the Git window for that repository.

R15 **MVP** — **Trust check on first open of a repository** (per repository,
remembered by identity): read `git config --local -z --list --show-origin`
(+ worktree config) and list keys that execute programs (F10 table, minus an
allow-list: `filter.lfs.*` = `git-lfs …`, boolean `core.fsmonitor`); list
active hooks; if any found, show them and ask before running further commands.
For background reads always add `-c core.fsmonitor=false` when the local value
is a command the user did not confirm. Q ENG-Q11/Q12.

R16 **MVP** — **Dubious ownership**: recognise the error, show the path, the
owner and the current user, explain why git refuses, and offer: *Trust this
folder* (writes `safe.directory` to the **global** config after explicit
confirmation, in the exact form git expects, incl. `%(prefix)///server/share`
for UNC) / *Open once without trusting* (`-c safe.directory=<path>` for this
session only) / *Cancel*. Never `safe.directory=*`. Q ENG-Q13.

R17 **MVP** — **One write operation per repository at a time; reads in
parallel** (per-repository queue; reads with `--no-optional-locks`; a global
cap of ~4 concurrent git processes; per query type at most one running + one
pending, coalesced). After every write: full refresh.

R18 **MVP** — **`index.lock` policy**: when a write fails with the lock text,
retry automatically 4 times with backoff (≈ 0.2, 0.4, 0.8, 1.6 s); then show
"Another program is using this repository (<lock> created <age> ago)" with
*Retry*; offer *Delete the lock file* only when the lock is older than a
threshold and only after a confirmation that names the risk. Never delete a
lock automatically. Q ENG-Q15.

R19 **MVP** — **Cancellation**: Cancel is available for reads, clone, fetch,
pull's fetch phase, push, LFS transfers, hooks. Implementation: job object
**without** `KILL_ON_JOB_CLOSE`; on Cancel try a gentle stop (probe
first), then `TerminateJobObject` after ~2 s; afterwards check for lock files
the cancelled operation may have left and report them. Writes that are
local and short (checkout, merge, stash) show progress but no Cancel. Q
ENG-Q16.

R20 **MVP** — **Progress**: always `--progress` for network operations; parse
stderr incrementally (split on `\r` and `\n`), show phase + percent + counts +
throughput; keep the complete stderr in an operation log the user can open
(SourceTree's "Show Full Output"); hook output and `remote:` lines go to that
log and are shown when the operation fails or when they contain text (e.g. a
pull-request link) — Q ENG-Q18. LFS progress from `GIT_LFS_PROGRESS` to a temp
file per operation.

R21 **MVP** — **Exit code decides success**; stderr with exit 0 is a warning
(collapsed; CRLF warnings hidden by default — Q ENG-Q19); exit 1 handled per
command (conflicts, nothing to commit); 128 → classified error with
explanation; unknown → the raw text.

R22 **MVP** — **Repository-state banner** from the F8 detection (merge,
rebase, cherry-pick, revert, bisect, conflicts, detached HEAD, unborn branch,
shallow, sparse, bare, partial clone, submodule/linked worktree), with the
continue/abort actions git offers; history view handles unborn (empty) and
shallow (truncated marker) without errors.

R23 **MVP** — **Change detection**: RDCW on work tree + git dir (+ common dir),
trailing debounce 300 ms with max wait 2 s, ignore `.git/objects/**`,
`.git/lfs/**`, `*.lock`; suppress during the plug-in's own writes; on overflow
a full refresh; while the Git window is inactive or minimised only mark
"dirty" and refresh on activation; when notifications are unavailable (9P,
some NAS) poll on activation and every N s while active (Q ENG-Q20).

R24 **MVP** — **History query**: `log --branches --remotes --tags HEAD
[--topo-order|--date-order] -z --format=<fixed fields>` streamed from the pipe;
ref badges from one `for-each-ref`; full history at once below a threshold
(e.g. 20k commits), streaming above; signatures (`%G?`) only for the selected
commit.

R25 **MVP** — **Partial clone safety**: background reads with `--no-lazy-fetch`
(if ≥ 2.44; otherwise avoid blob reads of old commits in the background);
explicit user actions may fetch lazily, with progress.

R26 **MVP** — **LFS detection per repository**: run `git ls-files -z
':(attr:filter=lfs)'` once (cheap); only if non-empty, run `git lfs version`
(once per session) and show LFS UI. If the repository needs LFS and LFS is
missing, show one clear banner ("This repository stores large files with Git
LFS, which is not installed: files show as small pointer files and pushes
will fail. Install Git LFS (included in Git for Windows' installer)").

R27 **MVP** — **Never run global `git lfs install` without asking**; on a
machine where Git for Windows' LFS component already configured the system
filters (the normal case) nothing is needed. If the repository uses LFS and
its `pre-push` hook is missing, offer "Install Git LFS hooks in this
repository" (`git lfs update`, or `git lfs install --local`) — Q ENG-Q22.

R28 **MVP** — **LFS in the file lists**: mark LFS files (attribute), show the
real size from the pointer, show "pointer only — not downloaded" (`-` in
`ls-files`) with *Download* (`git lfs pull -I <path>`); diff of an LFS file
shows "Large file (LFS) changed: <size> → <size>, oid …" instead of a pointer
diff, with *Compare content* when both objects are local (Phase 2: download
on demand).

R29 **Phase 2** — **LFS locks**: list (`locks --json --verify`), lock/unlock
from the file lists, read-only lockable files explained ("Lock the file to
edit it"), force-unlock with confirmation. Network calls only on user action
or on window open (Q ENG-Q24).

R30 **Phase 2** — **LFS track/untrack** dialog (patterns, lockable flag,
shows `.gitattributes` change to be committed); **prune** and **fetch
--recent** in a maintenance menu; clone option "Skip LFS download
(`GIT_LFS_SKIP_SMUDGE`) and download later".

R31 **Later** — `git lfs migrate`, `git maintenance` / commit-graph
suggestions, built-in fsmonitor enabling, sparse-checkout editing.

R32 **MVP** — **Hooks**: hooks run (no silent `--no-verify`); the commit
dialog offers "Bypass commit hooks" (SourceTree has it) — Q ENG-Q17; hook
output is captured and shown on failure, and on success if non-empty.

R33 **MVP** — **Signing failures** recognised and explained (pinentry / Gpg4win
/ ssh-agent hints); no signing UI of its own in MVP.

R34 **MVP** — **PRIVACY.md in the same change**: the plug-in makes the program
start network communication (clone/fetch/pull/push, LFS endpoints and lock
API, possibly avatars and automatic fetch) — a public-claim change under the
project's rule (`CLAUDE.md` *Public claims*, feature 083). Background fetch
(Q ENG-Q14) must be described if it ships.

R35 **MVP** — **Measure owed by the implementation** (probes on the hidden
desktop, with a scratch repository under the probe's own folder): unpaired
surrogate names through Git for Windows; `KILL_ON_JOB_CLOSE` vs GCM's
browser; gentle cancel leaving no locks; SSH host-key prompt via
`git-askpass.exe` with `SSH_ASKPASS_REQUIRE`; `GCM_MODAL_PARENTHWND`
behaviour; `--show-toplevel` on mapped/subst drives and UNC; dubious
ownership on a network share and on FAT32/exFAT; LFS-missing error texts with
the current versions.

## Candidate requirements

- **ENG-R01** The plug-in MUST locate git by searching only absolute
  directories of PATH for `git.exe`, and MUST start it by its full path; a
  `git.exe` in the current folder or in a relative PATH entry MUST never be
  started.
- **ENG-R02** When git is not on the process PATH, the plug-in MUST also look
  at the PATH currently defined in the registry (user + system) before
  reporting git as missing.
- **ENG-R03** When git cannot be found, opening the Git window MUST show a
  message that says whether Git for Windows is installed but not on PATH, or
  not installed, and what to do — no crash, no empty window.
- **ENG-R04** The plug-in MUST refuse to work with a git older than the
  minimum version (2.41 unless the clarify phase decides otherwise) and MUST
  name the found version and path in that message.
- **ENG-R05** The plug-in MUST warn (without blocking) when the git version
  is older than the newest security release known to the plug-in.
- **ENG-R06** No git operation started by the plug-in MAY show a console
  window, and none MAY wait for terminal input; a command that would need it
  MUST fail with an explanation instead of hanging.
- **ENG-R07** git processes MUST NOT inherit any handle other than their
  standard input, output and error.
- **ENG-R08** `GIT_DIR`, `GIT_WORK_TREE`, `GIT_INDEX_FILE` and the other
  repository-redirecting variables inherited by Tandem Commander MUST NOT
  reach git; the Git window MUST show the repository the user opened, however
  Tandem Commander was started.
- **ENG-R09** Background reads MUST NOT modify the repository (no index
  refresh, no lock files) — `--no-optional-locks` on every read.
- **ENG-R10** Staging, unstaging, discarding and committing MUST work for
  file names containing `*`, `?`, `[`, `]`, `:`, a leading `-`, spaces,
  non-ASCII letters and emoji, and MUST act on exactly the selected files.
- **ENG-R11** Staging or discarding any number of selected files (e.g. 20,000)
  MUST work in one user action without a command-line length error.
- **ENG-R12** A commit message MUST be recorded byte-exactly as typed (UTF-8,
  no BOM, multi-line, lines starting with `#` kept unless the user's
  `commit.cleanup` says otherwise), whatever its length.
- **ENG-R13** No git command started by the plug-in MAY open an editor or a
  pager.
- **ENG-R14** File names, branch names, author names and commit messages MUST
  be displayed correctly for any Unicode text, and a name that is not valid
  UTF-8 MUST be shown with a visible replacement and still be operable.
- **ENG-R15** The plug-in MUST produce correct parses regardless of the
  user's git configuration of colour, pager, diff prefixes, relative paths,
  rename detection, untracked-files mode, signature display and quoting.
- **ENG-R16** HTTPS authentication MUST be left to git's credential helper;
  the credential window MUST appear in front of (modal to) the Git window.
- **ENG-R17** A fetch, pull or push to an SSH remote with a passphrase-
  protected key or an unknown host key MUST ask the user in a GUI dialog
  instead of failing silently.
- **ENG-R18** The plug-in MUST NOT store, log or display passwords, tokens or
  passphrases, and MUST NOT show a password embedded in a remote URL.
- **ENG-R19** Opening a folder in a panel, browsing it, or showing a menu MUST
  NOT start git; git runs only for a repository whose Git window the user
  opened.
- **ENG-R20** Before running git in a repository for the first time, the
  plug-in MUST detect repository-local configuration that runs programs and
  ask the user (listing the commands) before continuing.
- **ENG-R21** "Dubious ownership" MUST be explained with the path and the
  owner, and the user MUST be able to trust the folder (persistently, after
  confirmation) or open it once without persisting.
- **ENG-R22** The Git window MUST show (and keep showing until resolved) when
  a merge, rebase, cherry-pick, revert or bisect is in progress, when there
  are conflicts, when HEAD is detached, when the branch has no commits yet,
  and when the repository is shallow, bare, sparse or a partial clone.
- **ENG-R23** A repository with an unborn branch MUST open without an error
  and show an empty history.
- **ENG-R24** Clone, fetch, pull and push MUST show progress (phase,
  percentage, objects, transfer rate) and MUST be cancellable.
- **ENG-R25** Cancelling an operation MUST stop git and every program it
  started (ssh, credential helper, git-lfs, hooks), and MUST report any lock
  file left behind.
- **ENG-R26** The plug-in MUST run at most one writing operation per
  repository at a time; reads MUST continue to work during a write.
- **ENG-R27** When another program holds `index.lock`, the plug-in MUST retry
  briefly and then tell the user, and MUST NEVER delete a lock file without
  the user's confirmation.
- **ENG-R28** The complete output of every git operation (stdout, stderr, hook
  output, server messages) MUST be available to the user, and MUST be shown
  when the operation fails.
- **ENG-R29** Success or failure MUST be decided by git's exit code; warnings
  printed by a successful command MUST NOT be reported as errors.
- **ENG-R30** Changes made outside the plug-in (editor saves, a commit from a
  terminal, another Git client) MUST appear in the open Git window within 2
  seconds while it is active, and on the next activation otherwise.
- **ENG-R31** The plug-in's own refreshes MUST NOT cause further refreshes (no
  feedback loop) and MUST NOT run more than one status query at a time per
  repository.
- **ENG-R32** For this repository (3k commits, 600 refs, 13k files) the first
  paint of the History view MUST take at most 300 ms after the window opens on
  the maintainer's machine; larger histories MUST show the first screen
  before the whole history has loaded.
- **ENG-R33** Background reads in a partial clone MUST NOT contact the server.
- **ENG-R34** The plug-in MUST detect whether a repository uses Git LFS without
  requiring Git LFS to be installed.
- **ENG-R35** When a repository uses LFS and Git LFS is not installed, the Git
  window MUST say so in one visible explanation (what is wrong, what fails,
  how to fix).
- **ENG-R36** The plug-in MUST NOT change the global or system git
  configuration, nor install hooks, without an explicit user confirmation
  naming what will be written.
- **ENG-R37** LFS-tracked files MUST be marked in the file lists with their
  real size, and files whose content is not downloaded MUST be marked as such
  and be downloadable from there.
- **ENG-R38** A changed LFS file MUST NOT be shown as a meaningless pointer
  diff; the change MUST be described (sizes, object ids) with a way to compare
  contents.
- **ENG-R39** LFS uploads and downloads MUST show progress (files and bytes)
  inside the operation's progress.
- **ENG-R40** (Phase 2) LFS locks MUST be listable, and a file MUST be
  lockable and unlockable from the file lists; a read-only lockable file MUST
  explain why it is read-only.
- **ENG-R41** Hooks configured in the repository MUST run on commit/push like
  in the command line; their output MUST be shown when they fail.
- **ENG-R42** A commit that fails because signing failed MUST be explained
  (which program, what to configure).
- **ENG-R43** PRIVACY.md MUST describe the network communication the plug-in
  causes, in the same change that introduces it.

## Risks and traps

- **Binary planting through the current directory** (F2) — the core changes
  the process current directory around panel operations; a git worker thread
  running concurrently would pick up `git.exe` from the browsed folder if it
  used a bare name or `SearchPathW(NULL, …)` (the precedent in
  `src/pack3.cpp:654`).
- **Handle inheritance hang under concurrency** (F4) — reproducible only when
  two processes start at the same time; tests must start several git
  processes concurrently.
- **Inherited `GIT_*` variables** (F4) — a Tandem Commander started from a
  hook, an IDE or a script works on a different repository than shown.
- **Editors and terminal prompts** (`vi`, `GIT_TERMINAL_PROMPT`, ssh host key,
  gpg pinentry) hang a hidden process forever — every new command must be
  reviewed for "can this prompt?".
- **Pathspec magic** — `git add "a[1].txt"` stages other files; data-loss
  risk for *Discard* (`git checkout -- <pathspec>` / `git restore`) — it
  could discard changes in files the user did not select. The project's
  "never lose the user's data" rules apply: a destructive command must act on
  exactly what was selected.
- **Discard is unrecoverable** for untracked files (`git clean`) and for
  unstaged changes — out of this document's scope, but the engine must
  provide the exact-path guarantee (R08).
- **Killing git** leaves lock files; deleting another tool's lock corrupts its
  operation (R18/R19).
- **`KILL_ON_JOB_CLOSE`** may close a browser GCM started (F7).
- **Untrusted repositories** — `status` and `diff` run fsmonitor commands,
  clean filters, textconv and external diff drivers from `.git/config`;
  `safe.directory` does not cover files the user extracted (F10).
- **Dubious ownership** on network shares, WSL and other drives is frequent on
  Windows (this maintainer has three entries); the fix writes global config.
- **CRLF warnings on stderr** with exit 0 (measured) — treating stderr as an
  error would make every operation "fail" on this machine.
- **`--all` in log** shows stash and private refs as branches (F1).
- **Partial clones** silently go to the network on reads (credentials prompt
  out of nowhere).
- **Stale PATH** for git *and* for the tools git's hooks need (node, python):
  the child environment must be the fresh one (R02/R06).
- **Locale-dependent parsing** — Git for Windows is English today; another git
  may not be (F4).
- **The 32,767-character command line** and the **MAX_PATH starting
  directory** (F4).
- **WTF-8 vs git's UTF-8** — names with unpaired surrogates are not measured
  (R35); a lossy conversion could address the wrong file.
- **Mapped/subst/UNC drives**: `--show-toplevel` may differ from the panel's
  path; comparisons by identity (`salsamefile.h`).
- **Change notifications** absent on 9P and some NAS, overflowing on builds;
  an unreachable server stalls calls (feature 372) — watcher threads must not
  block the UI.
- **Plug-in shared rules must be header-only** (`CLAUDE.md`), and every new
  UI string needs the two-stage `.slt` refresh in the same feature (stop-rules
  §2.13).
- **PRIVACY.md** is a public claim — network communication added by the
  plug-in must be described in the same change (feature 083 rule).
- **Probes share the maintainer's machine**: GUI probes run on the hidden
  desktop and must never touch the maintainer's real repositories or global
  git config — use a scratch repository and `GIT_CONFIG_GLOBAL`/
  `GIT_CONFIG_NOSYSTEM` in probes; never test `safe.directory` or
  `git lfs install` against the real `~/.gitconfig`.
- **This repository is a busy one**: the backlog app and loop (feature 371)
  write refs from a side worktree with compare-and-swap; the Git window open
  on the same repository must tolerate refs moving under it and must never
  hold locks.
- **SourceTree also writes into `.git`** (`sourcetreeconfig.json`) — the
  plug-in should keep its per-repository state outside the repository (Q).

## Open questions for the clarify phase

### ENG-Q01 — Minimum git version
**Question**: Which git version is the minimum the plug-in accepts?
**Why it matters**: Lower minimum = more fallback code paths (per-branch
ahead/behind, no stash count, no `worktree -z`) and more tests; higher =
users with old git must update first.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 2.41 (June 2023) | One-process ahead/behind; all formats needed; small code. |
| B | 2.35.2 | Adds a slow per-branch ahead/behind fallback (~4.6 s here). |
| C | 2.45.1 or newer (also security floor) | Simplest and safest; refuses some corporate machines. |

### ENG-Q02 — Where git may come from
**Question**: Must git be found only as the command `git` on PATH, or may the
plug-in also use a Git for Windows installation found in the registry, or a
path the user enters?
**Why it matters**: The maintainer's stated preference is PATH-only; the Git
for Windows "Git Bash only" PATH option and PortableGit leave `git` off PATH.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | PATH (process, then registry environment) only; if Git for Windows is installed off PATH, explain how to fix | Matches the preference; one source of truth with the command line. |
| B | A + use the registry `InstallPath` automatically when PATH has no git | Works out of the box more often; the window's git may differ from the terminal's. |
| C | A + a "Git executable" setting (custom path) | Supports PortableGit/VS-bundled git; needs a settings page and validation. |

### ENG-Q03 — Custom git path setting
**Question**: Should the settings offer a custom git executable path (even if
PATH is the default)?
**Why it matters**: Scope of the settings page; diagnosability when several
gits exist (`where git` shows two here).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Show the git in use (path + version) read-only in settings; no override in MVP | Transparent, minimal. |
| B | Override field in MVP | More support cases covered; must validate it like R01/R04. |
| C | Override in Phase 2 | — |

### ENG-Q04 — Security baseline warning
**Question**: Should the plug-in warn when git is older than the latest known
security release, and how is that baseline kept current?
**Why it matters**: The plug-in clones untrusted repositories; a hard-coded
table goes stale between Tandem Commander releases.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Warn (non-blocking, once per version) against a baseline compiled into the plug-in, updated by `/tandem-release` when needed | No network; may lag behind. |
| B | No warning | Simpler; users may clone with vulnerable git. |
| C | Ask an online source | Network communication → PRIVACY.md; not recommended. |

### ENG-Q05 — Shim vs direct git binary
**Question**: Start the `git.exe` found on PATH (usually the `cmd\` shim), or
resolve it to `mingw64\bin\git.exe` for speed?
**Why it matters**: The shim costs ~10 ms per call and adds a process; the
direct binary skips the shim's environment set-up.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Start what PATH gives (the shim) | Same behaviour as the command line; ~10 ms per call. |
| B | Resolve to the real binary when it is Git for Windows | Faster; must replicate the shim's PATH set-up for hooks/LFS. |

### ENG-Q06 — Credential window parenting
**Question**: Should GCM's dialogs be made modal to the Git window
(`GCM_MODAL_PARENTHWND`)?
**Why it matters**: Without it the sign-in window can open behind the Git
window and the operation seems hung.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, always | Needs a probe of GCM behaviour. |
| B | No | Simpler; "hung" reports likely. |

### ENG-Q07 — SSH passphrase and host-key prompts
**Question**: Use Git for Windows' `git-askpass.exe` for SSH prompts, or a
plug-in askpass with Tandem Commander's look (dark style, Fluent icons)?
**Why it matters**: Without any askpass, SSH remotes with passphrases or new
host keys fail; Git for Windows' dialog is not themed and asks the host-key
question as free text ("yes").
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | MVP: Git for Windows' askpass (only if the user has none); Phase 2: own themed askpass | Works now; consistent look later. |
| B | Own askpass in MVP | Consistent; extra executable/IPC and security review in MVP. |
| C | No askpass; require ssh-agent | SSH users with passphrases must set up an agent first. |

### ENG-Q08 — Which ssh
**Question**: Should the plug-in ever choose the ssh client (Windows OpenSSH
vs Git for Windows' ssh), or always leave it to the user's git config?
**Why it matters**: Windows' ssh-agent works only with Windows OpenSSH;
choosing silently changes known_hosts and agent behaviour.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Leave it to git config; show which one is in use in diagnostics | No surprises vs the command line. |
| B | Offer a setting that sets `core.sshCommand` | Convenience; writes global config. |

### ENG-Q09 — Inherited GIT_* variables
**Question**: Remove all inherited `GIT_*` variables except an allow-list, or
keep some the user may rely on (`GIT_SSH_COMMAND`, `GIT_TRACE` for
debugging)?
**Why it matters**: Safety (wrong repository) vs respecting a deliberate
user environment.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Remove all repository-redirecting ones; keep `GIT_SSH`, `GIT_SSH_COMMAND`, `GIT_SSH_VARIANT`, `GIT_ASKPASS`, `GIT_CONFIG_GLOBAL`/`NOSYSTEM`, proxy variables | Predictable; still honours deliberate ssh set-ups. |
| B | Remove every `GIT_*` | Simplest; breaks ssh customisations via environment. |
| C | Keep everything | Risk of acting on another repository. |

### ENG-Q10 — Locale of git messages
**Question**: Force English git messages (`LC_ALL`/`LANGUAGE`) for every
command, or only for parsed commands, leaving error texts in the user's
language where a git build translates them?
**Why it matters**: Error recognition needs English; Tandem Commander is
localized (8 languages), but Git for Windows is English anyway.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Force English for all commands; the plug-in explains known errors in the UI language | Reliable recognition; raw output English. |
| B | Force only for parsed commands | Raw output may be localized with a translating git. |

### ENG-Q11 — Trust check for repository-local configuration
**Question**: Before first running git in a repository, should the plug-in
inspect `.git/config` for program-executing keys and active hooks and ask?
**Why it matters**: Tandem Commander users open extracted archives and shared
folders; `status` alone can execute an fsmonitor command or a clean filter.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, ask once per repository when such keys exist (allow-list LFS) | Safe; one extra dialog for unusual repositories. |
| B | Only warn in a banner, run anyway | Weaker protection. |
| C | No check (like other git GUIs) | Simplest; relies on git's ownership check only. |

### ENG-Q12 — Neutralising fsmonitor in background reads
**Question**: Should background reads override a command-valued
`core.fsmonitor` with `-c core.fsmonitor=false` until the user trusts the
repository?
**Why it matters**: Blocks the most direct read-time code execution; slows
status in huge repositories that legitimately use a hook.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes until trusted (Q11) | Safe default. |
| B | Never override | Faster; exposed. |

### ENG-Q13 — Dubious ownership
**Question**: What should the plug-in offer when git reports dubious
ownership?
**Why it matters**: Common on network shares, WSL and other drives; the
persistent fix writes `~/.gitconfig`.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Explain + *Trust this folder* (global `safe.directory` after confirmation) + *Open once* (`-c safe.directory` for the session) + Cancel | Covers both needs; one global write only on confirmation. |
| B | Explain only, show the command to run | No config writes; less convenient. |
| C | Always open with `-c safe.directory` silently | Defeats git's protection — not recommended. |

### ENG-Q14 — Background (automatic) fetch
**Question**: Should the Git window fetch remotes automatically (SourceTree
does it every N minutes), and if yes, how often and with which prompting
rules?
**Why it matters**: Fresh ahead/behind counts vs unexpected network traffic,
credential prompts and PRIVACY.md text.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Off by default; a setting "Fetch automatically every N minutes" (non-interactive: `GCM_INTERACTIVE=0`, ssh `BatchMode=yes`; a failure shows a quiet indicator) | No surprise traffic; PRIVACY.md describes the option. |
| B | On by default (e.g. 10 min) while a Git window is open | Matches SourceTree; prompts and traffic. |
| C | Never; manual Fetch only | Simplest. |

### ENG-Q15 — Stale index.lock
**Question**: May the plug-in offer to delete a lock file, and under which
conditions?
**Why it matters**: A stale lock blocks every write; deleting a live lock
corrupts another tool's operation.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Offer after automatic retries, only when the lock is older than 60 s, with a confirmation that names the risk | Practical; small risk. |
| B | Never; tell the user to close other programs / delete it manually | Safest; frustrating. |
| C | Delete automatically when older than N s | Risky. |

### ENG-Q16 — Cancel for local write operations
**Question**: Should checkout, merge, rebase, stash and commit offer Cancel?
**Why it matters**: A killed local write can leave the repository half-done
(locks, partially updated work tree).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | No Cancel for local writes; Cancel for network transfers and hooks | Safe. |
| B | Cancel everywhere with a warning | User control; repair burden. |

### ENG-Q17 — Bypass hooks option
**Question**: Should the commit (and push) dialog offer "Bypass hooks"
(`--no-verify`) like SourceTree?
**Why it matters**: Useful for broken hooks; also bypasses team policies.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, unchecked by default, not remembered between commits | Escape hatch without habit. |
| B | Yes, remembered | Convenient; easy to forget. |
| C | No | Policy-friendly; a broken hook blocks the GUI. |

### ENG-Q18 — Showing operation output
**Question**: When is the full git output shown: only on failure, always in a
collapsible panel, or in a separate log window?
**Why it matters**: Hook output, server messages (PR links) and warnings are
sometimes important; noise otherwise.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Progress dialog shows the last lines; on failure it stays open with the full output; an *Output log* panel/window keeps the session's operations | Covers both. |
| B | Always open a full output window | Noisy. |
| C | Only on failure | `remote:` messages on success are lost. |

### ENG-Q19 — CRLF and other harmless warnings
**Question**: Hide git's line-ending warnings ("LF will be replaced by CRLF")
from the UI?
**Why it matters**: On this machine they appear on every diff of the changed
file; they are normal with `core.autocrlf=true`.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Hide in reads; keep in the output log of writes | Clean UI; information retained. |
| B | Show always | Noise. |
| C | Suppress at source (`-c core.safecrlf=false`) | Changes git behaviour; not recommended. |

### ENG-Q20 — Refresh where change notifications do not work
**Question**: On shares without change notifications (WSL, some NAS), should
the open Git window poll, and how often?
**Why it matters**: Each poll is a `status` on a slow file system.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Refresh on window activation and every 10 s while active; never while inactive | Fresh enough; bounded load. |
| B | Activation only + F5 | Minimal load; stale while working in another tool side by side. |
| C | Every 2–3 s | Responsive; heavy on slow shares. |

### ENG-Q21 — How much history to load
**Question**: Load the whole history (streamed) or a fixed window (e.g. the
newest 2,000 commits + "load more")?
**Why it matters**: Memory and time for huge repositories; search and graph
need loaded commits.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Stream the whole history in the background, first screen after ~200 commits | Like SourceTree; ~80 B–224 B per commit memory. |
| B | Fixed window + "load more" | Bounded memory; search limited to loaded commits. |

### ENG-Q22 — Running `git lfs install`
**Question**: May the plug-in ever run `git lfs install` (global) or install
LFS hooks in a repository?
**Why it matters**: Global install writes `~/.gitconfig`; missing hooks make
pushes fail on the server (GH008) and lockable files writable.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Never global; offer repository-only hook install (`git lfs update` / `install --local`) after confirmation when a repository uses LFS and the hook is missing | Fixes the real failure; no global writes. |
| B | Offer global `git lfs install` too, after confirmation | Fixes machines where LFS filters are not configured. |
| C | Never; explain only | Minimal; users must use a terminal. |

### ENG-Q23 — Missing Git LFS
**Question**: When a repository uses LFS and Git LFS is not installed, should
the Git window still allow commits, checkouts and pushes?
**Why it matters**: Without LFS, commits may store large files directly in git
(wrong), checkouts produce pointer files, pushes fail.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Read-only mode for the repository (history, status, diff) with the banner; writes disabled until LFS is installed | Prevents damage to the repository. |
| B | Allow everything with a warning | User freedom; risk of committing binaries into git. |

### ENG-Q24 — LFS locks in MVP
**Question**: Are LFS file locks part of MVP or Phase 2?
**Why it matters**: Lock-based workflows (game assets, CAD) depend on them;
they need the server's lock API and credentials.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Phase 2; MVP explains read-only lockable files | Smaller MVP. |
| B | MVP | Full LFS story at once; more UI and tests. |

### ENG-Q25 — LFS content diff
**Question**: For a changed LFS file, should the plug-in download missing
versions on demand to compare contents?
**Why it matters**: Network traffic and time vs a useful diff of images/binaries.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | MVP shows size/oid change; *Compare content* when both are local; download on demand in Phase 2 | No hidden traffic. |
| B | Download automatically when the file is selected | Convenient; surprise traffic. |

### ENG-Q26 — Clone with LFS
**Question**: Should Clone offer "skip LFS content now" (`GIT_LFS_SKIP_SMUDGE`
then `git lfs pull` with its own progress) or always download during
checkout?
**Why it matters**: Large LFS repositories clone much faster in two steps and
show better progress.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Always two-step internally (skip smudge, then `lfs pull` with progress); an option to skip the second step | Best progress and speed. |
| B | Plain `git clone` | Simplest; progress of LFS less precise. |

### ENG-Q27 — Commit message cleanup
**Question**: Should the commit message be recorded verbatim, or follow git's
cleanup rules (`whitespace` by default with `-F`, or the user's
`commit.cleanup`)?
**Why it matters**: Lines starting with `#` (issue numbers) disappear with
`strip`.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Follow the user's git config (default `whitespace`) | Same as command line. |
| B | Always `--cleanup=verbatim` | Exactly as typed, including trailing blank lines. |

### ENG-Q28 — Long paths
**Question**: When an operation fails with "Filename too long", should the
plug-in offer to set `core.longpaths=true` for the repository?
**Why it matters**: Tandem Commander supports long paths; git does not by
default on Windows.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Offer it (repository-local config write) after confirmation | Fixes the failure; touches repo config. |
| B | Explain only | No writes. |

### ENG-Q29 — Where the plug-in keeps per-repository state
**Question**: Keep per-repository settings (trusted flag, view options) in
the plug-in's own configuration (keyed by repository identity) or inside the
repository (`.git/…`, like SourceTree's `sourcetreeconfig.json`)?
**Why it matters**: Inside `.git` it travels with the repository and could be
read by the trust check of another user; outside it fits the project's
configuration rules (`SalCfgBaseKey`, `GetUserDataFolderW`, portable edition).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Outside, in the plug-in's configuration / user data folder | Never writes into repositories; portable-safe. |
| B | Inside `.git` | Survives moves of the repository; writes into user data. |

### ENG-Q30 — Concurrency limit
**Question**: How many git processes may the plug-in run at once across all
open repositories?
**Why it matters**: Several repository tabs + refreshes can start a process
storm (each ≥ 25 ms CPU, antivirus scans).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 4 overall, writes 1 per repository; inactive tabs do not refresh | Bounded load. |
| B | Unlimited | Fastest on a fast machine; storms possible. |
