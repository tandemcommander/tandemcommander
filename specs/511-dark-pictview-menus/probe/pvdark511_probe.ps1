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
      [Parameter(Mandatory = $true)][string]$Label, [string]$Only = '', [string]$BeforeLabel = 'before', [int]$IconSet = 0)
$ErrorActionPreference = 'Stop'
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Repo = [IO.Path]::GetFullPath($Repo)
$Exe = [IO.Path]::GetFullPath($Exe)
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\416-fluent-icon-set\probe\capture416_lib.ps1')
$ProbeDir = Join-Path $Repo 'specs\511-dark-pictview-menus\probe'
$CapDir = Join-Path $ProbeDir ("captures_{0}" -f $Label)
$BeforeDir = Join-Path $ProbeDir ('captures_' + $BeforeLabel)
$OutFile = Join-Path $ProbeDir ("result_{0}_rows.txt" -f $Label)
$Root = $TempRoot + '\tc511probe'
$StartDir = $Root + '\start'
$Left = $Root + '\left'
$CfgKey = "$RegKey\Settings\Configuration"
$PopupClass = 'PopupMenuClass'
if ([IO.Directory]::Exists($CapDir)) { Get-ChildItem -LiteralPath $CapDir -Filter '*.png' | Remove-Item -Force }
[void][IO.Directory]::CreateDirectory($CapDir)

# review round 3 (S1, S2): the hot key field read from the dialog's own surface (BitBlt from its
# window DC, no repaint asked) - a PrintWindow capture can miss that field's paint under load
if (-not ('HkSurf511' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class HkSurf511
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int left, top, right, bottom; }
    [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnableWindow(IntPtr h, bool e);
    [DllImport("user32.dll")] public static extern bool RedrawWindow(IntPtr h, ref RECT r, IntPtr g, uint f);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern IntPtr GetWindowDC(IntPtr h);
    [DllImport("user32.dll")] public static extern int ReleaseDC(IntPtr h, IntPtr dc);
    [DllImport("user32.dll")] public static extern uint GetGuiResources(IntPtr p, uint f);
    [DllImport("gdi32.dll")] public static extern bool BitBlt(IntPtr d, int x, int y, int w, int h, IntPtr s, int sx, int sy, uint rop);
    public static System.Drawing.Bitmap Surface(IntPtr dlg)
    {
        RECT r; GetWindowRect(dlg, out r);
        int w = r.right - r.left, hh = r.bottom - r.top;
        var bmp = new System.Drawing.Bitmap(w, hh, System.Drawing.Imaging.PixelFormat.Format32bppRgb);
        using (var g = System.Drawing.Graphics.FromImage(bmp))
        {
            IntPtr dc = g.GetHdc(); IntPtr src = GetWindowDC(dlg);
            BitBlt(dc, 0, 0, w, hh, src, 0, 0, 0x00CC0020);
            ReleaseDC(dlg, src); g.ReleaseHdc(dc);
        }
        return bmp;
    }
}
'@
}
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
    [DllImport("user32.dll")] public static extern IntPtr GetWindow(IntPtr h, uint cmd);
    // 511 verification: a capture of File Comparator's Colors page blocked the probe for good while
    // the program stayed idle and responding - the repaint and the capture run on a worker thread
    // and are given up after 'ms' (null / false: blocked)
    public static Bitmap WholeTimed(IntPtr h, int ms) { var t = System.Threading.Tasks.Task.Run(() => Whole(h)); return t.Wait(ms) ? t.Result : null; }
    public static bool RepaintTimed(IntPtr h, int ms) { var t = System.Threading.Tasks.Task.Run(() => Repaint(h)); return t.Wait(ms); }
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
    foreach ($p in @(Get-Process tandemcommander -ErrorAction SilentlyContinue)) {
        if ($Started -notcontains $p.Id) {
            $w = Get-CimInstance Win32_Process -Filter ("ProcessId={0}" -f $p.Id) -ErrorAction SilentlyContinue
            $pp = if ($w) { Get-CimInstance Win32_Process -Filter ("ProcessId={0}" -f $w.ParentProcessId) -ErrorAction SilentlyContinue } else { $null }
            throw ("another tandemcommander.exe (pid {0}, {1}, started {2}, parent {3} {4}) runs - the probe stops" -f $p.Id, $(if ($w) { $w.ExecutablePath } else { '?' }), $(if ($w) { $w.CreationDate } else { '?' }), $(if ($w) { $w.ParentProcessId } else { '?' }), $(if ($pp) { $pp.Name } else { '?' }))
        }
    }
}
function Popups([int]$Id) { return @([Drv098f]::Top([uint32]$Id) | Where-Object { [Drv098f]::Cls($_) -eq $PopupClass }) }
function Wait-Popups([int]$Id, [int]$Count, [double]$Seconds = 4) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { $p = Popups $Id; if ($p.Count -ge $Count) { Start-Sleep -Milliseconds 700; return (Popups $Id) }; Start-Sleep -Milliseconds 100 }
    return (Popups $Id)
}
# every popup menu of the process: the core's (PopupMenuClass) and the system's (#32768: native
# menus, the plug-ins' own owner-drawn dark menus)
function Popups-Any([int]$Id) { return @([Drv098f]::Top([uint32]$Id) | Where-Object { $c = [Drv098f]::Cls($_); $c -eq $PopupClass -or $c -eq '#32768' }) }
# a popup opened by $Trigger, captured once it stopped growing and is fully painted; measured as
# '$Tag' (Measure-Bmp) with its window class in a row of its own; the popup is closed afterwards
function Capture-AnyPopup([int]$Id, [scriptblock]$Trigger, [IntPtr]$Owner, [string]$Tag, [string]$Theme, [double]$Wait = 2.5) {
    # a popup that closed before it was captured (a window class '' or a capture smaller than
    # 30x20 - seen in the before2 run) is opened again, at most 4 times
    $bm = $null; $cls = ''
    for ($attempt = 0; $attempt -lt 4 -and -not $bm; $attempt++) {
        for ($w = 0; $w -lt 30 -and (Popups-Any $Id | Where-Object { [Drv098f]::IsWindowVisible($_) }).Count; $w++) { Start-Sleep -Milliseconds 100 }
        $p = @()
        for ($try = 0; $try -lt 3 -and -not $p.Count; $try++) {
            & $Trigger
            $sw = [Diagnostics.Stopwatch]::StartNew()
            while ($sw.Elapsed.TotalSeconds -lt $Wait) { $p = @(Popups-Any $Id | Where-Object { [Drv098f]::IsWindowVisible($_) }); if ($p.Count) { break }; Start-Sleep -Milliseconds 15 }
        }
        if (-not $p.Count) { continue }
        $prev = ''
        for ($s = 0; $s -lt 20; $s++) {
            $q = Rect-Of $p[0]; $cur = "{0}x{1}" -f ($q.right - $q.left), ($q.bottom - $q.top)
            if (($q.right - $q.left) -gt 30 -and ($q.bottom - $q.top) -gt 20 -and $cur -eq $prev) { break }
            $prev = $cur; Start-Sleep -Milliseconds 30
        }
        Start-Sleep -Milliseconds 80
        $cls = [Drv098f]::Cls($p[0])
        $cap = Stable-Capture $p[0]
        $alive = [Drv098f]::IsWindow($p[0]) -and $cls -ne ''
        if ($alive -and $cap.Width -gt 30 -and $cap.Height -gt 20) { $bm = $cap } else { $cap.Dispose(); Out ("  {0} {1}: the popup closed before its capture - opened again" -f $Tag, $Theme) }
        # close it: Escape to the popup, cancel mode to its owner
        foreach ($h in @(Popups-Any $Id)) { [void][Px511]::PostMessageW($h, 0x0100, [IntPtr]0x1B, [IntPtr]1); [void][Px511]::PostMessageW($h, 0x0101, [IntPtr]0x1B, [IntPtr]0xC0000001) }
        if ($Owner -ne [IntPtr]::Zero) { [void][Px511]::PostMessageW($Owner, 0x001F, [IntPtr]::Zero, [IntPtr]::Zero) }
        for ($w = 0; $w -lt 30 -and (Popups-Any $Id | Where-Object { [Drv098f]::IsWindowVisible($_) }).Count; $w++) { Start-Sleep -Milliseconds 100 }
    }
    if (-not $bm) { Row $Theme ("MENU-{0}" -f $Tag) 'FAIL' 'the menu did not open (or closed before every capture)'; return }
    Measure-Bmp $bm $Tag $Theme; $bm.Dispose()
    Row $Theme ("MENU-{0}-CLASS" -f $Tag) 'INFO' ("window class {0} ({1})" -f $cls, $(if ($cls -eq $PopupClass) { "the core's shared popup menu" } else { 'a system popup menu' }))
}
# decision 2 of the item: the disabled colour measured across the program - the panels' context
# menus (the core's shared popup menu holding the shell's items) and a plug-in that draws its own
# dark menus (Code Viewer: native owner-drawn popups, feature 037)
function Run-Across([int]$Id, [string]$Theme) {
    $main = Get-Main $Id
    # the context menu of a file (right button on the second row: '..', then code.cpp; a
    # WM_CONTEXTMENU from the keyboard opened nothing on the hidden desktop)
    [void](Do-ChangeDir $Id (Join-Path $Left 'image.png')); [void](Serve $Id 6)
    $list = Get-LeftList $Id
    $fp = [IntPtr]((48 -shl 16) -bor 40)
    Capture-AnyPopup $Id { [void][Px511]::PostMessageW($list, 0x0204, [IntPtr]2, $fp); [void][Px511]::PostMessageW($list, 0x0205, [IntPtr]::Zero, $fp) } $main 'panel_context' $Theme 8
    # the context menu of the panel's empty area (right button below the last item)
    $lr = Rect-Of $list; $lx = 60; $ly = ($lr.bottom - $lr.top) - 30
    $lp = [IntPtr](($ly -shl 16) -bor $lx)
    Capture-AnyPopup $Id { [void][Px511]::PostMessageW($list, 0x0204, [IntPtr]2, $lp); [void][Px511]::PostMessageW($list, 0x0205, [IntPtr]::Zero, $lp) } $main 'panel_bgcontext' $Theme
    # Code Viewer: a source file, its menu bar opened through the keyboard menu command
    [void](Do-ChangeDir $Id (Join-Path $Left 'code.cpp')); [void](Serve $Id 6)
    $known = Get-Tops $Id
    Post-Cmd $main 742
    $cv = [IntPtr]::Zero
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 30) { $cv = @(Get-Tops $Id | Where-Object { $known -notcontains $_ -and [Drv098f]::Cls($_) -ne '#32770' -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1; if ($cv) { break }; Start-Sleep -Milliseconds 200 }
    if (-not $cv) { Row $Theme 'MENU-cv' 'FAIL' 'Code Viewer did not open'; return }
    Start-Sleep -Milliseconds 2500
    Out ("  viewer for code.cpp: " + (WinDesc $cv))
    $b = [Px511]::Whole($cv); Save-Png $b (Join-Path $CapDir ("cv_window_{0}.png" -f $Theme)); $b.Dispose()
    $k = 0
    foreach ($ch in @(0x66, 0x65, 0x76)) {   # f, e, v: File, Edit, View
        $k++
        Capture-AnyPopup $Id { [void][Px511]::PostMessageW($cv, 0x0112, [IntPtr]0xF100, [IntPtr]$ch) } $cv ("cv{0}" -f $k) $Theme
    }
    [void][Drv098f]::PostMessageW($cv, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 1500
}
# review of 511 (S1): the other plug-in sheets whose centring changed (spl_sheetcenter.h) and that
# get the core's tab strip paint - FTP (8 pages) and File Comparator - opened from the Plugins
# Manager (the plug-in selected by typing its name into the list, then Configure...); every page
# measured like PictView's, and the sheet's centre against its owner's
function Run-PluginSheets([int]$Id, [string]$Theme) {
    $pm = Open-ByCmd $Id 815
    if ($pm -eq [IntPtr]::Zero) { Row $Theme 'PLUGIN-SHEETS' 'FAIL' 'the Plugins Manager did not open'; return }
    Start-Sleep -Milliseconds 800
    $b = Stable-Capture $pm; Save-Png $b (Join-Path $CapDir ("dlg_pluginsmgr_{0}.png" -f $Theme)); Measure-DialogChrome $b $pm 'pluginsmgr' $Theme; $b.Dispose()
    $lv = @([Cap416]::Kids($pm) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2601 }) | Select-Object -First 1; $desc = @([Cap416]::Kids($pm) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2610 }) | Select-Object -First 1
    Out ("  plugins manager: list {0}, description {1}; children: {2}" -f $lv, $desc, ((@([Cap416]::Kids($pm)) | ForEach-Object { "{0}#{1}" -f [Cap416]::Cls($_), [Drv098f]::GetDlgCtrlID($_) }) -join ' '))
    # the description as the list shows it: from the plug-in's language module, or the cached one
    # (seen in Czech in a run of the old build) - both languages are matched (ASCII patterns only)
    foreach ($pl in @(@('ftp', '* FTP.'), @('filecomp', '*comparison of two*|*porovn*dvou*'))) {
        $tag = $pl[0]
        # select the plug-in: Home, then Down until the description line names it
        [void][Cap416]::Send($lv, 0x0100, [IntPtr]0x24, [IntPtr]1); [void][Cap416]::Send($lv, 0x0101, [IntPtr]0x24, [IntPtr]0xC0000001)
        $found = $false
        for ($i = 0; $i -lt 30; $i++) {
            Start-Sleep -Milliseconds 150
            $dt = [Drv098f]::Txt($desc)
            if (@($pl[1].Split('|') | Where-Object { $dt -like $_ }).Count) { $found = $true; break }
            [void][Cap416]::Send($lv, 0x0100, [IntPtr]0x28, [IntPtr]1); [void][Cap416]::Send($lv, 0x0101, [IntPtr]0x28, [IntPtr]0xC0000001)
        }
        if (-not $found) { Row $Theme ("PV-SHEET-{0}" -f $tag) 'FAIL' ("the plug-in was not found in the list (description '{0}')" -f (Tail ([Drv098f]::Txt($desc)) 40)); continue }
        $known = Get-Tops $Id
        Post-Cmd $pm 2606   # IDB_PLUGINCONFIG
        $sh = Wait-NewWin $Id $known 15
        if ($sh -eq [IntPtr]::Zero) { Row $Theme ("PV-SHEET-{0}" -f $tag) 'FAIL' 'the configuration did not open'; continue }
        Start-Sleep -Milliseconds 1500
        Out ("  {0} sheet: {1}" -f $tag, (Tail ([Drv098f]::Txt($sh)) 60))
        # centred over its owner (the Plugins Manager): the centres at most 2 px apart
        $own = [Px511]::GetWindow($sh, 4); $a = Rect-Of $sh; $o = Rect-Of $own
        $dx = [Math]::Abs((($a.left + $a.right) - ($o.left + $o.right)) / 2.0); $dy = [Math]::Abs((($a.top + $a.bottom) - ($o.top + $o.bottom)) / 2.0)
        Row $Theme ("SHEET-CENTRED-{0}" -f $tag) (V ($dx -le 2 -and $dy -le 2)) ("centre offset from the owner [{0}] {1},{2} px" -f (Tail ([Drv098f]::Txt($own)) 30), $dx, $dy)
        $tab = @([Cap416]::Kids($sh) | Where-Object { [Cap416]::Cls($_) -eq 'SysTabControl32' }) | Select-Object -First 1
        $n = if ($tab) { ([Cap416]::Send($tab, 0x1304, [IntPtr]::Zero, [IntPtr]::Zero)).ToInt32() } else { 0 }   # TCM_GETITEMCOUNT
        $rows = if ($tab) { ([Cap416]::Send($tab, 0x132C, [IntPtr]::Zero, [IntPtr]::Zero)).ToInt32() } else { 0 }  # TCM_GETROWCOUNT
        Out ("  {0} sheet: {1} pages, {2} tab rows, tab style 0x{3:X}" -f $tag, $n, $rows, $(if ($tab) { [Px511]::Style($tab) } else { 0 }))
        for ($page = 0; $page -lt [Math]::Max(1, $n); $page++) {
            Out ("  {0} page {1} {2}: switching" -f $tag, $page, $Theme)
            [void][Cap416]::Send($sh, 0x0465, [IntPtr]$page, [IntPtr]::Zero); Start-Sleep -Milliseconds 700
            Out ("  {0} page {1} {2}: capturing" -f $tag, $page, $Theme)
            $blank = 0; $b = $null; $blocked = $false
            for ($try = 0; $try -lt 3; $try++) {
                if ($b) { $b.Dispose(); $b = $null }
                if (-not [Px511]::RepaintTimed($sh, 15000)) { $blocked = 'the repaint (RedrawWindow)'; break }
                Start-Sleep -Milliseconds 300
                $b = [Px511]::WholeTimed($sh, 15000)
                if ($null -eq $b) { $blocked = 'the capture (PrintWindow)'; break }
                Start-Sleep -Milliseconds 60
                $b2 = [Px511]::WholeTimed($sh, 15000)
                if ($null -ne $b2) { if ([Cap416]::Diff($b, $b2) -ne 0) { $b.Dispose(); $b = $b2 } else { $b2.Dispose() } }
                if (Measure-Sheet $b $sh ("{0}{1}" -f $tag, $page) $Theme -NoRow) { break }
                $blank++
            }
            $tabAlone = ''
            if (-not $blocked -and $blank -ge 3 -and $tab) {
                # diagnosis of a blank strip: the tab control captured alone, through its own print
                # path (PrintWindow 0: WM_PRINT) and as composed (2: PW_RENDERFULLCONTENT)
                foreach ($fl in @(0, 2)) {
                    $tr = Rect-Of $tab; $tw = $tr.right - $tr.left; $th = $tr.bottom - $tr.top
                    $tb = New-Object Drawing.Bitmap $tw, $th, ([Drawing.Imaging.PixelFormat]::Format32bppRgb)
                    $gg = [Drawing.Graphics]::FromImage($tb); $hdc = $gg.GetHdc(); [void][Px511]::PrintWindow($tab, $hdc, [uint32]$fl); $gg.ReleaseHdc($hdc); $gg.Dispose()
                    Save-Png $tb (Join-Path $CapDir ("dlg_{0}{1}_{2}_tabonly{3}.png" -f $tag, $page, $Theme, $fl))
                    $tp = [Px511]::Px($tb); $m = [Px511]::Mode($tp, $tw, 0, 0, $tw, [Math]::Min($th, 26)); $odd = 0
                    for ($y = 0; $y -lt [Math]::Min($th, 26); $y++) { for ($x = 0; $x -lt $tw; $x++) { if ($tp[$y * $tw + $x] -ne $m) { $odd++ } } }
                    $lt = ''; $lab = [Px511]::Light($tb, 150, 0, 0, $tw, [Math]::Min($th, 26), [int[]]@(), [ref]$lt)
                    Out ("  {0} page {1} {2}: tab control alone, PrintWindow {3}: strip colour #{4:X6}, other pixels {5}, label pixels {6}" -f $tag, $page, $Theme, $fl, $m, $odd, $lab)
                    # after5: on FTP page 4 the composed capture (2) was blank too, the print path (0) held the strip
                    if (-not $tabAlone -and $odd -ge 200 -and $lab -ge 40 -and ((Is-DarkColour $m) -or $Theme -ne 'DARK')) { $tabAlone = ("; the whole-window capture missed the strip 3 times - the tab control's own capture (PrintWindow {3}) holds it (dark #{0:X6}, label pixels {1}, other {2}): a capture artefact" -f $m, $lab, $odd, $fl) }
                    $tb.Dispose()
                }
            }
            if ($blocked) {
                Row $Theme ("PV-SHEET-{0}{1}" -f $tag, $page) 'NOT DRIVEN' ("{0} of this page blocked the probe for 15 s (the program stayed responding) - owed to a person" -f $blocked)
                continue
            }
            Save-Png $b (Join-Path $CapDir ("dlg_{0}{1}_{2}.png" -f $tag, $page, $Theme))
            Out ("  {0} page {1} {2}: measuring" -f $tag, $page, $Theme)
            Measure-Sheet $b $sh ("{0}{1}" -f $tag, $page) $Theme -Note ("; captures with a blank strip before this one {0}{1}" -f $blank, $tabAlone) -StripElsewhere:([bool]$tabAlone)
            Measure-DialogChrome $b $sh ("{0}{1}" -f $tag, $page) $Theme
            $b.Dispose()
        }
        Post-Cmd $sh 2; Start-Sleep -Milliseconds 800
        if ([Drv098f]::IsWindow($sh)) { Close-Win $sh; Start-Sleep -Milliseconds 600 }
    }
    Close-Win $pm; Start-Sleep -Milliseconds 600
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
    # a hot key field (511 verification round 2: blank in Dark - msctls_hotkey32 ignores
    # WM_PRINTCLIENT): its text must be there - light pixels in Dark, dark ones in Default
    foreach ($s in @([Cap416]::Kids($D))) {
        if ([Cap416]::Cls($s) -ne 'msctls_hotkey32' -or -not [Cap416]::IsWindowVisible($s)) { continue }
        if ($null -eq $px2) { $px2 = [Px511]::Px($Bmp) }
        $r = Win-Rel $D $s
        $j = Judge-HotKey $px2 $Bmp.Width $Bmp.Height $r $Theme 0.3
        # review round 3 (S1): a PrintWindow capture of this dialog can miss the hot key field's
        # paint (the field read back from the window DC) under load - this row is INFO, the rows of
        # Hot-Key-States below read the window's own surface and decide
        Row $Theme ("PV-HOTKEYPW-{0}" -f $Tag) 'INFO' ("PrintWindow capture, hot key field {0}: {1} (enabled {2})" -f ($r -join ','), $j.Text, (-not ([Px511]::Style($s) -band 0x08000000)))
    }
    if ($nr) { Row $Theme ("PV-DISRADIO-{0}" -f $Tag) $(if ($Theme -eq 'DARK') { V ($etch -eq 0 -and $flat -ge 20) } else { 'INFO' }) ("{0} disabled radio buttons: etched-colour pixels {1}, flat grey pixels {2}" -f $nr, $etch, $flat) }
}
# a hot key field in pixels 'px' (width W, height H) at the rectangle r: in Dark the field's most
# frequent colour must be dark, there must be text (>= 15 pixels lighter than 'inkLum'; 5 when
# disabled), and no pixel may be darker than the field (by its brightest channel or by luminance)
# or coloured (chroma > 40) - review round 2: a white box with black text passed on its light
# pixels; verification round 3: ClearType fringes kept as on white (#000066, #FFDB90 ...)
function Judge-HotKey($px2, [int]$W, [int]$H, $r, [string]$Theme, [double]$InkLum, [int]$MinInk = 15) {
    $ink = 0; $darker = 0; $hist = @{}; $all = New-Object Collections.Generic.List[int]
    for ($y = [Math]::Max(0, $r[1] + 2); $y -lt [Math]::Min($H, $r[3] - 2); $y++) {
        for ($x = [Math]::Max(0, $r[0] + 2); $x -lt [Math]::Min($W, $r[2] - 2); $x++) {
            $v = $px2[$y * $W + $x] -band 0xFFFFFF; $l = [Px511]::Lum($v); $all.Add($v)
            $hist[$v] = 1 + $(if ($hist.ContainsKey($v)) { $hist[$v] } else { 0 })
            if (($Theme -eq 'DARK' -and $l -gt $InkLum) -or ($Theme -ne 'DARK' -and $l -lt 0.2)) { $ink++ }
        }
    }
    $fieldC = 0; $fieldN = 0
    foreach ($k in $hist.Keys) { if ($hist[$k] -gt $fieldN) { $fieldN = $hist[$k]; $fieldC = $k } }
    $fmax = [Math]::Max(($fieldC -shr 16) -band 0xFF, [Math]::Max(($fieldC -shr 8) -band 0xFF, $fieldC -band 0xFF))
    $fl = [Px511]::Lum($fieldC)
    foreach ($v in $all) {
        $c0 = ($v -shr 16) -band 0xFF; $c1 = ($v -shr 8) -band 0xFF; $c2 = $v -band 0xFF
        $m = [Math]::Max($c0, [Math]::Max($c1, $c2)); $n = [Math]::Min($c0, [Math]::Min($c1, $c2))
        if ($m -lt $fmax - 16 -or [Px511]::Lum($v) -lt $fl - 0.005 -or ($m - $n) -gt 40) { $darker++ }
    }
    $ok = ($ink -ge $MinInk -and $fl -lt 0.3 -and $darker -eq 0)
    return @{ Ok = $ok; Text = ("field colour #{0:X6}, text pixels {1}, pixels darker than the field or coloured {2}" -f $fieldC, $ink, $darker) }
}
# a property sheet: the frame outside the tab control, the buttons and the page (light pixels), and
# the tab control outside the page (its most frequent colour - the tab strip and the body border)
function Measure-Sheet($Bmp, [IntPtr]$Sheet, [string]$Tag, [string]$Theme, [switch]$NoRow, [string]$Note = '', [switch]$StripElsewhere) {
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
        # the strip lies inside the capture and above the page (a page rectangle outside the
        # capture made the pixel loops below run for hours - 511 verification, File Comparator)
        $t[0] = [Math]::Max(0, $t[0]); $t[2] = [Math]::Min($Bmp.Width, $t[2]); $t[1] = [Math]::Max(0, $t[1])
        $g[1] = [Math]::Min([Math]::Min($Bmp.Height, $g[1]), $t[1] + 120)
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
    $ok = ($n -eq 0 -and $tab -and (Is-DarkColour $tabMode) -and (($labels -ge 40 -and $other -ge 200) -or $StripElsewhere))
    $present = ($labels -ge 40 -and $other -ge 200)
    if ($NoRow) { return $present }
    Row $Theme ("PV-SHEET-{0}" -f $Tag) $(if ($Theme -eq 'DARK') { V $ok } else { 'INFO' }) ("frame light pixels {0} [{1}]; tab strip colour #{2:X6}, label pixels {3}, pixels not of the strip colour {4}{5}" -f $n, $cols, $tabMode, $labels, $other, $Note)
}
# review round 3 (S2): the hot key field in its states - set by HKM_SETHOTKEY, a partial repaint,
# focused (caret), after a key, disabled, enabled again - each judged on the dialog's own surface;
# then the program's idle CPU and GDI objects (no repaint loop, no leak)
function Hot-Key-States([int]$Id, [IntPtr]$D, [string]$Theme) {
    $hk = @([Cap416]::Kids($D) | Where-Object { [Cap416]::Cls($_) -eq 'msctls_hotkey32' }) | Select-Object -First 1
    if (-not $hk) { Row $Theme 'PV-HOTKEY-STATES' 'FAIL' 'no hot key control in the Screen Capture dialog'; return }
    $proc = [Diagnostics.Process]::GetProcessById($Id)
    $gdi0 = [HkSurf511]::GetGuiResources($proc.Handle, 0)
    $old = [HkSurf511]::SendMessageW($hk, 0x0402, [IntPtr]::Zero, [IntPtr]::Zero)   # HKM_GETHOTKEY
    $steps = @(
        @{ Tag = 'idle'; Do = { } },
        @{ Tag = 'set'; Do = { [void][HkSurf511]::SendMessageW($hk, 0x0401, [IntPtr]0x0351, [IntPtr]::Zero) } },   # Ctrl+Shift+Q
        @{ Tag = 'partial'; Do = { $rc = New-Object HkSurf511+RECT; $rc.right = 12; $rc.bottom = 6; [void][HkSurf511]::RedrawWindow($hk, [ref]$rc, [IntPtr]::Zero, 0x0105) } },
        @{ Tag = 'focus'; Do = { [void][HkSurf511]::PostMessageW($D, 0x0028, $hk, [IntPtr]1) } },   # WM_NEXTDLGCTL
        @{ Tag = 'key'; Do = { [void][HkSurf511]::PostMessageW($hk, 0x0100, [IntPtr]0x5A, [IntPtr]0x002C0001); Start-Sleep -Milliseconds 100; [void][HkSurf511]::PostMessageW($hk, 0x0101, [IntPtr]0x5A, [IntPtr]([long]0xC02C0001)) } },
        @{ Tag = 'disabled'; Do = { [void][HkSurf511]::EnableWindow($hk, $false) } },
        @{ Tag = 'enabled'; Do = { [void][HkSurf511]::EnableWindow($hk, $true) } }
    )
    foreach ($st in $steps) {
        & $st.Do
        Start-Sleep -Milliseconds 600
        $b = [HkSurf511]::Surface($D)
        Save-Png $b (Join-Path $CapDir ("hotkey_{0}_{1}.png" -f $st.Tag, $Theme))
        $px = [Px511]::Px($b); $r = Win-Rel $D $hk
        $dis = ($st.Tag -eq 'disabled')
        $j = Judge-HotKey $px $b.Width $b.Height $r $Theme $(if ($dis) { 0.1 } else { 0.3 }) $(if ($dis) { 5 } else { 15 })
        $b.Dispose()
        Row $Theme ("PV-HOTKEY-{0}" -f $st.Tag) $(if ($Theme -eq 'DARK') { V $j.Ok } else { 'INFO' }) ("hot key field ({0}, read from the window's surface): {1}" -f $st.Tag, $j.Text)
    }
    [void][HkSurf511]::SendMessageW($hk, 0x0401, $old, [IntPtr]::Zero)   # the dialog is cancelled anyway
    $proc.Refresh(); $c0 = $proc.TotalProcessorTime.TotalMilliseconds; Start-Sleep -Seconds 3; $proc.Refresh(); $c1 = $proc.TotalProcessorTime.TotalMilliseconds
    $gdi1 = [HkSurf511]::GetGuiResources($proc.Handle, 0)
    Row $Theme 'PV-HOTKEY-IDLE' $(if ($Theme -eq 'DARK') { V (($c1 - $c0) -lt 500 -and $gdi1 -le $gdi0 + 5) } else { 'INFO' }) ("after the states: program CPU {0:0} ms in 3 s idle, GDI objects {1} -> {2}" -f ($c1 - $c0), $gdi0, $gdi1)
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
    if ($Tag -eq 'capture') { Hot-Key-States $Id $d $Theme }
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
        # ---- across the program (decision 2): the panels' context menus, Code Viewer's menus
        if (-not $Only -or $Only -match 'across') { Run-Across $id $t }
        # the plug-in sheets run last (in finally below): File Comparator's Colors page blocks a
        # repaint or capture in Dark - also at HEAD0 - and the program is not usable for the probe after it
        if ($Only -and $Only -notmatch 'pv|dlg') { return }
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
    finally {
        if (-not $Only -or $Only -match 'sheets') {
            try { Run-PluginSheets $id $t }
            catch { Row $t 'SHEETS' 'FAIL' ("the plug-in sheets failed: {0} @ {1}" -f $_.Exception.Message, $_.ScriptStackTrace) }
        }
        Stop-Tc $id
    }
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
    [IO.File]::WriteAllText((Join-Path $Left 'code.cpp'), "// fixture`r`nint main()`r`n{`r`n    return 0;`r`n}`r`n", (New-Object Text.ASCIIEncoding))
    Set-Config
    # review round 2 (S3): -IconSet 1 runs the menus with the Classic icon set
    & reg.exe add $CfgKey /v 'Toolbar Icon Set' /t REG_DWORD /d $IconSet /f | Out-Null
    Out ("pvdark511_probe {0} on {1}; OS {2}" -f $Label, $Exe, [Environment]::OSVersion.Version)
    # a failure in one theme is a FAIL row of that theme; the other theme still runs
    try { Run-Theme 1 } catch { Row 'DARK' 'THEME-RUN' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    Guard-Mine
    try { Run-Theme 0 } catch { Row 'DEFAULT' 'THEME-RUN' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    if ($Label -notmatch '^before' -and -not $Only) { Run-Live }
    if ($Label -notmatch '^before' -and -not $Only -and (Test-Path $BeforeDir)) {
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
