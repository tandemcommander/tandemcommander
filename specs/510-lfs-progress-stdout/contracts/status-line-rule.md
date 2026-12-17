# Contract - the status line of a running step (510)

`CSalGitProgressLine SalGitProgressForStatusStream(const std::string& piece, bool err)`
(`src/common/salgitprogress.h`, header-only, internal to the Git Client - not a plug-in interface).

| Input | Result |
|---|---|
| `err == true` | exactly `SalGitProgressForStatus(piece)` (458 round 16, unchanged) |
| `err == false`, piece in Git's exact progress form, no `remote: ` prefix, phase `Downloading LFS objects` / `Uploading LFS objects` / `Checking out LFS objects` | the classified line (phase, percent, counts, amount, rate, finished) |
| `err == false`, anything else (another phase, unknown name, `remote: ` prefix, free text, longer than 256 characters) | not progress (`IsProgress == false`) |

`CGcOpRun::Output(piece, cr, err)` sets `Snap.Line` to the result when `IsProgress`; it adds every
piece to the output as before.
