# Contract: how the Git Client runs Git (feature 449)

Binding for `gcprocess.cpp`, `gcgit.cpp`, `gcops.cpp`, `gcsafety.cpp`. Rationale in
`research.md` D2–D17.

## Start

- Executable: the absolute path found by detection (D4); never `git` resolved by the shell,
  never from the current folder.
- `CreateProcessW` with `CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED`,
  joined to a job object, then resumed; `lpCurrentDirectory = NULL`; the repository is given
  as `-C <top level>` (or `-C <start folder>` for discovery).
- Arguments quoted by `SalGitQuoteArg` (Windows argv rules). File lists of more than 64 paths,
  or any path longer than 1,000 characters, go through stdin with
  `--pathspec-from-file=- --pathspec-file-nul` (commands that support it) or as `-z` input.
- Pathspecs are always literal: `--literal-pathspecs` is given as a global option (names with
  `*`, `?`, `[` are never patterns, FR-030); a path starting with `-` follows `--`.
  **Amended by 510:** `git lfs checkout` and `git lfs pull` with no further argument run without
  `--literal-pathspecs` - Git hands the option on to git-lfs as `GIT_LITERAL_PATHSPECS=1`, and git-lfs
  then checks out no file (exit 0, measured with git-lfs 3.7.1). They take no name of the user's; with a
  path they keep it (`SalGitLiteralPathspecsFor`, `src/common/salgitrules.h`; contract
  `specs/510-lfs-progress-stdout/contracts/literal-pathspecs.md`).

## Environment and global options

As research D3: inherited environment minus the redirecting `GIT_*` variables; `LC_ALL=C`,
`LANGUAGE=C`, `GIT_TERMINAL_PROMPT=0`, `GIT_EDITOR=false`, `GIT_SEQUENCE_EDITOR=false`,
`GIT_PAGER=` (empty), `PAGER=`; `GIT_OPTIONAL_LOCKS=0` for reads; askpass rule of Q048;
`GCM_INTERACTIVE=never` for background fetch. Global options on every command:

```text
--no-pager --literal-pathspecs -c color.ui=false -c core.quotePath=false
-c log.showSignature=false -c diff.noprefix=false -c diff.mnemonicPrefix=false
-c diff.external= -c core.pager=cat
```

(`--literal-pathspecs`: every command except the two of the 510 amendment above.)

Untrusted repository (until the user trusted it): `-c core.fsmonitor=false` added to reads.
"Open this time only" after dubious ownership: `-c safe.directory=<path>` added to every command
of the session.

## Classes

| Class | Examples | Cancel | Close of the program while running |
|---|---|---|---|
| read | discovery, status, log, show, diff, for-each-ref, rev-list, config --list, cat-file | yes, `TerminateJobObject` | silently cancelled |
| network | fetch, pull's fetch, push, clone, ls-remote, lfs fetch/pull/push | yes (job terminated; leftover `*.lock` reported) | asks (attended) / refused (unattended) |
| local write | add, reset, apply, commit, checkout/switch, merge, rebase, cherry-pick, revert, stash, tag, branch, update-ref, mktree/commit-tree, config (confirmed) | **no** — the button is disabled | asks *Wait for it / Cancel closing*; never killed |

At most one network or local-write command per repository at a time (write queue); reads run
in parallel (each new read of the same kind cancels the previous one).

## Commands and parsers

