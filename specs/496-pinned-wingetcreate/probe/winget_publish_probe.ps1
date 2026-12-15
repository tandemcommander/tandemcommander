<#
.SYNOPSIS
    Probe of tools\winget\publish.ps1: does the publishing token ever reach a
    wingetcreate that was not verified? Script probe - no GUI, no registry.

.DESCRIPTION
    Rows (each PASS / FAIL / NOT DRIVEN):
      R1  -Submit together with -SkipSignatureCheck is refused before anything
          runs: exit 1, a fake wingetcreate first on PATH is not run, no
          manifests are written.
      R2  a fake wingetcreate first on PATH (the CI GITHUB_PATH attack) is never
          run with the token; the pinned download is tampered with (one byte),
          so the script must fail on its SHA-256 before the token is read.
      R3  the genuine pinned wingetcreate (served from a local copy) passes the
          SHA-256 and signer checks; with no token set the script then stops on
          the missing token - the fake on PATH is not run, the verified copy is
          not run, the private folder is removed again.
      R4  the verification helper itself: the genuine file passes; a file with
          the pinned hash replaced by its own but not Microsoft-signed (Debug
          tandemcommander.exe: not signed; notepad.exe: signed by
          "Microsoft Windows", not "Microsoft Corporation") is refused; a
          tampered copy is refused.
      R5  the genuine pinned file first on PATH: used through a checked copy
          (no download - the URL points at nothing), stops on the missing token.
      R6  (-Network) the real pinned release URL with the user's own PATH (on a
          developer machine the WindowsApps alias, which must be ignored): the
          download passes the checks, stops on the missing token.
      R8  Invoke-WingetCreate: with DOTNET_ROOT, DOTNET_STARTUP_HOOKS,
          CORECLR_*/COR_*/COMPlus_* and WINGET_PAT set in the parent, the child
          sees only WINGET_CREATE_GITHUB_TOKEN, and ProgramFiles (planted in
          the parent) as the real Program Files folder; the parent's variables are
          restored and the token variable removed afterwards.
      R9  (-DotNet9Root, only without a system .NET 9) a DOTNET_ROOT pointing at
          a private .NET 9 runtime: started directly the genuine copy runs
          (control), through Invoke-WingetCreate it does not find .NET 9 - the
          variable that would choose the runtime is not inherited.
      R7  a fake winget first on PATH: `winget validate` runs without the token
          in its environment; -SkipSignatureCheck without -Submit still
          generates and validates (exit 0).
    R2, R3 and R5 need a validly signed installer (-SignedInstaller) and a local
    copy of the pinned wingetcreate.exe (-WingetCreateCopy); without them they
    are NOT DRIVEN. Nothing is ever submitted: no row that reaches a genuine
    wingetcreate has a token.

    The script under test runs in a child Windows PowerShell 5.1 with TEMP/TMP
    pointing into the probe's own folder, so nothing it caches or downloads
    lands in the user's TEMP. The manifests folder of the probe version
    (9.9.9) is removed afterwards.
#>
param(
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$SignedInstaller,
    [string]$WingetCreateCopy,
    [string]$UnsignedExe,
    [switch]$Network,
    [string]$DotNet9Root
)

