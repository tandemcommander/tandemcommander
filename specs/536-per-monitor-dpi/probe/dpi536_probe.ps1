<#
.SYNOPSIS
    Feature 536 probe: per-monitor DPI awareness of the program's own windows.
.DESCRIPTION
    Rows per window (MAIN, FIND, VIEW = internal viewer):
      AWARE     the window's DPI awareness is per monitor (2); the process default stays system (1),
                so a plug-in thread that knows nothing about DPI is still scaled by Windows
      TO144     WM_DPICHANGED 144 with a rectangle: the window takes it and its bars grow
      TO192     the same, 192
      BACK      WM_DPICHANGED 96 with the first rectangle: every child is where it was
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
    foreach ($k in [Drv098f]::Kids($W)) {
        if (-not [Drv098f]::IsWindowVisible($k)) { continue }
        $c = [Drv098f]::Cls($k); if (@('ReBarWindow32', 'SalamanderToolbarWnd', 'ToolbarWindow32', 'WinLib Universal Window', 'WinLib Universal Window2', 'Edit', 'ComboBox') -notcontains $c) { continue }
        $r = [DpiMain]::Win($k); $x = $r.B - $r.T
        if (-not $h.ContainsKey($c)) { $h[$c] = @() }; $h[$c] += $x
    }
    return (($h.Keys | Sort-Object | ForEach-Object { $_ + '=' + ($h[$_] -join ',') }) -join '; ')
}
function Shot([IntPtr]$W, [string]$Name) { if ($Shots) { [DpiMain]::Shot($W, (Join-Path $Shots ($Label + '_' + $Name + '.png'))) } }
function Drive-Dpi([string]$Tag, [IntPtr]$W, [int]$Id, [int]$Pump) {
    $aw = [DpiMain]::WinAware($W); $pa = [DpiMain]::ProcAware([uint32]$Id)
    Row $Tag 'AWARE' (V ($aw -eq 2 -and $pa -eq 1)) ("window {0}, process default {1}" -f $aw, $pa)
    $r0 = [DpiMain]::Win($W); $g0 = Geo $W; $b0 = Bars $W
    Out ("BARS {0} 96  {1}" -f $Tag, $b0); Shot $W ($Tag + '_096')
    foreach ($d in 144, 192) {
        $want = New-Object DpiMain+RECT; $want.L = $r0.L; $want.T = $r0.T
        $want.R = $r0.L + [int](($r0.R - $r0.L) * $d / 96 * 0.8); $want.B = $r0.T + [int](($r0.B - $r0.T) * $d / 96 * 0.8)
        $s = [DpiMain]::SendDpiChanged($W, [uint32]$Id, $d, $want)
        Start-Sleep -Milliseconds $Pump
        $r = [DpiMain]::Win($W); $b = Bars $W
        Out ("BARS {0} {1} {2}" -f $Tag, $d, $b); Shot $W ('{0}_{1}' -f $Tag, $d)
        Row $Tag ('TO' + $d) (V ($s -eq 'ok' -and (RectS $r) -eq (RectS $want) -and $b -ne $b0)) ("sent {0}; wanted {1}, window {2}; bars changed {3}" -f $s, (RectS $want), (RectS $r), ($b -ne $b0))
    }
    $s = [DpiMain]::SendDpiChanged($W, [uint32]$Id, 96, $r0)
    Start-Sleep -Milliseconds $Pump
    $g = Geo $W; Shot $W ($Tag + '_back')
    $diff = @(Compare-Object $g0 $g | ForEach-Object { $_.SideIndicator + ' ' + $_.InputObject })
    Row $Tag 'BACK' (V ((RectS ([DpiMain]::Win($W))) -eq (RectS $r0) -and $diff.Count -eq 0)) ("{0} children, differences {1} {2}" -f $g0.Count, $diff.Count, (($diff | Select-Object -First 6) -join ' | '))
}

$backup = Join-Path $env:TEMP 'tc536_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir $Files
    if ($Shots) { [void][IO.Directory]::CreateDirectory($Shots) }
    Set-Config
    if ($Dark) { & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 1 /f | Out-Null }
    $text = ''; for ($i = 1; $i -le 300; $i++) { $text += ("line {0:D4} the quick brown fox`r`n" -f $i) }
    WriteFile "$Files\a.zzz" $text
    NewDir "$Files\folder"
    Out ("dpi536_probe {0}; theme {1}; {2}" -f $Label, $(if ($Dark) { 'Dark' } else { 'default' }), (Get-Date -Format 'yyyy-MM-dd HH:mm'))
    $id = 0; $before = Reports
    try {
        $id = Start-Tc $Files
        [void](Serve $id 10)
        $main = Get-Main $id
        Drive-Dpi 'MAIN' $main $id 1500
        $w = Open-ByCmd $id 741 10
        if ($w -eq [IntPtr]::Zero) { Row 'FIND' 'OPEN' 'NOT DRIVEN' 'no window' } else { Drive-Dpi 'FIND' $w $id 700; Close-Win $w; Start-Sleep -Milliseconds 700 }
        Key $id 0x23; Start-Sleep -Milliseconds 300
        $w = Open-ByCmd $id 742 10
        if ($w -eq [IntPtr]::Zero) { Row 'VIEW' 'OPEN' 'NOT DRIVEN' 'no window' } else { Out ('VIEW ' + [Drv098f]::Cls($w)); Drive-Dpi 'VIEW' $w $id 700; [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 700 }
    }
    catch { Row 'RUN' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'RUN' $id $null $before } }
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
