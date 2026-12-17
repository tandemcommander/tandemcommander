# Contract - which Git commands get `--literal-pathspecs` (510)

Amends `specs/449-git-client-plugin/contracts/git-invocation.md` ("Pathspecs are always literal").

`bool SalGitLiteralPathspecsFor(const std::vector<std::string>& args)` (`src/common/salgitrules.h`,
header-only), used by `GcFullArgs` (`src/plugins/gitclient/gcprocess.cpp`) for every Git run of the Git
Client.

| `args` (after Git's global options) | `--literal-pathspecs` |
|---|---|
| exactly `lfs checkout` | not given |
| exactly `lfs pull` | not given |
| anything else (also `lfs checkout <path>`, `lfs pull --include ...`, every other `lfs` subcommand, every Git command) | given (unchanged) |

Why: Git hands the global option on to git-lfs as `GIT_LITERAL_PATHSPECS=1`; `git lfs checkout` / `git lfs
pull` then match their default "every file" filter literally and put no file into the working tree (exit 0,
no output; git-lfs 3.7.1, measured in fix-log.md). The two forms name no path of the user's, so the literal
reading protects nothing there. Inherited `GIT_LITERAL_PATHSPECS` / `GIT_GLOB_PATHSPECS` /
`GIT_NOGLOB_PATHSPECS` / `GIT_ICASE_PATHSPECS` are still removed from the environment (unchanged). Measured
by the review: `track`, `untrack`, `track --filename`, `fetch`, `prune`, `ls-files` behave the same with and
without the option; a modified working-tree file is never overwritten by the checkout (review 2: a deletion
staged with `git rm` is kept - git-lfs works from the index; an LFS file deleted but not staged is recreated,
as any checkout does).
