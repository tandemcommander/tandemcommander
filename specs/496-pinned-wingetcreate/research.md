# Research - 496 pinned wingetcreate

## R1 Which release to pin and from where

- **Decision**: wingetcreate v1.28.1.0, asset `wingetcreate.exe` at
  `https://github.com/microsoft/winget-create/releases/download/v1.28.1.0/wingetcreate.exe`,
  SHA-256 `63D980BA79E97042395BD6EB5992C2DB9E01E9E7A8A22958A95C288F27310413`, 39,764,496 bytes.
- **Rationale**: it is what `https://aka.ms/wingetcreate/latest` redirected to on 2026-12-15 (HTTP 301),
  so the pin changes no behaviour today. The hash was computed from the download and equals the
  `digest` field of GitHub's release API (`sha256:63d980ba…0413`) - two independent reads agree.
- **Alternatives**: keep `aka.ms/.../latest` and check only the signer - rejected: the item asks for a
  pinned release, and a signer check alone accepts any Microsoft-signed program; the MSIX bundle -
  rejected: needs installation, cannot run from a private folder.

## R2 How to check the signer

- **Decision**: `Get-AuthenticodeSignature` status `Valid`; `SignerCertificate.Subject` exactly
  `CN=Microsoft Corporation, O=Microsoft Corporation, L=Redmond, S=Washington, C=US`;
  `SignerCertificate.Issuer` starting `CN=Microsoft Code Signing PCA`.
- **Rationale**: measured on the pinned file (issuer `CN=Microsoft Code Signing PCA 2024, O=Microsoft
  Corporation, C=US`). Microsoft rotates its leaf certificates often, so a thumbprint pin would break
  more often than the hash pin; the hash already fixes the exact file. `Valid` includes the chain to a
  trusted root. A catalog-signed OS file (notepad.exe) reports signer `CN=Microsoft Windows` and is
  refused - the probe uses it as a negative control.

## R3 What happens to a wingetcreate on PATH

- **Decision**: never run it. If it is a regular file (not a reparse point), it may be copied into the
  private folder and the *copy* checked; a passing copy is used (no download), a failing one is
  discarded and the pinned URL downloaded instead. The ignored PATH program is named in the output.
- **Rationale**: the maintainer's PATH has the WindowsApps alias (measured: `Archive, ReparsePoint`,
  0 bytes) which cannot be hashed; verifying a file in place and then running it in place leaves a
  window where it can be swapped; the copy closes that window.

## R4 Private folder

- **Decision**: `Join-Path ([IO.Path]::GetTempPath()) ('tc-wingetcreate-' + <GUID N>)`, created with
  `New-Item -ItemType Directory` after checking it does not exist; removed in `finally`.
- **Rationale**: `%TEMP%` is per user (ACL: the user, SYSTEM, Administrators); a new random name
  cannot be pre-planted; the old fixed `%TEMP%\wingetcreate.exe` could. GUID randomness is enough for a
  name (not a secret).

## R5 Token order and environment

- **Decision**: the `-Token` / `WINGET_PAT` lookup moves after `Get-VerifiedWingetCreate`. `winget
  validate` runs with `WINGET_PAT` and `WINGET_CREATE_GITHUB_TOKEN` removed from the process environment
  and restored after (a helper `Invoke-WithoutToken`).
- **Rationale**: FR-004, FR-008. In CI the step's environment carries `WINGET_PAT`; every child of
  publish.ps1 inherits it unless removed.

## R6 Workflow hardening (on the way)

- **Decision**: the *Resolve* step gets `HAS_WINGET_PAT: ${{ secrets.WINGET_PAT != '' }}` instead of
  the secret; the *Generate* step calls `"$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe"`.
- **Rationale**: the first step only needs to know whether the secret exists; a PATH lookup of
  `powershell.exe` in a step that carries the token is the same PATH-poisoning route the item names.
- **Limit**: the runner's own `pwsh` (the `shell:`) is resolved by the runner; actions are pinned by tag,
  not hash - the related item `release-provenance-and-pinned-ci-actions`.

## R7 Test seam

- **Decision**: `-WingetCreateUrl` (default the pinned URL). The probe passes `file:///…` URLs
  (measured: `Invoke-WebRequest` in Windows PowerShell 5.1 accepts them). The hash pin is not a
  parameter, so the seam cannot make an unverified file run.
