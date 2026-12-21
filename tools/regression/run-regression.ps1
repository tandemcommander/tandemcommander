<#
.SYNOPSIS
    Runs the long-path / Unicode regression suite of Tandem Commander in Windows Sandbox (feature 523).

.DESCRIPTION
    One command: starts Windows Sandbox without a window (wsb start; no network, no clipboard, printer, audio
    or video redirection), shares the repository and the build read-only and the output folder writable, opens
    the sandbox's user session on a hidden desktop (tools\run_on_hidden_desktop.ps1 + wsb connect), and runs the
    suite in four states:

        cp1250-lpe1   code page 1250, LongPathsEnabled 1
        cp1250-lpe0   code page 1250, LongPathsEnabled 0
        utf8-lpe1     code page 65001 ("Beta: Use Unicode UTF-8"), LongPathsEnabled 1
        utf8-lpe0     code page 65001, LongPathsEnabled 0

    Every code page is written to the registry and the sandbox restarted (GDI decodes with the boot's code page,
    feature 464). In each state the tests browse, copy, move, delete, rename, find, view, compare, pack and unpack
    run over generated names (accented, Chinese, emoji, decomposed, unpaired surrogate) and paths of 259, 260,
    300, 1,000 and 32,000 characters. A row FAILS when the program crashed (ended, stopped answering, showed its
    crash window, wrote a bug report or dump, or the Application log of the sandbox holds a crash or hang event
    of tandemcommander.exe - checked after the suite closed the program) or when items are missing or wrong on
    the disk. Rules: specs\523-regression-suite\contracts\results.md; README: tools\regression\README.md.

    The host is not changed: nothing is written to its registry, clipboard or visible desktop. The sandbox is
    stopped at the end, also after an error.

.PARAMETER Build
    A Release tree (build.cmd full release) or an unpacked portable ZIP. Default:
    <OPENSAL_BUILD_DIR or build>\tandemcommander\Release_x64. A Debug tree does not start in the sandbox.
.PARAMETER Out
    A new or empty folder for the results. Default %TEMP%\tc-regression-<yyyyMMdd-HHmmss>.
.PARAMETER States
    Comma-separated states (see above). Default all four.
.PARAMETER Tests
    Comma-separated groups: browse, copy, move, delete, rename, find, view, compare, pack, unpack. Default all.
.PARAMETER Manifest
    Path inside the sandbox of another manifest (negative control of the disk verification), e.g.
    C:\map\out\bad_manifest.csv for a file put into -Out.
.PARAMETER KeepSandbox
    Leave the sandbox running at the end (for inspection; stop it with "wsb stop --id <id>").
.PARAMETER Minutes
    Overall time limit (default 240).

.OUTPUTS
    <Out>\summary.txt (one line per row: state, test, PASS / FAIL / KNOWN, reasons), host.log, and per state:
    results.jsonl, suite.log, state.txt (measured code page and LongPathsEnabled), shots\, verify\,
    Application.evtx, events.txt, dumps\, reports\.
    Exit code: the number of FAIL rows (at most 100); 101 no Windows Sandbox (wsb.exe), 102 a sandbox already runs, 103 no
    tandemcommander.exe in -Build, 104 -Out not empty, 105 bad option, 106 the sandbox did not become ready.

.EXAMPLE
    powershell -NoProfile -ExecutionPolicy Bypass -File tools\regression\run-regression.ps1
.EXAMPLE
    powershell -NoProfile -ExecutionPolicy Bypass -File tools\regression\run-regression.ps1 -States utf8-lpe0 -Tests view
#>
[CmdletBinding()]
param(
    [string]$Build,
    [string]$Out,
    [string]$States = 'cp1250-lpe1,cp1250-lpe0,utf8-lpe1,utf8-lpe0',
    [string]$Tests = 'all',
    [string]$Manifest = '',
    [switch]$KeepSandbox,
    [int]$Minutes = 240
)
$ErrorActionPreference = 'Stop'
$Repo = (Resolve-Path (Join-Path (Split-Path -Parent $MyInvocation.MyCommand.Path) '..\..')).Path
$AllStates = @{ 'cp1250-lpe1' = @('1250', 1); 'cp1250-lpe0' = @('1250', 0); 'utf8-lpe1' = @('65001', 1); 'utf8-lpe0' = @('65001', 0) }
$AllTests = @('all', 'browse', 'copy', 'move', 'delete', 'rename', 'find', 'view', 'compare', 'pack', 'unpack')

