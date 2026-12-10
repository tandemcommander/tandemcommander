<#
.SYNOPSIS
    Feature 451 probe: the Git Client's progress window, the strip and the taskbar for long
    operations - shown after 1.5 s and never for a quick one, the phases of a slow fetch, Cancel
    of a network step (and what it left), the two-step pull and its cancel with the local changes
    restored, the one-step pull that cannot be cancelled and says why, a commit whose hook runs
    long (Cancel off, the hook's message kept), a failed push (the error view, the taskbar red),
    Run in Background and View > Operation Progress, Esc never cancelling, the option that keeps
    the window away, the window following its tab, a clone and its cancel.

.DESCRIPTION
    Fixture under %TEMP%\tc451, built here with plain git and no network: a bare remote
    remote.git (about 1,500 objects), the window's clone work, another clone other that moves
    the remote like a colleague. The window's remote is reached through the ext:: transport and
    slow_transport.py, which waits and throttles as the control file slow.ctl says
    ("<delay ms> <bytes per second>"), so the operations take seconds and Git prints its real
    phases. GIT_CONFIG_GLOBAL points to a fixture file (identity, protocol.ext.allow=always);
    GIT_CONFIG_NOSYSTEM=1.

    Observed through the Git window's probe seam: TcGit.ProgressHwnd (the active tab's visible
    progress window), TcGit.StripKind (0 none, 1 running, 2 done, 3 cancelled, 4 failed, 5 the
    window's own error, 6 a progress that is no run), TcGit.TaskbarState (0 none, 1 normal,
    2 indeterminate, 3 error), TcGit.Busy; the progress window's controls by their ids
    (gcprogress.h). NOT DRIVEN: the foreground rules, the taskbar flash, Narrator, 150 % and
    High Contrast, sign-in prompts (no input desktop, no network) - person checks.

    Rows: QUICK, FETCH-WINDOW, FETCH-CLOSES, FETCH-CANCEL, PULL-STEPS, PULL-CANCEL-RESTORE,
    PULL-ONE-STEP, PULL-MERGE-EXACT, PULL-REBASE-EXACT, COMMIT-HOOK, PUSH-FAIL, PUSH-FAIL-CLOSE, BACKGROUND, REOPEN, ESC, OPTION-OFF,
    CLONE, TAB-HIDE, TAB-BACK, CLONE-CANCEL, the NOT DRIVEN rows, LEAKS, EXIT, BUGREPORTS.
    MUST run through tools\run_on_hidden_desktop.ps1. Exit code = number of FAIL rows. Pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$ShotDir,
    [string]$Lib,
    [ValidateSet('light', 'dark')][string]$Theme = 'light',
    [switch]$FirstRowsOnly # (debugging the probe: QUICK and FETCH-WINDOW, then the exit)
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
if (-not $Lib) { $Lib = Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1' }
. $Lib
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot ('shots_' + $Theme) }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
$script:ReportsAtStart = @(Reports)

# the progress window's control ids (gcprogress.h)
$PwId = @{ Heading = 4510; Sub = 4511; Phase = 4512; Bar = 4513; Detail = 4514; Elapsed = 4515; Note = 4516; Output = 4517; Step0 = 4520
    BtnOutput = 4540; BtnCopy = 4541; BtnGoto = 4542; BtnBg = 4543; BtnCancel = 4544; BtnClose = 4545
}

# ---- fixture -----------------------------------------------------------------------------------
$FxRoot = $TempRoot + '\tc451'
$Remote = $FxRoot + '\remote.git'
$Work = $FxRoot + '\work'
$Other = $FxRoot + '\other'
$Clones = $FxRoot + '\clones'
$GlobalCfg = $FxRoot + '\global.gitconfig'
$Ctl = $FxRoot + '\slow.ctl'
$Enc = New-Object Text.UTF8Encoding($false)
function G([string]$Dir, [string[]]$a) {
    $ErrorActionPreference = 'Continue' # (git writes progress and hints to stderr)
    $out = & git.exe -C $Dir @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " in $Dir failed: " + ($out -join ' ')) }
    return (($out | ForEach-Object { "$_" }) -join "`n")
}
function Rev([string]$Dir, [string]$Ref) { $ErrorActionPreference = 'Continue'; $o = & git.exe -C $Dir rev-parse --verify --quiet $Ref 2>$null; if ($LASTEXITCODE -ne 0) { return '' }; return "$o".Trim() }
$script:Seq = 0
function Commit-In([string]$Dir, [string]$What) {
    $script:Seq++
    [IO.File]::WriteAllText("$Dir\file_$($script:Seq).txt", "$What`n", $Enc)
    G $Dir @('add', '-A') | Out-Null
    G $Dir @('commit', '-q', '-m', $What) | Out-Null
}
function Other-Push([string]$What) {
    G $Other @('fetch', '-q', 'origin') | Out-Null
    G $Other @('checkout', '-q', '-B', 'main', 'origin/main') | Out-Null
    Commit-In $Other $What
    G $Other @('push', '-q', 'origin', 'main') | Out-Null
}
function Slow([int]$DelayMs, [int]$Rate = 20000) { [IO.File]::WriteAllText($Ctl, "$DelayMs $Rate", (New-Object Text.ASCIIEncoding)) }
function Make-Fixture {
    if (Test-Path -LiteralPath $FxRoot) { Remove-Item -LiteralPath $FxRoot -Recurse -Force }
    [void][IO.Directory]::CreateDirectory($FxRoot)
    $py = (Get-Command python.exe -ErrorAction SilentlyContinue | Where-Object { $_.Source -notlike '*WindowsApps*' } | Select-Object -First 1).Source
    if (-not $py) { throw 'python.exe (not the Store stub) is needed for the slow transport' }
    $relay = (Join-Path $PSScriptRoot 'slow_transport.py') -replace '\\', '/'
    $script:SlowUrl = 'ext::' + (($py -replace '\\', '/') -replace ' ', '% ') + ' ' + ($relay -replace ' ', '% ') + ' %S ' + (($Remote -replace '\\', '/') -replace ' ', '% ')
    $cfg = "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n[protocol `"ext`"]`n`tallow = always`n[advice]`n`tdetachedHead = false`n"
    [IO.File]::WriteAllText($GlobalCfg, $cfg, $Enc)
    Slow 0 10000000
    G $FxRoot @('init', '-q', '--bare', $Remote) | Out-Null
    G $FxRoot @('clone', '-q', $Remote, $Work) | Out-Null
    # about 1,500 objects: enough for Git's phases with counts over seconds
    $rnd = New-Object Random 451
    foreach ($c in 1..3) {
        foreach ($i in 1..250) {
            $b = New-Object byte[] 2048; $rnd.NextBytes($b)
            [IO.File]::WriteAllText(("{0}\data_{1:D3}.txt" -f $Work, $i), [Convert]::ToBase64String($b), $Enc)
        }
        G $Work @('add', '-A') | Out-Null
        G $Work @('commit', '-q', '-m', "Data $c") | Out-Null
    }
    G $Work @('push', '-q', '-u', 'origin', 'main') | Out-Null
    G $FxRoot @('clone', '-q', $Remote, $Other) | Out-Null
    # the window's clone reaches the remote only through the slow transport
    G $Work @('remote', 'set-url', 'origin', $script:SlowUrl) | Out-Null
    G $Work @('fetch', '-q', 'origin') | Out-Null
}
function Wait-Until([scriptblock]$Cond, [double]$Seconds = 10) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (& $Cond) { return $true }; Start-Sleep -Milliseconds 100 }
    return [bool](& $Cond)
}
function Busy([IntPtr]$Frame) { return [Tc449]::Prop($Frame, 'TcGit.Busy') -ne 0 }
function Idle([IntPtr]$Frame, [int]$Seconds = 40) { Start-Sleep -Milliseconds 300; [void](Wait-Until { -not (Busy $Frame) } $Seconds); Start-Sleep -Milliseconds 400 }
function Refresh-Wait([IntPtr]$Frame) { Repo-Cmd $Frame 'CM_REFRESH'; Idle $Frame; Start-Sleep -Milliseconds 400 }
# SAFETY: every repository command goes to the active tab - the probe acts only when that tab is a
# repository of the fixture (a tab of the user's own session restored over it drove the real
# repository in a first run of this probe)
$FixtureTabs = @('work', 'other', 'c1', 'c2')
function Guard([IntPtr]$Frame) {
    $t = [Drv098f]::Txt($Frame)
    foreach ($n in $FixtureTabs) { if ($t -like ($n + ' *')) { return } }
    throw ("SAFETY: the active tab is not a fixture repository ('" + $t + "') - the probe stops")
}
function Repo-Cmd([IntPtr]$Frame, [string]$Cmd) { Guard $Frame; Post-Cmd $Frame (Cid $Cmd) }
function Open-Form([int]$Id, [IntPtr]$Frame, [string]$Cmd, [int]$Seconds = 6) { Guard $Frame; $known = Get-Tops $Id; Post-Cmd $Frame (Cid $Cmd); return (Wait-NewWin $Id $known $Seconds) }
function Press([IntPtr]$W, [int]$Button) { Post-Cmd $W $Button; [void](Wait-Until { -not [Drv098f]::IsWindow($W) } 5) }
function Find-Button([IntPtr]$W, [string]$Like) {
    foreach ($c in [Drv098f]::Kids($W)) { if ([Drv098f]::Cls($c) -eq 'Button' -and ([Drv098f]::Txt($c) -replace '&', '') -like $Like) { return $c } }
    return [IntPtr]::Zero
}
function PwHwnd([IntPtr]$Frame) { return [IntPtr][Tc449]::Prop($Frame, 'TcGit.ProgressHwnd') }
function Strip([IntPtr]$Frame) { return [int][Tc449]::Prop($Frame, 'TcGit.StripKind') }
function Taskbar([IntPtr]$Frame) { return [int][Tc449]::Prop($Frame, 'TcGit.TaskbarState') }
# the text of a control of the progress window ('' when hidden or absent)
# (WM_GETTEXT: GetWindowText does not read an edit control of another process)
function PwText([IntPtr]$W, [int]$CtlId) { $c = Kid $W $CtlId; if ($c -eq [IntPtr]::Zero) { return '' }; return [Drv098f]::GetText($c, 3000) }
function PwEnabled([IntPtr]$W, [int]$CtlId) { $c = Kid $W $CtlId; return ($c -ne [IntPtr]::Zero -and [Drv098f]::IsWindowEnabled($c)) }
function PwClick([IntPtr]$W, [int]$CtlId) { $c = Kid $W $CtlId; if ($c -eq [IntPtr]::Zero) { return $false }; Click $c; return $true }
function PwSteps([IntPtr]$W) { $r = @(); foreach ($i in 0..7) { $t = PwText $W ($PwId.Step0 + $i); if ($t) { $r += $t } }; return $r }
function PwDesc([IntPtr]$W) {
    if ($W -eq [IntPtr]::Zero -or -not [Drv098f]::IsWindow($W)) { return '<no window>' }
    return ("title '{0}'; heading '{1}'; sub '{2}'; phase '{3}'; detail '{4}'; note '{5}'; steps [{6}]" -f [Drv098f]::Txt($W), (PwText $W $PwId.Heading), (PwText $W $PwId.Sub), (PwText $W $PwId.Phase), (PwText $W $PwId.Detail), (PwText $W $PwId.Note), ((PwSteps $W) -join ' / '))
}
# waits for the active tab's progress window; returns @(hwnd, seconds) (hwnd 0 = none)
# ('Like': the window's title - the window of the run before may still close itself)
function Wait-Pw([IntPtr]$Frame, [double]$Seconds = 6, [string]$Like = '*') {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { $h = PwHwnd $Frame; if ($h -ne [IntPtr]::Zero -and [Drv098f]::Txt($h) -like $Like) { return @($h, $sw.Elapsed.TotalSeconds) }; Start-Sleep -Milliseconds 50 }
    return @([IntPtr]::Zero, $sw.Elapsed.TotalSeconds)
}
function Fetch-Now([int]$Id, [IntPtr]$Frame) { $w = Open-Form $Id $Frame 'CM_FETCH'; if ($w -ne [IntPtr]::Zero) { Press $w 1 }; return ($w -ne [IntPtr]::Zero) }
function Log-Runs([int]$Id, [IntPtr]$Frame, [string]$Rx) { $log = Read-CommandLog $Id $Frame; if (-not $log) { return @() }; return @($log | Where-Object { $_ -match $Rx }) }
# a window that appears within 'Seconds'
function Next-Win([int]$Id, $Known, [double]$Seconds) { return (Wait-NewWin $Id $Known $Seconds) }
# a file another process may have open for writing: '' while it cannot be read
function Read-Shared([string]$Path) {
    try {
        $fs = New-Object IO.FileStream($Path, [IO.FileMode]::Open, [IO.FileAccess]::Read, ([IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete))
        try { $sr = New-Object IO.StreamReader($fs); return $sr.ReadToEnd() } finally { $fs.Dispose() }
    }
    catch { return '' }
}
# the most saturated pixel of the heading icon in a shot of the window (x 12-48, y 34-70 of the
# image, title bar included): painted colours, not only bits (rule 407)
Add-Type -AssemblyName System.Drawing
# the most saturated pixel of the icon column (x 12..37: left of every text, so no ClearType
# fringe of the heading counts - the first probe's box reached into 'Fetch' and passed by it)
function Icon-Hue([string]$Shot, [int]$Y0 = 34, [int]$Y1 = 70) {
    $f = Join-Path $ShotDir ($Shot -replace '^shot ', '')
    if (-not (Test-Path -LiteralPath $f)) { return $null }
    $b = [Drawing.Bitmap]::FromFile($f)
    try {
        $best = $null; $bs = -1
        for ($x = 12; $x -lt 38; $x++) { for ($y = $Y0; $y -lt [Math]::Min($Y1, $b.Height); $y++) {
                $c = $b.GetPixel($x, $y); $mx = [Math]::Max($c.R, [Math]::Max($c.G, $c.B)); $mn = [Math]::Min($c.R, [Math]::Min($c.G, $c.B))
                if ($mx - $mn -gt $bs) { $bs = $mx - $mn; $best = $c } } }
        return $best
    }
    finally { $b.Dispose() }
}
# how far the icon column's pixels go from its background (the corner pixel): a quiet grey icon
# has no hue, but it is there (review 451 N7: a missing icon passed as 'quiet')
function Icon-Contrast([string]$Shot, [int]$Y0, [int]$Y1) {
    $f = Join-Path $ShotDir ($Shot -replace '^shot ', '')
    if (-not (Test-Path -LiteralPath $f)) { return -1 }
    $b = [Drawing.Bitmap]::FromFile($f)
    try {
        $bg = $b.GetPixel(12, $Y0); $lb = ($bg.R + $bg.G + $bg.B) / 3; $best = 0
        for ($x = 12; $x -lt 38; $x++) { for ($y = $Y0; $y -lt [Math]::Min($Y1, $b.Height); $y++) {
                $c = $b.GetPixel($x, $y); $d = [Math]::Abs(($c.R + $c.G + $c.B) / 3 - $lb); if ($d -gt $best) { $best = $d } } }
        return [int]$best
    }
    finally { $b.Dispose() }
}
function HueText($c) { if ($null -eq $c) { return '<none>' }; return ('#{0:X2}{1:X2}{2:X2}' -f $c.R, $c.G, $c.B) }
function Close-Pw([IntPtr]$W) { if ($W -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($W)) { [void](PwClick $W $PwId.BtnClose); [void](Wait-Until { -not [Drv098f]::IsWindow($W) } 3) } }

# ---- run ---------------------------------------------------------------------------------------
$fails = 0
$regFile = Join-Path $env:TEMP ('tc451_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    $env:GIT_CONFIG_NOSYSTEM = '1'
    $env:TC451_SLOW_CTL = $Ctl
    $env:TC451_SLOW_LOG = $FxRoot + '\slow.log'
    Make-Fixture
    Out ("Fixture: {0}; theme {1}; remote main {2}; slow URL {3}" -f $FxRoot, $Theme, (Rev $Remote 'main').Substring(0, 7), $script:SlowUrl)

    Set-Config
    # the Git Client's tabs of the last session: the fixture's 'other' (restored in the background;
    # it must never take the place of the panel's 'work' - RESTORE row)
    $gk = "$RegKey\Settings\Plugins Configuration\GITCLIENT"
    $hex = -join ([Text.Encoding]::UTF8.GetBytes($Other + "`n") | ForEach-Object { $_.ToString('X2') })
    & reg.exe add $gk /v 'OpenTabs' /t REG_BINARY /d $hex /f | Out-Null
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d ([int]($Theme -eq 'dark')) /f | Out-Null
    $StartDir = $Work
    $id = Start-Tc $Work
    Start-Sleep -Milliseconds 1200
    $ke = Open-GitFromPanel $id (Get-LeftList $id)
    # feature 455 (S2): the window's remote is an ext:: URL - a program the repository runs, so
    # opening it asks "Run the Repository's Programs?" once; Trust and Open (button 100), as the
    # fetches below need the ext:: transport. Answered for 12 s or until both tabs are open
    $trusted = @()
    $tsw = [Diagnostics.Stopwatch]::StartNew()
    while ($tsw.Elapsed.TotalSeconds -lt 12) {
        foreach ($h in @(Get-Tops $id)) {
            if ($trusted -contains $h) { continue }
            if ((Find-Button $h 'Trust and Open') -ne [IntPtr]::Zero) { $trusted += $h; Press $h 100 }
        }
        $gf = Get-GitFrame $id
        if ($gf -ne [IntPtr]::Zero -and [int][Tc449]::Prop($gf, 'TcGit.Tabs') -ge 2) { break }
        Start-Sleep -Milliseconds 200
    }
    Out ("Trust questions answered: {0}" -f $trusted.Count)
    $frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $id; $script:frame -ne [IntPtr]::Zero } 15)
    if ($frame -eq [IntPtr]::Zero) { throw "no Git window (key '$ke')" }
    [void](Wait-Until { [Tc449]::Prop($frame, 'TcGit.HistoryRows') -gt 0 } 15)
    [void][Tc449]::ShowWindow($frame, 9); [Tc449]::Size($frame, 1280, 800)
    Idle $frame
    [void](Wait-Until { [int][Tc449]::Prop($frame, 'TcGit.Tabs') -ge 2 } 10)
    Start-Sleep -Milliseconds 800
    $title = [Drv098f]::Txt($frame); $ntabs = [int][Tc449]::Prop($frame, 'TcGit.Tabs')
    Row 'RESTORE' 'a restored tab of the last session never replaces the panel repository' (V ($title -like 'work *' -and $ntabs -eq 2)) ("active '{0}'; tabs {1}" -f $title, $ntabs)
    Guard $frame
    Repo-Cmd $frame 'CM_FILESTATUS'; Start-Sleep -Milliseconds 600

    # QUICK: a stage of one file - never a window, never a band
    [IO.File]::WriteAllText("$Work\quick.txt", "quick`n", $Enc)
    Refresh-Wait $frame
    Repo-Cmd $frame 'CM_STAGEALL'
    $seenPw = $false; $seenStrip = 0
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 3) { if ((PwHwnd $frame) -ne [IntPtr]::Zero) { $seenPw = $true }; $k = Strip $frame; if ($k -ne 0 -and $k -ne 6) { $seenStrip = $k }; Start-Sleep -Milliseconds 50 }
    $staged = [Tc449]::Prop($frame, 'TcGit.Staged')
    Row 'QUICK' 'stage a file (well under 1.5 s)' (V ((-not $seenPw) -and $seenStrip -eq 0 -and $staged -ge 1)) ("window {0}; strip kind seen {1}; staged {2}" -f $seenPw, $seenStrip, $staged)
    Repo-Cmd $frame 'CM_UNSTAGEALL'; Idle $frame
    Remove-Item -LiteralPath "$Work\quick.txt" -Force; Refresh-Wait $frame

    # FETCH-WINDOW: a fetch that waits 3 s for the server - the window after about 1.5 s
    Other-Push 'Remote one'
    Slow 3000 30000
    $t0 = [Diagnostics.Stopwatch]::StartNew()
    [void](Fetch-Now $id $frame)
    $r = Wait-Pw $frame 8
    $pw = $r[0]; $at = $t0.Elapsed.TotalSeconds
    $d1 = PwDesc $pw
    $cancelOn = $pw -ne [IntPtr]::Zero -and (PwEnabled $pw $PwId.BtnCancel)
    $sk = Strip $frame; $tb = Taskbar $frame
    $shot = if ($pw -ne [IntPtr]::Zero) { Snap $pw 'pw_fetch_contacting' } else { '' }
    [void](Snap $frame 'frame_fetch_running')
    # the phases while the objects come
    $phases = New-Object Collections.Generic.HashSet[string]
    $details = New-Object Collections.Generic.List[string]
    $shotPhase = ''
    while ((Busy $frame) -and $t0.Elapsed.TotalSeconds -lt 60) {
        if ($pw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($pw)) {
            $p = PwText $pw $PwId.Phase; if ($p) { [void]$phases.Add($p) }
            $dd = PwText $pw $PwId.Detail; if ($dd -and $details.Count -lt 400) { $details.Add($dd) }
            if (-not $shotPhase -and $dd -match '\d+ of \d+') { $shotPhase = Snap $pw 'pw_fetch_phase' }
        }
        Start-Sleep -Milliseconds 100
    }
    $endAt = $t0.Elapsed.TotalSeconds
    $fetched = (Rev $Work 'origin/main') -eq (Rev $Remote 'main')
    $okWin = $pw -ne [IntPtr]::Zero -and $at -ge 1.2 -and $at -le 3.5 -and (([Drv098f]::Txt($pw)) -like '*work*Fetch*')
    Row 'FETCH-WINDOW' 'a slow fetch: the window after ~1.5 s, Cancel on, strip and taskbar' (V ($okWin -and $cancelOn -and $sk -eq 1 -and ($tb -eq 1 -or $tb -eq 2) -and $phases.Contains('Contacting origin...') -and $fetched)) ("window at {0:N2} s; {1}; Cancel enabled {2}; strip {3}; taskbar {4}; phases [{5}]; detail sample '{6}'; ended at {7:N1} s; fetched {8}; {9} {10}" -f $at, (Tail $d1 300), $cancelOn, $sk, $tb, (($phases | Select-Object -First 12) -join ' / '), $(if ($details.Count) { $details[[int]($details.Count / 2)] } else { '' }), $endAt, $fetched, $shot, $shotPhase)
    Out ('relay log: ' + (Esc ((Read-Shared $env:TC451_SLOW_LOG) -replace "`n", ' / ')))
    Out ('fetch runs: ' + (Tail ((Log-Runs $id $frame 'git fetch' | Select-Object -Last 3) -join ' | ') 400))
    if ($FirstRowsOnly) { throw 'stopped after the first rows (-FirstRowsOnly)' }
    # FETCH-CLOSES: a success the window showed closes itself 1.5 s after the end (no band)
    $gone = Wait-Until { -not [Drv098f]::IsWindow($pw) } 4
    $goneAt = $t0.Elapsed.TotalSeconds - $endAt
    Row 'FETCH-CLOSES' 'the success closes the window by itself' (V ($gone -and (Strip $frame) -eq 0 -and (Taskbar $frame) -eq 0)) ("window gone {0} ({1:N1} s after the end); strip {2}; taskbar {3}" -f $gone, $goneAt, (Strip $frame), (Taskbar $frame))

    # FETCH-CANCEL: the server waits 10 s; Cancel - stopped within 5 s, nothing changed, said so
    Other-Push 'Remote two'
    $originBefore = Rev $Work 'origin/main'
    Slow 10000 30000
    [void](Fetch-Now $id $frame)
    $r = Wait-Pw $frame 8; $pw = $r[0]
    Start-Sleep -Milliseconds 800
    $clicked = $pw -ne [IntPtr]::Zero -and (PwClick $pw $PwId.BtnCancel)
    $tc = [Diagnostics.Stopwatch]::StartNew()
    $stoppingSeen = ''
    while ((Busy $frame) -and $tc.Elapsed.TotalSeconds -lt 15) { if (-not $stoppingSeen -and $pw -ne [IntPtr]::Zero) { $h = PwText $pw $PwId.Heading; if ($h -like 'Cancelling*') { $stoppingSeen = $h } }; Start-Sleep -Milliseconds 50 }
    $stopSec = $tc.Elapsed.TotalSeconds
    Start-Sleep -Milliseconds 400
    $d2 = PwDesc $pw
    $shot = if ($pw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($pw)) { Snap $pw 'pw_fetch_cancelled' } else { '' }
    $gitLeft = @(GitProcs).Count
    $unchanged = (Rev $Work 'origin/main') -eq $originBefore
    $stays = $pw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($pw) -and [Drv098f]::IsWindowVisible($pw)
    # the heading keeps the operation's icon, quiet (UX review 451); the note's Info icon is blue
    $hue = if ($shot) { Icon-Hue $shot 34 64 } else { $null }
    $hue2 = if ($shot) { Icon-Hue $shot 64 140 } else { $null }
    $present = if ($shot) { Icon-Contrast $shot 34 64 } else { -1 }
    $quiet = $null -ne $hue -and ([Math]::Max($hue.R, [Math]::Max($hue.G, $hue.B)) - [Math]::Min($hue.R, [Math]::Min($hue.G, $hue.B))) -lt 40 -and $present -gt 40
    Row 'FETCH-CANCEL-ICON' 'the cancelled view: a quiet heading icon, the note''s Info icon painted blue' (V ($quiet -and $null -ne $hue2 -and $hue2.B -gt $hue2.R + 40)) ("heading icon {0}, contrast to the background {1}; note icon {2}" -f (HueText $hue), $present, (HueText $hue2))
    Row 'FETCH-CANCEL' 'Cancel while Git waits for the server' (V ($clicked -and $stopSec -le 5 -and $unchanged -and $gitLeft -eq 0 -and $stays -and (PwText $pw $PwId.Heading) -like 'Fetch was cancelled*' -and (PwText $pw $PwId.Note) -like 'Nothing was changed*')) ("clicked {0}; stopped in {1:N1} s; '{2}' seen; {3}; origin/main unchanged {4}; git.exe left {5}; window stays {6}; {7}" -f $clicked, $stopSec, $stoppingSeen, (Tail $d2 320), $unchanged, $gitLeft, $stays, $shot)
    Close-Pw $pw
    Slow 0 10000000
    [void](Fetch-Now $id $frame); Idle $frame

    # PULL-STEPS: a pull with nothing configured: Download changes + Fast-forward, both shown
    Other-Push 'Remote three'
    Slow 3000 30000
    $w = Open-Form $id $frame 'CM_PULL'
    if ($w -ne [IntPtr]::Zero) { [void](Snap $w 'dlg_pull'); Press $w 1 }
    $r = Wait-Pw $frame 8; $pw = $r[0]
    $steps1 = @(if ($pw -ne [IntPtr]::Zero) { PwSteps $pw })
    $shot = if ($pw -ne [IntPtr]::Zero) { Snap $pw 'pw_pull_steps' } else { '' }
    $cancel1 = $pw -ne [IntPtr]::Zero -and (PwEnabled $pw $PwId.BtnCancel)
    Idle $frame
    $pulled = (Rev $Work 'HEAD') -eq (Rev $Remote 'main')
    $runs = Log-Runs $id $frame 'git (fetch|merge|pull)'
    $twoStep = @($runs | Where-Object { $_ -match 'git fetch --update-head-ok --progress --end-of-options origin( main)?$' }).Count -ge 1 -and @($runs | Where-Object { $_ -match 'git merge --progress --no-edit --ff-only FETCH_HEAD' }).Count -ge 1 -and @($runs | Where-Object { $_ -match 'git pull' }).Count -eq 0
    $stepsOk = $steps1.Count -eq 2 -and $steps1[0] -like 'Step 1 of 2, running: Download changes from origin' -and $steps1[1] -like 'Step 2 of 2, waiting: Fast-forward main to origin/main'
    Row 'PULL-STEPS' 'pull: a fetch that may be cancelled, then the fast-forward' (V ($stepsOk -and $cancel1 -and $pulled -and $twoStep)) ("steps [{0}]; Cancel enabled {1}; HEAD = remote {2}; runs: {3}; {4}" -f ($steps1 -join ' / '), $cancel1, $pulled, (Tail (($runs | Select-Object -First 3) -join ' | ') 300), $shot)

    # PULL-CANCEL-RESTORE: local changes stashed, the fetch cancelled - the changes come back
    Other-Push 'Remote four'
    Refresh-Wait $frame
    [IO.File]::AppendAllText("$Work\data_001.txt", "`nlocal change`n", $Enc)
    Refresh-Wait $frame
    $headBefore = Rev $Work 'HEAD'
    Slow 10000 30000
    $w = Open-Form $id $frame 'CM_PULL'
    $stashBox = if ($w -ne [IntPtr]::Zero) { Find-Button $w '*stash*' } else { [IntPtr]::Zero }
    # (off by default for the repository; Send returns whether the message was delivered, not its result)
    if ($stashBox -ne [IntPtr]::Zero) { [void][Drv098f]::Send($stashBox, 0x00F5, 0, 0, 5000) }
    if ($w -ne [IntPtr]::Zero) { Press $w 1 }
    $r = Wait-Pw $frame 8; $pw = $r[0]
    [void](Wait-Until { $pw -ne [IntPtr]::Zero -and ((PwSteps $pw) -join '|') -like '*Step 2 of 4, running*' } 6)
    $during = if ($pw -ne [IntPtr]::Zero) { (PwSteps $pw) -join ' / ' } else { '' }
    $clicked = $pw -ne [IntPtr]::Zero -and (PwClick $pw $PwId.BtnCancel)
    Idle $frame 20
    Start-Sleep -Milliseconds 400
    $d3 = PwDesc $pw
    $shot = if ($pw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($pw)) { Snap $pw 'pw_pull_cancel_restored' } else { '' }
    $back = (Read-Shared "$Work\data_001.txt") -match 'local change'
    $stashes = (G $Work @('stash', 'list')).Trim()
    $same = (Rev $Work 'HEAD') -eq $headBefore
    Row 'PULL-CANCEL-RESTORE' 'pull with Stash, cancelled during the download' (V ($stashBox -ne [IntPtr]::Zero -and $during -like '*Step 2 of 4, running*' -and (PwSteps $pw)[1] -like '*stopped*' -and $clicked -and $back -and -not $stashes -and $same -and (PwText $pw $PwId.Note) -like 'Your local changes are back*')) ("stash box {0}; steps while running [{1}]; {2}; local change back {3}; stash list '{4}'; HEAD unchanged {5}; {6}" -f ($stashBox -ne [IntPtr]::Zero), $during, (Tail $d3 300), $back, (Esc $stashes), $same, $shot)
    Close-Pw $pw
    G $Work @('checkout', '--', 'data_001.txt') | Out-Null
    Refresh-Wait $frame

    # PULL-ONE-STEP: submodule.recurse=true - two steps would not be the pull: one pull, not cancelled, the setting named
    G $Work @('config', 'submodule.recurse', 'true') | Out-Null
    Slow 3000 30000
    $w = Open-Form $id $frame 'CM_PULL'; if ($w -ne [IntPtr]::Zero) { Press $w 1 }
    $r = Wait-Pw $frame 8; $pw = $r[0]
    Start-Sleep -Milliseconds 300
    # 461: the window appears after 0.3 s, the note only once the write step has lasted 1 s - wait for it
    if ($pw -ne [IntPtr]::Zero) { [void](Wait-Until { (PwText $pw $PwId.Note) -like '*submodule.recurse*' } 4) }
    $phase4 = if ($pw -ne [IntPtr]::Zero) { PwText $pw $PwId.Phase } else { '' }
    $d4 = PwDesc $pw
    $cancelOff = $pw -ne [IntPtr]::Zero -and -not (PwEnabled $pw $PwId.BtnCancel)
    $note = if ($pw -ne [IntPtr]::Zero) { PwText $pw $PwId.Note } else { '' }
    $shot = if ($pw -ne [IntPtr]::Zero) { Snap $pw 'pw_pull_onestep' } else { '' }
    Idle $frame
    $pulled = (Rev $Work 'HEAD') -eq (Rev $Remote 'main')
    $runs = Log-Runs $id $frame 'git (fetch|merge|pull)'
    G $Work @('config', '--unset', 'submodule.recurse') | Out-Null
    Row 'PULL-ONE-STEP' 'pull with submodule.recurse: one pull, Cancel off, the setting named' (V ($cancelOff -and $note -like '*submodule.recurse*' -and $phase4 -eq 'Contacting origin...' -and $pulled -and (@($runs | Select-Object -First 2) -join ' ') -match 'git pull')) ("{0}; Cancel disabled {1}; pulled {2}; last runs: {3}; {4}" -f (Tail $d4 300), $cancelOff, $pulled, (Tail (($runs | Select-Object -First 2) -join ' | ') 200), $shot)
    Close-Pw $pw

    # PULL-MERGE-EXACT / PULL-REBASE-EXACT: diverged branches - the two steps leave what "git pull"
    # leaves in a copy of the repository (tree, parents, subject, the reflog's text;
    # research/pull-two-step.md)
    Slow 0 10000000
    function Pull-Ref([string]$Dir, [string]$Flag) {
        $ErrorActionPreference = 'Continue'
        $env:GIT_EDITOR = 'true'
        # (since 455 G2/G3 the window pulls the upstream as Git's own plain `git pull`)
        $o = & git.exe -C $Dir pull --progress --no-edit $Flag 2>&1
        $env:GIT_EDITOR = $null
        return $LASTEXITCODE
    }
    function State-Of([string]$Dir) {
        $ErrorActionPreference = 'Continue'
        $t = (& git.exe -C $Dir rev-parse 'HEAD^{tree}' 2>$null | Out-String).Trim()
        $par = (& git.exe -C $Dir log -1 --format=%P 2>$null | Out-String).Trim()
        $sub = (& git.exe -C $Dir log -1 --format=%s 2>$null | Out-String).Trim()
        $rl = (& git.exe -C $Dir reflog -1 --format=%gs 2>$null | Out-String).Trim()
        # (Shape: the commits' subjects and trees - what a rebase made, without its dates)
        return @{ Tree = $t; Parents = $par; Subject = $sub; Reflog = $rl; Shape = ((& git.exe -C $Dir log -5 --format='%s|%T' 2>$null) -join ' / ') }
    }
    function Same-State($a, $b, [bool]$sameParents) {
        return ($a.Tree -eq $b.Tree -and $a.Shape -eq $b.Shape -and $a.Subject -eq $b.Subject -and $a.Reflog -eq $b.Reflog -and ((-not $sameParents) -or $a.Parents -eq $b.Parents) -and @($a.Parents -split ' ').Count -eq @($b.Parents -split ' ').Count)
    }
    # merge, through the question after the fast-forward was refused
    Other-Push 'Remote m'
    Commit-In $Work 'Local m'
    G $Work @('fetch', '-q', 'origin') | Out-Null # (the remote-tracking ref of both copies)
    $refM = $FxRoot + '\ref_m'
    Copy-Item -LiteralPath $Work -Destination $refM -Recurse -Force
    Refresh-Wait $frame
    $w = Open-Form $id $frame 'CM_PULL'
    $known = @(Get-Tops $id)
    if ($w -ne [IntPtr]::Zero) { Press $w 1 }
    $q = [IntPtr]::Zero
    [void](Wait-Until { foreach ($h in (Get-Tops $id)) { if ($known -notcontains $h -and [Drv098f]::IsWindowVisible($h) -and (Find-Button $h 'Merge') -ne [IntPtr]::Zero) { $script:q = $h; return $true } }; return $false } 20)
    $qd = if ($q -ne [IntPtr]::Zero) { WinDesc $q } else { '' }
    if ($q -ne [IntPtr]::Zero) { Press $q 1 }
    Idle $frame
    Start-Sleep -Milliseconds 500
    $codeM = Pull-Ref $refM '--no-rebase'
    $gm = State-Of $Work; $rm = State-Of $refM
    $runsM = @(Log-Runs $id $frame 'git (fetch|merge|rebase|pull)' | Select-Object -First 4)
    $stepsM = ($runsM -join ' | ') -match 'git merge --progress --no-edit FETCH_HEAD' -and ($runsM -join ' | ') -match 'git fetch --update-head-ok --progress --end-of-options origin( main)?( [|]|$)'
    Row 'PULL-MERGE-EXACT' 'diverged, Merge after the question: the same as git pull --no-rebase' (V ($q -ne [IntPtr]::Zero -and $codeM -eq 0 -and $stepsM -and (Same-State $gm $rm $true) -and @($gm.Parents -split ' ').Count -eq 2)) ("question '{0}'; ref exit {1}; window: {2} | {3} | {4} | {5}; ref: {6} | {7} | {8}; runs: {9}" -f (Tail $qd 120), $codeM, $gm.Tree.Substring(0, [Math]::Min(7, $gm.Tree.Length)), $gm.Parents, $gm.Subject, $gm.Reflog, $rm.Tree.Substring(0, [Math]::Min(7, $rm.Tree.Length)), $rm.Subject, $rm.Reflog, (Tail ($runsM -join ' | ') 400))
    [void](Wait-Until { (PwHwnd $frame) -eq [IntPtr]::Zero } 5)
    Close-Pw (PwHwnd $frame)
    # rebase, chosen in the dialog
    Other-Push 'Remote r'
    Commit-In $Work 'Local r'
    G $Work @('fetch', '-q', 'origin') | Out-Null
    $refR = $FxRoot + '\ref_r'
    Copy-Item -LiteralPath $Work -Destination $refR -Recurse -Force
    Refresh-Wait $frame
    $w = Open-Form $id $frame 'CM_PULL'
    $rb = if ($w -ne [IntPtr]::Zero) { Find-Button $w 'Rebase my commits*' } else { [IntPtr]::Zero }
    if ($rb -ne [IntPtr]::Zero) { [void][Drv098f]::Send($rb, 0x00F5, 0, 0, 5000) }
    if ($w -ne [IntPtr]::Zero) { Press $w 1 }
    Idle $frame
    Start-Sleep -Milliseconds 500
    $codeR = Pull-Ref $refR '--rebase'
    $gr = State-Of $Work; $rr = State-Of $refR
    $runsR = @(Log-Runs $id $frame 'git (fetch|merge|rebase|pull|merge-base)' | Select-Object -First 5)
    $stepsR = ($runsR -join ' | ') -match 'git rebase --no-autostash --onto [0-9a-f]{40} [0-9a-f]{40}' -and ($runsR -join ' | ') -match 'merge-base --fork-point'
    Row 'PULL-REBASE-EXACT' 'diverged, Rebase chosen: the same as git pull --rebase' (V ($rb -ne [IntPtr]::Zero -and $codeR -eq 0 -and $stepsR -and (Same-State $gr $rr $false))) ("ref exit {0}; window: {1} | {2} | {3} | {4}; ref: {5} | {6} | {7}; runs: {8}" -f $codeR, $gr.Tree.Substring(0, [Math]::Min(7, $gr.Tree.Length)), $gr.Parents, $gr.Subject, $gr.Reflog, $rr.Tree.Substring(0, [Math]::Min(7, $rr.Tree.Length)), $rr.Subject, $rr.Reflog, (Tail ($runsR -join ' | ') 500))
    [void](Wait-Until { (PwHwnd $frame) -eq [IntPtr]::Zero } 5)
    Close-Pw (PwHwnd $frame)
    # (the branch was rebased: the remote takes it again for the rows below)
    G $Work @('push', '-q', 'origin', 'main') | Out-Null
    Refresh-Wait $frame

    # COMMIT-HOOK: a pre-commit hook that prints and runs 4 s - Cancel off with the reason, the hook phase, its message kept
    $hook = "$Work\.git\hooks\pre-commit"
    [IO.File]::WriteAllText($hook, "#!/bin/sh`necho 'fixture hook says hello' >&2`nsleep 4`nexit 0`n", $Enc)
    Commit-In $Other 'unrelated' # (keeps the sequence numbers apart)
    [IO.File]::WriteAllText("$Work\hooked.txt", "hooked`n", $Enc)
    Refresh-Wait $frame
    Repo-Cmd $frame 'CM_STAGEALL'; [void](Wait-Until { [Tc449]::Prop($frame, 'TcGit.Staged') -ge 1 } 10)
    $ce = Kid $frame (Cid 'IDW_COMMITEDIT')
    [void][Drv098f]::SetText($ce, 'Commit with a slow hook', 5000)
    $oldHead = Rev $Work 'HEAD'
    Repo-Cmd $frame 'CM_COMMIT'
    $r = Wait-Pw $frame 6; $pw = $r[0]
    $cancelOff = $pw -ne [IntPtr]::Zero -and -not (PwEnabled $pw $PwId.BtnCancel)
    $hookPhase = Wait-Until { $pw -ne [IntPtr]::Zero -and (PwText $pw $PwId.Phase) -like 'Running the repository*' } 4
    $d5 = PwDesc $pw
    $shot = if ($pw -ne [IntPtr]::Zero) { Snap $pw 'pw_commit_hook' } else { '' }
    Idle $frame 20
    Start-Sleep -Milliseconds 2500 # past the auto-close of a plain success
    $committed = (Rev $Work 'HEAD') -ne $oldHead
    $stays = $pw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($pw) -and [Drv098f]::IsWindowVisible($pw)
    $d5b = PwDesc $pw
    # FR-021: the output opens by itself at the first message (no click)
    $outShown = $stays -and (PwText $pw $PwId.Output) -like '*fixture hook says hello*'
    $shot2 = if ($stays) { Snap $pw 'pw_commit_message' } else { '' }
    Row 'COMMIT-HOOK' 'commit with a 4 s hook: Cancel off, the hook phase, the message kept' (V ($cancelOff -and $hookPhase -and $committed -and $stays -and (PwText $pw $PwId.Note) -like 'A hook sent a message*' -and $outShown)) ("running: {0}; Cancel disabled {1}; hook phase {2}; committed {3}; after the end: stays {4}, {5}; output has the hook's line {6}; {7} {8}" -f (Tail $d5 220), $cancelOff, $hookPhase, $committed, $stays, (Tail $d5b 200), $outShown, $shot, $shot2)
    Close-Pw $pw
    Remove-Item -LiteralPath $hook -Force

    # PUSH-FAIL: the remote's pre-receive hook refuses - the error view stays, strip and taskbar say it
    $refuse = "$Remote\hooks\pre-receive"
    [IO.File]::WriteAllText($refuse, "#!/bin/sh`necho 'fixture refuses this push' >&2`nexit 1`n", $Enc)
    Slow 2500 30000
    $w = Open-Form $id $frame 'CM_PUSH'
    $known = @(Get-Tops $id)
    if ($w -ne [IntPtr]::Zero) { Press $w 1 }
    $r = Wait-Pw $frame 8; $pw = $r[0]
    Idle $frame
    Start-Sleep -Milliseconds 2500
    $box = [IntPtr]::Zero
    foreach ($h in (Get-Tops $id)) { if ($known -notcontains $h -and $h -ne $pw -and [Drv098f]::IsWindowVisible($h)) { $box = $h } }
    $boxd = if ($box -ne [IntPtr]::Zero) { WinDesc $box } else { '' }
    $d6 = PwDesc $pw
    $stays = $pw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($pw) -and [Drv098f]::IsWindowVisible($pw)
    $sk = Strip $frame; $tb = Taskbar $frame
    $shot = if ($stays) { Snap $pw 'pw_push_failed' } else { '' }
    [void](Snap $frame 'frame_push_failed')
    $remoteText = $stays -and (PwText $pw $PwId.Output) -like '*fixture refuses this push*'
    # the reason is the note under the bar (UX review 451), the sub-line keeps the branches
    $reason = $stays -and (PwText $pw $PwId.Note) -like '*refused*' -and (PwText $pw $PwId.Sub) -notlike '*refused*'
    $hue = if ($shot) { Icon-Hue $shot } else { $null }
    Row 'PUSH-FAIL' 'a push the remote refuses: the error view with the output open' (V ($stays -and (PwText $pw $PwId.Heading) -like 'Push failed*' -and $remoteText -and $reason -and $sk -eq 4 -and $tb -eq 3 -and -not $boxd)) ("{0}; output has the remote's line {1}; strip {2}; taskbar {3}; other window '{4}'; {5}" -f (Tail $d6 300), $remoteText, $sk, $tb, (Tail $boxd 120), $shot)
    Row 'PUSH-FAIL-ICON' 'the failed view: the Error icon is painted red' (V ($null -ne $hue -and $hue.R -gt $hue.B + 40)) ("icon {0}" -f (HueText $hue))
    if ($box -ne [IntPtr]::Zero) { Press $box 2 }
    Close-Pw $pw
    Start-Sleep -Milliseconds 400
    Row 'PUSH-FAIL-CLOSE' 'Close acknowledges the failure' (V ((Strip $frame) -eq 0 -and (Taskbar $frame) -eq 0 -and (PwHwnd $frame) -eq [IntPtr]::Zero)) ("strip {0}; taskbar {1}; window {2}" -f (Strip $frame), (Taskbar $frame), (PwHwnd $frame))
    Remove-Item -LiteralPath $refuse -Force

    # BACKGROUND: Run in Background - the window goes, the strip runs; the end shows the success band
    Other-Push 'Remote five'
    Slow 4000 30000
    [void](Fetch-Now $id $frame)
    $r = Wait-Pw $frame 8; $pw = $r[0]
    $bg = $pw -ne [IntPtr]::Zero -and (PwClick $pw $PwId.BtnBg)
    Start-Sleep -Milliseconds 600
    $hidden = $pw -ne [IntPtr]::Zero -and -not [Drv098f]::IsWindowVisible($pw) -and (PwHwnd $frame) -eq [IntPtr]::Zero
    $skRun = Strip $frame
    [void](Snap $frame 'frame_background_running')
    Idle $frame
    Start-Sleep -Milliseconds 300
    $skEnd = Strip $frame
    [void](Snap $frame 'frame_background_done')
    $staysHidden = (PwHwnd $frame) -eq [IntPtr]::Zero
    Row 'BACKGROUND' 'Run in Background: the strip runs, the end is a band' (V ($bg -and $hidden -and $skRun -eq 1 -and $skEnd -eq 2 -and $staysHidden)) ("clicked {0}; window hidden {1}; strip while running {2}, after the end {3}; window stays away {4}" -f $bg, $hidden, $skRun, $skEnd, $staysHidden)
    # REOPEN: View > Operation Progress brings the window back with the result
    Repo-Cmd $frame 'CM_PROGRESS_SHOW'
    $r = Wait-Pw $frame 3; $pw2 = $r[0]
    $d7 = PwDesc $pw2
    Row 'REOPEN' 'View > Operation Progress after the end' (V ($pw2 -ne [IntPtr]::Zero -and (PwText $pw2 $PwId.Heading) -like 'Fetch finished*')) ($d7)
    Close-Pw $pw2

    # ESC: Esc in the Git window during a fetch never cancels it
    Other-Push 'Remote six'
    Slow 3000 30000
    [void](Fetch-Now $id $frame)
    $r = Wait-Pw $frame 8; $pw = $r[0]
    Repo-Cmd $frame 'CM_ESCAPE'
    $ke = [Tc449]::KeyMods((Kid $frame (Cid 'IDW_HISTORY')), 0x1B, $false, $false, $false, 3000)
    Idle $frame
    $fetched = (Rev $Work 'origin/main') -eq (Rev $Remote 'main')
    # the command Esc maps to is driven; the key itself only when the hidden desktop lets it in
    # (UX review 451 round 3: the row passed while the keystroke failed)
    $keyNote = if ("$ke" -like '*failed*') { ' - the key itself NOT DRIVEN (a person check)' } else { '' }
    Row 'ESC' 'Esc during a fetch (its command; the key when it can be sent)' (V ($fetched -and (Strip $frame) -ne 3)) ("fetched {0}; strip {1}; key '{2}'{3}" -f $fetched, (Strip $frame), $ke, $keyNote)
    [void](Wait-Until { -not [Drv098f]::IsWindow($pw) } 4)

    # OPTION-OFF: "Show a progress window for long operations" off - only the strip
    $w = Open-Form $id $frame 'CM_OPTIONS'
    $box = if ($w -ne [IntPtr]::Zero) { Find-Button $w 'Show a progress window*' } else { [IntPtr]::Zero }
    if ($box -ne [IntPtr]::Zero) { [void][Drv098f]::Send($box, 0x00F5, 0, 0, 5000) }
    if ($w -ne [IntPtr]::Zero) { [void](Snap $w 'dlg_options_general'); Press $w 1 }
    Other-Push 'Remote seven'
    Slow 3000 30000
    [void](Fetch-Now $id $frame)
    $seenPw = $false; $seenStrip = 0
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 30 -and ($sw.Elapsed.TotalSeconds -lt 1 -or (Busy $frame))) { if ((PwHwnd $frame) -ne [IntPtr]::Zero) { $seenPw = $true }; $k = Strip $frame; if ($k -eq 1) { $seenStrip = 1 }; Start-Sleep -Milliseconds 50 }
    Idle $frame
    Row 'OPTION-OFF' 'the option off: no window, the strip shows the run' (V ($box -ne [IntPtr]::Zero -and -not $seenPw -and $seenStrip -eq 1)) ("check box {0}; window seen {1}; strip running seen {2}" -f ($box -ne [IntPtr]::Zero), $seenPw, $seenStrip)
    $w = Open-Form $id $frame 'CM_OPTIONS'
    $box = if ($w -ne [IntPtr]::Zero) { Find-Button $w 'Show a progress window*' } else { [IntPtr]::Zero }
    if ($box -ne [IntPtr]::Zero) { [void][Drv098f]::Send($box, 0x00F5, 0, 0, 5000) }
    if ($w -ne [IntPtr]::Zero) { Press $w 1 }

    # CLONE: the slow remote into clones\c1 - the window without a tab, then the new tab
    [void][IO.Directory]::CreateDirectory($Clones)
    $tabs = [int][Tc449]::Prop($frame, 'TcGit.Tabs')
    Slow 3000 30000
    $w = Open-Form $id $frame 'CM_CLONE'
    $set = $false
    if ($w -ne [IntPtr]::Zero) {
        $u = Kid $w 1000; $p = Kid $w 1001; $n = Kid $w 1002
        if ($u -ne [IntPtr]::Zero -and $p -ne [IntPtr]::Zero -and $n -ne [IntPtr]::Zero) { [void][Drv098f]::SetText($u, $script:SlowUrl, 5000); [void][Drv098f]::SetText($p, $Clones, 5000); [void][Drv098f]::SetText($n, 'c1', 5000); $set = $true }
        Press $w 1
    }
    $r = Wait-Pw $frame 8; $pw = $r[0]
    $d8 = PwDesc $pw
    $shot = if ($pw -ne [IntPtr]::Zero) { Snap $pw 'pw_clone' } else { '' }
    $cph = New-Object Collections.Generic.HashSet[string]; $cdet = ''; $cpct = ''; $shotC = ''
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and [int][Tc449]::Prop($frame, 'TcGit.Tabs') -ne $tabs + 1) {
        if ($pw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($pw)) {
            $p = PwText $pw $PwId.Phase; if ($p) { [void]$cph.Add($p) }
            $dd = PwText $pw $PwId.Detail; $pc = PwText $pw ($PwId.Phase + 6)
            if (-not $cdet -and $dd -match '\d+ of \d+' -and $pc -match '^\d+%$') { $cdet = $dd; $cpct = $pc; $shotC = Snap $pw 'pw_clone_counts' }
        }
        # (feature 455 S2: the clone's remote is an ext:: URL - its tab opens after Trust and Open)
        foreach ($h in @(Get-Tops $id)) { if ((Find-Button $h 'Trust and Open') -ne [IntPtr]::Zero) { Press $h 100 } }
        Start-Sleep -Milliseconds 100
    }
    $ok = Wait-Until { [int][Tc449]::Prop($frame, 'TcGit.Tabs') -eq $tabs + 1 } 5
    Idle $frame
    Row 'CLONE' 'clone through the slow transport' (V ($set -and $pw -ne [IntPtr]::Zero -and $d8 -like '*Clone*' -and $cdet -and $ok -and (Test-Path -LiteralPath "$Clones\c1\.git"))) ("{0}; phases [{1}]; counts '{2}' {3}; new tab {4}; {5} {6}" -f (Tail $d8 240), (($cph | Select-Object -First 10) -join ' / '), $cdet, $cpct, $ok, $shot, $shotC)
    [void](Wait-Until { -not [Drv098f]::IsWindow($pw) } 4)

    # TAB-HIDE / TAB-BACK: a fetch in the clone's tab; another tab hides its window, back shows it
    Other-Push 'Remote eight'
    Slow 6000 30000
    [void](Fetch-Now $id $frame)
    $r = Wait-Pw $frame 8; $pw = $r[0]
    Post-Cmd $frame (Cid 'CM_PREVTAB')
    Start-Sleep -Milliseconds 500
    $hidden = $pw -ne [IntPtr]::Zero -and -not [Drv098f]::IsWindowVisible($pw) -and (PwHwnd $frame) -eq [IntPtr]::Zero
    $tbOther = Taskbar $frame
    Row 'TAB-HIDE' 'another tab: the window is hidden' (V $hidden) ("window {0}; hidden {1}; taskbar {2}" -f $pw, $hidden, $tbOther)
    Post-Cmd $frame (Cid 'CM_NEXTTAB')
    Start-Sleep -Milliseconds 500
    $shownAgain = $pw -ne [IntPtr]::Zero -and [Drv098f]::IsWindowVisible($pw) -and (PwHwnd $frame) -eq $pw
    Row 'TAB-BACK' 'its tab again: the window is back' (V $shownAgain) ("visible {0}; property {1}" -f $shownAgain, (PwHwnd $frame))
    Idle $frame

    # CLONE-CANCEL: Cancel a clone while the server waits - the folder it made is removed, said so
    [void](Wait-Until { (PwHwnd $frame) -eq [IntPtr]::Zero } 5)
    Slow 10000 30000
    $w = Open-Form $id $frame 'CM_CLONE'
    if ($w -ne [IntPtr]::Zero) {
        $u = Kid $w 1000; $p = Kid $w 1001; $n = Kid $w 1002
        if ($u -ne [IntPtr]::Zero) { [void][Drv098f]::SetText($u, $script:SlowUrl, 5000); [void][Drv098f]::SetText($p, $Clones, 5000); [void][Drv098f]::SetText($n, 'c2', 5000) }
        Press $w 1
    }
    $r = Wait-Pw $frame 8 '*c2*Clone*'; $pw = $r[0]
    Start-Sleep -Milliseconds 800
    $made = Test-Path -LiteralPath "$Clones\c2"
    $clicked = $pw -ne [IntPtr]::Zero -and (PwClick $pw $PwId.BtnCancel)
    [void](Wait-Until { $pw -ne [IntPtr]::Zero -and (PwText $pw $PwId.Heading) -like '*was cancelled*' } 8)
    Start-Sleep -Milliseconds 400
    $d9 = PwDesc $pw
    $shot = if ($pw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($pw)) { Snap $pw 'pw_clone_cancelled' } else { '' }
    $removed = -not (Test-Path -LiteralPath "$Clones\c2")
    if ($pw -eq [IntPtr]::Zero) { Out ('CLONE-CANCEL windows: ' + (Tail ((@(Get-Tops $id | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ })) -join ' || ') 900) + '; strip ' + (Strip $frame) + '; tabs ' + [Tc449]::Prop($frame, 'TcGit.Tabs')) }
    Row 'CLONE-CANCEL' 'cancel a clone while the server waits' (V ($clicked -and $removed -and (PwText $pw $PwId.Note) -like 'The folder*c2*was removed*')) ("folder made {0}; clicked {1}; removed {2}; {3}; {4}" -f $made, $clicked, $removed, (Tail $d9 300), $shot)
    Close-Pw $pw

    Row 'FOREGROUND' 'the window never rises above another application; flash at the end' 'NOT DRIVEN' 'no foreground window on the hidden desktop - a person check'
    Row 'NARRATOR' 'announcements of the steps and the end' 'NOT DRIVEN' 'UI Automation notifications need a screen reader - a person check'
    Row 'DPI-HC' '150 % and High Contrast' 'NOT DRIVEN' 'the hidden desktop runs at 100 % - a person check'
    Row 'SIGN-IN' 'Git waits in another window (Go to That Window)' 'NOT DRIVEN' 'no credential prompt without a network - a person check'

    # exit: no leak box, exit code 0
    [void][Drv098f]::PostMessageW($frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not [Drv098f]::IsWindow($frame) } 10)
    $dbgErr = [Tc449Dbg]::Start($id)
    [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not (Test-Alive $id) } 20)
    $leakWin = $false
    if (Test-Alive $id) { $tops = @(Get-Tops $id | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ }); $leakWin = ($tops -join ' ') -match 'Detected memory leaks'; Out ("STILL RUNNING: " + ($tops -join ' || ')) }
    Stop-Tc $id
    $dbg = @([Tc449Dbg]::Stop())
    [IO.File]::WriteAllLines((Join-Path $ShotDir 'debug_output.txt'), [string[]]$dbg)
    $leakLines = @($dbg | Where-Object { $_ -match 'Detected memory leaks|normal block at' })
    Row 'LEAKS' 'debug heap at the exit' (V (-not $leakWin -and $leakLines.Count -eq 0)) ("leak box={0}; leak lines {1}; {2} debug lines {3}" -f $leakWin, $leakLines.Count, $dbg.Count, $dbgErr)
    $code = ExitCodeOf $id
    Row 'EXIT' 'program exit' (V ($code -eq '0x00000000' -or $code -eq 'unknown')) ("exit code {0}" -f $code)
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    $env:GIT_CONFIG_GLOBAL = $oldGlobal
    $env:GIT_CONFIG_NOSYSTEM = $null
    $env:TC451_SLOW_CTL = $null
    $env:TC451_SLOW_LOG = $null
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Mine $p } }
    [void](Restore-Reg $regFile $existed)
    Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Row 'BUGREPORTS' 'bug reports written during the run' (V ($newReports.Count -eq 0)) ("{0} new: {1}" -f $newReports.Count, ($newReports -join ', '))
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails }
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows
