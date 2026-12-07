# Contract change: how the Git Client runs Git (455)

Amends `specs/449-git-client-plugin/contracts/git-invocation.md` (and 451's
`contracts/git-steps.md`). Everything not named here stays.

## Global options (every command)

Added: `-c i18n.commitEncoding=UTF-8 -c i18n.logOutputEncoding=UTF-8` (O3),
`-c diff.srcPrefix=a/ -c diff.dstPrefix=b/` (O6).

## Reads (class read)

`-c protocol.allow=never` plus `-c protocol.<x>.allow=never` for file, ext, git, ssh, http,
https and for every `protocol.<x>.allow` key the trust scan found (S3).

## Untrusted repository (until the user trusted it)

Added: `-c protocol.ext.allow=never`; the neutralizing values cover the submodules' findings;
`status` and `diff` against the working tree pass `--ignore-submodules=dirty` (S1).

## Commands changed

| Purpose | Before | After |
|---|---|---|
| trust scan | `config --local/--worktree --list -z --includes`; `.git/modules/*/config`; hooks by name | + `ls-files -s -z` gitlinks → `-C <sub> rev-parse --path-format=absolute --git-dir --git-common-dir` → that config and hooks; hooks of `core.hooksPath`; hook values size:time; fail closed (S1, S4) |
| history | `log ... --format=<fields>%x1e` | `log -z ... --format=<fields>` (no `%x1e`; O5) |
| stash list | `stash list --format=...%x1e` | `stash list -z --format=...` (O5) |
| unstage all | `reset -q` | `reset -q -- .` (D5) |
| discard / every restore | `restore --worktree ...` | `restore --no-recurse-submodules --worktree ...` (D1) |
| undo index op | `read-tree <IndexBefore>` | `restore --staged --source=<IndexBefore> --pathspec-from-file=- --pathspec-file-nul` of the paths `diff-tree -r -z --name-only <before> <after>` lists (D6) |
| undo checkout | `checkout --end-of-options <old>` | `switch --end-of-options <old>` / `switch --detach --end-of-options <oid>` (D10) |
| commit concluding a merge / pick | `commit --no-edit` | `commit --no-edit --cleanup=strip` (G5); a sequencer queue: then `cherry-pick --continue` / `revert --continue` (G1) |
| annotated tag | `tag -a -F -` | `tag -a --cleanup=whitespace -F -` (G6) |
| track | `branch --set-upstream-to=<short> <b>` | `branch --set-upstream-to=<full ref> --end-of-options <b>` (S6) |
| dialog pull | `pull <mode> --end-of-options <remote> <short>` | the upstream: `<remote>` alone; else `<remote> refs/heads/<name>`; upstream `.`: no remote (G2, G3) |
| delete remote branch | `push <r> --delete refs/heads/<rest>` | the refspec's reverse map, refused when not unique (G7) |
| git lfs version | in the process's current folder | in git.exe's folder, `GIT_CEILING_DIRECTORIES` (S6) |

## Process handling

- Pipes: created non-inheritable; the child's ends inheritable only around `CreateProcessW` (S6).
- After the process exits, the readers get 2 s, then their reads are cancelled (P2).
- Normal end: `KILL_ON_JOB_CLOSE` cleared before the job handle closes (P5); cancel: terminate.
- A forced release terminates every registered job and waits for the workers (P3).
- Diff reads: `OutLimit` 32 MiB (P8). stderr line buffer capped at 64 KiB (P9).
