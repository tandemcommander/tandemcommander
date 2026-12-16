<#
.SYNOPSIS
    Feature 508 probe: a Git Client tab whose first read ends while another tab is active shows
    its History when the user returns to it (without F5); switching tabs clears the changed-files
    header with the list; a history filter is not carried over to the tab the user returns to.

.DESCRIPTION
    Fixture outside every repository (C:\tc508_probe or %TEMP%): repositories alpha (5 commits),
    bravo (3 commits, the last one changes 2 files), charlie (no commit, no file). The saved tabs
    are planted in the registry (OpenTabs, OpenTabsActive) before each program start, never taken
    from the user's configuration; the whole product key is backed up and restored.

    The Git path option points at the 455 slow-git wrapper (built here into the fixture's bin):
    the control file slows one repository's 'git status' (a call of the tab's refresh only, not of
    the repository look-up or of the history load), so that its refresh ends while the probe has
    already switched to another tab.

    Observed: TcGit.HistoryRows (-1 while loading), TcGit.Tabs, the window title (the active tab),
    the painted changed-files header (IDW_CHANGEDHDR, PrintWindow: ink or none), the author filter
    edit (IDW_AUTHOR) text.

    Rows:
      SWITCH-DURING-LOAD  bravo open; alpha opened as a new tab (its refresh slowed 3 s), the probe
                          switches to bravo at once; alpha's refresh ends in the background; back to
                          alpha -> its 5 commits are listed without F5
      RESTORE-START       the start of the maintainer's report: alpha restored from the saved tabs
                          (its refresh slowed 6 s), the window opened at bravo (its look-up slowed
                          0.4 s a call, so it arrives after alpha was shown); back to alpha -> 5 commits
      HEADER-CLEARED      from bravo (header "2 files") to charlie (no commit, no change), twice (the
                          second time charlie is not read again): the header is empty
      FILTER-SWITCH       bravo filtered by an author nobody has (0 rows), to alpha and back: the
                          filter edits are empty on alpha and on bravo; bravo lists its 3 commits
      CLOSE-BACKGROUND    (review 1) bravo filtered again, the background tab alpha closed by a middle
                          click: bravo keeps its filter field and its filtered list
      CLOSE-LEFT          (review 2) charlie active at index 1 with a typed commit message, bravo (index
                          0, left of it) closed: charlie stays active, the message is kept
      LEAKS-*, EXIT-*, BUGREPORTS
    MUST run through tools\run_on_hidden_desktop.ps1. Exit code = number of FAIL rows. Pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$ShotDir,
    [string]$Repo
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
if (-not $Repo) { $Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path }
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot 'shots' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
$script:ReportsAtStart = @(Reports)

if (-not ('Tc508' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Tc508
{
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, string l, uint flags, uint timeout, out IntPtr result);
    public static bool SetText(IntPtr h, string text)
    {
        IntPtr r;
        return SendMessageTimeoutW(h, 0x000C, IntPtr.Zero, text, 0, 10000, out r) != IntPtr.Zero; // WM_SETTEXT
    }
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    public static long Send(IntPtr h, uint msg, long w, long l)
    {
        IntPtr r;
        if (SendMessageTimeoutW(h, msg, new IntPtr(w), new IntPtr(l), 0, 10000, out r) == IntPtr.Zero) return -999;
        return r.ToInt64();
    }
}
'@
}

# ---- foreign copies of the program (the maintainer's own) ----------------------------------------
# the probe's registry state must never reach a copy the maintainer starts during the run
$script:Foreign = $null
function Foreign-Copy {
    foreach ($p in @(Get-CimInstance Win32_Process -Filter "Name='tandemcommander.exe'" -ErrorAction SilentlyContinue)) {
        if ($Started -notcontains [int]$p.ProcessId) { return ("{0} {1}" -f $p.ProcessId, $p.ExecutablePath) }
    }
    return $null
}
function Check-Foreign { $f = Foreign-Copy; if ($f) { $script:Foreign = $f; throw ("FOREIGN COPY: " + $f + " - the probe stops") } }

