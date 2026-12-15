# Feature Specification: winget publishing runs only a pinned, verified wingetcreate

**Feature Branch**: `496-pinned-wingetcreate`
**Created**: 2026-12-15
**Status**: Draft
**Input**: Backlog item `winget-publishing-runs-an-unverified-wingetcreate-with-token` - "winget publishing runs an unverified wingetcreate with the publishing token" (implement exactly what it describes). From backlog item winget-publishing-runs-an-unverified-wingetcreate-with-token.

## Background (measured at 96e86b5b)

`tools/winget/publish.ps1 -Submit` hands the publishing token (`WINGET_PAT`, a classic token with
`public_repo` + `workflow`, able to change the account's public repositories and release assets) to
whatever `wingetcreate` it finds: the first one on PATH, else a reused `%TEMP%\wingetcreate.exe`, else a
download of the floating `https://aka.ms/wingetcreate/latest`. Nothing checks the version, the SHA-256
or the signer. `-SkipSignatureCheck -Submit` only warns, so a pull request with the hash of an unverified
installer can be opened. The workflow `.github/workflows/winget-publish.yml` runs the same script on
every published release, on a fresh runner (the floating download), where an earlier step of the job
could put a fake `wingetcreate` first on PATH (`GITHUB_PATH`).

Measured: `aka.ms/wingetcreate/latest` redirects to the v1.28.1.0 release asset `wingetcreate.exe`
(39,764,496 bytes, SHA-256 `63D980BA79E97042395BD6EB5992C2DB9E01E9E7A8A22958A95C288F27310413` - equal to
the digest GitHub's release API reports; Authenticode Valid, signer `CN=Microsoft Corporation,
O=Microsoft Corporation, L=Redmond, S=Washington, C=US`, issuer `Microsoft Code Signing PCA 2024`). On the
maintainer's machine the `wingetcreate` on PATH is the WindowsApps alias - a 0-byte reparse point that
cannot be hashed. A script probe with a fake `wingetcreate.exe` first on PATH: with
`-SkipSignatureCheck -Submit` and with a plain `-Submit` (validly signed installer) the fake ran and
received the token (`WINGET_CREATE_GITHUB_TOKEN` and `WINGET_PAT`); 4 of 4 rows FAIL.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The token reaches only the genuine, pinned wingetcreate (Priority: P1)

The maintainer (or the release workflow) submits a release to the winget catalogue. The publishing
token is handed only to the exact wingetcreate release the repository pins, fetched into a fresh
private folder and checked (SHA-256 and Microsoft signer) immediately before it runs. Anything else -
a different version, a tampered or unsigned file, a fake planted on PATH or in `%TEMP%` - never sees the
token: the script stops with an error before it even looks the token up.

**Why this priority**: It is the item's main point - a token able to change release assets must not
be given to an unverified program.

**Independent Test**: The feature's script probe: a fake wingetcreate first on PATH and a tampered
download; the fake never runs, the tampered file is refused on its SHA-256, the script exits 1 before
the token is read; with the genuine pinned file the checks pass.

**Acceptance Scenarios**:

1. **Given** a fake `wingetcreate` first on PATH and the token set, **When** `publish.ps1 -Submit` runs,
   **Then** the fake is never run.
2. **Given** the pinned download does not match the pinned SHA-256 (tampered, other version), **When**
   `publish.ps1 -Submit` runs, **Then** it fails with an error naming the SHA-256 mismatch, before the
   token is looked up, and the downloaded file is never run.
3. **Given** a file that matches its pin but is not signed by Microsoft Corporation (not signed, or
   signed by another subject), **When** it is checked, **Then** it is refused.
4. **Given** the genuine pinned wingetcreate, **When** `publish.ps1 -Submit` runs, **Then** the checks
   pass, the verified copy in the private folder is the one run with the token, and the private folder
   is removed when the script ends.

---

### User Story 2 - An unverified installer is never submitted (Priority: P1)

`-SkipSignatureCheck` exists for testing an unsigned local build. Combined with `-Submit` it is refused
at once, before anything is downloaded, generated or submitted.

**Why this priority**: Named in *Expected*; one line, closes a path to a catalogue entry with an
unverified hash.

**Independent Test**: Probe row: `-SkipSignatureCheck -Submit` exits 1 with an error naming both
switches; no manifests written, nothing run.

**Acceptance Scenarios**:

1. **Given** `-SkipSignatureCheck -Submit`, **When** the script starts, **Then** it exits 1 naming the
   two switches, writes no manifests and runs nothing.
2. **Given** `-SkipSignatureCheck` without `-Submit`, **When** the script runs, **Then** it behaves as
   before (warns, generates and validates).

---

### User Story 3 - The maintainer can bump the pinned version (Priority: P2)

Pinning the hash pins the wingetcreate version. `tools/winget/README.md` says how to move the pin to a
newer release (where to read the URL, how to obtain and check the SHA-256 and signer, which constants to
change, how to test) and what the error looks like when the pin and the download disagree.

**Independent Test**: Reading the README: the bump procedure names every constant and the check
commands; the troubleshooting part lists the new errors.

**Acceptance Scenarios**:

1. **Given** a new wingetcreate release, **When** the maintainer follows the README, **Then** they change
   the version, URL and SHA-256 in one place and can check the result without submitting.

---

### Edge Cases

- The `wingetcreate` on PATH is the WindowsApps alias (a reparse point, 0 bytes): it is never run and
  the pinned release is downloaded instead.
- A `wingetcreate` on PATH that *is* the pinned file: it may be used, but only through a copy in the
  private folder that passed the checks (the copy, not the PATH file, is run).
- A stale `%TEMP%\wingetcreate.exe` from an earlier run: never used again.
- The download fails (offline, GitHub down): the script fails before the token is read; nothing runs.
- The private folder cannot be created or already exists: the script fails, nothing runs.
- `-Token` given on the command line: it is used only after the checks passed; on a failed check it is
  never handed to any process.
- `winget validate` (run before submitting) never receives the token through the environment.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The script MUST pin one wingetcreate release: its version, its download URL (the GitHub
  release asset of that version, not a floating "latest" address) and its SHA-256, defined once.
- **FR-002**: Before running wingetcreate the script MUST put the program into a newly created private
  folder (a fresh, uniquely named folder under the user's temporary folder; refuse if it exists) and
  check there: the SHA-256 equals the pin, the Authenticode signature is valid, and the signer is
  Microsoft Corporation (exact subject), issued by a Microsoft code-signing CA.
- **FR-003**: A `wingetcreate` found on PATH MUST NOT be run. When it is a regular file it MAY serve as
  the source of the copy in the private folder; that copy is checked as FR-002 says and run only if it
  passes; otherwise the PATH program is named, ignored, and the pinned release is downloaded.
- **FR-004**: A failed check, a failed download or a failed folder creation MUST end the script with
  exit 1 and an error naming the cause, **before** the token is looked up (`-Token` / `WINGET_PAT`),
  and the checked file MUST NOT be run.
- **FR-004a**: After the checks pass, the script MUST print one line naming the verified version,
  its SHA-256 and the signer, before the token is looked up; an ignored PATH program is named in a line
  of its own.
- **FR-005**: The checked copy MUST be the file that is run, and the private folder MUST be removed when
  the script ends (success or failure).
- **FR-006**: `-Submit` together with `-SkipSignatureCheck` MUST be refused at the start, before
  anything is downloaded, written or run.
- **FR-007**: `%TEMP%\wingetcreate.exe` and `https://aka.ms/wingetcreate/latest` MUST no longer be used.
- **FR-008**: The token MUST NOT be present in the environment of any program the script runs other
  than the verified wingetcreate (`winget validate` runs without `WINGET_PAT` /
  `WINGET_CREATE_GITHUB_TOKEN`).
- **FR-009**: A test parameter MAY override the download address (for the probe: a local `file://`
  copy); the SHA-256 pin and the signer check MUST still apply to whatever it fetches.
- **FR-010**: `tools/winget/README.md` MUST describe the pin, the bump procedure and the new errors;
  the script's help MUST no longer say wingetcreate is taken from PATH.
- **FR-012**: After the checks and before the token is looked up, the script MUST start the checked
  copy once without the token (`--help`) and stop with an error naming the required .NET runtime when
  the .NET host cannot start it (exit codes `0x800080xx`).
- **FR-013**: Every run of wingetcreate MUST get an environment without the token variables and without
  the .NET loader variables (`DOTNET_*`, `CORECLR_*`, `COR_*`, `COMPlus_*`), so the runtime it runs on is
  the machine's installed one; the token is set only for the submitting run.
- **FR-011**: The release workflow MUST NOT expose the token to the step that only decides whether to
  submit (it tests the secret's presence without putting it into that step's environment), and MUST
  start Windows PowerShell by its full system path rather than by a PATH lookup.

### Key Entities

- **wingetcreate pin**: version, release-asset URL, SHA-256, expected signer subject.
- **Private folder**: a fresh folder holding the one checked copy for one run; removed at the end.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In the feature's probe, a program planted first on PATH is run 0 times in every row, and
  receives the token 0 times (before: 2 times).
- **SC-002**: A download differing from the pin in a single byte is refused 100% of the time, with
  exit 1, before the token is looked up.
- **SC-003**: `-SkipSignatureCheck -Submit` ends with exit 1 and writes 0 manifest files.
- **SC-004**: After every probe row, 0 private folders are left behind.
- **SC-005**: The genuine pinned file passes the checks (the probe's positive rows), and on a
  machine with the .NET 9 runtime it starts (measured with a private .NET 9.0.23 runtime: `--help` prints
  the tool's banner); on a machine without it the script stops before the token with the runtime named.

## Clarifications

### Session 2026-12-15

- Q: Is a `wingetcreate` found on PATH ever run? → A: Never directly. A regular file on PATH may only be the source of the copy placed into the private folder, and that copy is run only if it matches the pin and signer; otherwise the PATH program is ignored and the pinned release downloaded. The maintainer's PATH has the WindowsApps alias (a reparse point that cannot be hashed), and a file checked in a PATH folder could be swapped between the check and the run (autonomous run: conservative - meets "checked also when found on PATH" without a check-then-run race).
- Q: Which wingetcreate release is pinned? → A: v1.28.1.0, the release `aka.ms/wingetcreate/latest` pointed to on 2026-12-15 (SHA-256 63D980BA…0413, equal to GitHub's asset digest) (autonomous run: item - "a pinned wingetcreate release").
- Q: How is the signer checked? → A: Authenticode status Valid, subject exactly `CN=Microsoft Corporation, O=Microsoft Corporation, L=Redmond, S=Washington, C=US`, issuer subject starting `CN=Microsoft Code Signing PCA`; not the certificate thumbprint, which Microsoft rotates more often than wingetcreate releases (the SHA-256 pin already fixes the exact file) (autonomous run: conservative).
- Q: What counts as "before the token is read"? → A: The script looks up `-Token` / `WINGET_PAT` only after the checks passed; a `-Token` value is bound as a parameter at start but handed to nothing before then (autonomous run: item).
- Q: The person part (a fork-limited token, a protected `release` environment)? → A: Owed to a person: two lines of the release checklist item; the run does not change GitHub settings or add an `environment:` to the workflow (autonomous run: item - "Person part").
- Q: How is the probe able to test the download without the network and without a real submission? → A: A `-WingetCreateUrl` test parameter (default: the pinned URL); the pin and the signer check apply to whatever it fetches, so it cannot make an unverified file run. Rows that would run the genuine wingetcreate run without a token, so nothing is submitted (autonomous run: conservative).
- Q: Should the script print which wingetcreate it verified before submitting? → A: Yes - one line "wingetcreate <version> verified: SHA-256 <hash>, signed by Microsoft Corporation" before the token is looked up, and a line naming an ignored PATH program (autonomous run: recommended - an auditable CI log).
- Q: The pinned release is framework-dependent (needs `Microsoft.NETCore.App` 9.0, x64; the run's machine has 6/7/8 only, so it cannot start there - review round 2, M1). Keep the pin or fall back to the Store alias? → A: Keep the pin (the item asks for exactly that); state the .NET 9 runtime requirement in the README and the script's help, check before the token is read that the copy starts (FR-012), and owe a person the one-time runtime install on the fallback machine (release checklist) (autonomous run: item).
- Q: A framework-dependent launcher runs on whatever runtime `DOTNET_ROOT` and similar variables choose (review round 2, S1, reproduced with a planted hostfxr) - how is that closed? → A: wingetcreate runs with those variables removed (FR-013); the runtime comes from its installed location (registry / Program Files, admin-writable) (autonomous run: conservative).
- Q: Fixes met on the way (severity ≤ 5, stop-rules rule 11)? → A: `winget validate` runs without the token in its environment; the workflow's first step tests the secret's presence through an expression instead of receiving it, and the workflow starts `powershell.exe` by its full path (autonomous run: rule).

## Assumptions

- Assumption (autonomous run): GitHub's release asset for v1.28.1.0 stays available at its versioned
  URL; if it is ever removed the script fails safely (no token handed over) and the README's bump
  procedure applies.
- Assumption (autonomous run): The runner (`windows-latest`) and the maintainer's machine have Windows
  PowerShell 5.1 with `Get-FileHash` and `Get-AuthenticodeSignature` (both are in-box).
- Assumption (autonomous run): A full defence against PATH poisoning in CI (the runner's own `pwsh`
  shell, actions pinned by hash) is outside this item; the related item
  `release-provenance-and-pinned-ci-actions` covers pinning the actions.
- Nothing under `tools/winget/templates/` changes; no network communication of the product changes
  (`PRIVACY.md` is about the product, not the release tooling - unaffected).
