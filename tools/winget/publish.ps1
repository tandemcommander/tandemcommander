<#
.SYNOPSIS
    Generates - and optionally submits - the winget manifests for a released
    version of Tandem Commander.

.DESCRIPTION
    Renders the three manifest templates in tools\winget\templates into
    tools\winget\manifests\<version>\, filling in the version, the release date,
    the SHA256 of the published installer and a one-paragraph release summary
    taken from CHANGELOG.md.

    The installer is fetched from its GitHub Releases URL (or taken from disk
    with -LocalFile) and its Authenticode signature is verified against the
    thumbprint in tools\codesign\codesign.cfg before anything is generated, so
    an unsigned or foreign binary can never be published to the catalogue.

    With -Submit the manifests are sent to microsoft/winget-pkgs as a pull
    request through wingetcreate. Only the release pinned in
    wingetcreate-pin.ps1 is run: it is put into a new private folder and its
    SHA-256 and Microsoft signature are checked there before the token is even
    looked up; a wingetcreate on PATH is never run (feature 496). It needs
    the .NET 9 runtime (x64) and runs with the .NET loader variables
    (DOTNET_*, CORECLR_*, COR_*, COMPlus_*) removed from its environment.

    The manifests declare a single machine-scope installer with no switches.
    A per-user entry was tried first and failed the catalogue's Installation
    Validation; read the note in templates\installer.yaml.in before adding one
    back.

    Contract: specs\072-winget-distribution\contracts\winget-manifest.md
    Windows PowerShell 5.1 compatible. ASCII only.

.PARAMETER Version
    Version to publish, e.g. 0.1.5. Default: MyAppVersion from
    setup\tandemcommander.iss.

.PARAMETER ReleaseDate
    Release date as YYYY-MM-DD. Default: the date on this version's heading in
    CHANGELOG.md.

.PARAMETER LocalFile
    Hash this local installer instead of downloading the release asset. For a
    dry run before the release is uploaded - the hash must match the file that
    is uploaded later, so never submit from a local build that will be rebuilt.

.PARAMETER Submit
    Create the pull request in microsoft/winget-pkgs. Without it the script
    only generates and validates.

.PARAMETER Token
    GitHub token used by wingetcreate. Default: the WINGET_PAT environment
    variable. A classic PAT with the public_repo and workflow scopes (workflow
    lets wingetcreate bring the fork up to date); the account owning it
    must have a fork of microsoft/winget-pkgs. It is handed to wingetcreate
    through WINGET_CREATE_GITHUB_TOKEN, never on a command line, and only to
    the verified wingetcreate.

.PARAMETER SkipSignatureCheck
    Skip the Authenticode verification. For testing an unsigned local build
    only - refused together with -Submit.

.PARAMETER WingetCreateUrl
    For tests only: where to fetch wingetcreate from instead of the pinned
    release URL (e.g. a file:/// URL of a local copy). Whatever it fetches
    must still match the pinned SHA-256 and signer.

.EXAMPLE
    publish.ps1 -Version 0.1.5
    Generates and validates the manifests for 0.1.5. Submits nothing.

.EXAMPLE
    publish.ps1 -Version 0.1.6 -Submit
    Generates, validates and opens the pull request (needs WINGET_PAT).
#>

[CmdletBinding()]
param(
    [string]$Version,
    [string]$ReleaseDate,
    [string]$LocalFile,
    [switch]$Submit,
    [string]$Token,
    [switch]$SkipSignatureCheck,
    [string]$WingetCreateUrl
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

#------------------------------------------------------------------
# Constants
#------------------------------------------------------------------
$PackageIdentifier = 'PavelStupka.TandemCommander'
$SummaryMaxChars   = 900
$SummaryWrapColumn = 76

function Fail([string]$Message) { Write-Host "ERROR: $Message"; exit 1 }
function Warn([string]$Message) { Write-Host "WARNING: $Message" }

# An installer whose signature was not checked is never submitted.
if ($Submit -and $SkipSignatureCheck) {
    Fail '-SkipSignatureCheck cannot be combined with -Submit: only a verified installer is submitted'
}

#------------------------------------------------------------------
# Locate the repository
#------------------------------------------------------------------
$ScriptDir     = Split-Path -Parent $MyInvocation.MyCommand.Path

# The pinned wingetcreate and its checks (feature 496).
$PinScript = Join-Path $ScriptDir 'wingetcreate-pin.ps1'
if (-not (Test-Path -LiteralPath $PinScript)) { Fail "not found: $PinScript" }
. $PinScript
if (-not $WingetCreateUrl) { $WingetCreateUrl = $WingetCreatePinnedUrl }
$RepoRoot      = Split-Path -Parent (Split-Path -Parent $ScriptDir)
$TemplateDir   = Join-Path $ScriptDir 'templates'
$IssPath       = Join-Path $RepoRoot 'setup\tandemcommander.iss'
$ChangelogPath = Join-Path $RepoRoot 'CHANGELOG.md'
$CodesignCfg   = Join-Path $RepoRoot 'tools\codesign\codesign.cfg'

foreach ($p in @($TemplateDir, $IssPath, $ChangelogPath)) {
    if (-not (Test-Path -LiteralPath $p)) { Fail "not found: $p (is this the Tandem Commander repository?)" }
}

#------------------------------------------------------------------
# Version: parameter, else MyAppVersion from the installer script
#------------------------------------------------------------------
if (-not $Version) {
    $m = Select-String -LiteralPath $IssPath -Pattern '^\s*#define\s+MyAppVersion\s+"([^"]+)"' |
         Select-Object -First 1
    if (-not $m) { Fail "could not read MyAppVersion from $IssPath - pass -Version" }
    $Version = $m.Matches[0].Groups[1].Value
}
if ($Version -notmatch '^\d+\.\d+\.\d+$') { Fail "version must look like 0.1.5, got '$Version'" }


#------------------------------------------------------------------
# Release date and release summary: from CHANGELOG.md
#------------------------------------------------------------------
$changelog = Get-Content -LiteralPath $ChangelogPath -Encoding UTF8
$headingPattern = '^##\s+\[' + [regex]::Escape($Version) + '\]\D*(\d{4}-\d{2}-\d{2})'
$headingIndex = -1
for ($i = 0; $i -lt $changelog.Count; $i++) {
    if ($changelog[$i] -match $headingPattern) {
        $headingIndex = $i
        if (-not $ReleaseDate) { $ReleaseDate = $Matches[1] }
        break
    }
}
if (-not $ReleaseDate) {
    $ReleaseDate = (Get-Date).ToString('yyyy-MM-dd')
    Warn "no CHANGELOG.md heading for $Version - using today's date $ReleaseDate"
}
if ($ReleaseDate -notmatch '^\d{4}-\d{2}-\d{2}$') { Fail "release date must be YYYY-MM-DD, got '$ReleaseDate'" }

# Lead paragraph of the version's changelog section, flattened to plain text.
function Get-ReleaseSummary([string[]]$Lines, [int]$Start) {
    if ($Start -lt 0) { return $null }
    $collected = New-Object System.Collections.Generic.List[string]
    for ($i = $Start + 1; $i -lt $Lines.Count; $i++) {
        $line = $Lines[$i]
        if ($line -match '^#{1,6}\s') { break }
        if ($line.Trim().Length -eq 0) { if ($collected.Count -gt 0) { break } else { continue } }
        $collected.Add($line.Trim())
    }
    if ($collected.Count -eq 0) { return $null }

    $text = [string]::Join(' ', $collected)
    $text = $text -replace '\[([^\]]+)\]\([^)]*\)', '$1'   # markdown link -> its text
    $text = $text -replace '\*\*', ''                       # bold
    $text = $text -replace '`', ''                          # inline code
    # Typographic characters -> ASCII, so the manifest stays plain text.
    $text = $text -replace ([char]0x2014), '-' -replace ([char]0x2013), '-'
    $text = $text -replace ([char]0x201C), '"' -replace ([char]0x201D), '"'
    $text = $text -replace ([char]0x2018), "'" -replace ([char]0x2019), "'"
    $text = ($text -replace '\s+', ' ').Trim()

    if ($text.Length -gt $script:SummaryMaxChars) {
        $cut = $text.Substring(0, $script:SummaryMaxChars)
        $space = $cut.LastIndexOf(' ')
        if ($space -gt 0) { $cut = $cut.Substring(0, $space) }
        $text = $cut.TrimEnd(' ', ',', ';', '-') + '...'
    }
    return $text
}

# Wrap into a two-space indented YAML block scalar.
function Format-BlockScalar([string]$Text, [int]$Column) {
    $out = New-Object System.Collections.Generic.List[string]
    $line = ''
    foreach ($word in ($Text -split ' ')) {
        if ($line.Length -eq 0) { $line = $word }
        elseif (($line.Length + 1 + $word.Length) -le $Column) { $line = "$line $word" }
        else { $out.Add('  ' + $line); $line = $word }
    }
    if ($line.Length -gt 0) { $out.Add('  ' + $line) }
    return [string]::Join("`n", $out)
}

$summaryText = Get-ReleaseSummary -Lines $changelog -Start $headingIndex
if (-not $summaryText) {
    $summaryText = "Tandem Commander $Version. See the release notes for the full list of changes."
    Warn "no lead paragraph found in CHANGELOG.md for $Version - using a generic release summary"
}
$ReleaseSummary = Format-BlockScalar -Text $summaryText -Column $SummaryWrapColumn

#------------------------------------------------------------------
# Rendering
#------------------------------------------------------------------
function Render-Template([string]$Name, [hashtable]$Values) {
    $path = Join-Path $script:TemplateDir $Name
    if (-not (Test-Path -LiteralPath $path)) { Fail "template not found: $path" }
    $text = [System.IO.File]::ReadAllText($path)

    # 1. Substitute the placeholders. RELEASE_SUMMARY owns its whole line, so
    #    the indented block scalar it expands to keeps the surrounding layout.
    foreach ($key in $Values.Keys) { $text = $text.Replace('{{' + $key + '}}', [string]$Values[$key]) }
    if ($text -match '\{\{([A-Z_0-9]+)\}\}') { Fail "$Name still contains the placeholder {{$($Matches[1])}}" }
    $text = $text -replace "`r`n", "`n"

    # 2. Drop the authoring comments; keep only the schema line, then add a
    #    short provenance header. Submitted manifests stay clean and the
    #    explanations live in the template, where they are maintained.
    $body = New-Object System.Collections.Generic.List[string]
    foreach ($line in ($text -split "`n")) {
        if ($line.TrimStart().StartsWith('#')) {
            if ($line -match '^#\s*yaml-language-server:') { $body.Add($line) }
            continue
        }
        if ($body.Count -le 1 -and $line.Trim().Length -eq 0) { continue }
        $body.Add($line)
    }
    $body.Insert(1, '# Generated by tools/winget/publish.ps1 in the Tandem Commander repository.')
    while ($body.Count -gt 0 -and $body[$body.Count - 1].Trim().Length -eq 0) { $body.RemoveAt($body.Count - 1) }
    return ([string]::Join("`n", $body) + "`n")
}

# Feature 571: the packages are offered under the GPL version 3 or later since the
# release after 0.8.0 - so the template says. An older version that is submitted
# again keeps the licence it was published under.
function Set-LicenceOfVersion([string]$Yaml, [string]$ForVersion) {
    if ([version]$ForVersion -gt [version]'0.8.0') { return $Yaml }
    $old = $Yaml.Replace('License: GPL-3.0-or-later', 'License: GPL-2.0-or-later').Replace('/blob/main/doc/license/license_gpl3.txt', '/blob/main/LICENSE')
    if ($old -notmatch '(?m)^License: GPL-2\.0-or-later$' -or $old -match 'gpl3|GPL-3') { Fail "the licence of $ForVersion (GPL-2.0-or-later) could not be written" }
    return $old
}

$values = @{
    VERSION         = $Version
    RELEASE_DATE    = $ReleaseDate
    RELEASE_SUMMARY = $ReleaseSummary
    SHA256          = 'SHA256PLACEHOLDER'   # replaced once the installer is hashed
}

#------------------------------------------------------------------
# The installer: locate, verify, hash
#------------------------------------------------------------------
$installerYaml = Render-Template -Name 'installer.yaml.in' -Values $values
if ($installerYaml -notmatch 'InstallerUrl:\s*(\S+)') { Fail 'installer.yaml.in produced no InstallerUrl' }
$InstallerUrl = $Matches[1]

if ($LocalFile) {
    if (-not (Test-Path -LiteralPath $LocalFile)) { Fail "local installer not found: $LocalFile" }
    $installerPath = (Resolve-Path -LiteralPath $LocalFile).Path
    $installerOrigin = 'local file'
} else {
    $installerPath = Join-Path $env:TEMP ("tandemcommander-winget-$Version-x64-setup.exe")
    Write-Host "Downloading $InstallerUrl"
    try {
        [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
        Invoke-WebRequest -Uri $InstallerUrl -OutFile $installerPath -UseBasicParsing
    } catch {
        Fail "could not download the release asset: $($_.Exception.Message)"
    }
    $installerOrigin = 'GitHub release'
}

$installerItem = Get-Item -LiteralPath $installerPath
if ($installerItem.Length -lt 1MB) { Fail "the installer is only $($installerItem.Length) bytes - wrong file?" }

$fileVersion = $installerItem.VersionInfo.ProductVersion
if ($fileVersion -and -not $fileVersion.StartsWith($Version)) {
    Warn "the installer reports version '$fileVersion' but $Version is being published"
}

if ($SkipSignatureCheck) {
    Warn 'Authenticode verification skipped - do NOT submit this run'
} else {
    if (-not (Test-Path -LiteralPath $CodesignCfg)) { Fail "not found: $CodesignCfg" }
    $thumb = $null
    foreach ($line in (Get-Content -LiteralPath $CodesignCfg)) {
        if ($line -match '^\s*thumbprint\s*=\s*(.+?)\s*$') { $thumb = $Matches[1] }
    }
    if (-not $thumb) { Fail "could not read 'thumbprint' from $CodesignCfg" }
    $sig = Get-AuthenticodeSignature -LiteralPath $installerPath
    if ($sig.Status -ne 'Valid') { Fail "the installer is not validly signed (status: $($sig.Status))" }
    if ($sig.SignerCertificate.Thumbprint -ne $thumb.ToUpper()) {
        Fail "the installer is signed by an unexpected certificate ($($sig.SignerCertificate.Subject))"
    }
}

$Sha256 = (Get-FileHash -LiteralPath $installerPath -Algorithm SHA256).Hash
$installerYaml = $installerYaml.Replace('SHA256PLACEHOLDER', $Sha256)

#------------------------------------------------------------------
# Banner
#------------------------------------------------------------------
$submitText = if ($Submit) { 'yes' } else { 'no (generate and validate only)' }

Write-Host ''
Write-Host '============================================================'
Write-Host ' Tandem Commander - winget manifests'
Write-Host '============================================================'
Write-Host (' Package       : {0}' -f $PackageIdentifier)
Write-Host (' Version       : {0}' -f $Version)
Write-Host (' Release date  : {0}' -f $ReleaseDate)
Write-Host (' Installer     : {0} ({1:N0} bytes)' -f $installerOrigin, $installerItem.Length)
Write-Host (' SHA256        : {0}' -f $Sha256)
Write-Host (' Scope         : machine')
Write-Host (' Submit        : {0}' -f $submitText)
Write-Host '============================================================'
Write-Host ''

#------------------------------------------------------------------
# Write the manifests
#------------------------------------------------------------------
$OutDir = Join-Path $ScriptDir ('manifests\' + $Version)
if (Test-Path -LiteralPath $OutDir) { Remove-Item -LiteralPath $OutDir -Recurse -Force }
New-Item -ItemType Directory -Path $OutDir -Force | Out-Null

$utf8 = New-Object System.Text.UTF8Encoding($false)
$written = @(
    @{ File = "$PackageIdentifier.yaml";              Text = (Render-Template -Name 'version.yaml.in' -Values $values) },
    @{ File = "$PackageIdentifier.installer.yaml";    Text = $installerYaml },
    @{ File = "$PackageIdentifier.locale.en-US.yaml"; Text = (Set-LicenceOfVersion -Yaml (Render-Template -Name 'locale.en-US.yaml.in' -Values $values) -ForVersion $Version) }
)
foreach ($w in $written) {
    $path = Join-Path $OutDir $w.File
    [System.IO.File]::WriteAllText($path, ($w.Text -replace "`n", "`r`n"), $utf8)
    Write-Host ('Wrote {0}' -f $path)
}

#------------------------------------------------------------------
# Validate
#------------------------------------------------------------------
$wingetCmd = Get-Command winget -ErrorAction SilentlyContinue
if ($wingetCmd) {
    Write-Host ''
    # winget comes from PATH: it never gets the token through the environment.
    $validation = Invoke-WithoutToken { & $wingetCmd.Source validate --manifest $OutDir 2>&1 | Out-String }
    Write-Host $validation.Trim()
    if ($validation -notmatch 'Manifest validation succeeded') {
        Fail 'winget validate rejected the manifests'
    }
} else {
    Warn 'winget is not available here - manifests not validated locally (wingetcreate validates on submit)'
}

#------------------------------------------------------------------
# Submit
#------------------------------------------------------------------
if (-not $Submit) {
    Write-Host ''
    Write-Host 'Manifests ready. Review them, then re-run with -Submit to open the pull request.'
    exit 0
}

# The pinned wingetcreate, checked in a private folder of its own - before
# the token is looked up, so a failed check never gets as far as the token.
Write-Host ''
try {
    $wc = Get-VerifiedWingetCreate -Url $WingetCreateUrl
} catch {
    Fail "wingetcreate not run: $($_.Exception.Message)"
}
$submitExit = 1
try {
    Write-Host "wingetcreate $WingetCreateVersion verified: SHA-256 $WingetCreateSha256, signed by Microsoft Corporation (from $($wc.Source))"

    # Does it start? Still without the token. The pinned release is
    # framework-dependent: it needs the .NET runtime it was built for, from
    # its installed location (the .NET loader variables are not inherited).
    $probe = Invoke-WingetCreate -Exe $wc.Path -Arguments @('--help') -Capture
    if (Test-DotNetHostFailure $probe.ExitCode) {
        $first = (($probe.Output -split "`r?`n") | Where-Object { $_.Trim() } | Select-Object -First 1)
        $hex = '0x{0:X8}' -f $probe.ExitCode
        Fail "wingetcreate $WingetCreateVersion cannot start ($hex`: $first) - it needs the .NET $WingetCreateDotNetMajor runtime (x64), e.g. winget install Microsoft.DotNet.Runtime.$WingetCreateDotNetMajor"
    }

    if (-not $Token) { $Token = $env:WINGET_PAT }
    if (-not $Token) {
        Fail 'no GitHub token - pass -Token or set WINGET_PAT (classic PAT with the public_repo and workflow scopes)'
    }

    Write-Host "Submitting to microsoft/winget-pkgs via $($wc.Path)"

    # The token goes over in the environment rather than on the command line:
    # wingetcreate warns that --token can end up in a log, which matters most in
    # CI, where the run log is kept and readable. See https://aka.ms/winget-create-token.
    # Invoke-WingetCreate sets it for this one run and removes it again.
    $submitExit = (Invoke-WingetCreate -Exe $wc.Path -Arguments @('submit', $OutDir) -Token $Token).ExitCode
} finally {
    Remove-Item -LiteralPath $wc.Folder -Recurse -Force -ErrorAction SilentlyContinue
}
if ($submitExit -ne 0) {
    Write-Host ''
    Write-Host 'If wingetcreate reported that the fork could not be synced: the fork of'
    Write-Host 'microsoft/winget-pkgs is behind commits that change workflow files, and a token'
    Write-Host 'without the workflow scope may not push those. Either press "Sync fork" on the'
    Write-Host 'fork''s GitHub page and run again, or add the workflow scope to the token.'
    Write-Host 'See tools/winget/README.md, Troubleshooting.'
    Fail "wingetcreate submit failed with exit code $submitExit"
}

Write-Host ''
Write-Host "Pull request opened for $PackageIdentifier $Version."
exit 0