function Quit([int]$code, [string]$msg) { Write-Output ('REFUSED ({0}): {1}' -f $code, $msg); exit $code }
$stateList = @($States -split ',' | ForEach-Object { $_.Trim() } | Where-Object { $_ })
foreach ($s in $stateList) { if (-not $AllStates.ContainsKey($s)) { Quit 105 "unknown state '$s' (cp1250-lpe1, cp1250-lpe0, utf8-lpe1, utf8-lpe0)" } }
foreach ($t in @($Tests -split ',' | ForEach-Object { $_.Trim() } | Where-Object { $_ })) { if ($AllTests -notcontains $t) { Quit 105 "unknown test group '$t'" } }
if ($Tests -match '\s') { Quit 105 '-Tests must not hold spaces' }
if ($Manifest -and $Manifest -match '[\s"]') { Quit 105 '-Manifest must not hold spaces or quotes' }
if (-not $Build) { $bd = $(if ($env:OPENSAL_BUILD_DIR) { $env:OPENSAL_BUILD_DIR } else { Join-Path $Repo 'build' }); $Build = Join-Path $bd 'tandemcommander\Release_x64' }
if (-not (Test-Path -LiteralPath (Join-Path $Build 'tandemcommander.exe'))) { Quit 103 "no tandemcommander.exe in $Build" }
$Build = (Resolve-Path -LiteralPath $Build).Path
$wsbExe = (Get-Command wsb.exe -ErrorAction SilentlyContinue)
if (-not $wsbExe) { Quit 101 'Windows Sandbox command line (wsb.exe) not found - turn on the Windows Sandbox feature' }
if (-not $Out) { $Out = Join-Path $env:TEMP ('tc-regression-' + (Get-Date -Format 'yyyyMMdd-HHmmss')) }
if (Test-Path -LiteralPath $Out) { if (@(Get-ChildItem -LiteralPath $Out -Force | Where-Object { $_.Name -notmatch '\.csv$' }).Count) { Quit 104 "the output folder $Out is not empty" } }
else { [void][IO.Directory]::CreateDirectory($Out) }
$Out = (Resolve-Path -LiteralPath $Out).Path
$Log = Join-Path $Out 'host.log'
function Say([string]$s) { $l = ('{0} {1}' -f (Get-Date -Format 'HH:mm:ss'), $s); Write-Output $l; Add-Content -LiteralPath $Log -Value $l -Encoding UTF8 }
# wsb writes its expected failures (while the sandbox starts) to stderr: never terminating
function Wsb([string[]]$A) { $ErrorActionPreference = 'Continue'; $r = & $wsbExe.Source @A 2>&1; return (($r | ForEach-Object { "$_" }) -join "`n").Trim() }
$running = Wsb @('list', '--raw')
if ($running -match '[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-') { Quit 102 "a Windows Sandbox already runs ($running) - only one instance is possible" }

# host state before (read only): the program's registry key and the clipboard text - nothing is written
function Host-Snapshot {
    $h = ''
    $tmp = Join-Path $env:TEMP ('tc523host-' + [guid]::NewGuid().ToString('N') + '.reg')
    & cmd.exe /c "reg export `"HKCU\Software\Tandem Commander`" `"$tmp`" /y >nul 2>&1"
    # SHA-256 through .NET: Get-FileHash is a script cmdlet that Windows PowerShell does not find when it is
    # started from PowerShell 7 (PSModulePath then lists the 7.x Utility module first)
    if (Test-Path -LiteralPath $tmp) {
        $h = [BitConverter]::ToString((New-Object Security.Cryptography.SHA256Managed).ComputeHash([IO.File]::ReadAllBytes($tmp))).Replace('-', '')
        Remove-Item -LiteralPath $tmp -Force
    }
    else { $h = '(no key)' }
    $c = ''
    try { Add-Type -AssemblyName System.Windows.Forms; if ([Windows.Forms.Clipboard]::ContainsText()) { $c = [Windows.Forms.Clipboard]::GetText() } } catch { $c = '(unreadable)' }
    $ch = [BitConverter]::ToString((New-Object Security.Cryptography.SHA256Managed).ComputeHash([Text.Encoding]::UTF8.GetBytes($c))).Replace('-', '').Substring(0, 16)
    return "registry $h; clipboard sha $ch"
}
# which program put the host's clipboard there (a changed clipboard during a run is usually the person at the
# machine copying something; the sandbox has no clipboard redirection) - process name only, never the content
function Clipboard-Owner {
    try {
        if (-not ('Tc523Host.Clip' -as [type])) {
            Add-Type -Namespace Tc523Host -Name Clip -MemberDefinition '[DllImport("user32.dll")] public static extern IntPtr GetClipboardOwner(); [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);'
        }
        $w = [Tc523Host.Clip]::GetClipboardOwner(); if ($w -eq [IntPtr]::Zero) { return '(none)' }
        $procId = [uint32]0; [void][Tc523Host.Clip]::GetWindowThreadProcessId($w, [ref]$procId)
        return (Get-Process -Id $procId -ErrorAction Stop).ProcessName
    }
    catch { return '(unknown)' }
}
$hostBefore = Host-Snapshot

$script:Id = $null
$deadline = (Get-Date).AddMinutes($Minutes)
function Exec-System([string]$Cmd) { return (Wsb @('exec', '--id', $script:Id, '-r', 'System', '-c', $Cmd)) }
function Exec-User([string]$Cmd) { return (Wsb @('exec', '--id', $script:Id, '-r', 'ExistingLogin', '-c', $Cmd)) }
function Connect {
    $l = Join-Path $Out ('connect_' + (Get-Date -Format 'HHmmss') + '.log')
    $al = '-NoProfile -ExecutionPolicy Bypass -File "{0}" -Log "{1}" -WaitSeconds 30000 -CommandLine "wsb connect --id {2}"' -f (Join-Path $Repo 'tools\run_on_hidden_desktop.ps1'), $l, $script:Id
    Start-Process -WindowStyle Hidden -FilePath 'powershell.exe' -ArgumentList $al | Out-Null
}
function Wait-Ready([int]$Seconds = 600) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); $connected = $false; $lastConnect = 0
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        [void](Exec-System 'cmd /c echo sys > C:\map\out\ping_sys.txt')
        if (Test-Path -LiteralPath (Join-Path $Out 'ping_sys.txt')) {
            Remove-Item -LiteralPath (Join-Path $Out 'ping_sys.txt') -Force
            if (-not $connected -or ($sw.Elapsed.TotalSeconds - $lastConnect) -gt 120) { Connect; $connected = $true; $lastConnect = $sw.Elapsed.TotalSeconds; Start-Sleep -Seconds 15 }
            [void](Exec-User 'cmd /c echo usr > C:\map\out\ping_usr.txt')
            if (Test-Path -LiteralPath (Join-Path $Out 'ping_usr.txt')) { Remove-Item -LiteralPath (Join-Path $Out 'ping_usr.txt') -Force; Say 'sandbox ready (user session)'; return $true }
        }
        Start-Sleep -Seconds 5
    }
    return $false
}
function Set-Acp([string]$Cp) {
    $oem = $(if ($Cp -eq '65001') { '65001' } else { '852' }); $mac = $(if ($Cp -eq '65001') { '65001' } else { '10029' })
    foreach ($kv in @(@('ACP', $Cp), @('OEMCP', $oem), @('MACCP', $mac))) {
        [void](Exec-System ('cmd /c reg add HKLM\SYSTEM\CurrentControlSet\Control\Nls\CodePage /v ' + $kv[0] + ' /t REG_SZ /d ' + $kv[1] + ' /f'))
    }
    Say "code page $Cp written (OEM $oem, MAC $mac)"
}
function Restart-Sandbox {
    Say 'restarting the sandbox'
    [void](Exec-System 'shutdown /r /t 2')
    Start-Sleep -Seconds 40
    if (-not (Wait-Ready 900)) { throw 'the sandbox did not come back after the restart' }
}
function Read-Rows([string]$state) {
    $f = Join-Path $Out "$state\results.jsonl"
    if (-not (Test-Path -LiteralPath $f)) { return @() }
    return @(Get-Content -LiteralPath $f -Encoding UTF8 | Where-Object { $_.Trim() } | ForEach-Object { $_ | ConvertFrom-Json })
}

