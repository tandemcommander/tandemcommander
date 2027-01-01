<#
.SYNOPSIS
    Feature 441 probe: the installer installs the licence texts the notices promise (the GPL text,
    doc\third_party.txt, doc\license\*.txt with the LGPL 2.1 text and 7-Zip's licence) - the same set
    as the portable ZIP - and the uninstaller removes them.

.DESCRIPTION
    Compiles a COPY of the installer script (-Iss, default setup\tandemcommander.iss) under %TEMP%:
    the copy gets its own AppId and AppName (so it never meets the maintainer's installation, its
    uninstall entry or its previous folder), no [Icons] and no [Run] entries (no shortcut is written
    or replaced, nothing is started) and SourceDir = <repository>\setup (the relative sources resolve
    as in the real compile). Everything else - [Files], [Code], compression - is the script as it is.
    Then a silent per-user install into %TEMP%\tc441_inst\app, the checks, the silent uninstall.
      L1  every expected licence file is installed, byte-equal to its source in the repository
          (the list is written out here, not taken from the packer)
      L2  the installed LICENSE.txt / doc\ files are exactly the portable ZIP's set
          (tools\portable\make_portable_zip.py licence_files())
      L3  7-Zip itself is installed (plugins\7zip\7za.dll) - the licence travels with it
      L4  the installer's [Code] did not fail: the install exited 0
      U1  the uninstaller removed every licence file and the doc folder
      U2  the uninstaller removed its uninstall entry (HKCU ...\Uninstall\<probe AppId>_is1)
      R1  HKCU\Software\Tandem Commander is the same before and after (the product key is not touched)
    -UpgradeFrom <older script>: L0 installs a build of the older script first, the script under test is
    installed over it into the same folder (acceptance scenario 3: an update adds the texts).
    The negative control is the installer script of main before the fix (-Iss <a copy of it>): L1 / L2 FAIL.
    No program window is started; still run through tools\run_on_hidden_desktop.ps1.
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [string]$Iss,
    [string]$Label = 'run',
    [string]$UpgradeFrom,
    [string]$OutFile
)
$ErrorActionPreference = 'Stop'
$Repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..\..')).Path
if (-not $Iss) { $Iss = Join-Path $Repo 'setup\tandemcommander.iss' }
$Iss = (Resolve-Path -LiteralPath $Iss).Path
$Root = Join-Path $env:TEMP 'tc441_inst'
$ProbeAppId = '{{6B0E5C2A-4E1D-4C1B-9A41-000000000441}'
$UninstKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{6B0E5C2A-4E1D-4C1B-9A41-000000000441}_is1'
$script:Lines = New-Object System.Collections.ArrayList
$script:Fails = 0
function Out([string]$s) { Write-Host $s; [void]$script:Lines.Add($s) }
function Row([string]$Id, [bool]$Ok, [string]$Facts) {
    $v = if ($Ok) { 'PASS' } else { $script:Fails++; 'FAIL' }
    Out ("{0} {1} {2}" -f $Id, $v, $Facts)
}
function Same-Bytes([string]$A, [string]$B) {
    if (-not ([IO.File]::Exists($A) -and [IO.File]::Exists($B))) { return $false }
    $x = [IO.File]::ReadAllBytes($A); $y = [IO.File]::ReadAllBytes($B)
    if ($x.Length -ne $y.Length) { return $false }
    for ($i = 0; $i -lt $x.Length; $i++) { if ($x[$i] -ne $y[$i]) { return $false } }
    return $true
}
function Product-Key-Hash {
    $f = Join-Path $Root ('prodkey_' + [Guid]::NewGuid().ToString('N') + '.reg')
    & reg.exe export 'HKCU\Software\Tandem Commander' $f /y *> $null
    if ($LASTEXITCODE -ne 0) { return 'absent' }
    $h = (Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash
    Remove-Item -LiteralPath $f -Force
    return $h
}
function Find-Iscc {
    foreach ($p in @((Join-Path $env:ProgramFiles 'Inno Setup 7\ISCC.exe'), (Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6\ISCC.exe'))) {
        if ($p -and (Test-Path -LiteralPath $p)) { return $p }
    }
    $c = Get-Command iscc -ErrorAction SilentlyContinue
    if ($c) { return $c.Source }
    throw 'ISCC.exe not found'
}

Out ("installer licence probe ({0}) - script {1}" -f $Label, $Iss)
if (Test-Path -LiteralPath (Join-Path $Root 'app\unins000.exe')) { throw "a probe installation is still in $Root - uninstall it first" }
if (Test-Path -LiteralPath $UninstKey) { throw "the probe's uninstall entry exists already: $UninstKey" }
if (Test-Path -LiteralPath $Root) { Remove-Item -LiteralPath $Root -Recurse -Force }
[void][IO.Directory]::CreateDirectory($Root)
$App = Join-Path $Root 'app'
$keyBefore = Product-Key-Hash

# the expected licence files: installed name -> source in the repository (the contract list, written out)
$Expected = [ordered]@{ 'LICENSE.txt' = (Join-Path $Repo 'doc\license\license_gpl3.txt'); 'doc\third_party.txt' = (Join-Path $Repo 'doc\third_party.txt') }
foreach ($f in (Get-ChildItem -LiteralPath (Join-Path $Repo 'doc\license') -Filter '*.txt' | Sort-Object Name)) { $Expected['doc\license\' + $f.Name] = $f.FullName }
$Expected['doc\license\license_lgpl21.txt'] = Join-Path $Repo 'src\plugins\7zip\7za\DOC\copying.txt'
$Expected['doc\license\7zip_license.txt'] = Join-Path $Repo 'src\plugins\7zip\7za\DOC\License.txt'

# a probe copy of an installer script, compiled to <Root>\out\<Name>.exe; FALSE when ISCC refused it
function Build-Probe([string]$IssPath, [string]$Name) {
    $text = [IO.File]::ReadAllText($IssPath)
    $issLines = $text -split "`r?`n"
    $outLines = New-Object System.Collections.ArrayList
    $section = ''
    $appIdDone = $false
    foreach ($l in $issLines) {
        if ($l -match '^\s*\[([A-Za-z]+)\]\s*$') { $section = $Matches[1].ToLower() }
        if ($l -match '^#define MyAppName ') { [void]$outLines.Add('#define MyAppName "TC licence probe"'); continue }
        if ($section -eq 'setup' -and $l -match '^AppId=') { [void]$outLines.Add('AppId=' + $ProbeAppId); $appIdDone = $true; continue }
        if (($section -eq 'icons' -or $section -eq 'run') -and $l -notmatch '^\s*\[') { continue }
        [void]$outLines.Add($l)
        if ($l -match '^\s*\[Setup\]\s*$') { [void]$outLines.Add('SourceDir=' + (Join-Path $Repo 'setup')) }
    }
    if (-not $appIdDone) { throw "no AppId line in [Setup] of $IssPath" }
    $probeIss = Join-Path $Root ($Name + '.iss')
    [IO.File]::WriteAllText($probeIss, ($outLines -join "`r`n"), (New-Object Text.UTF8Encoding($true)))
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $eap = $ErrorActionPreference; $ErrorActionPreference = 'Continue'   # ISCC writes its errors to stderr
    $cl = @(& $script:Iscc '/Q' ('/O' + (Join-Path $Root 'out')) ('/F' + $Name) $probeIss 2>&1 | ForEach-Object { "$_" })
    $isccExit = $LASTEXITCODE
    $ErrorActionPreference = $eap
    $ok = ($isccExit -eq 0) -and (Test-Path -LiteralPath (Join-Path $Root ('out\' + $Name + '.exe')))
    Row ('C0' + $(if ($Name -ne 'probe-setup') { '-' + $Name } else { '' })) $ok ("{0}: ISCC exit {1} in {2:n1} s {3}" -f (Split-Path -Leaf $IssPath), $isccExit, $sw.Elapsed.TotalSeconds, (($cl | Select-Object -Last 3) -join ' | '))
    return $ok
}
function Install-Probe([string]$Name) {
    $log = Join-Path $Root ($Name + '-install.log')
    $p = Start-Process -FilePath (Join-Path $Root ('out\' + $Name + '.exe')) -ArgumentList @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/CURRENTUSER', ('/DIR="{0}"' -f $App), ('/LOG="{0}"' -f $log)) -PassThru -Wait
    return $p.ExitCode
}

$script:Iscc = Find-Iscc
if ($UpgradeFrom) {
    # acceptance scenario 3: an installation of the older script first, the script under test over it
    if (-not (Build-Probe (Resolve-Path -LiteralPath $UpgradeFrom).Path 'old-setup')) { if ($OutFile) { $script:Lines | Set-Content -LiteralPath $OutFile -Encoding UTF8 }; exit 99 }
}
if (-not (Build-Probe $Iss 'probe-setup')) { if ($OutFile) { $script:Lines | Set-Content -LiteralPath $OutFile -Encoding UTF8 }; exit 99 }
if ($UpgradeFrom) {
    $c = Install-Probe 'old-setup'
    $oldLic = @($Expected.Keys | Where-Object { Test-Path -LiteralPath (Join-Path $App $_) }).Count
    Row 'L0' ($c -eq 0) ("older installation: exit code {0}, licence files present {1}" -f $c, $oldLic)
}
$c = Install-Probe 'probe-setup'
Row 'L4' ($c -eq 0) ("install exit code {0}" -f $c)

try {
    $missing = @(); $differ = @()
    foreach ($k in $Expected.Keys) {
        $inst = Join-Path $App $k
        if (-not (Test-Path -LiteralPath $inst)) { $missing += $k }
        elseif (-not (Same-Bytes $inst $Expected[$k])) { $differ += $k }
    }
    Row 'L1' (($missing.Count -eq 0) -and ($differ.Count -eq 0)) ("{0} expected; missing: {1}; differ: {2}" -f $Expected.Count, ($missing -join ', '), ($differ -join ', '))

    $installed = @()
    if (Test-Path -LiteralPath (Join-Path $App 'LICENSE.txt')) { $installed += 'LICENSE.txt' }
    if (Test-Path -LiteralPath (Join-Path $App 'doc')) {
        $installed += @(Get-ChildItem -LiteralPath (Join-Path $App 'doc') -Recurse -File | ForEach-Object { $_.FullName.Substring($App.Length + 1) })
    }
    $installed = @($installed | ForEach-Object { $_.ToLower() } | Sort-Object)
    # the portable ZIP's licence set, from the packer itself (a script file: no quoting through the command line)
    $pyFile = Join-Path $Root 'zipset.py'
    $pyErr = Join-Path $Root 'zipset.err'
    [IO.File]::WriteAllLines($pyFile, @(
            'import sys',
            'sys.path.insert(0, sys.argv[1])',
            'import make_portable_zip as m',
            'for rel, _ in m.licence_files():',
            '    print(rel.replace("/", "\\"))'))
    $eap = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    $zipOut = @(& python -I $pyFile (Join-Path $Repo 'tools\portable') 2> $pyErr)
    $pyExit = $LASTEXITCODE
    $ErrorActionPreference = $eap
    $zipSet = @($zipOut | ForEach-Object { "$_".Trim().ToLower() } | Where-Object { $_ } | Sort-Object)
    $pyMsg = if ($pyExit -ne 0) { ' python exit {0}: {1}' -f $pyExit, ((Get-Content -LiteralPath $pyErr | Select-Object -Last 1) -join '') } else { '' }
    $diff = @()
    if ($zipSet.Count -and $installed.Count) { $diff = @(Compare-Object -ReferenceObject $zipSet -DifferenceObject $installed | ForEach-Object { ('{0}{1}' -f $_.SideIndicator, $_.InputObject) }) }
    Row 'L2' (($pyExit -eq 0) -and ($zipSet.Count -gt 0) -and ($installed.Count -gt 0) -and ($diff.Count -eq 0)) ("ZIP set {0}, installed {1}; differences: {2}{3}" -f $zipSet.Count, $installed.Count, ($diff -join ', '), $pyMsg)

    $dll = Join-Path $App 'plugins\7zip\7za.dll'
    Row 'L3' (Test-Path -LiteralPath $dll) ("7za.dll installed: {0}" -f (Test-Path -LiteralPath $dll))
}
finally {
    $unins = Join-Path $App 'unins000.exe'
    if (Test-Path -LiteralPath $unins) {
        # the time covers the whole uninstall: -Wait already waits for the copy the uninstaller runs from
        # %TEMP%; the loop is a safety net in case it does not
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $u = Start-Process -FilePath $unins -ArgumentList @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART') -PassThru -Wait
        while ($sw.Elapsed.TotalSeconds -lt 120 -and ((Test-Path -LiteralPath $unins) -or (Test-Path -LiteralPath $UninstKey))) { Start-Sleep -Milliseconds 500 }
        $left = @($Expected.Keys | Where-Object { Test-Path -LiteralPath (Join-Path $App $_) })
        $docLeft = Test-Path -LiteralPath (Join-Path $App 'doc')
        Row 'U1' (($left.Count -eq 0) -and -not $docLeft) ("uninstall exit {0} after {1:n1} s; licence files left: {2}; doc folder left: {3}" -f $u.ExitCode, $sw.Elapsed.TotalSeconds, ($left -join ', '), $docLeft)
        Row 'U2' (-not (Test-Path -LiteralPath $UninstKey)) ("uninstall entry left: {0}" -f (Test-Path -LiteralPath $UninstKey))
    }
    else { Row 'U1' $false 'no uninstaller in the probe folder (the install failed)' }
    $keyAfter = Product-Key-Hash
    Row 'R1' ($keyBefore -eq $keyAfter) ("product key {0} -> {1}" -f $keyBefore.Substring(0, [Math]::Min(12, $keyBefore.Length)), $keyAfter.Substring(0, [Math]::Min(12, $keyAfter.Length)))
}
Out ("SUMMARY {0}: {1} FAIL" -f $Label, $script:Fails)
if ($OutFile) { $script:Lines | Set-Content -LiteralPath $OutFile -Encoding UTF8 }
if ($script:Fails -eq 0 -and (Test-Path -LiteralPath $Root)) { Remove-Item -LiteralPath $Root -Recurse -Force -ErrorAction SilentlyContinue }
exit $script:Fails
