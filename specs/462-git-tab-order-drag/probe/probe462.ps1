<#
.SYNOPSIS
    Feature 462 probe: the Git Client's tabs of the last session come back complete and in their
    order, the saved active tab active; the New Tab page is always the strip's last item; repository
    tabs move by drag and drop and by Ctrl+Shift+PgUp / PgDn (CM_MOVETABLEFT / CM_MOVETABRIGHT).

.DESCRIPTION
    Fixture outside every repository (C:\tc462_probe or %TEMP%): repositories alpha, bravo,
    charlie, delta, a plain folder 'empty' and a plain folder 'echo' (not a repository). The saved
    tabs are planted in the registry before each program start (OpenTabs, OpenTabsActive), never
    taken from the user's configuration; the whole product key is backed up and restored.

    The Git path option points at the 455 slow-git wrapper (built here into the fixture's bin):
    the control file makes the lookup of one repository the slowest, so the lookups end in another
    order than they were started.

    Observed: TcGit.Tabs, TcGit.Page (0 none, 1 open, 2 active), TcGit.PagePos (the page's strip
    index), TcGit.StripActive; the strip's order read by cycling Ctrl+Tab (CM_NEXTTAB) and the
    window title (works on the build before 462 too); the drag is driven by mouse messages sent to
    the strip (IDW_TABS) at the item rectangles of the seam message GC_TABS_ITEMRECT (WM_USER + 1,
    new in 462). Run 2 and 3 set TC462_GIT_NOPATH=1: the Debug seam makes Ctrl+Shift+G open the
    window without a folder (as Plugins > Git Client > Open Repository... does).

    Rows: PAGE-LAST-RESTORE, ORDER-SLOW, PLUS-LAST, NEWTAB-ROUTE, DRAG, DRAG-PAST-PAGE, DRAG-CLICK,
    DRAG-PAGE, DRAG-ESC, DRAG-BACK, PRESS-ESC, KEYS, KEYS-EDGE, REOPEN-WINDOW, STORED, RESTART, ACTIVE-RESTORED,
    ACTIVE-FALLBACK, STATUS-HEADER (-HeaderRun / -OnlyHeader: run 4, File Status in Czech at four
    widths, the painted end of each list header's label classified from a PrintWindow shot),
    LEAKS-*, EXIT-*, BUGREPORTS, MOUSE-REAL (NOT DRIVEN). -Diag captures the debug output of the
    drag rows. The probe is per-monitor DPI aware (a DPI-unaware sender gets the x of its mouse
    messages scaled by the system). MUST run through tools\run_on_hidden_desktop.ps1. Exit code =
    number of FAIL rows. Pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$ShotDir,
    [string]$Repo,
    [switch]$HeaderRun,
    [switch]$OnlyHeader,
    [switch]$Diag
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

if (-not ('Tc462' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Tc462
{
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("user32.dll")] static extern bool SetProcessDpiAwarenessContext(IntPtr ctx);
    [DllImport("user32.dll")] static extern IntPtr SetThreadDpiAwarenessContext(IntPtr ctx);
    // the mouse messages carry the strip's own pixels: a DPI-unaware sender gets them scaled by the
    // system (x 1.25 at 120 DPI - a click meant for one tab landed on the next)
    public static void PerMonitorAware() { SetProcessDpiAwarenessContext(new IntPtr(-4)); SetThreadDpiAwarenessContext(new IntPtr(-4)); }
    public static long Send(IntPtr h, uint msg, long w, long l)
    {
        IntPtr r;
        if (SendMessageTimeoutW(h, msg, new IntPtr(w), new IntPtr(l), 0, 10000, out r) == IntPtr.Zero) return -999;
        return r.ToInt64();
    }
}
'@
}
[Tc462]::PerMonitorAware()

# ---- fixture ------------------------------------------------------------------------------------
function Outside-Repo([string]$Dir) { $ErrorActionPreference = 'Continue'; & git.exe -C $Dir rev-parse --git-dir *> $null; return ($LASTEXITCODE -ne 0) }
$FxBase = $null
foreach ($c in @(($env:SystemDrive + '\'), $TempRoot, ((Split-Path $Repo -Qualifier) + '\'))) { if ((Test-Path -LiteralPath $c) -and (Outside-Repo $c)) { $FxBase = $c.TrimEnd('\'); break } }
if (-not $FxBase) { Write-Output 'REFUSED: no folder outside a Git repository for the fixture'; exit 98 }
$FxRoot = $FxBase + '\tc462_probe'
$Names = @('alpha', 'bravo', 'charlie', 'delta')
function Fx-Dir([string]$n) { return ($FxRoot + '\' + $n) }
$Empty = Fx-Dir 'empty'; $Echo = Fx-Dir 'echo'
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
# the slow-git wrapper of 455 (its source is defined in probe455_lib.ps1 - taken from there)
function Build-SlowGit {
    $lib = Get-Content -Raw -LiteralPath (Join-Path $Repo 'specs\455-git-client-audit\probe\probe455_lib.ps1')
    if ($lib -notmatch "(?s)\`$SlowGitSrc = @'\r?\n(.*?)\r?\n'@") { throw 'the slow-git source was not found in probe455_lib.ps1' }
    $src = $matches[1]
    $g = Join-Path $BinDir 'git.exe'
    Add-Type -TypeDefinition $src -OutputAssembly $g -OutputType ConsoleApplication
    return $g
}
function Make-Fixture {
    if (Test-Path -LiteralPath $FxRoot) { cmd.exe /c "rmdir /s /q `"$FxRoot`"" | Out-Null }
    foreach ($d in @($FxRoot, $BinDir, $Empty, $Echo)) { [void][IO.Directory]::CreateDirectory($d) }
    [IO.File]::WriteAllText($GlobalCfg, "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n[core]`n`tautocrlf = false`n", $Enc)
    [IO.File]::WriteAllText("$Echo\plain.txt", "not a repository`n", $Enc)
    foreach ($n in $Names) {
        $d = Fx-Dir $n
        G $FxRoot @('init', '-q', $d)
        [IO.File]::WriteAllText("$d\readme.txt", "$n`n", $Enc)
        G $d @('add', '-A')
        G $d @('commit', '-q', '-m', "Initial $n")
    }
    [IO.File]::WriteAllText($CtlFile, '', $Enc)
    return (Build-SlowGit)
}
function Set-Ctl([string[]]$Lines) { [IO.File]::WriteAllText($CtlFile, (($Lines -join "`n") + "`n"), $Enc) }
function Wait-Until([scriptblock]$Cond, [double]$Seconds = 10) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (& $Cond) { return $true }; Start-Sleep -Milliseconds 100 }
    return [bool](& $Cond)
}
$GcKey = "$RegKey\Settings\Plugins Configuration\GITCLIENT"
# the saved tabs of "the last session", planted before a program start
function Plant-Tabs([string[]]$Dirs, [int]$Active) {
    & reg.exe add $GcKey /f | Out-Null
    $text = ($Dirs | ForEach-Object { $_ + "`n" }) -join ''
    $hex = -join ($Enc.GetBytes($text) | ForEach-Object { $_.ToString('X2') })
    & reg.exe add $GcKey /v OpenTabs /t REG_BINARY /d $hex /f | Out-Null
    if ($Active -ge 0) { & reg.exe add $GcKey /v OpenTabsActive /t REG_DWORD /d $Active /f | Out-Null }
    else { & cmd.exe /c "reg delete `"$GcKey`" /v OpenTabsActive /f >nul 2>&1" }
}
function Set-GcOptions([string]$GitExe) {
    $k = "$GcKey\Options"
    & reg.exe add $k /f | Out-Null
    foreach ($n in @{ RestoreTabs = 1; BackgroundFetch = 0; ConfirmHarmless = 0 }.GetEnumerator()) { & reg.exe add $k /v $n.Key /t REG_DWORD /d $n.Value /f | Out-Null }
    $hex = -join ($Enc.GetBytes($GitExe) | ForEach-Object { $_.ToString('X2') })
    & reg.exe add $k /v GitPath /t REG_BINARY /d $hex /f | Out-Null
    & cmd.exe /c "reg delete `"$GcKey\Recent`" /f >nul 2>&1"
}
function Stored-Tabs {
    $p = Get-ItemProperty -LiteralPath 'HKCU:\Software\Tandem Commander\Settings\Plugins Configuration\GITCLIENT' -ErrorAction SilentlyContinue
    $tabs = if ($p -and $p.OpenTabs) { [Text.Encoding]::UTF8.GetString([byte[]]$p.OpenTabs) } else { '' }
    $names = @($tabs -split "`n" | Where-Object { $_ } | ForEach-Object { Split-Path $_ -Leaf })
    $act = if ($p -and $null -ne $p.OpenTabsActive) { [int]$p.OpenTabsActive } else { -1 }
    return @{ Names = ($names -join ','); Active = $act }
}

# ---- the window ----------------------------------------------------------------------------------
function P([IntPtr]$F, [string]$Name) { return [int][Tc449]::Prop($F, 'TcGit.' + $Name) }
function Busy([IntPtr]$F) { return (P $F 'Busy') -ne 0 }
function Idle([IntPtr]$F, [int]$Seconds = 20) { Start-Sleep -Milliseconds 300; [void](Wait-Until { -not (Busy $F) } $Seconds); Start-Sleep -Milliseconds 300 }
function HasCmd([string]$Name) { return $CmdIds.ContainsKey($Name) }
function Cmd([IntPtr]$F, [string]$Name) { Post-Cmd $F (Cid $Name); Start-Sleep -Milliseconds 400; if ([Drv098f]::IsWindow($F)) { Pump $F } }
function Git-Key([int]$Id) { return (Open-GitFromPanel $Id (Get-LeftList $Id)) }
function Title([IntPtr]$F) { $t = [Drv098f]::Txt($F); return ($t -split ' ')[0] }
# SAFETY: every row acts on the fixture only
function Guard([IntPtr]$F) {
    if (-not [Drv098f]::IsWindow($F)) { return }
    $t = Title $F
    if ($t -eq 'New' -or $t -eq 'Git' -or $Names -contains $t) { return }
    throw ("SAFETY: the active tab is not a fixture repository ('" + [Drv098f]::Txt($F) + "') - the probe stops")
}
function Open-At([int]$Id, [string]$Dir) {
    if ($Dir) { [void](Do-ChangeDir $Id $Dir) }
    [void](Git-Key $Id)
    $script:frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $Id; $script:frame -ne [IntPtr]::Zero } 15)
    if ($script:frame -eq [IntPtr]::Zero) { throw "no Git window for '$Dir'" }
    [void][Tc449]::ShowWindow($script:frame, 9); [Tc449]::Size($script:frame, 1200, 800)
    return $script:frame
}
function Closed([IntPtr]$F) { return (Wait-Until { -not [Drv098f]::IsWindow($F) } 10) }
function Close-Git([IntPtr]$F) { [void][Drv098f]::PostMessageW($F, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); return (Closed $F) }
function StripCount([IntPtr]$F) { return (P $F 'Tabs') + $(if ((P $F 'Page') -ne 0) { 1 } else { 0 }) }
# the strip's order by cycling Ctrl+Tab; the active item is restored afterwards
function Strip-Order([IntPtr]$F) {
    $n = StripCount $F
    $orig = P $F 'StripActive'
    $map = @{}
    for ($i = 0; $i -lt $n; $i++) {
        Cmd $F 'CM_NEXTTAB'; Idle $F 10
        Guard $F
        $map[(P $F 'StripActive')] = Title $F
    }
    for ($i = 0; $i -lt $n -and (P $F 'StripActive') -ne $orig; $i++) { Cmd $F 'CM_NEXTTAB'; Idle $F 10 }
    $names = @(); for ($i = 0; $i -lt $n; $i++) { $names += $(if ($map.ContainsKey($i)) { $(if ($map[$i] -eq 'New') { 'NewTab' } else { $map[$i] }) } else { '?' }) }
    return ($names -join ',')
}
function Activate-Name([IntPtr]$F, [string]$Name) {
    $n = StripCount $F
    for ($i = 0; $i -le $n; $i++) { if ((Title $F) -eq $Name) { return $true }; Cmd $F 'CM_NEXTTAB'; Idle $F 10 }
    return ((Title $F) -eq $Name)
}
function Tabs-Hwnd([IntPtr]$F) { return (Kid $F (Cid 'IDW_TABS')) }
# GC_TABS_ITEMRECT: MAKELRESULT(left, right) of strip item i, -1 outside
function Item-Rect([IntPtr]$F, [int]$I) {
    $r = [Tc462]::Send((Tabs-Hwnd $F), 0x0401, $I, 0)
    if ($r -lt 0 -or $r -eq 0) { return $null }
    return @{ Left = [int]($r -band 0xFFFF); Right = [int](($r -shr 16) -band 0xFFFF) }
}
function MkL([int]$x, [int]$y) { return [long](($y -shl 16) -bor ($x -band 0xFFFF)) }
# a drag along the strip: press at the middle of item $From, move in steps to $ToX, release
function Drag([IntPtr]$F, [int]$From, [int]$ToX, [switch]$NoRelease) {
    $h = Tabs-Hwnd $F
    $r = Item-Rect $F $From
    if ($null -eq $r) { return $false }
    $y = 12; $x0 = [int](($r.Left + $r.Right) / 2)
    [void][Tc462]::Send($h, 0x0201, 1, (MkL $x0 $y))           # WM_LBUTTONDOWN, MK_LBUTTON
    $steps = 12
    for ($s = 1; $s -le $steps; $s++) {
        $x = [int]($x0 + ($ToX - $x0) * $s / $steps)
        [void][Tc462]::Send($h, 0x0200, 1, (MkL $x $y))        # WM_MOUSEMOVE, MK_LBUTTON
    }
    if (-not $NoRelease) { [void][Tc462]::Send($h, 0x0202, 0, (MkL $ToX $y)) } # WM_LBUTTONUP
    Pump $F; Start-Sleep -Milliseconds 400; Pump $F; Idle $F 10
    return $true
}
# the painted end of a list header's label (the band shot by PrintWindow): a whole label ends with ")"
# (ink up to the text's top), a shortened one with "..." (three dots at the baseline only)
function Label-End([IntPtr]$F, [string]$Idw, [string]$Tag) {
    $band = Kid $F (Cid $Idw)
    if ($band -eq [IntPtr]::Zero) { return 'no band' }
    $file = Join-Path $ShotDir ("band_{0}_{1}.png" -f $Idw, $Tag)
    $e = [Tc449]::Shot($band, $file)
    if ($e) { return "shot failed: $e" }
    Add-Type -AssemblyName System.Drawing
    $bmp = [Drawing.Bitmap]::FromFile($file)
    try {
        $lum = { param($c) 0.299 * $c.R + 0.587 * $c.G + 0.114 * $c.B }
        $bg = & $lum ($bmp.GetPixel(2, [int]($bmp.Height / 2)))
        $cols = @()
        for ($x = 0; $x -lt $bmp.Width; $x++) {
            $top = -1; $bot = -1
            for ($y = 2; $y -lt $bmp.Height - 2; $y++) {
                if ([Math]::Abs((& $lum ($bmp.GetPixel($x, $y))) - $bg) -gt 90) { if ($top -lt 0) { $top = $y }; $bot = $y }
            }
            $cols += , @($x, $top, $bot)
        }
        $ink = @($cols | Where-Object { $_[1] -ge 0 })
        if ($ink.Count -eq 0) { return 'no ink' }
        # groups of ink columns split by 20 empty columns; the label is the longer of the first two
        # (the History button stands before it when the sidebar is hidden)
        $groups = @(); $g = @(); $last = $ink[0][0]
        foreach ($c in $ink) { if ($c[0] - $last -gt 20) { $groups += , $g; $g = @() }; $g += , $c; $last = $c[0] }
        $groups += , $g
        $label = $groups[0]
        if ($groups.Count -gt 1 -and $groups[1].Count -gt $label.Count) { $label = $groups[1] }
        $top = ($label | ForEach-Object { $_[1] } | Measure-Object -Minimum).Minimum
        $bot = ($label | ForEach-Object { $_[2] } | Measure-Object -Maximum).Maximum
        $endTop = ($label[-3..-1] | ForEach-Object { $_[1] } | Measure-Object -Minimum).Minimum
        $rel = ($endTop - $top) / [Math]::Max(1, ($bot - $top))
        $kind = if ($rel -lt 0.5) { 'whole' } else { 'shortened' }
        return ("{0} (ink {1}..{2}, end top at {3:N2} of the height)" -f $kind, $label[0][0], $label[-1][0], $rel)
    }
    finally { $bmp.Dispose() }
}
function Mid([IntPtr]$F, [int]$I) { $r = Item-Rect $F $I; if ($null -eq $r) { return -1 }; return [int](($r.Left + $r.Right) / 2) }
function Exit-Program([int]$Id, [IntPtr]$F) {
    if ([Drv098f]::IsWindow($F)) { [void](Close-Git $F) }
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
    return $gone
}

# ---- run ---------------------------------------------------------------------------------------
$fails = 0
$regFile = Join-Path $env:TEMP ('tc462_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    $env:GIT_CONFIG_NOSYSTEM = '1'
    $slowGit = Make-Fixture
    $env:TC455_REAL_GIT = $RealGit
    $env:TC455_CTL = $CtlFile
    $env:TC455_SLOW_LOG = $SlowLog
    $env:TC462_GIT_NOPATH = $null
    Out ("Fixture: {0}; exe {1}; git wrapper {2}" -f $FxRoot, $Exe, $slowGit)
    Set-Config
    Set-GcOptions $slowGit
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    $StartDir = $FxRoot

    if (-not $OnlyHeader) {
    # ===== run 1: the window opened for a folder outside a repository ============================
    Plant-Tabs @((Fx-Dir 'alpha'), (Fx-Dir 'bravo'), (Fx-Dir 'charlie')) -1
    $id = Start-Tc $Empty
    if ($Diag) { $dbgErr1 = [Tc449Dbg]::Start($id) }
    Start-Sleep -Milliseconds 800

    # PAGE-LAST-RESTORE: three saved tabs come back; the page for the folder stays active and last
    $frame = Open-At $id $Empty
    $ok3 = Wait-Until { (P $frame 'Tabs') -eq 3 } 20; Idle $frame
    $page = P $frame 'Page'; $pos = P $frame 'PagePos'
    $shot = Snap $frame 'page_last_restore'
    Row 'PAGE-LAST-RESTORE' 'the window for a folder outside a repository: 3 restored tabs, the New Tab page active and LAST' (V ($ok3 -and $page -eq 2 -and $pos -eq 3)) ("tabs {0}; page {1} (2 = active); page strip index {2} (want 3); {3}" -f (P $frame 'Tabs'), $page, $pos, $shot)
    $order = Strip-Order $frame
    Out ("  strip order after the restore: " + $order)

    # ORDER-SLOW: the window opened again with alpha's lookup the slowest - the saved order still
    [void](Close-Git $frame)
    Set-Ctl @('slow 2500 tc462_probe.alpha.*rev-parse')
    $frame = Open-At $id $Empty
    $ok3 = Wait-Until { (P $frame 'Tabs') -eq 3 } 25; Idle $frame
    Set-Ctl @()
    $order = Strip-Order $frame
    $slowSeen = @((Get-Content -LiteralPath $SlowLog -ErrorAction SilentlyContinue) | Where-Object { $_ -match '^\S+ sleep ' }).Count
    Row 'ORDER-SLOW' 'the lookups end in another order (alpha slowed by 2.5 s): the tabs come back in the saved order, the page last' (V ($ok3 -and $order -eq 'alpha,bravo,charlie,NewTab')) ("order {0} (want alpha,bravo,charlie,NewTab); slowed calls {1}" -f $order, $slowSeen)

    # PLUS-LAST: the page closed, "+" (CM_NEWTAB) shows a new one - last
    [void](Activate-Name $frame 'New')
    Cmd $frame 'CM_CLOSETAB'; Idle $frame 5
    $noPage = (P $frame 'Page') -eq 0
    Cmd $frame 'CM_NEWTAB'; Idle $frame 5
    Row 'PLUS-LAST' '"+" with three repository tabs: the page appears as the last tab' (V ($noPage -and (P $frame 'Page') -eq 2 -and (P $frame 'PagePos') -eq (P $frame 'Tabs'))) ("closed first {0}; page {1}; page index {2}; tabs {3}" -f $noPage, (P $frame 'Page'), (P $frame 'PagePos'), (P $frame 'Tabs'))

    # NEWTAB-ROUTE: the page open but not active, delta opened by Ctrl+Shift+G: inserted before the page
    [void](Activate-Name $frame 'alpha')
    [void](Do-ChangeDir $id (Fx-Dir 'delta')); [void](Git-Key $id)
    $ok4 = Wait-Until { (P $frame 'Tabs') -eq 4 } 20; Idle $frame
    Guard $frame
    $order = Strip-Order $frame
    Row 'NEWTAB-ROUTE' 'a repository opened by a key route while the page sits in the strip: its tab before the page' (V ($ok4 -and (P $frame 'PagePos') -eq 4 -and $order -eq 'alpha,bravo,charlie,delta,NewTab')) ("page index {0} (want 4); order {1}" -f (P $frame 'PagePos'), $order)

    # DRAG: alpha (strip 0) dragged over the middle of charlie (strip 2) -> bravo, charlie, alpha, delta
    [void](Activate-Name $frame 'delta')
    $haveSeam = $null -ne (Item-Rect $frame 0)
    $d1 = $false
    if ($haveSeam) { $d1 = Drag $frame 0 ((Mid $frame 2) + 6) }
    $act = Title $frame
    $order = Strip-Order $frame
    $shot = Snap $frame 'drag'
    Row 'DRAG' 'alpha dragged past the middle of charlie and released: bravo, charlie, alpha, delta, page; alpha active' (V ($d1 -and $order -eq 'bravo,charlie,alpha,delta,NewTab' -and $act -eq 'alpha')) ("item-rect seam {0}; order {1}; active after the drop {2}; {3}" -f $haveSeam, $order, $act, $shot)

    # DRAG-PAST-PAGE: bravo (strip 0) dragged far right, past the page and "+": the last repository tab
    $d2 = $false
    if ($haveSeam) { $r4 = Item-Rect $frame 4; if ($r4) { $d2 = Drag $frame 0 ($r4.Right + 60) } }
    $order = Strip-Order $frame
    Row 'DRAG-PAST-PAGE' 'bravo dragged past the page and "+": it lands as the last repository tab, the page stays last' (V ($d2 -and $order -eq 'charlie,alpha,delta,bravo,NewTab')) ("order {0} (want charlie,alpha,delta,bravo,NewTab)" -f $order)

    # DRAG-CLICK: a press on delta with a 2 px movement is a click (delta active), no move
    $d3 = $false
    if ($Diag) { Out ("  diag before the click: strip text '{0}'; rects {1}" -f [Drv098f]::Txt((Tabs-Hwnd $frame)), ((0..4 | ForEach-Object { $r = Item-Rect $frame $_; if ($r) { '{0}..{1}' -f $r.Left, $r.Right } else { '-' } }) -join ' ')) }
    if ($haveSeam) { $d3 = Drag $frame 2 ((Mid $frame 2) + 2) }
    if ($Diag) { Out ("  diag after the click: strip text '{0}'; rects {1}" -f [Drv098f]::Txt((Tabs-Hwnd $frame)), ((0..4 | ForEach-Object { $r = Item-Rect $frame $_; if ($r) { '{0}..{1}' -f $r.Left, $r.Right } else { '-' } }) -join ' ')) }
    $act = Title $frame
    $order = Strip-Order $frame
    Row 'DRAG-CLICK' 'a press moved less than the drag distance: an ordinary click (the tab active), nothing moves' (V ($d3 -and $act -eq 'delta' -and $order -eq 'charlie,alpha,delta,bravo,NewTab')) ("active {0}; order {1}" -f $act, $order)
    if ($Diag) { [IO.File]::WriteAllLines((Join-Path $ShotDir 'debug_output_run1_drag.txt'), [string[]]@([Tc449Dbg]::Stop())) }

    # DRAG-PAGE: the page pressed and dragged to the left end: nothing moves
    $d4 = $false
    if ($haveSeam) { $d4 = Drag $frame 4 3 }
    $order = Strip-Order $frame
    Row 'DRAG-PAGE' 'the New Tab page cannot be dragged' (V ($d4 -and $order -eq 'charlie,alpha,delta,bravo,NewTab')) ("order {0}" -f $order)

    # DRAG-ESC: charlie dragged right past alpha's middle, Esc (CM_ESCAPE) before the release: no move
    $d5 = $false; $midShown = ''
    if ($haveSeam) {
        $d5 = Drag $frame 0 ((Mid $frame 1) + 6) -NoRelease
        Cmd $frame 'CM_ESCAPE'
        [void][Tc462]::Send((Tabs-Hwnd $frame), 0x0202, 0, (MkL ((Mid $frame 1) + 6) 12)); Pump $frame; Idle $frame 5
    }
    $order = Strip-Order $frame
    Row 'DRAG-ESC' 'Esc during a drag: the tabs return to their order, the release does nothing' (V ($d5 -and $order -eq 'charlie,alpha,delta,bravo,NewTab')) ("order {0}" -f $order)

    # DRAG-BACK (review 462 #4): bravo (strip 3, delta active) pressed, moved 24 px - a drag - and
    # back to its middle, released: dropped where it was, so the press was a click: bravo active
    $act = ''; $order = ''
    if ($haveSeam) {
        $h = Tabs-Hwnd $frame; $x0 = Mid $frame 3
        [void][Tc462]::Send($h, 0x0201, 1, (MkL $x0 12))
        foreach ($dx in @(6, 12, 18, 24, 18, 12, 6, 0)) { [void][Tc462]::Send($h, 0x0200, 1, (MkL ($x0 + $dx) 12)) }
        [void][Tc462]::Send($h, 0x0202, 0, (MkL $x0 12))
        Pump $frame; Start-Sleep -Milliseconds 400; Pump $frame; Idle $frame 5
        $act = Title $frame
        $order = Strip-Order $frame
    }
    Row 'DRAG-BACK' 'a drag released at its own place is a click: the tab active, nothing moves' (V ($act -eq 'bravo' -and $order -eq 'charlie,alpha,delta,bravo,NewTab')) ("active {0}; order {1}" -f $act, $order)

    # PRESS-ESC (review 462 #8): the New Tab page active, alpha pressed (no movement), Esc, released:
    # Esc only ends the press (the page stays, it is not closed), the release is no click
    $pg0 = -1; $pg1 = -1; $order = ''
    if ($haveSeam) {
        Cmd $frame 'CM_NEWTAB'; Idle $frame 5
        $pg0 = P $frame 'Page'
        $h = Tabs-Hwnd $frame; $x0 = Mid $frame 1
        [void][Tc462]::Send($h, 0x0201, 1, (MkL $x0 12))
        Cmd $frame 'CM_ESCAPE'
        [void][Tc462]::Send($h, 0x0202, 0, (MkL $x0 12))
        Pump $frame; Start-Sleep -Milliseconds 400; Pump $frame; Idle $frame 5
        $pg1 = P $frame 'Page'
        $order = Strip-Order $frame
    }
    Row 'PRESS-ESC' 'Esc while a tab is pressed (no drag yet): the press ends, the active page is not closed, the release is no click' (V ($pg0 -eq 2 -and $pg1 -eq 2 -and $order -eq 'charlie,alpha,delta,bravo,NewTab')) ("page before {0}, after {1} (2 = active); order {2}" -f $pg0, $pg1, $order)

    # KEYS: alpha active, Ctrl+Shift+PgDn (CM_MOVETABRIGHT) -> charlie, delta, alpha, bravo; PgUp back
    $k1 = ''; $k2 = ''
    if ((HasCmd 'CM_MOVETABRIGHT') -and (HasCmd 'CM_MOVETABLEFT')) {
        [void](Activate-Name $frame 'alpha')
        Cmd $frame 'CM_MOVETABRIGHT'; Idle $frame 5
        $k1 = Strip-Order $frame
        Cmd $frame 'CM_MOVETABLEFT'; Idle $frame 5
        $k2 = Strip-Order $frame
    }
    Row 'KEYS' 'Ctrl+Shift+PgDn / PgUp move the active tab one place right / left' (V ($k1 -eq 'charlie,delta,alpha,bravo,NewTab' -and $k2 -eq 'charlie,alpha,delta,bravo,NewTab' -and (Title $frame) -eq 'alpha')) ("after PgDn {0}; after PgUp {1}; active {2}" -f $k1, $k2, (Title $frame))

    # KEYS-EDGE: bravo (the last repository tab) right -> nothing (never past the page); charlie left -> nothing
    $e1 = ''; $e2 = ''
    if ((HasCmd 'CM_MOVETABRIGHT') -and (HasCmd 'CM_MOVETABLEFT')) {
        [void](Activate-Name $frame 'bravo'); Cmd $frame 'CM_MOVETABRIGHT'; Idle $frame 5; $e1 = Strip-Order $frame
        [void](Activate-Name $frame 'charlie'); Cmd $frame 'CM_MOVETABLEFT'; Idle $frame 5; $e2 = Strip-Order $frame
    }
    Row 'KEYS-EDGE' 'the last repository tab does not move past the page; the first does not move left' (V ($e1 -eq 'charlie,alpha,delta,bravo,NewTab' -and $e2 -eq $e1)) ("bravo right {0}; charlie left {1}" -f $e1, $e2)

    # REOPEN-WINDOW: the window closed and opened again for the empty folder: the moved order, page last
    [void](Activate-Name $frame 'delta')
    $closed = Close-Git $frame
    $frame = Open-At $id $Empty
    $ok4 = Wait-Until { (P $frame 'Tabs') -eq 4 } 25; Idle $frame
    $order = Strip-Order $frame
    Row 'REOPEN-WINDOW' 'the Git window closed and opened again: all four tabs in the order the user left, the page last' (V ($closed -and $ok4 -and $order -eq 'charlie,alpha,delta,bravo,NewTab')) ("closed {0}; order {1}" -f $closed, $order)

    # STORED: the program ends with delta active - the saved list and the active index in the registry
    [void](Activate-Name $frame 'delta')
    $gone = End-Run $id $frame 'run1'
    $st = Stored-Tabs
    Row 'STORED' 'after the program''s exit: OpenTabs in the strip''s order, OpenTabsActive = delta' (V ($gone -and $st.Names -eq 'charlie,alpha,delta,bravo' -and $st.Active -eq 2)) ("OpenTabs {0}; OpenTabsActive {1} (want 2)" -f $st.Names, $st.Active)

    # ===== run 2: the program started again, the window opened without a folder (seam) =============
    $env:TC462_GIT_NOPATH = '1'
    Set-Ctl @('slow 2500 tc462_probe.delta.*rev-parse')
    $id = Start-Tc $Empty
    Start-Sleep -Milliseconds 800
    $frame = Open-At $id $null
    # every title the window shows until the four tabs are there: only delta may become active
    $seen = New-Object System.Collections.ArrayList
    [void](Wait-Until { $t = Title $frame; if ($seen -notcontains $t) { [void]$seen.Add($t) }; (P $frame 'Tabs') -eq 4 } 25)
    Idle $frame
    Set-Ctl @()
    $page = P $frame 'Page'; $act = Title $frame
    $order = Strip-Order $frame
    Row 'RESTART' 'the program started again: all four tabs back in the saved order' (V ($order -eq 'charlie,alpha,delta,bravo' -or $order -eq 'charlie,alpha,delta,bravo,NewTab')) ("order {0}" -f $order)
    $repoSeen = @($seen | Where-Object { $Names -contains $_ })
    Row 'ACTIVE-RESTORED' 'opened without a folder: the saved active tab (delta, the slowest) active, no other tab shown active before it, the start page gone' (V ($act -eq 'delta' -and $page -eq 0 -and ($repoSeen -join ',') -eq 'delta')) ("active {0}; page {1}; titles seen {2}" -f $act, $page, ($seen -join ' > '))
    [void](End-Run $id $frame 'run2')

    # ===== run 3: the saved active tab is no longer a repository - the leftmost restored tab ======
    Plant-Tabs @((Fx-Dir 'alpha'), (Fx-Dir 'bravo'), $Echo) 2
    $id = Start-Tc $Empty
    Start-Sleep -Milliseconds 800
    $frame = Open-At $id $null
    [void](Wait-Until { (P $frame 'Tabs') -eq 2 -and (P $frame 'Page') -eq 0 } 20); Idle $frame
    $act = Title $frame; $page = P $frame 'Page'
    $order = Strip-Order $frame
    Row 'ACTIVE-FALLBACK' 'the saved active tab cannot be restored (not a repository): the leftmost restored tab active' (V ($act -eq 'alpha' -and $page -eq 0 -and $order -eq 'alpha,bravo')) ("active {0}; page {1}; order {2}" -f $act, $page, $order)
    [void](End-Run $id $frame 'run3')
    $env:TC462_GIT_NOPATH = $null

    }

    # ===== run 4: File Status in Czech - the headers of the two lists shown whole ================
    if ($HeaderRun -or $OnlyHeader) {
        $a = Fx-Dir 'alpha'
        [IO.File]::WriteAllText("$a\staged.txt", "staged`n", $Enc)
        G $a @('add', 'staged.txt')
        [IO.File]::WriteAllText("$a\readme.txt", "changed`n", $Enc)
        [IO.File]::WriteAllText("$a\new.txt", "untracked`n", $Enc)
        & reg.exe add "$RegKey\Settings\Configuration" /v 'Language' /t REG_SZ /d 'czech.slg' /f | Out-Null
        Plant-Tabs @($a) 0
        $id = Start-Tc $a
        $dbgErr4 = [Tc449Dbg]::Start($id)
        Start-Sleep -Milliseconds 800
        $frame = Open-At $id $a
        [void](Wait-Until { (P $frame 'Tabs') -eq 1 } 20); Idle $frame
        Cmd $frame 'CM_FILESTATUS'; Idle $frame
        $hdr = @()
        foreach ($w in @(1400, 1000, 800, 640)) {
            [Tc449]::Size($frame, $w, 760)
            Pump $frame; Start-Sleep -Milliseconds 500; Pump $frame
            $shot = Snap $frame ("status_cs_{0}" -f $w)
            $st = Label-End $frame 'IDW_STAGEDHDR' $w
            $un = Label-End $frame 'IDW_UNSTAGEDHDR' $w
            $hdr += ("{0}px: staged {1}; unstaged {2}; {3}" -f $w, $st, $un, $shot)
        }
        $dbg4 = @([Tc449Dbg]::Stop())
        [IO.File]::WriteAllLines((Join-Path $ShotDir 'debug_output_run4_view.txt'), [string[]]$dbg4)
        Row 'STATUS-HEADER' 'File Status in Czech (9 pt at 120 DPI): "Pripravene soubory (1)" / "Nepripravene soubory (2)" painted whole at 1400, 1000, 800 and 640 px' (V (@($hdr | Where-Object { $_ -match 'shortened|no band|no ink|failed' }).Count -eq 0)) ($hdr -join ' | ')
        [void](End-Run $id $frame 'run4')
    }

    Row 'MOUSE-REAL' 'a real mouse drag (hover, capture lost to another program), the menu items with their shortcuts, Light / Dark / High Contrast' 'NOT DRIVEN' 'no input desktop for a real pointer - the drag rows send the strip its mouse messages; a person check'
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    $env:GIT_CONFIG_GLOBAL = $oldGlobal
    $env:GIT_CONFIG_NOSYSTEM = $null
    $env:TC462_GIT_NOPATH = $null
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Mine $p } }
    if (Test-Path -LiteralPath $FxRoot) { cmd.exe /c "rmdir /s /q `"$FxRoot`"" | Out-Null }
    [void](Restore-Reg $regFile $existed)
    Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Row 'BUGREPORTS' 'bug reports written during the run' (V ($newReports.Count -eq 0)) ("{0} new: {1}" -f $newReports.Count, ($newReports -join ', '))
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails }
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows
