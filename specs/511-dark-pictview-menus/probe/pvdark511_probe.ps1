# Feature 511 probe (backlog item dark-pictview-chrome-and-unreadable-disabled-menu-items):
# PictView's Dark chrome (the line under its menu bar, the background around the picture) and the
# disabled items of the core's shared popup menus (CMenuPopup: the core's menus, PictView's, every
# plug-in that uses the core's menus), in Dark and in Default (unchanged).
# MUST run through tools\run_on_hidden_desktop.ps1 (it starts the program and drives its windows).
# The registry key is exported first, restored afterwards and verified (fix_probe_lib Backup-Reg /
# Restore-Reg); the fixture lives under %TEMP% only.
#
# Every capture is saved (captures_<Label>\) for the UI review agents. Rows, per theme:
#   PV-LINE     light neutral pixels (every channel >= 110) in the viewer's chrome above the image
#               window (the rebar with the menu bar and the toolbar, outside the two bars' own
#               windows) - Dark: 0
#   PV-BACK     the colour around the picture (the image window's most frequent colour) - Dark: every
#               channel <= 32 and neutral; Default: COLOR_APPWORKSPACE (unchanged)
#   MENU-*      every popup of PictView's menu bar, View > Pages (all items disabled for a one-page
#               image), PictView's context menu and every popup of the main window's menu bar: the
#               text rows of a popup (bands of rows with ink, at least 7 px high) and the highest
#               contrast of a pixel to the band's own background - Dark: every band >= 3.0
#   PV-PAGES    View > Pages: its five disabled rows >= 3.0 and clearly dimmer than the enabled rows of
#               View (highest disabled <= 0.75 x lowest enabled)
#   DEFAULT-SAME (after only) the Default theme's captures equal the before run's
#   PV-CAPTION-* a dialog's title bar colour - Dark: dark (every channel < 80)
#   PV-SEP-*    light pixels in a dialog's etched separator lines - Dark: 0
#   PV-SHEET-*  the settings sheet: light pixels in its frame outside the tab control, the buttons and
#               the page, and the tab strip's colour - Dark: 0 and dark
#   PV-FULL, PV-DLG-*  captures only (full screen, the settings pages, Zoom, Image Information,
#               Histogram, Capture) - INFO rows for the UI review
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$Repo,
      [Parameter(Mandatory = $true)][string]$Label, [string]$Only = '')
$ErrorActionPreference = 'Stop'
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Repo = [IO.Path]::GetFullPath($Repo)
$Exe = [IO.Path]::GetFullPath($Exe)
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\416-fluent-icon-set\probe\capture416_lib.ps1')
$ProbeDir = Join-Path $Repo 'specs\511-dark-pictview-menus\probe'
$CapDir = Join-Path $ProbeDir ("captures_{0}" -f $Label)
$BeforeDir = Join-Path $ProbeDir 'captures_before'
$OutFile = Join-Path $ProbeDir ("result_{0}_rows.txt" -f $Label)
$Root = $TempRoot + '\tc511probe'
$StartDir = $Root + '\start'
$Left = $Root + '\left'
$CfgKey = "$RegKey\Settings\Configuration"
$PopupClass = 'PopupMenuClass'
if ([IO.Directory]::Exists($CapDir)) { Get-ChildItem -LiteralPath $CapDir -Filter '*.png' | Remove-Item -Force }
[void][IO.Directory]::CreateDirectory($CapDir)

if (-not ('Px511' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Text;
public static class Px511
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int left, top, right, bottom; }
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern bool RedrawWindow(IntPtr h, IntPtr r, IntPtr g, uint f);
    [DllImport("user32.dll")] static extern IntPtr GetWindowLongPtrW(IntPtr h, int i);
    public static long Style(IntPtr h) { return GetWindowLongPtrW(h, -16).ToInt64(); }
    public static long ExStyle(IntPtr h) { return GetWindowLongPtrW(h, -20).ToInt64(); }
    public static bool Repaint(IntPtr h) { return RedrawWindow(h, IntPtr.Zero, IntPtr.Zero, 0x0001 | 0x0004 | 0x0400 | 0x0080 | 0x0100); }
    // the whole window (frame included) as the program paints it
    public static Bitmap Whole(IntPtr h)
    {
        RECT r; GetWindowRect(h, out r);
        int w = Math.Max(1, r.right - r.left), hh = Math.Max(1, r.bottom - r.top);
        var bmp = new Bitmap(w, hh, PixelFormat.Format32bppRgb);
        using (var g = Graphics.FromImage(bmp)) { IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 2u); g.ReleaseHdc(dc); }
        return bmp;
    }
    public static int[] Px(Bitmap b)
    {
        var d = b.LockBits(new Rectangle(0, 0, b.Width, b.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb);
        int[] px = new int[b.Width * b.Height];
        for (int y = 0; y < b.Height; y++) Marshal.Copy(IntPtr.Add(d.Scan0, y * d.Stride), px, y * b.Width, b.Width);
        b.UnlockBits(d);
        for (int i = 0; i < px.Length; i++) px[i] &= 0xFFFFFF;
        return px;
    }
    static double Lin(int v) { double s = v / 255.0; return s <= 0.03928 ? s / 12.92 : Math.Pow((s + 0.055) / 1.055, 2.4); }
    public static double Lum(int c) { return 0.2126 * Lin((c >> 16) & 255) + 0.7152 * Lin((c >> 8) & 255) + 0.0722 * Lin(c & 255); }
    public static double Contrast(int a, int b) { double x = Lum(a), y = Lum(b); return (Math.Max(x, y) + 0.05) / (Math.Min(x, y) + 0.05); }
    public static int Mode(int[] px, int w, int x0, int y0, int x1, int y1)
    {
        var h = new Dictionary<int, int>();
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { int c = px[y * w + x]; int v; h.TryGetValue(c, out v); h[c] = v + 1; }
        int bg = 0, top = -1; foreach (var kv in h) if (kv.Value > top) { top = kv.Value; bg = kv.Key; }
        return bg;
    }
    // the text rows of a popup: bands of consecutive rows holding a pixel that differs from the
    // popup's background (from column xFrom on, inside a 'inset' frame); per band (>= minH rows) the
    // highest contrast of a pixel to the band's own most frequent colour (a selected row has its own)
    public static string Bands(Bitmap b, int inset, int xFrom, int minH, out double minC, out double[] values)
    {
        int[] px = Px(b); int w = b.Width, hgt = b.Height;
        int x0 = Math.Max(inset, xFrom), x1 = w - inset - 14, y0 = inset, y1 = hgt - inset;   // 14: the submenu arrow column
        minC = 99; var list = new List<double>(); var sb = new StringBuilder();
        if (x1 <= x0 || y1 <= y0) { values = new double[0]; return "too small"; }
        int bg = Mode(px, w, x0, y0, x1, y1);
        int start = -1;
        for (int y = y0; y <= y1; y++)
        {
            bool ink = false;
            if (y < y1) for (int x = x0; x < x1; x++) { int c = px[y * w + x]; if (c != bg && Contrast(c, bg) > 1.12) { ink = true; break; } }
            if (ink && start < 0) start = y;
            if (!ink && start >= 0)
            {
                int h = y - start;
                if (h >= minH)
                {
                    int bbg = Mode(px, w, x0, start, x1, y);
                    double best = 1; int bestC = bbg;
                    for (int yy = start; yy < y; yy++) for (int x = x0; x < x1; x++) { int c = px[yy * w + x]; double k = Contrast(c, bbg); if (k > best) { best = k; bestC = c; } }
                    list.Add(best); if (best < minC) minC = best;
                    sb.AppendFormat("{0}+{1}:{2:0.00}(#{3:X6}/#{4:X6}) ", start, h, best, bestC, bbg);
                }
                start = -1;
            }
        }
        values = list.ToArray();
        return sb.ToString().Trim();
    }
    // light neutral pixels (every channel >= lo, max-min < 24) inside x0..x1, y0..y1 outside the skip rectangles
    public static int Light(Bitmap b, int lo, int x0, int y0, int x1, int y1, int[] skip, out string colours)
    {
        int[] px = Px(b); int n = 0; var h = new Dictionary<int, int>();
        for (int y = Math.Max(0, y0); y < Math.Min(b.Height, y1); y++)
            for (int x = Math.Max(0, x0); x < Math.Min(b.Width, x1); x++)
            {
                bool inside = false;
                for (int k = 0; k + 3 < skip.Length; k += 4) if (x >= skip[k] && y >= skip[k + 1] && x < skip[k + 2] && y < skip[k + 3]) { inside = true; break; }
                if (inside) continue;
                int c = px[y * b.Width + x], r = (c >> 16) & 255, g = (c >> 8) & 255, bb = c & 255;
                if (r >= lo && g >= lo && bb >= lo && Math.Max(r, Math.Max(g, bb)) - Math.Min(r, Math.Min(g, bb)) < 24) { n++; int v; h.TryGetValue(c, out v); h[c] = v + 1; }
            }
        var sb = new StringBuilder(); var keys = new List<KeyValuePair<int, int>>(h); keys.Sort((p, q) => q.Value.CompareTo(p.Value));
        for (int i = 0; i < Math.Min(6, keys.Count); i++) sb.AppendFormat("#{0:X6}x{1} ", keys[i].Key, keys[i].Value);
        colours = sb.ToString().Trim();
        return n;
    }
    // the rows of the chrome (x0..x1) whose pixels are not all one colour: where a line or an edge runs
    public static string RowColours(Bitmap b, int x0, int x1, int y0, int y1)
    {
        int[] px = Px(b); var sb = new StringBuilder();
        for (int y = Math.Max(0, y0); y < Math.Min(b.Height, y1); y++)
        {
            int m = Mode(px, b.Width, Math.Max(0, x0), y, Math.Min(b.Width, x1), y + 1);
            sb.AppendFormat("{0}:#{1:X6} ", y, m);
        }
        return sb.ToString().Trim();
    }
}
'@
}

function Guard-Mine {
    # the maintainer's own instance must never run beside the probe's (they share the registry key)
    foreach ($p in @(Get-Process tandemcommander -ErrorAction SilentlyContinue)) { if ($Started -notcontains $p.Id) { throw ("another tandemcommander.exe (pid {0}) runs - the probe stops" -f $p.Id) } }
}
function Popups([int]$Id) { return @([Drv098f]::Top([uint32]$Id) | Where-Object { [Drv098f]::Cls($_) -eq $PopupClass }) }
function Wait-Popups([int]$Id, [int]$Count, [double]$Seconds = 4) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { $p = Popups $Id; if ($p.Count -ge $Count) { Start-Sleep -Milliseconds 700; return (Popups $Id) }; Start-Sleep -Milliseconds 100 }
    return (Popups $Id)
}
function Rect-Of([IntPtr]$H) { $r = New-Object Px511+RECT; [void][Px511]::GetWindowRect($H, [ref]$r); return $r }
# A popup of the core's menus closes by itself about 0.4 s after it opened on the hidden desktop (its
# menu hook closes it on an activation or focus message - measured with menu_open_try.ps1), so every
# popup is opened afresh and captured at once: a click on the bar at x (button down and up) plus the
# keys given (they reach the popup's own loop), then the captures as soon as 'Want' popups show
function Try-Open([int]$Id, [IntPtr]$Bar, [int]$X, [int[]]$Keys, [int]$Want) {
    for ($w = 0; $w -lt 30 -and (Popups $Id).Count; $w++) { Start-Sleep -Milliseconds 100 }
    $r = Rect-Of $Bar; $y = [int](($r.bottom - $r.top) / 2)
    $lp = [IntPtr](($y -shl 16) -bor $X)
    [void][Px511]::PostMessageW($Bar, 0x0201, [IntPtr]1, $lp)
    [void][Px511]::PostMessageW($Bar, 0x0202, [IntPtr]::Zero, $lp)
    foreach ($k in $Keys) { [void][Px511]::PostMessageW($Bar, 0x0100, [IntPtr]$k, [IntPtr]1); [void][Px511]::PostMessageW($Bar, 0x0101, [IntPtr]$k, [IntPtr]0xC0000001) }
    $sw = [Diagnostics.Stopwatch]::StartNew(); $p = @()
    while ($sw.Elapsed.TotalSeconds -lt 1.5) { $p = @(Popups $Id); if ($p.Count -ge $Want) { break }; Start-Sleep -Milliseconds 15 }
    if ($p.Count -lt $Want) { return @() }
    # the popup may still be growing (opening): wait until every popup is larger than 30x20 and
    # its size is the same in two polls 30 ms apart (at most 0.6 s)
    $prev = ''
    for ($s = 0; $s -lt 20; $s++) {
        $p = @(Popups $Id)
        $cur = ($p | ForEach-Object { $q = Rect-Of $_; "{0}x{1}" -f ($q.right - $q.left), ($q.bottom - $q.top) }) -join ','
        $big = @($p | Where-Object { $q = Rect-Of $_; ($q.right - $q.left) -gt 30 -and ($q.bottom - $q.top) -gt 20 }).Count
        if ($p.Count -ge $Want -and $big -eq $p.Count -and $cur -eq $prev) { break }
        $prev = $cur; Start-Sleep -Milliseconds 30
    }
    if ($p.Count -lt $Want) { return @() }
    Start-Sleep -Milliseconds 80
    $res = @()
    foreach ($h in ($p | Sort-Object { (Rect-Of $_).left })) { $res += [pscustomobject]@{ H = $h; Left = (Rect-Of $h).left; Bmp = (Stable-Capture $h) } }
    return $res
}
# a popup captured only once it is fully painted: two captures 60 ms apart must be equal (at most
# 6 tries) - a capture taken while the popup still paints its last items differed from the next run
function Stable-Capture([IntPtr]$H) {
    $a = [Px511]::Whole($H)
    for ($i = 0; $i -lt 6; $i++) {
        Start-Sleep -Milliseconds 60
        $b = [Px511]::Whole($H)
        $same = ([Cap416]::Diff($a, $b) -eq 0)
        $a.Dispose(); $a = $b
        if ($same) { break }
    }
    return $a
}
# measures and saves a captured popup
function Measure-Bmp($Bmp, [string]$Tag, [string]$Theme) {
    Save-Png $Bmp (Join-Path $CapDir ("{0}_{1}.png" -f $Tag, $Theme))
    $min = 0.0; $vals = $null
    $d = [Px511]::Bands($Bmp, 3, 26, 7, [ref]$min, [ref]$vals)
    $script:Bands["$Tag $Theme"] = $vals
    $v = if ($Theme -eq 'DARK') { V ($vals.Count -gt 0 -and $min -ge 3.0) } else { 'INFO' }
    Row $Theme ("MENU-{0}" -f $Tag) $v ("{0} text rows, lowest contrast {1:0.00}; rows y+h:contrast(ink/bg): {2}" -f $vals.Count, $min, $d)
}
# every popup of a menu bar, clicked from left to right; returns the x of each popup's item
function Scan-MenuBar([int]$Id, [IntPtr]$Bar, [string]$Prefix, [string]$Theme) {
    $r = Rect-Of $Bar; $w = $r.right - $r.left
    $seen = @{}; $k = 0; $xs = @(); $miss = 0
    for ($x = 8; $x -lt $w - 4 -and $k -lt 12; $x += 8) {
        Guard-Mine
        $got = @(Try-Open $Id $Bar $x @() 1)
        # past the last item: 16 tries (128 px) without a popup after at least one
        if (-not $got.Count) { $miss++; if ($k -gt 0 -and $miss -ge 16) { break }; continue }
        $miss = 0
        $g = $got[0]
        if (-not $seen.ContainsKey($g.Left)) { $seen[$g.Left] = 1; $k++; $xs += $x; Measure-Bmp $g.Bmp ("{0}{1}" -f $Prefix, $k) $Theme }
        foreach ($q in $got) { $q.Bmp.Dispose() }
    }
    for ($w2 = 0; $w2 -lt 30 -and (Popups $Id).Count; $w2++) { Start-Sleep -Milliseconds 100 }
    Out ("  {0} {1}: popups at bar x {2}" -f $Prefix, $Theme, ($xs -join ','))
    return , $xs
}
function Open-Viewer([int]$Id) {
    [void](Do-ChangeDir $Id (Join-Path $Left 'image.png')); [void](Serve $Id 8)
    [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000)
    $known = Get-Tops $Id
    Post-Cmd (Get-Main $Id) 742
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60) {
        $w = @(Get-Tops $Id | Where-Object { $known -notcontains $_ -and [Drv098f]::Cls($_) -ne '#32770' }) | Select-Object -First 1
        if ($w) { Start-Sleep -Milliseconds 3000; return $w }
        Start-Sleep -Milliseconds 200
    }
    return [IntPtr]::Zero
}
function Client-Rect([IntPtr]$Top, [IntPtr]$H) {
    $o = New-Object Cap416+POINT; $o.x = 0; $o.y = 0; [void][Cap416]::ClientToScreen($Top, [ref]$o)
    $cr = New-Object Cap416+RECT; [void][Cap416]::GetClientRect($H, [ref]$cr)
    $p = New-Object Cap416+POINT; $p.x = 0; $p.y = 0; [void][Cap416]::ClientToScreen($H, [ref]$p)
    return @(($p.x - $o.x), ($p.y - $o.y), ($p.x - $o.x + $cr.right), ($p.y - $o.y + $cr.bottom))
}
function Window-Rect([IntPtr]$Top, [IntPtr]$H) {
    $o = New-Object Cap416+POINT; $o.x = 0; $o.y = 0; [void][Cap416]::ClientToScreen($Top, [ref]$o)
    $rc = New-Object Cap416+RECT; [void][Cap416]::GetWindowRect($H, [ref]$rc)
    return @(($rc.left - $o.x), ($rc.top - $o.y), ($rc.right - $o.x), ($rc.bottom - $o.y))
}
# a child's window rectangle in the coordinates of a whole-window capture of $Top (PrintWindow)
function Win-Rel([IntPtr]$Top, [IntPtr]$H) {
    $o = Rect-Of $Top; $r = Rect-Of $H
    return @(($r.left - $o.left), ($r.top - $o.top), ($r.right - $o.left), ($r.bottom - $o.top))
}
function Is-DarkColour([int]$C) { $r = ($C -shr 16) -band 255; $g = ($C -shr 8) -band 255; $b = $C -band 255; return ($r -lt 80 -and $g -lt 80 -and $b -lt 80) }
# a dialog's title bar (its most frequent colour between the window top and the client top) and its
# etched separator lines (SS_ETCHEDHORZ / VERT / FRAME statics: light pixels inside them)
function Measure-DialogChrome($Bmp, [IntPtr]$D, [string]$Tag, [string]$Theme) {
    $c = Client-Rect $D $D; $o = Rect-Of $D
    $p = New-Object Cap416+POINT; $p.x = 0; $p.y = 0; [void][Cap416]::ClientToScreen($D, [ref]$p)
    $capH = $p.y - $o.top
    if ($capH -gt 4) {
        $px = [Px511]::Px($Bmp)
        $m = [Px511]::Mode($px, $Bmp.Width, 8, 2, $Bmp.Width - 8, $capH - 1)
        Row $Theme ("PV-CAPTION-{0}" -f $Tag) $(if ($Theme -eq 'DARK') { V (Is-DarkColour $m) } else { 'INFO' }) ("title bar colour #{0:X6}" -f $m)
    }
    $n = 0; $k = 0; $all = ''
    foreach ($s in @([Cap416]::Kids($D))) {
        if ([Cap416]::Cls($s) -ne 'Static' -or -not [Cap416]::IsWindowVisible($s)) { continue }
        $type = [Px511]::Style($s) -band 0x1F
        if ($type -lt 0x10 -or $type -gt 0x12) { continue }
        $r = Win-Rel $D $s; $cols = ''
        $cr = New-Object Cap416+RECT; [void][Cap416]::GetClientRect($s, [ref]$cr)
        Out ("  separator {0} {1}: window {2} client {3}x{4} exstyle 0x{5:X}" -f $Tag, $Theme, ($r -join ','), $cr.right, $cr.bottom, [Px511]::ExStyle($s))
        $n += [Px511]::Light($Bmp, 110, $r[0], $r[1], $r[2], $r[3], [int[]]@(), [ref]$cols); $k++
        if ($cols) { $all += $cols + ' ' }
    }
    if ($k) { Row $Theme ("PV-SEP-{0}" -f $Tag) $(if ($Theme -eq 'DARK') { V ($n -eq 0) } else { 'INFO' }) ("{0} etched separators, light pixels in them {1} [{2}]" -f $k, $n, $all.Trim()) }
    # disabled radio buttons (511 verification round 1): the etched label's real colours (#FFFFFF /
    # #A0A0A0) must be gone, the flat grey text (#969696) there
    $nr = 0; $etch = 0; $flat = 0; $px2 = $null
    foreach ($s in @([Cap416]::Kids($D))) {
        if ([Cap416]::Cls($s) -ne 'Button' -or -not [Cap416]::IsWindowVisible($s)) { continue }
        $st = [Px511]::Style($s); $bt = $st -band 0xF
        if (($bt -ne 4 -and $bt -ne 9) -or -not ($st -band 0x08000000)) { continue }
        if ($null -eq $px2) { $px2 = [Px511]::Px($Bmp) }
        $r = Win-Rel $D $s; $nr++
        for ($y = [Math]::Max(0, $r[1]); $y -lt [Math]::Min($Bmp.Height, $r[3]); $y++) {
            for ($x = [Math]::Max(0, $r[0]); $x -lt [Math]::Min($Bmp.Width, $r[2]); $x++) {
                $v = $px2[$y * $Bmp.Width + $x]
                if ($v -eq 0xFFFFFF -or $v -eq 0xA0A0A0) { $etch++ } elseif ($v -eq 0x969696) { $flat++ }
            }
        }
    }
    if ($nr) { Row $Theme ("PV-DISRADIO-{0}" -f $Tag) $(if ($Theme -eq 'DARK') { V ($etch -eq 0 -and $flat -ge 20) } else { 'INFO' }) ("{0} disabled radio buttons: etched-colour pixels {1}, flat grey pixels {2}" -f $nr, $etch, $flat) }
}
# a property sheet: the frame outside the tab control, the buttons and the page (light pixels), and
# the tab control outside the page (its most frequent colour - the tab strip and the body border)
function Measure-Sheet($Bmp, [IntPtr]$Sheet, [string]$Tag, [string]$Theme, [switch]$NoRow, [string]$Note = '') {
    $c = Client-Rect $Sheet $Sheet; $o = Rect-Of $Sheet
    $p = New-Object Cap416+POINT; $p.x = 0; $p.y = 0; [void][Cap416]::ClientToScreen($Sheet, [ref]$p)
    $cx = $p.x - $o.left; $cy = $p.y - $o.top
    $skip = @(); $tab = $null; $page = $null
    foreach ($k in @([Cap416]::Kids($Sheet))) {
        if ([Cap416]::GetParent($k) -ne $Sheet -or -not [Cap416]::IsWindowVisible($k)) { continue }
        $cls = [Cap416]::Cls($k)
        if ($cls -eq 'SysTabControl32') { $tab = $k } elseif ($cls -eq '#32770') { $page = $k }
        $skip += (Win-Rel $Sheet $k)
        if (-not $NoRow) { Out ("  sheet {0} {1}: child {2} {3} style 0x{4:X}" -f $Tag, $Theme, $cls, ((Win-Rel $Sheet $k) -join ','), [Px511]::Style($k)) }
    }
    $cols = ''
    $n = [Px511]::Light($Bmp, 110, $cx, $cy, $cx + $c[2], $cy + $c[3], [int[]]$skip, [ref]$cols)
    $tabMode = 0; $labels = 0; $other = 0
    if ($tab -and $page) {
        $t = Win-Rel $Sheet $tab; $g = Win-Rel $Sheet $page
        $px = [Px511]::Px($Bmp)
        # the strip of tab headers: from the tab control's top to the page's top
        $tabMode = [Px511]::Mode($px, $Bmp.Width, $t[0], $t[1], $t[2], $g[1])
        # a strip that is there at all (511 verification round 1: a blank strip passed on its colour):
        # tab labels (light pixels) and the tabs' outline (pixels differing from the strip's colour)
        $tc = ''
        $labels = [Px511]::Light($Bmp, 150, $t[0], $t[1], $t[2], $g[1], [int[]]@(), [ref]$tc)
        $other = 0
        for ($y = $t[1]; $y -lt $g[1]; $y++) { for ($x = $t[0]; $x -lt $t[2]; $x++) { if ($px[$y * $Bmp.Width + $x] -ne $tabMode) { $other++ } } }
    }
    $ok = ($n -eq 0 -and $tab -and (Is-DarkColour $tabMode) -and $labels -ge 40 -and $other -ge 200)
    $present = ($labels -ge 40 -and $other -ge 200)
    if ($NoRow) { return $present }
    Row $Theme ("PV-SHEET-{0}" -f $Tag) $(if ($Theme -eq 'DARK') { V $ok } else { 'INFO' }) ("frame light pixels {0} [{1}]; tab strip colour #{2:X6}, label pixels {3}, pixels not of the strip colour {4}{5}" -f $n, $cols, $tabMode, $labels, $other, $Note)
}
function Dialog-Capture([int]$Id, [IntPtr]$Viewer, [int]$Cmd, [string]$Tag, [string]$Theme) {
    $known = Get-Tops $Id
    Post-Cmd $Viewer $Cmd
    $d = Wait-NewWin $Id $known 10
    if ($d -eq [IntPtr]::Zero) { Row $Theme ("PV-DLG-{0}" -f $Tag) 'INFO' 'no window opened'; return }
    Start-Sleep -Milliseconds 1200
    [void][Px511]::Repaint($d); Start-Sleep -Milliseconds 500
    $b = Stable-Capture $d; Save-Png $b (Join-Path $CapDir ("dlg_{0}_{1}.png" -f $Tag, $Theme))
    Row $Theme ("PV-DLG-{0}" -f $Tag) 'INFO' ("captured: {0}" -f (Tail ([Drv098f]::Txt($d)) 60))
    Measure-DialogChrome $b $d $Tag $Theme
    $b.Dispose()
    Close-Win $d; Start-Sleep -Milliseconds 600
    if ([Drv098f]::IsWindow($d) -and [Drv098f]::IsWindowVisible($d)) { [void][Px511]::PostMessageW($d, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 600 }
}

# PictView's chrome in a capture of its client area: PV-LINE (light pixels above the image window's
# client, outside the bars), PV-EDGE (light pixels in the image window's edge, all four sides) and
# PV-BACK (the colour around the picture); returns the image window
function Measure-PvChrome([IntPtr]$viewer, $cap, [string]$Prefix, [string]$t, [bool]$Dark) {
    $rb = @(Get-Desc $viewer 'ReBarWindow32') | Select-Object -First 1
    # the image window: the largest visible direct child that is neither the rebar nor the status bar
    $rend = $null; $best = 0
    foreach ($k in @([Cap416]::Kids($viewer))) {
        if ([Cap416]::GetParent($k) -ne $viewer -or -not [Cap416]::IsWindowVisible($k)) { continue }
        $c = [Cap416]::Cls($k); if ($c -eq 'ReBarWindow32' -or $c -eq 'msctls_statusbar32') { continue }
        $q = Rect-Of $k; $area = ($q.right - $q.left) * ($q.bottom - $q.top)
        if ($area -gt $best) { $best = $area; $rend = $k }
    }
    if (-not ($rb -and $rend)) { Row $t ($Prefix + 'PV-LINE') 'FAIL' 'rebar or image window not found'; return $rend }
    $rr = Window-Rect $viewer $rb
    $ren = Window-Rect $viewer $rend
    $renC = Client-Rect $viewer $rend
    $skip = @()
    foreach ($bar in @(Get-Desc $rb 'WinLib Universal Window2')) { $skip += (Window-Rect $viewer $bar) }
    $skip += $renC
    # the chrome above the image window's client area: the rebar and the image window's top edge
    $cols = ''
    $n = [Px511]::Light($cap, 110, 0, 0, $cap.Width, $renC[1], [int[]]$skip, [ref]$cols)
    Row $t ($Prefix + 'PV-LINE') $(if ($Dark) { V ($n -eq 0) } else { 'INFO' }) ("light neutral pixels in the chrome above the image (outside the menu bar and toolbar windows): {0} [{1}]; rebar y {2}..{3}, image window y {4}, its client y {5}" -f $n, $cols, $rr[1], $rr[3], $ren[1], $renC[1])
    Out ("  {0}PV-LINE {1} row colours at x 300 (rebar to image client): {2}" -f $Prefix, $t, [Px511]::RowColours($cap, 300, 301, $rr[1], $renC[1] + 1))
    # the image window's edge on all four sides (its window rectangle outside its client area)
    $cols = ''
    $e = [Px511]::Light($cap, 110, $ren[0], $ren[1], $ren[2], $ren[3], [int[]]$renC, [ref]$cols)
    Row $t ($Prefix + 'PV-EDGE') $(if ($Dark) { V ($e -eq 0) } else { 'INFO' }) ("light neutral pixels in the image window's edge: {0} [{1}]" -f $e, $cols)
    $px = [Px511]::Px($cap)
    $bg = [Px511]::Mode($px, $cap.Width, $renC[0], $renC[1], $renC[2], $renC[3])
    $r = ($bg -shr 16) -band 255; $g = ($bg -shr 8) -band 255; $b = $bg -band 255
    $ok = ($r -le 32 -and $g -le 32 -and $b -le 32 -and ([Math]::Max($r, [Math]::Max($g, $b)) - [Math]::Min($r, [Math]::Min($g, $b))) -le 4)
    Row $t ($Prefix + 'PV-BACK') $(if ($Dark) { V $ok } else { 'INFO' }) ("the background around the picture: #{0:X6}" -f $bg)
    $script:Num[("{0}PV-BACK {1}" -f $Prefix, $t)] = ('{0:X6}' -f $bg)
    return $rend
}
# FR-008: a live theme switch with PictView and its Histogram open - started in Default, the main
# window's command 2944 switches to Dark (rows as in a window opened in Dark), 2943 back to Default
# (the viewer equals the Default run's capture of a viewer opened in Default)
function Run-Live {
    & reg.exe add $CfgKey /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    Guard-Mine
    $id = Start-Tc $Left
    [void](Serve $id 6)
    try {
        $viewer = Open-Viewer $id
        if ($viewer -eq [IntPtr]::Zero) { Row 'LIVE' 'LIVE-OPEN' 'FAIL' 'the viewer did not open'; return }
        [void][Cap416]::SetWindowPos($viewer, [IntPtr]::Zero, 40, 40, 900, 640, 0x0014); Start-Sleep -Milliseconds 1500
        Post-Cmd $viewer 137; Start-Sleep -Milliseconds 1500
        $known = Get-Tops $id
        Post-Cmd $viewer 189
        $hist = Wait-NewWin $id $known 10
        Start-Sleep -Milliseconds 1200
        foreach ($step in @(@(2944, 'DARK'), @(2943, 'DEFAULT'))) {
            Post-Cmd (Get-Main $id) $step[0]
            Start-Sleep -Milliseconds 4000
            [void][Drv098f]::Send($viewer, 0, 0, 0, 10000)
            [void][Px511]::Repaint($viewer); if ($hist -ne [IntPtr]::Zero) { [void][Px511]::Repaint($hist) }
            Start-Sleep -Milliseconds 800
            $cap = [Cap416]::Capture($viewer, $true); Save-Png $cap (Join-Path $CapDir ("live_pv_window_{0}.png" -f $step[1]))
            if ($step[1] -eq 'DARK') {
                [void](Measure-PvChrome $viewer $cap 'LIVE-' 'DARK' $true)
                if ($hist -ne [IntPtr]::Zero) {
                    $hb = [Px511]::Whole($hist); Save-Png $hb (Join-Path $CapDir 'live_histogram_DARK.png')
                    Measure-DialogChrome $hb $hist 'live-histogram' 'DARK'; $hb.Dispose()
                }
                else { Row 'DARK' 'LIVE-CAPTION-histogram' 'FAIL' 'the histogram did not open' }
            }
            else {
                $ref = Join-Path $CapDir 'pv_window_DEFAULT.png'
                if (Test-Path $ref) {
                    $x = New-Object Drawing.Bitmap $ref
                    $d = [Cap416]::Diff($x, $cap); $x.Dispose()
                    Row 'DEFAULT' 'LIVE-BACK-TO-DEFAULT' (V ($d -ge 0 -and $d -le 200)) ("the viewer after Dark -> Default: {0} px differ from a viewer opened in Default (allowed 200: the status bar's text)" -f $d)
                }
                else { Row 'DEFAULT' 'LIVE-BACK-TO-DEFAULT' 'FAIL' 'no Default capture of this run' }
            }
            $cap.Dispose()
        }
        if ($hist -ne [IntPtr]::Zero) { [void][Px511]::PostMessageW($hist, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 800 }
        [void][Drv098f]::PostMessageW($viewer, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 1500
    }
    finally { Stop-Tc $id }
}

function Run-Theme([int]$Theme) {
    $t = if ($Theme -eq 1) { 'DARK' } else { 'DEFAULT' }
    & reg.exe add $CfgKey /v 'Theme Mode' /t REG_DWORD /d $Theme /f | Out-Null
    Guard-Mine
    $id = Start-Tc $Left
    [void](Serve $id 6)
    try {
        $main = Get-Main $id
        # ---- the core's main window: every popup of its menu bar
        if (-not $Only -or $Only -match 'core') {
            $mrb = @(Get-Desc $main 'ReBarWindow32') | Select-Object -First 1
            $mbar = $null
            if ($mrb) { $mbar = @(Get-Desc $mrb 'WinLib Universal Window2') | Select-Object -First 1 }
            if ($mrb) { Out ("  core rebar children: " + ((@(Get-Desc $mrb 'WinLib Universal Window2') | ForEach-Object { $q = Rect-Of $_; "{0},{1}-{2},{3}" -f $q.left, $q.top, $q.right, $q.bottom }) -join ' ')) }
            if (-not $mbar) { Row $t 'CORE-MENUBAR' 'FAIL' 'the main menu bar was not found' }
            else { $xs = Scan-MenuBar $id $mbar 'core' $t; Row $t 'CORE-MENUBAR' $(if ($xs.Count -ge 5) { 'INFO' } else { 'FAIL' }) ("{0} popups of the main menu bar measured" -f $xs.Count) }
            $mc = [Px511]::Whole($main); Save-Png $mc (Join-Path $CapDir ("core_window_{0}.png" -f $t)); $mc.Dispose()
        }
        # ---- PictView
        $viewer = Open-Viewer $id
        if ($viewer -eq [IntPtr]::Zero) { Row $t 'PV-OPEN' 'FAIL' 'the viewer did not open'; return }
        # a fixed size: the captures of the two runs are comparable
        [void][Cap416]::SetWindowPos($viewer, [IntPtr]::Zero, 40, 40, 900, 640, 0x0014); Start-Sleep -Milliseconds 1500
        Post-Cmd $viewer 137; Start-Sleep -Milliseconds 1500   # CMD_ZOOMACTUAL: the image 1:1, the background around it
        [void][Px511]::Repaint($viewer); Start-Sleep -Milliseconds 800
        $cap = [Cap416]::Capture($viewer, $true); Save-Png $cap (Join-Path $CapDir ("pv_window_{0}.png" -f $t))
        $rb = @(Get-Desc $viewer 'ReBarWindow32') | Select-Object -First 1
        $rend = Measure-PvChrome $viewer $cap '' $t ($Theme -eq 1)
        $cap.Dispose()
        # ---- PictView's menu bar: every popup, then View > Pages
        $pbar = $null
        if ($rb) { $pbar = @(Get-Desc $rb 'WinLib Universal Window2') | Select-Object -First 1 }
        if (-not $pbar) { Row $t 'PV-MENUBAR' 'FAIL' 'the viewer menu bar was not found' }
        else {
            $xs = Scan-MenuBar $id $pbar 'pv' $t
            Row $t 'PV-MENUBAR' $(if ($xs.Count -ge 5) { 'INFO' } else { 'FAIL' }) ("{0} popups of the viewer menu bar measured" -f $xs.Count)
            # View (the third menu) > Pages (its last item): a click on View, Up selects Pages, Right opens it
            $got = @()
            if ($xs.Count -ge 3) { for ($try = 0; $try -lt 4 -and $got.Count -lt 2; $try++) { $got = @(Try-Open $id $pbar $xs[2] @(0x26, 0x27) 2) } }
            if ($got.Count -ge 2) {
                Measure-Bmp $got[0].Bmp 'pv_view' $t
                Measure-Bmp $got[1].Bmp 'pv_pages' $t
                $viewVals = $script:Bands["pv_view $t"]; $pageVals = $script:Bands["pv_pages $t"]
                if ($viewVals -and $pageVals -and $pageVals.Count) {
                    $enabledLow = ($viewVals | Where-Object { $_ -ge 6 } | Measure-Object -Minimum).Minimum
                    # opened from the keyboard, the submenu's first row is selected (a band of its own colour)
                    $dis = @($pageVals | Select-Object -Skip 1)
                    $disHigh = ($dis | Measure-Object -Maximum).Maximum; $disLow = ($dis | Measure-Object -Minimum).Minimum
                    $okP = ($dis.Count -ge 4 -and $disLow -ge 3.0 -and $disHigh -le 0.75 * $enabledLow)
                    Row $t 'PV-PAGES' $(if ($Theme -eq 1) { V $okP } else { 'INFO' }) ("disabled rows (the first, selected, not counted) {0}: contrast {1:0.00}..{2:0.00}; enabled rows of View from {3:0.00}" -f $dis.Count, $disLow, $disHigh, $enabledLow)
                }
                foreach ($q in $got) { $q.Bmp.Dispose() }
            }
            else { Row $t 'PV-PAGES' 'FAIL' 'View > Pages did not open' }
        }
        # ---- PictView's context menu (right button in the image window)
        if ($rend) {
            $p = @()
            for ($try = 0; $try -lt 3 -and -not $p.Count; $try++) {
                for ($w = 0; $w -lt 30 -and (Popups $id).Count; $w++) { Start-Sleep -Milliseconds 100 }
                [void][Px511]::PostMessageW($rend, 0x0204, [IntPtr]2, [IntPtr]((100 -shl 16) -bor 100))
                [void][Px511]::PostMessageW($rend, 0x0205, [IntPtr]::Zero, [IntPtr]((100 -shl 16) -bor 100))
                $sw = [Diagnostics.Stopwatch]::StartNew()
                while ($sw.Elapsed.TotalSeconds -lt 1.5) { $p = @(Popups $id); if ($p.Count) { break }; Start-Sleep -Milliseconds 15 }
            }
            if ($p.Count) { for ($s = 0; $s -lt 20; $s++) { $q = Rect-Of $p[0]; if (($q.right - $q.left) -gt 30 -and ($q.bottom - $q.top) -gt 20) { break }; Start-Sleep -Milliseconds 30 }; Start-Sleep -Milliseconds 110; $bm = Stable-Capture $p[0]; Measure-Bmp $bm 'pv_context' $t; $bm.Dispose() } else { Row $t 'MENU-pv_context' 'FAIL' 'the context menu did not open' }
            for ($w = 0; $w -lt 30 -and (Popups $id).Count; $w++) { Start-Sleep -Milliseconds 100 }
        }
        # ---- the viewer's other faces, for the UI review
        Post-Cmd $viewer 135; Start-Sleep -Milliseconds 1200   # CMD_ZOOMWHOLE
        $b = [Px511]::Whole($viewer); Save-Png $b (Join-Path $CapDir ("pv_window_whole_{0}.png" -f $t)); $b.Dispose()
        Post-Cmd $viewer 129; Start-Sleep -Milliseconds 2500   # CMD_FULLSCREEN
        $b = [Px511]::Whole($viewer); Save-Png $b (Join-Path $CapDir ("pv_fullscreen_{0}.png" -f $t)); $b.Dispose()
        Row $t 'PV-FULL' 'INFO' 'full screen captured'
        Post-Cmd $viewer 129; Start-Sleep -Milliseconds 2000
        if (-not $Only -or $Only -match 'dlg') {
            Dialog-Capture $id $viewer 101 'zoom' $t
            Dialog-Capture $id $viewer 114 'info' $t
            Dialog-Capture $id $viewer 189 'histogram' $t
            Dialog-Capture $id $viewer 148 'capture' $t
            # the settings, every page
            $known = Get-Tops $id
            Post-Cmd $viewer 112
            $pv = Wait-NewWin $id $known 15
            if ($pv -ne [IntPtr]::Zero) {
                # the sheet has 5 pages (0-4); verification round 1: page index 5 only repeated page 4.
                # A capture whose tab strip is blank is taken again (up to 3 times, each after a
                # repaint) and every blank capture is counted in the row - in both themes, so that
                # a capture artefact (whole blank pages were seen in Default too) and a paint defect
                # of the Dark tab strip can be told apart
                for ($page = 0; $page -lt 5; $page++) {
                    [void][Cap416]::Send($pv, 0x0465, [IntPtr]$page, [IntPtr]::Zero); Start-Sleep -Milliseconds 700
                    $blank = 0; $b = $null
                    for ($try = 0; $try -lt 3; $try++) {
                        if ($b) { $b.Dispose() }
                        [void][Px511]::Repaint($pv); Start-Sleep -Milliseconds 300
                        $b = Stable-Capture $pv
                        if (Measure-Sheet $b $pv ("settings{0}" -f $page) $t -NoRow) { break }
                        $blank++
                        Save-Png $b (Join-Path $CapDir ("dlg_settings{0}_{1}_blank{2}.png" -f $page, $t, $blank))
                    }
                    Save-Png $b (Join-Path $CapDir ("dlg_settings{0}_{1}.png" -f $page, $t))
                    Measure-Sheet $b $pv ("settings{0}" -f $page) $t -Note ("; captures with a blank strip before this one {0}" -f $blank)
                    Measure-DialogChrome $b $pv ("settings{0}" -f $page) $t
                    $b.Dispose()
                }
                Row $t 'PV-DLG-settings' 'INFO' 'settings pages captured'
                Close-Win $pv
            }
        }
        [void][Drv098f]::PostMessageW($viewer, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 1500
    }
    finally { Stop-Tc $id }
}

$backup = Join-Path $env:TEMP 'tc511_backup.reg'
$existed = Backup-Reg $backup
$restored = $false
$script:Num = @{}
$script:Bands = @{}
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir $Left
    # a 360x260 picture (a photo-like gradient with shapes): shown 1:1 it leaves the background around it
    $img = New-Object Drawing.Bitmap 360, 260
    $gr = [Drawing.Graphics]::FromImage($img)
    $br = New-Object Drawing.Drawing2D.LinearGradientBrush((New-Object Drawing.Rectangle 0, 0, 360, 260), [Drawing.Color]::FromArgb(30, 60, 30), [Drawing.Color]::FromArgb(200, 170, 90), 45.0)
    $gr.FillRectangle($br, 0, 0, 360, 260)
    for ($q = 0; $q -lt 9; $q++) { $gr.FillEllipse([Drawing.Brushes]::DarkOliveGreen, $q * 40, 120 + ($q % 3) * 20, 60, 90) }
    $gr.Dispose(); $img.Save((Join-Path $Left 'image.png'), [Drawing.Imaging.ImageFormat]::Png); $img.Dispose()
    Copy-Item -LiteralPath (Join-Path $Left 'image.png') -Destination (Join-Path $Left 'image2.png')
    Set-Config
    & reg.exe add $CfgKey /v 'Toolbar Icon Set' /t REG_DWORD /d 0 /f | Out-Null
    Out ("pvdark511_probe {0} on {1}; OS {2}" -f $Label, $Exe, [Environment]::OSVersion.Version)
    Run-Theme 1
    Run-Theme 0
    if ($Label -ne 'before' -and -not $Only) { Run-Live }
    if ($Label -ne 'before' -and (Test-Path $BeforeDir)) {
        foreach ($f in @(Get-ChildItem -LiteralPath $BeforeDir -Filter '*_DEFAULT.png')) {
            $b = Join-Path $CapDir $f.Name
            # dlg_settings5: the before run asked for page index 5 of a 5-page sheet (a repeat of page 4); dropped
            if ($f.Name -eq 'dlg_settings5_DEFAULT.png') { continue }
            if (-not (Test-Path $b)) { Row 'DEFAULT' 'DEFAULT-SAME' 'FAIL' ("{0}: missing in this run" -f $f.Name); continue }
            $x = New-Object Drawing.Bitmap $f.FullName; $y = New-Object Drawing.Bitmap $b
            $d = [Cap416]::Diff($x, $y); $x.Dispose(); $y.Dispose()
            Row 'DEFAULT' 'DEFAULT-SAME' $(if ($f.Name -match '^(dlg_|pv_fullscreen|core_window)') { 'INFO' } else { V ($d -eq 0) }) ("{0}: {1} pixels differ from the before run" -f $f.Name, $d)
        }
    }
}
catch { Row 'PROBE' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { }
    Out ("registry restored+identical: {0}" -f $restored)
    foreach ($k in $script:Num.Keys) { Out ("NUM {0} {1}" -f $k, $script:Num[$k]) }
    $fails = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ("ROWS: {0} FAIL" -f $fails)
    [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding))
}
