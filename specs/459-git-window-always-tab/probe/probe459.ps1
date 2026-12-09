<#
.SYNOPSIS
    Backlog item git-client-window-always-has-a-tab probe: the Git window never shows a state
    without a tab - closing the last repository tab shows the New Tab page, closing the New Tab
    page when it is the only tab (Esc, Ctrl+W, the strip's close) closes the window, "+" (and
    File > New Tab / Ctrl+T) is off while the page is active and on otherwise, "+" shows the page
    without a folder line, a repository opened by any route while the page is the only tab takes
    its place, the page shown for a folder at the start keeps the restored tabs behind it.

.DESCRIPTION
    Fixture outside every repository (C:\tcTAB_probe or %TEMP%): repositories r1, r2, r3 and the
    folder plain (no repository). The Git Client's configuration is neutralised for the run and
    the whole key restored at the end (backup / restore of HKCU\Software\Tandem Commander).

    Observed through the Git window's probe seam: TcGit.Page (0 none, 1 exists, 2 active),
    TcGit.PagePos, TcGit.StripActive, TcGit.Tabs, TcGit.PlusOff (new: 1 = "+" is off); the start
    panel's window text; the File menu read with GetMenuState after WM_INITMENUPOPUP (light).

    Rows: OPEN, LAST-TAB, PLUS-OFF, PLUS-OFF-KEY, LONE-ROUTE, PLUS-ON, PLUS-NOFOLDER, LONE-ESC,
    NOTREPO-START, LONE-CTRLW, START-RESTORE, START-RESTORE-CLOSE, LONE-STRIP-X, START-REPO,
    START-NOPATH and MOUSE-PAINT (NOT DRIVEN), LEAKS, EXIT, BUGREPORTS.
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

if (-not ('TcTab' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

public static class TcTab
{
    [DllImport("user32.dll")] public static extern IntPtr GetMenu(IntPtr h);
    [DllImport("user32.dll")] public static extern IntPtr GetSubMenu(IntPtr m, int pos);
    [DllImport("user32.dll")] public static extern uint GetMenuState(IntPtr m, uint id, uint flags);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    // WM_INITMENUPOPUP to the owner: the program updates the menu's enabled states
    public static void Init(IntPtr owner, IntPtr menu, int pos) { IntPtr r; SendMessageTimeoutW(owner, 0x0117, menu, (IntPtr)pos, 0, 5000, out r); }
    // the state of a command of the File menu after WM_INITMENUPOPUP (-1 = not found)
    public static int FileCmdState(IntPtr frame, int id)
    {
        IntPtr bar = GetMenu(frame);
        if (bar == IntPtr.Zero) return -1;
        IntPtr file = GetSubMenu(bar, 0);
        Init(frame, file, 0);
        uint st = GetMenuState(file, (uint)id, 0);
        return st == 0xFFFFFFFF ? -1 : (int)st;
    }
}
'@
}

# ---- fixture (outside every repository: the user profile here is itself a working tree) ---------
function Outside-Repo([string]$Dir) { $ErrorActionPreference = 'Continue'; & git.exe -C $Dir rev-parse --git-dir *> $null; return ($LASTEXITCODE -ne 0) }
$FxBase = $null
foreach ($c in @($TempRoot, ($env:SystemDrive + '\'), ((Split-Path $Repo -Qualifier) + '\'))) { if ((Test-Path -LiteralPath $c) -and (Outside-Repo $c)) { $FxBase = $c.TrimEnd('\'); break } }
if (-not $FxBase) { Write-Output 'REFUSED: no folder outside a Git repository for the fixture'; exit 98 }
$FxRoot = $FxBase + '\tcTAB_probe'
$R1 = $FxRoot + '\r1'; $R2 = $FxRoot + '\r2'; $R3 = $FxRoot + '\r3'; $Plain = $FxRoot + '\plain'
$GlobalCfg = $FxRoot + '\global.gitconfig'
$Enc = New-Object Text.UTF8Encoding($false)
function G([string]$Dir, [string[]]$a) {
    $ErrorActionPreference = 'Continue'
    $out = & git.exe -C $Dir @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " in $Dir failed: " + ($out -join ' ')) }
    return (($out | ForEach-Object { "$_" }) -join "`n")
}
function Make-Fixture {
    if (Test-Path -LiteralPath $FxRoot) { Remove-Item -LiteralPath $FxRoot -Recurse -Force }
    foreach ($d in @($FxRoot, $Plain)) { [void][IO.Directory]::CreateDirectory($d) }
    [IO.File]::WriteAllText($GlobalCfg, "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n", $Enc)
    foreach ($r in @($R1, $R2, $R3)) {
        G $FxRoot @('init', '-q', $r) | Out-Null
        [IO.File]::WriteAllText("$r\readme.txt", "fixture`n", $Enc)
        G $r @('add', '-A') | Out-Null
        G $r @('commit', '-q', '-m', 'Initial') | Out-Null
    }
}
function Wait-Until([scriptblock]$Cond, [double]$Seconds = 10) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (& $Cond) { return $true }; Start-Sleep -Milliseconds 100 }
    return [bool](& $Cond)
}
function P([IntPtr]$F, [string]$Name) { return [int][Tc449]::Prop($F, 'TcGit.' + $Name) }
function Busy([IntPtr]$F) { return (P $F 'Busy') -ne 0 }
function Idle([IntPtr]$F, [int]$Seconds = 20) { Start-Sleep -Milliseconds 300; [void](Wait-Until { -not (Busy $F) } $Seconds); Start-Sleep -Milliseconds 300 }
function State([IntPtr]$F) {
    if (-not [Drv098f]::IsWindow($F)) { return 'the Git window is closed' }
    return ("title '{0}'; tabs {1}; page {2} at {3}; strip active {4}; plus off {5}" -f [Drv098f]::Txt($F), (P $F 'Tabs'), (P $F 'Page'), (P $F 'PagePos'), (P $F 'StripActive'), (P $F 'PlusOff'))
}
function Welcome([IntPtr]$F) { return (Kid $F (Cid 'IDW_WELCOME')) }
function WelcomeText([IntPtr]$F) { $w = Welcome $F; if ($w -eq [IntPtr]::Zero) { return '<hidden>' }; $t = [Drv098f]::Txt($w); $i = $t.IndexOf("`n"); if ($i -lt 0) { return $t }; return $t.Substring($i + 1) }
$PageHeading = 'Choose a repository for this tab'
function Cmd([IntPtr]$F, [string]$Name, [int]$Plus = 0) { Post-Cmd $F ((Cid $Name) + $Plus); Start-Sleep -Milliseconds 500; if ([Drv098f]::IsWindow($F)) { Pump $F } }
function Git-Key([int]$Id) { return (Open-GitFromPanel $Id (Get-LeftList $Id)) }
$GcKey = "$RegKey\Settings\Plugins Configuration\GITCLIENT"
function Set-Recent([string[]]$Paths) {
    & cmd.exe /c "reg delete `"$GcKey\Recent`" /f >nul 2>&1"
    for ($i = 0; $i -lt $Paths.Count; $i++) {
        $hex = -join ([Text.Encoding]::UTF8.GetBytes($Paths[$i]) | ForEach-Object { $_.ToString('X2') })
        & reg.exe add "$GcKey\Recent\$i" /v 'Path' /t REG_BINARY /d $hex /f | Out-Null
    }
}
function Set-OpenTabs([string[]]$Paths) {
    & cmd.exe /c "reg delete `"$GcKey`" /v OpenTabs /f >nul 2>&1"
    if ($Paths.Count) {
        $hex = -join ([Text.Encoding]::UTF8.GetBytes((($Paths | ForEach-Object { $_ + "`n" }) -join '')) | ForEach-Object { $_.ToString('X2') })
        & reg.exe add $GcKey /v 'OpenTabs' /t REG_BINARY /d $hex /f | Out-Null
    }
}
# SAFETY: every row acts on the fixture only - the active tab, when there is one, is a fixture repository
function Guard([IntPtr]$F) {
    if (-not [Drv098f]::IsWindow($F)) { return }
    $t = [Drv098f]::Txt($F)
    if ($t -like 'New Tab *' -or $t -like 'Git Client') { return }
    foreach ($n in @('r1', 'r2', 'r3', 'plain')) { if ($t -like ($n + ' *')) { return } }
    throw ("SAFETY: the active tab is not a fixture repository ('" + $t + "') - the probe stops")
}
function Strip-Close([IntPtr]$F, [int]$Strip) {
    $s = Kid $F (Cid 'IDW_TABS')
    [void][Drv098f]::PostMessageW($F, 0x0111, [IntPtr](($Strip -band 0xFFFF) -bor (2 -shl 16)), $s) # GCN_TAB_CLOSE
    Start-Sleep -Milliseconds 600; if ([Drv098f]::IsWindow($F)) { Pump $F }
}
function Strip-Select([IntPtr]$F, [int]$Strip) {
    $s = Kid $F (Cid 'IDW_TABS')
    [void][Drv098f]::PostMessageW($F, 0x0111, [IntPtr](($Strip -band 0xFFFF) -bor (1 -shl 16)), $s) # GCN_TAB_SELECT
    Start-Sleep -Milliseconds 500; Pump $F
}
function Strip-Plus([IntPtr]$F) {
    $s = Kid $F (Cid 'IDW_TABS')
    [void][Drv098f]::PostMessageW($F, 0x0111, [IntPtr](3 -shl 16), $s) # GCN_TAB_NEW (the strip's "+")
    Start-Sleep -Milliseconds 600; Pump $F
}
function Esc-Key([IntPtr]$F) {
    [void][Drv098f]::PostMessageW((Welcome $F), 0x0100, [IntPtr]0x1B, [IntPtr]1)
    [void][Drv098f]::PostMessageW((Welcome $F), 0x0101, [IntPtr]0x1B, [IntPtr]0xC0000001)
    Start-Sleep -Milliseconds 600
}
# the Git window of the process, opened by Ctrl+Shift+G in the left panel at a folder
function Open-At([int]$Id, [string]$Dir) {
    [void](Do-ChangeDir $Id $Dir)
    [void](Git-Key $Id)
    $script:frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $Id; $script:frame -ne [IntPtr]::Zero } 15)
    if ($script:frame -eq [IntPtr]::Zero) { throw "no Git window for $Dir" }
    [void][Tc449]::ShowWindow($script:frame, 9); [Tc449]::Size($script:frame, 1100, 760)
    return $script:frame
}
function Closed([IntPtr]$F) { return (Wait-Until { -not [Drv098f]::IsWindow($F) } 6) }
$MF_GRAYED = 3