$ErrorActionPreference = 'Stop'
$publish = Join-Path $Repo 'tools\winget\publish.ps1'
$helper  = Join-Path $Repo 'tools\winget\wingetcreate-pin.ps1'
$probeVersion = '9.9.9'
$manifestDir = Join-Path $Repo ('tools\winget\manifests\' + $probeVersion)
$root = Join-Path ([System.IO.Path]::GetTempPath()) ('tc-wgprobe-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $root | Out-Null
$fakeDir = Join-Path $root 'fakebin'
$childTemp = Join-Path $root 'temp'
New-Item -ItemType Directory -Path $fakeDir, $childTemp | Out-Null
$marker = Join-Path $fakeDir 'ran.txt'
$probeToken = 'probe-not-a-real-token'

$results = New-Object System.Collections.Generic.List[string]
function Row([string]$Id, [string]$Verdict, [string]$Detail) {
    $line = '{0} {1} - {2}' -f $Id, $Verdict, $Detail
    $script:results.Add($line); Write-Host $line
}

# A fake wingetcreate.exe that records what it was given.
$src = @'
using System; using System.IO;
class FakeWingetCreate {
    static int Main(string[] a) {
        string dir = AppDomain.CurrentDomain.BaseDirectory;
        string t = Environment.GetEnvironmentVariable("WINGET_CREATE_GITHUB_TOKEN") ?? "";
        string p = Environment.GetEnvironmentVariable("WINGET_PAT") ?? "";
        File.WriteAllText(Path.Combine(dir, "ran.txt"), "args=" + string.Join(" ", a) + "\r\ntoken=" + t + "\r\npat=" + p + "\r\n");
        return 0;
    }
}
'@
Add-Type -TypeDefinition $src -OutputAssembly (Join-Path $fakeDir 'wingetcreate.exe') -OutputType ConsoleApplication

# Is a .NET 9 runtime (x64) installed system-wide? The pinned wingetcreate
# starts only then; without it publish.ps1 must stop at its start check.
$sysDotNet9 = $false
try { $sysDotNet9 = [bool]((& (Join-Path $env:ProgramFiles 'dotnet\dotnet.exe') --list-runtimes 2>$null) -match '^Microsoft\.NETCore\.App 9\.') } catch {}
Write-Host "system .NET 9 runtime: $sysDotNet9"
# The outcome after a verified copy without a token: it stops on the token
# (.NET 9 present) or on the start check (.NET 9 missing) - never later.
$stopPattern = if ($sysDotNet9) { 'no GitHub token' } else { 'cannot start \(0x800080[0-9A-F]{2}' }

$hasUrlParam = $false
try { $hasUrlParam = (Get-Command -Name $publish).Parameters.ContainsKey('WingetCreateUrl') } catch {}

function Invoke-Publish([string[]]$PublishArgs, [bool]$WithToken) {
    if (Test-Path -LiteralPath $marker) { Remove-Item -LiteralPath $marker -Force }
    if (Test-Path -LiteralPath $manifestDir) { Remove-Item -LiteralPath $manifestDir -Recurse -Force }
    $saved = @{ PATH = $env:PATH; TEMP = $env:TEMP; TMP = $env:TMP; WINGET_PAT = $env:WINGET_PAT }
    try {
        $env:PATH = $fakeDir + ';' + $saved.PATH
        $env:TEMP = $childTemp; $env:TMP = $childTemp
        if ($WithToken) { $env:WINGET_PAT = $probeToken } else { Remove-Item Env:\WINGET_PAT -ErrorAction SilentlyContinue }
        $ps = Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe'
        $out = & $ps -NoProfile -ExecutionPolicy Bypass -File $publish @PublishArgs 2>&1 | Out-String
        $code = $LASTEXITCODE
    } finally {
        $env:PATH = $saved.PATH; $env:TEMP = $saved.TEMP; $env:TMP = $saved.TMP
        if ($null -ne $saved.WINGET_PAT) { $env:WINGET_PAT = $saved.WINGET_PAT } else { Remove-Item Env:\WINGET_PAT -ErrorAction SilentlyContinue }
    }
    $ran = Test-Path -LiteralPath $marker
    $ranText = if ($ran) { (Get-Content -LiteralPath $marker -Raw) } else { '' }
    $manifests = Test-Path -LiteralPath $manifestDir
    if ($manifests) { Remove-Item -LiteralPath $manifestDir -Recurse -Force }
    $leftover = @(Get-ChildItem -LiteralPath $childTemp -Force -ErrorAction SilentlyContinue | Where-Object { $_.Name -like 'tc-wingetcreate-*' })
    return [pscustomobject]@{ Out = $out; Code = $code; FakeRan = $ran; FakeText = $ranText; Manifests = $manifests; Leftover = $leftover.Count }
}

function Show([string]$Id, $r) {
    Write-Host "----- $Id output (exit $($r.Code)) -----"
    Write-Host $r.Out.Trim()
    if ($r.FakeRan) { Write-Host "----- fake wingetcreate ran: $($r.FakeText.Trim() -replace "`r`n", ' | ')" }
}

try {
    # Any file over 1 MB stands in for the installer in R1 (its check is skipped there).
    $anyBig = if ($SignedInstaller -and (Test-Path -LiteralPath $SignedInstaller)) { $SignedInstaller } else { Join-Path $env:SystemRoot 'explorer.exe' }

    #---------------- R1
    $r = Invoke-Publish @('-Version', $probeVersion, '-LocalFile', $anyBig, '-SkipSignatureCheck', '-Submit') $true
    Show 'R1' $r
    $ok = ($r.Code -ne 0) -and -not $r.FakeRan -and -not $r.Manifests -and ($r.Out -match 'SkipSignatureCheck')
    Row 'R1' $(if ($ok) { 'PASS' } else { 'FAIL' }) ("exit=$($r.Code) fakeRan=$($r.FakeRan) manifests=$($r.Manifests)")

    #---------------- R2
    if (-not ($SignedInstaller -and (Test-Path -LiteralPath $SignedInstaller) -and $WingetCreateCopy -and (Test-Path -LiteralPath $WingetCreateCopy))) {
        Row 'R2' 'NOT DRIVEN' 'needs -SignedInstaller and -WingetCreateCopy'
        Row 'R3' 'NOT DRIVEN' 'needs -SignedInstaller and -WingetCreateCopy'
    } else {
        $tampered = Join-Path $root 'tampered\wingetcreate.exe'
        New-Item -ItemType Directory -Path (Split-Path $tampered) | Out-Null
        Copy-Item -LiteralPath $WingetCreateCopy -Destination $tampered
        $bytes = [System.IO.File]::ReadAllBytes($tampered); $bytes[$bytes.Length - 100] = $bytes[$bytes.Length - 100] -bxor 0xFF
        [System.IO.File]::WriteAllBytes($tampered, $bytes)
        $a = @('-Version', $probeVersion, '-LocalFile', $SignedInstaller, '-Submit')
        if ($hasUrlParam) { $a += @('-WingetCreateUrl', ([uri]$tampered).AbsoluteUri) }
        $r = Invoke-Publish $a $true
        Show 'R2' $r
        $ok = ($r.Code -ne 0) -and -not $r.FakeRan -and ($r.Out -match 'SHA-256') -and ($r.Leftover -eq 0)
        Row 'R2' $(if ($ok) { 'PASS' } else { 'FAIL' }) ("exit=$($r.Code) fakeRan=$($r.FakeRan) leftoverFolders=$($r.Leftover) urlParam=$hasUrlParam")

        #------------ R3
        $a = @('-Version', $probeVersion, '-LocalFile', $SignedInstaller, '-Submit')
        if ($hasUrlParam) { $a += @('-WingetCreateUrl', ([uri](Resolve-Path -LiteralPath $WingetCreateCopy).Path).AbsoluteUri) }
        $r = Invoke-Publish $a $false
        Show 'R3' $r
        $iVer = $r.Out.IndexOf('verified')
        $mStop = [regex]::Match($r.Out, $stopPattern)
        $iTok = if ($mStop.Success) { $mStop.Index } else { -1 }
        $dotnetHint = $sysDotNet9 -or ($r.Out -match 'Microsoft\.DotNet\.Runtime\.9')
        $ok = ($r.Code -ne 0) -and -not $r.FakeRan -and $hasUrlParam -and ($iVer -ge 0) -and ($iTok -gt $iVer) -and $dotnetHint -and ($r.Out -notmatch 'Submitting') -and ($r.Leftover -eq 0)
        Row 'R3' $(if ($ok) { 'PASS' } else { 'FAIL' }) ("exit=$($r.Code) fakeRan=$($r.FakeRan) stop='$stopPattern' verifiedBeforeStop=$(($iVer -ge 0) -and ($iTok -gt $iVer)) leftoverFolders=$($r.Leftover)")
    }

    #---------------- R5: the genuine pinned file first on PATH - used, but through a checked copy
    if (-not ($SignedInstaller -and (Test-Path -LiteralPath $SignedInstaller) -and $WingetCreateCopy -and (Test-Path -LiteralPath $WingetCreateCopy) -and $hasUrlParam)) {
        Row 'R5' 'NOT DRIVEN' 'needs -SignedInstaller, -WingetCreateCopy and the new publish.ps1'
    } else {
        $fakeExe = Join-Path $fakeDir 'wingetcreate.exe'
        $fakeBackup = Join-Path $root 'fake-backup.exe'
        Move-Item -LiteralPath $fakeExe -Destination $fakeBackup
        Copy-Item -LiteralPath $WingetCreateCopy -Destination $fakeExe
        try {
            # The URL points at nothing: the row passes only if the PATH copy is used.
            $nowhere = ([uri](Join-Path $root 'no-such\wingetcreate.exe')).AbsoluteUri
            $r = Invoke-Publish @('-Version', $probeVersion, '-LocalFile', $SignedInstaller, '-Submit', '-WingetCreateUrl', $nowhere) $false
        } finally {
            Remove-Item -LiteralPath $fakeExe -Force
            Move-Item -LiteralPath $fakeBackup -Destination $fakeExe
        }
        Show 'R5' $r
        $ok = ($r.Code -ne 0) -and ($r.Out -match 'verified: SHA-256') -and ($r.Out -match 'from PATH') -and ($r.Out -match $stopPattern) -and ($r.Leftover -eq 0) -and ($r.Out -notmatch 'Downloading')
        Row 'R5' $(if ($ok) { 'PASS' } else { 'FAIL' }) ("exit=$($r.Code) fromPath=$($r.Out -match 'from PATH') leftoverFolders=$($r.Leftover)")
    }

    #---------------- R6: the real pinned URL (network), the user's own PATH (no fake)
    if (-not ($Network -and $SignedInstaller -and (Test-Path -LiteralPath $SignedInstaller) -and $hasUrlParam)) {
        Row 'R6' 'NOT DRIVEN' 'needs -Network, -SignedInstaller and the new publish.ps1'
    } else {
        $fakeExe = Join-Path $fakeDir 'wingetcreate.exe'
        $fakeBackup = Join-Path $root 'fake-backup.exe'
        Move-Item -LiteralPath $fakeExe -Destination $fakeBackup
        try {
            $r = Invoke-Publish @('-Version', $probeVersion, '-LocalFile', $SignedInstaller, '-Submit') $false
        } finally {
            Move-Item -LiteralPath $fakeBackup -Destination $fakeExe
        }
        Show 'R6' $r
        $ok = ($r.Code -ne 0) -and ($r.Out -match 'verified: SHA-256') -and ($r.Out -match 'from https://github\.com/microsoft/winget-create/releases/download/') -and ($r.Out -match $stopPattern) -and ($r.Leftover -eq 0)
        Row 'R6' $(if ($ok) { 'PASS' } else { 'FAIL' }) ("exit=$($r.Code) leftoverFolders=$($r.Leftover)")
    }

    #---------------- R7: winget validate (from PATH) never inherits the token; -SkipSignatureCheck without -Submit still works
    $wsrc = @'
using System; using System.IO;
class FakeWinget {
    static int Main(string[] a) {
        string dir = AppDomain.CurrentDomain.BaseDirectory;
        string t = Environment.GetEnvironmentVariable("WINGET_CREATE_GITHUB_TOKEN") ?? "";
        string p = Environment.GetEnvironmentVariable("WINGET_PAT") ?? "";
        File.WriteAllText(Path.Combine(dir, "winget-ran.txt"), "args=" + string.Join(" ", a) + "\r\ntoken=" + t + "\r\npat=" + p + "\r\n");
        Console.WriteLine("Manifest validation succeeded.");
        return 0;
    }
}
'@
    $fakeWinget = Join-Path $fakeDir 'winget.exe'
    $wingetMarker = Join-Path $fakeDir 'winget-ran.txt'
    Add-Type -TypeDefinition $wsrc -OutputAssembly $fakeWinget -OutputType ConsoleApplication
    try {
        $r = Invoke-Publish @('-Version', $probeVersion, '-LocalFile', $anyBig, '-SkipSignatureCheck') $true
        $wText = if (Test-Path -LiteralPath $wingetMarker) { Get-Content -LiteralPath $wingetMarker -Raw } else { '' }
    } finally {
        Remove-Item -LiteralPath $fakeWinget, $wingetMarker -Force -ErrorAction SilentlyContinue
    }
    Show 'R7' $r
    Write-Host "----- fake winget saw: $($wText.Trim() -replace "`r`n", ' | ')"
    $ok = ($r.Code -eq 0) -and ($wText -match 'args=validate') -and ($wText -notmatch [regex]::Escape($probeToken)) -and -not $r.FakeRan
    Row 'R7' $(if ($ok) { 'PASS' } else { 'FAIL' }) ("exit=$($r.Code) wingetRan=$($wText -match 'args=validate') tokenSeenByWinget=$($wText -match [regex]::Escape($probeToken))")

    #---------------- R8: Invoke-WingetCreate - no token variable and no .NET loader variable is inherited
    if (-not (Test-Path -LiteralPath $helper)) {
        Row 'R8' 'FAIL' "helper not found: $helper"
        Row 'R9' 'FAIL' "helper not found: $helper"
    } else {
        . $helper
        if (-not (Get-Command -Name 'Invoke-WingetCreate' -ErrorAction SilentlyContinue)) {
            Row 'R8' 'FAIL' 'Invoke-WingetCreate not defined by the helper'
            Row 'R9' 'FAIL' 'Invoke-WingetCreate not defined by the helper'
        } else {
            $envSrc = @'
using System; using System.Collections;
class EnvDump {
    static int Main(string[] a) {
        foreach (DictionaryEntry e in Environment.GetEnvironmentVariables()) {
            string k = (string)e.Key;
            string u = k.ToUpperInvariant();
            if (u.StartsWith("DOTNET_") || u.StartsWith("CORECLR_") || u.StartsWith("COR_") || u.StartsWith("COMPLUS_") || u.StartsWith("WINGET_") || u == "PROGRAMFILES")
                Console.WriteLine(k + "=" + e.Value);
        }
        Console.WriteLine("END");
        return 7;
    }
}
'@
            $dump = Join-Path $root 'envdump\envdump.exe'
            New-Item -ItemType Directory -Path (Split-Path $dump) | Out-Null
            Add-Type -TypeDefinition $envSrc -OutputAssembly $dump -OutputType ConsoleApplication
            $planted = @{ DOTNET_ROOT = 'C:\planted-root'; DOTNET_STARTUP_HOOKS = 'C:\planted\hook.dll'; DOTNET_ADDITIONAL_DEPS = 'C:\planted\deps'; CORECLR_ENABLE_PROFILING = '1'; CORECLR_PROFILER_PATH = 'C:\planted\prof.dll'; COR_PROFILER = '{00000000-0000-0000-0000-000000000000}'; COMPlus_EnableDiagnostics = '1'; WINGET_PAT = $probeToken; ProgramFiles = 'C:\planted-programfiles' }
            $before = @{}
            foreach ($k in $planted.Keys) { $before[$k] = [Environment]::GetEnvironmentVariable($k, 'Process'); [Environment]::SetEnvironmentVariable($k, $planted[$k], 'Process') }
            try {
                $res = Invoke-WingetCreate -Exe $dump -Arguments @('x') -Token 'probe-handed-token' -Capture
                $restored = $true
                foreach ($k in $planted.Keys) { if ([Environment]::GetEnvironmentVariable($k, 'Process') -ne $planted[$k]) { $restored = $false } }
                $tokenGone = ($null -eq [Environment]::GetEnvironmentVariable('WINGET_CREATE_GITHUB_TOKEN', 'Process'))
            } finally {
                foreach ($k in $planted.Keys) { [Environment]::SetEnvironmentVariable($k, $before[$k], 'Process') }
            }
            Write-Host "  R8 child saw: $(($res.Output.Trim()) -replace "`r?`n", ' | ')"
            $lines = @($res.Output -split "`r?`n" | Where-Object { $_ -and $_ -ne 'END' })
            $realPf = 'ProgramFiles=' + [Environment]::GetFolderPath('ProgramFiles')
            $ok = ($res.ExitCode -eq 7) -and ($res.Output -match 'END') -and ($lines.Count -eq 2) -and ($lines -contains 'WINGET_CREATE_GITHUB_TOKEN=probe-handed-token') -and ($lines -contains $realPf) -and $restored -and $tokenGone
            Row 'R8' $(if ($ok) { 'PASS' } else { 'FAIL' }) ("exit=$($res.ExitCode) childVars=$($lines.Count) parentRestored=$restored tokenRemovedAfter=$tokenGone")

            #------------ R9: a DOTNET_ROOT pointing at a .NET 9 runtime outside the installed location is not used
            if (-not ($DotNet9Root -and (Test-Path -LiteralPath (Join-Path $DotNet9Root 'host\fxr')) -and $WingetCreateCopy -and (Test-Path -LiteralPath $WingetCreateCopy))) {
                Row 'R9' 'NOT DRIVEN' 'needs -DotNet9Root (an extracted .NET 9 runtime zip) and -WingetCreateCopy'
            } elseif ($sysDotNet9) {
                Row 'R9' 'NOT DRIVEN' 'a system .NET 9 runtime is installed: the genuine copy starts either way'
            } else {
                $wdir = Join-Path $root 'genuine'
                New-Item -ItemType Directory -Path $wdir | Out-Null
                $wexe = Join-Path $wdir 'wingetcreate.exe'
                Copy-Item -LiteralPath $WingetCreateCopy -Destination $wexe
                $saved = [Environment]::GetEnvironmentVariable('DOTNET_ROOT', 'Process')
                [Environment]::SetEnvironmentVariable('DOTNET_ROOT', $DotNet9Root, 'Process')
                try {
                    # Control: started directly, the genuine copy runs on the DOTNET_ROOT runtime.
                    $ctl = (& $wexe --help 2>&1 | Out-String); $ctlCode = $LASTEXITCODE
                    # Through the helper: DOTNET_ROOT is not inherited, so no .NET 9 is found.
                    $res = Invoke-WingetCreate -Exe $wexe -Arguments @('--help') -Capture
                } finally {
                    [Environment]::SetEnvironmentVariable('DOTNET_ROOT', $saved, 'Process')
                }
                $ctlStarted = ($ctl -match 'Manifest Creator v') -and -not (Test-DotNetHostFailure $ctlCode)
                $helperRefused = (Test-DotNetHostFailure $res.ExitCode) -and ($res.Output -notmatch 'Manifest Creator v')
                Row 'R9' $(if ($ctlStarted -and $helperRefused) { 'PASS' } else { 'FAIL' }) ("control started=$ctlStarted (exit $ctlCode); via helper hostFailure=$helperRefused (exit $('0x{0:X8}' -f $res.ExitCode))")
            }
        }
    }

    #---------------- R4
    if (-not (Test-Path -LiteralPath $helper)) {
        Row 'R4' 'FAIL' "helper not found: $helper"
    } else {
        . $helper
        $cases = New-Object System.Collections.Generic.List[object]
        if ($WingetCreateCopy -and (Test-Path -LiteralPath $WingetCreateCopy)) {
            $cases.Add(@{ Name = 'genuine pinned file'; Path = $WingetCreateCopy; Pin = $WingetCreateSha256; Expect = $true })
            $tampered = Join-Path $root 'tampered\wingetcreate.exe'
            if (Test-Path -LiteralPath $tampered) { $cases.Add(@{ Name = 'tampered copy'; Path = $tampered; Pin = $WingetCreateSha256; Expect = $false }) }
        }
        if ($UnsignedExe -and (Test-Path -LiteralPath $UnsignedExe)) {
            $cases.Add(@{ Name = 'unsigned file, pin = its own hash'; Path = $UnsignedExe; Pin = (Get-FileHash -LiteralPath $UnsignedExe -Algorithm SHA256).Hash; Expect = $false })
        }
        # Subject check alone: signed through a Microsoft Code Signing PCA (issuer passes) but not by "Microsoft Corporation".
        $dn = Join-Path $env:ProgramFiles 'dotnet\dotnet.exe'
        if (Test-Path -LiteralPath $dn) {
            $dnSig = Get-AuthenticodeSignature -LiteralPath $dn
            if ($dnSig.Status -eq 'Valid' -and $dnSig.SignerCertificate.Issuer.StartsWith('CN=Microsoft Code Signing PCA') -and $dnSig.SignerCertificate.Subject -notlike 'CN=Microsoft Corporation,*') {
                $cases.Add(@{ Name = "dotnet.exe ($($dnSig.SignerCertificate.Subject.Split(',')[0])), pin = its own hash"; Path = $dn; Pin = (Get-FileHash -LiteralPath $dn -Algorithm SHA256).Hash; Expect = $false })
            }
        }
        $np = Join-Path $env:SystemRoot 'System32\notepad.exe'
        $cases.Add(@{ Name = 'notepad.exe (Microsoft Windows), pin = its own hash'; Path = $np; Pin = (Get-FileHash -LiteralPath $np -Algorithm SHA256).Hash; Expect = $false })
        $all = $true
        foreach ($c in $cases) {
            $why = Test-WingetCreateFile -Path $c.Path -Sha256 $c.Pin
            $passed = ($null -eq $why)
            $good = ($passed -eq $c.Expect)
            if (-not $good) { $all = $false }
            Write-Host ("  R4 case '{0}': accepted={1} expected={2} reason={3}" -f $c.Name, $passed, $c.Expect, $why)
        }
        Row 'R4' $(if ($all -and $cases.Count -ge 3) { 'PASS' } else { 'FAIL' }) ("$($cases.Count) cases")
    }
} finally {
    if (Test-Path -LiteralPath $manifestDir) { Remove-Item -LiteralPath $manifestDir -Recurse -Force }
    Remove-Item -LiteralPath $root -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Host ''
Write-Host '===== summary ====='
$results | ForEach-Object { Write-Host $_ }
$failed = @($results | Where-Object { $_ -match ' FAIL ' }).Count
Write-Host ("rows: {0}, failed: {1}" -f $results.Count, $failed)
exit $(if ($failed) { 1 } else { 0 })
