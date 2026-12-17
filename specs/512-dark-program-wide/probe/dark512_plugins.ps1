# Feature 512 material probe - the shipped plug-ins (agent M2; contract contracts\material.md).
# Captures, in Dark and in Default, the plug-ins' windows with a fixture file, every popup of their
# menu bars with every submenu, the configuration dialogs / sheets (Plugins Manager > Configure,
# every page) and the main dialogs one command opens. Nothing is judged here: the captures are the
# material of the independent UI reviewers; the ROWS lines are measurements only.
#
# MUST run through tools\run_on_hidden_desktop.ps1. Before anything else the probe takes the named
# mutex Local\Tandem512Probe (30 min, else exit 98), refuses when a tandemcommander.exe runs (exit
# 99), backs up the registry key and restores + verifies it on every exit path - except when a
# tandemcommander.exe the probe did not start appears: then it stops at once (its own instances
# killed), writes 'ABORTED: foreign instance' and leaves the key and the backup alone; run it again
# with -RestoreOnly when no foreign copy runs. A backup left by such a run makes every other run
# refuse (exit 96) until -RestoreOnly restored it.
# Fixture files only under %TEMP%\tc512probe_pl\. Every dialog is closed with Cancel / Escape.
#
# Output: probe\captures_<Label>\<id>__<theme>.png and probe\captures_<Label>\index_plugins.tsv
# (id, theme, file, window, what, state, notes; file '-' + 'NOT DRIVEN: ...' when not captured).
# ROWS (standard output = the -Log file of the hidden-desktop runner), per theme:
#   VIEW-LINE-<area>        light neutral pixels (every channel >= 110) in the rows between the menu
#                           bar's bottom and the client area's top (whole-window PrintWindow and the
#                           window DC), plus those rows' colours
#   MENU-ARROW-<area>-<pop> per popup row with a submenu: background, darkest pixel and most
#                           contrasting pixel of the arrow column (rightmost 20 px of the row)
#   ZOOM-COMBO-FOCUS        PictView's Zoom dialog: the combo box border colour, focused and not
#   SHEET-TABS-<plugin>     a configuration sheet's tab strip colour (page 0)
#   DEFAULT-SAME            (Label <> BeforeLabel) each Default capture against the before run's
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$Repo,
      [Parameter(Mandatory = $true)][string]$Label, [string]$Only = '', [string]$Themes = 'Dark,Default',
      [string]$BeforeLabel = 'before', [switch]$RestoreOnly)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'tc512_foreign.ps1') # the portable edition does not share the key
$Repo = [IO.Path]::GetFullPath($Repo)
$Exe = [IO.Path]::GetFullPath($Exe)
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\416-fluent-icon-set\probe\capture416_lib.ps1')

# ---- the mutex, before anything else -----------------------------------------------------------
$script:Mutex = New-Object Threading.Mutex($false, 'Local\Tandem512Probe')
$got = $false
Write-Output ("dark512_plugins {0}: waiting for the mutex Local\Tandem512Probe ({1})" -f $Label, (Get-Date -Format 'HH:mm:ss'))
try { $got = $script:Mutex.WaitOne([TimeSpan]::FromMinutes(30)) } catch [Threading.AbandonedMutexException] { $got = $true }
if (-not $got) { Write-Output 'REFUSED: another probe holds the mutex'; exit 98 }
Write-Output ("dark512_plugins {0}: mutex taken ({1})" -f $Label, (Get-Date -Format 'HH:mm:ss'))
function Release-Mutex { try { $script:Mutex.ReleaseMutex() } catch { } }
if (@(Get-Tc512KeyCopies).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; Release-Mutex; exit 99 }

$ProbeDir = Join-Path $Repo 'specs\512-dark-program-wide\probe'
$CapDir = Join-Path $ProbeDir ("captures_{0}" -f $Label)
$BeforeDir = Join-Path $ProbeDir ('captures_' + $BeforeLabel)
$IndexFile = Join-Path $CapDir 'index_plugins.tsv'
$Root = $TempRoot + '\tc512probe_pl'
$StartDir = $Root + '\right'
$Left = $Root + '\left'
$CfgKey = "$RegKey\Settings\Configuration"
$PopupClass = 'PopupMenuClass'
$NativeSettleMs = 1200
$backup = Join-Path $env:TEMP 'tc512pl_backup.reg'
$marker = $backup + '.existed'
$script:Foreign = $false
$script:Index = New-Object System.Collections.ArrayList
$script:Done = @{}
$script:CoreArrows = @{}
$script:OldIndex = [ordered]@{}

# ---- a backup left by an aborted run -------------------------------------------------------------
if ($RestoreOnly) {
    if (-not (Test-Path -LiteralPath $marker)) { Write-Output 'RESTORE: no backup of an aborted run - nothing to do'; Release-Mutex; exit 0 }
    $ex = ((Get-Content -LiteralPath $marker -TotalCount 1) -eq '1')
    $ok = Restore-Reg $backup $ex
    if ($ok) { Remove-Item -LiteralPath $backup, $marker -Force -ErrorAction SilentlyContinue }
    Write-Output ("RESTORE: registry restored from the aborted run's backup, identical: {0}" -f $ok)
    Release-Mutex; if ($ok) { exit 0 } else { exit 96 }
}
if (Test-Path -LiteralPath $marker) { Write-Output ("REFUSED: a backup of an aborted run exists ({0}) - run with -RestoreOnly first" -f $backup); Release-Mutex; exit 96 }

if (-not ('Pl512' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
public static class Pl512
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int left, top, right, bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int x, y; }
    [StructLayout(LayoutKind.Sequential)] public struct MENUBARINFO { public int cbSize; public RECT rcBar; public IntPtr hMenu; public IntPtr hwndMenu; public int flags; }
    [DllImport("user32.dll")] public static extern IntPtr GetMenu(IntPtr h);
    [DllImport("user32.dll")] public static extern int GetMenuItemCount(IntPtr m);
    [DllImport("user32.dll")] public static extern IntPtr GetSubMenu(IntPtr m, int pos);
    [DllImport("user32.dll")] public static extern uint GetMenuState(IntPtr m, uint id, uint flags);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetMenuStringW(IntPtr m, uint id, StringBuilder s, int n, uint flags);
    [DllImport("user32.dll")] public static extern bool GetMenuItemRect(IntPtr h, IntPtr m, uint item, out RECT r);
    [DllImport("user32.dll")] static extern bool GetMenuBarInfo(IntPtr h, int obj, int item, ref MENUBARINFO mbi);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint t, out IntPtr r);
    [DllImport("user32.dll")] static extern IntPtr GetWindowDC(IntPtr h);
    [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h, IntPtr dc);
    [DllImport("gdi32.dll")] static extern bool BitBlt(IntPtr d, int x, int y, int w, int h, IntPtr s, int sx, int sy, uint rop);
    [DllImport("user32.dll")] static extern bool RedrawWindow(IntPtr h, IntPtr r, IntPtr g, uint f);
    [DllImport("user32.dll")] static extern IntPtr GetWindowLongPtrW(IntPtr h, int i);
    [DllImport("user32.dll")] public static extern IntPtr GetWindow(IntPtr h, uint cmd);
    [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr h);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool attach);
    [DllImport("user32.dll")] static extern bool GetKeyboardState(byte[] k);
    [DllImport("user32.dll")] static extern bool SetKeyboardState(byte[] k);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("kernel32.dll")] static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll")] static extern IntPtr VirtualAllocEx(IntPtr p, IntPtr a, IntPtr size, uint type, uint prot);
    [DllImport("kernel32.dll")] static extern bool VirtualFreeEx(IntPtr p, IntPtr a, IntPtr size, uint type);
    [DllImport("kernel32.dll")] static extern bool WriteProcessMemory(IntPtr p, IntPtr a, byte[] b, IntPtr n, out IntPtr w);
    [DllImport("kernel32.dll")] static extern bool ReadProcessMemory(IntPtr p, IntPtr a, byte[] b, IntPtr n, out IntPtr r);

    public static long Send(IntPtr h, uint m, long w, long l) { IntPtr r; if (SendMessageTimeoutW(h, m, (IntPtr)w, (IntPtr)l, 0, 10000, out r) == IntPtr.Zero) return -999; return r.ToInt64(); }
    public static void Post(IntPtr h, uint m, long w, long l) { PostMessageW(h, m, (IntPtr)w, (IntPtr)l); }
    public static void Key(IntPtr h, int vk) { PostMessageW(h, 0x0100, (IntPtr)vk, (IntPtr)1); PostMessageW(h, 0x0101, (IntPtr)vk, unchecked((IntPtr)0xC0000001)); }
    public static long Style(IntPtr h) { return GetWindowLongPtrW(h, -16).ToInt64(); }
    public static string MenuText(IntPtr m, int pos) { var s = new StringBuilder(512); GetMenuStringW(m, (uint)pos, s, 512, 0x400); return s.ToString(); }
    public static RECT ItemRect(IntPtr m, int pos) { RECT r; if (!GetMenuItemRect(IntPtr.Zero, m, (uint)pos, out r)) { r = new RECT(); } return r; }
    public static RECT BarRect(IntPtr h) { var mbi = new MENUBARINFO(); mbi.cbSize = Marshal.SizeOf(typeof(MENUBARINFO)); if (!GetMenuBarInfo(h, unchecked((int)0xFFFFFFFD), 0, ref mbi)) return new RECT(); return mbi.rcBar; }
    public static POINT ClientOrigin(IntPtr h) { POINT p; p.x = 0; p.y = 0; ClientToScreen(h, ref p); return p; }

    // a key with modifiers (bit 1 Ctrl, bit 2 Shift): the probe thread shares the target thread's
    // input state and sets its key-state table - no real key press (the 118 / 147 method)
    public static string ModKey(IntPtr target, int vk, int mods)
    {
        uint pid; uint tid = GetWindowThreadProcessId(target, out pid);
        uint me = GetCurrentThreadId();
        if (!AttachThreadInput(me, tid, true)) return "AttachThreadInput failed " + Marshal.GetLastWin32Error();
        var saved = new byte[256]; GetKeyboardState(saved);
        try
        {
            var k = (byte[])saved.Clone();
            if ((mods & 2) != 0) { k[0x10] = k[0xA0] = 0x80; }
            if ((mods & 1) != 0) { k[0x11] = k[0xA2] = 0x80; }
            if (!SetKeyboardState(k)) return "SetKeyboardState failed";
            PostMessageW(target, 0x0100, (IntPtr)vk, (IntPtr)1);
            IntPtr r; SendMessageTimeoutW(target, 0, IntPtr.Zero, IntPtr.Zero, 0, 3000, out r);
            Thread.Sleep(300);
            return "ok";
        }
        finally
        {
            SetKeyboardState(saved);
            PostMessageW(target, 0x0101, (IntPtr)vk, unchecked((IntPtr)0xC0000001));
            AttachThreadInput(me, tid, false);
        }
    }
    // a list view's item text in another process (LVM_GETITEMTEXTW through a remote LVITEMW)
    public static string LvText(IntPtr lv, int item, int sub)
    {
        uint pid; GetWindowThreadProcessId(lv, out pid);
        IntPtr p = OpenProcess(0x0008 | 0x0010 | 0x0020 | 0x0400, false, pid);
        if (p == IntPtr.Zero) return "";
        IntPtr mem = VirtualAllocEx(p, IntPtr.Zero, (IntPtr)4096, 0x3000, 0x04);
        try
        {
            var b = new byte[96];
            BitConverter.GetBytes(1).CopyTo(b, 0);                       // mask LVIF_TEXT
            BitConverter.GetBytes(item).CopyTo(b, 4);
            BitConverter.GetBytes(sub).CopyTo(b, 8);
            BitConverter.GetBytes((long)mem + 1024).CopyTo(b, 24);       // pszText
            BitConverter.GetBytes(1000).CopyTo(b, 32);                    // cchTextMax
            IntPtr w; WriteProcessMemory(p, mem, b, (IntPtr)b.Length, out w);
            int n = (int)Send(lv, 0x1073, item, (long)mem);              // LVM_GETITEMTEXTW
            if (n <= 0) return "";
            var t = new byte[n * 2]; IntPtr r; ReadProcessMemory(p, mem + 1024, t, (IntPtr)t.Length, out r);
            return Encoding.Unicode.GetString(t);
        }
        finally { VirtualFreeEx(p, mem, IntPtr.Zero, 0x8000); CloseHandle(p); }
    }

    public static bool Repaint(IntPtr h) { return RedrawWindow(h, IntPtr.Zero, IntPtr.Zero, 0x0001 | 0x0004 | 0x0400 | 0x0080 | 0x0100); }
    public static bool RepaintTimed(IntPtr h, int ms) { var t = System.Threading.Tasks.Task.Run(() => Repaint(h)); return t.Wait(ms); }
    // the whole window (frame included) as the program paints it (PW_RENDERFULLCONTENT)
    // ---- feature 512 regression hunt: a truthful whole-window capture ----------------------------
    // On the hidden desktop PrintWindow(PW_RENDERFULLCONTENT) was measured returning a stale DWM
    // frame (a Configuration page blank or half painted, in Dark and in Default, on HEAD0 too) while
    // the window DC held the painted page at the same moment (diag512_paint.ps1). The client area of
    // each capture is therefore cross-checked against the window DC: when they differ in more than
    // 1 % of the sampled client pixels, the window DC's client area is used (unless it holds far less
    // content - a composited child such as WebView2) and the bitmap's Tag says so (index.tsv).
    [StructLayout(LayoutKind.Sequential)] public struct FxRECT { public int left, top, right, bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct FxPOINT { public int x, y; }
    [DllImport("user32.dll", EntryPoint = "GetWindowRect")] static extern bool FxGetWindowRect(IntPtr h, out FxRECT r);
    [DllImport("user32.dll", EntryPoint = "GetClientRect")] static extern bool FxGetClientRect(IntPtr h, out FxRECT r);
    [DllImport("user32.dll", EntryPoint = "ClientToScreen")] static extern bool FxClientToScreen(IntPtr h, ref FxPOINT p);
    [DllImport("user32.dll", EntryPoint = "GetWindowDC")] static extern IntPtr FxGetWindowDC(IntPtr h);
    [DllImport("user32.dll", EntryPoint = "ReleaseDC")] static extern int FxReleaseDC(IntPtr h, IntPtr dc);
    [DllImport("gdi32.dll", EntryPoint = "BitBlt")] static extern bool FxBitBlt(IntPtr d, int x, int y, int w, int h, IntPtr s, int sx, int sy, uint rop);
    public static int FxContent(Bitmap b, int x0, int y0, int x1, int y1)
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
    public static int FxDiff(Bitmap p, Bitmap q, int x0, int y0, int x1, int y1)
    {
        var dp = p.LockBits(new Rectangle(0, 0, p.Width, p.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb);
        int[] a = new int[p.Width * p.Height]; Marshal.Copy(dp.Scan0, a, 0, a.Length); p.UnlockBits(dp);
        var dq = q.LockBits(new Rectangle(0, 0, q.Width, q.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb);
        int[] b = new int[q.Width * q.Height]; Marshal.Copy(dq.Scan0, b, 0, b.Length); q.UnlockBits(dq);
        int n = 0;
        for (int y = Math.Max(0, y0); y < Math.Min(p.Height, y1); y += 2) for (int x = Math.Max(0, x0); x < Math.Min(p.Width, x1); x += 2) if ((a[y * p.Width + x] & 0xFFFFFF) != (b[y * p.Width + x] & 0xFFFFFF)) n++;
        return n;
    }
    // the paint cost of the captured window (maintainer's performance gate): a synchronous full
    // repaint (RDW_INVALIDATE|ERASE|FRAME|ALLCHILDREN|UPDATENOW) timed before each capture; Save-Cap
    // takes the median of the samples since the previous capture (perf.tsv)
    [DllImport("user32.dll", EntryPoint = "RedrawWindow")] static extern bool FxRedrawWindow(IntPtr h, IntPtr r, IntPtr g, uint f);
    static List<double> FxSamples = new List<double>();
    public static void FxMeasure(IntPtr h)
    {
        var sw = System.Diagnostics.Stopwatch.StartNew();
        FxRedrawWindow(h, IntPtr.Zero, IntPtr.Zero, 0x0001 | 0x0004 | 0x0400 | 0x0080 | 0x0100);
        lock (FxSamples) FxSamples.Add(sw.Elapsed.TotalMilliseconds);
        FxSettle(h);
    }
    // checker iteration 2 (C-1): the timed repaint above invalidates every child; a cross-thread
    // RDW_UPDATENOW returned before the children of the other thread had painted, and the capture right
    // after it showed a dialog's buttons unpainted (OK / Cancel / Help, a lower half) - on HEAD0 too
    // (sth1, Packers page) and with the window DC holding the painted buttons a moment later, nothing
    // pending. The capture therefore waits (up to 3 s, not timed) until no visible window of the tree
    // has a pending update region and the window's thread is back in its message loop (WM_NULL).
    [DllImport("user32.dll", EntryPoint = "GetUpdateRect")] static extern bool FxGetUpdateRect(IntPtr h, IntPtr r, bool erase);
    [DllImport("user32.dll", EntryPoint = "SendMessageTimeoutW")] static extern IntPtr FxSendTimeout(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint ms, out IntPtr res);
    public static int FxSettleWaits = 0;
    static bool FxPending(IntPtr h)
    {
        bool any = FxIsVisible(h) && FxGetUpdateRect(h, IntPtr.Zero, false);
        if (!any) FxEnumChildWindows(h, (c, l) => { if (FxIsVisible(c) && FxGetUpdateRect(c, IntPtr.Zero, false)) { any = true; return false; } return true; }, IntPtr.Zero);
        return any;
    }
    public static void FxSettle(IntPtr h)
    {
        var sw = System.Diagnostics.Stopwatch.StartNew();
        IntPtr res;
        for (int round = 0; sw.ElapsedMilliseconds < 3000; round++)
        {
            FxSendTimeout(h, 0, IntPtr.Zero, IntPtr.Zero, 0, 3000, out res); // WM_NULL: the thread is back in its loop
            if (!FxPending(h)) break;
            if (round == 0) System.Threading.Interlocked.Increment(ref FxSettleWaits);
            System.Threading.Thread.Sleep(20);
        }
    }
    public static string FxTakePaint()
    {
        lock (FxSamples)
        {
            if (FxSamples.Count == 0) return "";
            var s = new List<double>(FxSamples); FxSamples.Clear(); s.Sort();
            return string.Format(System.Globalization.CultureInfo.InvariantCulture, "{0:0.00}\t{1}", s[s.Count / 2], s.Count);
        }
    }
    public static Bitmap FxTruthful(IntPtr h, Bitmap pw)
    {
        try
        {
            FxRECT r; FxGetWindowRect(h, out r);
            FxRECT cr; FxGetClientRect(h, out cr);
            FxPOINT o; o.x = 0; o.y = 0; FxClientToScreen(h, ref o);
            int cx = o.x - r.left, cy = o.y - r.top, cw = cr.right, ch = cr.bottom;
            if (cw < 8 || ch < 8 || cx < 0 || cy < 0 || cx + cw > pw.Width || cy + ch > pw.Height) return pw;
            using (var s = new Bitmap(pw.Width, pw.Height, PixelFormat.Format32bppRgb))
            {
                using (var g = Graphics.FromImage(s)) { IntPtr dc = g.GetHdc(); IntPtr src = FxGetWindowDC(h); FxBitBlt(dc, 0, 0, pw.Width, pw.Height, src, 0, 0, 0x00CC0020); FxReleaseDC(h, src); g.ReleaseHdc(dc); }
                int a = FxContent(pw, cx, cy, cx + cw, cy + ch), b = FxContent(s, cx, cy, cx + cw, cy + ch);
                int diff = FxDiff(pw, s, cx, cy, cx + cw, cy + ch), total = ((cw + 1) / 2) * ((ch + 1) / 2);
                // checker round 1 (N-2): a missing OK / Cancel / Help strip is about 1 % of the client area -
                // the window DC is taken also below 1 % whenever it holds more content than PrintWindow
                if (diff > total / 100 || (diff > 0 && b > a))
                {
                    if (b * 2 >= a)
                    {
                        using (var g = Graphics.FromImage(pw)) { g.DrawImage(s, new Rectangle(cx, cy, cw, ch), new Rectangle(cx, cy, cw, ch), GraphicsUnit.Pixel); }
                        pw.Tag = string.Format("client area from the window DC: PrintWindow differed in {0} of {1} sampled client px (content {2} vs window DC {3}) - a stale DWM frame", diff, total, a, b);
                    }
                    else
                        pw.Tag = string.Format("PrintWindow kept: the window DC holds much less content ({0} vs {1}; a composited child such as WebView2)", b, a);
                }
            }
        }
        catch { }
        return pw;
    }
    // the visible top-level windows of the given processes and their child windows: one line per
    // window - level, class, control id, visible, text (InternalGetWindowText, no message sent), rect
    // relative to its top-level window
    public delegate bool FxEnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll", EntryPoint = "EnumWindows")] static extern bool FxEnumWindows(FxEnumProc p, IntPtr l);
    [DllImport("user32.dll", EntryPoint = "EnumChildWindows")] static extern bool FxEnumChildWindows(IntPtr h, FxEnumProc p, IntPtr l);
    [DllImport("user32.dll", EntryPoint = "GetWindowThreadProcessId")] static extern uint FxGetPid(IntPtr h, out uint pid);
    [DllImport("user32.dll", EntryPoint = "IsWindowVisible")] static extern bool FxIsVisible(IntPtr h);
    [DllImport("user32.dll", EntryPoint = "GetDlgCtrlID")] static extern int FxCtrlId(IntPtr h);
    [DllImport("user32.dll", EntryPoint = "GetClassNameW", CharSet = CharSet.Unicode)] static extern int FxClass(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", EntryPoint = "InternalGetWindowText", CharSet = CharSet.Unicode)] static extern int FxText(IntPtr h, StringBuilder s, int n);
    static string FxLine(string level, IntPtr h, FxRECT top)
    {
        var c = new StringBuilder(128); FxClass(h, c, 128);
        var t = new StringBuilder(256); FxText(h, t, 256);
        FxRECT r; FxGetWindowRect(h, out r);
        string txt = t.ToString().Replace('\t', ' ').Replace('\r', ' ').Replace('\n', ' ');
        return string.Format("{0}\t{1}\t{2}\t{3}\t{4}\t{5},{6},{7},{8}", level, c, FxCtrlId(h), FxIsVisible(h) ? 1 : 0, txt,
                             r.left - top.left, r.top - top.top, r.right - top.left, r.bottom - top.top);
    }
    public static string FxInventory(int[] pids)
    {
        var set = new HashSet<uint>(); foreach (int p in pids) set.Add((uint)p);
        var tops = new List<IntPtr>();
        FxEnumWindows((h, l) => { uint pid; FxGetPid(h, out pid); if (set.Contains(pid) && FxIsVisible(h)) tops.Add(h); return true; }, IntPtr.Zero);
        var sb = new StringBuilder();
        sb.Append("level\tclass\tid\tvisible\ttext\trect\n");
        foreach (var top in tops)
        {
            FxRECT tr; FxGetWindowRect(top, out tr);
            sb.Append(FxLine("top", top, tr)).Append('\n');
            FxEnumChildWindows(top, (c, l) => { sb.Append(FxLine("child", c, tr)).Append('\n'); return true; }, IntPtr.Zero);
        }
        return sb.ToString();
    }
    public static Bitmap Whole(IntPtr h)
    {
        FxMeasure(h);
        RECT r; GetWindowRect(h, out r);
        int w = Math.Max(1, r.right - r.left), hh = Math.Max(1, r.bottom - r.top);
        var bmp = new Bitmap(w, hh, PixelFormat.Format32bppRgb);
        using (var g = Graphics.FromImage(bmp)) { IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 2u); g.ReleaseHdc(dc); }
        return FxTruthful(h, bmp);
    }
    // checker iteration 3 preparation (C-1): visible push buttons of the window whose rectangle holds
    // fewer than 20 edge pixels in the capture - a dialog's OK / Cancel / Help not painted at that moment
    public static int UnpaintedButtons(IntPtr top, Bitmap b)
    {
        FxRECT tr; FxGetWindowRect(top, out tr);
        int[] px = Px(b); int bw = b.Width, bh = b.Height, n = 0;
        FxEnumChildWindows(top, (c, l) =>
        {
            if (!FxIsVisible(c)) return true;
            var s = new StringBuilder(32); FxClass(c, s, 32);
            if (s.ToString() != "Button") return true;
            long st = GetWindowLongPtrW(c, -16).ToInt64() & 0xF;
            if (st != 0 && st != 1) return true;
            FxRECT r; FxGetWindowRect(c, out r);
            int x0 = r.left - tr.left + 2, y0 = r.top - tr.top + 2, x1 = r.right - tr.left - 2, y1 = r.bottom - tr.top - 2;
            if (x1 - x0 < 16 || y1 - y0 < 8 || x0 < 0 || y0 < 0 || x1 >= bw || y1 >= bh) return true;
            int e = 0;
            for (int y = y0; y < y1 && e < 20; y++) for (int x = x0; x < x1 && e < 20; x++)
            {
                int p = px[y * bw + x], q = px[y * bw + x + 1], d = px[(y + 1) * bw + x];
                if (Math.Abs(Lum8(p) - Lum8(q)) > 24 || Math.Abs(Lum8(p) - Lum8(d)) > 24) e++;
            }
            if (e < 20) n++;
            return true;
        }, IntPtr.Zero);
        return n;
    }
    static int Lum8(int c) { return (((c >> 16) & 255) * 299 + ((c >> 8) & 255) * 587 + (c & 255) * 114) / 1000; }
    public static Bitmap WholeFlags(IntPtr h, uint flags)
    {
        RECT r; GetWindowRect(h, out r);
        int w = Math.Max(1, r.right - r.left), hh = Math.Max(1, r.bottom - r.top);
        var bmp = new Bitmap(w, hh, PixelFormat.Format32bppRgb);
        using (var g = Graphics.FromImage(bmp)) { IntPtr dc = g.GetHdc(); PrintWindow(h, dc, flags); g.ReleaseHdc(dc); }
        return bmp;
    }
    public static Bitmap WholeFlagsTimed(IntPtr h, uint flags, int ms) { var t = System.Threading.Tasks.Task.Run(() => WholeFlags(h, flags)); return t.Wait(ms) ? t.Result : null; }
    [DllImport("user32.dll")] static extern int GetDlgCtrlID(IntPtr h);
    [DllImport("user32.dll")] public static extern uint GetDpiForSystem();
    [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
    // a tab control's item text in another process (TCM_GETITEMW through a remote TCITEMW)
    public static string TabText(IntPtr tab, int item)
    {
        uint pid; GetWindowThreadProcessId(tab, out pid);
        IntPtr p = OpenProcess(0x0008 | 0x0010 | 0x0020 | 0x0400, false, pid);
        if (p == IntPtr.Zero) return "";
        IntPtr mem = VirtualAllocEx(p, IntPtr.Zero, (IntPtr)4096, 0x3000, 0x04);
        try
        {
            var b = new byte[64];
            BitConverter.GetBytes(1).CopyTo(b, 0);                        // mask TCIF_TEXT
            BitConverter.GetBytes((long)mem + 1024).CopyTo(b, 16);        // pszText
            BitConverter.GetBytes(500).CopyTo(b, 24);                     // cchTextMax
            IntPtr w; WriteProcessMemory(p, mem, b, (IntPtr)b.Length, out w);
            if (Send(tab, 0x133C, item, (long)mem) <= 0) return "";       // TCM_GETITEMW
            var t = new byte[1000]; IntPtr r; ReadProcessMemory(p, mem + 1024, t, (IntPtr)t.Length, out r);
            string sres = Encoding.Unicode.GetString(t); int z = sres.IndexOf('\0'); return z >= 0 ? sres.Substring(0, z) : sres;
        }
        finally { VirtualFreeEx(p, mem, IntPtr.Zero, 0x8000); CloseHandle(p); }
    }
    // selects a page of a tab control that is not a property sheet's: TCM_SETCURSEL and the
    // TCN_SELCHANGE notification its parent switches the page on (a remote NMHDR)
    public static RECT TabRect(IntPtr tab, int item)
    {
        var res = new RECT();
        uint pid; GetWindowThreadProcessId(tab, out pid);
        IntPtr p = OpenProcess(0x0008 | 0x0010 | 0x0020 | 0x0400, false, pid);
        if (p == IntPtr.Zero) return res;
        IntPtr mem = VirtualAllocEx(p, IntPtr.Zero, (IntPtr)4096, 0x3000, 0x04);
        try
        {
            if (Send(tab, 0x130A, item, (long)mem) == 0) return res;    // TCM_GETITEMRECT
            var t = new byte[16]; IntPtr r; ReadProcessMemory(p, mem, t, (IntPtr)16, out r);
            res.left = BitConverter.ToInt32(t, 0); res.top = BitConverter.ToInt32(t, 4); res.right = BitConverter.ToInt32(t, 8); res.bottom = BitConverter.ToInt32(t, 12);
            return res;
        }
        finally { VirtualFreeEx(p, mem, IntPtr.Zero, 0x8000); CloseHandle(p); }
    }
    // activates a window through its own thread's input state (AttachThreadInput + SetActiveWindow):
    // no real keyboard, no foreground change on the user's desktop
    [DllImport("user32.dll")] static extern IntPtr SetActiveWindow(IntPtr h);
    public static string Activate(IntPtr h)
    {
        uint pid; uint tid = GetWindowThreadProcessId(h, out pid); uint me = GetCurrentThreadId();
        if (!AttachThreadInput(me, tid, true)) return "AttachThreadInput failed";
        try { SetActiveWindow(h); return "ok"; } finally { AttachThreadInput(me, tid, false); }
    }
    public static int TabSelectNotify(IntPtr dlg, IntPtr tab, int item)
    {
        Send(tab, 0x130C, item, 0);                                       // TCM_SETCURSEL
        uint pid; GetWindowThreadProcessId(tab, out pid);
        IntPtr p = OpenProcess(0x0008 | 0x0010 | 0x0020 | 0x0400, false, pid);
        if (p == IntPtr.Zero) return -1;
        IntPtr mem = VirtualAllocEx(p, IntPtr.Zero, (IntPtr)4096, 0x3000, 0x04);
        try
        {
            int id = GetDlgCtrlID(tab);
            var b = new byte[24];
            BitConverter.GetBytes((long)tab).CopyTo(b, 0);
            BitConverter.GetBytes((long)id).CopyTo(b, 8);
            BitConverter.GetBytes(-551).CopyTo(b, 16);                    // TCN_SELCHANGE
            IntPtr w; WriteProcessMemory(p, mem, b, (IntPtr)b.Length, out w);
            Send(dlg, 0x004E, id, (long)mem);                             // WM_NOTIFY
            return (int)Send(tab, 0x130B, 0, 0);                          // TCM_GETCURSEL
        }
        finally { VirtualFreeEx(p, mem, IntPtr.Zero, 0x8000); CloseHandle(p); }
    }
    // a capture given up after 'ms' (null: blocked - File Comparator's Colors page in Dark, 511)
    public static Bitmap WholeTimed(IntPtr h, int ms) { var t = System.Threading.Tasks.Task.Run(() => Whole(h)); return t.Wait(ms) ? t.Result : null; }
    // the window's own surface read from its window DC (no repaint asked)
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
        var bmp = new Bitmap(w, hh, PixelFormat.Format32bppRgb);
        using (var g = Graphics.FromImage(bmp))
        {
            IntPtr dc = g.GetHdc(); IntPtr src = GetWindowDC(h);
            BitBlt(dc, 0, 0, w, hh, src, 0, 0, 0x00CC0020);
            ReleaseDC(h, src); g.ReleaseHdc(dc);
        }
        MaskFrame(h, bmp);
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
    public static int Diff(Bitmap a, Bitmap b)
    {
        if (a.Width != b.Width || a.Height != b.Height) return -1;
        int[] pa = Px(a), pb = Px(b); int n = 0;
        for (int i = 0; i < pa.Length; i++) if (pa[i] != pb[i]) n++;
        return n;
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
    // light neutral pixels (every channel >= lo, max-min < 24) inside x0..x1, y0..y1
    public static int Light(Bitmap b, int lo, int x0, int y0, int x1, int y1, out string colours)
    {
        int[] px = Px(b); int n = 0; var h = new Dictionary<int, int>();
        for (int y = Math.Max(0, y0); y < Math.Min(b.Height, y1); y++)
            for (int x = Math.Max(0, x0); x < Math.Min(b.Width, x1); x++)
            {
                int c = px[y * b.Width + x], r = (c >> 16) & 255, g = (c >> 8) & 255, bb = c & 255;
                if (r >= lo && g >= lo && bb >= lo && Math.Max(r, Math.Max(g, bb)) - Math.Min(r, Math.Min(g, bb)) < 24) { n++; int v; h.TryGetValue(c, out v); h[c] = v + 1; }
            }
        var sb = new StringBuilder(); var keys = new List<KeyValuePair<int, int>>(h); keys.Sort((p, q) => q.Value.CompareTo(p.Value));
        for (int i = 0; i < Math.Min(6, keys.Count); i++) sb.AppendFormat("#{0:X6}x{1} ", keys[i].Key, keys[i].Value);
        colours = sb.ToString().Trim();
        return n;
    }
    // each row y0..y1 (x0..x1): its colours, most frequent first (at most 3)
    public static string RowColours(Bitmap b, int x0, int x1, int y0, int y1)
    {
        int[] px = Px(b); var sb = new StringBuilder();
        for (int y = Math.Max(0, y0); y < Math.Min(b.Height, y1); y++)
        {
            var h = new Dictionary<int, int>();
            for (int x = Math.Max(0, x0); x < Math.Min(b.Width, x1); x++) { int c = px[y * b.Width + x]; int v; h.TryGetValue(c, out v); h[c] = v + 1; }
            var keys = new List<KeyValuePair<int, int>>(h); keys.Sort((p, q) => q.Value.CompareTo(p.Value));
            sb.AppendFormat("y{0}:", y);
            for (int i = 0; i < Math.Min(3, keys.Count); i++) sb.AppendFormat("#{0:X6}x{1}{2}", keys[i].Key, keys[i].Value, i + 1 < Math.Min(3, keys.Count) ? "," : "");
            sb.Append(' ');
        }
        return sb.ToString().Trim();
    }
    // the 1-px ring of a rectangle: its most frequent colour
    public static int RingMode(Bitmap b, int x0, int y0, int x1, int y1)
    {
        int[] px = Px(b); var h = new Dictionary<int, int>();
        x0 = Math.Max(0, x0); y0 = Math.Max(0, y0); x1 = Math.Min(b.Width, x1); y1 = Math.Min(b.Height, y1);
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++)
        {
            if (y != y0 && y != y1 - 1 && x != x0 && x != x1 - 1) continue;
            int c = px[y * b.Width + x]; int v; h.TryGetValue(c, out v); h[c] = v + 1;
        }
        int bg = 0, top = -1; foreach (var kv in h) if (kv.Value > top) { top = kv.Value; bg = kv.Key; }
        return bg;
    }
    // the arrow column ax0..x1 of a menu row x0..x1, y0..y1: the row's background (most frequent
    // colour), the darkest pixel and the pixel of the highest contrast to the background
    public static string Arrow(Bitmap b, int x0, int y0, int x1, int y1, int ax0, out double maxC, out int ink)
    {
        int[] px = Px(b); int w = b.Width;
        x0 = Math.Max(0, x0); y0 = Math.Max(0, y0); x1 = Math.Min(w, x1); y1 = Math.Min(b.Height, y1); ax0 = Math.Max(x0, ax0);
        maxC = 1; ink = 0;
        if (x1 <= x0 || y1 <= y0 || x1 <= ax0) return "empty";
        int bg = Mode(px, w, x0, y0, x1, y1);
        int dark = bg; double dl = Lum(bg); int best = bg;
        for (int y = y0; y < y1; y++) for (int x = ax0; x < x1; x++)
        {
            int c = px[y * w + x]; double l = Lum(c), k = Contrast(c, bg);
            if (l < dl) { dl = l; dark = c; }
            if (k > maxC) { maxC = k; best = c; }
            if (k > 1.12) ink++;
        }
        return string.Format("bg #{0:X6}, darkest #{1:X6} ({2:0.00}:1), most contrasting #{3:X6} {4:0.00}:1, ink px {5}", bg, dark, Contrast(dark, bg), best, maxC, ink);
    }
    // the text rows of a popup (bands of rows with a pixel differing from the popup's background,
    // from column xFrom on, inside an 'inset' frame, at least minH high): y0,h pairs
    public static int[] Bands(Bitmap b, int inset, int xFrom, int minH)
    {
        int[] px = Px(b); int w = b.Width, hgt = b.Height;
        int x0 = Math.Max(inset, xFrom), x1 = w - inset - 20, y0 = inset, y1 = hgt - inset;
        var list = new List<int>();
        if (x1 <= x0 || y1 <= y0) return list.ToArray();
        int bg = Mode(px, w, x0, y0, x1, y1);
        int start = -1;
        for (int y = y0; y <= y1; y++)
        {
            bool inkRow = false;
            if (y < y1) for (int x = x0; x < x1; x++) { int c = px[y * w + x]; if (c != bg && Contrast(c, bg) > 1.12) { inkRow = true; break; } }
            if (inkRow && start < 0) start = y;
            if (!inkRow && start >= 0) { if (y - start >= minH) { list.Add(start); list.Add(y - start); } start = -1; }
        }
        return list.ToArray();
    }
}
'@
}

# ---- helpers -------------------------------------------------------------------------------------
function Want([string]$S) { return (-not $Only) -or (@($Only.Split(',') | ForEach-Object { $_.Trim() }) -contains $S) }
function Rows([string]$RowId, [string]$Theme, [string]$Facts) { Out ("ROWS: {0} {1} {2}" -f $RowId, $Theme.ToUpper(), $Facts) }
function Slug([string]$S) { $x = ($S -replace '&', '' -replace "`t.*$", '').ToLower() -replace '[^a-z0-9]+', '-'; return $x.Trim('-') }
function Clean([string]$S) { return (($S -replace '&', '' -replace "`t.*$", '').Trim() -replace '\.\.\.$', '') }
function Mnemonic([string]$S) { $m = [regex]::Match($S, '&([^&])'); if ($m.Success) { return [int][char]::ToLower($m.Groups[1].Value[0]) }; return 0 }
function Tsv([string]$S) { if ($null -eq $S) { return '' }; return ($S -replace "[`t`r`n]+", ' ') }
function Add-Index([string]$Id, [string]$Theme, [string]$File, [string]$Window, [string]$What, [string]$State, [string]$Notes) {
    $key = "$Id|$Theme"
    if ($script:Done.ContainsKey($key)) {
        # the same entry captured again in this run: the newer line replaces the older
        $old = @($script:Index | Where-Object { $_.StartsWith("$Id`t$Theme`t") })
        foreach ($o in $old) { $script:Index.Remove($o) }
    }
    if ($script:OldIndex.Contains($key) -and $File -eq '-') {
        # recaptured as NOT DRIVEN: the old run's file of this entry goes (only this probe's own files)
        $of = $script:OldIndex[$key].Split("`t")[2]
        if ($of -ne '-' -and $of -notmatch '^core-' -and $of -match '^[a-z0-9][a-z0-9-]*__(dark|default)\.png$') { Remove-Item -LiteralPath (Join-Path $CapDir $of) -Force -ErrorAction SilentlyContinue }
    }
    [void]$script:Index.Add(((Tsv $Id), (Tsv $Theme), (Tsv $File), (Tsv $Window), (Tsv $What), (Tsv $State), (Tsv $Notes)) -join "`t")
    $script:Done[$key] = $File
    Write-IndexFile
}
function Write-IndexFile {
    # a run with -Only keeps the lines of the entries it did not capture again (the old index merged)
    $keep = @()
    if ($script:OldIndex.Count) { foreach ($k in @($script:OldIndex.Keys)) { if ($k -and -not $script:Done.ContainsKey([string]$k)) { $keep += $script:OldIndex[$k] } } }
    $lines = @("id`ttheme`tfile`twindow`twhat`tstate`tnotes") + $keep + @($script:Index)
    [IO.File]::WriteAllLines($IndexFile, [string[]]$lines, (New-Object Text.UTF8Encoding($false)))
}
function Save-Cap($Bmp, [string]$Id, [string]$Theme, [string]$Window, [string]$What, [string]$State = 'normal', [string]$Notes = '') {
    $file = "{0}__{1}.png" -f $Id, $Theme
    Save-Png $Bmp (Join-Path $CapDir $file)
    # feature 512 maintainer rules 2-3: the capture method's note and the child-window inventory
    if ($Bmp.Tag) { $Notes = if ($Notes) { "$Notes; $($Bmp.Tag)" } else { [string]$Bmp.Tag } }
    try { [IO.File]::WriteAllText((Join-Path $script:InvDir ("{0}__{1}.tsv" -f $Id, $Theme)), [Pl512]::FxInventory([int[]]@($Started)), (New-Object Text.UTF8Encoding($false))) } catch { }
    $pm = [Pl512]::FxTakePaint(); if ($pm) { try { [IO.File]::AppendAllText((Join-Path $script:InvDir 'perf.tsv'), ("{0}`t{1}`t{2}`n" -f $Id, $Theme, $pm)) } catch { } }
    Add-Index $Id $Theme $file $Window $What $State $Notes
    Out ("  captured {0} ({1}x{2})" -f $file, $Bmp.Width, $Bmp.Height)
}
function Not-Driven([string]$Id, [string]$Theme, [string]$Window, [string]$What, [string]$Reason) {
    Add-Index $Id $Theme '-' $Window $What '-' ('NOT DRIVEN: ' + $Reason)
    Out ("  NOT DRIVEN {0} {1}: {2}" -f $Id, $Theme, $Reason)
}
function Rect-Of([IntPtr]$H) { $r = New-Object Pl512+RECT; [void][Pl512]::GetWindowRect($H, [ref]$r); return $r }
# a capture that is fully painted: two captures 60 ms apart equal (at most 6 tries); each capture is
# given up after 15 s ($null: the window blocked the capture)
function Stable-Capture([IntPtr]$H, [int]$Flags = 2) {
    $a = [Pl512]::WholeFlagsTimed($H, [uint32]$Flags, 15000)
    if ($null -eq $a) { return $null }
    for ($i = 0; $i -lt 6; $i++) {
        Start-Sleep -Milliseconds 60
        $b = [Pl512]::WholeFlagsTimed($H, [uint32]$Flags, 15000)
        if ($null -eq $b) { return $a }
        $same = ([Pl512]::Diff($a, $b) -eq 0)
        $a.Dispose(); $a = $b
        if ($same) { break }
    }
    return $a
}
# a window captured after a timed repaint; $null when the repaint or the capture blocked
# checker iteration 3 preparation (C-1, C-2): see dark512_core.ps1 Fix-Unpainted
function Fix-Unpainted([IntPtr]$W, $B, [int]$Count, [scriptblock]$Grab, [scriptblock]$Measure) {
    if ($Count -le 0 -or $null -eq $B) { return $B }
    for ($k = 1; $k -le 3; $k++) {
        Start-Sleep -Milliseconds 500
        $c = & $Grab $W
        if ($null -eq $c -or $c.Width -ne $B.Width -or $c.Height -ne $B.Height) { if ($c) { $c.Dispose() }; continue }
        $left = & $Measure $W $c
        if ($left -eq 0) {
            $c.Tag = ("{0} push button(s) unpainted in the capture after the timed repaint - captured again from the window DC without a repaint ({1}. try, 500 ms apart)" -f $Count, $k)
            $B.Dispose(); return $c
        }
        $c.Dispose()
    }
    $t = ("{0} push button(s) unpainted in the capture, still after 3 window-DC tries" -f $Count)
    $B.Tag = if ($B.Tag) { "$($B.Tag); $t" } else { $t }
    return $B
}
function Cap-Win([IntPtr]$H, [string]$Id, [string]$Theme, [string]$Window, [string]$What, [string]$State = 'normal', [string]$Notes = '', [switch]$NoRepaint) {
    Guard-Mine
    if (-not [Drv098f]::IsWindow($H)) { Not-Driven $Id $Theme $Window $What 'the window is gone'; return $false }
    if (-not $NoRepaint) { if (-not [Pl512]::RepaintTimed($H, 15000)) { Not-Driven $Id $Theme $Window $What 'the repaint (RedrawWindow) blocked for 15 s (the program stayed responding?)'; return $false }; Start-Sleep -Milliseconds 300 }
    $b = Stable-Capture $H
    if ($null -eq $b) { Not-Driven $Id $Theme $Window $What 'the capture (PrintWindow) blocked for 15 s'; return $false }
    $b = Fix-Unpainted $H $b ([Pl512]::UnpaintedButtons($H, $b)) { param($w) [Pl512]::Surface($w) } { param($w, $x) [Pl512]::UnpaintedButtons($w, $x) }
    Save-Cap $b $Id $Theme $Window $What $State $Notes
    $b.Dispose()
    return $true
}

function Guard-Mine {
    # the maintainer's own instance must never run beside the probe's (they share the registry key);
    # the portable edition keeps its own hive and is not counted (tc512_foreign.ps1)
    foreach ($p in @(Get-Tc512KeyCopies)) {
        if ($Started -notcontains $p.Id) {
            $script:Foreign = $true
            $path = '?'; try { $path = $p.Path } catch { }
            throw ("FOREIGN: another tandemcommander.exe (pid {0}, {1}) runs" -f $p.Id, $path)
        }
    }
}
function Rethrow-Foreign { if ($script:Foreign) { throw 'FOREIGN' } }
function Wait-Until([scriptblock]$Cond, [double]$Seconds = 10) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); $n = 0
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (& $Cond) { return $true }; Start-Sleep -Milliseconds 150; if ((++$n % 20) -eq 0) { Guard-Mine } }
    return [bool](& $Cond)
}
function Sync([int]$Id) { [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000) }
function Start-P([string]$L, [string]$R) {
    Guard-Mine
    $a = @('-t', 'T512', '-l', ('"{0}"' -f $L), '-r', ('"{0}"' -f $R), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    if ((Get-Process -Id $p.Id).Path -ine $Exe) { throw "pid $($p.Id) is not $Exe" }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    Sync $p.Id
    Start-Sleep -Milliseconds 1500
    [void](Serve $p.Id 3)
    return $p.Id
}
function Stop-P([int]$Id) {
    if (-not (Test-Alive $Id)) { return }
    foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }
    Start-Sleep -Milliseconds 800
    [void][Drv098f]::PostMessageW((Get-Main $Id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 12 -and (Test-Alive $Id)) {
        # a question at the exit (a plug-in window still open ...): No / Cancel
        foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' })) { $b = Buttons $h | Where-Object { @(7, 2) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1; if ($b) { Click $b } }
        Start-Sleep -Milliseconds 300
    }
    if (Test-Alive $Id) { Out ("  pid {0} did not exit in 12 s - ended by the probe" -f $Id); Stop-Process -Id $Id -Force; Start-Sleep -Milliseconds 700 }
}
function New-Tops([int]$Id, $Known) { return @(Get-Tops $Id | Where-Object { $Known -notcontains $_ -and [Drv098f]::Cls($_) -ne '#32768' -and [Drv098f]::Cls($_) -ne $PopupClass }) }
function Wait-New([int]$Id, $Known, [double]$Seconds = 10, [string]$ClsRx = '') {
    $script:wn = [IntPtr]::Zero
    [void](Wait-Until { $n = @(New-Tops $Id $Known | Where-Object { -not $ClsRx -or [Drv098f]::Cls($_) -match $ClsRx }); if ($n.Count) { $script:wn = $n[0] }; $n.Count -gt 0 } $Seconds)
    if ($script:wn -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 500 }
    return $script:wn
}
# a plug-in's hot key (Ctrl+Shift+letter) in the left panel; the first new top-level window or Zero
function Open-ByKey([int]$Id, [int]$Vk, [double]$Seconds = 12, [string]$ClsRx = '') {
    $known = Get-Tops $Id
    $note = [Pl512]::ModKey((Get-LeftList $Id), $Vk, 3)
    if ($note -ne 'ok') { Out ("  key Ctrl+Shift+{0}: {1}" -f [char]$Vk, $note) }
    return (Wait-New $Id $known $Seconds $ClsRx)
}
function Open-Viewer512([int]$Id, [string]$File, [string]$ClsRx) {
    [void](Do-ChangeDir $Id $File); [void](Serve $Id 3); Sync $Id
    $known = Get-Tops $Id
    Post-Cmd (Get-Main $Id) 742
    $w = Wait-New $Id $known 40 $ClsRx
    if ($w -eq [IntPtr]::Zero) {
        $any = @(New-Tops $Id $known)
        foreach ($h in $any) { Out ("  F3 on {0} opened {1}" -f $File, (WinDesc $h)) }
        if ($any.Count) { return $any[0] }
        return [IntPtr]::Zero
    }
    Start-Sleep -Milliseconds 2500
    return $w
}
function Close-All-Popups([int]$Id, [IntPtr]$Owner) {
    foreach ($h in @(Popups-Any $Id)) { [Pl512]::Key($h, 0x1B) }
    if ($Owner -ne [IntPtr]::Zero) { [Pl512]::Post($Owner, 0x001F, 0, 0) }
    for ($w = 0; $w -lt 30 -and @(Popups-Any $Id | Where-Object { [Drv098f]::IsWindowVisible($_) }).Count; $w++) { Start-Sleep -Milliseconds 100 }
}
function Popups-Any([int]$Id) { return @([Drv098f]::Top([uint32]$Id) | Where-Object { $c = [Drv098f]::Cls($_); $c -eq $PopupClass -or $c -eq '#32768' }) }
function Wait-PopupsStable([int]$Id, [int]$Want, [double]$Seconds = 2.5) {
    $p = @()
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { $p = @(Popups-Any $Id | Where-Object { [Drv098f]::IsWindowVisible($_) }); if ($p.Count -ge $Want) { break }; Start-Sleep -Milliseconds 15 }
    if ($p.Count -lt $Want) { return @() }
    $prev = ''
    for ($s = 0; $s -lt 20; $s++) {
        $p = @(Popups-Any $Id | Where-Object { [Drv098f]::IsWindowVisible($_) })
        $cur = ($p | ForEach-Object { $q = Rect-Of $_; "{0}x{1}" -f ($q.right - $q.left), ($q.bottom - $q.top) }) -join ','
        $big = @($p | Where-Object { $q = Rect-Of $_; ($q.right - $q.left) -gt 30 -and ($q.bottom - $q.top) -gt 20 }).Count
        if ($p.Count -ge $Want -and $big -eq $p.Count -and $cur -eq $prev) { break }
        $prev = $cur; Start-Sleep -Milliseconds 30
    }
    Start-Sleep -Milliseconds 100
    return $p
}

# ---- menu measurements ---------------------------------------------------------------------------
# a native popup (#32768): the rows of its items that open a submenu (GetMenuItemRect while shown)
function Measure-NativeArrows($Bmp, [IntPtr]$Pop, [IntPtr]$HMenu, [string]$RowId, [string]$Theme) {
    $pr = Rect-Of $Pop; $n = [Pl512]::GetMenuItemCount($HMenu); $parts = @()
    for ($j = 0; $j -lt $n; $j++) {
        if ([Pl512]::GetSubMenu($HMenu, $j) -eq [IntPtr]::Zero) { continue }
        $r = [Pl512]::ItemRect($HMenu, $j)
        if ($r.right -le $r.left) { $parts += ("item {0}: no rectangle" -f $j); continue }
        $x0 = $r.left - $pr.left; $y0 = $r.top - $pr.top; $x1 = $r.right - $pr.left; $y1 = $r.bottom - $pr.top
        $mc = 0.0; $ink = 0
        $a = [Pl512]::Arrow($Bmp, $x0, $y0, $x1, $y1, $x1 - 20, [ref]$mc, [ref]$ink)
        $sel = if (([Pl512]::GetMenuState($HMenu, [uint32]$j, 0x400) -band 0x80) -ne 0) { ' [selected]' } else { '' }
        $nm = Clean ([Pl512]::MenuText($HMenu, $j)); if (-not $nm) { $nm = "item $j" }
        $parts += ("'{0}'{1} rows y{2}-{3}: {4}" -f $nm, $sel, $y0, $y1, $a)
    }
    if ($parts.Count) { Rows $RowId $Theme ($parts -join ' | ') }
    return $parts.Count
}
# a core popup (PopupMenuClass): text bands with ink in the arrow column (rightmost 20 px)
function Core-ArrowBands($Bmp, [string]$RowId, [string]$Theme, [switch]$NoRow) {
    $bands = [Pl512]::Bands($Bmp, 3, 26, 7)
    $res = @(); $parts = @()
    for ($i = 0; $i + 1 -lt $bands.Count; $i += 2) {
        $y0 = $bands[$i]; $h = $bands[$i + 1]
        $mc = 0.0; $ink = 0
        $x1 = $Bmp.Width - 3
        $a = [Pl512]::Arrow($Bmp, 3, $y0, $x1, $y0 + $h, $x1 - 20, [ref]$mc, [ref]$ink)
        if ($ink -ge 4) { $res += ($i / 2); $parts += ("row {0} y{1}+{2}: {3}" -f ($i / 2), $y0, $h, $a) }
    }
    if ($parts.Count -and -not $NoRow) { Rows $RowId $Theme (("{0} text rows; rows with ink in the arrow column (submenu arrows, heuristic): " -f ($bands.Count / 2)) + ($parts -join ' | ')) }
    return , @{ Rows = $res; Count = ($bands.Count / 2) }
}

# ---- native menu bars (Code View, MD View, Git Client, File Comparator, Disk Map, ...) -----------
# opens popup k of the window's menu bar (its mnemonic, else Alt-mode + Right x k + Down); with
# $Sel >= 0 also selects item Sel of the popup and opens its submenu (Right); returns the popups
function Open-Native([int]$Id, [IntPtr]$W, [int]$K, [int]$Letter, [int]$Sel = -1, [IntPtr]$Sub = [IntPtr]::Zero) {
    for ($attempt = 0; $attempt -lt 3; $attempt++) {
        Close-All-Popups $Id $W
        if ($Letter -and $attempt -lt 2) { [Pl512]::Post($W, 0x0112, 0xF100, $Letter) }
        else { [Pl512]::Post($W, 0x0112, 0xF100, 0); Start-Sleep -Milliseconds 200; for ($i = 0; $i -lt $K; $i++) { [Pl512]::Key($W, 0x27) }; [Pl512]::Key($W, 0x28) }
        $p = @(Wait-PopupsStable $Id 1)
        if (-not $p.Count) { continue }
        if ($Sel -lt 0) { return $p }
        $pop = $p[0]
        [void][Pl512]::Send($pop, 0x01E5, $Sel, 0)   # MN_SELECTITEM
        Start-Sleep -Milliseconds 120
        if ($Sub -ne [IntPtr]::Zero -and ([Pl512]::GetMenuState($Sub, [uint32]$Sel, 0x400) -band 0x80) -eq 0) {
            # the keyboard: Down until the item is selected
            for ($d = 0; $d -lt 40 -and ([Pl512]::GetMenuState($Sub, [uint32]$Sel, 0x400) -band 0x80) -eq 0; $d++) { [Pl512]::Key($pop, 0x28); Start-Sleep -Milliseconds 60 }
        }
        [Pl512]::Key($pop, 0x27)
        $p2 = @(Wait-PopupsStable $Id 2)
        if ($p2.Count -ge 2) { return $p2 }
    }
    return @()
}
function Scan-Native([int]$Id, [IntPtr]$W, [string]$Area, [string]$WinName, [string]$Theme) {
    $bar = [Pl512]::GetMenu($W)
    if ($bar -eq [IntPtr]::Zero) { Not-Driven "$Area-menu" $Theme $WinName 'menu bar' 'the window has no native menu bar (GetMenu)'; return }
    $n = [Pl512]::GetMenuItemCount($bar)
    if ($n -le 0) { Not-Driven "$Area-menu" $Theme $WinName 'menu bar' 'the menu bar has no items'; return }
    Out ("  {0} menu bar: {1} items: {2}" -f $Area, $n, ((0..($n - 1) | ForEach-Object { "'" + (Esc ([Pl512]::MenuText($bar, $_))) + "'" }) -join ' '))
    for ($k = 0; $k -lt $n; $k++) {
        Guard-Mine
        $sub = [Pl512]::GetSubMenu($bar, $k)
        if ($sub -eq [IntPtr]::Zero) { continue }
        $txt = [Pl512]::MenuText($bar, $k); $name = Clean $txt; $slug = Slug $txt
        if (-not $slug) { $slug = "item$k"; $name = "item $k" }
        $letter = Mnemonic $txt
        $mid = "$Area-menu-$slug"
        $p = @(Open-Native $Id $W $k $letter)
        if (-not $p.Count) { Not-Driven $mid $Theme ("{0} > {1} menu" -f $WinName, $name) 'popup' 'the popup did not open (SC_KEYMENU)'; continue }
        $pop = $p[0]
        Start-Sleep -Milliseconds $NativeSettleMs   # the owner-drawn rows of a dark popup paint late (before run: only the first rows captured)
        $hm = [IntPtr]([Pl512]::Send($pop, 0x01E1, 0, 0))   # MN_GETHMENU
        if ($hm -eq [IntPtr]::Zero -or $hm.ToInt64() -eq -999) { $hm = $sub }
        $b = Stable-Capture $pop
        $subs = @()
        if ($b) {
            Save-Cap $b $mid $Theme ("{0} > {1} menu" -f $WinName, $name) 'popup' 'normal' ("window class {0}; opened from the keyboard (first row selected)" -f [Drv098f]::Cls($pop))
            [void](Measure-NativeArrows $b $pop $hm ("MENU-ARROW-{0}-{1}" -f $Area, $slug) $Theme)
            $b.Dispose()
            Alt-Captures $pop $hm $mid $Theme ("{0} > {1} menu" -f $WinName, $name) ("MENU-ARROW-{0}-{1}" -f $Area, $slug)
        }
        $cnt = [Pl512]::GetMenuItemCount($hm)
        for ($j = 0; $j -lt $cnt; $j++) { if ([Pl512]::GetSubMenu($hm, $j) -ne [IntPtr]::Zero) { $subs += $j } }
        $pr0 = Rect-Of $pop
        Out ("  {0} items ({1}, popup {2}x{3}): {4}" -f $mid, $cnt, ($pr0.right - $pr0.left), ($pr0.bottom - $pr0.top), ((0..([Math]::Max(0, $cnt - 1)) | Where-Object { $cnt -gt 0 } | ForEach-Object { $ir = [Pl512]::ItemRect($hm, $_); "{0}:'{1}' state 0x{2:X}{3} y{4}-{5}" -f $_, (Esc (Clean ([Pl512]::MenuText($hm, $_)))), [Pl512]::GetMenuState($hm, [uint32]$_, 0x400), $(if ([Pl512]::GetSubMenu($hm, $_) -ne [IntPtr]::Zero) { ' sub' } else { '' }), ($ir.top - $pr0.top), ($ir.bottom - $pr0.top) }) -join '; '))
        $names = @{}; foreach ($j in $subs) { $names[$j] = [Pl512]::MenuText($hm, $j) }
        Close-All-Popups $Id $W
        foreach ($j in $subs) {
            Guard-Mine
            $sn = Clean $names[$j]; $ss = Slug $names[$j]; if (-not $ss) { $ss = "item$j"; $sn = "item $j" }
            $sid = "$Area-menu-$slug-sub-$ss"
            $q = @(Open-Native $Id $W $k $letter $j $hm)
            if ($q.Count -lt 2) { Not-Driven $sid $Theme ("{0} > {1} > {2}" -f $WinName, $name, $sn) ("submenu {0}" -f $sn) $(if (([Pl512]::GetMenuState($hm, [uint32]$j, 0x400) -band 3) -ne 0) { 'the item is disabled (grayed) - its submenu cannot open; the disabled row is in the popup capture' } else { 'the submenu did not open (MN_SELECTITEM / Down + Right)' }); continue }
            # the parent: the popup whose menu is $hm
            $par = $null; $chi = $null
            foreach ($h in $q) { if ([IntPtr]([Pl512]::Send($h, 0x01E1, 0, 0)) -eq $hm) { $par = $h } else { $chi = $h } }
            if (-not $par) { $par = $q[0]; $chi = $q[1] }
            Start-Sleep -Milliseconds $NativeSettleMs
            $bc = Stable-Capture $chi; $bp = Stable-Capture $par
            if ($bp) {
                Save-Cap $bp "$Area-menu-$slug-selected-$ss" $Theme ("{0} > {1} menu" -f $WinName, $name) ("popup, the row '{0}' (opens a submenu) selected from the keyboard" -f $sn) 'selected-row' 'the submenu is open beside it'
                [void](Measure-NativeArrows $bp $par $hm ("MENU-ARROW-{0}-{1}-selected-{2}" -f $Area, $slug, $ss) $Theme)
                $bp.Dispose()
            }
            if ($bc) {
                Save-Cap $bc $sid $Theme ("{0} > {1} > {2}" -f $WinName, $name, $sn) ("submenu {0}" -f $sn) 'normal' ("opened from the keyboard (Right); window class {0}" -f [Drv098f]::Cls($chi))
                $hc = [IntPtr]([Pl512]::Send($chi, 0x01E1, 0, 0))
                if ($hc -ne [IntPtr]::Zero -and $hc.ToInt64() -ne -999) { [void](Measure-NativeArrows $bc $chi $hc ("MENU-ARROW-{0}-{1}-{2}" -f $Area, $slug, $ss) $Theme) }
                $bc.Dispose()
                if ($hc -ne [IntPtr]::Zero -and $hc.ToInt64() -ne -999) { Alt-Captures $chi $hc $sid $Theme ("{0} > {1} > {2}" -f $WinName, $name, $sn) ("MENU-ARROW-{0}-{1}-{2}" -f $Area, $slug, $ss) }
                Alt-Captures $par $hm "$Area-menu-$slug-selected-$ss" $Theme ("{0} > {1} menu" -f $WinName, $name) ("MENU-ARROW-{0}-{1}-selected-{2}" -f $Area, $slug, $ss)
            }
            Close-All-Popups $Id $W
        }
    }
    Close-All-Popups $Id $W
}
# a native popup captured twice more: its window DC (BitBlt, what is on its surface) and
# PrintWindow without PW_RENDERFULLCONTENT (WM_PRINT) - the before run's Dark captures through
# PrintWindow(PW_RENDERFULLCONTENT) of the owner-drawn popups held only their first rows
function Alt-Captures([IntPtr]$Pop, [IntPtr]$HMenu, [string]$IdS, [string]$Theme, [string]$Window, [string]$RowId) {
    if (-not [Drv098f]::IsWindow($Pop)) { return }
    $s = [Pl512]::Surface($Pop)
    Save-Cap $s "$IdS-surface" $Theme $Window 'popup read from its window DC (BitBlt)' 'normal' 'second capture method: what is on the popup surface'
    [void](Measure-NativeArrows $s $Pop $HMenu ("{0}-SURFACE" -f $RowId) $Theme)
    $s.Dispose()
    $w = [Pl512]::WholeFlags($Pop, 0)
    Save-Cap $w "$IdS-wmprint" $Theme $Window 'popup through PrintWindow(0) (WM_PRINT)' 'normal' 'third capture method: the popup paints itself into the capture'
    [void](Measure-NativeArrows $w $Pop $HMenu ("{0}-WMPRINT" -f $RowId) $Theme)
    $w.Dispose()
}
# VIEW-LINE: the rows between the menu bar's bottom and the client area's top
function View-Line([IntPtr]$W, [string]$Area, [string]$Theme, [switch]$NoSave) {
    $bar = [Pl512]::BarRect($W)
    if ($bar.bottom -le $bar.top) { Rows "VIEW-LINE-$Area" $Theme 'no menu bar rectangle (GetMenuBarInfo failed)'; return }
    $wr = Rect-Of $W; $co = [Pl512]::ClientOrigin($W); $cr = New-Object Pl512+RECT; [void][Pl512]::GetClientRect($W, [ref]$cr)
    $y0 = $bar.bottom - $wr.top; $y1 = $co.y - $wr.top
    $x0 = $co.x - $wr.left; $x1 = $x0 + $cr.right
    $note = ''
    if ($y1 -le $y0) { $note = ' (no gap: the row just above the client area measured)'; $y0 = $y1 - 1 }
    [void][Pl512]::RepaintTimed($W, 10000); Start-Sleep -Milliseconds 400
    foreach ($kind in @('PrintWindow', 'WindowDC')) {
        $b = if ($kind -eq 'PrintWindow') { [Pl512]::WholeTimed($W, 15000) } else { [Pl512]::Surface($W) }
        if ($null -eq $b) { Rows "VIEW-LINE-$Area" $Theme "$kind capture blocked"; continue }
        $cols = ''
        $n = [Pl512]::Light($b, 110, $x0, $y0, $x1, $y1, [ref]$cols)
        $rc = [Pl512]::RowColours($b, $x0, $x1, [Math]::Max(0, $y0 - 2), $y1 + 2)
        Rows "VIEW-LINE-$Area" $Theme ("{0}: menu bar bottom y{1}, client top y{2}{3}; light neutral pixels in y{1}..y{4} x{5}..{6}: {7} [{8}]; row colours y{9}..y{10}: {11}" -f $kind, $y0, $y1, $note, ($y1 - 1), $x0, $x1, $n, $cols, [Math]::Max(0, $y0 - 2), ($y1 + 1), $rc)
        if ($kind -eq 'WindowDC' -and -not $NoSave) { Save-Cap $b "$Area-window-surface" $Theme ("{0} window" -f $Area) 'whole window read from the window DC (BitBlt, no repaint)' 'normal' 'second capture method for the row under the menu bar; on a hidden desktop the window DC can be stale or black - compare with the PrintWindow capture' }
        $b.Dispose()
    }
}

# ---- core-style menu bars (PictView, DB Viewer, Renamer: the core's CMenuBar / PopupMenuClass) ---
# (M-4 of the review: a core popup is captured through PrintWindow(0) = WM_PRINT - measured: its
# PW_RENDERFULLCONTENT capture lacked the rows after a submenu item (DB Viewer File: separator, Exit,
# the Other Files arrow; PictView File / View) while the window DC and WM_PRINT held them all; two
# successive captures must be pixel-equal)
# a click on the bar at x plus the keys given; the popups once 'Want' of them show
function Try-Open([int]$Id, [IntPtr]$Bar, [int]$X, [int[]]$Keys, [int]$Want) {
    for ($w = 0; $w -lt 30 -and @(Popups-Any $Id).Count; $w++) { Start-Sleep -Milliseconds 100 }
    $r = Rect-Of $Bar; $y = [int](($r.bottom - $r.top) / 2)
    $lp = [IntPtr](($y -shl 16) -bor $X)
    [void][Drv098f]::PostMessageW($Bar, 0x0201, [IntPtr]1, $lp)
    [void][Drv098f]::PostMessageW($Bar, 0x0202, [IntPtr]::Zero, $lp)
    foreach ($k in $Keys) { [Pl512]::Key($Bar, $k) }
    $p = @(Wait-PopupsStable $Id $Want 1.5)
    if ($p.Count -lt $Want) { return @() }
    $res = @()
    foreach ($h in ($p | Sort-Object { (Rect-Of $_).left })) { $res += [pscustomobject]@{ H = $h; Left = (Rect-Of $h).left; Bmp = (Stable-Capture $h 0) } }
    return $res
}
function Close-Core([int]$Id, $Got) {
    foreach ($q in $Got) { if ($q.Bmp) { $q.Bmp.Dispose() } }
    for ($w = 0; $w -lt 30 -and @(Popups-Any $Id).Count; $w++) { Start-Sleep -Milliseconds 100 }
}
function Scan-Core([int]$Id, [IntPtr]$Bar, [string]$Area, [string]$WinName, [string]$Theme) {
    $r = Rect-Of $Bar; $w = $r.right - $r.left
    $seen = @{}; $k = 0; $xs = @(); $miss = 0
    for ($x = 8; $x -lt $w - 4 -and $k -lt 12; $x += 8) {
        Guard-Mine
        $got = @(Try-Open $Id $Bar $x @() 1)
        if (-not $got.Count) { $miss++; if ($k -gt 0 -and $miss -ge 16) { break }; continue }
        $miss = 0
        $g = $got[0]
        if (-not $seen.ContainsKey($g.Left) -and $g.Bmp) {
            $seen[$g.Left] = 1; $k++; $xs += $x
            $mid = "$Area-menu-$k"
            Save-Cap $g.Bmp $mid $Theme ("{0} > menu {1} (from the left)" -f $WinName, $k) 'popup' 'normal' ("opened by a click on the menu bar at x {0}; the core's popup menu (PopupMenuClass)" -f $x)
            $ab = Core-ArrowBands $g.Bmp ("MENU-ARROW-{0}-{1}" -f $Area, $k) $Theme
            $script:CoreArrows["$Area|$k"] = $ab
        }
        Close-Core $Id $got
    }
    Out ("  {0} {1}: {2} popups at bar x {3}" -f $Area, $Theme, $k, ($xs -join ','))
    if (-not $k) { Not-Driven "$Area-menu" $Theme $WinName 'menu bar popups' 'no popup opened from a click on the menu bar'; return }
    # the submenus: Down x (row + 1) + Right (or Up x (rows - row) + Right) - two popups wanted
    for ($m = 1; $m -le $k; $m++) {
        $ab = $script:CoreArrows["$Area|$m"]
        $tryRows = @($ab.Rows); if ($ab.Count -gt 0 -and $tryRows -notcontains ($ab.Count - 1)) { $tryRows += ($ab.Count - 1) }
        foreach ($row in $tryRows) {
            $isArrow = @($ab.Rows) -contains $row
            Guard-Mine
            $sid = "$Area-menu-$m-sub-row$row"
            $got = @()
            $variants = @(@(@(0x28) * ($row + 1) + @(0x27)), @(@(0x26) * ($ab.Count - $row) + @(0x27)))
            foreach ($keys in $variants) {
                for ($try = 0; $try -lt 2 -and $got.Count -lt 2; $try++) { $got = @(Try-Open $Id $Bar $xs[$m - 1] ([int[]]$keys) 2) }
                if ($got.Count -ge 2) { break }
            }
            if ($got.Count -lt 2) {
                if ($isArrow) { Not-Driven $sid $Theme ("{0} > menu {1} > row {2}" -f $WinName, $m, $row) 'submenu' 'the submenu did not open from the keyboard (Down/Up + Right)' }
                Close-Core $Id $got; continue
            }
            if ($got[0].Bmp) {
                Save-Cap $got[0].Bmp "$Area-menu-$m-selected-row$row" $Theme ("{0} > menu {1}" -f $WinName, $m) ("popup, text row {0} (opens a submenu) selected from the keyboard" -f $row) 'selected-row' ('the submenu is open beside it' + $(if (-not $isArrow) { '; the row shows no submenu arrow in the closed popup (found by trying the last row)' } else { '' }))
                [void](Core-ArrowBands $got[0].Bmp ("MENU-ARROW-{0}-{1}-selected-row{2}" -f $Area, $m, $row) $Theme)
            }
            if ($got[1].Bmp) {
                Save-Cap $got[1].Bmp $sid $Theme ("{0} > menu {1} > row {2}" -f $WinName, $m, $row) ("submenu of text row {0}" -f $row) 'normal' 'opened from the keyboard (Right); its first row selected'
                [void](Core-ArrowBands $got[1].Bmp ("MENU-ARROW-{0}-{1}-row{2}" -f $Area, $m, $row) $Theme)
            }
            Close-Core $Id $got
        }
    }
}
# the core-style menu bar of a window: the topmost 'WinLib Universal Window2' descendant (inside a
# rebar when there is one) lower than 32 px
function Find-CoreBar([IntPtr]$W) {
    $rb = @(Get-Desc $W 'ReBarWindow32') | Select-Object -First 1
    $base = if ($rb) { $rb } else { $W }
    $c = @(Get-Desc $base 'WinLib Universal Window2' | Where-Object { $q = Rect-Of $_; ($q.bottom - $q.top) -lt 32 -and ($q.right - $q.left) -gt 60 })
    if ($c.Count) { return $c[0] }
    return [IntPtr]::Zero
}

# ---- the sections --------------------------------------------------------------------------------
function Viewer-Section([int]$Id, [string]$Theme, [string]$Area, [string]$File, [string]$ClsRx, [string]$WinName) {
    $v = Open-Viewer512 $Id $File $ClsRx
    if ($v -eq [IntPtr]::Zero) { Not-Driven "$Area-window" $Theme $WinName 'whole window' ("F3 on {0} opened no window" -f (Split-Path $File -Leaf)); return [IntPtr]::Zero }
    Out ("  {0}: {1}" -f $Area, (WinDesc $v))
    [void][Pl512]::ShowWindow($v, 9); [void][Cap416]::SetWindowPos($v, [IntPtr]::Zero, 40, 40, 1000, 700, 0x0014); Start-Sleep -Milliseconds 1500
    $cls = [Drv098f]::Cls($v)
    [void](Cap-Win $v "$Area-window" $Theme $WinName ("whole window with {0}" -f (Split-Path $File -Leaf)) 'normal' ("window class {0}; 1000x700" -f $cls))
    if ([Pl512]::GetMenu($v) -ne [IntPtr]::Zero) { View-Line $v $Area $Theme; Scan-Native $Id $v $Area $WinName $Theme }
    else {
        $bar = Find-CoreBar $v
        if ($bar -ne [IntPtr]::Zero) { Scan-Core $Id $bar $Area $WinName $Theme }
        else { Not-Driven "$Area-menu" $Theme $WinName 'menu bar' 'no menu bar found (neither GetMenu nor a core menu bar)' }
    }
    return $v
}
function Dialog-Cap([int]$Id, [IntPtr]$D, [string]$IdS, [string]$Theme, [string]$Window, [string]$What, [string]$Notes = '') {
    if ($D -eq [IntPtr]::Zero) { Not-Driven $IdS $Theme $Window $What 'no window opened'; return }
    Start-Sleep -Milliseconds 900
    [void](Cap-Win $D $IdS $Theme $Window $What 'normal' ("{0}; title '{1}'{2}" -f [Drv098f]::Cls($D), (Tail ([Drv098f]::Txt($D)) 60), $(if ($Notes) { '; ' + $Notes } else { '' })))
}
function Close-Dlg([IntPtr]$D) {
    if (-not [Drv098f]::IsWindow($D)) { return }
    Post-Cmd $D 2
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 3 -and [Drv098f]::IsWindow($D) -and [Drv098f]::IsWindowVisible($D)) { Start-Sleep -Milliseconds 100 }
    if ([Drv098f]::IsWindow($D) -and [Drv098f]::IsWindowVisible($D)) { [Pl512]::Key($D, 0x1B); Start-Sleep -Milliseconds 600 }
    if ([Drv098f]::IsWindow($D) -and [Drv098f]::IsWindowVisible($D)) { [void][Drv098f]::PostMessageW($D, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 600 }
}
# closes every window of the process but the main one (Cancel, then WM_CLOSE)
function Close-Others([int]$Id) {
    foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' })) { Close-Dlg $h }
    foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }
    [void](Wait-Until { @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass }).Count -eq 0 } 6)
}

function Sec-CodeView([int]$Id, [string]$T) { $v = @(Viewer-Section $Id $T 'codeview' (Join-Path $Left 'code.cpp') 'CodeView' 'Code View')[-1] }
function Sec-MdView([int]$Id, [string]$T) {
    $v = @(Viewer-Section $Id $T 'mdview' (Join-Path $Left 'readme.md') 'MDView' 'MD View')[-1]
}
function Sec-PictView([int]$Id, [string]$T) {
    $v = @(Viewer-Section $Id $T 'pictview' (Join-Path $Left 'image.png') 'PICTVIEW' 'PictView')[-1]
    if ($v -eq [IntPtr]::Zero) { return }
    # the Zoom dialog (CMD 101): the combo box not focused, then focused
    $known = Get-Tops $Id
    Post-Cmd $v 101
    $d = Wait-New $Id $known 10
    if ($d -eq [IntPtr]::Zero) { Not-Driven 'pictview-dlg-zoom' $T 'PictView > Zoom' 'whole dialog' 'the Zoom dialog did not open (command 101)'; return }
    Start-Sleep -Milliseconds 900
    $cb = @([Drv098f]::Kids($d) | Where-Object { [Drv098f]::Cls($_) -eq 'ComboBox' -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
    $ok = @([Drv098f]::Kids($d) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::GetDlgCtrlID($_) -eq 1 }) | Select-Object -First 1
    $vals = @{}
    foreach ($st in @('normal', 'focused')) {
        $target = if ($st -eq 'focused') { $cb } else { $ok }
        if ($target) { [void][Drv098f]::PostMessageW($d, 0x0028, $target, [IntPtr]1); Start-Sleep -Milliseconds 700 }   # WM_NEXTDLGCTL
        $idS = if ($st -eq 'focused') { 'pictview-dlg-zoom-combo-focused' } else { 'pictview-dlg-zoom' }
        $what = if ($st -eq 'focused') { 'whole dialog, control: the zoom combo box focused' } else { 'whole dialog (focus on OK)' }
        if (-not [Pl512]::RepaintTimed($d, 10000)) { Not-Driven $idS $T 'PictView > Zoom' $what 'the repaint blocked'; continue }
        Start-Sleep -Milliseconds 300
        $b = Stable-Capture $d
        if (-not $b) { Not-Driven $idS $T 'PictView > Zoom' $what 'the capture blocked'; continue }
        Save-Cap $b $idS $T 'PictView > Zoom' $what $st ''
        if ($cb) {
            $o = Rect-Of $d; $c = Rect-Of $cb
            $vals[$st] = [Pl512]::RingMode($b, $c.left - $o.left, $c.top - $o.top, $c.right - $o.left, $c.bottom - $o.top)
        }
        $b.Dispose()
    }
    if ($cb) { Rows 'ZOOM-COMBO-FOCUS' $T ("the combo box's 1-px border ring (most frequent colour): not focused #{0:X6}, focused #{1:X6}; combo style 0x{2:X}" -f $vals['normal'], $vals['focused'], [Pl512]::Style($cb)) }
    else { Rows 'ZOOM-COMBO-FOCUS' $T 'no combo box in the Zoom dialog' }
    Close-Dlg $d
}
# diagnosis (only with -Only diagpopup): how a core popup grows after a click on the menu bar
function Sec-DiagPopup([int]$Id, [string]$T) {
    $v = Open-Viewer512 $Id (Join-Path $Left 'data.csv') 'DBVIEWER'
    [void][Cap416]::SetWindowPos($v, [IntPtr]::Zero, 40, 40, 1000, 700, 0x0014); Start-Sleep -Milliseconds 1500
    $bar = Find-CoreBar $v
    foreach ($x in @(8, 8)) {
        $r = Rect-Of $bar; $y = [int](($r.bottom - $r.top) / 2); $lp = [IntPtr](($y -shl 16) -bor $x)
        [void][Drv098f]::PostMessageW($bar, 0x0201, [IntPtr]1, $lp); [void][Drv098f]::PostMessageW($bar, 0x0202, [IntPtr]::Zero, $lp)
        $sw = [Diagnostics.Stopwatch]::StartNew(); $prev = $null; $log = @()
        while ($sw.ElapsedMilliseconds -lt 2500) {
            $p = @(Popups-Any $Id | Where-Object { [Drv098f]::IsWindowVisible($_) })
            if ($p.Count) {
                $q = Rect-Of $p[0]; $b = [Pl512]::Whole($p[0])
                $d = if ($prev) { [Pl512]::Diff($prev, $b) } else { -2 }
                $log += ("{0}ms {1}x{2} diff {3} {4}" -f $sw.ElapsedMilliseconds, ($q.right - $q.left), ($q.bottom - $q.top), $d, [Cap416]::Stats($b))
                if ($prev) { $prev.Dispose() }; $prev = $b
            }
            else { $log += ("{0}ms none" -f $sw.ElapsedMilliseconds) }
            Start-Sleep -Milliseconds 25
        }
        Out ("  diag: " + ($log -join ' | '))
        if ($prev) { Save-Png $prev (Join-Path $CapDir 'diag-last.png'); $prev.Dispose() }
        $r = Rect-Of $bar; $y = [int](($r.bottom - $r.top) / 2); $lp = [IntPtr](($y -shl 16) -bor $x)
        [void][Drv098f]::PostMessageW($bar, 0x0201, [IntPtr]1, $lp); [void][Drv098f]::PostMessageW($bar, 0x0202, [IntPtr]::Zero, $lp)
        $p = @(Wait-PopupsStable $Id 1 1.5)
        if ($p.Count) {
            Start-Sleep -Milliseconds 150
            $a1 = [Pl512]::Surface($p[0]); $a2 = [Pl512]::WholeFlags($p[0], 0); $a3 = [Pl512]::WholeFlags($p[0], 1)
            Save-Png $a1 (Join-Path $CapDir 'diag-surface.png'); Save-Png $a2 (Join-Path $CapDir 'diag-wmprint.png'); Save-Png $a3 (Join-Path $CapDir 'diag-client.png')
            Out ("  diag alt: surface {0}; wmprint {1}" -f [Cap416]::Stats($a1), [Cap416]::Stats($a2))
        }
        Close-All-Popups $Id $v
    }
}
function Sec-DbViewer([int]$Id, [string]$T) { $v = Viewer-Section $Id $T 'dbviewer' (Join-Path $Left 'data.csv') 'DBVIEWER' 'DB Viewer' }
function Sec-PeViewer([int]$Id, [string]$T) {
    $v = Viewer-Section $Id $T 'peviewer' (Join-Path $Left 'small.dll') '' 'PE Viewer'
}
function Sec-FileComp([int]$Id, [string]$T) {
    [void](Do-ChangeDir $Id ($Root + '\fc')); [void](Serve $Id 3)
    Post-Cmd (Get-Main $Id) 842; Start-Sleep -Milliseconds 800; Sync $Id
    $h = Open-ByKey $Id 0x43
    if ($h -eq [IntPtr]::Zero) { Not-Driven 'filecomp-dlg-compare' $T 'File Comparator > Compare Files' 'whole dialog' 'Ctrl+Shift+C opened no window'; return }
    if ([Drv098f]::Cls($h) -eq '#32770') {
        Dialog-Cap $Id $h 'filecomp-dlg-compare' $T 'File Comparator > Compare Files' 'whole dialog (the two selected files)'
        $known = Get-Tops $Id
        Click-Ok $h
        $h = Wait-New $Id $known 20 'SFC Window Class'
    }
    if ($h -eq [IntPtr]::Zero -or [Drv098f]::Cls($h) -ne 'SFC Window Class') { Not-Driven 'filecomp-window' $T 'File Comparator' 'whole window' 'the comparator window did not appear'; return }
    [void](Wait-Until { [Drv098f]::Txt($h) -notmatch 'Computing' -and [Drv098f]::IsWindowEnabled($h) } 30)
    [void][Pl512]::ShowWindow($h, 9); [void][Cap416]::SetWindowPos($h, [IntPtr]::Zero, 40, 40, 1000, 700, 0x0014); Start-Sleep -Milliseconds 1500
    [void](Cap-Win $h 'filecomp-window' $T 'File Comparator' 'whole window with a.txt / b.txt (differences)' 'normal' '1000x700')
    if ([Pl512]::GetMenu($h) -ne [IntPtr]::Zero) { View-Line $h 'filecomp' $T; Scan-Native $Id $h 'filecomp' 'File Comparator' $T }
    else { Not-Driven 'filecomp-menu' $T 'File Comparator' 'menu bar' 'no native menu bar' }
}
function Sec-DiskMap([int]$Id, [string]$T) {
    [void](Do-ChangeDir $Id $Left); [void](Serve $Id 3)
    $h = Open-ByKey $Id 0x44 15 'Zar\.DM\.MainWin'
    if ($h -eq [IntPtr]::Zero) { Not-Driven 'diskmap-window' $T 'Disk Map' 'whole window' 'Ctrl+Shift+D opened no Disk Map window'; return }
    Start-Sleep -Seconds 4
    [void][Pl512]::ShowWindow($h, 9); [void][Cap416]::SetWindowPos($h, [IntPtr]::Zero, 40, 40, 1000, 700, 0x0014); Start-Sleep -Milliseconds 2000
    [void](Cap-Win $h 'diskmap-window' $T 'Disk Map' ("whole window, map of {0}" -f $Left) 'normal' '1000x700')
    if ([Pl512]::GetMenu($h) -ne [IntPtr]::Zero) { View-Line $h 'diskmap' $T; Scan-Native $Id $h 'diskmap' 'Disk Map' $T }
    else { Not-Driven 'diskmap-menu' $T 'Disk Map' 'menu bar' 'no native menu bar' }
}
function Sec-Regedt([int]$Id, [string]$T) {
    [void](Do-ChangeDir $Id 'reg:\HKEY_CURRENT_USER\Software\Microsoft'); [void](Serve $Id 4); Sync $Id; Start-Sleep -Milliseconds 1500
    $m = Get-Main $Id
    [void](Cap-Win $m 'regedt-panel' $T 'Registry Editor (in the left panel)' 'main window, the left panel at reg:\HKEY_CURRENT_USER\Software\Microsoft' 'normal' ("panel location: {0}" -f (Get-Loc $Id)))
    $h = Open-ByKey $Id 0x4A
    if ($h -eq [IntPtr]::Zero) { Not-Driven 'regedt-dlg-find' $T 'Registry Editor > Find' 'whole dialog' 'Ctrl+Shift+J (set by the probe on its menu item 1) opened no window'; return }
    Dialog-Cap $Id $h 'regedt-dlg-find' $T 'Registry Editor > Search Windows Registry' 'whole dialog'
    $bar = Find-CoreBar $h
    if ([Pl512]::GetMenu($h) -ne [IntPtr]::Zero) { Scan-Native $Id $h 'regedt-find' 'Registry Editor > Search' $T }
    elseif ($bar -ne [IntPtr]::Zero) { Scan-Core $Id $bar 'regedt-find' 'Registry Editor > Search' $T }
    Close-Dlg $h
}
function Sec-GitClient([int]$Id, [string]$T) {
    [void](Do-ChangeDir $Id ($Root + '\repo')); [void](Serve $Id 3)
    $h = Open-ByKey $Id 0x47 20 'TandemGitClientFrame'
    if ($h -eq [IntPtr]::Zero) { Not-Driven 'gitclient-window' $T 'Git Client' 'whole window' 'Ctrl+Shift+G opened no Git window'; return }
    [void][Pl512]::ShowWindow($h, 9); [void][Cap416]::SetWindowPos($h, [IntPtr]::Zero, 40, 40, 1100, 760, 0x0014)
    Start-Sleep -Seconds 5
    [void](Cap-Win $h 'gitclient-window' $T 'Git Client' 'whole window, the fixture repository (one commit, a changed and an untracked file)' 'normal' '1100x760')
    View-Line $h 'gitclient' $T
    Scan-Native $Id $h 'gitclient' 'Git Client' $T
}
function Sec-Renamer([int]$Id, [string]$T) {
    [void](Do-ChangeDir $Id ($Root + '\ren')); [void](Serve $Id 3)
    Post-Cmd (Get-Main $Id) 842; Start-Sleep -Milliseconds 800; Sync $Id
    $h = Open-ByKey $Id 0x52 15
    if ($h -eq [IntPtr]::Zero) { Not-Driven 'renamer-dlg' $T 'Renamer' 'whole dialog' 'Ctrl+Shift+R opened no window'; return }
    Start-Sleep -Milliseconds 1500
    Dialog-Cap $Id $h 'renamer-dlg' $T 'Renamer' 'whole dialog, three selected files'
    $bar = Find-CoreBar $h
    if ([Pl512]::GetMenu($h) -ne [IntPtr]::Zero) { Scan-Native $Id $h 'renamer' 'Renamer' $T }
    elseif ($bar -ne [IntPtr]::Zero) { Scan-Core $Id $bar 'renamer' 'Renamer' $T }
    else { Not-Driven 'renamer-menu' $T 'Renamer' 'menu bar' 'no menu bar found' }
    Close-Dlg $h
}
function Sec-Checksum([int]$Id, [string]$T) {
    [void](Do-ChangeDir $Id ($Root + '\cs\file.md5')); [void](Serve $Id 3)
    $h = Open-ByKey $Id 0x56 15
    if ($h -eq [IntPtr]::Zero) { Not-Driven 'checksum-dlg-verify' $T 'Checksum > Verify' 'whole dialog' 'Ctrl+Shift+V opened no window' }
    else {
        Start-Sleep -Seconds 3
        Dialog-Cap $Id $h 'checksum-dlg-verify' $T 'Checksum > Verify Checksums' 'whole dialog, file.md5 verified (one file, OK)'
        Close-Dlg $h; Close-Others $Id
    }
    [void](Do-ChangeDir $Id ($Root + '\cs\file.bin')); [void](Serve $Id 3)
    $h = Open-ByKey $Id 0x4B 15
    if ($h -eq [IntPtr]::Zero) { Not-Driven 'checksum-dlg-calculate' $T 'Checksum > Calculate' 'whole dialog' 'Ctrl+Shift+K (set by the probe on menu item 1) opened no window'; return }
    Start-Sleep -Seconds 3
    Dialog-Cap $Id $h 'checksum-dlg-calculate' $T 'Checksum > Calculate Checksums' 'whole dialog, file.bin'
    Close-Dlg $h; Close-Others $Id
}
function Sec-Ftp([int]$Id, [string]$T) {
    $h = Open-ByKey $Id 0x46 15
    Dialog-Cap $Id $h 'ftp-dlg-connect' $T 'FTP > Connect to FTP Server' 'whole dialog' 'the probe set the FTP bookmarks and histories aside (default list)'
    if ($h -ne [IntPtr]::Zero) { Close-Dlg $h; Close-Others $Id }
}
function Sec-Sftp([int]$Id, [string]$T) {
    $h = Open-ByKey $Id 0x53 15
    Dialog-Cap $Id $h 'sftp-dlg-connect' $T 'SFTP > Connect to SFTP Server' 'whole dialog' 'the probe set the SFTP bookmarks and known hosts aside'
    if ($h -ne [IntPtr]::Zero) { Close-Dlg $h; Close-Others $Id }
}
function Sec-Undelete([int]$Id, [string]$T) {
    $h = Open-ByKey $Id 0x55 15
    Dialog-Cap $Id $h 'undelete-dlg-restore' $T 'Undelete > Restore Deleted Files and Directories' 'whole dialog (first dialog of the command)'
    if ($h -ne [IntPtr]::Zero) { Close-Dlg $h; Close-Others $Id }
}
function Sec-FsPlugins([int]$Id, [string]$T) {
    foreach ($fs in @(@('folders', 'fld:', 'Folders (in the left panel)'), @('portables', 'pd:', 'Portables (in the left panel)'))) {
        [void](Do-ChangeDir $Id $fs[1])
        $msgs = Serve $Id 4
        Sync $Id; Start-Sleep -Milliseconds 1200
        $loc = Get-Loc $Id
        [void](Cap-Win (Get-Main $Id) ("{0}-panel" -f $fs[0]) $T $fs[2] ("main window, the left panel after Change Directory to '{0}'" -f $fs[1]) 'normal' ("panel location: {0}; windows answered: {1}" -f $loc, (Msgs $msgs)))
        [void](Do-ChangeDir $Id $Left); [void](Serve $Id 3)
    }
}

# the plug-ins' configuration (Plugins Manager > Configure, every plug-in whose button is enabled;
# every page of a sheet); File Comparator last (its Colors page blocks a repaint in Dark - 511)
$PluginKeys = [ordered]@{ 'peviewer0' = 'portable executable'; '7zip' = '7-?zip'; 'checksum' = 'checksum'; 'codeview' = 'code ?view'; 'dbviewer' = 'database|db ?view'; 'diskmap' = 'disk ?map'; 'filecomp' = 'file ?comp'; 'folders' = '^folders'; 'gitclient' = 'git'; 'sftp' = 'sftp'; 'ftp' = 'ftp'; 'mdview' = 'markdown|md ?view'; 'peviewer' = 'portable executable|pe ?view'; 'pictview' = 'pictview'; 'portables' = 'portable'; 'regedt' = 'registry'; 'renamer' = 'renamer'; 'tar' = '^tar'; 'uncab' = 'cab'; 'undelete' = 'undelete'; 'uniso' = 'iso'; 'zip' = '^zip' }
function Plugin-Key([string]$Name) { foreach ($k in $PluginKeys.Keys) { if ($Name -match $PluginKeys[$k]) { return ($k -replace '0$', '') } }; $s = Slug $Name; if ($s) { return $s }; return 'unknown' }
function Select-LvItem([IntPtr]$Lv, [int]$I) {
    [void][Pl512]::Send($Lv, 0x0100, 0x24, 1); [void][Pl512]::Send($Lv, 0x0101, 0x24, 0xC0000001)
    for ($j = 0; $j -lt $I; $j++) { [void][Pl512]::Send($Lv, 0x0100, 0x28, 1); [void][Pl512]::Send($Lv, 0x0101, 0x28, 0xC0000001) }
    Start-Sleep -Milliseconds 250
}
function Skipped-Pages([string]$Key, [string]$Name, [string]$T, [int]$From, [int]$N) {
    for ($q = $From; $q -lt $N; $q++) { Not-Driven ("{0}-config-{1}-page{1}" -f $Key, $q) $T ("Plugins Manager > Configure {0} > page {1}" -f $Name, ($q + 1)) 'whole sheet' 'not reached: an earlier page of this sheet blocked the program' }
}
# the tab strip of a captured sheet is there: pixels differing from the strip's own colour (511: a
# whole-window capture taken too early can miss the strip - FTP pages 0 and 3 in the first before run)
function Strip-Info($B, [IntPtr]$Sh, [IntPtr]$Tab, [IntPtr]$Pg) {
    $o = Rect-Of $Sh; $tr = Rect-Of $Tab
    $x0 = [Math]::Max(0, $tr.left - $o.left); $x1 = [Math]::Min($B.Width, $tr.right - $o.left); $y0 = [Math]::Max(0, $tr.top - $o.top)
    $yb = $y0 + 28
    if ($Pg -ne [IntPtr]::Zero) { $pr = Rect-Of $Pg; $yb = [Math]::Min($pr.top - $o.top, $y0 + 60) }
    $y1 = [Math]::Min($B.Height, $yb)
    if ($y1 -le $y0 -or $x1 -le $x0) { return @{ Ok = $false; Mode = 0; Other = 0; Rect = '' } }
    $px = [Pl512]::Px($B); $m = [Pl512]::Mode($px, $B.Width, $x0, $y0, $x1, $y1); $other = 0
    for ($y = $y0; $y -lt $y1; $y++) { for ($x = $x0; $x -lt $x1; $x++) { if ($px[$y * $B.Width + $x] -ne $m) { $other++ } } }
    return @{ Ok = ($other -ge 150); Mode = $m; Other = $other; Rect = ("x{0}..{1} y{2}..{3}" -f $x0, $x1, $y0, $y1) }
}
# every page of a configuration with a tab control: a property sheet (PSM_SETCURSEL) or a dialog
# with its own tab control (Git Client's options, M-2: TCM_SETCURSEL + TCN_SELCHANGE); each page
# captured once two captures are equal and its tab strip is painted (up to 4 tries, longer waits)
function Sheet-Pages([int]$Id, [IntPtr]$Sh, [string]$Key, [string]$Name, [string]$T) {
    $tab = @([Cap416]::Kids($Sh) | Where-Object { [Cap416]::Cls($_) -eq 'SysTabControl32' -and [Cap416]::GetParent($_) -eq $Sh }) | Select-Object -First 1
    $n = if ($tab) { [int][Pl512]::Send($tab, 0x1304, 0, 0) } else { 0 }
    $p0 = [Pl512]::Send($Sh, 0x0476, 0, 0)
    $isProp = ($p0 -ne 0 -and $p0 -ne -999)
    Out ("  {0} sheet '{1}': {2} pages, {3}" -f $Key, (Tail ([Drv098f]::Txt($Sh)) 60), $n, $(if ($isProp) { 'a property sheet' } else { 'a dialog with its own tab control' }))
    for ($page = 0; $page -lt $n; $page++) {
        Guard-Mine
        $pg = [IntPtr]::Zero; $title = ''; $sel = ''
        if ($isProp) {
            [void][Pl512]::Send($Sh, 0x0465, $page, 0); Start-Sleep -Milliseconds 700   # PSM_SETCURSEL
            $pg = [IntPtr]([Pl512]::Send($Sh, 0x0476, 0, 0))                           # PSM_GETCURRENTPAGEHWND
            if ($pg.ToInt64() -eq -999) { $pg = [IntPtr]::Zero }
            $title = if ($pg -ne [IntPtr]::Zero) { [Drv098f]::Txt($pg) } else { '' }
            $ps = Slug $title; if (-not $ps) { $ps = "page$page" }
        }
        else {
            # a click at the tab's own rectangle: the tab control selects it and notifies its parent
            $tr = [Pl512]::TabRect($tab, $page)
            $cx = [int](($tr.left + $tr.right) / 2); $cy = [int](($tr.top + $tr.bottom) / 2)
            Post-Click $tab $cx $cy; Start-Sleep -Milliseconds 900
            $cur = [int][Pl512]::Send($tab, 0x130B, 0, 0)
            $title = [Pl512]::TabText($tab, $page); $ps = "page$page"   # (ids of the first before run kept)
            $sel = "; selected by a click at its tab (x{0} y{1}); the tab control reports page {2}" -f $cx, $cy, $cur
        }
        $idS = "{0}-config-{1}-{2}" -f $Key, $page, $ps
        $win = "Plugins Manager > Configure {0} > page '{1}'" -f $Name, $title
        $b = $null; $tries = 0; $si = $null
        foreach ($wait in @(300, 700, 1200, 2000)) {
            $tries++
            if ($b) { $b.Dispose(); $b = $null }
            if (-not [Pl512]::RepaintTimed($Sh, 15000)) { Not-Driven $idS $T $win 'whole sheet' 'the repaint (RedrawWindow) of this page blocked the probe for 15 s - the program stays blocked; the rest of this sheet and section skipped (feature 511: File Comparator Colors in Dark)'; Skipped-Pages $Key $Name $T ($page + 1) $n; return $false }
            Start-Sleep -Milliseconds $wait
            $b = [Pl512]::WholeTimed($Sh, 15000)
            if ($null -eq $b) { Not-Driven $idS $T $win 'whole sheet' 'the capture (PrintWindow) of this page blocked for 15 s; the rest skipped'; Skipped-Pages $Key $Name $T ($page + 1) $n; return $false }
            Start-Sleep -Milliseconds 150
            $b2 = [Pl512]::WholeTimed($Sh, 15000)
            $same = $false
            if ($null -ne $b2) { $same = ([Pl512]::Diff($b, $b2) -eq 0); $b.Dispose(); $b = $b2 }
            $si = if ($tab) { Strip-Info $b $Sh $tab $pg } else { @{ Ok = $true; Mode = 0; Other = 0; Rect = '' } }
            if ($same -and $si.Ok) { break }
        }
        $note = "page {0} of {1}; capture try {2}{3}" -f ($page + 1), $n, $tries, $sel
        if (-not $si.Ok) {
            # the strip missing in every whole-window capture: the sheet's window DC instead, if it holds it
            $sf = [Pl512]::Surface($Sh); $s2 = if ($tab) { Strip-Info $sf $Sh $tab $pg } else { $si }
            if ($s2.Ok) { $b.Dispose(); $b = $sf; $si = $s2; $note += '; the whole-window captures lacked the tab strip - this one is read from the window DC (BitBlt)' }
            else { $sf.Dispose(); $note += '; the tab strip is missing in every capture (4 PrintWindow tries and the window DC)' }
        }
        Save-Cap $b $idS $T $win 'whole sheet' 'normal' $note
        if ($page -eq 0 -and $tab) { Rows "SHEET-TABS-$Key" $T ("tab strip ({0}) most frequent colour #{1:X6}, pixels of other colours {2}" -f $si.Rect, $si.Mode, $si.Other) }
        $b.Dispose()
    }
    return $true
}
function Sec-Sheets([int]$Id, [string]$T) {
    $pm = Open-ByCmd $Id 815
    if ($pm -eq [IntPtr]::Zero) { Not-Driven 'plugins-manager' $T 'Plugins Manager' 'whole dialog' 'the Plugins Manager did not open'; return }
    Start-Sleep -Milliseconds 800
    $lv = @([Cap416]::Kids($pm) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2601 }) | Select-Object -First 1
    $btn = @([Cap416]::Kids($pm) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2606 }) | Select-Object -First 1
    $cnt = [int][Pl512]::Send($lv, 0x1004, 0, 0)
    $items = @()
    for ($i = 0; $i -lt $cnt; $i++) { $nm = [Pl512]::LvText($lv, $i, 0); $items += [pscustomobject]@{ I = $i; Name = $nm; Key = (Plugin-Key $nm) } }
    Out ("  plugins manager: {0} plug-ins: {1}" -f $cnt, (($items | ForEach-Object { "{0}={1}" -f $_.Key, (Esc $_.Name) }) -join '; '))
    $order = @($items | Where-Object { $_.Key -ne 'filecomp' }) + @($items | Where-Object { $_.Key -eq 'filecomp' })
    foreach ($it in $order) {
        Guard-Mine
        if (-not [Drv098f]::IsWindow($pm)) { $pm = Open-ByCmd $Id 815; Start-Sleep -Milliseconds 800; $lv = @([Cap416]::Kids($pm) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2601 }) | Select-Object -First 1; $btn = @([Cap416]::Kids($pm) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2606 }) | Select-Object -First 1 }
        Select-LvItem $lv $it.I
        $idS = "{0}-config" -f $it.Key
        $win = "Plugins Manager > Configure {0}" -f $it.Name
        if (-not [Pl512]::IsWindowEnabled($btn)) { Add-Index $idS $T '-' $win 'configuration' '-' 'NOT DRIVEN: the Configure button is disabled for this plug-in (no configuration dialog)'; continue }
        $known = Get-Tops $Id
        Post-Cmd $pm 2606
        $sh = Wait-New $Id $known 15
        if ($sh -eq [IntPtr]::Zero) { Not-Driven $idS $T $win 'configuration' 'Configure opened no window'; continue }
        Start-Sleep -Milliseconds 1500
        $isSheet = @([Cap416]::Kids($sh) | Where-Object { [Cap416]::Cls($_) -eq 'SysTabControl32' -and [Cap416]::GetParent($_) -eq $sh }).Count -gt 0
        $alive = $true
        if ($isSheet) { $alive = Sheet-Pages $Id $sh $it.Key $it.Name $T }
        else {
            $alive = (Cap-Win $sh $idS $T $win 'whole dialog' 'normal' ("{0}; title '{1}'" -f [Drv098f]::Cls($sh), (Tail ([Drv098f]::Txt($sh)) 60)))
            # a dialog the configuration opens on top of itself (a second new window)
            foreach ($x in @(New-Tops $Id $known | Where-Object { $_ -ne $sh })) { [void](Cap-Win $x "$idS-more" $T $win 'a second window of the configuration' 'normal' ("title '{0}'" -f (Tail ([Drv098f]::Txt($x)) 60))) }
        }
        if (-not $alive) { Out ("  {0}: the program blocked - the section ends here" -f $it.Key); return }
        foreach ($x in @(New-Tops $Id $known)) { Close-Dlg $x }
        Start-Sleep -Milliseconds 500
    }
    Close-Dlg $pm
}

$Sections = [ordered]@{
    codeview = { param($i, $t) Sec-CodeView $i $t }; mdview = { param($i, $t) Sec-MdView $i $t }; pictview = { param($i, $t) Sec-PictView $i $t }
    dbviewer = { param($i, $t) Sec-DbViewer $i $t }; peviewer = { param($i, $t) Sec-PeViewer $i $t }; filecomp = { param($i, $t) Sec-FileComp $i $t }
    diskmap = { param($i, $t) Sec-DiskMap $i $t }; regedt = { param($i, $t) Sec-Regedt $i $t }; gitclient = { param($i, $t) Sec-GitClient $i $t }
    renamer = { param($i, $t) Sec-Renamer $i $t }; checksum = { param($i, $t) Sec-Checksum $i $t }; ftp = { param($i, $t) Sec-Ftp $i $t }
    sftp = { param($i, $t) Sec-Sftp $i $t }; undelete = { param($i, $t) Sec-Undelete $i $t }; fsplugins = { param($i, $t) Sec-FsPlugins $i $t }
    sheets = { param($i, $t) Sec-Sheets $i $t }; diagpopup = { param($i, $t) Sec-DiagPopup $i $t }
}
function Run-Section([string]$Name, [string]$T, [int]$Mode) {
    Out ("--- {0} {1} ({2})" -f $Name, $T, (Get-Date -Format 'HH:mm:ss'))
    & reg.exe add $CfgKey /v 'Theme Mode' /t REG_DWORD /d $Mode /f | Out-Null
    $id = 0
    try {
        $id = Start-P $Left $StartDir
        & $Sections[$Name] $id $T
    }
    catch {
        Rethrow-Foreign
        Out ("  SECTION FAILED {0} {1}: {2} @ {3}" -f $Name, $T, $_.Exception.Message, $_.ScriptStackTrace)
        Not-Driven "$Name-section" $T $Name 'the rest of the section' ("the section failed: {0}" -f $_.Exception.Message)
    }
    finally {
        if ($id -and -not $script:Foreign) { try { Stop-P $id } catch { Out ("  stop failed: " + $_.Exception.Message) } }
    }
}

# ---- M-6: a live theme switch with non-modal windows open ----------------------------------------
# one instance started in Default; Code View, MD View, PictView, the internal viewer (Alt+F3 on a text
# file), File Comparator, Git Client and the core's Find window opened; then the main window's
# commands 2944 (Dark) and 2943 (Default); every window captured after each step (0 = as opened in
# Default, 1 = after the switch to Dark, 2 = after the switch back), plus Code View's and File
# Comparator's View popup (window DC and WM_PRINT) and the row under the native menu bars
function Live-Popup([int]$Id, [IntPtr]$W, [string]$IdS, [string]$Theme, [string]$Window) {
    $bar = [Pl512]::GetMenu($W)
    if ($bar -eq [IntPtr]::Zero) { Not-Driven $IdS $Theme $Window 'View popup' 'no native menu bar'; return }
    $k = -1
    for ($i = 0; $i -lt [Pl512]::GetMenuItemCount($bar); $i++) { if ((Clean ([Pl512]::MenuText($bar, $i))) -eq 'View') { $k = $i; break } }
    if ($k -lt 0) { Not-Driven $IdS $Theme $Window 'View popup' 'no View item on the menu bar'; return }
    $act = [Pl512]::Activate($W); Start-Sleep -Milliseconds 400
    $p = @(Open-Native $Id $W $k (Mnemonic ([Pl512]::MenuText($bar, $k))))
    if (-not $p.Count) { Not-Driven $IdS $Theme $Window 'View popup' ("the popup did not open (window activated through its input queue: {0})" -f $act); return }
    Start-Sleep -Milliseconds $NativeSettleMs
    $sf = [Pl512]::Surface($p[0]); Save-Cap $sf $IdS $Theme $Window 'View popup read from its window DC (BitBlt)' 'normal' 'live switch; opened from the keyboard (first row selected)'; $sf.Dispose()
    $wp = [Pl512]::WholeFlags($p[0], 0); Save-Cap $wp "$IdS-wmprint" $Theme $Window 'View popup through PrintWindow(0) (WM_PRINT)' 'normal' 'live switch'; $wp.Dispose()
    Close-All-Popups $Id $W
}
function Run-Live {
    Out ("--- live (Default -> Dark -> Default) ({0})" -f (Get-Date -Format 'HH:mm:ss'))
    & reg.exe add $CfgKey /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    $id = 0
    try {
        # checker round 1 (N-1): in full runs the section failed at its start ("the program did not
        # show its main window") - the previous section's instance may still be ending; wait for
        # every started instance to be gone, and on a failed start log what the new instance showed
        # and try once more
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 30 -and @($Started | Where-Object { Test-Alive $_ }).Count) { Start-Sleep -Milliseconds 250 }
        Start-Sleep -Milliseconds 1500
        try { $id = Start-P $Left $StartDir }
        catch {
            if ($_.Exception.Message -notmatch 'main window') { throw }
            $last = @($Started)[-1]
            $tops = @(Get-Tops $last | ForEach-Object { "[{0} '{1}']" -f [Drv098f]::Cls($_), [Drv098f]::Txt($_) }) -join ' '
            Out ("  live: the first start showed no main window (pid {0}, alive {1}, windows: {2}) - started again" -f $last, (Test-Alive $last), $tops)
            try { Stop-P $last } catch { }
            Start-Sleep -Seconds 3
            $id = Start-P $Left $StartDir
        }
        $main = Get-Main $id
        $wins = [ordered]@{}
        $names = @{ codeview = 'Code View'; mdview = 'MD View'; pictview = 'PictView'; intviewer = 'Internal viewer (Alt+F3)'; filecomp = 'File Comparator'; gitclient = 'Git Client'; findwindow = 'Find (core)' }
        $wins['codeview'] = Open-Viewer512 $id (Join-Path $Left 'code.cpp') 'CodeView'
        $wins['mdview'] = Open-Viewer512 $id (Join-Path $Left 'readme.md') 'MDView'
        $wins['pictview'] = Open-Viewer512 $id (Join-Path $Left 'image.png') 'PICTVIEW'
        [void](Do-ChangeDir $id (Join-Path $Left 'notes.txt')); [void](Serve $id 3); Sync $id
        $known = Get-Tops $id; Post-Cmd $main 753   # CM_ALTVIEW
        $wins['intviewer'] = Wait-New $id $known 20
        [void](Do-ChangeDir $id ($Root + '\fc')); [void](Serve $id 3)
        Post-Cmd $main 842; Start-Sleep -Milliseconds 800; Sync $id
        $h = Open-ByKey $id 0x43
        if ($h -ne [IntPtr]::Zero -and [Drv098f]::Cls($h) -eq '#32770') { $known = Get-Tops $id; Click-Ok $h; $h = Wait-New $id $known 20 'SFC Window Class' }
        $wins['filecomp'] = $h
        if ($h -ne [IntPtr]::Zero) { [void](Wait-Until { [Drv098f]::Txt($h) -notmatch 'Computing' -and [Drv098f]::IsWindowEnabled($h) } 30) }
        [void](Do-ChangeDir $id ($Root + '\repo')); [void](Serve $id 3)
        $wins['gitclient'] = Open-ByKey $id 0x47 20 'TandemGitClientFrame'
        [void](Do-ChangeDir $id $Left); [void](Serve $id 3)
        $known = Get-Tops $id; Post-Cmd $main 741   # CM_FINDFILE
        $wins['findwindow'] = Wait-New $id $known 15
        $k = 0
        foreach ($a in @($wins.Keys)) {
            $w = $wins[$a]
            if ($w -eq [IntPtr]::Zero) { continue }
            Out ("  live {0}: {1}" -f $a, (WinDesc $w))
            [void][Pl512]::ShowWindow($w, 9)
            if ($a -eq 'findwindow') { [void][Cap416]::SetWindowPos($w, [IntPtr]::Zero, 60, 60, 0, 0, 0x0015) } else { [void][Cap416]::SetWindowPos($w, [IntPtr]::Zero, 30 + 20 * $k, 30 + 20 * $k, 1000, 700, 0x0014) }
            $k++
        }
        Start-Sleep -Seconds 3
        foreach ($step in @(@(0, 'default', 0), @(1, 'dark', 2944), @(2, 'default', 2943))) {
            Guard-Mine
            $n = $step[0]; $t = $step[1]
            if ($step[2]) { Post-Cmd $main $step[2]; Start-Sleep -Seconds 4; Sync $id; Start-Sleep -Milliseconds 800 }
            foreach ($a in @($wins.Keys)) {
                $w = $wins[$a]; $idS = "{0}-live-{1}-{2}" -f $a, $n, $t
                $what = @('whole window as opened in Default', 'whole window after the live switch Default -> Dark (command 2944)', 'whole window after the switch back Dark -> Default (command 2943)')[$n]
                if ($w -eq [IntPtr]::Zero) { Not-Driven $idS $t ("{0} (live switch)" -f $names[$a]) $what 'the window did not open'; continue }
                if (-not [Drv098f]::IsWindow($w)) { Not-Driven $idS $t ("{0} (live switch)" -f $names[$a]) $what 'the window closed during the switch'; continue }
                [void](Cap-Win $w $idS $t ("{0} (live switch)" -f $names[$a]) $what 'normal' ("window class {0}; one instance, the window stays open through the switches" -f [Drv098f]::Cls($w)))
                if ([Pl512]::GetMenu($w) -ne [IntPtr]::Zero) { View-Line $w ("{0}-live-{1}" -f $a, $n) $t -NoSave }
            }
            foreach ($a in @('codeview', 'filecomp')) {
                $w = $wins[$a]
                if ($w -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($w)) { Live-Popup $id $w ("{0}-live-{1}-{2}-menu-view" -f $a, $n, $t) $t ("{0} > View menu (live switch)" -f $names[$a]) }
            }
        }
    }
    catch {
        Rethrow-Foreign
        Out ("  SECTION FAILED live: {0} @ {1}" -f $_.Exception.Message, $_.ScriptStackTrace)
        Not-Driven 'live-section' 'default' 'live switch' 'the rest of the section' ("the section failed: {0}" -f $_.Exception.Message)
    }
    finally { if ($id -and -not $script:Foreign) { try { Stop-P $id } catch { Out ("  stop failed: " + $_.Exception.Message) } } }
}
# M-10: another DPI - only through a per-process seam, never the user's display settings
function Run-Dpi([string[]]$ThemeList) {
    $sys = [Pl512]::GetDpiForSystem()
    $reason = ("no per-process DPI seam: the program has no DPI override (no option, setting or test seam in src/), the hidden desktop shares the system DPI ({0} = {1} %), and the display scaling is the user's setting the probe must not change - owed to a person: a plug-in sheet tab strip and a viewer menu at 150 % on a real desktop" -f $sys, [int]($sys * 100 / 96))
    foreach ($t in $ThemeList) {
        Not-Driven 'dpi150-ftp-config-tabs' $t 'Plugins Manager > Configure FTP Client at 150 %' 'tab strip' $reason
        Not-Driven 'dpi150-codeview-menu-view' $t 'Code View > View menu at 150 %' 'popup with submenu arrows' $reason
    }
}

# ---- fixture -------------------------------------------------------------------------------------
function Run-Git([string]$Dir, [string[]]$A) {
    $ErrorActionPreference = 'Continue'
    $out = & git.exe -C $Dir -c user.name=Probe -c user.email=probe@example.invalid -c init.defaultBranch=main -c core.autocrlf=false -c commit.gpgsign=false @A 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($A -join ' ') + " failed: " + ($out -join ' ')) }
}
# the fixture removed (Git's object files are read-only)
function Remove-Fixture {
    if (-not [IO.Directory]::Exists($LP + $Root)) { return }
    foreach ($f in [IO.Directory]::EnumerateFiles($LP + $Root, '*', [IO.SearchOption]::AllDirectories)) { [IO.File]::SetAttributes($f, [IO.FileAttributes]::Normal) }
    [IO.Directory]::Delete($LP + $Root, $true)
}
function Make-Fixture {
    Remove-Fixture
    foreach ($d in @('left', 'right', 'fc', 'cs', 'ren', 'repo')) { NewDir ($Root + '\' + $d) }
    $a = New-Object Text.ASCIIEncoding
    [IO.File]::WriteAllText((Join-Path $Left 'code.cpp'), "// fixture of the 512 material probe`r`n#include <stdio.h>`r`n`r`nstatic int Sum(const int* v, int n)`r`n{`r`n    int s = 0;`r`n    for (int i = 0; i < n; i++)`r`n        s += v[i]; // add`r`n    return s;`r`n}`r`n`r`nint main()`r`n{`r`n    const int v[] = {1, 2, 3};`r`n    printf(`"%d\n`", Sum(v, 3));`r`n    return 0;`r`n}`r`n", $a)
    [IO.File]::WriteAllText((Join-Path $Left 'notes.txt'), "Plain text fixture.`r`nSecond line.`r`n", $a)
    [IO.File]::WriteAllText((Join-Path $Left 'readme.md'), "# Fixture heading`r`n`r`nA paragraph with **bold**, *italic* and ``code``.`r`n`r`n## List`r`n`r`n- one`r`n- two`r`n`r`n| Column | Value |`r`n|--------|-------|`r`n| a      | 1     |`r`n`r`n``````cpp`r`nint main() { return 0; }`r`n```````r`n`r`n> A quote.`r`n", $a)
    [IO.File]::WriteAllText((Join-Path $Left 'data.csv'), "Id,Name,Value`r`n1,Alpha,10`r`n2,Beta,20`r`n3,Gamma,30`r`n", $a)
    $img = New-Object Drawing.Bitmap 360, 260
    $gr = [Drawing.Graphics]::FromImage($img)
    $br = New-Object Drawing.Drawing2D.LinearGradientBrush((New-Object Drawing.Rectangle 0, 0, 360, 260), [Drawing.Color]::FromArgb(30, 60, 30), [Drawing.Color]::FromArgb(200, 170, 90), 45.0)
    $gr.FillRectangle($br, 0, 0, 360, 260)
    for ($q = 0; $q -lt 9; $q++) { $gr.FillEllipse([Drawing.Brushes]::DarkOliveGreen, $q * 40, 120 + ($q % 3) * 20, 60, 90) }
    $gr.Dispose(); $img.Save((Join-Path $Left 'image.png'), [Drawing.Imaging.ImageFormat]::Png); $img.Dispose()
    Copy-Item -LiteralPath (Join-Path $env:SystemRoot 'System32\version.dll') -Destination (Join-Path $Left 'small.dll')
    [IO.File]::WriteAllText($Root + '\fc\a.txt', "one`r`ntwo`r`nthree`r`nfour`r`nfive`r`n", $a)
    [IO.File]::WriteAllText($Root + '\fc\b.txt', "one`r`n2`r`nthree`r`nfour`r`nfive`r`nsix`r`n", $a)
    $bytes = New-Object byte[] 65536; (New-Object Random 512).NextBytes($bytes)
    [IO.File]::WriteAllBytes($Root + '\cs\file.bin', $bytes)
    $md5 = (Get-FileHash -LiteralPath ($Root + '\cs\file.bin') -Algorithm MD5).Hash.ToLower()
    [IO.File]::WriteAllText($Root + '\cs\file.md5', ("{0} *file.bin`n" -f $md5), $a)
    foreach ($f in @('one.txt', 'two.txt', 'three.txt')) { [IO.File]::WriteAllText(($Root + '\ren\' + $f), "x`r`n", $a) }
    $repo = $Root + '\repo'
    Run-Git $repo @('init', '-q')
    [IO.File]::WriteAllText($repo + '\readme.txt', "fixture`n", $a)
    [IO.File]::WriteAllText($repo + '\main.c', "int main(void) { return 0; }`n", $a)
    Run-Git $repo @('add', '-A')
    Run-Git $repo @('commit', '-q', '-m', 'Initial commit')
    [IO.File]::WriteAllText($repo + '\readme.txt', "fixture`nchanged line`n", $a)
    [IO.File]::WriteAllText($repo + '\new.txt', "untracked`n", $a)
}
# the probe's own state of the (backed-up) key: English, no exit question, two hot keys on plug-in
# menu items without one, the network plug-ins' bookmarks and histories and Git Client's saved tabs
# and recent list set aside (privacy of the captures, reproducible lists)
function Set-ProbeConfig {
    Set-Config
    $plugins = 'HKCU:\Software\Tandem Commander\Settings\Plugins'
    $notes = @()
    if (Test-Path $plugins) {
        foreach ($k in @(Get-ChildItem $plugins)) {
            $dll = (Get-ItemProperty $k.PSPath -ErrorAction SilentlyContinue).DLL
            foreach ($m in @(@{ Dll = 'regedt\.spl$'; Id = 1; Key = 0x1034A }, @{ Dll = 'checksum\.spl$'; Id = 1; Key = 0x1034B })) {
                if ($dll -notmatch $m.Dll) { continue }
                $menu = Join-Path $k.PSPath 'Menu'
                if (-not (Test-Path $menu)) { $notes += ("{0}: no Menu key" -f $dll); continue }
                foreach ($mi in @(Get-ChildItem $menu)) { if ((Get-ItemProperty $mi.PSPath -ErrorAction SilentlyContinue).ID -eq $m.Id) { Set-ItemProperty -LiteralPath $mi.PSPath -Name 'HotKey' -Value $m.Key -Type DWord; $notes += ("{0} item {1}: hot key 0x{2:X}" -f (Split-Path $dll -Leaf), $m.Id, $m.Key) } }
            }
        }
    }
    $pc = "$RegKey\Settings\Plugins Configuration"
    foreach ($s in @('FTP\Bookmarks', 'FTP\Command History', 'FTP\Host Address History', 'FTP\Init Path History', 'SFTP\Bookmarks', 'SFTP\Known Hosts', 'GITCLIENT\Recent')) { & cmd.exe /c "reg delete `"$pc\$s`" /f >nul 2>&1" }
    foreach ($v in @('OpenTabs', 'OpenTabsActive')) { & cmd.exe /c "reg delete `"$pc\GITCLIENT`" /v $v /f >nul 2>&1" }
    & cmd.exe /c "reg delete `"$pc\GITCLIENT\Options`" /v GitPath /f >nul 2>&1"
    Out ("probe configuration: English, hot keys [{0}]; FTP / SFTP bookmarks and histories, Git Client tabs / recent / GitPath set aside" -f ($notes -join '; '))
}

# ---- run -----------------------------------------------------------------------------------------
$existed = $false
$exitCode = 0
try {
    [void][IO.Directory]::CreateDirectory($CapDir)
    $script:InvDir = Join-Path $CapDir 'inventory'
    [void][IO.Directory]::CreateDirectory($script:InvDir)
    # the folder is shared with the core probe (M1): only the files this probe wrote before (the
    # 'file' column of its own index_plugins.tsv, plug-in ids only, never core-*) are removed
    # (not $oldIndex: PowerShell names are case-insensitive - that is $script:OldIndex)
    $oldIndexFile = Join-Path $CapDir 'index_plugins.tsv'
    if ($Only -and (Test-Path -LiteralPath $oldIndexFile)) {
        foreach ($line in @(Get-Content -LiteralPath $oldIndexFile -Encoding UTF8 | Select-Object -Skip 1)) { $f = $line.Split("`t"); if ($f.Count -ge 3) { $script:OldIndex["{0}|{1}" -f $f[0], $f[1]] = $line } }
        Out ("-Only run: {0} lines of the old index_plugins.tsv kept unless captured again" -f $script:OldIndex.Count)
    }
    elseif (Test-Path -LiteralPath $oldIndexFile) {
        foreach ($line in @(Get-Content -LiteralPath $oldIndexFile -Encoding UTF8 | Select-Object -Skip 1)) {
            $f = $line.Split("`t")
            if ($f.Count -lt 3 -or $f[2] -eq '-' -or $f[2] -notmatch '^[a-z0-9][a-z0-9-]*__(dark|default)\.png$' -or $f[2] -match '^core-') { continue }
            $p = Join-Path $CapDir $f[2]
            if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Force }
        }
    }
    $script:IndexReady = $true
    $existed = Backup-Reg $backup
    Set-Content -LiteralPath $marker -Value $(if ($existed) { '1' } else { '0' })
    $script:BackedUp = $true
    Out ("dark512_plugins {0} on {1}; OS {2}; registry key existed {3}, backup {4}" -f $Label, $Exe, [Environment]::OSVersion.Version, $existed, $backup)
    Make-Fixture
    Set-ProbeConfig
    $themeList = @($Themes.Split(',') | ForEach-Object { $_.Trim().ToLower() } | Where-Object { $_ })
    foreach ($t in $themeList) {
        $mode = if ($t -eq 'dark') { 1 } else { 0 }
        # (Want $s) in parentheses: without them '-and (...)' went to Want as arguments and diagpopup ran in full runs
        foreach ($s in $Sections.Keys) { if ((Want $s) -and ($s -ne 'diagpopup' -or $Only)) { Guard-Mine; Run-Section $s $t $mode } }
    }
    if (Want 'live') { Guard-Mine; Run-Live }
    if (Want 'dpi') { Run-Dpi $themeList }
    # DEFAULT-SAME: the Default captures of this label against the before run's
    if ($Label -ne $BeforeLabel -and (Test-Path -LiteralPath (Join-Path $BeforeDir 'index_plugins.tsv'))) {
        foreach ($line in @(Get-Content -LiteralPath (Join-Path $BeforeDir 'index_plugins.tsv') -Encoding UTF8 | Select-Object -Skip 1)) {
            $f = $line.Split("`t")
            if ($f.Count -lt 3 -or $f[1] -ne 'default' -or $f[2] -eq '-') { continue }
            $a = Join-Path $BeforeDir $f[2]; $b = Join-Path $CapDir $f[2]
            if (-not (Test-Path -LiteralPath $b)) { Rows 'DEFAULT-SAME' 'default' ("{0}: missing in this run" -f $f[2]); continue }
            $x = New-Object Drawing.Bitmap $a; $y = New-Object Drawing.Bitmap $b
            $d = [Pl512]::Diff($x, $y); $x.Dispose(); $y.Dispose()
            Rows 'DEFAULT-SAME' 'default' ("{0}: {1} pixels differ from {2} (-1: another size)" -f $f[2], $d, $BeforeLabel)
        }
    }
}
catch {
    if (-not $script:Foreign) { Out ("PROBE ERROR: {0} @ {1}" -f $_.Exception.Message, $_.ScriptStackTrace); $exitCode = 1 }
}
finally {
    if ($script:Foreign) {
        foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
        Out ("ABORTED: foreign instance - a tandemcommander.exe the probe did not start appeared; the probe's own instances were ended, the registry key was NOT touched; backup kept at {0} - run again with -RestoreOnly when no foreign copy runs" -f $backup)
        $exitCode = 97
    }
    else {
        foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
        Start-Sleep -Milliseconds 800
        $restored = $false
        if (Test-Path -LiteralPath $marker) {
            $restored = Restore-Reg $backup $existed
            if ($restored) { Remove-Item -LiteralPath $backup, $marker -Force -ErrorAction SilentlyContinue }
        }
        if ($script:BackedUp) { Out ("registry restored+identical: {0}" -f $restored) } else { Out 'registry: not backed up by this run (it ended before the backup) - not touched' }
        if ($script:BackedUp -and -not $restored -and -not $exitCode) { $exitCode = 2 }
    }
    try { Remove-Fixture } catch { Out ("fixture not removed: " + $_.Exception.Message) }
    if ($script:IndexReady) { try { Write-IndexFile } catch { } }
    $nd = @($script:Index | Where-Object { $_ -match "`tNOT DRIVEN" }).Count
    Out ("index: {0} lines ({1} NOT DRIVEN) in {2}" -f $script:Index.Count, $nd, $IndexFile)
    Release-Mutex
}
exit $exitCode