# ---- run ---------------------------------------------------------------------------------------
$fails = 0
$regFile = Join-Path $env:TEMP ('tcTAB_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    $env:GIT_CONFIG_NOSYSTEM = '1'
    Make-Fixture
    Out ("Fixture: {0}; exe {1}" -f $FxRoot, $Exe)
    Set-Config
    Set-Recent @($R3, $R2, $R1)
    Set-OpenTabs @()
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    $StartDir = $FxRoot
    $id = Start-Tc $R1
    Start-Sleep -Milliseconds 1000

    # OPEN: Ctrl+Shift+G in r1 (nothing saved to restore)
    $frame = Open-At $id $R1
    [void](Wait-Until { (P $frame 'Tabs') -ge 1 } 15); Idle $frame
    Row 'OPEN' 'Ctrl+Shift+G in r1' (V ([Drv098f]::Txt($frame) -like 'r1 *' -and (P $frame 'Tabs') -eq 1 -and (P $frame 'Page') -eq 0)) (State $frame)
    Guard $frame

    # LAST-TAB: Ctrl+W on the only repository tab - the New Tab page, the window stays
    Cmd $frame 'CM_CLOSETAB'; Idle $frame 5
    $wt = WelcomeText $frame
    $shot = Snap $frame 'last_tab_closed'
    Row 'LAST-TAB' 'the last repository tab closed: the New Tab page, not a window without a tab' (V ([Drv098f]::IsWindow($frame) -and (P $frame 'Tabs') -eq 0 -and (P $frame 'Page') -eq 2 -and (P $frame 'PagePos') -eq 0 -and [Drv098f]::Txt($frame) -like 'New Tab *' -and $wt -eq $PageHeading)) ("{0}; panel '{1}'; {2}" -f (State $frame), (Esc $wt), $shot)

    # PLUS-OFF: the page active - "+" and File > New Tab are off
    $st = [TcTab]::FileCmdState($frame, (Cid 'CM_NEWTAB'))
    Row 'PLUS-OFF' 'the page active: File > New Tab grayed, "+" off' (V ($st -ge 0 -and ($st -band $MF_GRAYED) -ne 0 -and (P $frame 'PlusOff') -eq 1)) ("menu state {0}; {1}" -f $st, (State $frame))
    # PLUS-OFF-KEY: Ctrl+T / the strip's "+" change nothing (the same page, no second)
    $before = State $frame
    Strip-Plus $frame
    Cmd $frame 'CM_NEWTAB'
    Row 'PLUS-OFF-KEY' '"+" and Ctrl+T on the active page change nothing' (V ((State $frame) -eq $before -and (P $frame 'Page') -eq 2)) ("before: {0}; after: {1}" -f $before, (State $frame))

    # LONE-ROUTE: the page is the only tab - a menu route's repository takes its place
    Cmd $frame 'CM_RECENT0' 2 # recent list r3, r2, r1 -> r1 was opened last: r1, r3, r2
    [void](Wait-Until { (P $frame 'Tabs') -eq 1 } 10); Idle $frame
    Row 'LONE-ROUTE' 'File > Recent on the lone page: the repository takes its place' (V ((P $frame 'Tabs') -eq 1 -and (P $frame 'Page') -eq 0 -and [Drv098f]::Txt($frame) -like 'r2 *')) (State $frame)
    Guard $frame

    # PLUS-ON: a repository tab active - "+" on; "+" shows the page after the tab
    $st = [TcTab]::FileCmdState($frame, (Cid 'CM_NEWTAB'))
    $on = (P $frame 'PlusOff') -eq 0 -and $st -ge 0 -and ($st -band $MF_GRAYED) -eq 0
    Strip-Plus $frame
    Row 'PLUS-ON' 'a repository tab active: "+" on and shows the page' (V ($on -and (P $frame 'Page') -eq 2 -and (P $frame 'PagePos') -eq 1 -and (P $frame 'Tabs') -eq 1)) ("menu state {0}; {1}" -f $st, (State $frame))

    # PLUS-NOFOLDER: the page shown for a folder (Ctrl+Shift+G in plain), then "+" from r2 - no folder line
    [void](Do-ChangeDir $id $Plain)
    [void](Git-Key $id)
    [void](Wait-Until { (WelcomeText $frame) -like '*plain is not inside*' } 8); Pump $frame
    $wtF = WelcomeText $frame
    Strip-Select $frame 0
    Strip-Plus $frame
    $wt = WelcomeText $frame
    Row 'PLUS-NOFOLDER' '"+" shows the page without the folder line' (V ($wtF -like '*plain is not inside*' -and (P $frame 'Page') -eq 2 -and $wt -eq $PageHeading)) ("with the folder: '{0}'; after +: '{1}'; {2}" -f (Esc $wtF), (Esc $wt), (State $frame))

    # LONE-ESC: the repository tab closed behind the page (middle click), Esc on the lone page - the window closes
    Strip-Close $frame 0
    $alone = State $frame
    Esc-Key $frame
    $gone = Closed $frame
    Row 'LONE-ESC' 'Esc on the page that is the only tab closes the Git window' (V ($alone -like "*tabs 0; page 2 at 0*" -and $gone)) ("alone: {0}; after Esc: {1}" -f $alone, (State $frame))
    if (-not $gone) { [void][Drv098f]::PostMessageW($frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); [void](Closed $frame) }

    # NOTREPO-START: Ctrl+Shift+G in plain without a Git window - the page for the folder
    $frame = Open-At $id $Plain
    [void](Wait-Until { (WelcomeText $frame) -like '*plain is not inside*' } 10); Idle $frame
    $wt = WelcomeText $frame
    $shot = Snap $frame 'notrepo_start'
    Row 'NOTREPO-START' 'a new Git window for a folder outside a repository: the page for it' (V ((P $frame 'Tabs') -eq 0 -and (P $frame 'Page') -eq 2 -and $wt -eq ("{0}`n{1} is not inside a Git repository." -f $PageHeading, $Plain))) ("{0}; panel '{1}'; {2}" -f (State $frame), (Esc $wt), $shot)

    # LONE-CTRLW: Ctrl+W on that page - the window closes
    Cmd $frame 'CM_CLOSETAB'
    $gone = Closed $frame
    Row 'LONE-CTRLW' 'Ctrl+W on the page that is the only tab closes the Git window' (V $gone) (State $frame)
    if (-not $gone) { [void][Drv098f]::PostMessageW($frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); [void](Closed $frame) }

    # START-RESTORE: saved tabs r1, r3 (the window closed with them: the configuration lives in the
    # program, the registry is only its copy); Ctrl+Shift+G in plain - the page for the folder stays
    # active, the tabs come behind it
    $frame = Open-At $id $R1
    [void](Wait-Until { (P $frame 'Tabs') -eq 1 } 10); Idle $frame
    [void](Do-ChangeDir $id $R3); [void](Git-Key $id)
    [void](Wait-Until { (P $frame 'Tabs') -eq 2 } 10); Idle $frame
    [void][Drv098f]::PostMessageW($frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); [void](Closed $frame)
    $frame = Open-At $id $Plain
    [void](Wait-Until { (P $frame 'Tabs') -eq 2 -and (WelcomeText $frame) -like '*plain is not inside*' } 15); Idle $frame
    Row 'START-RESTORE' 'the page for a folder at the start: active, the restored tabs behind it' (V ((P $frame 'Tabs') -eq 2 -and (P $frame 'Page') -eq 2 -and [Drv098f]::Txt($frame) -like 'New Tab *')) (State $frame)

    # START-RESTORE-CLOSE (finding F1): the window closed at once (Esc on the page) while r1 and r3
    # are still being restored - the next start restores both again
    [void][Drv098f]::PostMessageW($frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); [void](Closed $frame)
    [void](Do-ChangeDir $id $Plain)
    [void](Git-Key $id)
    $script:frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $id; $script:frame -ne [IntPtr]::Zero } 15)
    $early = State $frame
    Esc-Key $frame
    $gone = Closed $frame
    $frame = Open-At $id $Plain
    [void](Wait-Until { (P $frame 'Tabs') -eq 2 } 15); Idle $frame
    Row 'START-RESTORE-CLOSE' 'closed while the last session''s tabs were being restored: they stay saved' (V ($gone -and (P $frame 'Tabs') -eq 2)) ("at the Esc: {0}; closed {1}; reopened: {2}" -f $early, $gone, (State $frame))

    # LONE-STRIP-X: both tabs closed by the strip, then the page's own close - the window closes
    $g = 0
    while ((P $frame 'Tabs') -gt 0 -and $g -lt 4) { $si = if ((P $frame 'PagePos') -eq 0) { 1 } else { 0 }; Strip-Close $frame $si; $g++ }
    $alone = State $frame
    Strip-Close $frame 0
    $gone = Closed $frame
    Row 'LONE-STRIP-X' 'the strip''s close on the page that is the only tab closes the Git window' (V ($alone -like "*tabs 0; page 2 at 0*" -and $gone)) ("alone: {0}; after: {1}" -f $alone, (State $frame))
    if (-not $gone) { [void][Drv098f]::PostMessageW($frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); [void](Closed $frame) }

    # START-REPO: saved tab r1 (the window closed with it); Ctrl+Shift+G in r2 - r2 active, r1
    # behind it, no page left
    $frame = Open-At $id $R1
    [void](Wait-Until { (P $frame 'Tabs') -eq 1 } 10); Idle $frame
    [void][Drv098f]::PostMessageW($frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); [void](Closed $frame)
    $frame = Open-At $id $R2
    [void](Wait-Until { (P $frame 'Tabs') -eq 2 } 15); Idle $frame
    Start-Sleep -Milliseconds 800
    Row 'START-REPO' 'opened for a repository with a saved tab: both tabs, the panel''s one active, no page' (V ((P $frame 'Tabs') -eq 2 -and (P $frame 'Page') -eq 0 -and [Drv098f]::Txt($frame) -like 'r2 *')) (State $frame)
    Guard $frame

    Row 'START-NOPATH' 'the window opened without a folder (Plugins > Git Client > Clone / Open, cancelled): the page; a restored tab takes its place' 'NOT DRIVEN' 'the plug-in menu of the main window is not driven on the hidden desktop - covered by saltests of SalGitPagePlace; a person check'
    Row 'MOUSE-PAINT' 'the "+" button painted off (grayed, no hover) and its tooltip "A New Tab is already open"' 'NOT DRIVEN' 'no input desktop for hover and tooltips - a person check'

    # exit: no leak box, exit code 0
    [void][Drv098f]::PostMessageW($frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Closed $frame)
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
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Mine $p } }
    if ($FxBase -ne $TempRoot -and (Test-Path -LiteralPath $FxRoot)) { Remove-Item -LiteralPath $FxRoot -Recurse -Force -ErrorAction SilentlyContinue }
    [void](Restore-Reg $regFile $existed)
    Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Row 'BUGREPORTS' 'bug reports written during the run' (V ($newReports.Count -eq 0)) ("{0} new: {1}" -f $newReports.Count, ($newReports -join ', '))
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails }
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows
