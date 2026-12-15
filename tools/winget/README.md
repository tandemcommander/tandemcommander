# winget distribution

Everything needed to publish Tandem Commander in the **Windows Package
Manager** catalogue, so it can be installed and kept up to date with:

```
winget install tandemcommander
winget upgrade tandemcommander
```

The catalogue does not host the installer — it hosts a *manifest* that points
at the installer already published on GitHub Releases and records its SHA256.
Publishing a version therefore means opening a pull request against
[microsoft/winget-pkgs](https://github.com/microsoft/winget-pkgs) with three
YAML files. That is what this directory automates.

| | |
|---|---|
| Package identifier | `PavelStupka.TandemCommander` |
| Short name (moniker) | `tandemcommander` |
| Catalogue path | `manifests/p/PavelStupka/TandemCommander/<version>/` |

The identifier is permanent. Changing it after the package is accepted creates
a *different* package — installed users would not be moved to it — so it is
not something to revise casually.

## Files

| File | Purpose |
|---|---|
| `publish.ps1` | The only entry point: generates, validates and optionally submits |
| `templates/version.yaml.in` | Version manifest template |
| `templates/installer.yaml.in` | Installer manifest template — architecture, scopes, ProductCode |
| `templates/locale.en-US.yaml.in` | **All catalogue metadata**: description, tags, URLs (incl. `PrivacyUrl`), licence |
| `manifests/<version>/` | Generated output, committed as a record of what was submitted |

**The templates are the source of truth.** To change the description, add a
tag, or fix a URL, edit `templates/locale.en-US.yaml.in` and regenerate — never
edit a file under `manifests/`. Authoring comments in the templates are
stripped from the generated manifests, so explanations can be as long as they
need to be.

`PrivacyUrl` points at [`PRIVACY.md`](../../PRIVACY.md) on `main` (feature 083).
It is a literal URL, so it answers only once `PRIVACY.md` is merged to `main`
and pushed - check it returns 200 before a submission. When the product
changes what it stores or sends, `PRIVACY.md` changes with it (see `CLAUDE.md`).

## One-time setup

Only needed before the *first* submission, or before the workflow can submit
on its own.

1. **Fork winget-pkgs.** Open <https://github.com/microsoft/winget-pkgs> and
   fork it to the GitHub account that will own the token below. `wingetcreate`
   pushes the branch to that fork and opens the pull request from it.
2. **Create a token.** GitHub → *Settings* → *Developer settings* →
   *Personal access tokens* → *Tokens (classic)* → *Generate new token*.
   Scopes: **`public_repo`** and **`workflow`**. Copy the value once.
   (`workflow` is what lets `wingetcreate` bring the fork up to date before
   each submission: upstream regularly changes files under
   `.github/workflows`, and GitHub refuses to let a token without that scope
   push such commits - see *Troubleshooting*.)
3. **For automatic submission**, add it to this repository:
   *Settings* → *Secrets and variables* → *Actions* → *New repository secret*,
   name `WINGET_PAT`. Without this secret the workflow still runs and still
   generates the manifests — it simply does not submit.
4. **For local submission**, set it in the shell instead:
   `$env:WINGET_PAT = '<token>'`.

`wingetcreate` itself need not be installed: with `-Submit` the script
fetches the release pinned in `wingetcreate-pin.ps1` (see *The pinned
wingetcreate*). A `wingetcreate` you installed (`winget install
Microsoft.WingetCreate`) is never run by the script - the Store install is an
app alias that cannot be checked. The pinned release is framework-dependent,
so a machine that submits needs the **.NET 9 runtime (x64)** installed
(`winget install Microsoft.DotNet.Runtime.9`; 1.28.1.0 asks for
`Microsoft.NETCore.App` 9.0). Without it `-Submit` stops with *cannot start*
before the token is read. The workflow relies on GitHub's Windows runner
image providing it (not yet seen in a run after feature 496 - the first
release run is a line of the release checklist). Microsoft's support of .NET
9 has ended (2026-11-10), and runner images drop unsupported runtimes: when
the workflow stops on *cannot start*, move the pin to a wingetcreate release
built for a supported .NET (*Updating the pinned wingetcreate*) - or install
.NET 9 in a workflow step before the publishing step.

## Publishing a version

Once the GitHub release for `v<version>` exists **and its installer asset is
uploaded**, publishing is one command:

```
powershell -NoProfile -ExecutionPolicy Bypass -File tools\winget\publish.ps1 -Version 0.1.6 -Submit
```

Or nothing at all: the `Publish to winget` workflow runs automatically when a
GitHub release is published and does exactly the same, provided `WINGET_PAT`
is configured. Pre-releases are skipped.

Leave `-Submit` off for a dry run — the manifests are generated and validated,
and nothing leaves the machine:

```
powershell -NoProfile -ExecutionPolicy Bypass -File tools\winget\publish.ps1 -Version 0.1.6
```

`-Version` may be omitted; it then defaults to `MyAppVersion` from
`setup\tandemcommander.iss`.

What the script does, in order:

1. Reads the release date and the lead paragraph of that version's
   `CHANGELOG.md` section (the paragraph becomes the catalogue release notes).
2. Downloads the installer from its GitHub Releases URL — the very file users
   will get, not a local build. `-LocalFile <path>` hashes a local build
   instead, for a rehearsal before the release is uploaded.
3. **Verifies the Authenticode signature** against the thumbprint in
   `tools\codesign\codesign.cfg`. An unsigned or differently signed binary
   stops the run; `-SkipSignatureCheck` overrides this for testing only and
   is refused together with `-Submit`.
4. Computes the SHA256 and renders the three manifests into
   `manifests\<version>\`.
5. Runs `winget validate` (without the token in its environment).
6. With `-Submit`: puts the pinned `wingetcreate` into a new private folder
   and checks it there (SHA-256 and Microsoft signature, see *The pinned
   wingetcreate*), only then reads the token, and opens the pull request
   through that checked copy. The folder is removed afterwards.

Commit the generated `manifests\<version>\` directory — it is the record of
what was submitted.

### After submitting

The **first** submission of a new package is reviewed by a human moderator and
can take a few days. Later versions are usually merged automatically once the
pipeline's install/uninstall test in a Windows Sandbox passes. Watch the pull
request for validation labels; a failure there is nearly always the silent
install or the uninstall, both of which can be reproduced locally (below).

## Testing before submitting

### Install straight from the generated manifests

In an **administrator** shell:

```
winget settings --enable LocalManifestFiles
winget install --manifest tools\winget\manifests\0.1.6
winget list PavelStupka.TandemCommander
winget uninstall PavelStupka.TandemCommander
```

The install must be completely silent — no wizard, no question, and the
application must not start afterwards. Note that this replaces whatever
Tandem Commander you already have installed, and the uninstall step removes
it; run it only when you mean to, or use the sandbox below instead.

### Reproduce the pipeline's own test

The winget-pkgs repository ships the script the validation pipeline uses. It
installs and uninstalls the package in a throwaway Windows Sandbox:

```
git clone --depth 1 https://github.com/microsoft/winget-pkgs
winget-pkgs\Tools\SandboxTest.ps1 tools\winget\manifests\0.1.6
```

## Install scope

The manifests declare **one** installer: `Scope: machine`, no switches. It
installs into `%ProgramFiles%\Tandem Commander` and asks for administrator
rights, which is what the installer does on its own.

`winget install --scope user` is not offered. A per-user entry was part of the
first submission and was removed when validation failed — but that turned out
not to be the cause (see below), so whether it would work is simply untested.
Adding it back is a change of its own: put the entry in
`templates/installer.yaml.in`, prove it with `Tools\SandboxTest.ps1` from a
winget-pkgs clone, and submit it separately.

## The installer must install silently

The catalogue installs every submitted package unattended. If `/VERYSILENT`
fails, nothing you write in the manifest can save the submission.

That is what sank the first two attempts for 0.1.6. The installer's AI
disclaimer page kept the *Next* button disabled until a checkbox was ticked,
and a silent install still walks through the wizard's pages — so Setup met a
button it could not press and aborted with exit code 1 and
`Failed to proceed to next wizard page`. Every release from 0.1.0 to 0.1.6 was
affected; unattended installation had never worked. Fixed in 0.1.7 by guarding
`CurPageChanged` with `not WizardSilent` in `setup/tandemcommander.iss`; feature
447 removed the disclaimer page (and the licence and *Ready to Install* pages)
altogether. A comment at `CurPageChanged` keeps the rule: a page that disables
*Next* needs that guard.

Also keep `/SUPPRESSMSGBOXES` (winget passes it): without it, on a machine where
the program is not installed, the installer asks *Select Setup Install Mode*
even in a `/VERYSILENT` run (measured in feature 447, case S0 of its probe). The
unattended command lines users get are in the main `README.md`, *Unattended
installation*.

**Verify this before every submission**, on the installer you are about to
publish, from an elevated shell:

```powershell
$log="$env:TEMP\tc_silent.log"; $p=Start-Process 'setup\output\tandemcommander-<version>-x64-setup.exe' -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/SP-',"/LOG=$log" -Wait -PassThru; "EXIT CODE: $($p.ExitCode)"; Get-Content $log -Tail 20
```

`EXIT CODE: 0` and `Installation process succeeded.` in the log. Anything else
means the submission will fail, whatever the manifest says. Run it elevated —
from a normal shell the UAC prompt cannot be answered and you get exit code 2,
which looks like a defect but is not one.

## The pinned wingetcreate

The token handed to `wingetcreate` can write this account's public
repositories, release assets included, so `publish.ps1` runs exactly one
program file (feature 496): the `wingetcreate.exe` of the release pinned in
[`wingetcreate-pin.ps1`](wingetcreate-pin.ps1) - its version, its release URL
and its SHA-256, defined once. Before it runs, the script

- creates a new private folder `%TEMP%\tc-wingetcreate-<random>`;
- copies a `wingetcreate.exe` found on PATH into it when that is a plain file,
  otherwise (an app alias, a link, a script) downloads the pinned release URL
  into it - a `wingetcreate` on PATH is **never run** itself;
- checks the copy in the folder: SHA-256 equal to the pin, Authenticode status
  `Valid`, signer exactly `CN=Microsoft Corporation, O=Microsoft Corporation,
  L=Redmond, S=Washington, C=US`, issued by a `Microsoft Code Signing PCA`. A
  PATH copy that fails is discarded and the pinned release downloaded instead;
  a download that fails stops the script **before the token is read**;
- prints `wingetcreate <version> verified: ...` and starts the checked copy
  once with `--help`, still without the token, to see that it starts at all
  (it needs the .NET 9 runtime; the .NET host's own errors `0x800080xx` stop
  the script here);
- reads the token, runs the checked copy, and removes the folder.

The checked file is the launcher; the .NET runtime it runs on is the one
installed on the machine. Every run of `wingetcreate` gets a cleaned
environment: no `WINGET_PAT`, and none of the variables that make the .NET
host load code from elsewhere (`DOTNET_*` such as `DOTNET_ROOT` and
`DOTNET_STARTUP_HOOKS`, `CORECLR_*`, `COR_*`, `COMPlus_*`); the token is set
in `WINGET_CREATE_GITHUB_TOKEN` for the submitting run only; `ProgramFiles`
is set to the real Program Files folder (the host's default location when no
install location is registered). So the runtime is found at its registered or
default installed location, not where an earlier step of a CI job pointed it
through these variables.

`-WingetCreateUrl <url>` fetches from another address instead of the pinned
URL - for tests only (the probe of feature 496 uses `file:///` copies); the
SHA-256 pin and the signer check still apply.

### Updating the pinned wingetcreate

Pinning the hash pins the version. To move to a newer release:

1. Find the release on <https://github.com/microsoft/winget-create/releases>
   (`https://aka.ms/wingetcreate/latest` redirects to the newest
   `wingetcreate.exe`; the tag in that address is the version).
2. Download its `wingetcreate.exe` into an empty folder and check it:

   ```
   Get-FileHash .\wingetcreate.exe -Algorithm SHA256
   Get-AuthenticodeSignature .\wingetcreate.exe | Format-List Status, SignerCertificate
   ```

   Status must be `Valid`, the signer and issuer as above. Compare the hash
   with the `digest` GitHub shows for the asset (the release page, or
   `https://api.github.com/repos/microsoft/winget-create/releases/tags/v<version>`).
3. In `wingetcreate-pin.ps1` change `$WingetCreateVersion` and
   `$WingetCreateSha256` together (the URL is built from the version), and
   `$WingetCreateDotNetMajor` when the new release asks for another .NET
   (start it with `--help` on a machine without that runtime: the message
   names the framework version). If
   Microsoft changes the signer's subject or the issuer's name, change those
   constants only after checking the new certificate chains to Microsoft.
4. Check without submitting: run the probe of feature 496
   (`specs\496-pinned-wingetcreate\quickstart.md`, with `-Network`) - row R6
   downloads the new pin and must print `wingetcreate <new version>
   verified`. By hand instead: with **no** token set (`WINGET_PAT` empty, no
   `-Token`), `publish.ps1 -Version 9.9.9 -LocalFile <a signed installer>
   -Submit` must print the verified line and then stop on `no GitHub token`;
   delete the `manifests\9.9.9` folder it wrote afterwards. (Never use a
   released version there: the run rewrites its committed manifests.)

## Troubleshooting

**`the installer is not validly signed`** — the release asset was built
without `sign`. Rebuild with `build.cmd full release sign setup`, re-upload the
asset, and run again. Never publish an unsigned installer: SmartScreen warns
on it and the catalogue makes it far more widely downloaded.

**`the installer reports version 'x' but y is being published`** — a warning,
not an error: the downloaded file's version resource disagrees with
`-Version`. Usually the wrong `-LocalFile`, or an asset uploaded to the wrong
tag.

**`could not download the release asset`** — the release exists but the
installer is not attached to it yet, or the tag is not `v<version>`.

**`setup\tandemcommander.iss has no PrivilegesRequiredOverridesAllowed`** —
that directive was removed or commented out. Restore it; see *Install scopes*
above for why the manifests depend on it.

**`winget validate rejected the manifests`** — a template edit broke the
schema. The message names the field. The schema for each file is linked from
its first line, and editors with a YAML language server will flag mistakes as
you type.

**`The forked repository could not be synced with the upstream commits`** -
the fork of `microsoft/winget-pkgs` is behind upstream, and among the missing
commits is one that changes a file under `.github/workflows`. A token without
the `workflow` scope may not push those, so `wingetcreate` cannot update the
fork (first met with 0.1.9: fork last synced 2026-08-29, upstream workflow
changes on 2026-09-17 and 2026-10-03). Two ways out:

- *Once*: open the fork on GitHub, press **Sync fork** -> **Update branch**,
  then run the submission again. It will come back whenever upstream touches
  its workflows between two of our releases.
- *For good*: give the token the `workflow` scope (GitHub -> *Settings* ->
  *Developer settings* -> *Tokens (classic)* -> the token -> tick `workflow`
  -> *Update token*; the value does not change, so the `WINGET_PAT` secret
  stays valid).

**`no GitHub token`** — `-Token` was not passed and `WINGET_PAT` is not set;
see *One-time setup*.

**`-SkipSignatureCheck cannot be combined with -Submit`** — only an installer
whose signature was checked is submitted. Drop `-SkipSignatureCheck`.

**`wingetcreate not run: ... SHA-256 mismatch`** — what was downloaded is not
the pinned release: the release asset was replaced, the download was
tampered with, or the pin was edited halfway. Nothing was run and the token
was not read. Check the asset as in *Updating the pinned wingetcreate*; never
just copy the new hash into the pin without that check.

**`wingetcreate not run: ... signature is not valid` / `unexpected signer` /
`unexpected issuer`** — the file matches the pin but its signature does not
check out (for example, the machine cannot verify the chain or the
certificate was revoked). Investigate before changing anything.

**`wingetcreate 1.28.1.0 cannot start (0x80008096: ...)`** — the pinned
release needs the .NET 9 runtime (x64), and this machine does not have it:
`winget install Microsoft.DotNet.Runtime.9`, then run again. Nothing was
submitted and the token was not read. A `DOTNET_ROOT` pointing at a private
runtime is deliberately not passed on.

**`wingetcreate not run: could not download wingetcreate`** — no network, or
the pinned release asset is gone; in the latter case move the pin as above.

**`Not using the wingetcreate on PATH (...)`** — information only: a
`wingetcreate` you have installed is not the pinned file (or is an app
alias), so the pinned release is downloaded instead.

**The pull request pipeline fails on installation** — reproduce it with
`SandboxTest.ps1` above. Almost always the installer, not the manifest.
