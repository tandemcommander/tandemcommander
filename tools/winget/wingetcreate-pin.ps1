<#
.SYNOPSIS
    The pinned wingetcreate release and the checks that run before it is
    given the publishing token. Dot-sourced by publish.ps1 (and by the probe
    of feature 496); defines variables and functions only.

.DESCRIPTION
    publish.ps1 -Submit hands a GitHub token to wingetcreate. That token can
    write the account's public repositories, release assets included, so only
    one exact file is ever run: the wingetcreate.exe of the release pinned
    below, placed into a new private folder and checked there - SHA-256 equal
    to the pin, Authenticode signature valid, signed by Microsoft Corporation
    through a Microsoft code-signing CA - immediately before it runs.

    A wingetcreate found on PATH is never run. When it is a plain file it is
    copied into the private folder and the copy is checked; a copy that is not
    the pinned file is discarded and the pinned release is downloaded instead.
    (On a developer machine PATH usually holds the WindowsApps alias, a reparse
    point that cannot be hashed; in CI an earlier step can put anything first
    on PATH.)

    Moving to a newer wingetcreate: tools\winget\README.md, "Updating the
    pinned wingetcreate". Change the version and the SHA-256 below together.

    Feature 496 (named -pin so that it is never mistaken for wingetcreate itself). Windows PowerShell 5.1 compatible. ASCII only.
#>

#------------------------------------------------------------------
# The pin - version and SHA-256 change together (README)
#------------------------------------------------------------------
$WingetCreateVersion       = '1.28.1.0'
$WingetCreateSha256        = '63D980BA79E97042395BD6EB5992C2DB9E01E9E7A8A22958A95C288F27310413'
$WingetCreatePinnedUrl     = "https://github.com/microsoft/winget-create/releases/download/v$WingetCreateVersion/wingetcreate.exe"
$WingetCreateSignerSubject = 'CN=Microsoft Corporation, O=Microsoft Corporation, L=Redmond, S=Washington, C=US'
$WingetCreateIssuerPrefix  = 'CN=Microsoft Code Signing PCA'

# Returns $null when the file at $Path is the pinned wingetcreate, otherwise
# the reason it is not. Checks the hash first: a file that is not the pinned
# one is refused before its signature is even looked at.
function Test-WingetCreateFile([string]$Path, [string]$Sha256 = $script:WingetCreateSha256) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { return "not a file: $Path" }
    $item = Get-Item -LiteralPath $Path -Force
    if ($item.Attributes -band [System.IO.FileAttributes]::ReparsePoint) { return "a reparse point, not a plain file: $Path" }

    $actual = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
    if ($actual -ne $Sha256.ToUpperInvariant()) {
        return "SHA-256 mismatch: expected $($Sha256.ToUpperInvariant()), got $actual"
    }

    $sig = Get-AuthenticodeSignature -LiteralPath $Path
    if ($sig.Status -ne 'Valid') { return "the Authenticode signature is not valid (status: $($sig.Status))" }
    $cert = $sig.SignerCertificate
    if (-not $cert) { return 'no signer certificate' }
    if ($cert.Subject -cne $script:WingetCreateSignerSubject) {
        return "unexpected signer: $($cert.Subject)"
    }
    if (-not $cert.Issuer.StartsWith($script:WingetCreateIssuerPrefix, [System.StringComparison]::Ordinal)) {
        return "unexpected issuer of the signing certificate: $($cert.Issuer)"
    }
    return $null
}

# Puts the pinned wingetcreate into a new private folder and checks it there.
# Returns @{ Path; Folder; Source } - the caller runs Path and removes Folder
# when done. Throws (after removing the folder) when no checked copy can be
# had; nothing it fetched has been run by then.
function Get-VerifiedWingetCreate([string]$Url = $script:WingetCreatePinnedUrl) {
    $folder = Join-Path ([System.IO.Path]::GetTempPath()) ('tc-wingetcreate-' + [guid]::NewGuid().ToString('N'))
    if (Test-Path -LiteralPath $folder) { throw "the private folder already exists: $folder" }
    New-Item -ItemType Directory -Path $folder -ErrorAction Stop | Out-Null
    $exe = Join-Path $folder 'wingetcreate.exe'
    try {
        $source = $null

        # A wingetcreate on PATH: never run; a plain file may stand in for the
        # download, but only through a copy that passes the checks.
        $onPath = Get-Command -Name 'wingetcreate' -CommandType Application -ErrorAction SilentlyContinue |
                  Select-Object -First 1
        if ($onPath) {
            $pathFile = $onPath.Source
            $pathItem = Get-Item -LiteralPath $pathFile -Force -ErrorAction SilentlyContinue
            $why = $null
            if (-not $pathItem) { $why = 'cannot be read' }
            elseif ($pathItem.Attributes -band [System.IO.FileAttributes]::ReparsePoint) { $why = 'an app alias or link, not a plain file' }
            elseif ($pathItem.Extension -ne '.exe') { $why = 'not an .exe' }
            else {
                try {
                    Copy-Item -LiteralPath $pathFile -Destination $exe -ErrorAction Stop
                    $why = Test-WingetCreateFile -Path $exe
                } catch {
                    $why = "cannot be copied: $($_.Exception.Message)"
                }
                if ($why) {
                    if (Test-Path -LiteralPath $exe) { Remove-Item -LiteralPath $exe -Force -ErrorAction Stop }
                } else { $source = "PATH ($pathFile)" }
            }
            if (-not $source) {
                Write-Host "Not using the wingetcreate on PATH ($pathFile): $why - using the pinned release $script:WingetCreateVersion."
            }
        }

        if (-not $source) {
            Write-Host "Downloading wingetcreate $script:WingetCreateVersion from $Url"
            try {
                [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
                Invoke-WebRequest -Uri $Url -OutFile $exe -UseBasicParsing
            } catch {
                throw "could not download wingetcreate: $($_.Exception.Message)"
            }
            $source = $Url
        }

        # The check that counts: on the copy in the private folder, which is
        # the file that will run.
        $why = Test-WingetCreateFile -Path $exe
        if ($why) { throw "the downloaded wingetcreate is not the pinned release $script:WingetCreateVersion - $why" }

        return @{ Path = $exe; Folder = $folder; Source = $source }
    } catch {
        Remove-Item -LiteralPath $folder -Recurse -Force -ErrorAction SilentlyContinue
        throw
    }
}

# Runs $Action with the publishing token removed from this process's
# environment, so a child process (winget validate) cannot inherit it.
function Invoke-WithoutToken([scriptblock]$Action) {
    $names = @('WINGET_PAT', 'WINGET_CREATE_GITHUB_TOKEN')
    $saved = @{}
    foreach ($n in $names) {
        $v = [Environment]::GetEnvironmentVariable($n, 'Process')
        if ($null -ne $v) { $saved[$n] = $v; [Environment]::SetEnvironmentVariable($n, $null, 'Process') }
    }
    try { & $Action }
    finally { foreach ($n in $saved.Keys) { [Environment]::SetEnvironmentVariable($n, $saved[$n], 'Process') } }
}
