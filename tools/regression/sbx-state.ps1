<#
.SYNOPSIS
    One state of the long-path / Unicode regression suite (feature 523), run INSIDE Windows Sandbox in the user
    session by run-regression.ps1 (wsb exec -r ExistingLogin). Never on the maintainer's machine.
.DESCRIPTION
    The host has already set the code page (and restarted the sandbox), LongPathsEnabled and the WER LocalDumps
    folder C:\dumps (as System). This script: copies the build from the read-only share to C:\TC, generates the
    test data in C:\T once, starts the program once to create a fresh configuration and keeps a copy of it
    (every row starts from that copy), records the measured state, runs suite.ps1, then copies the Application
    event log, the crash dumps and the program's bug reports to the output folder and writes DONE.
#>
param(
    [Parameter(Mandatory = $true)][string]$State,
    [Parameter(Mandatory = $true)][string]$Out,
    [string]$Build = 'C:\map\build',
    [string]$Tests = 'all',
    [string]$Manifest = ''
)
$ErrorActionPreference = 'Continue'
if ($env:USERNAME -ne 'WDAGUtilityAccount') { Write-Output 'NOT RUN: inside Windows Sandbox only'; exit 3 }
[void][IO.Directory]::CreateDirectory($Out)
$log = Join-Path $Out 'state.log'
function L([string]$s) { Add-Content -LiteralPath $log -Value ('{0:HH:mm:ss} {1}' -f (Get-Date), $s) -Encoding UTF8 }
Add-Type -AssemblyName System.Drawing
if (-not ('Tc523.LP' -as [type])) { Add-Type -Path (Join-Path $PSScriptRoot 'native.cs') -ReferencedAssemblies System.Drawing }
$t0 = Get-Date
# what the host checks (feature 523 review): the suite's exit code (-1 = never started) and any error of this script
$suiteExit = -1; $errText = ''
try {
    L "state $State start; user $env:USERNAME; build $Build"
    $exe = 'C:\TC\tandemcommander.exe'
    $stamp = (Get-Item -LiteralPath (Join-Path $Build 'tandemcommander.exe')).LastWriteTimeUtc.Ticks.ToString() + '|' + $Build
    $stampFile = 'C:\TC\.source'
    if (-not (Test-Path -LiteralPath $stampFile) -or (Get-Content -LiteralPath $stampFile -Raw).Trim() -ne $stamp) {
        if (Test-Path 'C:\TC') { Remove-Item 'C:\TC' -Recurse -Force -ErrorAction SilentlyContinue }
        & robocopy $Build 'C:\TC' /E /NFL /NDL /NJH /NJS /NP | Out-Null
        Set-Content -LiteralPath $stampFile -Value $stamp
        # a new build: a new configuration
        & cmd.exe /c 'reg delete "HKCU\Software\Tandem Commander" /f >nul 2>&1'
        Remove-Item -LiteralPath (Join-Path $env:TEMP 'tc523_config.reg') -Force -ErrorAction SilentlyContinue
        L ('build copied; version ' + (Get-Item $exe).VersionInfo.FileVersion)
    }
    if (-not (Test-Path -LiteralPath 'C:\T\_manifest.csv')) {
        L 'generating test data'
        & (Join-Path $PSScriptRoot 'make_testdata.ps1') -Root 'C:\T' -Force *> (Join-Path $Out 'make_testdata.log')
        L ('test data: ' + (Test-Path -LiteralPath 'C:\T\_manifest.csv'))
    }
    # the manifest the rows were verified against, kept with the results (and the base of a disk negative control)
    Copy-Item -LiteralPath 'C:\T\_manifest.csv' -Destination (Join-Path $Out 'manifest.csv') -Force -ErrorAction SilentlyContinue
    $cfg = Join-Path $env:TEMP 'tc523_config.reg'
    if (-not (Test-Path -LiteralPath $cfg)) {
        # first start: the program creates its configuration; any box it shows is answered with OK
        $p = Start-Process -FilePath $exe -ArgumentList @('-l', 'C:\', '-r', 'C:\') -PassThru
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 40 -and -not $p.HasExited) {
            foreach ($h in [Tc523.Win]::Top([uint32]$p.Id)) {
                if ([Tc523.Win]::Cls($h) -eq '#32770') { L ('warm-up box: ' + [Tc523.LP]::Esc([Tc523.Win]::Text($h))); [void][Tc523.Win]::Post($h, 0x0111, 1, 0) }
            }
            Start-Sleep -Milliseconds 500
        }
        L ('warm-up: main window ' + ($p.MainWindowHandle -ne [IntPtr]::Zero))
        [void]$p.CloseMainWindow(); [void]$p.WaitForExit(20000)
        if (-not $p.HasExited) { L 'warm-up: still running - killed'; $p.Kill(); Start-Sleep 2 }
        $k = 'HKCU\Software\Tandem Commander\Settings\Configuration'
        & reg.exe add $k /v 'Language' /t REG_SZ /d 'english.slg' /f | Out-Null
        & reg.exe add "$k\Confirmation" /v 'Close Salamander' /t REG_DWORD /d 0 /f | Out-Null
        & cmd.exe /c "reg export `"HKCU\Software\Tandem Commander`" `"$cfg`" /y >nul 2>&1"
        L ('configuration kept: ' + (Test-Path -LiteralPath $cfg))
    }
    $nls = Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\Nls\CodePage'
    $fs = Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\FileSystem'
    $st = @(
        "State:              $State",
        "Measured ACP/OEMCP: $([Tc523.Sys]::GetACP()) / $([Tc523.Sys]::GetOEMCP())",
        "Registry ACP/OEMCP/MACCP: $($nls.ACP) / $($nls.OEMCP) / $($nls.MACCP)",
        "LongPathsEnabled:   registry $($fs.LongPathsEnabled), process $([Tc523.Sys]::LongPaths())",
        "Program:            $exe $((Get-Item $exe).VersionInfo.FileVersion)",
        "Windows:            $([Environment]::OSVersion.VersionString)",
        "Started:            $(Get-Date -Format s)"
    )
    Set-Content -LiteralPath (Join-Path $Out 'state.txt') -Value $st -Encoding UTF8
    $a = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-STA', '-File', (Join-Path $PSScriptRoot 'suite.ps1'), '-Exe', $exe, '-StateOut', $Out, '-StateName', $State, '-Tests', $Tests)
    if ($Manifest) { $a += @('-Manifest', $Manifest) }
    L ('suite: ' + ($a -join ' '))
    & powershell.exe @a *> (Join-Path $Out 'suite.console.txt')
    $suiteExit = $LASTEXITCODE
    L "suite exit $suiteExit"
}
catch { $errText = $_.Exception.Message; L ('ERROR ' + $errText + ' @ ' + $_.ScriptStackTrace) }
finally {
    try {
        & wevtutil.exe epl Application (Join-Path $Out 'Application.evtx') /ow:true 2>&1 | Out-Null
        Get-WinEvent -FilterHashtable @{ LogName = 'Application'; StartTime = $t0 } -ErrorAction SilentlyContinue |
            Where-Object { $_.Level -le 3 } |
            ForEach-Object { '{0:HH:mm:ss} [{1} {2}] {3}' -f $_.TimeCreated, $_.ProviderName, $_.Id, ($_.Message -replace '\s+', ' ') } |
            Set-Content -LiteralPath (Join-Path $Out 'events.txt') -Encoding UTF8
        $dd = Join-Path $Out 'dumps'
        foreach ($f in @(Get-ChildItem 'C:\dumps' -File -ErrorAction SilentlyContinue)) { [void][IO.Directory]::CreateDirectory($dd); Move-Item -LiteralPath $f.FullName -Destination $dd -Force }
        $rd = Join-Path $Out 'reports'
        foreach ($f in @(Get-ChildItem (Join-Path $env:LOCALAPPDATA 'Tandem Commander') -Filter 'TC*.TXT' -ErrorAction SilentlyContinue)) { [void][IO.Directory]::CreateDirectory($rd); Move-Item -LiteralPath $f.FullName -Destination $rd -Force }
    }
    catch { if (-not $errText) { $errText = 'collect: ' + $_.Exception.Message }; L ('collect ERROR ' + $_.Exception.Message) }
    L 'DONE'
    # the host fails the state unless this says suite-exit=0 and no error
    Set-Content -LiteralPath (Join-Path $Out 'DONE') -Value @('DONE', "suite-exit=$suiteExit", ('error=' + ($errText -replace '[\r\n]+', ' ')))
}
