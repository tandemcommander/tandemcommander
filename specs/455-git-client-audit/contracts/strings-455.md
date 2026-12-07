# New and changed UI texts (455)

Module `gitclient` (`src/plugins/gitclient/lang/lang.rc2`, ids in `gitclient.rh2`). Free slots
of existing string bundles only (rule 084): bundle 2032-2047 (2037-2047 free) and bundle
2016-2031 (2022, 2025, 2026, 2029, 2030 free). No dialog changes. The final list (ids and
English) is recorded in `fix-log.md` *Translations*; the two-stage `.slt` refresh of stop-rules
§2.13 runs for the module.

| Finding | Text (English, draft) |
|---|---|
| D1 | Submodules were left out; discard changes inside a submodule from its own repository:\n%s |
| D2 | A submodule cannot be removed here; open it as a repository or remove it with Git:\n%s |
| D4 | Lines and hunks can be staged, unstaged or discarded only with at least one line of context (Options > Diff > Context lines). |
| D8 | Lines and hunks of a renamed or copied file cannot be staged, unstaged or discarded one by one. Stage or unstage the whole file. |
| O4 | (combined diff of a conflicted file) Resolve the conflict to stage its lines. |
| D9 | The index before or after this operation could not be recorded, so it cannot be undone safely. |
| P1 | The merge tool "%s" runs in a console window, which the Git Client cannot show. Choose a merge tool with its own window (Git configuration merge.tool). |
| G7 | The remote branch for %s cannot be found from the remote's fetch settings; nothing was deleted. |
| G8 | There were no local changes to put aside. |
| S6 | A file name that starts with "-" cannot be tracked by Git LFS here. |
| S1 | Trust question rows for the scan markers: "The check could not look into %s (a link to another place)." / "There are more submodules than the check reads; not all of them were looked at." / "The Git folder of submodule %s could not be found." |