# the groups a state must report (review of 523: a state that ran no row, or stopped half-way, is a failure)
$wantGroups = $(if (@($Tests -split ',') -contains 'all') { @($AllTests | Where-Object { $_ -ne 'all' }) } else { @($Tests -split ',' | ForEach-Object { $_.Trim() } | Where-Object { $_ }) })
function Check-State([string]$state) {
    $why = @()
    $so = Join-Path $Out $state
    $done = Join-Path $so 'DONE'
    if (-not (Test-Path -LiteralPath $done)) { return @('the state did not finish (no DONE)') }
    $d = @(Get-Content -LiteralPath $done -Encoding UTF8)
    $exitLine = @($d | Where-Object { $_ -like 'suite-exit=*' }) | Select-Object -First 1
    $errLine = @($d | Where-Object { $_ -like 'error=*' }) | Select-Object -First 1
    if ($exitLine -ne 'suite-exit=0') { $why += "the suite did not end normally ($(if ($exitLine) { $exitLine } else { 'no exit code' }))" }
    if ($errLine -and $errLine -ne 'error=') { $why += ('the state script failed: ' + $errLine.Substring(6)) }
    if (-not (Test-Path -LiteralPath (Join-Path $so 'SUITE_DONE'))) { $why += 'the suite did not reach its end (no SUITE_DONE)' }
    $ran = @(); $gf = Join-Path $so 'groups.txt'
    if (Test-Path -LiteralPath $gf) { $ran = @(Get-Content -LiteralPath $gf | ForEach-Object { ($_ -split ' ')[0] }) }
    $missing = @($wantGroups | Where-Object { $ran -notcontains $_ })
    if ($missing.Count) { $why += ('groups not run: ' + ($missing -join ', ')) }
    # crash evidence the rows did not take (it came after a row's window, or outside every row): the state fails
    $crashRows = @(Read-Rows $state | Where-Object { @(@($_.Reasons) | Where-Object { $_ -like 'crash:*' }).Count -gt 0 }).Count
    if ($crashRows -eq 0) {
        $ev = 0; $evf = Join-Path $so 'events.txt'
        if (Test-Path -LiteralPath $evf) { $ev = @(Get-Content -LiteralPath $evf -Encoding UTF8 | Where-Object { $_ -match '\[(Application Error|Windows Error Reporting) 100[01]\]' -and $_ -match 'tandemcommander\.exe' }).Count }
        $dm = @(Get-ChildItem -LiteralPath (Join-Path $so 'dumps') -File -ErrorAction SilentlyContinue).Count
        $rp = @(Get-ChildItem -LiteralPath (Join-Path $so 'reports') -File -ErrorAction SilentlyContinue).Count
        if ($ev + $dm + $rp -gt 0) { $why += "crash evidence no row names: $ev Application-log event(s), $dm dump(s), $rp bug report(s)" }
    }
    return $why
}
# the sandbox's remote-session clients (one per wsb connect) outlive wsb stop: ended by the run that started them
function Session-Clients([string]$id) {
    return @(Get-CimInstance Win32_Process -Filter "Name='WindowsSandboxRemoteSession.exe'" -ErrorAction SilentlyContinue |
        Where-Object { $_.CommandLine -and $_.CommandLine.Contains($id) })
}
$script:ClientsLeft = 0

