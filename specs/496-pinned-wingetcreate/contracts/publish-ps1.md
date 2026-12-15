# Contract - `tools/winget/publish.ps1` after 496

Callers: the maintainer (README, `backlog/RELEASE.md` steps), `.github/workflows/winget-publish.yml`.

## Parameters

Unchanged: `-Version`, `-ReleaseDate`, `-LocalFile`, `-Submit`, `-Token`, `-SkipSignatureCheck`.
New: `-WingetCreateUrl <uri>` - for tests only; default the pinned release URL. Whatever it fetches
must still match the pinned SHA-256 and signer.

## Behaviour

1. `-Submit` with `-SkipSignatureCheck` → `ERROR: -SkipSignatureCheck cannot be combined with -Submit ...`,
   exit 1, before anything is read, downloaded, written or run.
2. Without `-Submit`: as before (generate, verify installer unless skipped, validate); `winget validate`
   runs without `WINGET_PAT` / `WINGET_CREATE_GITHUB_TOKEN` in its environment.
3. With `-Submit`, after the manifests are validated:
   1. a new private folder `%TEMP%\tc-wingetcreate-<guid>`; a `wingetcreate` on PATH is never run -
      a regular file there may be copied in and checked, otherwise (or if it fails) the pinned URL is
      downloaded in;
   2. the copy is checked: SHA-256 = pin, Authenticode Valid, signer subject exact, issuer prefix;
      any failure → `ERROR: wingetcreate ... <cause>`, exit 1, the folder removed, the token never looked up;
   3. `wingetcreate <version> verified: SHA-256 <hash>, signed by Microsoft Corporation`;
   4. the token is looked up (`-Token`, else `WINGET_PAT`); none → `ERROR: no GitHub token ...`, exit 1;
   5. the verified copy runs `submit <dir>` with the token in `WINGET_CREATE_GITHUB_TOKEN` only;
   6. the private folder is removed (success or failure).
4. `%TEMP%\wingetcreate.exe` and `aka.ms/wingetcreate/latest` are never used.

## Exit codes

0 success; 1 any refusal or failure (unchanged).
