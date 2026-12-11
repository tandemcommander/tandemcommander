<#
.SYNOPSIS
    Feature 463 probe: a repository tab of the Git Client dragged with the mouse follows the
    pointer live, drawn on top; the neighbours slide with the panel strip's 150 ms ease-out; on
    release / cancel the tabs glide to their places; with the animation effects off they snap.

.DESCRIPTION
    Fixture outside every repository (C:\tc463_probe or %TEMP%): repositories alpha, bravo,
    charlie, delta with titles of different lengths. The saved tabs are planted in the registry
    before the program start (OpenTabs, OpenTabsActive); the window opens without a folder
    (TC462_GIT_NOPATH, the 462 Debug seam), so the four tabs come back; the whole product key is
    backed up and restored.

    The drag is driven by mouse messages sent to the strip (IDW_TABS). Observed: the painted strip
    (PrintWindow of the strip: the horizontal shift of the dragged tab's pixels), the layout rect
    of an item (GC_TABS_ITEMRECT, WM_USER + 1, 462) and the drawn rect (GC_TABS_DRAWNRECT,
    WM_USER + 2, new in 463 - on the build before it is absent and the layout rect is what is
    drawn), sampled over time; the strip's order by cycling Ctrl+Tab.

    Rows: FOLLOW-PIXELS, FOLLOW-SEAM, ON-TOP, CLAMP-LEFT, CLAMP-RIGHT, SLIDE, DROP-GLIDE, DROP-ORDER,
    CANCEL-GLIDE, CANCEL-ORDER, CANCEL-ON-TOP, PRESS-STOPS-GLIDE, ACTIVE-DRAG, ANIM-OFF-SLIDE,
    ANIM-OFF-DROP (run 2 with TC463_GIT_NOANIM=1, the Debug seam for "animation effects off"),
    SAME-TITLE, KEYMOVE-IN-GLIDE, KEYMOVE-IDLE (run 3: two repositories named "repo"; reviews 463),
    LEAKS-*, EXIT-*,
    BUGREPORTS, MOUSE-REAL (NOT DRIVEN). The probe is per-monitor DPI aware. MUST run through
    tools\run_on_hidden_desktop.ps1. Exit code = number of FAIL rows. Pure ASCII.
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

if (-not ('Tc463' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
public static class Tc463
{
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("user32.dll")] static extern bool SetProcessDpiAwarenessContext(IntPtr ctx);
    [DllImport("user32.dll")] static extern IntPtr SetThreadDpiAwarenessContext(IntPtr ctx);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern bool SystemParametersInfoW(uint action, uint p, out int v, uint f);
    public static void PerMonitorAware() { SetProcessDpiAwarenessContext(new IntPtr(-4)); SetThreadDpiAwarenessContext(new IntPtr(-4)); }
    public static long Send(IntPtr h, uint msg, long w, long l)
    {
        IntPtr r;
        if (SendMessageTimeoutW(h, msg, new IntPtr(w), new IntPtr(l), 0, 10000, out r) == IntPtr.Zero) return -999;
        return r.ToInt64();
    }
    public static int ClientAreaAnimation() { int v; if (!SystemParametersInfoW(0x1042, 0, out v, 0)) return -1; return v; }
    // the strip's client area as painted (PrintWindow, full content): rows x columns of 0xRRGGBB
    public static int[,] Grab(IntPtr h, string file)
    {
        RECT r; if (!GetClientRect(h, out r)) return null;
        int w = r.Right, hh = r.Bottom;
        if (w <= 0 || hh <= 0) return null;
        using (var bmp = new Bitmap(w, hh, PixelFormat.Format32bppArgb))
        {
            using (var g = Graphics.FromImage(bmp)) { IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 3); g.ReleaseHdc(dc); }
            if (file != null) bmp.Save(file, ImageFormat.Png);
            var px = new int[hh, w];
            for (int y = 0; y < hh; y++) for (int x = 0; x < w; x++) px[y, x] = bmp.GetPixel(x, y).ToArgb() & 0xFFFFFF;
            return px;
        }
    }
    // the ink of a strip shot: a horizontal luminance step of more than 40 (independent of a flat
    // background colour - the dragged tab has the hover fill)
    public static bool[,] Ink(int[,] px)
    {
        int h = px.GetLength(0), w = px.GetLength(1);
        var m = new bool[h, w];
        for (int y = 0; y < h; y++)
            for (int x = 0; x + 1 < w; x++)
                m[y, x] = Math.Abs(Lum(px[y, x]) - Lum(px[y, x + 1])) > 40;
        return m;
    }
    static int Lum(int c) { return (299 * ((c >> 16) & 255) + 587 * ((c >> 8) & 255) + 114 * (c & 255)) / 1000; }
    // the overlap (per mille, intersection over union) of the ink of columns [l, r) of 'a' with the
    // ink of 'b' shifted by d, over rows y0..y1; -1 = no ink in either
    public static int Overlap(bool[,] a, bool[,] b, int d, int l, int r, int y0, int y1)
    {
        int w = a.GetLength(1), both = 0, any = 0;
        for (int y = y0; y < y1; y++)
            for (int x = l; x < r; x++)
            {
                int x2 = x + d;
                bool pa = a[y, x], pb = (x2 >= 0 && x2 < w) ? b[y, x2] : false;
                if (pa && pb) both++;
                if (pa || pb) any++;
            }
        return any == 0 ? -1 : (int)((long)both * 1000 / any);
    }
    // the shift d in [-max, max] with the best overlap: d * 1000 + the overlap (per mille, 0..999)
    public static int BestShift(bool[,] a, bool[,] b, int l, int r, int y0, int y1, int max)
    {
        int bestD = 0, best = -1;
        for (int d = -max; d <= max; d++)
        {
            int o = Overlap(a, b, d, l, r, y0, y1);
            if (o > best) { best = o; bestD = d; }
        }
        return bestD * 1000 + (best < 0 ? 0 : (best > 999 ? 999 : best));
    }
}
'@
}
[Tc463]::PerMonitorAware()

# ---- fixture ------------------------------------------------------------------------------------
function Outside-Repo([string]$Dir) { $ErrorActionPreference = 'Continue'; & git.exe -C $Dir rev-parse --git-dir *> $null; return ($LASTEXITCODE -ne 0) }
$FxBase = $null
foreach ($c in @(($env:SystemDrive + '\'), $TempRoot, ((Split-Path $Repo -Qualifier) + '\'))) { if ((Test-Path -LiteralPath $c) -and (Outside-Repo $c)) { $FxBase = $c.TrimEnd('\'); break } }
if (-not $FxBase) { Write-Output 'REFUSED: no folder outside a Git repository for the fixture'; exit 98 }
$FxRoot = $FxBase + '\tc463_probe'
# titles of different widths: the tabs are not equally wide
$Names = @('alpha', 'bravo-with-a-longer-name', 'charlie', 'delta-repository')
function Fx-Dir([string]$n) { return ($FxRoot + '\' + $n) }
$Empty = Fx-Dir 'empty'
$GlobalCfg = $FxRoot + '\global.gitconfig'
$RealGit = (Get-Command git.exe).Source
$Enc = New-Object Text.UTF8Encoding($false)
function G([string]$Dir, [string[]]$a) {
    $ErrorActionPreference = 'Continue'
    $out = & $RealGit -C $Dir @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " in $Dir failed: " + ($out -join ' ')) }
}
function Make-Fixture {
    if (Test-Path -LiteralPath $FxRoot) { cmd.exe /c "rmdir /s /q `"$FxRoot`"" | Out-Null }
    foreach ($d in @($FxRoot, $Empty)) { [void][IO.Directory]::CreateDirectory($d) }
    [IO.File]::WriteAllText($GlobalCfg, "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n[core]`n`tautocrlf = false`n", $Enc)
    foreach ($n in $Names) {
        $d = Fx-Dir $n
        G $FxRoot @('init', '-q', $d)
        [IO.File]::WriteAllText("$d\readme.txt", "$n`n", $Enc)
        G $d @('add', '-A')
        G $d @('commit', '-q', '-m', "Initial $n")
    }
    # review 463 SHOULD-2: two repositories with the same title ("repo") in two folders
    foreach ($n in @('one\repo', 'two\repo')) {
        $d = Fx-Dir $n
        G $FxRoot @('init', '-q', $d)
        [IO.File]::WriteAllText("$d\readme.txt", "$n`n", $Enc)
        G $d @('add', '-A')
        G $d @('commit', '-q', '-m', "Initial $n")
    }
}
function Wait-Until([scriptblock]$Cond, [double]$Seconds = 10) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (& $Cond) { return $true }; Start-Sleep -Milliseconds 100 }
    return [bool](& $Cond)
}
$GcKey = "$RegKey\Settings\Plugins Configuration\GITCLIENT"
function Plant-Tabs([string[]]$Dirs, [int]$Active) {
    & reg.exe add $GcKey /f | Out-Null
    $text = ($Dirs | ForEach-Object { $_ + "`n" }) -join ''
    $hex = -join ($Enc.GetBytes($text) | ForEach-Object { $_.ToString('X2') })
    & reg.exe add $GcKey /v OpenTabs /t REG_BINARY /d $hex /f | Out-Null
    & reg.exe add $GcKey /v OpenTabsActive /t REG_DWORD /d $Active /f | Out-Null
}
function Set-GcOptions {
    $k = "$GcKey\Options"
    & reg.exe add $k /f | Out-Null
    foreach ($n in @{ RestoreTabs = 1; BackgroundFetch = 0; ConfirmHarmless = 0 }.GetEnumerator()) { & reg.exe add $k /v $n.Key /t REG_DWORD /d $n.Value /f | Out-Null }
    & cmd.exe /c "reg delete `"$k`" /v GitPath /f >nul 2>&1"
    & cmd.exe /c "reg delete `"$GcKey\Recent`" /f >nul 2>&1"
}

# ---- the window ----------------------------------------------------------------------------------
function P([IntPtr]$F, [string]$Name) { return [int][Tc449]::Prop($F, 'TcGit.' + $Name) }
function Busy([IntPtr]$F) { return (P $F 'Busy') -ne 0 }
function Idle([IntPtr]$F, [int]$Seconds = 20) { Start-Sleep -Milliseconds 300; [void](Wait-Until { -not (Busy $F) } $Seconds); Start-Sleep -Milliseconds 300 }
function Cmd([IntPtr]$F, [string]$Name) { Post-Cmd $F (Cid $Name); Start-Sleep -Milliseconds 400; if ([Drv098f]::IsWindow($F)) { Pump $F } }
function Git-Key([int]$Id) { return (Open-GitFromPanel $Id (Get-LeftList $Id)) }
function Title([IntPtr]$F) { $t = [Drv098f]::Txt($F); return ($t -split ' ')[0] }
function Short([string]$t) { if ($t -eq 'New') { return 'NewTab' }; return ($t -split '-')[0] }
# SAFETY: every row acts on the fixture only
function Guard([IntPtr]$F) {
    if (-not [Drv098f]::IsWindow($F)) { return }
    $t = Title $F
    if ($t -eq 'New' -or $t -eq 'Git' -or $t -eq 'repo' -or $Names -contains $t) { return }
    throw ("SAFETY: the active tab is not a fixture repository ('" + [Drv098f]::Txt($F) + "') - the probe stops")
}
function Open-NoPath([int]$Id) {
    [void](Do-ChangeDir $Id $Empty)
    $ke = Git-Key $Id
    $script:frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $Id; $script:frame -ne [IntPtr]::Zero } 25)
    if ($script:frame -eq [IntPtr]::Zero) { throw ("no Git window (key: {0}; windows: {1})" -f $ke, ((Get-Tops $Id | ForEach-Object { WinDesc $_ }) -join ' || ')) }
    [void][Tc449]::ShowWindow($script:frame, 9); [Tc449]::Size($script:frame, 1200, 800)
    return $script:frame
}
function Closed([IntPtr]$F) { return (Wait-Until { -not [Drv098f]::IsWindow($F) } 10) }
function Close-Git([IntPtr]$F) { [void][Drv098f]::PostMessageW($F, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); return (Closed $F) }
function StripCount([IntPtr]$F) { return (P $F 'Tabs') + $(if ((P $F 'Page') -ne 0) { 1 } else { 0 }) }
function Strip-Order([IntPtr]$F) {
    $n = StripCount $F
    $orig = P $F 'StripActive'
    $map = @{}
    for ($i = 0; $i -lt $n; $i++) {
        Cmd $F 'CM_NEXTTAB'; Idle $F 10
        Guard $F
        $map[(P $F 'StripActive')] = Short (Title $F)
    }
    for ($i = 0; $i -lt $n -and (P $F 'StripActive') -ne $orig; $i++) { Cmd $F 'CM_NEXTTAB'; Idle $F 10 }
    $names = @(); for ($i = 0; $i -lt $n; $i++) { $names += $(if ($map.ContainsKey($i)) { $map[$i] } else { '?' }) }
    return ($names -join ',')
}
function Activate-Name([IntPtr]$F, [string]$Name) {
    $n = StripCount $F
    for ($i = 0; $i -le $n; $i++) { if ((Short (Title $F)) -eq $Name) { return $true }; Cmd $F 'CM_NEXTTAB'; Idle $F 10 }
    return ((Short (Title $F)) -eq $Name)
}
function Tabs-Hwnd([IntPtr]$F) { return (Kid $F (Cid 'IDW_TABS')) }
function Rect-Of([long]$r) { if ($r -lt 0 -or $r -eq 0 -or $r -eq -999) { return $null }; return @{ Left = [int]($r -band 0xFFFF); Right = [int](($r -shr 16) -band 0xFFFF) } }
# GC_TABS_ITEMRECT (462): the layout rect of item i
function Item-Rect([IntPtr]$F, [int]$I) { return (Rect-Of ([Tc463]::Send((Tabs-Hwnd $F), 0x0401, $I, 0))) }
# GC_TABS_DRAWNRECT (463): where item i is drawn now; absent before 463 -> the layout rect is what is drawn
$script:DrawnSeam = $null
function Drawn-Rect([IntPtr]$F, [int]$I) {
    $r = [Tc463]::Send((Tabs-Hwnd $F), 0x0402, $I, 0)
    if ($null -eq $script:DrawnSeam) { $script:DrawnSeam = ($r -ne 0) }
    if (-not $script:DrawnSeam) { return (Item-Rect $F $I) }
    return (Rect-Of $r)
}
function DL([IntPtr]$F, [int]$I) { $r = Drawn-Rect $F $I; if ($null -eq $r) { return -1 }; return $r.Left }
function MkL([int]$x, [int]$y) { return [long](($y -shl 16) -bor ($x -band 0xFFFF)) }
function Mid([IntPtr]$F, [int]$I) { $r = Item-Rect $F $I; if ($null -eq $r) { return -1 }; return [int](($r.Left + $r.Right) / 2) }
$Y = 12
function Press([IntPtr]$F, [int]$X) { [void][Tc463]::Send((Tabs-Hwnd $F), 0x0201, 1, (MkL $X $Y)) }
function MoveTo([IntPtr]$F, [int]$X) { [void][Tc463]::Send((Tabs-Hwnd $F), 0x0200, 1, (MkL $X $Y)) }
function Release([IntPtr]$F, [int]$X) { [void][Tc463]::Send((Tabs-Hwnd $F), 0x0202, 0, (MkL $X $Y)) }
# moves in 4 px steps from $X0 to $X1 (button held)
function Glide-Pointer([IntPtr]$F, [int]$X0, [int]$X1) {
    $step = if ($X1 -ge $X0) { 4 } else { -4 }
    for ($x = $X0; ($step -gt 0 -and $x -lt $X1) -or ($step -lt 0 -and $x -gt $X1); $x += $step) { MoveTo $F $x }
    MoveTo $F $X1
}
# the drawn left of item $I sampled every ~15 ms for $Ms (the first sample at once)
function Samples([IntPtr]$F, [int]$I, [int]$Ms = 400) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); $s = @()
    do { $s += (DL $F $I); Start-Sleep -Milliseconds 15 } while ($sw.ElapsedMilliseconds -lt $Ms)
    $s += (DL $F $I)
    return , $s
}
# a glide from $A to $B: the first sample at or near $A (not yet at $B), at least one strictly
# between, the values monotonic, the last = $B
function Glided([int[]]$S, [int]$A, [int]$B) {
    if ($S.Count -lt 3 -or $A -eq $B) { return $false }
    if ($S[-1] -ne $B) { return $false }
    $lo = [Math]::Min($A, $B); $hi = [Math]::Max($A, $B)
    $between = @($S | Where-Object { $_ -gt $lo -and $_ -lt $hi }).Count
    if ($between -lt 1 -or $S[0] -eq $B) { return $false }
    for ($k = 1; $k -lt $S.Count; $k++) { if (($B -gt $A -and $S[$k] -lt $S[$k - 1]) -or ($B -lt $A -and $S[$k] -gt $S[$k - 1])) { return $false } }
    return $true
}
function Fmt([int[]]$S) { return ($S -join ' ') }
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
function Start-Window([string[]]$Dirs = @($Names | ForEach-Object { Fx-Dir $_ }), [int]$Active = 3) {
    Plant-Tabs $Dirs $Active
    $env:TC462_GIT_NOPATH = '1'
    $id = Start-Tc $Empty
    Start-Sleep -Milliseconds 800
    $f = Open-NoPath $id
    [void](Wait-Until { (P $f 'Tabs') -eq $Dirs.Count } 25); Idle $f
    Guard $f
    return @($id, $f)
}

# ---- run ---------------------------------------------------------------------------------------
$fails = 0
$regFile = Join-Path $env:TEMP ('tc463_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    $env:GIT_CONFIG_NOSYSTEM = '1'
    $env:TC463_GIT_NOANIM = $null
    Make-Fixture
    $anim = [Tc463]::ClientAreaAnimation()
    Out ("Fixture: {0}; exe {1}; SPI_GETCLIENTAREAANIMATION = {2}" -f $FxRoot, $Exe, $anim)
    Set-Config
    Set-GcOptions
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    $StartDir = $FxRoot

    # ===== run 1: animation effects as the system has them ======================================
    $w = Start-Window; $id = $w[0]; $frame = $w[1]
    $order0 = Strip-Order $frame
    Out ("  strip order at the start: {0}; active {1}" -f $order0, (Title $frame))
    Cmd $frame 'CM_NEWTAB'; Idle $frame 5   # the New Tab page: last, active (every repository tab inactive)
    $strip = Tabs-Hwnd $frame
    $r0 = Item-Rect $frame 0; $r1 = Item-Rect $frame 1; $r2 = Item-Rect $frame 2; $r3 = Item-Rect $frame 3; $rp = Item-Rect $frame 4
    Out ("  layout: " + ((0..4 | ForEach-Object { $r = Item-Rect $frame $_; if ($r) { '{0}..{1}' -f $r.Left, $r.Right } else { '-' } }) -join ' '))
    $haveRects = ($null -ne $r0 -and $null -ne $r1 -and $null -ne $r3 -and $null -ne $rp)
    if (-not $haveRects) { throw 'no item rects (GC_TABS_ITEMRECT)' }
    $w0 = $r0.Right - $r0.Left; $w1 = $r1.Right - $r1.Left

    # FOLLOW-PIXELS / FOLLOW-SEAM / ON-TOP: alpha pressed at its middle and moved 40 px right (less
    # than any reorder): the painted alpha is 40 px further right, over the left part of bravo
    $before = [Tc463]::Grab($strip, (Join-Path $ShotDir 'follow_0.png'))
    $x0 = Mid $frame 0
    Press $frame $x0
    Glide-Pointer $frame $x0 ($x0 + 40)
    Start-Sleep -Milliseconds 250
    $during = [Tc463]::Grab($strip, (Join-Path $ShotDir 'follow_40.png'))
    $hh = $before.GetLength(0)
    $inkB = [Tc463]::Ink($before); $inkD = [Tc463]::Ink($during)
    $bs = [Tc463]::BestShift($inkB, $inkD, $r0.Left + 4, $r0.Right - 4, 4, $hh - 4, 80)
    $shift = [Math]::Floor(($bs + 80000) / 1000) - 80; $match = $bs - 1000 * $shift
    $dl = DL $frame 0
    Row 'FOLLOW-PIXELS' 'alpha pressed and moved 40 px right: its painted icon and title moved with the pointer (shift 38..42)' (V ($shift -ge 38 -and $shift -le 42 -and $match -ge 600)) ("best shift {0} px, overlap {1} per mille of the tab's ink" -f $shift, $match)
    Row 'FOLLOW-SEAM' 'the drawn left of the dragged tab = its left + 40' (V ($script:DrawnSeam -and $dl -eq $r0.Left + 40)) ("drawn-rect seam {0}; drawn left {1} (want {2})" -f $script:DrawnSeam, $dl, ($r0.Left + 40))
    # on top: bravo's icon (its left + 6 .. + 28, now under the dragged alpha) is no longer painted
    $oIcon = [Tc463]::Overlap($inkB, $inkD, 0, $r1.Left + 6, $r1.Left + 28, 4, $hh - 4)
    $oIconB = [Tc463]::Overlap($inkB, $inkB, 0, $r1.Left + 6, $r1.Left + 28, 4, $hh - 4)
    Row 'ON-TOP' 'where the dragged alpha overlaps bravo, alpha is painted: bravo''s icon is covered' (V ($oIconB -gt 900 -and $oIcon -ge 0 -and $oIcon -lt 300)) ("bravo's icon ink overlap before/during {0} per mille (itself {1})" -f $oIcon, $oIconB)

    # CLAMP-LEFT: the pointer far left: alpha's drawn left stops at 0
    Glide-Pointer $frame ($x0 + 40) 0; MoveTo $frame -150; Start-Sleep -Milliseconds 300
    $cl = DL $frame 0
    $orderMid = [Drv098f]::Txt($strip)
    Row 'CLAMP-LEFT' 'the pointer dragged past the left end: the dragged tab stops at the strip''s left end' (V ($script:DrawnSeam -and $cl -eq 0)) ("drawn left {0}; strip text '{1}'" -f $cl, $orderMid)

    # CLAMP-RIGHT: the pointer far right, past the page and "+": alpha's drawn right = the right of
    # the last repository slot (the page's left), never over the page
    Glide-Pointer $frame 0 ($rp.Right + 120); Start-Sleep -Milliseconds 400
    $cr = Drawn-Rect $frame 0
    $pageNow = Item-Rect $frame 4
    Row 'CLAMP-RIGHT' 'the pointer past the page and "+": the dragged tab ends at the page''s left, the page stays in place' (V ($script:DrawnSeam -and $null -ne $cr -and $cr.Right -eq $rp.Left -and $pageNow.Left -eq $rp.Left)) ("drawn {0}..{1}; page {2}..{3} (was {4}..{5})" -f $cr.Left, $cr.Right, $pageNow.Left, $pageNow.Right, $rp.Left, $rp.Right)

    # SLIDE: back to the start, then alpha moved right in one step past bravo's place: bravo slides
    # left from its place to alpha's old left over ~150 ms (samples between)
    Glide-Pointer $frame ($rp.Right + 120) $x0; Start-Sleep -Milliseconds 500
    $b0 = DL $frame 1
    MoveTo $frame ($x0 + $w1 + 2)
    $s = Samples $frame 1 400
    Row 'SLIDE' 'alpha moved past bravo''s place: bravo slides to alpha''s old place (eased, samples between the two places)' (V (Glided $s $b0 $r0.Left)) ("bravo from {0} to {1}: {2}" -f $b0, $r0.Left, (Fmt $s))

    # DROP-GLIDE: the pointer 10 px further and released: alpha glides from where it is drawn to its slot
    MoveTo $frame ($x0 + $w1 + 12); Start-Sleep -Milliseconds 250
    $da = DL $frame 0
    Release $frame ($x0 + $w1 + 12)
    $s = Samples $frame 1 400   # after the drop alpha is strip item 1
    Pump $frame; Idle $frame 5
    $slotLeft = (Item-Rect $frame 1).Left
    Row 'DROP-GLIDE' 'released: alpha glides from where it was drawn into its new slot' (V (Glided $s $da $slotLeft)) ("alpha from {0} to {1}: {2}" -f $da, $slotLeft, (Fmt $s))
    $order = Strip-Order $frame
    $act = Short (Title $frame)
    Row 'DROP-ORDER' 'the order changed once: bravo, alpha, charlie, delta, the page; alpha active (462)' (V ($order -eq 'bravo,alpha,charlie,delta,NewTab' -and $act -eq 'alpha')) ("order {0}; active {1}" -f $order, $act)

    # CANCEL-GLIDE: delta (strip 3) dragged left past charlie's place, Esc: both glide back, no move
    Cmd $frame 'CM_NEWTAB'; Idle $frame 5
    $d3 = Item-Rect $frame 3; $c2 = Item-Rect $frame 2
    $x3 = Mid $frame 3
    Press $frame $x3
    Glide-Pointer $frame $x3 ($x3 - ($c2.Right - $c2.Left) - 6); Start-Sleep -Milliseconds 300
    $dd = DL $frame 3
    $cd = DL $frame 2
    Post-Cmd $frame (Cid 'CM_ESCAPE')
    $s = Samples $frame 3 400
    $sc = Samples $frame 2 50
    Release $frame ($x3 - 40); Pump $frame; Idle $frame 5
    Row 'CANCEL-GLIDE' 'Esc during the drag: delta glides back from where it was drawn to its place, charlie is back' (V ((Glided $s $dd $d3.Left) -and $sc[-1] -eq $c2.Left -and $cd -ne $c2.Left)) ("delta from {0} to {1}: {2}; charlie drawn at {3} during the drag, {4} after (place {5})" -f $dd, $d3.Left, (Fmt $s), $cd, $sc[-1], $c2.Left)
    $order = Strip-Order $frame
    Row 'CANCEL-ORDER' 'after Esc and the release: the order is unchanged, the page still active' (V ($order -eq 'bravo,alpha,charlie,delta,NewTab' -and (P $frame 'Page') -eq 2)) ("order {0}; page {1} (2 = active)" -f $order, (P $frame 'Page'))

    # CANCEL-ON-TOP (review 463 SHOULD-1): bravo (strip 0, the page active) dragged 110 px right over
    # alpha (no reorder) and cancelled (WM_CANCELMODE): while it glides back it stays on top and
    # opaque - alpha's icon under it is not painted (before: bravo painted first, alpha over it)
    $ra = Item-Rect $frame 1
    $ref = [Tc463]::Grab($strip, [NullString]::Value); $inkRef = [Tc463]::Ink($ref)
    $hh = $ref.GetLength(0)
    $got = $false; $tries = @()
    for ($t = 0; $t -lt 8 -and -not $got; $t++) {
        $xb = Mid $frame 0
        Press $frame $xb; Glide-Pointer $frame $xb ($xb + 110); Start-Sleep -Milliseconds 200
        [void][Tc463]::Send($strip, 0x001F, 0, 0)   # WM_CANCELMODE: the cancel, synchronous
        $o1 = DL $frame 0
        $img = [Tc463]::Grab($strip, (Join-Path $ShotDir ('cancel_ontop_' + $t + '.png')))
        $o2 = DL $frame 0
        Release $frame ($xb + 110); Pump $frame; Start-Sleep -Milliseconds 400; Pump $frame
        $tries += ('{0}..{1}' -f $o1, $o2)
        # alpha's icon (its left + 6 .. + 28) fully under bravo for the whole capture
        if ($o2 -ge 28) { # (bravo at 0 is exactly alpha's left wide: drawn at 28 or more it covers alpha's icon)
            $got = $true
            $oIcon = [Tc463]::Overlap($inkRef, ([Tc463]::Ink($img)), 0, $ra.Left + 6, $ra.Left + 28, 4, $hh - 4)
        }
    }
    $order = Strip-Order $frame
    Row 'CANCEL-ON-TOP' 'a cancelled drag: the tab gliding back stays on top and opaque (alpha''s icon under bravo not painted)' (V ($got -and $oIcon -ge 0 -and $oIcon -lt 300 -and $order -eq 'bravo,alpha,charlie,delta,NewTab')) ("captured during the glide {0} (bravo drawn {1}); alpha's icon ink overlap {2} per mille; order {3}" -f $got, ($tries -join ' / '), $oIcon, $order)

    # PRESS-STOPS-GLIDE: charlie dragged and released 60 px right of its middle (no reorder); a new
    # press on bravo at once: the glide ends - charlie drawn at its place immediately
    $c2 = Item-Rect $frame 2
    $xc = Mid $frame 2
    Press $frame $xc; Glide-Pointer $frame $xc ($xc + 30); Release $frame ($xc + 30)
    $mid1 = DL $frame 2
    Press $frame (Mid $frame 0)
    $afterPress = DL $frame 2
    Release $frame (Mid $frame 0); Pump $frame; Idle $frame 5
    Row 'PRESS-STOPS-GLIDE' 'a press during a glide ends it at once (as the panel strip)' (V ($mid1 -ne $c2.Left -and $afterPress -eq $c2.Left)) ("charlie drawn {0} right after its release, {1} after the next press (place {2})" -f $mid1, $afterPress, $c2.Left)

    # ACTIVE-DRAG: the active tab (bravo, strip 0, after the click above) dragged right past alpha:
    # it moves too, and stays active
    $act0 = Short (Title $frame)
    $xa = Mid $frame 0; $wa = (Item-Rect $frame 1).Right - (Item-Rect $frame 1).Left
    Press $frame $xa; Glide-Pointer $frame $xa ($xa + $wa + 4); Release $frame ($xa + $wa + 4); Pump $frame; Idle $frame 5
    $order = Strip-Order $frame
    Row 'ACTIVE-DRAG' 'the active tab dragged past its neighbour: moved, still active' (V ($act0 -eq 'bravo' -and $order -eq 'alpha,bravo,charlie,delta,NewTab' -and (Short (Title $frame)) -eq 'bravo')) ("active before {0}; order {1}; active {2}" -f $act0, $order, (Short (Title $frame)))
    [void](End-Run $id $frame 'run1')

    # ===== run 2: animation effects off (the Debug seam) - the tabs are placed at once ============
    $env:TC463_GIT_NOANIM = '1'
    $w = Start-Window; $id = $w[0]; $frame = $w[1]
    $r0 = Item-Rect $frame 0; $r1 = Item-Rect $frame 1
    $x0 = Mid $frame 0; $w1 = $r1.Right - $r1.Left
    Press $frame $x0; Glide-Pointer $frame $x0 ($x0 + 20)
    $b0 = DL $frame 1
    MoveTo $frame ($x0 + $w1 + 2)
    $s = Samples $frame 1 100
    Row 'ANIM-OFF-SLIDE' 'animation effects off: bravo is at alpha''s old place at once' (V ($s[0] -eq $r0.Left -and $b0 -eq $r1.Left)) ("bravo before {0}, then {1}" -f $b0, (Fmt $s))
    $f0 = DL $frame 0
    Release $frame ($x0 + $w1 + 2)
    $s = Samples $frame 1 100
    $slotLeft = (Item-Rect $frame 1).Left
    Row 'ANIM-OFF-DROP' 'animation effects off: the dropped tab is in its slot at once, still following the pointer before' (V ($script:DrawnSeam -and $f0 -eq $r0.Left + $w1 + 2 -and $s[0] -eq $slotLeft)) ("alpha drawn {0} before the release (want {1}: the pointer minus the grab offset); after it {2} (slot {3})" -f $f0, ($r0.Left + $w1 + 2), (Fmt $s), $slotLeft)
    Pump $frame; Idle $frame 5
    [void](End-Run $id $frame 'run2')
    $env:TC463_GIT_NOANIM = $null
    $env:TC462_GIT_NOPATH = $null

    # ===== run 3: two repositories with the same title (review 463 SHOULD-2) ======================
    $w = Start-Window @((Fx-Dir 'one\repo'), (Fx-Dir 'two\repo'), (Fx-Dir 'charlie')) 0
    $id = $w[0]; $frame = $w[1]
    $order0 = Strip-Order $frame
    # the second "repo" dragged 30 px; meanwhile Ctrl+Shift+PgDn moves the active (first) "repo"
    # into its index: the drag must end (another tab is under it now), not go on with that tab
    $x1 = Mid $frame 1
    Press $frame $x1; Glide-Pointer $frame $x1 ($x1 + 30)
    Post-Cmd $frame (Cid 'CM_MOVETABRIGHT'); Start-Sleep -Milliseconds 400; Pump $frame
    $rEnd = Item-Rect $frame 2
    Glide-Pointer $frame ($x1 + 30) ($rEnd.Right + 40); Release $frame ($rEnd.Right + 40)
    Pump $frame; Idle $frame 5
    $order = Strip-Order $frame
    Row 'SAME-TITLE' 'a drag of one of two "repo" tabs while a key moves the other into its place: the drag ends, nothing else moves' (V ($order0 -eq 'repo,repo,charlie' -and $order -eq 'repo,repo,charlie')) ("order before {0}; after {1} (the bug: repo,charlie,repo - the other repo dropped at the end)" -f $order0, $order)
    # KEYMOVE-IN-GLIDE (review 463 #2): a key move right after a drop, while the drop still glides:
    # the moved tabs are placed at once (spec: only the drag animates; a change ends the glides)
    $ra = Item-Rect $frame 0; $rb = Item-Rect $frame 1; $wb = $rb.Right - $rb.Left
    $xa = Mid $frame 0
    Press $frame $xa; Glide-Pointer $frame $xa ($xa + $wb + 12); Release $frame ($xa + $wb + 12)
    Post-Cmd $frame (Cid 'CM_MOVETABRIGHT')
    $s = Samples $frame 1 300
    Pump $frame; Idle $frame 5
    $order = Strip-Order $frame
    $place1 = (Item-Rect $frame 1).Left
    Row 'KEYMOVE-IN-GLIDE' 'a key move during the glide after a drop: the tab moved by the key is placed at once' (V ($s.Count -gt 1 -and $s[1] -eq $place1 -and $order -eq 'repo,charlie,repo')) ("item 1 samples {0}; place {1}; order {2}" -f (Fmt $s), $place1, $order)
    # control: the same kind of move with nothing gliding
    Post-Cmd $frame (Cid 'CM_MOVETABLEFT')
    $s = Samples $frame 1 300
    Pump $frame; Idle $frame 5
    $place1 = (Item-Rect $frame 1).Left
    Row 'KEYMOVE-IDLE' 'control: a key move with nothing gliding is placed at once' (V ($s.Count -gt 1 -and $s[1] -eq $place1)) ("item 1 samples {0}; place {1}; order {2}" -f (Fmt $s), $place1, (Strip-Order $frame))
    [void](End-Run $id $frame 'run3')
    $env:TC462_GIT_NOPATH = $null

    Row 'MOUSE-REAL' 'a real mouse drag: smooth to the eye, Light / Dark / High Contrast, 150 % DPI' 'NOT DRIVEN' 'no input desktop for a real pointer - the rows send the strip its mouse messages; a person check'
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    $env:GIT_CONFIG_GLOBAL = $oldGlobal
    $env:GIT_CONFIG_NOSYSTEM = $null
    $env:TC462_GIT_NOPATH = $null
    $env:TC463_GIT_NOANIM = $null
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
