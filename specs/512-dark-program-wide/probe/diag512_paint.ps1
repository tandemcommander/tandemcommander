# Feature 512 diagnostic probe: the blank Configuration pages of the after1 material (regression
# hunt, maintainer rules 2-5). Per page of Configuration it measures
#   INV     the child-window inventory of the dialog (all / visible, by class)
#   IDLE    the program's CPU time over 2 s without any input (a repaint loop shows here)
#   PAINT   the time from a full invalidation (RDW_INVALIDATE|ERASE|FRAME|ALLCHILDREN, no
#           UPDATENOW) until a PrintWindow capture holds >= 97 % of the settled content, and the
#           program's CPU time for it (median of 5)
#   SETTLED the content (pixels differing from the dominant colour, every 2nd pixel) of a settled
#           PrintWindow capture and of the window-DC (BitBlt) capture; both are saved
# MUST run through tools\run_on_hidden_desktop.ps1 with Windows PowerShell 5.1. Pure ASCII.
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$Repo,
      [Parameter(Mandatory = $true)][string]$Tag, [string]$Themes = 'Dark,Default',
      [string]$Pages = 'General,Panels,History,Change Drive Menu and Drive Bar,Drives,Appearance,Hot Paths',
      [string]$Detail = '', [switch]$Main, [string]$Dialogs = '')
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'tc512_foreign.ps1') # the portable edition does not share the key
$Repo = [IO.Path]::GetFullPath($Repo); $Exe = [IO.Path]::GetFullPath($Exe)
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')

$Mtx = New-Object Threading.Mutex($false, 'Local\Tandem512Probe')
$gotMtx = $false
try { $gotMtx = $Mtx.WaitOne([TimeSpan]::FromMinutes(30)) } catch [Threading.AbandonedMutexException] { $gotMtx = $true }
if (-not $gotMtx) { Write-Output 'REFUSED: another probe holds the mutex'; exit 98 }
if (@(Get-Tc512KeyCopies).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; $Mtx.ReleaseMutex(); exit 99 }

$OutDir = Join-Path $Repo ('specs\512-dark-program-wide\probe\diag_' + $Tag)
[void][IO.Directory]::CreateDirectory($OutDir)
$Root = $TempRoot + '\tc512diag'
$Left = $Root + '\left'; $Right = $Root + '\right'
$CfgKey = "$RegKey\Settings\Configuration"
$script:Foreign = $false; $script:ForeignWhat = ''

Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Text;
public static class D512
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int left, top, right, bottom; }
    public delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
    [DllImport("user32.dll")] static extern IntPtr GetWindowDC(IntPtr h);
    [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h, IntPtr dc);
    [DllImport("gdi32.dll")] static extern bool BitBlt(IntPtr d, int x, int y, int w, int h, IntPtr s, int sx, int sy, uint rop);
    [DllImport("user32.dll")] static extern bool RedrawWindow(IntPtr h, IntPtr r, IntPtr g, uint f);
    [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr h, EnumProc p, IntPtr l);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern int GetDlgCtrlID(IntPtr h);
    [DllImport("user32.dll")] public static extern int GetWindowLongW(IntPtr h, int i);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint t, out IntPtr r);
    [DllImport("user32.dll")] static extern uint GetGuiResources(IntPtr p, uint f);
    public static uint Gdi(IntPtr p) { return GetGuiResources(p, 0); }
    [DllImport("kernel32.dll")] static extern bool QueryProcessCycleTime(IntPtr p, out ulong c);
    public static double Mcycles(IntPtr p) { ulong c; QueryProcessCycleTime(p, out c); return c / 1e6; }
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("kernel32.dll")] static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
    [DllImport("kernel32.dll")] static extern IntPtr VirtualAllocEx(IntPtr p, IntPtr a, IntPtr size, uint type, uint protect);
    [DllImport("kernel32.dll")] static extern bool VirtualFreeEx(IntPtr p, IntPtr a, IntPtr size, uint type);
    [DllImport("kernel32.dll")] static extern bool WriteProcessMemory(IntPtr p, IntPtr a, byte[] b, IntPtr n, out IntPtr w);
    [DllImport("kernel32.dll")] static extern bool ReadProcessMemory(IntPtr p, IntPtr a, byte[] b, IntPtr n, out IntPtr r);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    // a tree view item's text in another process (TVM_GETITEMW through the target's memory)
    public static string TreeText(IntPtr tree, IntPtr item)
    {
        uint pid; GetWindowThreadProcessId(tree, out pid);
        IntPtr p = OpenProcess(0x0008 | 0x0010 | 0x0020 | 0x0400, false, pid);
        if (p == IntPtr.Zero) return "";
        try
        {
            IntPtr mem = VirtualAllocEx(p, IntPtr.Zero, (IntPtr)4096, 0x3000, 0x04);
            if (mem == IntPtr.Zero) return "";
            try
            {
                byte[] tv = new byte[64];
                BitConverter.GetBytes(0x0001u).CopyTo(tv, 0);
                BitConverter.GetBytes(item.ToInt64()).CopyTo(tv, 8);
                BitConverter.GetBytes(IntPtr.Add(mem, 512).ToInt64()).CopyTo(tv, 24);
                BitConverter.GetBytes(500).CopyTo(tv, 32);
                IntPtr wr; WriteProcessMemory(p, mem, tv, (IntPtr)tv.Length, out wr);
                byte[] zero = new byte[1024]; WriteProcessMemory(p, IntPtr.Add(mem, 512), zero, (IntPtr)zero.Length, out wr);
                Send(tree, 0x113E, IntPtr.Zero, mem);
                byte[] txt = new byte[1000]; IntPtr rd; ReadProcessMemory(p, IntPtr.Add(mem, 512), txt, (IntPtr)txt.Length, out rd);
                string s = Encoding.Unicode.GetString(txt); int z = s.IndexOf('\0'); return z >= 0 ? s.Substring(0, z) : s;
            }
            finally { VirtualFreeEx(p, mem, IntPtr.Zero, 0x8000); }
        }
        finally { CloseHandle(p); }
    }
    public static IntPtr Send(IntPtr h, uint m, IntPtr w, IntPtr l) { IntPtr r; SendMessageTimeoutW(h, m, w, l, 0, 10000, out r); return r; }
    public static string Cls(IntPtr h) { var s = new StringBuilder(128); GetClassNameW(h, s, 128); return s.ToString(); }
    public static List<IntPtr> Kids(IntPtr h) { var l = new List<IntPtr>(); EnumChildWindows(h, (c, x) => { l.Add(c); return true; }, IntPtr.Zero); return l; }
    public static void Invalidate(IntPtr h) { RedrawWindow(h, IntPtr.Zero, IntPtr.Zero, 0x0001 | 0x0004 | 0x0400 | 0x0080); }
    // a synchronous full repaint (RDW_UPDATENOW): the call returns once the window and its children painted; ms
    public static double UpdateNowClient(IntPtr h)
    {
        var sw = System.Diagnostics.Stopwatch.StartNew();
        RedrawWindow(h, IntPtr.Zero, IntPtr.Zero, 0x0001 | 0x0004 | 0x0100);
        return sw.Elapsed.TotalMilliseconds;
    }
    public static double UpdateNow(IntPtr h)
    {
        var sw = System.Diagnostics.Stopwatch.StartNew();
        RedrawWindow(h, IntPtr.Zero, IntPtr.Zero, 0x0001 | 0x0004 | 0x0400 | 0x0080 | 0x0100);
        return sw.Elapsed.TotalMilliseconds;
    }
    public static Bitmap Print(IntPtr h)
    {
        RECT r; GetWindowRect(h, out r);
        var b = new Bitmap(Math.Max(1, r.right - r.left), Math.Max(1, r.bottom - r.top), PixelFormat.Format32bppRgb);
        using (var g = Graphics.FromImage(b)) { IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 2u); g.ReleaseHdc(dc); }
        return b;
    }
    // feature 512 N-B: the frame of a captioned top-level window (title bar, borders) is drawn by DWM,
    // not by the window; on the hidden desktop the window DC holds the maintainer's real screen there.
    // Every window-DC capture masks that frame grey, so no capture can show his screen.
    [DllImport("user32.dll", EntryPoint = "GetWindowLongW")] static extern int NbGetWindowLong(IntPtr h, int i);
    [DllImport("user32.dll", EntryPoint = "GetWindowRect")] static extern bool NbGetWindowRect(IntPtr h, out NbRECT r);
    [DllImport("user32.dll", EntryPoint = "ClientToScreen")] static extern bool NbClientToScreen(IntPtr h, ref NbPOINT p);
    [DllImport("user32.dll", EntryPoint = "GetMenuBarInfo")] static extern bool NbGetMenuBarInfo(IntPtr h, int obj, int item, ref NbMENUBARINFO m);
    [StructLayout(LayoutKind.Sequential)] public struct NbRECT { public int left, top, right, bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct NbPOINT { public int x, y; }
    [StructLayout(LayoutKind.Sequential)] public struct NbMENUBARINFO { public int cbSize; public NbRECT rcBar; public IntPtr hMenu, hwndMenu; public int flags; }
    public static void MaskFrame(IntPtr h, Bitmap b)
    {
        int st = NbGetWindowLong(h, -16);
        if ((st & 0x40000000) != 0 || (st & 0x00C00000) != 0x00C00000) return; // a child or no caption: no DWM frame
        NbRECT wr; NbGetWindowRect(h, out wr);
        NbPOINT o; o.x = 0; o.y = 0; NbClientToScreen(h, ref o);
        int side = Math.Max(0, o.x - wr.left), top = Math.Max(0, o.y - wr.top);
        var m = new NbMENUBARINFO(); m.cbSize = Marshal.SizeOf(typeof(NbMENUBARINFO));
        if (NbGetMenuBarInfo(h, unchecked((int)0xFFFFFFFD), 0, ref m) && m.rcBar.bottom > m.rcBar.top) top = Math.Max(0, Math.Min(top, m.rcBar.top - wr.top));
        using (var g = Graphics.FromImage(b))
        using (var br = new SolidBrush(Color.FromArgb(128, 128, 128)))
        {
            g.FillRectangle(br, 0, 0, b.Width, top);
            g.FillRectangle(br, 0, 0, side, b.Height);
            g.FillRectangle(br, b.Width - side, 0, side, b.Height);
            g.FillRectangle(br, 0, b.Height - side, b.Width, side);
        }
    }
    public static Bitmap Surface(IntPtr h)
    {
        RECT r; GetWindowRect(h, out r);
        int w = Math.Max(1, r.right - r.left), hh = Math.Max(1, r.bottom - r.top);
        var b = new Bitmap(w, hh, PixelFormat.Format32bppRgb);
        using (var g = Graphics.FromImage(b)) { IntPtr dc = g.GetHdc(); IntPtr s = GetWindowDC(h); BitBlt(dc, 0, 0, w, hh, s, 0, 0, 0x00CC0020); ReleaseDC(h, s); g.ReleaseHdc(dc); }
        MaskFrame(h, b); return b;
    }
    // pixels differing from the dominant colour inside x0..x1, y0..y1 (every 2nd pixel)
    public static int Content(Bitmap b, int x0, int y0, int x1, int y1)
    {
        var d = b.LockBits(new Rectangle(0, 0, b.Width, b.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb);
        int[] px = new int[b.Width * b.Height]; Marshal.Copy(d.Scan0, px, 0, px.Length); b.UnlockBits(d);
        x0 = Math.Max(0, x0); y0 = Math.Max(0, y0); x1 = Math.Min(b.Width, x1); y1 = Math.Min(b.Height, y1);
        var hist = new Dictionary<int, int>(); int best = 0, mode = 0;
        for (int y = y0; y < y1; y += 2) for (int x = x0; x < x1; x += 2) { int c = px[y * b.Width + x] & 0xFFFFFF; int n; hist.TryGetValue(c, out n); n++; hist[c] = n; if (n > best) { best = n; mode = c; } }
        int odd = 0;
        for (int y = y0; y < y1; y += 2) for (int x = x0; x < x1; x += 2) if ((px[y * b.Width + x] & 0xFFFFFF) != mode) odd++;
        return odd;
    }
}
'@

function Guard {
    foreach ($p in @(Get-Tc512KeyCopies)) {
        if ($Started -notcontains $p.Id) { $script:Foreign = $true; $script:ForeignWhat = ("pid {0}, {1}" -f $p.Id, $p.Path); throw 'FOREIGN' }
    }
}
function Cpu([int]$Id) { $p = Get-Process -Id $Id; $p.Refresh(); return $p.TotalProcessorTime.TotalMilliseconds }
function Start-Diag {
    $a = @('-t', 'T512D', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $Right), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'no main window' }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    Start-Sleep -Milliseconds 3000
    Guard
    foreach ($h in @(Get-Tops $p.Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { Out ("  at start: closing " + [Drv098f]::Cls($h)); [void][Drv098f]::PostMessageW($h, 0x0111, [IntPtr]2, [IntPtr]::Zero); Start-Sleep -Milliseconds 800 }
    return $p.Id
}
function Rel([IntPtr]$Top, [IntPtr]$H) { $o = New-Object D512+RECT; $r = New-Object D512+RECT; [void][D512]::GetWindowRect($Top, [ref]$o); [void][D512]::GetWindowRect($H, [ref]$r); return @(($r.left - $o.left), ($r.top - $o.top), ($r.right - $o.left), ($r.bottom - $o.top)) }
function Tree-Find([IntPtr]$Tree, [string]$Text) {
    $stack = New-Object Collections.Stack
    $stack.Push([D512]::Send($Tree, 0x110A, [IntPtr]0, [IntPtr]::Zero))
    while ($stack.Count) {
        $it = $stack.Pop()
        while ($it -ne [IntPtr]::Zero) {
            # select it and read the caption of the shown page: robust without reading the item text cross-process
            [void][D512]::Send($Tree, 0x1102, [IntPtr]2, $it)
            $ch = [D512]::Send($Tree, 0x110A, [IntPtr]4, $it); if ($ch -ne [IntPtr]::Zero) { $stack.Push($ch) }
            [void]$script:AllItems.Add($it)
            $it = [D512]::Send($Tree, 0x110A, [IntPtr]1, $it)
        }
    }
}
function Page-Of([IntPtr]$H) { return @([D512]::Kids($H) | Where-Object { [D512]::Cls($_) -eq '#32770' -and [Drv098f]::GetParent($_) -eq $H -and [D512]::IsWindowVisible($_) }) | Select-Object -First 1 }
function Measure-Page([int]$Id, [IntPtr]$H, [string]$Theme, [string]$Name) {
    Guard
    $slug = ($Name.ToLowerInvariant() -replace '[^a-z0-9]+', '-').Trim('-')
    $page = Page-Of $H
    $kids = @([D512]::Kids($H)); $vis = @($kids | Where-Object { [D512]::IsWindowVisible($_) })
    $byCls = ($vis | Group-Object { [D512]::Cls($_) } | Sort-Object Name | ForEach-Object { "{0}={1}" -f $_.Name, $_.Count }) -join ' '
    Out ("ROW INV {0} {1} {2}: children {3}, visible {4} [{5}]" -f $Tag, $Theme, $slug, $kids.Count, $vis.Count, $byCls)
    $pr = if ($page) { Rel $H $page } else { @(0, 0, 0, 0) }
    $ok = @($kids | Where-Object { [D512]::GetDlgCtrlID($_) -eq 1 -and [D512]::Cls($_) -eq 'Button' -and [Drv098f]::GetParent($_) -eq $H }) | Select-Object -First 1
    $br = if ($ok) { Rel $H $ok } else { @(0, 0, 0, 0) }
    $c0 = Cpu $Id; Start-Sleep -Milliseconds 2000; $c1 = Cpu $Id
    $proc = $script:Procs[$Id]
    Out ("ROW IDLE {0} {1} {2}: {3:0} ms CPU in 2000 ms; GDI objects {4}" -f $Tag, $Theme, $slug, ($c1 - $c0), [D512]::Gdi($proc.Handle))
    $sp = [D512]::Print($H); $ss = [D512]::Surface($H)
    $refP = [D512]::Content($sp, $pr[0], $pr[1], $pr[2], $pr[3]); $refS = [D512]::Content($ss, $pr[0], $pr[1], $pr[2], $pr[3])
    $okP = [D512]::Content($sp, $br[0], $br[1], $br[2], $br[3]); $okS = [D512]::Content($ss, $br[0], $br[1], $br[2], $br[3])
    $sp.Save((Join-Path $OutDir ("{0}__{1}__print.png" -f $slug, $Theme))); $ss.Save((Join-Path $OutDir ("{0}__{1}__surface.png" -f $slug, $Theme)))
    $sp.Dispose(); $ss.Dispose()
    Out ("ROW SETTLED {0} {1} {2}: page content PrintWindow {3} / window DC {4}; OK button PrintWindow {5} / window DC {6}" -f $Tag, $Theme, $slug, $refP, $refS, $okP, $okS)
    $times = @(); $cpus = @(); $fails = 0
    for ($k = 0; $k -lt 5; $k++) {
        Guard
        $c0 = Cpu $Id
        $sw = [Diagnostics.Stopwatch]::StartNew()
        [D512]::Invalidate($H)
        $done = $false
        while ($sw.ElapsedMilliseconds -lt 10000) {
            $b = [D512]::Print($H); $v = [D512]::Content($b, $pr[0], $pr[1], $pr[2], $pr[3]); $vo = [D512]::Content($b, $br[0], $br[1], $br[2], $br[3]); $b.Dispose()
            if ($v -ge 0.97 * $refP -and $vo -ge 0.97 * $okP) { $done = $true; break }
            Start-Sleep -Milliseconds 20
        }
        $ms = $sw.ElapsedMilliseconds
        Start-Sleep -Milliseconds 300
        $c1 = Cpu $Id
        if ($done) { $times += $ms } else { $fails++ }
        $cpus += ($c1 - $c0)
    }
    $med = if ($times.Count) { ($times | Sort-Object)[[int][Math]::Floor($times.Count / 2)] } else { -1 }
    $cmed = ($cpus | Sort-Object)[2]
    Out ("ROW PAINT {0} {1} {2}: median {3} ms to 97 % content (runs {4}); not reached in 10 s: {5}; median CPU per repaint {6:0} ms" -f $Tag, $Theme, $slug, $med, ($times -join ','), $fails, $cmed)
    # the same "time to content" read from the window DC (what DWM composes; PrintWindow can be
    # stale on the hidden desktop), and the program's CPU in cycles (the process time has a
    # 15.6 ms tick)
    $ph = $script:Procs[$Id].Handle
    $dt = @(); $dc = @(); $dfails = 0
    for ($k = 0; $k -lt 7; $k++) {
        Guard
        $y0 = [D512]::Mcycles($ph)
        $sw = [Diagnostics.Stopwatch]::StartNew()
        [D512]::Invalidate($H)
        $done = $false
        while ($sw.ElapsedMilliseconds -lt 10000) {
            $b = [D512]::Surface($H); $v = [D512]::Content($b, $pr[0], $pr[1], $pr[2], $pr[3]); $b.Dispose()
            if ($v -ge 0.97 * $refS) { $done = $true; break }
            Start-Sleep -Milliseconds 5
        }
        $ms = $sw.ElapsedMilliseconds
        Start-Sleep -Milliseconds 300
        $y1 = [D512]::Mcycles($ph)
        if ($done) { $dt += $ms } else { $dfails++ }
        $dc += [Math]::Round($y1 - $y0, 1)
    }
    $dmed = if ($dt.Count) { ($dt | Sort-Object)[[int][Math]::Floor($dt.Count / 2)] } else { -1 }
    Out ("ROW PAINTDC {0} {1} {2}: median {3} ms to 97 % content in the window DC (runs {4}); not reached in 10 s: {5}; median program CPU per repaint {6} Mcycles (runs {7})" -f $Tag, $Theme, $slug, $dmed, ($dt -join ','), $dfails, ($dc | Sort-Object)[3], ($dc -join ','))
    $un = @(); $uc = @()
    for ($k = 0; $k -lt 7; $k++) { Guard; $y0 = [D512]::Mcycles($ph); $un += [Math]::Round([D512]::UpdateNow($H), 1); $uc += [Math]::Round([D512]::Mcycles($ph) - $y0, 1); Start-Sleep -Milliseconds 250 }
    $unm = ($un | Sort-Object)[3]
    Out ("ROW UPDATECPU {0} {1} {2}: median {3} Mcycles of program CPU per synchronous repaint (runs {4})" -f $Tag, $Theme, $slug, ($uc | Sort-Object)[3], ($uc -join ','))
    Out ("ROW UPDATENOW {0} {1} {2}: median {3} ms for RedrawWindow(INVALIDATE|ERASE|FRAME|ALLCHILDREN|UPDATENOW) (runs {4})" -f $Tag, $Theme, $slug, $unm, ($un -join ','))
    if (@($Detail.Split(',') | ForEach-Object { $_.Trim() }) -contains $Name) {
        # each visible control on its own: which one paints slower
        foreach ($c in @($vis | Where-Object { [D512]::Cls($_) -ne '#32770' })) {
            $t = @(); for ($k = 0; $k -lt 5; $k++) { $t += [Math]::Round([D512]::UpdateNow($c), 2) }
            $rr = Rel $H $c
            Out ("ROW CHILD {0} {1} {2}: {3} id {4} at {5}: median {6} ms" -f $Tag, $Theme, $slug, [D512]::Cls($c), [D512]::GetDlgCtrlID($c), ($rr -join ','), ($t | Sort-Object)[2])
        }
        # a list view: the client only (no frame), and without / with its state image list
        foreach ($lv in @($vis | Where-Object { [D512]::Cls($_) -eq 'SysListView32' })) {
            $med = { param($f) $t = @(); for ($k = 0; $k -lt 9; $k++) { $t += [Math]::Round((& $f), 2) }; return ($t | Sort-Object)[4] }
            $whole = & $med { [D512]::UpdateNow($lv) }
            $client = & $med { [D512]::UpdateNowClient($lv) }
            $items = [D512]::Send($lv, 0x1004, [IntPtr]::Zero, [IntPtr]::Zero).ToInt64()          # LVM_GETITEMCOUNT
            $old = [D512]::Send($lv, 0x1003, [IntPtr]2, [IntPtr]::Zero)                              # LVM_SETIMAGELIST LVSIL_STATE NULL
            $noState = & $med { [D512]::UpdateNowClient($lv) }
            [void][D512]::Send($lv, 0x1003, [IntPtr]2, $old)                                         # put it back
            $back = & $med { [D512]::UpdateNowClient($lv) }
            Out ("ROW LISTVIEW {0} {1} {2}: items {3}; whole (frame) {4} ms; client {5} ms; client without the state image list {6} ms; after putting it back {7} ms" -f $Tag, $Theme, $slug, $items, $whole, $client, $noState, $back)
        }
    }
}
# -Main (checker iteration 2 preparation): the main window instead of Configuration - 15 synchronous
# repaints of the whole window, then 9 of each visible child on its own (which child costs more)
function Measure-Main([int]$Id, [string]$Theme) {
    $m = Get-Main $Id
    $ph = $script:Procs[$Id].Handle
    $un = @(); $uc = @()
    for ($k = 0; $k -lt 15; $k++) { Guard; $y0 = [D512]::Mcycles($ph); $un += [Math]::Round([D512]::UpdateNow($m), 2); $uc += [Math]::Round([D512]::Mcycles($ph) - $y0, 1); Start-Sleep -Milliseconds 200 }
    Out ("ROW MAIN {0} {1}: median {2} ms for RedrawWindow(...ALLCHILDREN|UPDATENOW) of the main window (runs {3}); median CPU {4} Mcycles" -f $Tag, $Theme, ($un | Sort-Object)[7], ($un -join ','), ($uc | Sort-Object)[7])
    foreach ($c in @([D512]::Kids($m) | Where-Object { [D512]::IsWindowVisible($_) })) {
        $t = @(); for ($k = 0; $k -lt 9; $k++) { $t += [Math]::Round([D512]::UpdateNow($c), 3) }
        $rr = Rel $m $c
        Out ("ROW MAINCHILD {0} {1}: {2} id {3} at {4}: median {5} ms (min {6})" -f $Tag, $Theme, [D512]::Cls($c), [D512]::GetDlgCtrlID($c), ($rr -join ','), ($t | Sort-Object)[4], ($t | Sort-Object)[0])
    }
}
# -Dialogs "748,815" (checker iteration 2, S-1): dialogs opened by a main-window command (every item of
# the left panel selected first, as dark512_core's dialogs section does) - 9 synchronous repaints of the
# whole dialog, then 9 of each visible child; rows in the -Detail format (page 'dlg<command>')
function Measure-Dialogs([int]$Id, [string]$Theme) {
    $m = Get-Main $Id
    Post-Cmd $m 842; Start-Sleep -Milliseconds 800 # Select All
    foreach ($cmd in @($Dialogs.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ })) {
        Guard
        $known = @(Get-Tops $Id)
        Post-Cmd $m ([int]$cmd)
        $h = [IntPtr]::Zero
        for ($w = 0; $w -lt 120 -and $h -eq [IntPtr]::Zero; $w++) { Start-Sleep -Milliseconds 100; foreach ($t in (Get-Tops $Id)) { if ($known -notcontains $t -and [Drv098f]::Cls($t) -eq '#32770') { $h = $t } } }
        if ($h -eq [IntPtr]::Zero) { Out ("  {0}: command {1} opened no dialog" -f $Theme, $cmd); continue }
        Start-Sleep -Milliseconds 2000
        $slug = "dlg$cmd"
        $un = @(); for ($k = 0; $k -lt 9; $k++) { Guard; $un += [Math]::Round([D512]::UpdateNow($h), 2); Start-Sleep -Milliseconds 200 }
        Out ("ROW UPDATENOW {0} {1} {2}: median {3} ms for RedrawWindow(INVALIDATE|ERASE|FRAME|ALLCHILDREN|UPDATENOW) (runs {4})" -f $Tag, $Theme, $slug, ($un | Sort-Object)[4], ($un -join ','))
        foreach ($c in @([D512]::Kids($h) | Where-Object { [D512]::IsWindowVisible($_) -and [D512]::Cls($_) -ne '#32770' })) {
            $t = @(); for ($k = 0; $k -lt 9; $k++) { $t += [Math]::Round([D512]::UpdateNow($c), 3) }
            $rr = Rel $h $c
            $st = [D512]::GetWindowLongW($c, -16)
            Out ("ROW CHILD {0} {1} {2}: {3} id {4} at {5}: median {6} ms (style 0x{7:X8}, enabled {8})" -f $Tag, $Theme, $slug, [D512]::Cls($c), [D512]::GetDlgCtrlID($c), ($rr -join ','), ($t | Sort-Object)[4], $st, [Drv098f]::IsWindowEnabled($c))
        }
        [void][Drv098f]::PostMessageW($h, 0x0111, [IntPtr]2, [IntPtr]::Zero)
        Start-Sleep -Milliseconds 800
        if ([Drv098f]::IsWindow($h)) { [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 800 }
        Out ("  {0} {1}: closed {2}" -f $Theme, $slug, (-not [Drv098f]::IsWindow($h)))
    }
}
function Run-Theme([string]$Theme) {
    $mode = if ($Theme -eq 'dark') { 1 } else { 0 }
    & reg.exe add $CfgKey /v 'Theme Mode' /t REG_DWORD /d $mode /f | Out-Null
    $id = Start-Diag
    if ($Main) { try { Measure-Main $id $Theme } finally { if (-not $script:Foreign) { Stop-Tc $id } }; return }
    if ($Dialogs) { try { Measure-Dialogs $id $Theme } finally { if (-not $script:Foreign) { Stop-Tc $id } }; return }
    try {
        $known = @(Get-Tops $id)
        Post-Cmd (Get-Main $id) 686
        $h = [IntPtr]::Zero
        for ($w = 0; $w -lt 120 -and $h -eq [IntPtr]::Zero; $w++) { Start-Sleep -Milliseconds 100; foreach ($t in (Get-Tops $id)) { if ($known -notcontains $t -and [Drv098f]::Cls($t) -eq '#32770') { $h = $t } } }
        if ($h -eq [IntPtr]::Zero) { Out "  $Theme : Configuration did not open"; return }
        Start-Sleep -Milliseconds 2000
        $tree = @([D512]::Kids($h) | Where-Object { [D512]::Cls($_) -eq 'SysTreeView32' }) | Select-Object -First 1
        $script:AllItems = New-Object Collections.ArrayList
        Tree-Find $tree ''
        $want = @($Pages.Split(',') | ForEach-Object { $_.Trim() })
        Out ("  tree items: {0}" -f (($script:AllItems | ForEach-Object { [D512]::TreeText($tree, $_) }) -join ' | '))
        foreach ($it in $script:AllItems) {
            $cap = [D512]::TreeText($tree, $it)
            if ($want -notcontains $cap) { continue }
            [void][D512]::Send($tree, 0x1114, [IntPtr]::Zero, $it); [void][D512]::Send($tree, 0x110B, [IntPtr]9, $it)
            Start-Sleep -Milliseconds 2200
            Measure-Page $id $h $Theme $cap
        }
        [void][Drv098f]::PostMessageW($h, 0x0111, [IntPtr]2, [IntPtr]::Zero)
        Start-Sleep -Milliseconds 1000
        Out ("ROW CLOSE {0} {1}: Configuration closed by Cancel: {2}" -f $Tag, $Theme, (-not [Drv098f]::IsWindow($h)))
    }
    finally { if (-not $script:Foreign) { Stop-Tc $id } }
}

$backup = Join-Path $env:TEMP 'tc512_diag_backup.reg'
$exit = 0; $existed = $false
try {
    if (Test-Path -LiteralPath $backup) { Out 'leftover diag backup found - restoring it first'; if (-not (Restore-Reg $backup $true)) { throw 'leftover backup not restored' }; Remove-Item -LiteralPath $backup -Force }
    $existed = Backup-Reg $backup
    Out ("diag512_paint {0} on {1}; themes {2}" -f $Tag, $Exe, $Themes)
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    foreach ($d in @($Left, $Right)) { NewDir $d }
    WriteFile "$Left\a.txt" "a`r`n"
    Set-Config
    foreach ($th in @($Themes.Split(',') | ForEach-Object { $_.Trim().ToLowerInvariant() })) {
        try { Run-Theme $th } catch { if ($script:Foreign) { throw }; Out ("THEME {0} FAILED: {1} @ {2}" -f $th, $_.Exception.Message, $_.ScriptStackTrace) }
    }
}
catch { if (-not $script:Foreign) { Out ("DIAG ERROR: {0} @ {1}" -f $_.Exception.Message, $_.ScriptStackTrace); $exit = 1 } }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    if ($script:Foreign) {
        Out ("ABORTED: foreign instance ({0}); the registry key was NOT restored - the backup stays in {1}" -f $script:ForeignWhat, $backup); $exit = 2
    }
    else {
        Start-Sleep -Milliseconds 600
        $restored = Restore-Reg $backup $existed
        if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
        Out ("registry restored+identical: {0}" -f $restored)
        if (-not $restored) { $exit = 3 }
    }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { }
    $Mtx.ReleaseMutex()
}
exit $exit