| Purpose | Command (after the global options) | Parser |
|---|---|---|
| version | `--version`; `lfs version` | `SalGitParseVersion`, `SalGitParseLfsVersion` |
| discovery | `-C <dir> rev-parse --path-format=absolute --show-toplevel --git-dir --git-common-dir --is-inside-work-tree --is-inside-git-dir --is-bare-repository --show-superproject-working-tree --is-shallow-repository` | `SalGitParseRevParse` |
| trust scan | `config --local --list -z --includes`; directory listing of the hooks folder | `SalGitParseConfigZ`, `SalGitTrustFindings` |
| refs | `for-each-ref --format=<NUL-separated fields>%1e refs/heads refs/remotes refs/tags refs/stash` | `SalGitParseRefs` |
| HEAD | `symbolic-ref -q HEAD`, `rev-parse --verify -q HEAD` | trimmed text |
| state | files in the git dir: `MERGE_HEAD`, `CHERRY_PICK_HEAD`, `REVERT_HEAD`, `BISECT_LOG`, `rebase-merge/`, `rebase-apply/`, `sparse-checkout` + `core.sparseCheckout`, `objects/info/commit-graph(s)` | `SalGitRepoState` |
| status | `status --porcelain=v2 -z --branch --untracked-files=all --renames --ignore-submodules=none [--ignored=matching]` | `SalGitParseStatusV2` |
| ahead/behind | `rev-list --left-right --count <a>...<b>` | `SalGitParseLeftRight` |
| history | `log <order> --format=%H%x00%P%x00%aN%x00%aE%x00%at%x00%cN%x00%cE%x00%ct%x00%D%x00%s%x1e --decorate=full <refs> [--first-parent] [--author=<a> --regexp-ignore-case] [--grep=<m> --regexp-ignore-case --fixed-strings] [--skip=<n>] [-n <cap>]` | `SalGitParseLogRecord` |
| details | `show -s --format=%H%x00%P%x00%aN%x00%aE%x00%aI%x00%cN%x00%cE%x00%cI%x00%D%x00%B <sha>` | `SalGitParseShowRecord` |
| changed files | `diff-tree -r -z --no-commit-id --root -M --name-status <sha>` (first parent) / `diff -z --name-status -M <a> <b>` / `diff -z --name-status -M <sha>` (vs. working tree) | `SalGitParseNameStatusZ` |
| diff (on request only) | `diff --no-color --no-ext-diff --no-textconv -U<n> [-w] [--cached] [<a> [<b>]] -M -- <path> [<old>]` | `SalGitParseUnifiedDiff` |
| stage / unstage files | `add -A --pathspec-from-file=- --pathspec-file-nul`; `restore --staged --pathspec-from-file=- --pathspec-file-nul` (unborn: `rm --cached`) | exit code |
| partial staging | `apply --cached --recount --whitespace=nowarn -` (`--reverse` for unstage) | exit code + stderr |
| discard tracked | snapshot (below) then `restore --worktree --pathspec-from-file=- --pathspec-file-nul` / `apply --reverse --recount -` | exit code |
| snapshot | `hash-object -w --no-filters --stdin-paths`, `mktree -z`, `commit-tree <tree> -p HEAD -m <msg>`, `update-ref refs/tandem/safety/<id> <commit>` | ids |
| commit | `commit -F <temp message file> [--amend] [--signoff] [--no-verify] --cleanup=<from config, default strip→ "whitespace" when the user keeps # lines>`; message file UTF-8 without BOM | exit code + stdout/stderr |
| fetch | `fetch --all --progress [--prune] [--tags|--no-tags]` | progress parser `SalGitParseProgress` |
| pull | `pull --progress [--rebase|--no-rebase|--ff-only] [--autostash]` (mode per Q049) | progress |
| push | `push --progress [-u] <remote> <refspec> [--tags] [--force-with-lease=<ref>:<seen sha> --force-if-includes]` | progress |
| clone | `clone --progress [--recurse-submodules] -- <url> <folder>` | progress |
| LFS | `lfs install --local` / `lfs install` (confirmed), `lfs track|untrack <pattern>`, `lfs fetch|pull|checkout|prune`, `lfs ls-files -l -s` | lines |
| branches, tags, merge, rebase, cherry-pick, revert, reset, stash, remotes | the documented porcelain commands with explicit options (tasks of I4) | exit code |

## Output handling

- stdout is bytes; text fields are UTF-8 (`core.quotePath=false`), kept as WTF-8 strings,
  shown through `SalU8ToW`; invalid bytes are shown as U+FFFD (FR-053) but kept raw for
  commands that address the file again.
- stderr is collected (max 1 MiB kept, the rest counted) for the command log and error panel;
  credentials in URLs are redacted (`SalGitRedact`) before anything is stored or shown.
- Progress lines (`\r`-separated on stderr) update the progress strip.
- A command that waits for input cannot happen (no TTY, `GIT_TERMINAL_PROMPT=0`, editors set
  to `false`); a 30 s no-output watchdog on reads only reports "Git does not answer" with
  *Cancel*.
