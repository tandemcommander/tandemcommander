<#
.SYNOPSIS
    Feature 452 probe: the Git Client's "New Tab" page - "+" / Ctrl+T show the start panel as a
    tab of its own (no folder picker), a choice on the page replaces it, menu routes add a tab and
    leave the page, Ctrl+Tab / Esc / Ctrl+W / the strip's close over the page, the page shown for a
    folder that is not a repository (Ctrl+Shift+G - no box), Create / Clone / Open starting in that
    folder, the window without a repository tab (459: the page is its only tab), Remove from List on a recent item (refused for an open one), the Help
    menu without the missing help and F1 doing nothing, the page never restored.

.DESCRIPTION
    Fixture under %TEMP%\tc452 (plain git, no network): repositories r1, r2, r3, the folders plain
    and plain2 (no repository). The Git Client's configuration in the registry is neutralised for
    the run (the open tabs of the last session removed, the recent list = r3, r2, r1) and the whole
    key restored at the end (backup / restore of HKCU\Software\Tandem Commander).

    Observed through the Git window's probe seam: TcGit.Page (0 none, 1 exists, 2 active),
    TcGit.PagePos, TcGit.StripActive, TcGit.Tabs, TcGit.WelcomeItems, TcGit.RecentCount,
    TcGit.StripKind; the start panel's window text (heading, folder line); the menu bar read
    with GetMenuString after WM_INITMENUPOPUP (light theme; dark menus are owner-drawn).

    Rows: OPEN, PLUS, PLUS-AGAIN, PAGE-RECENT, MENU-ROUTE, CTRL-TAB, PAGE-OPEN-ALREADY, ESC,
    CTRL-W, STRIP-CLOSE, PAGE-MENU, NOTREPO-GITKEY, NOTREPO-EXISTING, PAGE-INIT-PREFILL,
    PAGE-CLONE-PARENT, PAGE-OPEN-START, PAGE-INIT, EMPTY-WINDOW, EMPTY-NOTREPO, RECENT-REMOVE,
    RECENT-CONTEXT, RECENT-CONTEXT-X64, RECENT-REFUSED, HELP-MENU, F1, MENU-STATE, RECENT-EMPTY-MENU, RESTART,
    RECENT-SAVED, NOTREPO-FOCUS, KEYS-HOME-END, the NOT DRIVEN
    rows, LEAKS, EXIT, BUGREPORTS.
    MUST run through tools\run_on_hidden_desktop.ps1. Exit code = number of FAIL rows. Pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$ShotDir,
    [string]$Lib,
    [ValidateSet('light', 'dark')][string]$Theme = 'light',
    [switch]$F1Only # (the negative control of F1: the old build's earlier rows leave modal pickers open)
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

if (-not ('Tc452' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

public static class Tc452
{
    [DllImport("user32.dll")] public static extern IntPtr GetMenu(IntPtr h);
    [DllImport("user32.dll")] public static extern int GetMenuItemCount(IntPtr m);
    [DllImport("user32.dll")] public static extern IntPtr GetSubMenu(IntPtr m, int pos);
    [DllImport("user32.dll")] public static extern uint GetMenuItemID(IntPtr m, int pos);
    [DllImport("user32.dll")] public static extern uint GetMenuState(IntPtr m, uint id, uint flags);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetMenuStringW(IntPtr m, uint id, StringBuilder s, int n, uint flags);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    public delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc cb, IntPtr l);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }

    public static string Str(IntPtr m, int pos) { var s = new StringBuilder(1024); GetMenuStringW(m, (uint)pos, s, 1024, 0x400); return s.ToString(); }
    // WM_INITMENUPOPUP to the owner: the program updates the menu's enabled states
    public static void Init(IntPtr owner, IntPtr menu, int pos) { IntPtr r; SendMessageTimeoutW(owner, 0x0117, menu, (IntPtr)pos, 0, 5000, out r); }
    // "pos|id|state|text" of every item of a menu (sub menus: id = -1)
    public static string[] Items(IntPtr m)
    {
        var r = new List<string>();
        int n = GetMenuItemCount(m);
        for (int i = 0; i < n; i++)
        {
            uint id = GetMenuItemID(m, i);
            uint st = GetMenuState(m, (uint)i, 0x400);
            r.Add(string.Format("{0}|{1}|{2}|{3}", i, (int)id, st, Str(m, i)));
        }
        return r.ToArray();
    }
    // the visible popup menu windows (#32768) of a process
    public static IntPtr[] Popups(uint pid)
    {
        var r = new List<IntPtr>();
        EnumWindows((h, l) =>
        {
            uint p; GetWindowThreadProcessId(h, out p);
            var c = new StringBuilder(64); GetClassNameW(h, c, 64);
            if (p == pid && c.ToString() == "#32768" && IsWindowVisible(h)) r.Add(h);
            return true;
        }, IntPtr.Zero);
        return r.ToArray();
    }
    public static IntPtr PopupMenu(IntPtr popup) { IntPtr r; SendMessageTimeoutW(popup, 0x01E1, IntPtr.Zero, IntPtr.Zero, 0, 3000, out r); return r; } // MN_GETHMENU
    public static int Width(IntPtr h) { RECT r; GetWindowRect(h, out r); return r.Right - r.Left; }
}
'@
}

# ---- fixture -----------------------------------------------------------------------------------
# the fixture lives outside every repository: Git (and the Git Client, which never passes
# GIT_CEILING_DIRECTORIES on) finds a repository in any folder above it - the first run found the
# user profile to be one, so "plain" under %TEMP% opened it; a subst drive does not help (Git
# resolves it to the real path)
function Outside-Repo([string]$Dir) { $ErrorActionPreference = 'Continue'; & git.exe -C $Dir rev-parse --git-dir *> $null; return ($LASTEXITCODE -ne 0) }
$FxBase = $null
foreach ($c in @($TempRoot, ($env:SystemDrive + '\'), ((Split-Path $Repo -Qualifier) + '\'))) { if ((Test-Path -LiteralPath $c) -and (Outside-Repo $c)) { $FxBase = $c.TrimEnd('\'); break } }
if (-not $FxBase) { Write-Output 'REFUSED: no folder outside a Git repository for the fixture'; exit 98 }
$FxRoot = $FxBase + '\tc452_probe'
$R1 = $FxRoot + '\r1'; $R2 = $FxRoot + '\r2'; $R3 = $FxRoot + '\r3'
$Plain = $FxRoot + '\plain'; $Plain2 = $FxRoot + '\plain2'; $Plain3 = $FxRoot + '\plain3'
$Clones = $FxRoot + '\clones'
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
    foreach ($d in @($FxRoot, $Plain, $Plain2, $Plain3, $Clones)) { [void][IO.Directory]::CreateDirectory($d) }
    $cfg = "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n"
    [IO.File]::WriteAllText($GlobalCfg, $cfg, $Enc)
    foreach ($r in @($R1, $R2, $R3)) {
        G $FxRoot @('init', '-q', $r) | Out-Null
        [IO.File]::WriteAllText("$r\readme.txt", "fixture`n", $Enc)
        G $r @('add', '-A') | Out-Null
        G $r @('commit', '-q', '-m', 'Initial') | Out-Null
    }
    [IO.File]::WriteAllText("$Plain2\notes.txt", "not a repository`n", $Enc)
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
    return ("title '{0}'; tabs {1}; page {2} at {3}; strip active {4}; panel items {5}, recent {6}" -f [Drv098f]::Txt($F), (P $F 'Tabs'), (P $F 'Page'), (P $F 'PagePos'), (P $F 'StripActive'), (P $F 'WelcomeItems'), (P $F 'RecentCount'))
}
function Welcome([IntPtr]$F) { return (Kid $F (Cid 'IDW_WELCOME')) }
# the panel's window text: line 1 = the focused item (what a screen reader reads on every move),
# then the heading and the folder line; WelcomeText = the heading and the folder line
function WelcomeAll([IntPtr]$F) { $w = Welcome $F; if ($w -eq [IntPtr]::Zero) { return '<hidden>' }; return [Drv098f]::Txt($w) }
function WelcomeText([IntPtr]$F) { $t = WelcomeAll $F; $i = $t.IndexOf("`n"); if ($i -lt 0) { return $t }; return $t.Substring($i + 1) }
function WelcomeItemLine([IntPtr]$F) { $t = WelcomeAll $F; $i = $t.IndexOf("`n"); if ($i -lt 0) { return $t }; return $t.Substring(0, $i) }
$PageHeading = 'Choose a repository for this tab'
function Cmd([IntPtr]$F, [string]$Name, [int]$Plus = 0) { Post-Cmd $F ((Cid $Name) + $Plus); Start-Sleep -Milliseconds 500; Pump $F }
# the fixture's repository names in the File > Recent Repositories menu (light theme), in order
function Recent-Menu([IntPtr]$F) {
    $bar = [Tc452]::GetMenu($F)
    if ($bar -eq [IntPtr]::Zero) { return @() }
    $file = [Tc452]::GetSubMenu($bar, 0)
    for ($i = 0; $i -lt [Tc452]::GetMenuItemCount($file); $i++) {
        $sub = [Tc452]::GetSubMenu($file, $i)
        if ($sub -ne [IntPtr]::Zero) {
            $its = @([Tc452]::Items($sub))
            if ($its.Count -and ($its[0] -split '\|')[1] -eq [string](Cid 'CM_RECENT0')) { return @($its | ForEach-Object { ($_ -split '\|', 4)[3] }) }
        }
    }
    return @()
}
# the index of a fixture repository in the recent list: from the menu, else the predicted order
function Recent-Index([IntPtr]$F, [string]$Path, [string[]]$Predicted) {
    $m = @(Recent-Menu $F)
    if ($m.Count) { for ($i = 0; $i -lt $m.Count; $i++) { if ($m[$i] -like ('*' + $Path)) { return $i } }; return -1 }
    return [array]::IndexOf($Predicted, $Path)
}
# a window that opens after an action (new top-level windows of the process)
function New-Wins([int]$Id, $Known) { return @(Get-Tops $Id | Where-Object { $Known -notcontains $_ -and [Drv098f]::IsWindowVisible($_) }) }
function Close-New([int]$Id, $Known) { foreach ($w in (New-Wins $Id $Known)) { Post-Cmd $w 2; Start-Sleep -Milliseconds 300; if ([Drv098f]::IsWindow($w)) { [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) } }; Start-Sleep -Milliseconds 400 }
function Git-Key([int]$Id) { return (Open-GitFromPanel $Id (Get-LeftList $Id)) }
function Set-Recent([string[]]$Paths) {
    $gk = "$RegKey\Settings\Plugins Configuration\GITCLIENT"
    & cmd.exe /c "reg delete `"$gk\Recent`" /f >nul 2>&1"
    & cmd.exe /c "reg delete `"$gk`" /v OpenTabs /f >nul 2>&1"
    for ($i = 0; $i -lt $Paths.Count; $i++) {
        $hex = -join ([Text.Encoding]::UTF8.GetBytes($Paths[$i]) | ForEach-Object { $_.ToString('X2') })
        & reg.exe add "$gk\Recent\$i" /v 'Path' /t REG_BINARY /d $hex /f | Out-Null
    }
}
function Reg-Recent {
    $gk = "$RegKey\Settings\Plugins Configuration\GITCLIENT\Recent"
    $r = @()
    for ($i = 0; $i -lt 20; $i++) {
        $o = & cmd.exe /c "reg query `"$gk\$i`" /v Path 2>nul"
        if ($LASTEXITCODE -ne 0) { break }
        $line = @($o | Where-Object { $_ -match 'REG_BINARY' }) | Select-Object -First 1
        if ($line -match 'REG_BINARY\s+([0-9A-F]+)') { $hex = $matches[1]; $b = for ($k = 0; $k -lt $hex.Length; $k += 2) { [Convert]::ToByte($hex.Substring($k, 2), 16) }; $r += [Text.Encoding]::UTF8.GetString([byte[]]$b) }
    }
    return $r
}
function Reg-OpenTabs {
    $o = & cmd.exe /c "reg query `"$RegKey\Settings\Plugins Configuration\GITCLIENT`" /v OpenTabs 2>nul"
    $line = @($o | Where-Object { $_ -match 'REG_BINARY' }) | Select-Object -First 1
    if ($line -match 'REG_BINARY\s+([0-9A-F]+)') { $hex = $matches[1]; $b = for ($k = 0; $k -lt $hex.Length; $k += 2) { [Convert]::ToByte($hex.Substring($k, 2), 16) }; return [Text.Encoding]::UTF8.GetString([byte[]]$b) }
    return ''
}
# SAFETY: every row acts on the fixture only - the active tab, when there is one, must be a
# fixture repository (the page and the empty window are no repository)
function Guard([IntPtr]$F) {
    $t = [Drv098f]::Txt($F)
    if ($t -like 'New Tab *' -or $t -like 'Git Client') { return }
    foreach ($n in @('r1', 'r2', 'r3', 'plain', 'plain2', 'plain3', 'c1')) { if ($t -like ($n + ' *')) { return } }
    throw ("SAFETY: the active tab is not a fixture repository ('" + $t + "') - the probe stops")
}
function Strip-Close([IntPtr]$F, [int]$Strip) {
    $s = Kid $F (Cid 'IDW_TABS')
    [void][Drv098f]::PostMessageW($F, 0x0111, [IntPtr](($Strip -band 0xFFFF) -bor (2 -shl 16)), $s) # GCN_TAB_CLOSE
    Start-Sleep -Milliseconds 500; Pump $F
}
function Strip-Select([IntPtr]$F, [int]$Strip) {
    $s = Kid $F (Cid 'IDW_TABS')
    [void][Drv098f]::PostMessageW($F, 0x0111, [IntPtr](($Strip -band 0xFFFF) -bor (1 -shl 16)), $s) # GCN_TAB_SELECT
    Start-Sleep -Milliseconds 500; Pump $F
}
# the open popup menu's items (a menu shown by TrackPopupMenu), then the menu closed
function Popup-Items([int]$Id, [IntPtr]$F) {
    $p = @()
    [void](Wait-Until { $script:pp = @([Tc452]::Popups([uint32]$Id)); $script:pp.Count -gt 0 } 4)
    $p = @($script:pp)
    if (-not $p.Count) { return @() }
    $m = [Tc452]::PopupMenu($p[0])
    $its = if ($m -ne [IntPtr]::Zero) { @([Tc452]::Items($m)) } else { @('<no menu handle>') }
    [void][Drv098f]::PostMessageW($F, 0x001F, [IntPtr]::Zero, [IntPtr]::Zero) # WM_CANCELMODE ends the menu
    [void](Wait-Until { @([Tc452]::Popups([uint32]$Id)).Count -eq 0 } 3)
    return $its
}

$DoF1 = {
# F1: nothing happens (no window, no message strip)
# (a window an earlier row left open - the old build's folder picker - runs a modal loop that
# never translates the window's accelerators: closed first, so the row tests F1 itself)
$stray = @(Get-Tops $id | Where-Object { $_ -ne $frame -and $_ -ne (Get-Main $id) -and [Drv098f]::IsWindowVisible($_) })
foreach ($w in $stray) { Out ('F1: closing a window left open: ' + (Tail (WinDesc $w) 120)); Post-Cmd $w 2; Start-Sleep -Milliseconds 400; if ([Drv098f]::IsWindow($w)) { [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 400 } }
$known = Get-Tops $id
$sk0 = P $frame 'StripKind'
# (posted to the window itself: its message loop translates the accelerators - the old F1 showed
# "The help file is not installed." in a box)
[void][Drv098f]::PostMessageW($frame, 0x0100, [IntPtr]0x70, [IntPtr]1)
[void][Drv098f]::PostMessageW($frame, 0x0101, [IntPtr]0x70, [IntPtr]0xC0000001)
Start-Sleep -Milliseconds 1500; Pump $frame
$nw = @(New-Wins $id $known | ForEach-Object { WinDesc $_ })
Row 'F1' 'F1 in the Git window does nothing' (V ($nw.Count -eq 0 -and (P $frame 'StripKind') -eq $sk0 -and $sk0 -eq 0)) ("new windows [{0}]; strip {1} -> {2}" -f ($nw -join ' || '), $sk0, (P $frame 'StripKind'))
Close-New $id $known
}

# ---- run ---------------------------------------------------------------------------------------
$fails = 0
$regFile = Join-Path $env:TEMP ('tc452_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    $env:GIT_CONFIG_NOSYSTEM = '1'
    Make-Fixture
    Out ("Fixture: {0}; theme {1}; exe {2}" -f $FxRoot, $Theme, $Exe)
    Set-Config
    Set-Recent @($R3, $R2, $R1)
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d ([int]($Theme -eq 'dark')) /f | Out-Null
    $StartDir = $FxRoot
    $id = Start-Tc $R1
    Start-Sleep -Milliseconds 1000
    $ke = Git-Key $id
    $frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $id; $script:frame -ne [IntPtr]::Zero } 15)
    if ($frame -eq [IntPtr]::Zero) { throw "no Git window (key '$ke')" }
    [void](Wait-Until { (P $frame 'Tabs') -ge 1 } 15)
    [void][Tc449]::ShowWindow($frame, 9); [Tc449]::Size($frame, 1100, 760)
    Idle $frame
    Row 'OPEN' 'Ctrl+Shift+G in r1' (V ([Drv098f]::Txt($frame) -like 'r1 *' -and (P $frame 'Tabs') -eq 1 -and (P $frame 'Page') -eq 0)) (State $frame)
    Guard $frame
    if (-not $F1Only) {

    # PLUS: "+" (the strip's button sends New Tab) - the page, no folder picker
    $known = Get-Tops $id
    $s = Kid $frame (Cid 'IDW_TABS')
    [void][Drv098f]::PostMessageW($frame, 0x0111, [IntPtr](3 -shl 16), $s) # GCN_TAB_NEW from the strip
    Start-Sleep -Milliseconds 1500; Pump $frame
    $newWins = @(New-Wins $id $known)
    $wt = WelcomeText $frame
    $shot = Snap $frame 'page_plus'
    Row 'PLUS' '"+": the New Tab page, no picker' (V ($newWins.Count -eq 0 -and (P $frame 'Page') -eq 2 -and (P $frame 'PagePos') -eq 1 -and (P $frame 'StripActive') -eq 1 -and [Drv098f]::Txt($frame) -like 'New Tab *' -and $wt -eq $PageHeading)) ("{0}; new windows {1}; panel '{2}'; {3}" -f (State $frame), $newWins.Count, (Esc $wt), $shot)
    Close-New $id $known

    # PLUS-AGAIN: Ctrl+T while the page exists (another tab active) - the same page, no second one
    Strip-Select $frame 0
    $mid = State $frame
    Cmd $frame 'CM_NEWTAB'
    Row 'PLUS-AGAIN' 'Ctrl+T with the page open: that page again' (V ($mid -like "title 'r1 *page 1 at 1*" -and (P $frame 'Page') -eq 2 -and (P $frame 'PagePos') -eq 1 -and (P $frame 'Tabs') -eq 1)) ("after selecting r1: {0}; after Ctrl+T: {1}" -f $mid, (State $frame))

    # PAGE-RECENT: a recent item of the page - the repository takes the page's place
    $ix = Recent-Index $frame $R2 @($R1, $R3, $R2)
    Cmd $frame 'CM_W_RECENT0' $ix
    [void](Wait-Until { (P $frame 'Page') -eq 0 } 8); Idle $frame
    Row 'PAGE-RECENT' 'r2 chosen on the page replaces it' (V ($ix -ge 0 -and [Drv098f]::Txt($frame) -like 'r2 *' -and (P $frame 'Tabs') -eq 2 -and (P $frame 'Page') -eq 0 -and (P $frame 'StripActive') -eq 1)) ("recent index {0}; {1}" -f $ix, (State $frame))
    Guard $frame

    # MENU-ROUTE: with the page active, File > Recent r3 - a new tab, the page stays where it was
    Cmd $frame 'CM_NEWTAB'
    $ix3 = Recent-Index $frame $R3 @($R2, $R1, $R3)
    Cmd $frame 'CM_RECENT0' $ix3
    [void](Wait-Until { (P $frame 'Tabs') -eq 3 } 8); Idle $frame
    Row 'MENU-ROUTE' 'a menu route adds a tab and leaves the page' (V ([Drv098f]::Txt($frame) -like 'r3 *' -and (P $frame 'Tabs') -eq 3 -and (P $frame 'Page') -eq 1 -and (P $frame 'PagePos') -eq 2 -and (P $frame 'StripActive') -eq 3)) ("menu index {0}; {1}" -f $ix3, (State $frame))
    Guard $frame

    # CTRL-TAB: Ctrl+Shift+Tab from r3 lands on the page (strip [r1, r2, page, r3])
    Cmd $frame 'CM_PREVTAB'
    $onPage = State $frame
    Cmd $frame 'CM_NEXTTAB'
    Row 'CTRL-TAB' 'Ctrl+Tab cycles over the page' (V ($onPage -like "title 'New Tab *page 2 at 2; strip active 2*" -and [Drv098f]::Txt($frame) -like 'r3 *')) ("back: {0}; forward: {1}" -f $onPage, (State $frame))

    # PAGE-OPEN-ALREADY: r1 (open) chosen on the page - its tab, the page closes
    Cmd $frame 'CM_PREVTAB'
    $ix1 = Recent-Index $frame $R1 @($R3, $R2, $R1)
    Cmd $frame 'CM_W_RECENT0' $ix1
    [void](Wait-Until { (P $frame 'Page') -eq 0 } 8); Idle $frame
    Row 'PAGE-OPEN-ALREADY' 'an open repository chosen on the page: its tab, the page closed' (V ([Drv098f]::Txt($frame) -like 'r1 *' -and (P $frame 'Tabs') -eq 3 -and (P $frame 'Page') -eq 0)) ("index {0}; {1}" -f $ix1, (State $frame))

    # ESC: the page closes, the tab active before it comes back
    Cmd $frame 'CM_NEWTAB'
    [void][Drv098f]::PostMessageW((Welcome $frame), 0x0100, [IntPtr]0x1B, [IntPtr]1)
    [void][Drv098f]::PostMessageW((Welcome $frame), 0x0101, [IntPtr]0x1B, [IntPtr]0xC0000001)
    Start-Sleep -Milliseconds 600; Pump $frame
    Row 'ESC' 'Esc on the page closes it' (V ((P $frame 'Page') -eq 0 -and [Drv098f]::Txt($frame) -like 'r1 *' -and (P $frame 'Tabs') -eq 3)) (State $frame)

    # CTRL-W: Close Tab on the page closes the page, not a repository tab
    Cmd $frame 'CM_NEWTAB'
    Cmd $frame 'CM_CLOSETAB'
    Row 'CTRL-W' 'Ctrl+W on the page closes the page' (V ((P $frame 'Page') -eq 0 -and (P $frame 'Tabs') -eq 3 -and [Drv098f]::Txt($frame) -like 'r1 *')) (State $frame)

    # STRIP-CLOSE: the strip's close (x / middle click) on the page while r2 is active
    Cmd $frame 'CM_NEWTAB'
    Strip-Select $frame 1
    $before = State $frame
    Strip-Close $frame 3
    Row 'STRIP-CLOSE' 'the strip closes the page behind the active tab' (V ($before -like "title 'r2 *page 1 at 3*" -and (P $frame 'Page') -eq 0 -and (P $frame 'Tabs') -eq 3 -and [Drv098f]::Txt($frame) -like 'r2 *')) ("before: {0}; after: {1}" -f $before, (State $frame))

    # PAGE-MENU: the page's tab menu offers only Close Tab
    Cmd $frame 'CM_NEWTAB'
    $s = Kid $frame (Cid 'IDW_TABS')
    [void][Drv098f]::PostMessageW($frame, 0x0111, [IntPtr]((3 -band 0xFFFF) -bor (4 -shl 16)), $s) # GCN_TAB_CONTEXT on strip 3 (the page)
    $its = @(Popup-Items $id $frame)
    $closeOnly = $its.Count -eq 1 -and ($its[0] -split '\|')[1] -eq [string](Cid 'CM_CLOSETAB')
    Row 'PAGE-MENU' 'the tab menu of the page: Close Tab only' (V $closeOnly) ("items [{0}]; {1}" -f ($its -join ' ; '), (State $frame))
    Cmd $frame 'CM_CLOSETAB'

    # NOTREPO-GITKEY: Ctrl+Shift+G in a folder outside a repository - the page for it, no box
    [void](Do-ChangeDir $id $Plain)
    $known = Get-Tops $id
    $ke = Git-Key $id
    [void](Wait-Until { (P $frame 'Page') -eq 2 -or @(New-Wins $id $known).Count -gt 0 } 8)
    Start-Sleep -Milliseconds 800; Pump $frame
    $newWins = @(New-Wins $id $known | ForEach-Object { WinDesc $_ })
    $wt = WelcomeText $frame
    $shot = Snap $frame 'page_notrepo'
    Row 'NOTREPO-GITKEY' 'Ctrl+Shift+G outside a repository: the page names the folder' (V ($newWins.Count -eq 0 -and (P $frame 'Page') -eq 2 -and (P $frame 'PagePos') -eq 3 -and $wt -eq ("{0}`n{1} is not inside a Git repository." -f $PageHeading, $Plain))) ("key '{0}'; {1}; new windows [{2}]; panel '{3}'; {4}" -f $ke, (State $frame), ($newWins -join ' || '), (Esc $wt), $shot)
    # NOTREPO-FOCUS: on a page for a folder Create has the focus (Enter = the old box's default) and
    # the actions say they start from the folder; the focused item is the panel's first text line
    $il = WelcomeItemLine $frame
    Row 'NOTREPO-FOCUS' 'the page for a folder: Create focused, the actions name the folder' (V ((P $frame 'WelcomeFocus') -eq 2 -and $il -eq 'Create a repository..., Start tracking the files of this folder with Git')) ("focus {0}; item line '{1}'" -f (P $frame 'WelcomeFocus'), (Esc $il))
    # KEYS-HOME-END: End / Home move the focus to the last / first item; the item line follows
    $wk = Welcome $frame
    [void][Drv098f]::Send($wk, 0x0100, 0x23, 1, 3000) # VK_END
    $fEnd = P $frame 'WelcomeFocus'; $lEnd = WelcomeItemLine $frame
    [void][Drv098f]::Send($wk, 0x0100, 0x24, 1, 3000) # VK_HOME
    $fHome = P $frame 'WelcomeFocus'; $lHome = WelcomeItemLine $frame
    Row 'KEYS-HOME-END' 'End / Home on the panel; the item line (screen reader) follows' (V ($fEnd -eq (P $frame 'WelcomeItems') - 1 -and $fHome -eq 0 -and $lHome -like 'Open a repository..., *' -and $lEnd -like '*, open in a tab')) ("end {0} '{1}'; home {2} '{3}'" -f $fEnd, (Esc $lEnd), $fHome, (Esc $lHome))
    Close-New $id $known

    # NOTREPO-EXISTING: another such folder while the page exists behind r1 - the same page gets it
    Strip-Select $frame 0
    [void](Do-ChangeDir $id $Plain2)
    $known = Get-Tops $id
    [void](Git-Key $id)
    [void](Wait-Until { (P $frame 'Page') -eq 2 -or @(New-Wins $id $known).Count -gt 0 } 8)
    Start-Sleep -Milliseconds 600; Pump $frame
    $wt = WelcomeText $frame
    Row 'NOTREPO-EXISTING' 'the page that exists takes the new folder' (V ((P $frame 'Page') -eq 2 -and (P $frame 'PagePos') -eq 3 -and (P $frame 'Tabs') -eq 3 -and $wt -like ('*' + $Plain2 + ' is not inside*'))) ("{0}; panel '{1}'" -f (State $frame), (Esc $wt))
    Close-New $id $known

    # PAGE-INIT-PREFILL / PAGE-CLONE-PARENT: the dialogs start in the page's folder
    $known = Get-Tops $id
    Cmd $frame 'CM_B_WELCOME_INIT'
    $w = Wait-NewWin $id $known 6
    $fields = @(if ($w -ne [IntPtr]::Zero) { @([Drv098f]::Kids($w) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' } | ForEach-Object { [Drv098f]::GetText($_, 3000) }) } else { @() })
    $shot = if ($w -ne [IntPtr]::Zero) { Snap $w 'dlg_init_from_page' } else { '' }
    if ($w -ne [IntPtr]::Zero) { Post-Cmd $w 2; [void](Wait-Until { -not [Drv098f]::IsWindow($w) } 4) }
    Row 'PAGE-INIT-PREFILL' 'Create on the page: the folder field holds the page''s folder' (V ($fields -contains $Plain2)) ("fields [{0}]; {1}" -f ($fields -join ' | '), $shot)
    $known = Get-Tops $id
    Cmd $frame 'CM_B_WELCOME_CLONE'
    $w = Wait-NewWin $id $known 6
    $parent = if ($w -ne [IntPtr]::Zero) { $c = Kid $w 1001; if ($c -ne [IntPtr]::Zero) { [Drv098f]::GetText($c, 3000) } else { '<no field 1001>' } } else { '<no dialog>' }
    if ($w -ne [IntPtr]::Zero) { Post-Cmd $w 2; [void](Wait-Until { -not [Drv098f]::IsWindow($w) } 4) }
    Row 'PAGE-CLONE-PARENT' 'Clone on the page: the parent folder is the page''s folder' (V ($parent -eq $Plain2)) ("parent '{0}'" -f $parent)

    # PAGE-OPEN-START: Open on the page - the picker (a shell dialog) starts in the page's folder
    $known = Get-Tops $id
    Cmd $frame 'CM_B_WELCOME_OPEN'
    $w = Wait-NewWin $id $known 8
    Start-Sleep -Milliseconds 800
    $desc = if ($w -ne [IntPtr]::Zero) { WinDesc $w } else { '<no picker>' }
    $kidsText = if ($w -ne [IntPtr]::Zero) { (@([Drv098f]::Kids($w) | ForEach-Object { [Drv098f]::Txt($_) }) -join ' | ') } else { '' }
    if ($w -ne [IntPtr]::Zero) { Post-Cmd $w 2; Start-Sleep -Milliseconds 500; if ([Drv098f]::IsWindow($w)) { [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }; [void](Wait-Until { -not [Drv098f]::IsWindow($w) } 4) }
    $leaf = Split-Path $Plain2 -Leaf
    $startOk = $kidsText -like ('*' + $leaf + '*')
    Row 'PAGE-OPEN-START' 'Open on the page: the picker starts in the page''s folder' $(if ($w -eq [IntPtr]::Zero) { 'FAIL' } elseif ($startOk) { 'PASS' } else { 'NOT DRIVEN' }) ("{0}; texts '{1}'; cancelled -> {2}" -f (Tail $desc 200), (Tail $kidsText 300), (State $frame))

    # PAGE-INIT: Create on the page - the new repository takes the page's place
    $known = Get-Tops $id
    Cmd $frame 'CM_B_WELCOME_INIT'
    $w = Wait-NewWin $id $known 6
    # SAFETY: confirmed only with the fixture's folder in the field (never "git init" elsewhere)
    $f2 = @(if ($w -ne [IntPtr]::Zero) { @([Drv098f]::Kids($w) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' } | ForEach-Object { [Drv098f]::GetText($_, 3000) }) } else { @() })
    if ($w -ne [IntPtr]::Zero) { if ($f2.Count -eq 1 -and $f2[0] -eq $Plain2) { Post-Cmd $w 1 } else { Post-Cmd $w 2; Out ("PAGE-INIT: not confirmed, fields [" + ($f2 -join ' | ') + "]") } }
    [void](Wait-Until { (P $frame 'Page') -eq 0 } 10); Idle $frame
    Row 'PAGE-INIT' 'Create on the page: the repository replaces the page' (V ((Test-Path -LiteralPath "$Plain2\.git") -and [Drv098f]::Txt($frame) -like 'plain2 *' -and (P $frame 'Tabs') -eq 4 -and (P $frame 'Page') -eq 0 -and (P $frame 'StripActive') -eq 3)) (State $frame)
    Guard $frame

    # EMPTY-WINDOW: every tab closed - 459: no window without a tab, the New Tab page is its only tab
    for ($k = 0; $k -lt 6 -and (P $frame 'Tabs') -gt 0; $k++) { Guard $frame; Cmd $frame 'CM_CLOSETAB'; Idle $frame 5 }
    $wt = WelcomeText $frame
    $shot = Snap $frame 'empty_window'
    Row 'EMPTY-WINDOW' 'all tabs closed: the New Tab page as the only tab (459)' (V ((P $frame 'Tabs') -eq 0 -and (P $frame 'Page') -eq 2 -and [Drv098f]::Txt($frame) -like 'New Tab *' -and $wt -eq $PageHeading)) ("{0}; panel '{1}'; {2}" -f (State $frame), (Esc $wt), $shot)

    # EMPTY-STRIP: a failed clone in the empty window - the strip's close button works there
    $known = Get-Tops $id
    Cmd $frame 'CM_B_WELCOME_CLONE'
    $w = Wait-NewWin $id $known 6
    if ($w -ne [IntPtr]::Zero) {
        [void][Drv098f]::SetText((Kid $w 1000), ($FxRoot + '\missing.git'), 5000); [void][Drv098f]::SetText((Kid $w 1001), $Clones, 5000); [void][Drv098f]::SetText((Kid $w 1002), 'bad', 5000)
        Post-Cmd $w 1
    }
    [void](Wait-Until { (P $frame 'StripKind') -eq 4 } 10)
    $sk1 = P $frame 'StripKind'
    $shot = Snap $frame 'empty_clone_failed'
    # 461: a failed run keeps its progress window; closing it acknowledges the result (and the 459
    # rule then lets Esc close the lone page) - close only the other new windows here
    $pwKeep = [IntPtr](P $frame 'ProgressHwnd')
    foreach ($nw in (New-Wins $id $known)) { if ($nw -ne $pwKeep) { Post-Cmd $nw 2; Start-Sleep -Milliseconds 300; if ([Drv098f]::IsWindow($nw)) { [void][Drv098f]::PostMessageW($nw, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) } } }
    Start-Sleep -Milliseconds 400
    # ESC-RESULT (459 review 1): Esc on the page that is the only tab keeps the window while the failed
    # clone's result is shown (451 S11) - the keystroke as the page's panel receives it
    [void][Drv098f]::PostMessageW((Welcome $frame), 0x0100, [IntPtr]0x1B, [IntPtr]1)
    [void][Drv098f]::PostMessageW((Welcome $frame), 0x0101, [IntPtr]0x1B, [IntPtr]0xC0000001)
    Start-Sleep -Milliseconds 2000
    $aliveEsc = [Drv098f]::IsWindow($frame)
    Row 'ESC-RESULT' 'Esc on the lone page with a failed clone shown: the window and the result stay (459)' (V ($aliveEsc -and (P $frame 'StripKind') -eq 4 -and (P $frame 'Page') -eq 2)) ("window alive {0}; strip {1}; {2}" -f $aliveEsc, (P $frame 'StripKind'), (State $frame))
    Cmd $frame 'CM_B_CLOSEPANEL'
    Start-Sleep -Milliseconds 400
    $sk2 = P $frame 'StripKind'
    Row 'EMPTY-STRIP' 'the empty window: a failed clone''s strip closes' (V ($sk1 -eq 4 -and $sk2 -eq 0 -and (P $frame 'Tabs') -eq 0)) ("strip {0} -> {1}; {2}; {3}" -f $sk1, $sk2, (State $frame), $shot)

    # EMPTY-NOTREPO: Ctrl+Shift+G outside a repository in the empty window - the page (first item)
    [void](Do-ChangeDir $id $Plain3)
    $known = Get-Tops $id
    [void](Git-Key $id)
    [void](Wait-Until { (P $frame 'Page') -eq 2 -or @(New-Wins $id $known).Count -gt 0 } 8)
    Start-Sleep -Milliseconds 600; Pump $frame
    $wt = WelcomeText $frame
    $shot = Snap $frame 'page_alone'
    Row 'EMPTY-NOTREPO' 'the empty window: the page for the folder' (V ((P $frame 'Page') -eq 2 -and (P $frame 'PagePos') -eq 0 -and $wt -eq ("{0}`n{1} is not inside a Git repository." -f $PageHeading, $Plain3))) ("{0}; panel '{1}'; {2}" -f (State $frame), (Esc $wt), $shot)
    Close-New $id $known

    # RECENT-REMOVE: Delete on a recent item (no tab open) - gone from the panel and the menu
    $wl = Welcome $frame
    $rc0 = P $frame 'RecentCount'
    $menu0 = @(Recent-Menu $frame)
    [void][Drv098f]::Send($wl, 0x0007, 0, 0, 3000) # WM_SETFOCUS (paint the focus)
    [void][Drv098f]::Send($wl, 0x0100, 0x24, 1, 3000) # Home: the first item (a page for a folder focuses Create)
    foreach ($k in 1..3) { [void][Drv098f]::Send($wl, 0x0100, 0x28, 1, 3000) } # Down x3: the first recent item
    [void][Drv098f]::Send($wl, 0x0100, 0x2E, 1, 3000)  # Delete
    Start-Sleep -Milliseconds 400; Pump $frame
    $rc1 = P $frame 'RecentCount'
    $menu1 = @(Recent-Menu $frame)
    # (the first recent entry: from the menu; dark menus are owner-drawn - then the order the rows
    # made: the last repository opened was plain2 by PAGE-INIT, else r3 by MENU-ROUTE)
    $removed = if ($menu0.Count) { $menu0[0] } elseif (Test-Path -LiteralPath "$Plain2\.git") { $Plain2 } else { $R3 }
    $menuOk = ($menu0.Count -eq 0) -or ($menu1.Count -eq $menu0.Count - 1 -and $menu1 -notcontains $menu0[0])
    $shot = Snap $frame 'page_after_remove'
    Row 'RECENT-REMOVE' 'Delete on a recent item removes it (panel + menu)' (V ($rc0 -ge 2 -and $rc1 -eq $rc0 - 1 -and $menuOk)) ("recent {0} -> {1}; removed '{2}'; menu [{3}] -> [{4}]; {5}" -f $rc0, $rc1, $removed, ($menu0 -join ' | '), ($menu1 -join ' | '), $shot)
    $script:RemovedPath = ($removed -replace '^&\d\s+', '').Trim()
    # the repositories the next rows open: never the removed one (it would come back)
    $Keep = @(@($R3, $R1, $R2) | Where-Object { $_ -ne $script:RemovedPath })
    $KeepA = $Keep[0]; $KeepB = $Keep[1]; $LeafA = Split-Path $KeepA -Leaf

    # RECENT-CONTEXT: the keyboard context menu of the focused recent item: Remove from List, enabled
    [void][Drv098f]::PostMessageW($wl, 0x007B, $wl, [IntPtr](-1)) # WM_CONTEXTMENU from the keyboard
    $its = @(Popup-Items $id $frame)
    $okCtx = $its.Count -eq 1 -and ($its[0] -split '\|')[1] -eq [string](Cid 'CM_W_REMOVERECENT') -and ([int](($its[0] -split '\|')[2]) -band 3) -eq 0
    Row 'RECENT-CONTEXT' 'the context menu: Remove from List (enabled)' (V $okCtx) ("items [{0}]; recent {1}" -f ($its -join ' ; '), (P $frame 'RecentCount'))
    # RECENT-CONTEXT-X64: the keyboard form as Windows builds it on x64 - MAKELPARAM(-1, -1) zero-extended
    [void][Drv098f]::PostMessageW($wl, 0x007B, $wl, [IntPtr]0xFFFFFFFFL)
    $its2 = @(Popup-Items $id $frame)
    Row 'RECENT-CONTEXT-X64' 'the keyboard context menu with lParam 0x00000000FFFFFFFF' (V ($its2.Count -eq 1 -and ($its2[0] -split '\|')[1] -eq [string](Cid 'CM_W_REMOVERECENT'))) ("items [{0}]" -f ($its2 -join ' ; '))

    # RECENT-REFUSED: an open repository's entry is not removed (disabled in the menu, Delete beeps)
    [void](Do-ChangeDir $id $KeepA)
    [void](Git-Key $id)
    [void](Wait-Until { (P $frame 'Tabs') -eq 1 } 10); Idle $frame
    Guard $frame
    Cmd $frame 'CM_NEWTAB'
    $wl = Welcome $frame
    $rcA = P $frame 'RecentCount'
    [void][Drv098f]::Send($wl, 0x0100, 0x24, 1, 3000) # Home: the first item (a page for a folder focuses Create)
    foreach ($k in 1..3) { [void][Drv098f]::Send($wl, 0x0100, 0x28, 1, 3000) } # the first recent item = r3 (just opened)
    [void][Drv098f]::PostMessageW($wl, 0x007B, $wl, [IntPtr](-1))
    $its = @(Popup-Items $id $frame)
    $disabled = $its.Count -eq 1 -and ([int](($its[0] -split '\|')[2]) -band 3) -ne 0
    [void][Drv098f]::Send($wl, 0x0100, 0x2E, 1, 3000)
    Start-Sleep -Milliseconds 300
    $rcB = P $frame 'RecentCount'
    $first = @(Recent-Menu $frame) | Select-Object -First 1
    $ilOpen = WelcomeItemLine $frame
    Row 'RECENT-REFUSED' 'an open repository: Remove disabled, Delete refused, marked open in a tab' (V ($disabled -and $rcB -eq $rcA -and ($null -eq $first -or $first -like ('*' + $KeepA)) -and $ilOpen -like '*, open in a tab')) ("menu [{0}]; recent {1} -> {2}; first '{3}'; item line '{4}'" -f ($its -join ' ; '), $rcA, $rcB, $first, (Esc $ilOpen))

    # HELP-MENU: the Help menu holds only what exists
    $bar = [Tc452]::GetMenu($frame)
    $n = [Tc452]::GetMenuItemCount($bar)
    $help = [Tc452]::GetSubMenu($bar, $n - 1)
    [Tc452]::Init($frame, $help, $n - 1)
    $hi = @([Tc452]::Items($help))
    $ids = @($hi | ForEach-Object { [int](($_ -split '\|')[1]) })
    $okHelp = ($ids -join ',') -eq (@((Cid 'CM_GITDOCS'), (Cid 'CM_LFSDOCS'), 0, (Cid 'CM_ABOUT')) -join ',')
    $texts = ($hi | ForEach-Object { ($_ -split '\|', 4)[3] }) -join ' ; '
    Row 'HELP-MENU' 'Help: Git Documentation, Git LFS Documentation, About' (V ($okHelp -and $texts -notmatch 'Git Client &?Help|F1')) ("items [{0}]" -f ($hi -join ' ; '))

    & $DoF1

    # MENU-STATE: on the page, repository commands are disabled, the window's commands enabled
    $file = [Tc452]::GetSubMenu($bar, 0); [Tc452]::Init($frame, $file, 0)
    $fi = @([Tc452]::Items($file))
    $state = @{}
    foreach ($l in $fi) { $p2 = $l -split '\|'; $state[[int]$p2[1]] = [int]$p2[2] }
    $menuDump = New-Object Collections.Generic.List[string]
    for ($i = 0; $i -lt $n; $i++) { $sm = [Tc452]::GetSubMenu($bar, $i); [Tc452]::Init($frame, $sm, $i); foreach ($l in [Tc452]::Items($sm)) { $menuDump.Add(("{0}|{1}" -f [Tc452]::Str($bar, $i), $l)) } }
    [IO.File]::WriteAllLines((Join-Path $ShotDir 'menu_on_page.txt'), [string[]]$menuDump)
    $en = { param($c) $state.ContainsKey($c) -and ($state[$c] -band 3) -eq 0 }
    $repoCmds = @($menuDump | Where-Object { $p3 = $_ -split '\|'; [int]$p3[2] -in @((Cid 'CM_FETCH'), (Cid 'CM_PULL'), (Cid 'CM_PUSH'), (Cid 'CM_COMMIT'), (Cid 'CM_REFRESH')) })
    $repoOff = @($repoCmds | Where-Object { ([int](($_ -split '\|')[3]) -band 3) -eq 0 }).Count -eq 0 -and $repoCmds.Count -ge 3
    # a submenu whose items are all disabled is disabled too (Repository > Git LFS on the page)
    $lfsSub = @($menuDump | Where-Object { $p4 = $_ -split '\|'; [int]$p4[2] -eq -1 -and $p4[4] -eq 'Git &LFS' })
    $lfsOff = $lfsSub.Count -eq 1 -and ([int](($lfsSub[0] -split '\|')[3]) -band 3) -ne 0
    # ... but File > Recent Repositories is filled only when it opens: never grayed by the walk (review 452)
    $recSub = @($menuDump | Where-Object { $p5 = $_ -split '\|'; [int]$p5[2] -eq -1 -and $p5[4] -eq '&Recent Repositories' })
    $recOn = $recSub.Count -eq 1 -and ([int](($recSub[0] -split '\|')[3]) -band 3) -eq 0
    Row 'MENU-STATE' 'on the page: Open, Clone, Create, Close Tab on, New Tab off (459); repository commands off' (V ((-not (& $en (Cid 'CM_NEWTAB'))) -and (& $en (Cid 'CM_OPENREPO')) -and (& $en (Cid 'CM_CLONE')) -and (& $en (Cid 'CM_INIT')) -and (& $en (Cid 'CM_CLOSETAB')) -and $repoOff -and $lfsOff -and $recOn)) ("file [{0}]; repository items [{1}]; LFS submenu [{2}]; Recent submenu [{3}]; dump menu_on_page.txt ({4} lines)" -f ($fi -join ' ; '), ($repoCmds -join ' ; '), ($lfsSub -join ' ; '), ($recSub -join ' ; '), $menuDump.Count)

    # RECENT-EMPTY-MENU: every tab closed and every recent entry removed - File > Recent Repositories
    # stays enabled and shows "(empty)" (review 452 round 2: the menu walk grayed it from its stale
    # items, and a grayed submenu never opens again to refill itself)
    $g = 0
    # (459: the lone page is never closed here - that would close the window)
    while ((P $frame 'Tabs') -gt 0 -and $g -lt 8) { Cmd $frame 'CM_CLOSETAB'; $g++ }
    $wl = Welcome $frame
    [void][Drv098f]::Send($wl, 0x0007, 0, 0, 3000) # WM_SETFOCUS
    $g = 0
    while ((P $frame 'RecentCount') -gt 0 -and $g -lt 12) {
        [void][Drv098f]::Send($wl, 0x0100, 0x24, 1, 3000) # Home
        foreach ($k in 1..3) { [void][Drv098f]::Send($wl, 0x0100, 0x28, 1, 3000) } # Down x3: the first recent item
        [void][Drv098f]::Send($wl, 0x0100, 0x2E, 1, 3000) # Delete
        Start-Sleep -Milliseconds 300; Pump $frame; $g++
    }
    $bar = [Tc452]::GetMenu($frame)
    $file = [Tc452]::GetSubMenu($bar, 0); [Tc452]::Init($frame, $file, 0)
    $fe = @([Tc452]::Items($file))
    $recE = @($fe | Where-Object { $q = $_ -split '\|', 4; $q[1] -eq '-1' -and $q[3] -eq '&Recent Repositories' })
    $recEOn = $recE.Count -eq 1 -and ([int](($recE[0] -split '\|')[2]) -band 3) -eq 0
    $recInner = @()
    if ($recE.Count -eq 1) { $pos = [int](($recE[0] -split '\|')[0]); $rs = [Tc452]::GetSubMenu($file, $pos); [Tc452]::Init($frame, $rs, $pos); $recInner = @([Tc452]::Items($rs)) }
    $innerOk = $recInner.Count -eq 1 -and ($recInner[0] -split '\|')[1] -eq '0'
    Row 'RECENT-EMPTY-MENU' 'no recent entry: File > Recent Repositories enabled, "(empty)" inside' (V ((P $frame 'Tabs') -eq 0 -and (P $frame 'RecentCount') -eq 0 -and $recEOn -and $innerOk)) ("tabs {0}; recent {1}; submenu [{2}]; inside [{3}]" -f (P $frame 'Tabs'), (P $frame 'RecentCount'), ($recE -join ' ; '), ($recInner -join ' ; '))
    # back to the tab the next rows expect
    [void](Do-ChangeDir $id $KeepA)
    [void](Git-Key $id)
    [void](Wait-Until { (P $frame 'Tabs') -eq 1 } 10); Idle $frame

    # RESTART: the Git window closed with the page open and reopened - its tabs, never the page
    [void](Do-ChangeDir $id $KeepB)
    [void](Git-Key $id)
    [void](Wait-Until { (P $frame 'Tabs') -eq 2 } 10); Idle $frame
    Cmd $frame 'CM_NEWTAB'
    $tabsBefore = P $frame 'Tabs'
    $pageBefore = P $frame 'Page'
    [void][Drv098f]::PostMessageW($frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not [Drv098f]::IsWindow($frame) } 10)
    $openTabs = Reg-OpenTabs
    [void](Do-ChangeDir $id $KeepA)
    [void](Git-Key $id)
    $frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $id; $script:frame -ne [IntPtr]::Zero } 15)
    [void](Wait-Until { (P $frame 'Tabs') -ge 1 } 15); Idle $frame
    Start-Sleep -Milliseconds 800
    Row 'RESTART' 'reopened: the repository tabs, no page' (V ($pageBefore -eq 2 -and $tabsBefore -eq 2 -and (P $frame 'Page') -eq 0 -and (P $frame 'Tabs') -eq $tabsBefore -and [Drv098f]::Txt($frame) -like ($LeafA + ' *'))) ("before: page {0}, tabs {1}; saved open tabs '{2}'; {3}" -f $pageBefore, $tabsBefore, (Esc $openTabs), (State $frame))
    Guard $frame

    Row 'MOUSE-PAINT' 'hover, the x of the page tab, the menu key, a real right click' 'NOT DRIVEN' 'no input desktop: the rows post the messages the mouse and keys send - a person check'
    Row 'HELP-MODE' 'Shift+F1 on Plugins > Git Client in the main window (HelpForMenuItem -> the core''s help)' 'NOT DRIVEN' 'help mode of the main menu needs the real keyboard - a person check'
    Row 'NARRATOR' 'the page and the folder line read by a screen reader' 'NOT DRIVEN' 'needs a screen reader - a person check'
    Row 'DPI-HC' '150 % and High Contrast of the page' 'NOT DRIVEN' 'the hidden desktop runs at 100 % - a person check'

    } # (-not $F1Only)
    if ($F1Only) { & $DoF1 }
    # exit: no leak box, exit code 0; the configuration saved without the removed entry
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
    $saved = @(Reg-Recent)
    $gone = $script:RemovedPath -and ($saved -notcontains $script:RemovedPath)
    Row 'RECENT-SAVED' 'the removed entry is not in the saved configuration' $(if (-not $script:RemovedPath -or $script:RemovedPath -like '<*') { 'NOT DRIVEN' } else { V $gone }) ("removed '{0}'; saved [{1}]; open tabs saved at the Git window's close '{2}'" -f $script:RemovedPath, ($saved -join ' | '), (Esc $openTabs))
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    $env:GIT_CONFIG_GLOBAL = $oldGlobal
    $env:GIT_CONFIG_NOSYSTEM = $null
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Mine $p } }
    # (a fixture on a drive root is not left behind)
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