$summary = New-Object System.Collections.Generic.List[string]
$fails = 0; $notRun = @(); $script:NotReady = $false
try {
    Say ("run-regression: build {0}; states {1}; tests {2}; out {3}" -f $Build, ($stateList -join ','), $Tests, $Out)
    Say ("build version {0}" -f (Get-Item (Join-Path $Build 'tandemcommander.exe')).VersionInfo.FileVersion)
    Say ("host before: $hostBefore")
    $cfg = '<Configuration><Networking>Disable</Networking><ClipboardRedirection>Disable</ClipboardRedirection><PrinterRedirection>Disable</PrinterRedirection><AudioInput>Disable</AudioInput><VideoInput>Disable</VideoInput><ProtectedClient>Disable</ProtectedClient><MemoryInMB>8192</MemoryInMB></Configuration>'
    $j = Wsb @('start', '--raw', '-c', $cfg)
    try { $script:Id = ($j | ConvertFrom-Json).Id } catch { throw "wsb start did not answer with an id: $j" }
    if (-not $script:Id) { throw "wsb start did not answer with an id: $j" }
    Say "sandbox $($script:Id) started (no network, no clipboard redirection)"
    $sw = [Diagnostics.Stopwatch]::StartNew(); $shared = $false
    while (-not $shared -and $sw.Elapsed.TotalSeconds -lt 300) {
        Start-Sleep -Seconds 10
        $r = Wsb @('share', '--id', $script:Id, '-f', $Out, '-s', 'C:\map\out', '-w')
        [void](Exec-System 'cmd /c echo sys > C:\map\out\ping_share.txt')
        $shared = Test-Path -LiteralPath (Join-Path $Out 'ping_share.txt')
        if (-not $shared) { Say ('output share not ready: ' + $r) }
    }
    if (-not $shared) { throw 'the output folder could not be shared' }
    Remove-Item -LiteralPath (Join-Path $Out 'ping_share.txt') -Force
    foreach ($sh in @(@($Repo, 'C:\map\repo'), @($Build, 'C:\map\build'))) { $r = Wsb @('share', '--id', $script:Id, '-f', $sh[0], '-s', $sh[1]); if ($r) { Say ('share ' + $sh[1] + ': ' + $r) } }
    if (-not (Wait-Ready 600)) { $script:NotReady = $true; throw 'the sandbox did not become ready' }
    # crash dumps of the program into C:\dumps (copied out by each state)
    [void](Exec-System 'cmd /c mkdir C:\dumps')
    $w = 'HKLM\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\tandemcommander.exe'
    [void](Exec-System ('cmd /c reg add "' + $w + '" /v DumpFolder /t REG_EXPAND_SZ /d C:\dumps /f'))
    [void](Exec-System ('cmd /c reg add "' + $w + '" /v DumpType /t REG_DWORD /d 1 /f'))
    [void](Exec-System ('cmd /c reg add "' + $w + '" /v DumpCount /t REG_DWORD /d 50 /f'))
    [void](Exec-System 'cmd /c reg add "HKLM\SOFTWARE\Microsoft\Windows\Windows Error Reporting" /v DontShowUI /t REG_DWORD /d 1 /f')
    $cpDone = ''
    foreach ($s in $stateList) {
        if ((Get-Date) -gt $deadline) { Say "time limit reached - state $s not run"; $notRun += $s; continue }
        $cp = $AllStates[$s][0]; $lpe = $AllStates[$s][1]
        if ($cpDone -ne $cp) { Set-Acp $cp; Restart-Sandbox; $cpDone = $cp }
        [void](Exec-System ('cmd /c reg add HKLM\SYSTEM\CurrentControlSet\Control\FileSystem /v LongPathsEnabled /t REG_DWORD /d ' + $lpe + ' /f'))
        $so = Join-Path $Out $s; [void][IO.Directory]::CreateDirectory($so)
        Say "state $s (code page $cp, LongPathsEnabled $lpe) started"
        $cmd = 'powershell -NoProfile -ExecutionPolicy Bypass -STA -File C:\map\repo\tools\regression\sbx-state.ps1 -State ' + $s + ' -Out C:\map\out\' + $s + ' -Tests ' + $Tests
        if ($Manifest) { $cmd += ' -Manifest ' + $Manifest }
        $job = Start-Job -ScriptBlock { param($exe, $id, $c) & $exe exec --id $id -r ExistingLogin -c $c 2>&1 } -ArgumentList $wsbExe.Source, $script:Id, $cmd
        $done = Join-Path $so 'DONE'
        while (-not (Test-Path -LiteralPath $done) -and (Get-Date) -lt $deadline) {
            Start-Sleep -Seconds 15
            if ($job.State -ne 'Running' -and -not (Test-Path -LiteralPath $done)) {
                Start-Sleep -Seconds 20
                if (-not (Test-Path -LiteralPath $done)) { Say ("state $s : the in-sandbox run ended without DONE: " + ((Receive-Job $job -ErrorAction SilentlyContinue | Out-String).Trim())); break }
            }
        }
        Remove-Job $job -Force -ErrorAction SilentlyContinue
        if (-not (Test-Path -LiteralPath $done)) { Say "state $s did not finish"; $notRun += $s }
        $rows = Read-Rows $s
        Say ("state {0}: {1} rows, {2} FAIL, {3} KNOWN" -f $s, $rows.Count, @($rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count, @($rows | Where-Object { $_.Verdict -eq 'KNOWN' }).Count)
    }
}
catch { Say ('ERROR: ' + $_.Exception.Message); $notRun += 'run' }
finally {
    if ($script:Id -and -not $KeepSandbox) {
        [void](Wsb @('stop', '--id', $script:Id)); Say "sandbox $($script:Id) stopped"
        Start-Sleep -Seconds 3
        foreach ($c in (Session-Clients $script:Id)) { Say "session client $($c.ProcessId) of the sandbox ended"; Stop-Process -Id $c.ProcessId -Force -ErrorAction SilentlyContinue }
        Start-Sleep -Seconds 2
        $script:ClientsLeft = @(Session-Clients $script:Id).Count
    }
    elseif ($script:Id) { Say "sandbox $($script:Id) kept running (-KeepSandbox)" }
    foreach ($s in $stateList) {
        $st = Join-Path $Out "$s\state.txt"
        if (Test-Path -LiteralPath $st) { $summary.Add("# " + ((Get-Content -LiteralPath $st -Encoding UTF8 | Select-Object -First 4) -join ' ; ')) }
        foreach ($r in (Read-Rows $s)) {
            $summary.Add(('{0,-12} {1,-28} {2,-5} {3}{4}' -f $s, $r.Test, $r.Verdict, ((@($r.Reasons) -join '; ')), $(if ($r.Known) { ' [known: ' + $r.Known + ']' } else { '' })))
            if ($r.Verdict -eq 'FAIL') { $fails++ }
        }
        if ($notRun -notcontains $s -and $notRun -notcontains 'run') {
            foreach ($why in (Check-State $s)) { $summary.Add(('{0,-12} {1,-28} FAIL  harness: {2}' -f $s, '(state)', $why)); $fails++ }
        }
    }
    foreach ($s in $notRun) { $summary.Add(('{0,-12} {1,-28} FAIL  not run / not finished' -f $s, '(state)')); $fails++ }
    $hostAfter = Host-Snapshot
    $summary.Add("# host before: $hostBefore")
    $summary.Add("# host after:  $hostAfter  (unchanged: $($hostBefore -eq $hostAfter); clipboard owner now: $(Clipboard-Owner))")
    if ($script:ClientsLeft -gt 0) { $summary.Add(('{0,-12} {1,-28} FAIL  host: {2} session client(s) of the sandbox still run' -f '(host)', '(processes)', $script:ClientsLeft)); $fails++ }
    else { $summary.Add("# host processes: no session client of the sandbox left") }
    $pass = @($summary | Where-Object { $_ -match '^\S+\s+\S+\s+PASS' }).Count
    $known = @($summary | Where-Object { $_ -match '^\S+\s+\S+\s+KNOWN' }).Count
    $summary.Add("# total: PASS $pass, FAIL $fails, KNOWN $known")
    [IO.File]::WriteAllLines((Join-Path $Out 'summary.txt'), $summary, (New-Object Text.UTF8Encoding($true)))
    foreach ($l in $summary) { Say $l }
}
if ($script:NotReady) { exit 106 }
exit ([Math]::Min($fails, 100))
