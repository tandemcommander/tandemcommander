<#
.SYNOPSIS
    Feature 536 probe: per-monitor DPI awareness of the program's own windows.
.DESCRIPTION
    Rows per window (MAIN, FIND, VIEW = internal viewer):
      AWARE     the window's DPI awareness is per monitor (2); the process default stays system (1),
                so a plug-in thread that knows nothing about DPI is still scaled by Windows
      TO144     WM_DPICHANGED 144 with a rectangle: the window takes it and its bars grow
      TO192     the same, 192
      BACK      WM_DPICHANGED 96 with the first rectangle: every child is where it was (exactly)
      BACK2     the same from 192, one pixel of rounding allowed
      ICONS     the icon column of the panel after a change is the one after a manual refresh
      SELECT    (VIEW) the selected text and the place in the file survive a change there and back
      HEADER    (CONF) the button strip above a list keeps its buttons at the right end, icons grow
    START SAME  the graphics made for 144 (TC_PROBE_DPI_START), the window opened at 96: as a plain start
    STORE BASE  the band and column widths stored at 144 are those stored at 96
    The machine has one 96-DPI monitor, so the message is sent by the probe. Windows itself scales the
    caption, menus and standard dialog controls only on a real change: a person's check.
    -Shots <folder>: PrintWindow images (never committed: they show folder names).
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Exe, [string]$Label, [string]$Shots, [switch]$Dark, [string]$OutFile)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
Add-Type -AssemblyName System.Drawing
if (-not ('DpiMain' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Text;
using System.Collections.Generic;
using System.Runtime.InteropServices;
public static class DpiMain
{
    [DllImport("kernel32.dll", SetLastError = true)] public static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
    [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll", SetLastError = true)] public static extern IntPtr VirtualAllocEx(IntPtr p, IntPtr a, UIntPtr size, uint type, uint protect);
    [DllImport("kernel32.dll")] public static extern bool VirtualFreeEx(IntPtr p, IntPtr a, UIntPtr size, uint type);
    [DllImport("kernel32.dll", SetLastError = true)] public static extern bool WriteProcessMemory(IntPtr p, IntPtr a, int[] data, UIntPtr size, out UIntPtr written);
    [DllImport("user32.dll")] public static extern IntPtr GetDpiAwarenessContextForProcess(IntPtr h);
    [DllImport("user32.dll")] public static extern int GetAwarenessFromDpiAwarenessContext(IntPtr c);
    [DllImport("user32.dll")] public static extern IntPtr GetWindowDpiAwarenessContext(IntPtr w);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr w, out RECT r);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr w, out RECT r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr w, ref POINT p);
    [DllImport("user32.dll")] public static extern bool GetMenuBarInfo(IntPtr w, int obj, int item, ref MENUBARINFO mbi);
    [StructLayout(LayoutKind.Sequential)] public struct MENUBARINFO { public int cbSize; public RECT rcBar; public IntPtr hMenu; public IntPtr hwndMenu; public int flags; }
    [DllImport("user32.dll")] public static extern IntPtr GetMenu(IntPtr w);
    [DllImport("user32.dll")] public static extern int GetMenuItemCount(IntPtr m);
    [DllImport("user32.dll")] public static extern uint GetMenuState(IntPtr m, uint pos, uint flags);
    // owner-drawn items of the menu bar (the viewers' dark menus, feature 037) and all items
    [StructLayout(LayoutKind.Sequential)] public struct MENUITEMINFOW { public int cbSize; public uint fMask, fType, fState, wID; public IntPtr hSubMenu, hbmpChecked, hbmpUnchecked, dwItemData, dwTypeData; public uint cch; public IntPtr hbmpItem; }
    [DllImport("user32.dll")] public static extern bool GetMenuItemInfoW(IntPtr m, uint item, bool byPos, ref MENUITEMINFOW mii);
    // MIIM_FTYPE 0x100, MFT_OWNERDRAW 0x100 (GetMenuState packs a popup's item count into the same bits)
    public static string OwnerDrawn(IntPtr w) { IntPtr m = GetMenu(w); int n = GetMenuItemCount(m), o = 0; for (int i = 0; i < n; i++) { var mi = new MENUITEMINFOW(); mi.cbSize = Marshal.SizeOf(typeof(MENUITEMINFOW)); mi.fMask = 0x100; if (GetMenuItemInfoW(m, (uint)i, true, ref mi) && (mi.fType & 0x100) != 0) o++; } return o + " of " + n; }
    public static int MenuBarHeight(IntPtr w) { var m = new MENUBARINFO(); m.cbSize = Marshal.SizeOf(typeof(MENUBARINFO)); if (!GetMenuBarInfo(w, unchecked((int)0xFFFFFFFD), 0, ref m)) return -1; return m.rcBar.B - m.rcBar.T; }
    [DllImport("user32.dll", SetLastError = true)] public static extern IntPtr SendMessageTimeoutW(IntPtr w, uint m, IntPtr wp, IntPtr lp, uint flags, uint ms, out IntPtr res);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
    public static int ProcAware(uint pid)
    {
        IntPtr h = OpenProcess(0x1000, false, pid);
        if (h == IntPtr.Zero) return -1;
        try { return GetAwarenessFromDpiAwarenessContext(GetDpiAwarenessContextForProcess(h)); } finally { CloseHandle(h); }
    }
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr w, IntPtr dc, uint flags);
    [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr w);
    public static void Shot(IntPtr w, string file)
    {
        RECT r; GetWindowRect(w, out r);
        using (var b = new System.Drawing.Bitmap(Math.Max(1, r.R - r.L), Math.Max(1, r.B - r.T)))
        {
            using (var g = System.Drawing.Graphics.FromImage(b)) { IntPtr dc = g.GetHdc(); PrintWindow(w, dc, 2); g.ReleaseHdc(dc); }
            b.Save(file, System.Drawing.Imaging.ImageFormat.Png);
        }
    }
    [DllImport("user32.dll")] public static extern IntPtr GetParent(IntPtr w);
    // the pixels of a part of a window (screen rectangle)
    public static int[] Pixels(IntPtr w, RECT p)
    {
        RECT r = Win(w); int cx = p.R - p.L, cy = p.B - p.T; var o = new int[Math.Max(0, cx * cy)];
        using (var b = new System.Drawing.Bitmap(Math.Max(1, r.R - r.L), Math.Max(1, r.B - r.T)))
        {
            using (var g = System.Drawing.Graphics.FromImage(b)) { IntPtr dc = g.GetHdc(); PrintWindow(w, dc, 2); g.ReleaseHdc(dc); }
            for (int y = 0; y < cy; y++) for (int x = 0; x < cx; x++) o[y * cx + x] = b.GetPixel(p.L - r.L + x, p.T - r.T + y).ToArgb();
        }
        return o;
    }
    public static int Differ(int[] a, int[] b) { if (a.Length != b.Length) return -1; int n = 0; for (int i = 0; i < a.Length; i++) if (a[i] != b[i]) n++; return n; }
    public static int Colours(int[] a) { return new HashSet<int>(a).Count; }
    // the distance of two lines of text (the internal viewer): rows with ink in the left part of the client area
    public static double Pitch(IntPtr w)
    {
        RECT c = Client(w); RECT r = Win(w); POINT o = Origin(w); int cw = Math.Min(c.R, 200);
        using (var b = new System.Drawing.Bitmap(Math.Max(1, r.R - r.L), Math.Max(1, r.B - r.T)))
        {
            using (var g = System.Drawing.Graphics.FromImage(b)) { IntPtr dc = g.GetHdc(); PrintWindow(w, dc, 2); g.ReleaseHdc(dc); }
            int x0 = o.X - r.L, y0 = o.Y - r.T, first = -1, last = -1, n = 0; bool was = true;
            int bg = b.GetPixel(x0 + 1, y0 + c.B - 1).ToArgb();
            for (int y = 0; y < c.B; y++)
            {
                bool ink = false;
                for (int x = 1; x < cw && !ink; x++) ink = b.GetPixel(x0 + x, y0 + y).ToArgb() != bg;
                if (ink && !was) { if (first < 0) first = y; last = y; n++; }
                was = ink;
            }
            return n > 1 ? Math.Round((double)(last - first) / (n - 1), 2) : 0;
        }
    }
    public static int WinAware(IntPtr w) { return GetAwarenessFromDpiAwarenessContext(GetWindowDpiAwarenessContext(w)); }
    public static RECT Win(IntPtr w) { RECT r; GetWindowRect(w, out r); return r; }
    public static RECT Client(IntPtr w) { RECT r; GetClientRect(w, out r); return r; }
    public static POINT Origin(IntPtr w) { var p = new POINT(); ClientToScreen(w, ref p); return p; }
    // WM_DPICHANGED with lParam = a RECT: Windows marshals this message across processes (a pointer
    // into the program's memory is refused), so the rectangle lives in this process, pinned.
    public static string SendDpiChanged(IntPtr w, uint pid, int dpi, RECT r)
    {
        int[] data = new int[] { r.L, r.T, r.R, r.B };
        GCHandle g = GCHandle.Alloc(data, GCHandleType.Pinned);
        try
        {
            IntPtr lr;
            if (SendMessageTimeoutW(w, 0x02E0, (IntPtr)((dpi << 16) | dpi), g.AddrOfPinnedObject(), 0x0002, 10000, out lr) == IntPtr.Zero)
                return "SendMessageTimeout error " + Marshal.GetLastWin32Error();
            return "ok";
        }
        finally { g.Free(); }
    }
}
'@
}
$Root = $TempRoot + '\tc536'
$StartDir = $Root + '\start'
$Files = $Root + '\files'
function RectS($r) { return ('({0},{1})-({2},{3})' -f $r.L, $r.T, $r.R, $r.B) }
# every visible child: class, id, place in the client area
function Geo([IntPtr]$W) {
    $o = [DpiMain]::Origin($W); $l = @()
    foreach ($k in [Drv098f]::Kids($W)) {
        if (-not [Drv098f]::IsWindowVisible($k)) { continue }
        $r = [DpiMain]::Win($k)
        $l += ('{0}#{1} ({2},{3}) {4}x{5}' -f [Drv098f]::Cls($k), [Drv098f]::GetDlgCtrlID($k), ($r.L - $o.X), ($r.T - $o.Y), ($r.R - $r.L), ($r.B - $r.T))
    }
    return $l
}
# heights of the windows whose height the program derives from font and icons
function Bars([IntPtr]$W) {
    $h = @{}
    if ([Drv098f]::Kids($W).Count -eq 0) { return ('line pitch=' + [DpiMain]::Pitch($W)) } # the internal viewer
    foreach ($k in [Drv098f]::Kids($W)) {
        if (-not [Drv098f]::IsWindowVisible($k)) { continue }
        $c = [Drv098f]::Cls($k); if (@('ReBarWindow32', 'SalamanderToolbarWnd', 'ToolbarWindow32', 'WinLib Universal Window', 'WinLib Universal Window2', 'Edit', 'ComboBox') -notcontains $c) { continue }
        $r = [DpiMain]::Win($k); $x = $r.B - $r.T
        if (-not $h.ContainsKey($c)) { $h[$c] = @() }; $h[$c] += $x
    }
    return (($h.Keys | Sort-Object | ForEach-Object { $_ + '=' + ($h[$_] -join ',') }) -join '; ')
}
# the first combo box, the rebar or the text pitch of a Bars line: must grow with the DPI
function Sizes([string]$B) { return @([regex]::Matches($B, '(ComboBox|Edit|ReBarWindow32|line pitch)=([\d.]+)') | ForEach-Object { [double]::Parse($_.Groups[2].Value, [Globalization.CultureInfo]::InvariantCulture) }) }
function Grew([string]$From, [string]$To) { $a = @(Sizes $From); $b = @(Sizes $To); if ($a.Count -eq 0 -or $a.Count -ne $b.Count) { return $false }; for ($i = 0; $i -lt $a.Count; $i++) { if ($b[$i] -le $a[$i]) { return $false } }; return $true }
# differences of two child lists; a place or size within $Tol pixels is the same (three roundings on the way)
function GeoDiff($A, $B, [int]$Tol) {
    $A = @($A); $B = @($B); if ($A.Count -ne $B.Count) { return @("count $($A.Count) / $($B.Count)") }
    $l = @()
    for ($i = 0; $i -lt $A.Count; $i++) {
        if ($A[$i] -eq $B[$i]) { continue }
        $na = @([regex]::Matches($A[$i], '-?\d+') | ForEach-Object { [int]$_.Value }); $nb = @([regex]::Matches($B[$i], '-?\d+') | ForEach-Object { [int]$_.Value })
        $ok = $na.Count -eq $nb.Count -and (($A[$i] -replace '-?\d+', '') -eq ($B[$i] -replace '-?\d+', ''))
        for ($k = 0; $ok -and $k -lt $na.Count; $k++) { if ([Math]::Abs($na[$k] - $nb[$k]) -gt $Tol) { $ok = $false } }
        if (-not $ok) { $l += ($A[$i] + ' => ' + $B[$i]) }
    }
    return $l
}
# the left panel's icon column (as wide as 40 px at 100 %)
function Icons([IntPtr]$W, [int]$Id, [int]$Dpi) { $r = [DpiMain]::Win((Get-LeftList $Id)); $r.R = $r.L + [int](40 * $Dpi / 96); $r.B = $r.T + [int](280 * $Dpi / 96); return , [DpiMain]::Pixels($W, $r) }
function Drive-Icons([IntPtr]$W, [int]$Id) {
    $r0 = [DpiMain]::Win($W)
    foreach ($d in 144, 96) {
        [void][DpiMain]::SendDpiChanged($W, [uint32]$Id, $d, $r0); Start-Sleep -Milliseconds 3500
        $a = Icons $W $Id $d; Shot $W ('ICONS_{0}' -f $d)
        Post-Cmd $W 740; Start-Sleep -Milliseconds 2500
        $b = Icons $W $Id $d; $n = [DpiMain]::Differ($a, $b)
        Row 'MAIN' ('ICONS' + $d) (V ($n -ge 0 -and $n -le 20)) ("pixels other than after a manual refresh {0}; colours {1} / {2}" -f $n, [DpiMain]::Colours($a), [DpiMain]::Colours($b))
    }
}
function Drive-Select([IntPtr]$W, [int]$Id) {
    # the client area; the caption is compared on its own: Windows paints it active or inactive
    $r0 = [DpiMain]::Win($W); $o = [DpiMain]::Origin($W); $c = [DpiMain]::Client($W)
    $rc = $r0; $rc.L = $o.X; $rc.T = $o.Y; $rc.R = $o.X + $c.R; $rc.B = $o.Y + $c.B; $rt = $r0; $rt.B = $o.Y
    $none = [DpiMain]::Pixels($W, $rc)
    Post-Cmd $W 6066; Start-Sleep -Milliseconds 500; $a = [DpiMain]::Pixels($W, $rc); $at = [DpiMain]::Pixels($W, $rt)
    $l = @(); $t = @()
    for ($i = 1; $i -le 6; $i++) {
        foreach ($d in 144, 96) { [void][DpiMain]::SendDpiChanged($W, [uint32]$Id, $d, $r0); Start-Sleep -Milliseconds 500 }
        $l += [DpiMain]::Differ($a, [DpiMain]::Pixels($W, $rc)); $t += [DpiMain]::Differ($at, [DpiMain]::Pixels($W, $rt))
    }
    $n = ($l | Where-Object { $_ -ne 0 } | Measure-Object).Count
    Row 'VIEW' 'SELECT' (V ($n -eq 0 -and [DpiMain]::Differ($none, $a) -gt 1000)) ("six changes there and back, client pixels changed: {0} (caption {1}); the selection itself {2}" -f ($l -join ', '), ($t -join ', '), [DpiMain]::Differ($none, $a))
}
function Header-Bars([IntPtr]$W) {
    $l = @(); foreach ($k in [Drv098f]::Kids($W)) { $p = [DpiMain]::GetParent($k); if ([Drv098f]::Cls($k) -like 'WinLib Universal*' -and [Drv098f]::Cls($p) -eq 'Static') { $a = [DpiMain]::Win($k); $h = [DpiMain]::Win($p); $l += [pscustomobject]@{ Gap = $h.R - $a.R; Height = $a.B - $a.T; Width = $a.R - $a.L; Strip = $h.B - $h.T } } }
    return $l
}
function Drive-Conf([IntPtr]$W, [int]$Id) {
    $r0 = [DpiMain]::Win($W); $a = @(Header-Bars $W); Shot $W 'CONF_096'
    $want = $r0; $want.R = $r0.L + [int](($r0.R - $r0.L) * 1.5); $want.B = $r0.T + [int](($r0.B - $r0.T) * 1.5)
    [void][DpiMain]::SendDpiChanged($W, [uint32]$Id, 144, $want); Start-Sleep -Milliseconds 700
    $b = @(Header-Bars $W); Shot $W 'CONF_144'
    [void][DpiMain]::SendDpiChanged($W, [uint32]$Id, 96, $r0); Start-Sleep -Milliseconds 700; $c = @(Header-Bars $W)
    if ($a.Count -eq 0) { Row 'CONF' 'HEADER' 'NOT DRIVEN' 'the page shown has no button strip'; return }
    $ok = $a.Count -eq $b.Count -and $a.Count -eq $c.Count; $t = @()
    for ($i = 0; $ok -and $i -lt $a.Count; $i++) {
        $t += ('gap {0}/{1}/{2}, height {3}/{4}/{5} in {6}/{7}/{8}' -f $a[$i].Gap, $b[$i].Gap, $c[$i].Gap, $a[$i].Height, $b[$i].Height, $c[$i].Height, $a[$i].Strip, $b[$i].Strip, $c[$i].Strip)
        $ok = $a[$i].Gap -eq $b[$i].Gap -and $a[$i].Gap -eq $c[$i].Gap -and $b[$i].Height -gt $a[$i].Height -and $c[$i].Height -eq $a[$i].Height -and $b[$i].Height -lt $b[$i].Strip
    }
    Row 'CONF' 'HEADER' (V $ok) ('96/144/96: ' + ($t -join '; '))
}
function Shot([IntPtr]$W, [string]$Name) { if ($Shots) { [DpiMain]::Shot($W, (Join-Path $Shots ($Label + '_' + $Name + '.png'))) } }
function Drive-Dpi([string]$Tag, [IntPtr]$W, [int]$Id, [int]$Pump) {
    $aw = [DpiMain]::WinAware($W); $pa = [DpiMain]::ProcAware([uint32]$Id)
    Row $Tag 'AWARE' (V ($aw -eq 2 -and $pa -eq 1)) ("window {0}, process default {1}" -f $aw, $pa)
    if ($Tag -eq 'MAIN') { $script:MainGeo = @(Geo $W) }
    $r0 = [DpiMain]::Win($W); $b0 = Bars $W; $g0 = @(Geo $W) + @('bars ' + $b0)
    foreach ($l in $g0) { [void]$script:Lines.Add('GEO ' + $Tag + ' ' + $l) }
    Out ("BARS {0} 96  {1}" -f $Tag, $b0); Shot $W ($Tag + '_096')
    $prev = $b0
    foreach ($d in 144, 192) {
        $want = New-Object DpiMain+RECT; $want.L = $r0.L; $want.T = $r0.T
        $want.R = $r0.L + [int](($r0.R - $r0.L) * $(if ($Tag -eq 'FIND') { $d / 96 * 0.8 } elseif ($d -eq 144) { 0.9 } else { 0.5 })); $want.B = $r0.T + [int](($r0.B - $r0.T) * $(if ($Tag -eq 'FIND') { $d / 96 * 0.8 } elseif ($d -eq 144) { 0.9 } else { 0.5 }))
        $s = [DpiMain]::SendDpiChanged($W, [uint32]$Id, $d, $want)
        Start-Sleep -Milliseconds $Pump
        $r = [DpiMain]::Win($W); $b = Bars $W
        Out ("BARS {0} {1} {2}" -f $Tag, $d, $b); Shot $W ('{0}_{1}' -f $Tag, $d)
        Row $Tag ('TO' + $d) (V ($s -eq 'ok' -and (RectS $r) -eq (RectS $want) -and (Grew $prev $b))) ("sent {0}; wanted {1}, window {2}; sizes grew {3}" -f $s, (RectS $want), (RectS $r), (Grew $prev $b))
        $prev = $b
        if ($d -eq 144) {
            # there and back between two monitors: exact
            [void][DpiMain]::SendDpiChanged($W, [uint32]$Id, 96, $r0); Start-Sleep -Milliseconds $Pump
            $diff = @(GeoDiff $g0 (@(Geo $W) + @('bars ' + (Bars $W))) 0)
            Row $Tag 'BACK' (V ((RectS ([DpiMain]::Win($W))) -eq (RectS $r0) -and $diff.Count -eq 0)) ("from 144: {0} children, differences {1} {2}" -f $g0.Count, $diff.Count, (($diff | Select-Object -First 6) -join ' | '))
        }
    }
    $s = [DpiMain]::SendDpiChanged($W, [uint32]$Id, 96, $r0)
    Start-Sleep -Milliseconds $Pump
    $g = @(Geo $W) + @('bars ' + (Bars $W)); Shot $W ($Tag + '_back')
    $diff = @(GeoDiff $g0 $g 1)
    Row $Tag 'BACK2' (V ((RectS ([DpiMain]::Win($W))) -eq (RectS $r0) -and $diff.Count -eq 0)) ("{0} children, from 192: differences over 1 px {1} {2}" -f $g0.Count, $diff.Count, (($diff | Select-Object -First 6) -join ' | '))
}

$backup = Join-Path $env:TEMP 'tc536_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir $Files
    if ($Shots) { [void][IO.Directory]::CreateDirectory($Shots) }
    Set-Config
    # a fixed Size column of 100 px in the detailed view, both panels
    & reg.exe add "$RegKey\Settings\View Templates\3" /v Columns /t REG_SZ /d '0,0,0,10064,0,0,0,0,0,0,0,0,10064,0,0,0,0,0' /f | Out-Null
    if ($Dark) { & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 1 /f | Out-Null }
    $text = ''; for ($i = 1; $i -le 300; $i++) { $text += ("line {0:D4} the quick brown fox`r`n" -f $i) }
    WriteFile "$Files\a.zzz" $text
    foreach ($n in '0a.txt', '0b.html', '0c.bat', '0d.ini', '0e.xml', '0f.zip', '0g.reg', '0h.js', '0i.png') { WriteFile "$Files\$n" "x`r`n" } # files with icons of their own
    NewDir "$Files\folder"
    Out ("dpi536_probe {0}; theme {1}; {2}" -f $Label, $(if ($Dark) { 'Dark' } else { 'default' }), (Get-Date -Format 'yyyy-MM-dd HH:mm'))
    $widths = @{}; $c = Get-ItemProperty 'HKCU:\Software\Tandem Commander\Settings\Configuration'
    foreach ($n in 'Menu Width', 'ToolBar Width', 'Hot Paths Width', 'Drive Bar Width', 'User Menu Width', 'PluginsBar Width') { if ($null -ne $c.$n) { $widths[$n] = $c.$n } }
    $id = 0; $before = Reports
    try {
        $id = Start-Tc $Files
        [void](Serve $id 10)
        $main = Get-Main $id
        Drive-Dpi 'MAIN' $main $id 1500
        Drive-Icons $main $id
        $w = Open-ByCmd $id 741 10
        if ($w -eq [IntPtr]::Zero) { Row 'FIND' 'OPEN' 'NOT DRIVEN' 'no window' } else { Drive-Dpi 'FIND' $w $id 700; Close-Win $w; Start-Sleep -Milliseconds 700 }
        $w = Open-ByCmd $id 686 10
        if ($w -eq [IntPtr]::Zero) { Row 'CONF' 'OPEN' 'NOT DRIVEN' 'no window' } else { Start-Sleep -Milliseconds 700; Drive-Conf $w $id; [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 700 }
        Key $id 0x23; Start-Sleep -Milliseconds 300
        $w = Open-ByCmd $id 742 10
        if ($w -eq [IntPtr]::Zero) { Row 'VIEW' 'OPEN' 'NOT DRIVEN' 'no window' } else { Out ('VIEW ' + [Drv098f]::Cls($w)); Drive-Dpi 'VIEW' $w $id 700; Drive-Select $w $id; [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 700 }
    }
    catch { Row 'RUN' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'RUN' $id $null $before } }
    # the start on a monitor with another scaling: the graphics are made for 144 (seam), the window opens at 96
    try {
        foreach ($n in $widths.Keys) { & reg.exe add "$RegKey\Settings\Configuration" /v $n /t REG_DWORD /d $widths[$n] /f | Out-Null }
        $env:TC_PROBE_DPI_START = '144'
        $before = Reports
        $id = Start-Tc $Files
        $env:TC_PROBE_DPI_START = $null
        [void](Serve $id 10)
        $main = Get-Main $id; Shot $main 'START'
        $diff = @(GeoDiff $script:MainGeo (Geo $main) 0)
        Row 'START' 'SAME' (V ($diff.Count -eq 0)) ("children as after a plain start: differences {0} {1}" -f $diff.Count, (($diff | Select-Object -First 6) -join ' | '))
        # what is stored does not depend on the scaling the program ends with
        $r0 = [DpiMain]::Win($main)
        $cfg = "Registry::$($RegKey -replace '^HKCU', 'HKEY_CURRENT_USER')\Settings"
        function Stored { $c = Get-ItemProperty "$cfg\Configuration"; return ('menu {0}, toolbar {1}, drives {2}, columns {3}' -f $c.'Menu Width', $c.'ToolBar Width', $c.'Drive Bar Width', (Get-ItemProperty "$cfg\View Templates\3").Columns) }
        Post-Cmd $main 687; Start-Sleep -Milliseconds 1500; [void](Serve $id 5); $s96 = Stored
        [void][DpiMain]::SendDpiChanged($main, [uint32]$id, 144, $r0); Start-Sleep -Milliseconds 1200
        Post-Cmd $main 687; Start-Sleep -Milliseconds 1500; [void](Serve $id 5); $s144 = Stored
        Row 'STORE' 'BASE' (V ($s96 -eq $s144 -and $s96 -match '10064')) ("at 96: $s96; at 144: $s144")
        End-Row 'START' $id $null $before
    }
    catch { Row 'START' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { $env:TC_PROBE_DPI_START = $null }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