# ---- fixture ------------------------------------------------------------------------------------
function Outside-Repo([string]$Dir) { $ErrorActionPreference = 'Continue'; & git.exe -C $Dir rev-parse --git-dir *> $null; return ($LASTEXITCODE -ne 0) }
$FxBase = $null
foreach ($c in @(($env:SystemDrive + '\'), $TempRoot, ((Split-Path $Repo -Qualifier) + '\'))) { if ((Test-Path -LiteralPath $c) -and (Outside-Repo $c)) { $FxBase = $c.TrimEnd('\'); break } }
if (-not $FxBase) { Write-Output 'REFUSED: no folder outside a Git repository for the fixture'; exit 98 }
$FxRoot = $FxBase + '\tc508_probe'
$Names = @('alpha', 'bravo', 'charlie')
function Fx-Dir([string]$n) { return ($FxRoot + '\' + $n) }
$BinDir = $FxRoot + '\bin'
$CtlFile = $FxRoot + '\slow.ctl'
$SlowLog = $FxRoot + '\slow.log'
$GlobalCfg = $FxRoot + '\global.gitconfig'
$RealGit = (Get-Command git.exe).Source
$Enc = New-Object Text.UTF8Encoding($false)
function G([string]$Dir, [string[]]$a) {
    $ErrorActionPreference = 'Continue'
    $out = & $RealGit -C $Dir @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " in $Dir failed: " + ($out -join ' ')) }
}
function Build-SlowGit {
    $lib = Get-Content -Raw -LiteralPath (Join-Path $Repo 'specs\455-git-client-audit\probe\probe455_lib.ps1')
    if ($lib -notmatch "(?s)\`$SlowGitSrc = @'\r?\n(.*?)\r?\n'@") { throw 'the slow-git source was not found in probe455_lib.ps1' }
    $g = Join-Path $BinDir 'git.exe'
    Add-Type -TypeDefinition $matches[1] -OutputAssembly $g -OutputType ConsoleApplication
    return $g
}
function Make-Fixture {
    if (Test-Path -LiteralPath $FxRoot) { cmd.exe /c "rmdir /s /q `"$FxRoot`"" | Out-Null }
    foreach ($d in @($FxRoot, $BinDir)) { [void][IO.Directory]::CreateDirectory($d) }
    [IO.File]::WriteAllText($GlobalCfg, "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n[core]`n`tautocrlf = false`n", $Enc)
    foreach ($n in $Names) { G $FxRoot @('init', '-q', (Fx-Dir $n)) }
    $a = Fx-Dir 'alpha'
    for ($i = 1; $i -le 5; $i++) { [IO.File]::WriteAllText("$a\a$i.txt", "alpha $i`n", $Enc); G $a @('add', '-A'); G $a @('commit', '-q', '-m', "alpha commit $i") }
    $b = Fx-Dir 'bravo'
    [IO.File]::WriteAllText("$b\b1.txt", "bravo 1`n", $Enc); G $b @('add', '-A'); G $b @('commit', '-q', '-m', 'bravo commit 1')
    [IO.File]::WriteAllText("$b\b2.txt", "bravo 2`n", $Enc); G $b @('add', '-A'); G $b @('commit', '-q', '-m', 'bravo commit 2')
    [IO.File]::WriteAllText("$b\b3.txt", "bravo 3`n", $Enc); [IO.File]::WriteAllText("$b\b4.txt", "bravo 4`n", $Enc)
    G $b @('add', '-A'); G $b @('commit', '-q', '-m', 'bravo commit 3 (two files)')
    [IO.File]::WriteAllText($CtlFile, '', $Enc)
    return (Build-SlowGit)
}
function Set-Ctl([string[]]$Lines) { [IO.File]::WriteAllText($CtlFile, (($Lines -join "`n") + "`n"), $Enc) }
function Slowed { return @((Get-Content -LiteralPath $SlowLog -ErrorAction SilentlyContinue) | Where-Object { $_ -match '^\S+ sleep ' }).Count }
function Wait-Until([scriptblock]$Cond, [double]$Seconds = 10) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (& $Cond) { return $true }; Start-Sleep -Milliseconds 100 }
    return [bool](& $Cond)
}
$GcKey = "$RegKey\Settings\Plugins Configuration\GITCLIENT"
function Plant-Tabs([string[]]$Dirs, [int]$Active) {
    & reg.exe add $GcKey /f | Out-Null
    if ($Dirs.Count -eq 0) { & cmd.exe /c "reg delete `"$GcKey`" /v OpenTabs /f >nul 2>&1"; & cmd.exe /c "reg delete `"$GcKey`" /v OpenTabsActive /f >nul 2>&1"; return }
    $text = ($Dirs | ForEach-Object { $_ + "`n" }) -join ''
    $hex = -join ($Enc.GetBytes($text) | ForEach-Object { $_.ToString('X2') })
    & reg.exe add $GcKey /v OpenTabs /t REG_BINARY /d $hex /f | Out-Null
    if ($Active -ge 0) { & reg.exe add $GcKey /v OpenTabsActive /t REG_DWORD /d $Active /f | Out-Null }
    else { & cmd.exe /c "reg delete `"$GcKey`" /v OpenTabsActive /f >nul 2>&1" }
}
function Set-GcOptions([string]$GitExe) {
    $k = "$GcKey\Options"
    & reg.exe add $k /f | Out-Null
    foreach ($n in @{ RestoreTabs = 1; BackgroundFetch = 0; ConfirmHarmless = 0; AutoRefresh = 0 }.GetEnumerator()) { & reg.exe add $k /v $n.Key /t REG_DWORD /d $n.Value /f | Out-Null }
    $hex = -join ($Enc.GetBytes($GitExe) | ForEach-Object { $_.ToString('X2') })
    & reg.exe add $k /v GitPath /t REG_BINARY /d $hex /f | Out-Null
    & cmd.exe /c "reg delete `"$GcKey\Recent`" /f >nul 2>&1"
}

# ---- the window ----------------------------------------------------------------------------------
function P([IntPtr]$F, [string]$Name) { return [int][Tc449]::Prop($F, 'TcGit.' + $Name) }
function Busy([IntPtr]$F) { return (P $F 'Busy') -ne 0 }
function Idle([IntPtr]$F, [int]$Seconds = 20) { Start-Sleep -Milliseconds 300; [void](Wait-Until { -not (Busy $F) } $Seconds); Start-Sleep -Milliseconds 300 }
function Cmd([IntPtr]$F, [string]$Name) { Post-Cmd $F (Cid $Name); Start-Sleep -Milliseconds 300; if ([Drv098f]::IsWindow($F)) { Pump $F } }
function Title([IntPtr]$F) { $t = [Drv098f]::Txt($F); return ($t -split ' ')[0] }
# SAFETY: every row acts on the fixture only
function Guard([IntPtr]$F) {
    Check-Foreign
    if (-not [Drv098f]::IsWindow($F)) { return }
    $t = Title $F
    if ($t -eq 'New' -or $t -eq 'Git' -or $Names -contains $t) { return }
    throw ("SAFETY: the active tab is not a fixture repository ('" + [Drv098f]::Txt($F) + "') - the probe stops")
}
function Git-Key([int]$Id) { return (Open-GitFromPanel $Id (Get-LeftList $Id)) }
function Frame-Of([int]$Id) {
    $script:frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $Id; $script:frame -ne [IntPtr]::Zero } 15)
    if ($script:frame -eq [IntPtr]::Zero) { throw ('no Git window; windows: ' + ((Get-Tops $Id | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ }) -join ' || ')) }
    [void][Tc449]::ShowWindow($script:frame, 9); [Tc449]::Size($script:frame, 1200, 800)
    return $script:frame
}
function Open-At([int]$Id, [string]$Dir) {
    [void](Do-ChangeDir $Id $Dir)
    [void](Git-Key $Id)
    return (Frame-Of $Id)
}
function Activate-Name([IntPtr]$F, [string]$Name) {
    $n = (P $F 'Tabs') + 1
    for ($i = 0; $i -le $n; $i++) { if ((Title $F) -eq $Name) { return $true }; Cmd $F 'CM_NEXTTAB'; Guard $F }
    return ((Title $F) -eq $Name)
}
# the history of the active tab once loaded (TcGit.HistoryRows is -1 while it loads)
function Rows-Settled([IntPtr]$F, [int]$Want, [double]$Seconds = 6) {
    [void](Wait-Until { Pump $F; (P $F 'HistoryRows') -eq $Want } $Seconds)
    return (P $F 'HistoryRows')
}
# the painted changed-files header: ink (a text) or none (the band's background only)
function Header-Ink([IntPtr]$F, [string]$Tag) {
    Pump $F; Start-Sleep -Milliseconds 300
    $band = Kid $F (Cid 'IDW_CHANGEDHDR')
    if ($band -eq [IntPtr]::Zero) { return 'no band' }
    $file = Join-Path $ShotDir ("header_{0}.png" -f $Tag)
    [void][Tc449]::RedrawWindow($band, [IntPtr]::Zero, [IntPtr]::Zero, 0x0001 -bor 0x0004 -bor 0x0100)
    Start-Sleep -Milliseconds 200
    $e = [Tc449]::Shot($band, $file)
    if ($e) { return "shot failed: $e" }
    Add-Type -AssemblyName System.Drawing
    $bmp = [Drawing.Bitmap]::FromFile($file)
    try {
        $lum = { param($c) 0.299 * $c.R + 0.587 * $c.G + 0.114 * $c.B }
        $bg = & $lum ($bmp.GetPixel(2, [int]($bmp.Height / 2)))
        $ink = 0
        for ($x = 4; $x -lt $bmp.Width - 4; $x++) {
            for ($y = 3; $y -lt $bmp.Height - 3; $y++) { if ([Math]::Abs((& $lum ($bmp.GetPixel($x, $y))) - $bg) -gt 90) { $ink++ } }
        }
        if ($ink -gt 0) { return ("ink ({0} px)" -f $ink) }
        return 'none'
    }
    finally { $bmp.Dispose() }
}
function Author-Edit([IntPtr]$F) { return (Kid $F (Cid 'IDW_AUTHOR')) }
# a middle click on strip item $I (GC_TABS_ITEMRECT, WM_USER + 1 of 462: MAKELRESULT(left, right))
function Middle-Click([IntPtr]$F, [int]$I) {
    $h = Kid $F (Cid 'IDW_TABS')
    $r = [Tc508]::Send($h, 0x0401, $I, 0)
    if ($r -le 0) { return $false }
    $x = [int]((($r -band 0xFFFF) + (($r -shr 16) -band 0xFFFF)) / 2); $y = 12
    $l = [long](($y -shl 16) -bor ($x -band 0xFFFF))
    [void][Tc508]::Send($h, 0x0207, 0x10, $l) # WM_MBUTTONDOWN, MK_MBUTTON
    [void][Tc508]::Send($h, 0x0208, 0, $l)    # WM_MBUTTONUP
    Pump $F; Start-Sleep -Milliseconds 500; Pump $F
    return $true
}
function Exit-Program([int]$Id, [IntPtr]$F) {
    if ([Drv098f]::IsWindow($F)) { [void][Drv098f]::PostMessageW($F, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); [void](Wait-Until { -not [Drv098f]::IsWindow($F) } 10) }
    [void][Drv098f]::PostMessageW((Get-Main $Id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    return (Wait-Until { -not (Test-Alive $Id) } 25)
}
function End-Run([int]$Id, [IntPtr]$F, [string]$Tag) {
    $dbgErr = [Tc449Dbg]::Start($Id)
    $gone = Exit-Program $Id $F
    $leakWin = $false
    if (-not $gone) { $tops = @(Get-Tops $Id | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ }); $leakWin = ($tops -join ' ') -match 'Detected memory leaks'; Out ("STILL RUNNING: " + ($tops -join ' || ')) }
    Stop-Tc $Id
    $dbg = @([Tc449Dbg]::Stop())
    [IO.File]::WriteAllLines((Join-Path $ShotDir ("debug_output_{0}.txt" -f $Tag)), [string[]]$dbg)
    $leakLines = @($dbg | Where-Object { $_ -match 'Detected memory leaks|normal block at' })
    Row ("LEAKS-" + $Tag) 'debug heap at the exit' (V (-not $leakWin -and $leakLines.Count -eq 0)) ("leak box={0}; leak lines {1}; {2} debug lines {3}" -f $leakWin, $leakLines.Count, $dbg.Count, $dbgErr)
    $code = ExitCodeOf $Id
    Row ("EXIT-" + $Tag) 'program exit' (V ($gone -and ($code -eq '0x00000000' -or $code -eq 'unknown'))) ("exited {0}; exit code {1}" -f $gone, $code)
}

# ---- run ---------------------------------------------------------------------------------------
$fails = 0
Check-Foreign
$regFile = Join-Path $env:TEMP ('tc508_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    $env:GIT_CONFIG_NOSYSTEM = '1'
    $slowGit = Make-Fixture
    $env:TC455_REAL_GIT = $RealGit
    $env:TC455_CTL = $CtlFile
    $env:TC455_SLOW_LOG = $SlowLog
    Out ("Fixture: {0}; exe {1}; git wrapper {2}" -f $FxRoot, $Exe, $slowGit)
    Set-Config
    Set-GcOptions $slowGit
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    $A = Fx-Dir 'alpha'; $B = Fx-Dir 'bravo'; $C = Fx-Dir 'charlie'
    $StartDir = $FxRoot # (the right panel of Start-Tc)

    # ===== run 1: a tab switched away from during its first read ===================================
    Plant-Tabs @() -1
    $id = Start-Tc $B
    Start-Sleep -Milliseconds 800
    $frame = Open-At $id $B
    [void](Wait-Until { (P $frame 'Tabs') -eq 1 } 20); Idle $frame; Guard $frame
    $bRows = Rows-Settled $frame 3 10
    Out ("  bravo open: title {0}; rows {1}" -f (Title $frame), $bRows)

    # SWITCH-DURING-LOAD
    Set-Ctl @('slow 3000 tc508_probe.alpha.* status')
    $before = Slowed
    [void](Do-ChangeDir $id $A)
    [void](Git-Key $id)
    $added = Wait-Until { (P $frame 'Tabs') -eq 2 -and (Title $frame) -eq 'alpha' } 10
    $tAdded = Title $frame
    Cmd $frame 'CM_NEXTTAB'   # alpha's read still runs (slowed): to bravo at once
    Guard $frame
    $tAway = Title $frame
    $bAway = P $frame 'HistoryRows'
    # alpha's refresh ends in the background (3 s after it began)
    $ended = Wait-Until { (Slowed) -gt $before -and @((Get-Content -LiteralPath $SlowLog -ErrorAction SilentlyContinue) | Where-Object { $_ -match ' end ' }).Count -gt 0 } 8
    Start-Sleep -Milliseconds 4000
    Set-Ctl @()
    $stillAway = Title $frame
    [void](Activate-Name $frame 'alpha'); Guard $frame
    $aRows = Rows-Settled $frame 5 6
    $shot = Snap $frame 'switch_during_load'
    Row 'SWITCH-DURING-LOAD' 'alpha opened (its read slowed 3 s), bravo active at once, back to alpha after the read ended: 5 commits listed without F5' (V ($added -and $ended -and $tAway -eq 'bravo' -and $stillAway -eq 'bravo' -and $aRows -eq 5)) ("alpha tab added {0} ({1}); after the switch {2} (rows {3}); still {4} when the read ended (ended {8}); slowed calls {5}; alpha rows {6} (want 5); {7}" -f $added, $tAdded, $tAway, $bAway, $stillAway, ((Slowed) - $before), $aRows, $shot, $ended)

    # HEADER-CLEARED: bravo with HEAD selected ("2 files"), then charlie (no commit, no change)
    [void](Activate-Name $frame 'bravo'); Guard $frame
    [void](Rows-Settled $frame 3 6); Start-Sleep -Milliseconds 800
    $hB = Header-Ink $frame 'bravo'
    [void](Do-ChangeDir $id $C)
    [void](Git-Key $id)
    [void](Wait-Until { (P $frame 'Tabs') -eq 3 -and (Title $frame) -eq 'charlie' } 10); Idle $frame; Guard $frame
    Start-Sleep -Milliseconds 1000
    $hC = Header-Ink $frame 'charlie'
    $cRows = P $frame 'HistoryRows'
    # the second visit: charlie is loaded (nothing is read again, nothing selected)
    [void](Activate-Name $frame 'bravo'); Guard $frame
    [void](Rows-Settled $frame 3 6); Start-Sleep -Milliseconds 800
    $hB2 = Header-Ink $frame 'bravo2'
    [void](Activate-Name $frame 'charlie'); Guard $frame
    Start-Sleep -Milliseconds 1000
    $hC2 = Header-Ink $frame 'charlie2'
    Row 'HEADER-CLEARED' 'bravo (HEAD selected, header "2 files") to charlie (no commit, no change), twice (the second time charlie is not read again): the changed-files header is empty' (V ($hB -like 'ink*' -and $hC -eq 'none' -and $hB2 -like 'ink*' -and $hC2 -eq 'none')) ("bravo header {0}; charlie header {1}; charlie rows {2}; again: bravo {3}, charlie {4} (want none)" -f $hB, $hC, $cRows, $hB2, $hC2)

    # FILTER-SWITCH: bravo filtered by an author nobody has, to alpha and back
    [void](Activate-Name $frame 'bravo'); Guard $frame
    [void](Rows-Settled $frame 3 6)
    $ed = Author-Edit $frame
    $set = [Tc508]::SetText($ed, 'nobody-508')
    $fRows = Rows-Settled $frame 0 6
    [void](Activate-Name $frame 'alpha'); Guard $frame
    Start-Sleep -Milliseconds 1200
    $aRowsF = Rows-Settled $frame 5 6
    $edA = [Drv098f]::GetText((Author-Edit $frame), 5000)
    [void](Activate-Name $frame 'bravo'); Guard $frame
    Start-Sleep -Milliseconds 1200
    $back = Rows-Settled $frame 3 6
    $edText = [Drv098f]::GetText((Author-Edit $frame), 5000)
    Row 'FILTER-SWITCH' 'bravo filtered (author nobody-508, 0 rows), to alpha and back: on alpha the filter edit is empty (5 commits); back on bravo the edit is empty and bravo lists its 3 commits' (V ($set -and $fRows -eq 0 -and $aRowsF -eq 5 -and $edA -eq '' -and $back -eq 3 -and $edText -eq '')) ("filtered rows {0}; on alpha: rows {1}, author edit '{2}' (want empty); back on bravo: rows {3} (want 3), author edit '{4}' (want empty)" -f $fRows, $aRowsF, (Esc $edA), $back, (Esc $edText))
    # CLOSE-BACKGROUND (review 1): bravo filtered again; alpha (strip item 1, in the background) closed
    # by a middle click - bravo keeps its filter field and its filtered list (0 rows)
    $tabsBefore = P $frame 'Tabs'
    $set2 = [Tc508]::SetText((Author-Edit $frame), 'nobody-508')
    $fRows2 = Rows-Settled $frame 0 6
    $clicked = Middle-Click $frame 1
    Start-Sleep -Milliseconds 1500
    Guard $frame
    $tabsAfter = P $frame 'Tabs'
    $tClose = Title $frame
    $edClose = [Drv098f]::GetText((Author-Edit $frame), 5000)
    $rowsClose = P $frame 'HistoryRows'
    $order = @()
    for ($i = 0; $i -lt $tabsAfter; $i++) { Cmd $frame 'CM_NEXTTAB'; Guard $frame; $order += (Title $frame) }
    Row 'CLOSE-BACKGROUND' 'bravo filtered (nobody-508, 0 rows), the background tab alpha closed by a middle click: bravo stays active with its filter field and its filtered list' (V ($set2 -and $fRows2 -eq 0 -and $clicked -and $tabsBefore -eq 3 -and $tabsAfter -eq 2 -and $tClose -eq 'bravo' -and $edClose -eq 'nobody-508' -and $rowsClose -eq 0 -and ($order -notcontains 'alpha'))) ("tabs {0} -> {1}; active {2}; author edit '{3}' (want nobody-508); rows {4} (want 0); tabs left {5}" -f $tabsBefore, $tabsAfter, $tClose, (Esc $edClose), $rowsClose, ($order -join ','))
    # CLOSE-LEFT (review 2, written by the reviewer): charlie active (index 1), a commit message typed, bravo (index 0, left of the active) closed
    [void](Activate-Name $frame 'charlie'); Guard $frame
    Start-Sleep -Milliseconds 1200
    Cmd $frame 'CM_FILESTATUS'; Start-Sleep -Milliseconds 800
    $ce = Kid $frame (Cid 'IDW_COMMITEDIT')
    $setC = [Tc508]::SetText($ce, 'draft-508-left')
    Start-Sleep -Milliseconds 300
    $tabsL0 = P $frame 'Tabs'
    $stripL0 = P $frame 'StripActive'
    $clickedL = Middle-Click $frame 0
    Start-Sleep -Milliseconds 1500
    Guard $frame
    $tabsL1 = P $frame 'Tabs'
    $stripL1 = P $frame 'StripActive'
    $tL = Title $frame
    $ceText = [Drv098f]::GetText((Kid $frame (Cid 'IDW_COMMITEDIT')), 5000)
    Row 'CLOSE-LEFT' 'charlie active at index 1 with a typed commit message; bravo (index 0) closed: charlie stays active, strip active item moves, message kept' (V ($setC -and $clickedL -and $tabsL0 -eq 2 -and $tabsL1 -eq 1 -and $tL -eq 'charlie' -and $stripL1 -eq 0 -and $ceText -eq 'draft-508-left')) ("ce {0}; tabs {1} -> {2}; strip active {3} -> {4}; title {5}; commit text '{6}'" -f $ce, $tabsL0, $tabsL1, $stripL0, $stripL1, $tL, (Esc $ceText))
    [void][Tc508]::SetText((Kid $frame (Cid 'IDW_COMMITEDIT')), '')
    End-Run $id $frame 'run1'

    # ===== run 2: the start of the report - a restored tab read in the background ==================
    Check-Foreign
    Plant-Tabs @($A) 0
    Set-Ctl @('slow 6000 tc508_probe.alpha.* status', 'slow 400 tc508_probe.bravo.*rev-parse')
    $before = Slowed
    $id = Start-Tc $B
    Start-Sleep -Milliseconds 800
    $frame = Open-At $id $B
    $seq = @()
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $last = ''
    while ($sw.Elapsed.TotalSeconds -lt 11) {
        $t = Title $frame
        if ($t -ne $last) { $seq += ("{0:N1}s {1}" -f $sw.Elapsed.TotalSeconds, $t); $last = $t }
        Start-Sleep -Milliseconds 100
    }
    Guard $frame
    Set-Ctl @()
    $tabs = P $frame 'Tabs'
    $tNow = Title $frame
    [void](Activate-Name $frame 'alpha'); Guard $frame
    $aRows = Rows-Settled $frame 5 6
    $shot = Snap $frame 'restore_start'
    Row 'RESTORE-START' 'alpha restored (its read slowed 6 s), the window opened at bravo (look-up slowed 0.4 s a call): bravo active when alpha''s read ends; back to alpha -> 5 commits' (V ($tabs -eq 2 -and $tNow -eq 'bravo' -and $aRows -eq 5)) ("titles {0}; tabs {1}; active after 11 s {2}; slowed calls {3}; alpha rows {4} (want 5); {5}" -f ($seq -join ' > '), $tabs, $tNow, ((Slowed) - $before), $aRows, $shot)
    End-Run $id $frame 'run2'
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    $env:GIT_CONFIG_GLOBAL = $oldGlobal
    $env:GIT_CONFIG_NOSYSTEM = $null
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Mine $p } }
    if (Test-Path -LiteralPath $FxRoot) { cmd.exe /c "rmdir /s /q `"$FxRoot`"" | Out-Null }
    $f = Foreign-Copy
    if ($f) { Out ("Registry: NOT restored - a foreign copy runs ({0}); backup kept at {1}" -f $f, $regFile) }
    else {
        [void](Restore-Reg $regFile $existed)
        Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue
    }
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Row 'BUGREPORTS' 'bug reports written during the run' (V ($newReports.Count -eq 0)) ("{0} new: {1}" -f $newReports.Count, ($newReports -join ', '))
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails }
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows
