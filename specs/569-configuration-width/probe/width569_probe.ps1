<#
.SYNOPSIS
    Feature 569: the Configuration window can be made wider; the icons of the page Confirmations have no black square.
.DESCRIPTION
    The portable edition (settings of its own, lib550.ps1) on the hidden desktop. Every page is measured at the smallest size, made
    wider and higher, and made small again: what reaches the right side reaches it again, no two controls run into each other, and the
    small layout comes back exactly. Then the borders, the smallest size, another scaling, and the size after a restart.
    -Paint '3 6 8' = also compares what these pages painted by themselves with a whole repaint.
    -Edit = also sizes the window while an editor is open in a list.
    The window is sized by SetWindowPos; a drag with the real mouse is NOT DRIVEN.
.EXAMPLE
    powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc569\log.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\569-configuration-width\probe\width569_probe.ps1 -Exe <...>_portable\tandemcommander.exe -OutDir %TEMP%\tc569\out -Data %TEMP%\tc569\data"
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir,
      [Parameter(Mandatory = $true)][string]$Data, [string]$Runs = 'Dark:english,Default:english,Dark:czech,Default:german,Dark:russian',
      [string]$Paint = '', [switch]$Edit)
. (Join-Path $PSScriptRoot '..\..\550-dark-calmer-panel\probe\lib550.ps1')
$Data = [IO.Path]::GetFullPath($Data); $StartDir = "$Data\other"
if (Test-Path -LiteralPath $Data) { Write-Output 'NOT RUN: -Data must be a new folder'; exit 3 }
if (-not ('P569' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public static class P569
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int l, t, r, b; }
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint ms, out IntPtr r);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern int MapWindowPoints(IntPtr f, IntPtr t, ref RECT r, int n);
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int cx, int cy, uint f);
    [DllImport("user32.dll")] static extern IntPtr GetWindow(IntPtr h, uint c);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern int GetWindowLongW(IntPtr h, int i);
    [DllImport("user32.dll")] static extern int GetDlgCtrlID(IntPtr h);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    public static IntPtr Send(IntPtr h, uint m, long w, long l) { IntPtr r; SendMessageTimeoutW(h, m, (IntPtr)w, (IntPtr)l, 0, 15000, out r); return r; }
    public static RECT Rect(IntPtr h) { RECT r; GetWindowRect(h, out r); return r; }
    public static void Size(IntPtr h, int cx, int cy) { SetWindowPos(h, IntPtr.Zero, 0, 0, cx, cy, 0x0016); Send(h, 0, 0, 0); }
    public static List<IntPtr> Items(IntPtr tree) { var o = new List<IntPtr>(); Walk(tree, Send(tree, 0x110A, 0, 0), o); return o; }
    static void Walk(IntPtr tree, IntPtr it, List<IntPtr> o)
    {
        for (; it != IntPtr.Zero; it = Send(tree, 0x110A, 1, (long)it)) { o.Add(it); Send(tree, 0x1102, 2, (long)it); Walk(tree, Send(tree, 0x110A, 4, (long)it), o); }
    }
    // HTRIGHT and the like for a point of the window's edge
    public static int Hit(IntPtr h, int x, int y) { return (int)Send(h, 0x0084, 0, (y << 16) | (x & 0xffff)); }
    public class Ctl { public IntPtr H; public int Id; public string Kind; public RECT R; public override string ToString() { return Id + " " + Kind; } }
    public static List<Ctl> Page(IntPtr page)
    {
        var o = new List<Ctl>();
        for (IntPtr c = GetWindow(page, 5); c != IntPtr.Zero; c = GetWindow(c, 2))
        {
            if (!IsWindowVisible(c)) continue;
            var s = new StringBuilder(100); GetClassNameW(c, s, 100);
            int st = GetWindowLongW(c, -16); string k = s.ToString();
            if (k == "Button") k = (st & 15) == 7 ? "Group" : (st & 15) <= 1 || (st & 15) == 11 ? "Push" : "Check";
            if (k == "Static" && (st & 31) == 16) k = "Line";
            RECT r = Rect(c); MapWindowPoints(IntPtr.Zero, page, ref r, 2);
            o.Add(new Ctl { H = c, Id = GetDlgCtrlID(c), Kind = k, R = r });
        }
        return o;
    }
    static bool Grows(string k) { return k == "Edit" || k == "ComboBox" || k == "ListBox" || k == "SysListView32" || k == "SysTreeView32" || k == "Group" || k == "Line"; }
    // what is wrong on the page after it became wider: 'a' and 'b' = the same controls before and after
    public static List<string> Compare(List<Ctl> a, List<Ctl> b, int wa, int wb, int near)
    {
        var e = new List<string>();
        if (a.Count != b.Count) { e.Add("another number of controls"); return e; }
        for (int i = 0; i < a.Count; i++)
        {
            if (Grows(a[i].Kind) && a[i].R.r >= wa - near && wb - b[i].R.r != wa - a[i].R.r) e.Add(a[i] + ": the distance to the right side " + (wa - a[i].R.r) + " -> " + (wb - b[i].R.r));
            for (int j = 0; j < a.Count; j++)
            {
                if (i == j || a[i].Kind == "Group" || a[j].Kind == "Group" || a[i].Kind == "msctls_updown32" || a[j].Kind == "msctls_updown32") continue;
                if (a[i].R.t >= a[j].R.b || a[j].R.t >= a[i].R.b || a[i].R.l >= a[j].R.l) continue;
                if (b[j].R.l - b[i].R.r < Math.Min(a[j].R.l - a[i].R.r, 2)) e.Add(a[i] + " runs into " + a[j]);
            }
        }
        return e;
    }
    public static int Differ(List<Ctl> a, List<Ctl> b)
    {
        int n = 0; for (int i = 0; i < a.Count; i++) if (!a[i].R.Equals(b[i].R)) n++;
        return a.Count == b.Count ? n : -1;
    }
    public static bool HScroll(IntPtr h) { return (GetWindowLongW(h, -16) & 0x00100000) != 0; }
    // pixels that differ between what the window painted by itself and a whole repaint
    public static int Stale(System.Drawing.Bitmap a, System.Drawing.Bitmap b, out string where)
    {
        int n = 0, l = 99999, t = 99999, r = -1, m = -1; where = "";
        if (a == null || b == null || a.Size != b.Size) { where = "no picture"; return -1; }
        for (int y = 40; y < a.Height - 10; y++) for (int x = 10; x < a.Width - 10; x++)
            if (a.GetPixel(x, y) != b.GetPixel(x, y)) { n++; l = Math.Min(l, x); t = Math.Min(t, y); r = Math.Max(r, x); m = Math.Max(m, y); }
        if (n > 0) where = l + "," + t + "-" + r + "," + m;
        return n;
    }
    // the background of the tree, then the corners of the icons of both groups (16 px, rows 0 and 14)
    public static string Corners(string file)
    {
        using (var b = new System.Drawing.Bitmap(file))
        {
            string s = b.GetPixel(1, 1).Name;
            foreach (int y in new int[] { 0, 224 }) s += " " + b.GetPixel(3, y).Name + " " + b.GetPixel(18, y).Name + " " + b.GetPixel(3, y + 1).Name;
            return s + " " + b.GetPixel(3, 239).Name + " " + b.GetPixel(18, 239).Name + "|" + b.GetPixel(10, 12).Name + " " + b.GetPixel(6, 232).Name;
        }
    }
}
'@
}
$script:passes = 0; $script:fails = 0
function Check([string]$Name, [bool]$Ok, [string]$Facts) { if ($Ok) { $script:passes++ } else { $script:fails++ }; Out ('{0}  {1}: {2}' -f $(if ($Ok) { 'PASS' } else { 'FAIL' }), $Name, $Facts) }
function Open-Config([int]$Id) {
    $known = Get-Tops $Id; Post-Cmd (Get-Main $Id) 686
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 15) {
        Start-Sleep -Milliseconds 200
        $n = @(Get-Tops $Id | Where-Object { $known -notcontains $_ -and [Drv098f]::Cls($_) -eq '#32770' })
        if ($n.Count) { Start-Sleep -Milliseconds 500; return $n[0] }
    }
    throw 'Configuration did not open'
}
function Child([IntPtr]$Dlg, [string]$Class) { @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::Cls($_) -eq $Class -and [Drv098f]::GetParent($_) -eq $Dlg -and [Drv098f]::IsWindowVisible($_) })[0] }
# what stayed on the window after a change of its size (the frame of the window is left out)
function Get-Stale([IntPtr]$Dlg, [string]$Name) {
    Start-Sleep -Milliseconds 150; [void][P569]::Send($Dlg, 0, 0, 0)
    $s = [TcProbeCapture]::Surface($Dlg); $where = ''
    # PrintWindow can catch a long list in the middle of its painting: the whole repaint is asked for again
    for ($try = 0; $try -lt 6; $try++) {
        $w = [TcProbeCapture]::Window($Dlg); $n = [P569]::Stale($s, $w, [ref]$where)
        if ($n -eq 0 -or $try -eq 5) { break }
        if ($w) { $w.Dispose() }; Start-Sleep -Milliseconds 200
    }
    if ($n) { if ($s) { $s.Save("$OutDir\stale_${Name}_painted.png") }; if ($w) { $w.Save("$OutDir\stale_${Name}_whole.png") } }
    if ($s) { $s.Dispose() }; if ($w) { $w.Dispose() }
    if ($n) { return "${Name}: $n px at $where" }
}
function Get-Wide($R) { $R.r - $R.l }
function Get-High($R) { $R.b - $R.t }
try {
    [void][IO.Directory]::CreateDirectory("$Data\other")
    Make-Master
    foreach ($run in $Runs.Split(',')) {
        $theme, $lang = $run.Split(':'); $n = "$theme $lang"
        $Id = Start-With @{ 'Theme Mode' = ('dword:0000000' + [int]($theme -eq 'Dark')); 'Language' = "`"$lang.slg`"" } "$Data\other"
        try {
            $dlg = Open-Config $Id; $tree = Child $dlg 'SysTreeView32'
            $min = [P569]::Rect($dlg); $mw = Get-Wide $min; $mh = Get-High $min; $items = [P569]::Items($tree)
            $bad = @(); $back = @(); $scroll = @(); $pages = 0
            for ($i = 0; $i -lt $items.Count; $i++) {
                [void][P569]::Send($tree, 0x110B, 9, [long]$items[$i]); Start-Sleep -Milliseconds 60
                $page = Child $dlg '#32770'; $pages++
                $a = [P569]::Page($page); $wa = Get-Wide ([P569]::Rect($page))
                [P569]::Size($dlg, $mw + 361, $mh + 90)
                $b = [P569]::Page($page); $wb = Get-Wide ([P569]::Rect($page))
                if ($wb - $wa -ne 361) { $bad += "page ${i}: wider by $($wb - $wa)" }
                foreach ($e in [P569]::Compare($a, $b, $wa, $wb, 25)) { $bad += "page ${i}: $e" }
                foreach ($c in $b) { if ($c.Kind -eq 'SysListView32' -and [P569]::HScroll($c.H)) { $scroll += "page $i list $($c.Id)" } }
                Shoot $dlg ('{0}_{1}_{2:00}' -f $theme, $lang, $i) 'Window'
                [P569]::Size($dlg, $mw, $mh)
                $d = [P569]::Differ($a, [P569]::Page($page)); if ($d) { $back += "page ${i}: $d" }
            }
            Check "$n, wider and higher, $pages pages" ($pages -ge 29 -and $bad.Count -eq 0) ($(if ($bad.Count) { $bad -join '; ' } else { 'fields, lists and frames reach the right side, nothing runs into another' }))
            Check "$n, small again" ($back.Count -eq 0) ($(if ($back.Count) { $back -join '; ' } else { 'every control is where it was' }))
            Check "$n, lists at the greater width" ($scroll.Count -eq 0) ($(if ($scroll.Count) { 'scrolled sideways: ' + ($scroll -join '; ') } else { 'no horizontal scroll bar' }))
            if ($Paint) {
                $stale = @()
                foreach ($i in $Paint.Split(' ')) {
                    [void][P569]::Send($tree, 0x110B, 9, [long]$items[[int]$i]); Start-Sleep -Milliseconds 200
                    foreach ($step in 1..4) { [P569]::Size($dlg, $mw + 90 * $step, $mh + 20 * $step) }
                    $stale += Get-Stale $dlg "${theme}_${i}_wider"
                    foreach ($step in 3..0) { [P569]::Size($dlg, $mw + 90 * $step, $mh + 20 * $step) }
                    $stale += Get-Stale $dlg "${theme}_${i}_smaller"
                }
                $stale = @($stale | Where-Object { $_ })
                Check "$n, painted by itself after four steps wider and smaller" ($stale.Count -eq 0) ($(if ($stale.Count) { $stale -join '; ' } else { "the same as a whole repaint, pages $Paint" }))
            }
            if ($Edit) {
                # an editor open in a list: Hot Paths on a row below the design bottom, Editors in the first row
                foreach ($case in @(16, 'SysListView32', 'Hot Paths'), @(23, 'ListBox', 'Editors')) {
                    [P569]::Size($dlg, $mw, $mh)
                    [void][P569]::Send($tree, 0x110B, 9, [long]$items[$case[0]]); Start-Sleep -Milliseconds 200
                    $page = Child $dlg '#32770'; $list = Child $page $case[1]; $a = [P569]::Page($page); $wa = Get-Wide ([P569]::Rect($page))
                    [P569]::Size($dlg, $mw, $mh + 260)
                    [void][P569]::Send($page, 0x0028, [long]$list, 1)
                    if ($case[1] -eq 'ListBox') { [void][P569]::Send($list, 0x0100, 0x71, 1) } else { [void][P569]::Send($list, 0x1076, 25, 0) }
                    Start-Sleep -Milliseconds 200
                    $ed = @([Drv098f]::Kids($list) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' })[0]
                    if (-not $ed) { Check "$n, $($case[2]), an editor open in the list" $false 'the editor did not open'; continue }
                    if ($case[1] -ne 'ListBox') { [void][Drv098f]::SetText($ed, 'typed569', 5000) }
                    [P569]::Size($dlg, $mw + 240, $mh + 260)
                    $b = [P569]::Page($page); $wb = Get-Wide ([P569]::Rect($page)); $e = @([P569]::Compare($a, $b, $wa, $wb, 25))
                    $gap = ([P569]::Rect($list)).r - ([P569]::Rect($ed)).r
                    $open = [Drv098f]::IsWindow($ed)
                    if ($case[1] -eq 'ListBox') { $ok = $open -and $gap -lt 30; $facts = "open $open, the editor ends $gap px before the list" }
                    else {
                        # a list view ends the editing itself when it gets another width; what was typed must stay
                        $name = @([Drv098f]::Kids($page) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 376 })[0]
                        $got = [Drv098f]::GetText($name, 5000); $ok = $open -or $got -eq 'typed569'; $facts = "open $open, the name of the row is '$got'"
                        [void][Drv098f]::SetText($name, '', 5000) # a name without a path keeps the page
                    }
                    Check "$n, $($case[2]), an editor open in the list" ($ok -and $e.Count -eq 0) ("$facts; " + ($e -join '; '))
                    [P569]::Size($dlg, $mw, $mh)
                    if ($open) { [void][P569]::Send($ed, 0x0100, 0x1B, 1) }
                }
            }
            # the page Confirmations: the icons of the two groups
            [void][P569]::Send($tree, 0x110B, 9, [long]$items[10]); Start-Sleep -Milliseconds 400
            $page = Child $dlg '#32770'; $ct = Child $page 'SysTreeView32'
            Shoot $ct ("icons_${theme}_$lang") 'Client'
            $corners, $inside = [P569]::Corners("$OutDir\icons_${theme}_$lang.png").Split('|')
            $ground = $corners.Split(' ')[0]
            Check "$n, the icons of Confirmations" (@($corners.Split(' ') | Select-Object -Unique).Count -eq 1 -and $inside -notmatch $ground) "background and corners $corners; inside the icons $inside"
            if ($run -eq $Runs.Split(',')[0]) {
                $r = [P569]::Rect($dlg); $y = [int](($r.t + $r.b) / 2)
                $hits = @([P569]::Hit($dlg, $r.l + 2, $y), [P569]::Hit($dlg, $r.r - 3, $y), [P569]::Hit($dlg, $r.r - 3, $r.b - 3), [P569]::Hit($dlg, [int](($r.l + $r.r) / 2), $r.b - 3))
                Check "$n, borders" (($hits -join ' ') -eq '10 11 17 15') ("left, right, corner, bottom: " + ($hits -join ' ') + ' (10 11 17 15 = all can be dragged)')
                [P569]::Size($dlg, 200, 200); $r = [P569]::Rect($dlg)
                Check "$n, the smallest size" ((Get-Wide $r) -eq $mw -and (Get-High $r) -eq $mh) ("asked for 200x200, is {0}x{1}, the smallest {2}x{3}" -f (Get-Wide $r), (Get-High $r), $mw, $mh)
                [P569]::Size($dlg, $mw + 240, $mh + 60)
                [void][Drv098f]::PostMessageW($dlg, 0x0111, [IntPtr]2, [IntPtr]::Zero); Start-Sleep -Milliseconds 600
                $dlg = Open-Config $Id; $r = [P569]::Rect($dlg)
                Check "$n, opened again" ((Get-Wide $r) -eq $mw + 240 -and (Get-High $r) -eq $mh + 60) ("{0}x{1}, left at {2}x{3}" -f (Get-Wide $r), (Get-High $r), ($mw + 240), ($mh + 60))
                # another scaling and back: the page keeps its distances
                $tree = Child $dlg 'SysTreeView32'; $items = [P569]::Items($tree)
                [void][P569]::Send($tree, 0x110B, 9, [long]$items[15]); Start-Sleep -Milliseconds 300
                $page = Child $dlg '#32770'; $a = [P569]::Page($page); $wa = Get-Wide ([P569]::Rect($page))
                [void][P550]::Dpi($dlg, 144, [int](1.5 * (Get-Wide $r)), [int](1.5 * (Get-High $r))); Start-Sleep -Milliseconds 700
                $b = [P569]::Page($page); $wb = Get-Wide ([P569]::Rect($page)); $worst = 0
                for ($k = 0; $k -lt $a.Count; $k++) { $worst = [Math]::Max($worst, [Math]::Min([Math]::Abs(1.5 * $a[$k].R.r - $b[$k].R.r), [Math]::Abs(1.5 * ($wa - $a[$k].R.r) - ($wb - $b[$k].R.r)))) }
                Check "$n, 96 -> 144 DPI, User Menu" ($worst -le 4) ("page {0} -> {1}, a right edge is off by at most {2}" -f $wa, $wb, $worst)
                Shoot $dlg 'dpi144' 'Window'
                [void][P550]::Dpi($dlg, 96, (Get-Wide $r), (Get-High $r)); Start-Sleep -Milliseconds 700
                [void][Drv098f]::PostMessageW($dlg, 0x0111, [IntPtr]2, [IntPtr]::Zero); Start-Sleep -Milliseconds 600
                Stop-P $Id
                $saved = [regex]::Match([IO.File]::ReadAllText($Reg), '"Configuration Width"=dword:(\w+)').Groups[1].Value
                $Id = Start-Tc "$Data\other"; [void](Serve $Id 6)
                $dlg = Open-Config $Id; $r = [P569]::Rect($dlg)
                Check "$n, after a restart" ([Math]::Abs((Get-Wide $r) - $mw - 240) -le 1) ("stored 0x$saved, the window is {0} wide, was {1}" -f (Get-Wide $r), ($mw + 240))
            }
            [void][Drv098f]::PostMessageW($dlg, 0x0111, [IntPtr]2, [IntPtr]::Zero); Start-Sleep -Milliseconds 500
        }
        finally { Stop-P $Id }
    }
}
catch { $script:fails++; Out ('FAIL  the probe itself: ' + $_ + ' ' + $_.ScriptStackTrace) }
finally { Remove-Item -LiteralPath $Data -Recurse -Force -ErrorAction SilentlyContinue }
Out ("== {0} PASS / {1} FAIL" -f $script:passes, $script:fails)
exit [int]($script:fails -gt 0)
