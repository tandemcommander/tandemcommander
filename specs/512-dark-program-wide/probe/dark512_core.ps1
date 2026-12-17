# Feature 512 material probe, the core (agent M1; contract contracts\material.md).
# Captures the program's core windows in Dark (the subject) and Default (the control) for the UI
# review: the main window, every popup of the main menu bar and its submenus, the panels' context
# menus, the drive menu, every page of Configuration with control states, the core's dialogs one
# command opens, a live theme switch with Configuration open. Nothing is changed: every dialog is
# closed with Cancel / Escape / No; the fixture lives under %TEMP%\tc512probe only.
# MUST run through tools\run_on_hidden_desktop.ps1. Pure ASCII.
#
# Rows (ROWS: lines in the log, per theme):
#   CHECK-config-<page>   pixels of a strongly saturated colour (chroma > 60) inside the glyph squares
#                         of the page's checked checkboxes (the accent fill)
#   FIELD-REST[-combo] / FIELD-FOCUS-edit / FIELD-FOCUS-combo   the most frequent colour of the
#                         outer 1 px ring and the 2nd ring of an edit / combo box at rest and focused,
#                         read from a PrintWindow capture and from the window's own surface (BitBlt)
#   GROUP-<dialog>        a group box's frame line colour and its contrast to the dialog face
#   DEFAULT-SAME          (a label other than -BeforeLabel) Default captures equal to the before run's
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$Repo,
      [Parameter(Mandatory = $true)][string]$Label, [string]$Only = '', [string]$Themes = 'Dark,Default',
      [string]$BeforeLabel = 'before')
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'tc512_foreign.ps1') # the portable edition does not share the key
$Repo = [IO.Path]::GetFullPath($Repo)
$Exe = [IO.Path]::GetFullPath($Exe)
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\416-fluent-icon-set\probe\capture416_lib.ps1')

# ---- one probe at a time (the plug-in probe uses the same mutex) --------------------------------
$Mtx = New-Object Threading.Mutex($false, 'Local\Tandem512Probe')
$gotMtx = $false
try { $gotMtx = $Mtx.WaitOne([TimeSpan]::FromMinutes(30)) } catch [Threading.AbandonedMutexException] { $gotMtx = $true }
if (-not $gotMtx) { Write-Output 'REFUSED: another probe holds the mutex'; exit 98 }
if (@(Get-Tc512KeyCopies).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; $Mtx.ReleaseMutex(); exit 99 }

$ProbeDir = Join-Path $Repo 'specs\512-dark-program-wide\probe'
$CapDir = Join-Path $ProbeDir ("captures_{0}" -f $Label)
$BeforeDir = Join-Path $ProbeDir ('captures_' + $BeforeLabel)
$Root = $TempRoot + '\tc512probe'
$Left = $Root + '\left'
$Right = $Root + '\right'
$ViewDir = $Root + '\view'
$ViewFile = $ViewDir + '\viewme.zzz'   # an extension no viewer plug-in claims: the core's own viewer
$StartDir = $Right
$CfgKey = "$RegKey\Settings\Configuration"
$PopupClass = 'PopupMenuClass'
$ThemeList = @($Themes.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ })
[void][IO.Directory]::CreateDirectory($CapDir)
$InvDir = Join-Path $CapDir 'inventory'
[void][IO.Directory]::CreateDirectory($InvDir)
# only this probe's captures are removed (the plug-in probe writes into the same folder), and only
# by a full run: a run with -Only adds to the label's captures (a file of the same id is overwritten)
if (-not $Only) { Get-ChildItem -LiteralPath $CapDir -Filter 'core-*.png' -ErrorAction SilentlyContinue | Remove-Item -Force }
$script:Index = New-Object Collections.ArrayList
$script:Foreign = $false
$script:RowCount = 0

if (-not ('P512' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Text;
public static class P512
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int left, top, right, bottom; }
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("user32.dll")] static extern bool RedrawWindow(IntPtr h, IntPtr r, IntPtr g, uint f);
    [DllImport("user32.dll")] static extern IntPtr GetWindowLongPtrW(IntPtr h, int i);
    [DllImport("user32.dll")] public static extern IntPtr GetWindowDC(IntPtr h);
    [DllImport("user32.dll")] public static extern int ReleaseDC(IntPtr h, IntPtr dc);
    [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr h);
    [DllImport("user32.dll")] public static extern bool EnableWindow(IntPtr h, bool e);
    [DllImport("user32.dll")] public static extern IntPtr GetParent(IntPtr h);
    [DllImport("user32.dll")] public static extern IntPtr GetWindow(IntPtr h, uint cmd);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [StructLayout(LayoutKind.Sequential)] public struct GTI { public int cbSize; public int flags; public IntPtr hwndActive, hwndFocus, hwndCapture, hwndMenuOwner, hwndMoveSize, hwndCaret; public RECT rcCaret; }
    [DllImport("user32.dll")] static extern bool GetGUIThreadInfo(uint tid, ref GTI g);
    public static IntPtr FocusOf(IntPtr h) { uint pid; uint tid = GetWindowThreadProcessId(h, out pid); var g = new GTI(); g.cbSize = Marshal.SizeOf(typeof(GTI)); return GetGUIThreadInfo(tid, ref g) ? g.hwndFocus : IntPtr.Zero; }
    [DllImport("gdi32.dll")] public static extern bool BitBlt(IntPtr d, int x, int y, int w, int h, IntPtr s, int sx, int sy, uint rop);
    [DllImport("kernel32.dll")] static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
    [DllImport("kernel32.dll")] static extern IntPtr VirtualAllocEx(IntPtr p, IntPtr a, IntPtr size, uint type, uint protect);
    [DllImport("kernel32.dll")] static extern bool VirtualFreeEx(IntPtr p, IntPtr a, IntPtr size, uint type);
    [DllImport("kernel32.dll")] static extern bool WriteProcessMemory(IntPtr p, IntPtr a, byte[] b, IntPtr n, out IntPtr w);
    [DllImport("kernel32.dll")] static extern bool ReadProcessMemory(IntPtr p, IntPtr a, byte[] b, IntPtr n, out IntPtr r);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    public static long Style(IntPtr h) { return GetWindowLongPtrW(h, -16).ToInt64(); }
    public static IntPtr Send(IntPtr h, uint msg, IntPtr w, IntPtr l) { IntPtr r; SendMessageTimeoutW(h, msg, w, l, 0, 10000, out r); return r; }
    public static bool Repaint(IntPtr h) { return RedrawWindow(h, IntPtr.Zero, IntPtr.Zero, 0x0001 | 0x0004 | 0x0400 | 0x0080 | 0x0100); }
    public static bool RepaintTimed(IntPtr h, int ms) { var t = System.Threading.Tasks.Task.Run(() => Repaint(h)); return t.Wait(ms); }
    // checker iteration 2 (C-1): the state of a control that a capture shows unpainted
    [DllImport("user32.dll")] static extern bool GetUpdateRect(IntPtr h, out RECT r, bool erase);
    public static string Pending(IntPtr h) { RECT r; return GetUpdateRect(h, out r, false) ? string.Format("pending {0},{1},{2},{3}", r.left, r.top, r.right, r.bottom) : "none"; }
    public static bool RepaintOne(IntPtr h) { return RedrawWindow(h, IntPtr.Zero, IntPtr.Zero, 0x0001 | 0x0004 | 0x0400 | 0x0100); }
    public static int EdgesIn(Bitmap b, int x0, int y0, int x1, int y1)
    {
        x0 = Math.Max(0, x0); y0 = Math.Max(0, y0); x1 = Math.Min(b.Width - 1, x1); y1 = Math.Min(b.Height - 1, y1);
        if (x1 <= x0 || y1 <= y0) return 0;
        int[] px = Px(b); int n = 0;
        Func<int, int> g = c => (((c >> 16) & 255) * 299 + ((c >> 8) & 255) * 587 + (c & 255) * 114) / 1000;
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++)
        {
            int v = g(px[y * b.Width + x]);
            if (Math.Abs(v - g(px[y * b.Width + x + 1])) > 24 || Math.Abs(v - g(px[(y + 1) * b.Width + x])) > 24) n++;
        }
        return n;
    }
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
    public static Bitmap Whole(IntPtr h)
    {
        FxMeasure(h);
        RECT r; GetWindowRect(h, out r);
        int w = Math.Max(1, r.right - r.left), hh = Math.Max(1, r.bottom - r.top);
        var bmp = new Bitmap(w, hh, PixelFormat.Format32bppRgb);
        using (var g = Graphics.FromImage(bmp)) { IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 2u); g.ReleaseHdc(dc); }
        return FxTruthful(h, bmp);
    }
    public static Bitmap WholeTimed(IntPtr h, int ms) { var t = System.Threading.Tasks.Task.Run(() => Whole(h)); return t.Wait(ms) ? t.Result : null; }
    // the window's own surface (BitBlt from its window DC, no repaint asked)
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
    static double Lin(int v) { double s = v / 255.0; return s <= 0.03928 ? s / 12.92 : Math.Pow((s + 0.055) / 1.055, 2.4); }
    public static double Lum(int c) { return 0.2126 * Lin((c >> 16) & 255) + 0.7152 * Lin((c >> 8) & 255) + 0.0722 * Lin(c & 255); }
    public static double Contrast(int a, int b) { double x = Lum(a), y = Lum(b); return (Math.Max(x, y) + 0.05) / (Math.Min(x, y) + 0.05); }
    public static int Mode(int[] px, int w, int h, int x0, int y0, int x1, int y1)
    {
        x0 = Math.Max(0, x0); y0 = Math.Max(0, y0); x1 = Math.Min(w, x1); y1 = Math.Min(h, y1);
        var hist = new Dictionary<int, int>();
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { int c = px[y * w + x]; int v; hist.TryGetValue(c, out v); hist[c] = v + 1; }
        int bg = -1, top = -1; foreach (var kv in hist) if (kv.Value > top) { top = kv.Value; bg = kv.Key; }
        return bg;
    }
    // the most frequent colour of the ring k px inside the rectangle's edge (k = 0: the outermost)
    public static string Ring(int[] px, int w, int h, int l, int t, int r, int b, int k)
    {
        l += k; t += k; r -= k; b -= k;
        var hist = new Dictionary<int, int>(); int n = 0;
        for (int x = l; x < r; x++) { foreach (int y in new int[] { t, b - 1 }) { if (x >= 0 && x < w && y >= 0 && y < h) { int c = px[y * w + x]; int v; hist.TryGetValue(c, out v); hist[c] = v + 1; n++; } } }
        for (int y = t + 1; y < b - 1; y++) { foreach (int x in new int[] { l, r - 1 }) { if (x >= 0 && x < w && y >= 0 && y < h) { int c = px[y * w + x]; int v; hist.TryGetValue(c, out v); hist[c] = v + 1; n++; } } }
        var keys = new List<KeyValuePair<int, int>>(hist); keys.Sort((p, q) => q.Value.CompareTo(p.Value));
        var sb = new StringBuilder();
        for (int i = 0; i < Math.Min(3, keys.Count); i++) sb.AppendFormat("{0}#{1:X6}({2}%)", i == 0 ? "" : " ", keys[i].Key, 100 * keys[i].Value / Math.Max(1, n));
        return sb.ToString();
    }
    public static int Light(int[] px, int w, int h, int x0, int y0, int x1, int y1, int minLum)
    {
        int n = 0;
        for (int y = Math.Max(0, y0); y < Math.Min(h, y1); y++)
            for (int x = Math.Max(0, x0); x < Math.Min(w, x1); x++)
            {
                int c = px[y * w + x];
                if ((((c >> 16) & 255) * 299 + ((c >> 8) & 255) * 587 + (c & 255) * 114) / 1000 >= minLum) n++;
            }
        return n;
    }
    public static int Saturated(int[] px, int w, int h, int x0, int y0, int x1, int y1, int chroma)
    {
        int n = 0;
        for (int y = Math.Max(0, y0); y < Math.Min(h, y1); y++)
            for (int x = Math.Max(0, x0); x < Math.Min(w, x1); x++)
            {
                int c = px[y * w + x], r = (c >> 16) & 255, g = (c >> 8) & 255, bb = c & 255;
                if (Math.Max(r, Math.Max(g, bb)) - Math.Min(r, Math.Min(g, bb)) > chroma) n++;
            }
        return n;
    }
    public static int Diff(Bitmap a, Bitmap b)
    {
        if (a.Width != b.Width || a.Height != b.Height) return -1;
        int[] pa = Px(a), pb = Px(b); int n = 0;
        for (int i = 0; i < pa.Length; i++) if (pa[i] != pb[i]) n++;
        return n;
    }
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
                BitConverter.GetBytes(0x0001u).CopyTo(tv, 0);                         // mask TVIF_TEXT
                BitConverter.GetBytes(item.ToInt64()).CopyTo(tv, 8);                  // hItem
                BitConverter.GetBytes(IntPtr.Add(mem, 512).ToInt64()).CopyTo(tv, 24); // pszText
                BitConverter.GetBytes(500).CopyTo(tv, 32);                            // cchTextMax
                IntPtr wr; WriteProcessMemory(p, mem, tv, (IntPtr)tv.Length, out wr);
                byte[] zero = new byte[1024]; WriteProcessMemory(p, IntPtr.Add(mem, 512), zero, (IntPtr)zero.Length, out wr);
                Send(tree, 0x113E, IntPtr.Zero, mem);                                 // TVM_GETITEMW
                byte[] txt = new byte[1000]; IntPtr rd; ReadProcessMemory(p, IntPtr.Add(mem, 512), txt, (IntPtr)txt.Length, out rd);
                string s = Encoding.Unicode.GetString(txt); int z = s.IndexOf('\0'); return z >= 0 ? s.Substring(0, z) : s;
            }
            finally { VirtualFreeEx(p, mem, IntPtr.Zero, 0x8000); }
        }
        finally { CloseHandle(p); }
    }
}
'@
}

# ---- guard, index, rows ----------------------------------------------------------------------
function Guard-Mine {
    # the maintainer's own instance must never run beside the probe's (they share the registry key);
    # the portable edition keeps its own hive and is not counted (tc512_foreign.ps1)
    foreach ($p in @(Get-Tc512KeyCopies)) {
        if ($Started -notcontains $p.Id) {
            $path = '?'; try { $path = $p.Path } catch { }
            $script:Foreign = $true
            $script:ForeignWhat = ("pid {0}, {1}" -f $p.Id, $path)
            throw ("FOREIGN: another tandemcommander.exe runs ({0})" -f $script:ForeignWhat)
        }
    }
}
function Rethrow-Foreign { if ($script:Foreign) { throw ("FOREIGN: " + $script:ForeignWhat) } }
function Esc-Tsv([string]$s) { if ($null -eq $s) { return '' }; return (($s -replace "[`t`r`n]+", ' ').Trim()) }
function Add-Index([string]$Id, [string]$Theme, [string]$File, [string]$Window, [string]$What, [string]$State, [string]$Notes) {
    [void]$script:Index.Add(((@($Id, $Theme, $File, $Window, $What, $State, $Notes) | ForEach-Object { Esc-Tsv $_ }) -join "`t"))
}
function Not-Driven([string]$Id, [string]$Theme, [string]$Window, [string]$What, [string]$State, [string]$Reason) {
    Add-Index $Id $Theme '-' $Window $What $State ('NOT DRIVEN: ' + $Reason)
    Out ("  NOT DRIVEN {0} {1}: {2}" -f $Id, $Theme, $Reason)
}
function Rows([string]$Name, [string]$Theme, [string]$Value) { $script:RowCount++; Out ("ROWS: {0} {1} {2}" -f $Name, $Theme, $Value) }
function Slug([string]$s) { $t = ($s.ToLowerInvariant() -replace '[^a-z0-9]+', '-').Trim('-'); if (-not $t) { $t = 'x' }; return $t }
# saves a capture as <id>__<theme>.png and indexes it
function Save-Cap($Bmp, [string]$Id, [string]$Theme, [string]$Window, [string]$What, [string]$State = 'normal', [string]$Notes = '') {
    Guard-Mine
    $f = ("{0}__{1}.png" -f $Id, $Theme)
    Save-Png $Bmp (Join-Path $CapDir $f)
    # feature 512 maintainer rules 2-3: the capture method's note and the child-window inventory
    if ($Bmp.Tag) { $Notes = if ($Notes) { "$Notes; $($Bmp.Tag)" } else { [string]$Bmp.Tag } }
    try { [IO.File]::WriteAllText((Join-Path $InvDir ("{0}__{1}.tsv" -f $Id, $Theme)), [P512]::FxInventory([int[]]@($Started)), (New-Object Text.UTF8Encoding($false))) } catch { }
    $pm = [P512]::FxTakePaint(); if ($pm) { try { [IO.File]::AppendAllText((Join-Path $InvDir 'perf.tsv'), ("{0}`t{1}`t{2}`n" -f $Id, $Theme, $pm)) } catch { } }
    Add-Index $Id $Theme $f $Window $What $State $Notes
}
# a part of a capture (a control with a margin) saved as its own capture
function Save-Crop($Bmp, $R, [int]$Margin, [string]$Id, [string]$Theme, [string]$Window, [string]$What, [string]$State, [string]$Notes = '') {
    $x0 = [Math]::Max(0, $R[0] - $Margin); $y0 = [Math]::Max(0, $R[1] - $Margin)
    $x1 = [Math]::Min($Bmp.Width, $R[2] + $Margin); $y1 = [Math]::Min($Bmp.Height, $R[3] + $Margin)
    if ($x1 -le $x0 -or $y1 -le $y0) { Not-Driven $Id $Theme $Window $What $State 'the control lies outside the capture'; return }
    $c = $Bmp.Clone((New-Object Drawing.Rectangle $x0, $y0, ($x1 - $x0), ($y1 - $y0)), [Drawing.Imaging.PixelFormat]::Format32bppRgb)
    $c.Tag = $Bmp.Tag
    Save-Cap $c $Id $Theme $Window $What $State ("crop of the whole capture, control rectangle {0} + {1} px; {2}" -f ($R -join ','), $Margin, $Notes)
    $c.Dispose()
}
function Rect-Of([IntPtr]$H) { $r = New-Object P512+RECT; [void][P512]::GetWindowRect($H, [ref]$r); return $r }
# a child's window rectangle in the coordinates of a whole-window capture of $Top
function Win-Rel([IntPtr]$Top, [IntPtr]$H) { $o = Rect-Of $Top; $r = Rect-Of $H; return @(($r.left - $o.left), ($r.top - $o.top), ($r.right - $o.left), ($r.bottom - $o.top)) }
function Stable-Capture([IntPtr]$H) {
    $a = [P512]::Whole($H)
    for ($i = 0; $i -lt 6; $i++) {
        Start-Sleep -Milliseconds 60
        $b = [P512]::Whole($H)
        $same = ([P512]::Diff($a, $b) -eq 0)
        $a.Dispose(); $a = $b
        if ($same) { break }
    }
    return $a
}
# a dialog captured after a repaint; the repaint and the capture are given up after 15 s
function Dialog-Bitmap([IntPtr]$D) {
    if (-not [P512]::RepaintTimed($D, 15000)) { return $null }
    Start-Sleep -Milliseconds 400
    $b = [P512]::WholeTimed($D, 15000)
    if ($null -eq $b) { return $null }
    for ($i = 0; $i -lt 5; $i++) {
        Start-Sleep -Milliseconds 80
        $c = [P512]::WholeTimed($D, 15000); if ($null -eq $c) { break }
        $same = ([P512]::Diff($b, $c) -eq 0); $b.Dispose(); $b = $c
        if ($same) { break }
    }
    $b = Fix-Unpainted $D $b ([P512]::UnpaintedButtons($D, $b)) { param($w) [P512]::Surface($w) } { param($w, $x) [P512]::UnpaintedButtons($w, $x) }
    return $b
}
# checker iteration 3 preparation (C-1): push buttons left unpainted after a cross-process
# RedrawWindow(ERASE|ALLCHILDREN) - HEAD0 the same (STRIP rows); the window DC holds them a moment later
# without any repaint asked for. The capture is then taken again from the window DC (no repaint) and
# the note says so; a capture still missing them is kept as it is, with the count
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
function Kids([IntPtr]$H) { return @([Cap416]::Kids($H)) }
function Btn-Type([IntPtr]$H) { return ([P512]::Style($H) -band 0xF) }
function Is-Checkbox([IntPtr]$H) { if ([Cap416]::Cls($H) -ne 'Button') { return $false }; $t = Btn-Type $H; return (@(2, 3, 5, 6) -contains $t -and -not ([P512]::Style($H) -band 0x1000)) }
function Is-GroupBox([IntPtr]$H) { return ([Cap416]::Cls($H) -eq 'Button' -and (Btn-Type $H) -eq 7) }
function Hex([int]$C) { return ('#{0:X6}' -f $C) }

# ---- the program ---------------------------------------------------------------------------
function Start-Tc512 {
    $a = @('-t', 'T512', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $Right), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    [void][Drv098f]::Send((Get-Main $p.Id), 0, 0, 0, 20000)
    Start-Sleep -Milliseconds 2500
    Guard-Mine
    # a window the program showed at its start is reported and cancelled (never confirmed)
    foreach ($h in @(Get-Tops $p.Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { Out ("  at start: " + (WinDesc $h)); Close-Dlg $h }
    return $p.Id
}
function Sync([int]$Id) { [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000) }
# closes a dialog without confirming anything: Cancel, then No (only when it has a No button), then
# WM_CLOSE, then Escape; returns $true when it is gone
function Close-Dlg([IntPtr]$H, [switch]$AllowOk) {
    $steps = @(
        { Post-Cmd $H 2 },
        { if (@(Kids $H | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 7 -and [Drv098f]::Cls($_) -eq 'Button' }).Count) { Post-Cmd $H 7 } },
        { [void][Drv098f]::PostMessageW($H, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) },
        { [void][Drv098f]::PostMessageW($H, 0x0100, [IntPtr]0x1B, [IntPtr]1); [void][Drv098f]::PostMessageW($H, 0x0101, [IntPtr]0x1B, [IntPtr]0xC0000001) }
    )
    # an information box with an OK button only (About, a result) may be closed with OK
    if ($AllowOk) { $steps += { $b = @(Buttons $H | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 1 }); if ($b.Count -eq 1 -and (Buttons $H).Count -eq 1) { Post-Cmd $H 1 } } }
    foreach ($s in $steps) {
        if (-not ([Drv098f]::IsWindow($H) -and [Drv098f]::IsWindowVisible($H))) { return $true }
        & $s
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 2 -and [Drv098f]::IsWindow($H) -and [Drv098f]::IsWindowVisible($H)) { Start-Sleep -Milliseconds 50 }
    }
    return (-not ([Drv098f]::IsWindow($H) -and [Drv098f]::IsWindowVisible($H)))
}
function Close-Strays([int]$Id, $Known) {
    foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and $Known -notcontains $_ })) {
        Out ("  stray window closed: " + (WinDesc $h)); [void](Close-Dlg $h)
    }
}
function Wait-New([int]$Id, $Known, [double]$Seconds = 10) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        Guard-Mine
        foreach ($h in (Get-Tops $Id)) { if ($Known -notcontains $h -and [Drv098f]::Cls($h) -ne $PopupClass -and [Drv098f]::Cls($h) -ne '#32768') { Start-Sleep -Milliseconds 500; return $h } }
        Start-Sleep -Milliseconds 100
    }
    return [IntPtr]::Zero
}
function Get-Lists([int]$Id) {
    $l = @([Drv098f]::Kids((Get-Main $Id)) | Where-Object { [Drv098f]::Cls($_) -eq 'SalamanderItemsBox' -and [Drv098f]::IsWindowVisible($_) })
    return @($l | Sort-Object { (Rect-Of $_).left })
}
function Key-To([IntPtr]$L, [int]$Vk) { [void][Drv098f]::Send($L, 0x0100, $Vk, 1, 30000); [void][Drv098f]::Send($L, 0x0101, $Vk, 0xC0000001, 30000) }

# ---- popups --------------------------------------------------------------------------------
function Popups([int]$Id) { return @([Drv098f]::Top([uint32]$Id) | Where-Object { [Drv098f]::Cls($_) -eq $PopupClass }) }
function Popups-Any([int]$Id) { return @([Drv098f]::Top([uint32]$Id) | Where-Object { $c = [Drv098f]::Cls($_); $c -eq $PopupClass -or $c -eq '#32768' }) }
function Wait-NoPopups([int]$Id) { for ($w = 0; $w -lt 30 -and (Popups-Any $Id | Where-Object { [Drv098f]::IsWindowVisible($_) }).Count; $w++) { Start-Sleep -Milliseconds 100 } }
function Close-Popups([int]$Id, [IntPtr]$Owner) {
    foreach ($h in @(Popups-Any $Id)) { [void][P512]::PostMessageW($h, 0x0100, [IntPtr]0x1B, [IntPtr]1); [void][P512]::PostMessageW($h, 0x0101, [IntPtr]0x1B, [IntPtr]0xC0000001) }
    if ($Owner -ne [IntPtr]::Zero) { [void][P512]::PostMessageW($Owner, 0x001F, [IntPtr]::Zero, [IntPtr]::Zero) }
    Wait-NoPopups $Id
}
# A popup of the core's menus closes by itself about 0.4 s after it opened on the hidden desktop
# (511): every popup is opened afresh and captured at once - a click on the bar at x plus the keys
# given (they reach the popup's own loop), then the captures as soon as 'Want' popups show
function Try-Open([int]$Id, [IntPtr]$Bar, [int]$X, [int[]]$Keys, [int]$Want) {
    Wait-NoPopups $Id
    $r = Rect-Of $Bar; $y = [int](($r.bottom - $r.top) / 2)
    $lp = [IntPtr](($y -shl 16) -bor $X)
    [void][P512]::PostMessageW($Bar, 0x0201, [IntPtr]1, $lp)
    [void][P512]::PostMessageW($Bar, 0x0202, [IntPtr]::Zero, $lp)
    foreach ($k in $Keys) { [void][P512]::PostMessageW($Bar, 0x0100, [IntPtr]$k, [IntPtr]1); [void][P512]::PostMessageW($Bar, 0x0101, [IntPtr]$k, [IntPtr]0xC0000001) }
    $sw = [Diagnostics.Stopwatch]::StartNew(); $p = @()
    while ($sw.Elapsed.TotalSeconds -lt 1.5) { $p = @(Popups $Id); if ($p.Count -ge $Want) { break }; Start-Sleep -Milliseconds 15 }
    if ($p.Count -lt $Want) { return @() }
    $prev = ''
    for ($s = 0; $s -lt $(if ($Want -ge 2) { 40 } else { 20 }); $s++) {
        $p = @(Popups $Id)
        $cur = ($p | ForEach-Object { $q = Rect-Of $_; "{0}x{1}" -f ($q.right - $q.left), ($q.bottom - $q.top) }) -join ','
        $big = @($p | Where-Object { $q = Rect-Of $_; ($q.right - $q.left) -gt 30 -and ($q.bottom - $q.top) -gt 20 }).Count
        if ($p.Count -ge $Want -and $big -eq $p.Count -and $cur -eq $prev) { break }
        $prev = $cur; Start-Sleep -Milliseconds 30
    }
    if ($p.Count -lt $Want) { return @() }
    Start-Sleep -Milliseconds 80
    $res = @()
    foreach ($h in ($p | Sort-Object { $q = Rect-Of $_; [long]$q.top * 100000 + $q.left })) { $res += [pscustomobject]@{ H = $h; Left = (Rect-Of $h).left; Bmp = (Stable-Capture $h) } }
    return $res
}
# a popup opened by $Trigger (any class), captured once it stopped growing; at most 4 attempts
function Capture-AnyPopup([int]$Id, [scriptblock]$Trigger, [IntPtr]$Owner, [string]$CapId, [string]$Theme, [string]$Window, [string]$What, [string]$State = 'normal', [double]$Wait = 2.5) {
    $bm = $null; $cls = ''
    for ($attempt = 0; $attempt -lt 4 -and -not $bm; $attempt++) {
        Wait-NoPopups $Id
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
        if ($alive -and $cap.Width -gt 30 -and $cap.Height -gt 20) { $bm = $cap } else { $cap.Dispose(); Out ("  {0} {1}: the popup closed before its capture - opened again" -f $CapId, $Theme) }
        Close-Popups $Id $Owner
    }
    if (-not $bm) { Not-Driven $CapId $Theme $Window $What $State 'the menu did not open (or closed before every capture)'; return }
    Save-Cap $bm $CapId $Theme $Window $What $State ("window class {0}" -f $cls); $bm.Dispose()
}

# ---- sections ------------------------------------------------------------------------------
# the main window: panels with a selection, the menu bar, the top rebar, the status lines; then
# the command line focused
function Run-Main([int]$Id, [string]$Theme) {
    $main = Get-Main $Id
    $lists = Get-Lists $Id
    if ($lists.Count -lt 2) { Not-Driven 'core-main-window' $Theme 'Main window' 'whole window' 'selected-row' ("{0} panel lists found" -f $lists.Count); return }
    # the right panel: Tab activates it, Home, Down past '..', two items selected (Insert)
    Key-To $lists[0] 0x09; Start-Sleep -Milliseconds 300
    Key-To $lists[1] 0x24; Key-To $lists[1] 0x28; Key-To $lists[1] 0x2D; Key-To $lists[1] 0x2D
    Key-To $lists[1] 0x09; Start-Sleep -Milliseconds 300
    # the left panel (active): Home, Down, three items selected, the focus stays on the next one
    Key-To $lists[0] 0x24; Key-To $lists[0] 0x28; Key-To $lists[0] 0x2D; Key-To $lists[0] 0x2D; Key-To $lists[0] 0x2D
    Sync $Id; Start-Sleep -Milliseconds 800
    [void][P512]::RepaintTimed($main, 15000); Start-Sleep -Milliseconds 600
    $b = Stable-Capture $main
    $mr = Rect-Of $main
    Save-Cap $b 'core-main-window' $Theme 'Main window' 'whole window: menu bar, top rebar (toolbar, drive bar), both panels with a selection, status / information lines' 'selected-row' ("window {0}x{1}; left panel active, 3 items selected; right panel 2 items selected" -f ($mr.right - $mr.left), ($mr.bottom - $mr.top))
    $b.Dispose()
    # the command line focused (CM_EDITLINE)
    Post-Cmd $main 745; Sync $Id; Start-Sleep -Milliseconds 800
    $b = Stable-Capture $main
    Save-Cap $b 'core-main-cmdline-focused' $Theme 'Main window' 'whole window with the command line focused' 'focused' 'CM_EDITLINE (745) posted to the main window; the caret may blink - two captures 60 ms apart were compared'
    $b.Dispose()
    # the focus back to the left panel (a click on its focused row keeps the selection)
    Key-To $lists[0] 0x1B
    Post-Click $lists[0] 60 6; Sync $Id; Start-Sleep -Milliseconds 400
}

# every popup of the main menu bar; each captured with a submenu where one is known
$MenuNames = @('left', 'files', 'edit', 'commands', 'plugins', 'options', 'right', 'help')
$MenuTitles = @('Left', 'Files', 'Edit', 'Commands', 'Plugins', 'Options', 'Right', 'Help')
# submenus: menu index -> list of (tag, title, keys); Down from a freshly opened popup selects its
# first item, Up its last one, Right opens the selected item's submenu
$Subs = @{
    0 = @(@('go', 'Go', @(0x28, 0x28, 0x27)), @('tabs', 'Tabs', @(0x26, 0x27)))
    1 = @(@('viewwith', 'View with', @(0x28, 0x28, 0x28, 0x28, 0x28, 0x27)), @('new', 'New', @(0x26, 0x26, 0x27)))
    2 = , @('advanced', 'Advanced (holds disabled items)', @(0x26, 0x27))
    3 = @(@('folders', 'Folders', @(0x26, 0x27)), @('usermenu', 'User menu', @(0x26, 0x26, 0x27)))
    4 = , @('lastplugin', "the last plug-in's submenu", @(0x26, 0x27))
    5 = @(@('pluginscfg', 'Plugins configuration', @(0x28, 0x28, 0x27)), @('theme', 'Theme', @(0x28, 0x28, 0x28, 0x28, 0x28, 0x27)), @('show', 'Show (toolbars)', @(0x28, 0x28, 0x28, 0x28, 0x28, 0x28, 0x27)))
    6 = @(@('go', 'Go', @(0x28, 0x28, 0x27)), @('tabs', 'Tabs', @(0x26, 0x27)))
}
# a popup with its submenu opened from the keyboard; accepted only when both popups are larger than
# 30x20 (M-3: Files > New is filled by the shell and was captured at 1x1 in the first before run)
function Open-Sub([int]$Id, [IntPtr]$Bar, [int]$X, [int[]]$Keys) {
    for ($try = 0; $try -lt 6; $try++) {
        $got = @(Try-Open $Id $Bar $X $Keys 2)
        $small = @($got | Where-Object { $_.Bmp.Width -le 30 -or $_.Bmp.Height -le 20 }).Count
        if ($got.Count -ge 2 -and -not $small) { if ($try) { Out ("  submenu opened at try {0}" -f ($try + 1)) }; return $got }
        if ($got.Count) { Out ("  submenu try {0}: {1} popups, {2} of them 30x20 or smaller - again" -f ($try + 1), $got.Count, $small) }
        foreach ($q in $got) { $q.Bmp.Dispose() }
        Wait-NoPopups $Id; Start-Sleep -Milliseconds 500
    }
    return @()
}
function Run-Menus([int]$Id, [string]$Theme) {
    $main = Get-Main $Id
    $mrb = @(Get-Desc $main 'ReBarWindow32') | Select-Object -First 1
    $bar = $null; if ($mrb) { $bar = @(Get-Desc $mrb 'WinLib Universal Window2') | Select-Object -First 1 }
    if (-not $bar) { Not-Driven 'core-menu' $Theme 'Main menu bar' 'popups' 'normal' 'the main menu bar was not found'; return }
    $r = Rect-Of $bar; $w = $r.right - $r.left
    $seen = @{}; $k = 0; $xs = @(); $miss = 0
    for ($x = 8; $x -lt $w - 4 -and $k -lt 12; $x += 8) {
        Guard-Mine
        $got = @(Try-Open $Id $bar $x @() 1)
        if (-not $got.Count) { $miss++; if ($k -gt 0 -and $miss -ge 16) { break }; continue }
        $miss = 0
        $g = $got[0]
        if (-not $seen.ContainsKey($g.Left)) {
            $seen[$g.Left] = 1
            $name = if ($k -lt $MenuNames.Count) { $MenuNames[$k] } else { "menu$k" }
            $title = if ($k -lt $MenuTitles.Count) { $MenuTitles[$k] } else { "menu $k" }
            $note = if ($name -eq 'edit') { 'Reselect (no stored selection) and other items are disabled - a menu with disabled items' } else { '' }
            Save-Cap $g.Bmp ("core-menu-{0}" -f $name) $Theme ("Main menu > {0}" -f $title) 'popup' 'normal' ("opened by a click on the bar at x {0}; {1}" -f $x, $note)
            $k++; $xs += $x
        }
        foreach ($q in $got) { $q.Bmp.Dispose() }
    }
    Wait-NoPopups $Id
    Out ("  menu bar {0}: {1} popups at x {2}" -f $Theme, $xs.Count, ($xs -join ','))
    for ($i = 0; $i -lt $xs.Count; $i++) {
        if (-not $Subs.ContainsKey($i)) { continue }
        foreach ($s in $Subs[$i]) {
            Guard-Mine
            $cid = "core-menu-{0}-{1}" -f $MenuNames[$i], $s[0]
            $got = @()
            $got = @(Open-Sub $Id $bar $xs[$i] ([int[]]$s[2]))
            if ($got.Count -ge 2) {
                Save-Cap $got[1].Bmp $cid $Theme ("Main menu > {0} > {1}" -f $MenuTitles[$i], $s[1]) ("submenu {0}" -f $s[1]) 'normal' ("opened by keys {0} from a click on the bar; the submenu's first row is selected (opened from the keyboard)" -f (($s[2] | ForEach-Object { '0x{0:X2}' -f $_ }) -join ' '))
                Save-Cap $got[0].Bmp ($cid + '-parent') $Theme ("Main menu > {0}" -f $MenuTitles[$i]) ("the parent popup while {0} is open" -f $s[1]) 'selected-row' 'the item that opened the submenu is selected (hot)'
            }
            else { Not-Driven $cid $Theme ("Main menu > {0} > {1}" -f $MenuTitles[$i], $s[1]) ("submenu {0}" -f $s[1]) 'normal' 'the submenu did not open (or stayed smaller than 30x20) from the keyboard in 6 tries (or the item is disabled / hidden at this skill level)' }
            foreach ($q in $got) { $q.Bmp.Dispose() }
            Wait-NoPopups $Id
        }
    }
    # the panels' context menus: a file row (right button on the 2nd row) and the empty area
    $lists = Get-Lists $Id
    $list = $lists[0]
    $fp = [IntPtr]((48 -shl 16) -bor 40)
    Capture-AnyPopup $Id { [void][P512]::PostMessageW($list, 0x0204, [IntPtr]2, $fp); [void][P512]::PostMessageW($list, 0x0205, [IntPtr]::Zero, $fp) } $main 'core-ctx-panel-item' $Theme 'Panel context menu (selected items)' 'popup' 'normal' 8
    $lr = Rect-Of $list; $ly = ($lr.bottom - $lr.top) - 30
    $lp = [IntPtr](($ly -shl 16) -bor 60)
    Capture-AnyPopup $Id { [void][P512]::PostMessageW($list, 0x0204, [IntPtr]2, $lp); [void][P512]::PostMessageW($list, 0x0205, [IntPtr]::Zero, $lp) } $main 'core-ctx-panel-empty' $Theme 'Panel context menu (empty area)' 'popup' 'normal' 5
    # the drive menu (Alt+F1: CM_LCHANGEDRIVE)
    Capture-AnyPopup $Id { Post-Cmd $main 707 } $main 'core-menu-drive' $Theme 'Drive menu (Left > Change Drive)' 'popup' 'normal' 5
    Sync $Id
}

# a dialog that one command of the main window opens: captured, measured, closed with Cancel
function Group-Row($Bmp, [IntPtr]$Top, [string]$Tag, [string]$Theme) {
    $gb = @(Kids $Top | Where-Object { [Drv098f]::IsWindowVisible($_) -and (Is-GroupBox $_) }) | Select-Object -First 1
    if (-not $gb) { return $null }
    $r = Win-Rel $Top $gb
    $px = [P512]::Px($Bmp); $W = $Bmp.Width; $H = $Bmp.Height
    $y0 = $r[1] + [int](($r[3] - $r[1]) / 3); $y1 = $r[3] - [int](($r[3] - $r[1]) / 3)
    if ($y1 -le $y0) { $y0 = $r[1] + 8; $y1 = $r[3] - 2 }
    $face = [P512]::Mode($px, $W, $H, $r[0] + 4, $y0, $r[0] + 8, $y1)
    $best = $face; $bestC = 1.0; $cols = @()
    foreach ($dx in @(0, 1, 2)) {
        $m = [P512]::Mode($px, $W, $H, $r[0] + $dx, $y0, $r[0] + $dx + 1, $y1)
        $c = [P512]::Contrast($m, $face); $cols += ("x+{0} {1} {2:0.00}:1" -f $dx, (Hex $m), $c)
        if ($c -gt $bestC) { $bestC = $c; $best = $m }
    }
    $bottom = [P512]::Mode($px, $W, $H, $r[0] + 10, $r[3] - 2, $r[2] - 10, $r[3] - 1)
    Rows ("GROUP-{0}" -f $Tag) $Theme ("frame line {0}, contrast {1:0.00}:1 to the face {2} (left edge columns: {3}; bottom row {4}; PrintWindow)" -f (Hex $best), $bestC, (Hex $face), ($cols -join ', '), (Hex $bottom))
    return $r
}
function Capture-Dialog([int]$Id, [IntPtr]$D, [string]$CapId, [string]$Theme, [string]$Window, [string]$Notes = '') {
    # M-5: a Configuration opened by a command (Hot Paths, User Menu) is captured only after its page
    # has painted (Config-Capture: a blank page is captured again)
    $retryNote = ''
    if (@(Kids $D | Where-Object { [Drv098f]::Cls($_) -eq 'SysTreeView32' }).Count) {
        $cc = Config-Capture $D; $b = $cc.B
        if ($cc.Retries) { $retryNote = ("; captured again {0} times (blank page: a capture artefact){1}" -f $cc.Retries, $(if ($cc.Blank) { ' - STILL blank after the retries' } else { '' })) }
    }
    else { $b = Dialog-Bitmap $D }
    if ($null -eq $b) { Not-Driven $CapId $Theme $Window 'whole dialog' 'normal' 'the repaint or the capture blocked for 15 s'; return }
    Save-Cap $b $CapId $Theme $Window 'whole dialog' 'normal' ("title '{0}'; class {1}{2}{3}" -f (Tail ([Drv098f]::Txt($D)) 60), [Drv098f]::Cls($D), $(if ($Notes) { '; ' + $Notes } else { '' }), $retryNote)
    $gr = Group-Row $b $D ($CapId -replace '^core-dlg-', '') $Theme
    $b.Dispose()
}
function Run-Dialog([int]$Id, [int]$Cmd, [string]$CapId, [string]$Theme, [string]$Window, [double]$Settle = 1.0, [switch]$AllowOk, [string]$Notes = '') {
    Guard-Mine
    $main = Get-Main $Id
    $known = Get-Tops $Id
    Post-Cmd $main $Cmd
    $d = Wait-New $Id $known 12
    if ($d -eq [IntPtr]::Zero) { Not-Driven $CapId $Theme $Window 'whole dialog' 'normal' ("command {0} opened no window in 12 s" -f $Cmd); Close-Strays $Id $known; return }
    Start-Sleep -Milliseconds ([int]($Settle * 1000))
    # a short progress window may come first (Calculate occupied space): the newest window counts
    $all = @(Get-Tops $Id | Where-Object { $known -notcontains $_ -and [Drv098f]::Cls($_) -ne $PopupClass })
    if ($all.Count -and -not ([Drv098f]::IsWindow($d) -and [Drv098f]::IsWindowVisible($d))) { $d = $all[0] }
    Out ("  {0} {1}: {2}" -f $CapId, $Theme, (WinDesc $d))
    Capture-Dialog $Id $d $CapId $Theme $Window $Notes
    if (-not (Close-Dlg $d -AllowOk:$AllowOk)) { Out ("  {0}: the dialog did not close with Cancel / No / Escape" -f $CapId) }
    Start-Sleep -Milliseconds 400
    Close-Strays $Id $known
    Sync $Id
}
function Run-Dialogs([int]$Id, [string]$Theme) {
    $main = Get-Main $Id
    # the commands act on a selection: every item of the left panel selected (Select All)
    $lists = Get-Lists $Id
    if ($lists.Count) { Post-Click $lists[0] 60 6 }
    Post-Cmd $main 842; Sync $Id; Start-Sleep -Milliseconds 600
    Run-Dialog $Id 727 'core-dlg-copy' $Theme 'Copy (F5)'
    Run-Dialog $Id 728 'core-dlg-move' $Theme 'Move / Rename (F6)'
    Run-Dialog $Id 730 'core-dlg-createdir' $Theme 'Create Directory (F7)'
    Run-Dialog $Id 862 'core-dlg-changedir' $Theme 'Change Directory (Shift+F7)'
    Run-Dialog $Id 748 'core-dlg-changeattr' $Theme 'Change Attributes'
    Run-Dialog $Id 850 'core-dlg-pack' $Theme 'Pack (Alt+F5)'
    Run-Dialog $Id 737 'core-dlg-comparedirs' $Theme 'Compare Directories'
    Run-Dialog $Id 841 'core-dlg-select' $Theme 'Select (mask, Num +)'
    Run-Dialog $Id 843 'core-dlg-unselect' $Theme 'Unselect (mask, Num -)'
    Run-Dialog $Id 815 'core-dlg-pluginsmgr' $Theme 'Plugins Manager'
    Run-Dialog $Id 925 'core-dlg-hotpaths' $Theme 'Hot paths (Configuration opened on its page)' 1.5
    Run-Dialog $Id 926 'core-dlg-usermenu' $Theme 'User menu editor (Configuration opened on its page)' 1.5
    Run-Dialog $Id 739 'core-dlg-occupied' $Theme 'Calculate Occupied Space (result)' 2.5 -AllowOk -Notes 'the result box after the calculation of the selection'
    Run-Dialog $Id 2216 'core-dlg-about' $Theme 'About' 1.5 -AllowOk
    # ---- Find (a window of its own thread) with its menu bar and the Advanced options
    Guard-Mine
    $known = Get-Tops $Id
    Post-Cmd $main 741
    $f = Wait-New $Id $known 12
    if ($f -eq [IntPtr]::Zero) { Not-Driven 'core-dlg-find' $Theme 'Find Files (Alt+F7)' 'whole window' 'normal' 'command 741 opened no window' }
    else {
        Start-Sleep -Milliseconds 1200
        Capture-Dialog $Id $f 'core-dlg-find' $Theme 'Find Files (Alt+F7)'
        $fbar = @(Get-Desc $f 'WinLib Universal Window2') | Select-Object -First 1
        if ($fbar) {
            $r = Rect-Of $fbar; $w = $r.right - $r.left; $seen = @{}; $k = 0; $miss = 0
            $fnames = @('files', 'find', 'edit', 'view', 'options')
            for ($x = 8; $x -lt $w - 4 -and $k -lt 6; $x += 8) {
                $got = @(Try-Open $Id $fbar $x @() 1)
                if (-not $got.Count) { $miss++; if ($k -gt 0 -and $miss -ge 12) { break }; continue }
                $miss = 0
                if (-not $seen.ContainsKey($got[0].Left)) {
                    $seen[$got[0].Left] = 1
                    $n = if ($k -lt $fnames.Count) { $fnames[$k] } else { "menu$k" }
                    Save-Cap $got[0].Bmp ("core-find-menu-{0}" -f $n) $Theme ("Find Files > {0} menu" -f $n) 'popup' 'normal' ("opened by a click on the Find window's menu bar at x {0}" -f $x)
                    $k++
                }
                foreach ($q in $got) { $q.Bmp.Dispose() }
            }
            Wait-NoPopups $Id
            if (-not $k) { Not-Driven 'core-find-menu' $Theme "Find Files menu bar" 'popups' 'normal' 'no popup opened from the menu bar' }
        }
        else { Not-Driven 'core-find-menu' $Theme "Find Files menu bar" 'popups' 'normal' 'the menu bar window was not found' }
        # the Advanced options (button 2506)
        $adv = @(Kids $f | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2506 -and [Drv098f]::Cls($_) -eq 'Button' }) | Select-Object -First 1
        if ($adv) {
            $k2 = Get-Tops $Id
            [void][P512]::PostMessageW($f, 0x0111, [IntPtr]2506, $adv)
            $a = Wait-New $Id $k2 8
            if ($a -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 800; Capture-Dialog $Id $a 'core-dlg-find-advanced' $Theme 'Find Files > Advanced options'; [void](Close-Dlg $a) }
            else { Not-Driven 'core-dlg-find-advanced' $Theme 'Find Files > Advanced options' 'whole dialog' 'normal' 'the Advanced button opened no window' }
        }
        else { Not-Driven 'core-dlg-find-advanced' $Theme 'Find Files > Advanced options' 'whole dialog' 'normal' 'button 2506 not found' }
        [void](Close-Dlg $f)
        Start-Sleep -Milliseconds 600
        Close-Strays $Id $known
    }
    # ---- Unpack: the archive focused, nothing selected
    Post-Cmd $main 844; Sync $Id; Start-Sleep -Milliseconds 400
    # archive.zip focused from the keyboard (a Change Directory to it opens the archive in the
    # panel - try4core): the left panel is '..', docs, images, src, archive.zip, ...
    $held = $false
    if ($lists.Count) {
        Post-Click $lists[0] 60 6; Sync $Id
        Key-To $lists[0] 0x24; foreach ($n in 1..4) { Key-To $lists[0] 0x28 }
        Sync $Id; Start-Sleep -Milliseconds 500; $held = $true
    }
    Out ("  unpack: archive.zip focused from the keyboard {0}; windows now: {1}" -f $held, ((@(Get-Tops $Id) | ForEach-Object { [Drv098f]::Cls($_) + "'" + (Tail ([Drv098f]::Txt($_)) 30) + "'" }) -join ', '))
    Run-Dialog $Id 851 'core-dlg-unpack' $Theme 'Unpack (Alt+F9)' -Notes 'archive.zip focused, nothing selected'
    # ---- Delete: last, on the focused archive.zip only; the probe's configuration has the
    # Recycle Bin off and the delete confirmation on, so the program asks (its own Yes / No box);
    # the box is closed with Cancel / No. (try3core: with the Recycle Bin on, the shell deleted
    # without a question - Windows' own recycle confirmation is off.)
    $rb = (Get-ItemProperty -Path ('Registry::' + $CfgKey) -Name 'Use Recycle Bin' -ErrorAction SilentlyContinue).'Use Recycle Bin'
    $cf = (Get-ItemProperty -Path ('Registry::' + $CfgKey + '\Confirmation') -Name 'Files or Dirs Del' -ErrorAction SilentlyContinue).'Files or Dirs Del'
    if ($rb -ne 0 -or $cf -ne 1) { Not-Driven 'core-dlg-delete' $Theme 'Delete confirmation (F8)' 'message box' 'normal' ("the safety settings are not in place (Use Recycle Bin {0}, Files or Dirs Del {1}) - not driven" -f $rb, $cf) }
    elseif (-not $held) { Not-Driven 'core-dlg-delete' $Theme 'Delete confirmation (F8)' 'message box' 'normal' 'archive.zip could not be focused - not driven' }
    else { Run-Dialog $Id 729 'core-dlg-delete' $Theme 'Delete confirmation (F8) - a message box' -Notes 'archive.zip focused; the program''s own Yes / No box, closed with Cancel / No - nothing deleted' }
    Out ("  FIXTURE after Delete {0}: archive.zip exists {1}, readme.txt exists {2}" -f $Theme, (Test-Path -LiteralPath (Join-Path $Left 'archive.zip')), (Test-Path -LiteralPath (Join-Path $Left 'readme.txt')))
}

# ---- Configuration: every page of its tree, control states, rows ----------------------------
function Find-Holder([int]$Id, $Known) { return (Wait-New $Id $Known 12) }
function Current-Page([IntPtr]$Holder) {
    return @(Kids $Holder | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::GetParent($_) -eq $Holder -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
}
function Tree-Items([IntPtr]$Tree) {
    $items = New-Object Collections.ArrayList
    $walk = {
        param([IntPtr]$it, [string]$parent)
        while ($it -ne [IntPtr]::Zero) {
            $txt = [P512]::TreeText($Tree, $it)
            $path = if ($parent) { "$parent > $txt" } else { $txt }
            [void]$items.Add([pscustomobject]@{ H = $it; Text = $txt; Path = $path })
            [void][P512]::Send($Tree, 0x1102, [IntPtr]2, $it)          # TVM_EXPAND, TVE_EXPAND
            $ch = [P512]::Send($Tree, 0x110A, [IntPtr]4, $it)          # TVGN_CHILD
            if ($ch -ne [IntPtr]::Zero) { & $walk $ch $path }
            $it = [P512]::Send($Tree, 0x110A, [IntPtr]1, $it)          # TVGN_NEXT
        }
    }
    & $walk ([P512]::Send($Tree, 0x110A, [IntPtr]0, [IntPtr]::Zero)) ''
    return , $items
}
function Select-Item([IntPtr]$Tree, [IntPtr]$It) {
    [void][P512]::Send($Tree, 0x1114, [IntPtr]::Zero, $It)             # TVM_ENSUREVISIBLE
    [void][P512]::Send($Tree, 0x110B, [IntPtr]9, $It)                  # TVM_SELECTITEM, TVGN_CARET
}
# the measured rings of a field: PrintWindow and the window's own surface
function Field-Rings([IntPtr]$Holder, [IntPtr]$Ctl) {
    $r = Win-Rel $Holder $Ctl
    $out = @{}
    $cc = Config-Capture $Holder; $b = $cc.B; $out.Retries = $cc.Retries
    if ($b) { $px = [P512]::Px($b); $out.PW = ("ring0 {0}; ring1 {1}" -f [P512]::Ring($px, $b.Width, $b.Height, $r[0], $r[1], $r[2], $r[3], 0), [P512]::Ring($px, $b.Width, $b.Height, $r[0], $r[1], $r[2], $r[3], 1)); $out.Bmp = $b }
    else { $out.PW = 'PrintWindow blocked' }
    $s = [P512]::Surface($Holder); $sp = [P512]::Px($s)
    $out.SF = ("ring0 {0}; ring1 {1}" -f [P512]::Ring($sp, $s.Width, $s.Height, $r[0], $r[1], $r[2], $r[3], 0), [P512]::Ring($sp, $s.Width, $s.Height, $r[0], $r[1], $r[2], $r[3], 1))
    $out.Surf = $s
    $out.R = $r
    return $out
}
function Field-State([IntPtr]$Holder, [IntPtr]$Tree, [IntPtr]$Ctl, [string]$Kind, [string]$PageSlug, [string]$PagePath, [string]$Theme) {
    # at rest (the focus on the tree)
    [void][P512]::PostMessageW($Holder, 0x0028, $Tree, [IntPtr]1); Start-Sleep -Milliseconds 600
    $rest = Field-Rings $Holder $Ctl
    $restName = if ($Kind -eq 'edit') { 'FIELD-REST' } else { 'FIELD-REST-combo' }
    Rows $restName $Theme ("{0} on {1}: PrintWindow {2} | surface {3}; rect {4}" -f $Kind, $PagePath, $rest.PW, $rest.SF, ($rest.R -join ','))
    if ($rest.Bmp) { Save-Crop $rest.Bmp $rest.R 8 ("core-config-{0}-{1}-rest" -f $PageSlug, $Kind) $Theme ("Configuration > {0}" -f $PagePath) ("control: {0} at rest" -f $Kind) 'normal' 'PrintWindow'; $rest.Bmp.Dispose() }
    Save-Crop $rest.Surf $rest.R 8 ("core-config-{0}-{1}-rest-surface" -f $PageSlug, $Kind) $Theme ("Configuration > {0}" -f $PagePath) ("control: {0} at rest" -f $Kind) 'normal' "read from the window's own surface (BitBlt)"; $rest.Surf.Dispose()
    # focused (WM_NEXTDLGCTL to the holder)
    [void][P512]::PostMessageW($Holder, 0x0028, $Ctl, [IntPtr]1); Start-Sleep -Milliseconds 700
    $fw = [P512]::FocusOf($Holder)
    $fwOk = ($fw -eq $Ctl -or [P512]::GetParent($fw) -eq $Ctl)
    $foc = Field-Rings $Holder $Ctl
    Rows ("FIELD-FOCUS-{0}" -f $Kind) $Theme ("{0} on {1}: PrintWindow {2} | surface {3}; the thread's focus window {4} [{5}] is the field: {6}; PrintWindow retries {7}" -f $Kind, $PagePath, $foc.PW, $foc.SF, $fw, [Drv098f]::Cls($fw), $fwOk, $foc.Retries)
    if ($foc.Bmp) {
        Save-Cap $foc.Bmp ("core-config-{0}-{1}-focused" -f $PageSlug, $Kind) $Theme ("Configuration > {0}" -f $PagePath) ("whole dialog, the {0} focused" -f $Kind) 'focused' 'WM_NEXTDLGCTL posted to the dialog; PrintWindow'
        Save-Crop $foc.Bmp $foc.R 8 ("core-config-{0}-{1}-focused-crop" -f $PageSlug, $Kind) $Theme ("Configuration > {0}" -f $PagePath) ("control: {0} focused" -f $Kind) 'focused' 'PrintWindow'
        $foc.Bmp.Dispose()
    }
    Save-Crop $foc.Surf $foc.R 8 ("core-config-{0}-{1}-focused-surface" -f $PageSlug, $Kind) $Theme ("Configuration > {0}" -f $PagePath) ("control: {0} focused" -f $Kind) 'focused' "read from the window's own surface (BitBlt)"; $foc.Surf.Dispose()
    [void][P512]::PostMessageW($Holder, 0x0028, $Tree, [IntPtr]1); Start-Sleep -Milliseconds 400
}
# a capture of Configuration; before run 1: a page was captured blank (not yet painted) or a checked
# box without its glyph - such a capture is taken again (repaint, at most 4 more times)
function Config-Capture([IntPtr]$h) {
    $retries = 0; $b = $null; $page = $null; $blank = $false; $glyphless = $false
    while ($true) {
        if ($b) { $b.Dispose(); $b = $null }
        $page = Current-Page $h
        $b = Dialog-Bitmap $h
        if ($null -eq $b) { break }
        $blank = $true; $glyphless = $false
        if ($page) {
            $pr = Win-Rel $h $page; $pxa = [P512]::Px($b)
            $pm = [P512]::Mode($pxa, $b.Width, $b.Height, $pr[0], $pr[1], $pr[2], $pr[3])
            $odd = 0
            for ($yy = [Math]::Max(0, $pr[1]); $yy -lt [Math]::Min($b.Height, $pr[3]) -and $odd -lt 300; $yy += 2) { for ($xx = [Math]::Max(0, $pr[0]); $xx -lt [Math]::Min($b.Width, $pr[2]); $xx += 2) { if ($pxa[$yy * $b.Width + $xx] -ne $pm) { $odd++ } } }
            $blank = ($odd -lt 300)
            foreach ($c in @(Kids $page | Where-Object { [Drv098f]::IsWindowVisible($_) -and (Is-Checkbox $_) -and [P512]::IsWindowEnabled($_) })) {
                if (([P512]::Send($c, 0x00F0, [IntPtr]::Zero, [IntPtr]::Zero)).ToInt64() -ne 1) { continue }
                $r = Win-Rel $h $c; $sq = [Math]::Max(13, [Math]::Min(20, ($r[3] - $r[1]) + 3))
                $x0 = if ([P512]::Style($c) -band 0x20) { $r[2] - $sq } else { $r[0] }
                # checker iteration 2: the Dark check mark of feature 512 is neutral (#F0F0F0 on #383838), not the
                # accent colour - a mark is saturated pixels (Default) or light pixels inside the box (Dark)
                if ([P512]::Saturated($pxa, $b.Width, $b.Height, $x0, $r[1], $x0 + $sq, $r[3], 60) -lt 20 -and [P512]::Light($pxa, $b.Width, $b.Height, $x0 + 1, $r[1], $x0 + [Math]::Min($sq, 14), $r[3], 200) -lt 8) { $glyphless = $true; break }
            }
        }
        if ((-not $blank -and -not $glyphless) -or $retries -ge 4) { break }
        $retries++; Start-Sleep -Milliseconds 700
    }
    return [pscustomobject]@{ B = $b; Page = $page; Retries = $retries; Blank = $blank; Glyphless = $glyphless }
}
function Strip-Check([IntPtr]$h, $b, [string]$Name, [string]$Theme) {
    $btns = @(Kids $h | Where-Object { [P512]::GetParent($_) -eq $h -and [Drv098f]::IsWindowVisible($_) -and [Cap416]::Cls($_) -eq 'Button' })
    $bad = @()
    foreach ($c in $btns) { $r = Win-Rel $h $c; $e = [P512]::EdgesIn($b, $r[0] + 2, $r[1] + 2, $r[2] - 2, $r[3] - 2); if ($e -lt 20) { $bad += , @($c, $r, $e) } }
    $script:StripPages++
    if (-not $bad.Count) { return }
    $script:StripBad++
    $s = [P512]::Surface($h)
    $parts = @()
    foreach ($x in $bad) {
        $c = $x[0]; $r = $x[1]
        $parts += ("'{0}' capture {1}, window DC {2}, {3}, style 0x{4:X8}" -f ([Drv098f]::Txt($c)), $x[2], [P512]::EdgesIn($s, $r[0] + 2, $r[1] + 2, $r[2] - 2, $r[3] - 2), [P512]::Pending($c), [P512]::Style($c))
    }
    $s.Dispose()
    $hold = ("holder style 0x{0:X8}, {1}" -f [P512]::Style($h), [P512]::Pending($h))
    foreach ($x in $bad) { [void][P512]::RepaintOne($x[0]) }
    Start-Sleep -Milliseconds 300
    $s2 = [P512]::Surface($h); $after = @()
    foreach ($x in $bad) { $r = $x[1]; $after += [P512]::EdgesIn($s2, $r[0] + 2, $r[1] + 2, $r[2] - 2, $r[3] - 2) }
    $s2.Dispose()
    Rows ("STRIP-{0}" -f $Name) $Theme ("{0} of {1} dialog buttons unpainted: {2}; {3}; after RedrawWindow of the button alone: window DC {4}" -f $bad.Count, $btns.Count, ($parts -join ' | '), $hold, ($after -join ','))
}
function Run-Config([int]$Id, [string]$Theme) {
    Guard-Mine
    $script:StripBad = 0; $script:StripPages = 0
    $known = Get-Tops $Id
    Post-Cmd (Get-Main $Id) 686
    $h = Find-Holder $Id $known
    if ($h -eq [IntPtr]::Zero) { Not-Driven 'core-config' $Theme 'Configuration' 'every page' 'normal' 'command 686 opened no window'; return }
    Start-Sleep -Milliseconds 1500
    $tree = @(Kids $h | Where-Object { [Drv098f]::Cls($_) -eq 'SysTreeView32' }) | Select-Object -First 1
    if (-not $tree) { Not-Driven 'core-config' $Theme 'Configuration' 'every page' 'normal' 'the tree of pages was not found'; [void](Close-Dlg $h); return }
    $items = Tree-Items $tree
    Out ("  Configuration {0}: {1} pages: {2}" -f $Theme, $items.Count, (($items | ForEach-Object { $_.Path }) -join ' | '))
    $slugs = @{}
    $haveChecks = $false; $haveDisabled = $false; $haveGroup = $false; $editPage = $null; $comboPage = $null
    foreach ($it in $items) {
        Guard-Mine
        $slug = Slug $it.Text
        if ($slugs.ContainsKey($slug)) { $slugs[$slug]++; $slug = "{0}-{1}" -f $slug, $slugs[$slug] } else { $slugs[$slug] = 1 }
        $it | Add-Member -NotePropertyName Slug -NotePropertyValue $slug -Force
        Select-Item $tree $it.H; Start-Sleep -Milliseconds 900
        $cc = Config-Capture $h
        $b = $cc.B; $page = $cc.Page; $retries = $cc.Retries; $blank = $cc.Blank; $glyphless = $cc.Glyphless
        if ($null -eq $b) { Not-Driven ("core-config-{0}" -f $slug) $Theme ("Configuration > {0}" -f $it.Path) 'whole dialog' 'normal' 'the repaint or the capture blocked for 15 s'; continue }
        $retryNote = if ($retries) { ("; captured again {0} times (blank page or a checked box without its glyph: a capture artefact){1}" -f $retries, $(if ($blank -or $glyphless) { ' - STILL blank/glyphless after the retries' } else { '' })) } else { '' }
        $ctls = if ($page) { @(Kids $page | Where-Object { [Drv098f]::IsWindowVisible($_) }) } else { @() }
        $checks = @($ctls | Where-Object { Is-Checkbox $_ })
        $on = @($checks | Where-Object { ([P512]::Send($_, 0x00F0, [IntPtr]::Zero, [IntPtr]::Zero)).ToInt64() -eq 1 })
        $off = @($checks | Where-Object { ([P512]::Send($_, 0x00F0, [IntPtr]::Zero, [IntPtr]::Zero)).ToInt64() -eq 0 })
        $dis = @($ctls | Where-Object { -not [P512]::IsWindowEnabled($_) -and (@('Button', 'Edit', 'ComboBox') -contains [Cap416]::Cls($_)) -and -not (Is-GroupBox $_) })
        $grp = @($ctls | Where-Object { Is-GroupBox $_ })
        Save-Cap $b ("core-config-{0}" -f $slug) $Theme ("Configuration > {0}" -f $it.Path) 'whole dialog, the page selected in the tree' 'normal' ("checkboxes {0} checked / {1} unchecked; disabled controls {2}; group boxes {3}; page dialog {4}{5}" -f $on.Count, $off.Count, $dis.Count, $grp.Count, $(if ($page) { 'found' } else { 'NOT found' }), $retryNote)
        # checker iteration 2 (C-1): the dialog's own buttons (OK / Cancel / Help) painted in the capture? When
        # one is not: the window DC now, its pending update region, then the button alone repainted
        Strip-Check $h $b ("config-{0}" -f $slug) $Theme
        # CHECK row: saturated pixels inside the glyph squares of the checked checkboxes
        if ($on.Count) {
            $px = [P512]::Px($b); $tot = 0; $first = -1
            foreach ($c in $on) {
                $r = Win-Rel $h $c; $hh = $r[3] - $r[1]; $sq = [Math]::Max(13, [Math]::Min(20, $hh + 3))
                $x0 = if ([P512]::Style($c) -band 0x20) { $r[2] - $sq } else { $r[0] }
                $n = [P512]::Saturated($px, $b.Width, $b.Height, $x0, $r[1], $x0 + $sq, $r[3], 60)
                $tot += $n; if ($first -lt 0) { $first = $n }
            }
            $u = -1
            if ($off.Count) { $r = Win-Rel $h $off[0]; $hh = $r[3] - $r[1]; $sq = [Math]::Max(13, [Math]::Min(20, $hh + 3)); $u = [P512]::Saturated($px, $b.Width, $b.Height, $r[0], $r[1], $r[0] + $sq, $r[3], 60) }
            Rows ("CHECK-config-{0}" -f $slug) $Theme ("{0} px in {1} checked boxes (first box {2} px); first unchecked box {3} px (PrintWindow, chroma > 60){4}" -f $tot, $on.Count, $first, $(if ($u -ge 0) { $u } else { '-' }), $retryNote)
        }
        # control-state captures, once per theme: checked + unchecked, disabled, group box
        if (-not $haveChecks -and $on.Count -and $off.Count) {
            $haveChecks = $true
            Save-Crop $b (Win-Rel $h $on[0]) 6 ("core-config-{0}-checkbox-checked" -f $slug) $Theme ("Configuration > {0}" -f $it.Path) ("control: checkbox '{0}'" -f (Tail ([Drv098f]::Txt($on[0])) 50)) 'checked'
            Save-Crop $b (Win-Rel $h $off[0]) 6 ("core-config-{0}-checkbox-unchecked" -f $slug) $Theme ("Configuration > {0}" -f $it.Path) ("control: checkbox '{0}'" -f (Tail ([Drv098f]::Txt($off[0])) 50)) 'unchecked'
        }
        if (-not $haveDisabled -and $dis.Count) {
            $haveDisabled = $true
            Save-Crop $b (Win-Rel $h $dis[0]) 6 ("core-config-{0}-disabled" -f $slug) $Theme ("Configuration > {0}" -f $it.Path) ("control: {0} '{1}'" -f [Cap416]::Cls($dis[0]), (Tail ([Drv098f]::Txt($dis[0])) 50)) 'disabled'
        }
        if ($grp.Count) {
            $gr = Group-Row $b $h ("config-{0}" -f $slug) $Theme
            if (-not $haveGroup -and $gr) { $haveGroup = $true; Save-Crop $b $gr 4 ("core-config-{0}-groupbox" -f $slug) $Theme ("Configuration > {0}" -f $it.Path) ("control: group box '{0}'" -f (Tail ([Drv098f]::Txt($grp[0])) 50)) 'normal' }
        }
        if (-not $editPage) {
            $e = @($ctls | Where-Object { [Cap416]::Cls($_) -eq 'Edit' -and [P512]::IsWindowEnabled($_) -and [Cap416]::Cls([P512]::GetParent($_)) -ne 'ComboBox' -and ((Rect-Of $_).right - (Rect-Of $_).left) -ge 40 }) | Select-Object -First 1
            if ($e) { $editPage = [pscustomobject]@{ Item = $it; Ctl = $e } }
        }
        if (-not $comboPage) {
            $cb = @($ctls | Where-Object { [Cap416]::Cls($_) -eq 'ComboBox' -and [P512]::IsWindowEnabled($_) }) | Select-Object -First 1
            if ($cb) { $comboPage = [pscustomobject]@{ Item = $it; Ctl = $cb } }
        }
        $b.Dispose()
    }
    Rows 'STRIP-SUMMARY' $Theme ("{0} of {1} Configuration pages captured with an unpainted dialog button" -f [int]$script:StripBad, [int]$script:StripPages)
    if (-not $haveChecks) { Not-Driven 'core-config-checkbox' $Theme 'Configuration' 'control: checkbox' 'checked' 'no page holds both a checked and an unchecked checkbox' }
    if (-not $haveDisabled) { Not-Driven 'core-config-disabled' $Theme 'Configuration' 'control: a disabled control' 'disabled' 'no page holds a visible disabled button, edit or combo box' }
    if (-not $haveGroup) { Not-Driven 'core-config-groupbox' $Theme 'Configuration' 'control: group box' 'normal' 'no page holds a group box' }
    # the fields at rest and focused
    foreach ($fp in @(@('edit', $editPage), @('combo', $comboPage))) {
        Guard-Mine
        $kind = $fp[0]; $pg = $fp[1]
        if (-not $pg) { Not-Driven ("core-config-{0}-focused" -f $kind) $Theme 'Configuration' ("control: {0}" -f $kind) 'focused' ("no page holds an enabled {0}" -f $kind); continue }
        Select-Item $tree $pg.Item.H; Start-Sleep -Milliseconds 900
        if (-not [Drv098f]::IsWindowVisible($pg.Ctl)) { Not-Driven ("core-config-{0}-focused" -f $kind) $Theme 'Configuration' ("control: {0}" -f $kind) 'focused' 'the field was not visible after its page was selected again'; continue }
        Field-State $h $tree $pg.Ctl $kind $pg.Item.Slug $pg.Item.Path $Theme
    }
    [void](Close-Dlg $h)
    Start-Sleep -Milliseconds 600
    Close-Strays $Id $known
    Sync $Id
}

# ---- a live switch Default -> Dark -> Default with Configuration open ----------------------
function Run-Live([int]$Id) {
    Guard-Mine
    $main = Get-Main $Id
    $known = Get-Tops $Id
    Post-Cmd $main 686
    $h = Find-Holder $Id $known
    if ($h -eq [IntPtr]::Zero) { Not-Driven 'core-live-config' 'default' 'Configuration (live switch)' 'whole dialog' 'normal' 'command 686 opened no window'; return }
    Start-Sleep -Milliseconds 1500
    $c0 = Config-Capture $h; $b0 = $c0.B
    if ($b0) { Save-Cap $b0 'core-live-config-start' 'default' 'Configuration (live switch)' 'whole dialog before the switch' 'normal' 'opened in Default' }
    $steps = @(@(2944, 'dark', 'core-live-config-to-dark', 'after Default -> Dark (CM_THEME_DARK posted to the main window while Configuration is open)'),
               @(2943, 'default', 'core-live-config-back', 'after Dark -> Default (CM_THEME_DEFAULT)'))
    foreach ($s in $steps) {
        Guard-Mine
        Post-Cmd $main $s[0]; Start-Sleep -Milliseconds 4000
        Sync $Id
        $cl = Config-Capture $h; $b = $cl.B
        if ($null -eq $b) { Not-Driven $s[2] $s[1] 'Configuration (live switch)' $s[3] 'normal' 'the capture blocked'; continue }
        $d = if ($b0) { [P512]::Diff($b0, $b) } else { -2 }
        Save-Cap $b $s[2] $s[1] 'Configuration (live switch)' ("whole dialog " + $s[3]) 'normal' ("{0} pixels differ from the capture before the switch; captured again {1} times (blank page: a capture artefact)" -f $d, $cl.Retries)
        $m = Stable-Capture $main
        Save-Cap $m ($s[2] -replace 'config', 'main') $s[1] 'Main window behind Configuration (live switch)' ("whole window " + $s[3]) 'normal' 'the main window is disabled while Configuration is open'
        $m.Dispose()
        Rows ("LIVE-{0}" -f $s[1].ToUpper()) $s[1] ("Configuration differs from its capture before the switch in {0} px" -f $d)
        $b.Dispose()
    }
    if ($b0) { $b0.Dispose() }
    [void](Close-Dlg $h)
    Start-Sleep -Milliseconds 600
    Close-Strays $Id $known
}

# ======== follow-up of the review (review\consolidated.md section 5): M-1, M-3, M-5, M-7, M-8, M-10 ========
if (-not ('N512' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Text;
public static class N512
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int left, top, right, bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int x, y; }
    [StructLayout(LayoutKind.Sequential)] public struct MENUBARINFO { public int cbSize; public RECT rcBar; public IntPtr hMenu; public IntPtr hwndMenu; public int flags; }
    [DllImport("user32.dll")] public static extern IntPtr GetMenu(IntPtr h);
    [DllImport("user32.dll")] public static extern int GetMenuItemCount(IntPtr m);
    [DllImport("user32.dll")] public static extern IntPtr GetSubMenu(IntPtr m, int pos);
    [DllImport("user32.dll")] public static extern uint GetMenuState(IntPtr m, uint id, uint flags);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetMenuStringW(IntPtr m, uint id, StringBuilder s, int n, uint flags);
    [DllImport("user32.dll")] static extern bool GetMenuItemRect(IntPtr h, IntPtr m, uint item, out RECT r);
    [DllImport("user32.dll")] static extern bool GetMenuBarInfo(IntPtr h, int obj, int item, ref MENUBARINFO mbi);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr h, ref POINT p);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
    [DllImport("user32.dll")] static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint t, out IntPtr r);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
    public static long Send(IntPtr h, uint m, long w, long l) { IntPtr r; if (SendMessageTimeoutW(h, m, (IntPtr)w, (IntPtr)l, 0, 10000, out r) == IntPtr.Zero) return -999; return r.ToInt64(); }
    public static void Post(IntPtr h, uint m, long w, long l) { PostMessageW(h, m, (IntPtr)w, (IntPtr)l); }
    public static void Key(IntPtr h, int vk) { PostMessageW(h, 0x0100, (IntPtr)vk, (IntPtr)1); PostMessageW(h, 0x0101, (IntPtr)vk, unchecked((IntPtr)0xC0000001)); }
    public static string MenuText(IntPtr m, int pos) { var s = new StringBuilder(512); GetMenuStringW(m, (uint)pos, s, 512, 0x400); return s.ToString(); }
    public static RECT ItemRect(IntPtr m, int pos) { RECT r; if (!GetMenuItemRect(IntPtr.Zero, m, (uint)pos, out r)) { r = new RECT(); } return r; }
    public static RECT BarRect(IntPtr h) { var mbi = new MENUBARINFO(); mbi.cbSize = Marshal.SizeOf(typeof(MENUBARINFO)); if (!GetMenuBarInfo(h, unchecked((int)0xFFFFFFFD), 0, ref mbi)) return new RECT(); return mbi.rcBar; }
    public static POINT ClientOrigin(IntPtr h) { POINT p; p.x = 0; p.y = 0; ClientToScreen(h, ref p); return p; }
    public static Bitmap WholeFlags(IntPtr h, uint flags)
    {
        RECT r; GetWindowRect(h, out r);
        int w = Math.Max(1, r.right - r.left), hh = Math.Max(1, r.bottom - r.top);
        var bmp = new Bitmap(w, hh, PixelFormat.Format32bppRgb);
        using (var g = Graphics.FromImage(bmp)) { IntPtr dc = g.GetHdc(); PrintWindow(h, dc, flags); g.ReleaseHdc(dc); }
        return bmp;
    }
    static int[] Px(Bitmap b)
    {
        var d = b.LockBits(new Rectangle(0, 0, b.Width, b.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb);
        int[] px = new int[b.Width * b.Height];
        for (int y = 0; y < b.Height; y++) Marshal.Copy(IntPtr.Add(d.Scan0, y * d.Stride), px, y * b.Width, b.Width);
        b.UnlockBits(d);
        for (int i = 0; i < px.Length; i++) px[i] &= 0xFFFFFF;
        return px;
    }
    static double Lin(int v) { double s = v / 255.0; return s <= 0.03928 ? s / 12.92 : Math.Pow((s + 0.055) / 1.055, 2.4); }
    static double Lum(int c) { return 0.2126 * Lin((c >> 16) & 255) + 0.7152 * Lin((c >> 8) & 255) + 0.0722 * Lin(c & 255); }
    static double Contrast(int a, int b) { double x = Lum(a), y = Lum(b); return (Math.Max(x, y) + 0.05) / (Math.Min(x, y) + 0.05); }
    static int Mode(int[] px, int w, int x0, int y0, int x1, int y1)
    {
        var h = new Dictionary<int, int>();
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { int c = px[y * w + x]; int v; h.TryGetValue(c, out v); h[c] = v + 1; }
        int bg = 0, top = -1; foreach (var kv in h) if (kv.Value > top) { top = kv.Value; bg = kv.Key; }
        return bg;
    }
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
    // the arrow column ax0..x1 of a menu row: the row's background, its darkest pixel and the pixel
    // of the highest contrast to the background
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
}
'@
}
$NativeSettleMs = 1200
$ViewerClass = "Salamander's Viewer Window"
function NClean([string]$S) { return (($S -replace '&', '' -replace "`t.*$", '').Trim() -replace '\.\.\.$', '') }
function NSlug([string]$S) { $x = ($S -replace '&', '' -replace "`t.*$", '').ToLower() -replace '[^a-z0-9]+', '-'; return $x.Trim('-') }
function NMnemonic([string]$S) { $m = [regex]::Match($S, '&([^&])'); if ($m.Success) { return [int][char]::ToLower($m.Groups[1].Value[0]) }; return 0 }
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
function Close-NPopups([int]$Id, [IntPtr]$Owner) {
    foreach ($h in @(Popups-Any $Id)) { [N512]::Key($h, 0x1B) }
    if ($Owner -ne [IntPtr]::Zero) { [N512]::Post($Owner, 0x001F, 0, 0) }
    for ($w = 0; $w -lt 30 -and @(Popups-Any $Id | Where-Object { [Drv098f]::IsWindowVisible($_) }).Count; $w++) { Start-Sleep -Milliseconds 100 }
}
# a native popup (#32768): the rows of its items that open a submenu (GetMenuItemRect while shown)
function Measure-NativeArrows($Bmp, [IntPtr]$Pop, [IntPtr]$HMenu, [string]$RowId, [string]$Theme) {
    $pr = Rect-Of $Pop; $n = [N512]::GetMenuItemCount($HMenu); $parts = @()
    for ($j = 0; $j -lt $n; $j++) {
        if ([N512]::GetSubMenu($HMenu, $j) -eq [IntPtr]::Zero) { continue }
        $r = [N512]::ItemRect($HMenu, $j)
        if ($r.right -le $r.left) { $parts += ("item {0}: no rectangle" -f $j); continue }
        $x0 = $r.left - $pr.left; $y0 = $r.top - $pr.top; $x1 = $r.right - $pr.left; $y1 = $r.bottom - $pr.top
        $mc = 0.0; $ink = 0
        $a = [N512]::Arrow($Bmp, $x0, $y0, $x1, $y1, $x1 - 20, [ref]$mc, [ref]$ink)
        $sel = if (([N512]::GetMenuState($HMenu, [uint32]$j, 0x400) -band 0x80) -ne 0) { ' [selected]' } else { '' }
        $nm = NClean ([N512]::MenuText($HMenu, $j)); if (-not $nm) { $nm = "item $j" }
        $parts += ("'{0}'{1} rows y{2}-{3}: {4}" -f $nm, $sel, $y0, $y1, $a)
    }
    if ($parts.Count) { Rows $RowId $Theme ($parts -join ' | ') }
    return $parts.Count
}
# opens popup k of a window's native menu bar (its mnemonic, else Alt-mode + Right x k + Down); with
# $Sel >= 0 also selects item Sel of the popup and opens its submenu (Right); returns the popups
function Open-Native([int]$Id, [IntPtr]$W, [int]$K, [int]$Letter, [int]$Sel = -1, [IntPtr]$Sub = [IntPtr]::Zero) {
    for ($attempt = 0; $attempt -lt 3; $attempt++) {
        Close-NPopups $Id $W
        if ($Letter -and $attempt -lt 2) { [N512]::Post($W, 0x0112, 0xF100, $Letter) }
        else { [N512]::Post($W, 0x0112, 0xF100, 0); Start-Sleep -Milliseconds 200; for ($i = 0; $i -lt $K; $i++) { [N512]::Key($W, 0x27) }; [N512]::Key($W, 0x28) }
        $p = @(Wait-PopupsStable $Id 1)
        if (-not $p.Count) { continue }
        if ($Sel -lt 0) { return $p }
        $pop = $p[0]
        [void][N512]::Send($pop, 0x01E5, $Sel, 0)   # MN_SELECTITEM
        Start-Sleep -Milliseconds 120
        if ($Sub -ne [IntPtr]::Zero -and ([N512]::GetMenuState($Sub, [uint32]$Sel, 0x400) -band 0x80) -eq 0) {
            for ($d = 0; $d -lt 40 -and ([N512]::GetMenuState($Sub, [uint32]$Sel, 0x400) -band 0x80) -eq 0; $d++) { [N512]::Key($pop, 0x28); Start-Sleep -Milliseconds 60 }
        }
        [N512]::Key($pop, 0x27)
        $p2 = @(Wait-PopupsStable $Id 2)
        if ($p2.Count -ge 2) { return $p2 }
    }
    return @()
}
# a native popup captured twice more: its window DC (BitBlt) and PrintWindow(0) (WM_PRINT)
function Alt-Captures([IntPtr]$Pop, [IntPtr]$HMenu, [string]$IdS, [string]$Theme, [string]$Window, [string]$RowId) {
    if (-not [Drv098f]::IsWindow($Pop)) { return }
    $s = [P512]::Surface($Pop)
    Save-Cap $s "$IdS-surface" $Theme $Window 'popup read from its window DC (BitBlt)' 'normal' 'second capture method: what is on the popup surface'
    [void](Measure-NativeArrows $s $Pop $HMenu ("{0}-SURFACE" -f $RowId) $Theme)
    $s.Dispose()
    $w = [N512]::WholeFlags($Pop, 0)
    Save-Cap $w "$IdS-wmprint" $Theme $Window 'popup through PrintWindow(0) (WM_PRINT)' 'normal' 'third capture method: the popup paints itself into the capture'
    [void](Measure-NativeArrows $w $Pop $HMenu ("{0}-WMPRINT" -f $RowId) $Theme)
    $w.Dispose()
}
# VIEW-LINE: light pixels in the rows between the menu bar's bottom and the client area's top
function View-Line([IntPtr]$W, [string]$IdArea, [string]$RowArea, [string]$Window, [string]$Theme) {
    $bar = [N512]::BarRect($W)
    if ($bar.bottom -le $bar.top) { Rows "VIEW-LINE-$RowArea" $Theme 'no menu bar rectangle (GetMenuBarInfo failed)'; return }
    $wr = Rect-Of $W; $co = [N512]::ClientOrigin($W); $cr = New-Object N512+RECT; [void][N512]::GetClientRect($W, [ref]$cr)
    $y0 = $bar.bottom - $wr.top; $y1 = $co.y - $wr.top
    $x0 = $co.x - $wr.left; $x1 = $x0 + $cr.right
    $note = ''
    if ($y1 -le $y0) { $note = ' (no gap: the row just above the client area measured)'; $y0 = $y1 - 1 }
    [void][P512]::RepaintTimed($W, 10000); Start-Sleep -Milliseconds 400
    foreach ($kind in @('PrintWindow', 'WindowDC')) {
        $b = if ($kind -eq 'PrintWindow') { [P512]::WholeTimed($W, 15000) } else { [P512]::Surface($W) }
        if ($null -eq $b) { Rows "VIEW-LINE-$RowArea" $Theme "$kind capture blocked"; continue }
        $cols = ''
        $n = [N512]::Light($b, 110, $x0, $y0, $x1, $y1, [ref]$cols)
        $rc = [N512]::RowColours($b, $x0, $x1, [Math]::Max(0, $y0 - 2), $y1 + 2)
        Rows "VIEW-LINE-$RowArea" $Theme ("{0}: menu bar bottom y{1}, client top y{2}{3}; light neutral pixels in y{1}..y{4} x{5}..{6}: {7} [{8}]; row colours y{9}..y{10}: {11}" -f $kind, $y0, $y1, $note, ($y1 - 1), $x0, $x1, $n, $cols, [Math]::Max(0, $y0 - 2), ($y1 + 1), $rc)
        if ($kind -eq 'WindowDC') { Save-Cap $b "$IdArea-window-surface" $Theme $Window 'whole window read from the window DC (BitBlt, no repaint)' 'normal' 'second capture method for the row under the menu bar; on a hidden desktop the window DC can be stale - compare with the PrintWindow capture' }
        $b.Dispose()
    }
}
# every popup of a native menu bar with every submenu; ids <IdArea>-menu-<slug>[-sub-<s> | -selected-<s>][-surface | -wmprint]
function Scan-Native([int]$Id, [IntPtr]$W, [string]$IdArea, [string]$RowArea, [string]$WinName, [string]$Theme) {
    $bar = [N512]::GetMenu($W)
    if ($bar -eq [IntPtr]::Zero) { Not-Driven "$IdArea-menu" $Theme $WinName 'menu bar' 'normal' 'the window has no native menu bar (GetMenu)'; return }
    $n = [N512]::GetMenuItemCount($bar)
    if ($n -le 0) { Not-Driven "$IdArea-menu" $Theme $WinName 'menu bar' 'normal' 'the menu bar has no items'; return }
    Out ("  {0} menu bar: {1} items: {2}" -f $IdArea, $n, ((0..($n - 1) | ForEach-Object { "'" + (Esc ([N512]::MenuText($bar, $_))) + "'" }) -join ' '))
    for ($k = 0; $k -lt $n; $k++) {
        Guard-Mine
        $sub = [N512]::GetSubMenu($bar, $k)
        if ($sub -eq [IntPtr]::Zero) { continue }
        $txt = [N512]::MenuText($bar, $k); $name = NClean $txt; $slug = NSlug $txt
        if (-not $slug) { $slug = "item$k"; $name = "item $k" }
        $letter = NMnemonic $txt
        $mid = "$IdArea-menu-$slug"
        $p = @(Open-Native $Id $W $k $letter)
        if (-not $p.Count) { Not-Driven $mid $Theme ("{0} > {1} menu" -f $WinName, $name) 'popup' 'normal' 'the popup did not open (SC_KEYMENU)'; continue }
        $pop = $p[0]
        Start-Sleep -Milliseconds $NativeSettleMs   # owner-drawn rows of a dark popup paint late
        $hm = [IntPtr]([N512]::Send($pop, 0x01E1, 0, 0))   # MN_GETHMENU
        if ($hm -eq [IntPtr]::Zero -or $hm.ToInt64() -eq -999) { $hm = $sub }
        $b = Stable-Capture $pop
        $subs = @()
        if ($b) {
            Save-Cap $b $mid $Theme ("{0} > {1} menu" -f $WinName, $name) 'popup' 'normal' ("window class {0}; opened from the keyboard (SC_KEYMENU, first row selected)" -f [Drv098f]::Cls($pop))
            [void](Measure-NativeArrows $b $pop $hm ("MENU-ARROW-{0}-{1}" -f $RowArea, $slug) $Theme)
            $b.Dispose()
            Alt-Captures $pop $hm $mid $Theme ("{0} > {1} menu" -f $WinName, $name) ("MENU-ARROW-{0}-{1}" -f $RowArea, $slug)
        }
        $cnt = [N512]::GetMenuItemCount($hm)
        for ($j = 0; $j -lt $cnt; $j++) { if ([N512]::GetSubMenu($hm, $j) -ne [IntPtr]::Zero) { $subs += $j } }
        Out ("  {0}: {1} items, submenus at {2}" -f $mid, $cnt, ($subs -join ','))
        $names = @{}; foreach ($j in $subs) { $names[$j] = [N512]::MenuText($hm, $j) }
        Close-NPopups $Id $W
        foreach ($j in $subs) {
            Guard-Mine
            $sn = NClean $names[$j]; $ss = NSlug $names[$j]; if (-not $ss) { $ss = "item$j"; $sn = "item $j" }
            $sid = "$IdArea-menu-$slug-sub-$ss"
            $q = @(Open-Native $Id $W $k $letter $j $hm)
            if ($q.Count -lt 2) { Not-Driven $sid $Theme ("{0} > {1} > {2}" -f $WinName, $name, $sn) ("submenu {0}" -f $sn) 'normal' $(if (([N512]::GetMenuState($hm, [uint32]$j, 0x400) -band 3) -ne 0) { 'the item is disabled (grayed) - its submenu cannot open; the disabled row is in the popup capture' } else { 'the submenu did not open (MN_SELECTITEM / Down + Right)' }); continue }
            $par = $null; $chi = $null
            foreach ($h in $q) { if ([IntPtr]([N512]::Send($h, 0x01E1, 0, 0)) -eq $hm) { $par = $h } else { $chi = $h } }
            if (-not $par) { $par = $q[0]; $chi = $q[1] }
            Start-Sleep -Milliseconds $NativeSettleMs
            $bc = Stable-Capture $chi; $bp = Stable-Capture $par
            if ($bp) {
                Save-Cap $bp "$IdArea-menu-$slug-selected-$ss" $Theme ("{0} > {1} menu" -f $WinName, $name) ("popup, the row '{0}' (opens a submenu) selected from the keyboard" -f $sn) 'selected-row' 'the submenu is open beside it'
                [void](Measure-NativeArrows $bp $par $hm ("MENU-ARROW-{0}-{1}-selected-{2}" -f $RowArea, $slug, $ss) $Theme)
                $bp.Dispose()
            }
            if ($bc) {
                Save-Cap $bc $sid $Theme ("{0} > {1} > {2}" -f $WinName, $name, $sn) ("submenu {0}" -f $sn) 'normal' ("opened from the keyboard (Right); window class {0}" -f [Drv098f]::Cls($chi))
                $hc = [IntPtr]([N512]::Send($chi, 0x01E1, 0, 0))
                if ($hc -ne [IntPtr]::Zero -and $hc.ToInt64() -ne -999) { [void](Measure-NativeArrows $bc $chi $hc ("MENU-ARROW-{0}-{1}-{2}" -f $RowArea, $slug, $ss) $Theme) }
                $bc.Dispose()
                if ($hc -ne [IntPtr]::Zero -and $hc.ToInt64() -ne -999) { Alt-Captures $chi $hc $sid $Theme ("{0} > {1} > {2}" -f $WinName, $name, $sn) ("MENU-ARROW-{0}-{1}-{2}" -f $RowArea, $slug, $ss) }
                Alt-Captures $par $hm "$IdArea-menu-$slug-selected-$ss" $Theme ("{0} > {1} menu" -f $WinName, $name) ("MENU-ARROW-{0}-{1}-selected-{2}" -f $RowArea, $slug, $ss)
            }
            Close-NPopups $Id $W
        }
    }
    Close-NPopups $Id $W
}

# ---- M-1: the core's internal viewer (a text file of an extension no plug-in claims) ----------
function Run-Viewer([int]$Id, [string]$Theme) {
    $main = Get-Main $Id
    $v = [IntPtr]::Zero; $how = ''
    foreach ($cmd in @(742, 753)) {   # F3, then Alt+F3
        Guard-Mine
        [void](Do-ChangeDir $Id $ViewFile); Sync $Id; Start-Sleep -Milliseconds 600
        $known = Get-Tops $Id
        Post-Cmd $main $cmd
        $w = Wait-New $Id $known 30
        if ($w -eq [IntPtr]::Zero) { Out ("  viewer: command {0} opened no window" -f $cmd); continue }
        Start-Sleep -Milliseconds 2000
        if ([Drv098f]::Cls($w) -eq $ViewerClass) { $v = $w; $how = $(if ($cmd -eq 742) { 'F3 (CM_VIEW)' } else { 'Alt+F3 (CM_ALTVIEW)' }); break }
        Out ("  viewer: command {0} opened {1} - closed" -f $cmd, (WinDesc $w))
        [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 1500
        Close-Strays $Id $known
    }
    if ($v -eq [IntPtr]::Zero) { Not-Driven 'core-viewer-window' $Theme 'Internal viewer' 'whole window' 'normal' ("neither F3 nor Alt+F3 on {0} opened the class '{1}'" -f (Split-Path $ViewFile -Leaf), $ViewerClass); [void](Do-ChangeDir $Id $Left); return }
    try {
        [void][N512]::ShowWindow($v, 9); [void][Cap416]::SetWindowPos($v, [IntPtr]::Zero, 40, 40, 1000, 700, 0x0014); Start-Sleep -Milliseconds 1500
        [void][P512]::RepaintTimed($v, 15000); Start-Sleep -Milliseconds 500
        $b = Stable-Capture $v
        Save-Cap $b 'core-viewer-window' $Theme 'Internal viewer' ("whole window with {0}" -f (Split-Path $ViewFile -Leaf)) 'normal' ("opened by {0}; window class {1}; 1000x700" -f $how, $ViewerClass)
        $b.Dispose()
        View-Line $v 'core-viewer' 'viewer' 'Internal viewer' $Theme
        Scan-Native $Id $v 'core-viewer' 'viewer' 'Internal viewer' $Theme
    }
    finally {
        Close-NPopups $Id $v
        [void][Drv098f]::PostMessageW($v, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 1500
        [void](Do-ChangeDir $Id $Left); Sync $Id
    }
}

# ---- M-3: Files > New alone (the shell fills it; captured once both popups are larger than 30x20)
function Run-FilesNew([int]$Id, [string]$Theme) {
    $main = Get-Main $Id
    $mrb = @(Get-Desc $main 'ReBarWindow32') | Select-Object -First 1
    $bar = $null; if ($mrb) { $bar = @(Get-Desc $mrb 'WinLib Universal Window2') | Select-Object -First 1 }
    if (-not $bar) { Not-Driven 'core-menu-files-new' $Theme 'Main menu > Files > New' 'submenu New' 'normal' 'the main menu bar was not found'; return }
    # the x of the second popup of the bar (Files)
    $r = Rect-Of $bar; $seen = @(); $fx = -1
    for ($x = 8; $x -lt ($r.right - $r.left) - 4 -and $fx -lt 0; $x += 8) {
        $got = @(Try-Open $Id $bar $x @() 1)
        if ($got.Count) { if ($seen -notcontains $got[0].Left) { $seen += $got[0].Left; if ($seen.Count -eq 2) { $fx = $x } } }
        foreach ($q in $got) { $q.Bmp.Dispose() }
    }
    Wait-NoPopups $Id
    if ($fx -lt 0) { Not-Driven 'core-menu-files-new' $Theme 'Main menu > Files > New' 'submenu New' 'normal' 'the Files popup was not found on the bar'; return }
    $got = @(Open-Sub $Id $bar $fx @(0x26, 0x26, 0x27))
    if ($got.Count -ge 2) {
        Save-Cap $got[1].Bmp 'core-menu-files-new' $Theme 'Main menu > Files > New' 'submenu New' 'normal' ("opened by keys 0x26 0x26 0x27 from a click on the bar; the submenu's first row is selected (opened from the keyboard); M-3: captured once both popups were larger than 30x20 ({0}x{1})" -f $got[1].Bmp.Width, $got[1].Bmp.Height)
        Save-Cap $got[0].Bmp 'core-menu-files-new-parent' $Theme 'Main menu > Files' 'the parent popup while New is open' 'selected-row' 'the item that opened the submenu is selected (hot)'
    }
    else { Not-Driven 'core-menu-files-new' $Theme 'Main menu > Files > New' 'submenu New' 'normal' 'the shell-filled submenu did not reach 30x20 in 6 tries' }
    foreach ($q in $got) { $q.Bmp.Dispose() }
    Wait-NoPopups $Id
}

# ---- M-7: checkbox lists ------------------------------------------------------------------------
function List-States([IntPtr]$Lv) {
    $n = [N512]::Send($Lv, 0x1004, 0, 0)   # LVM_GETITEMCOUNT
    $on = 0; $off = 0
    for ($i = 0; $i -lt $n; $i++) { $st = ([N512]::Send($Lv, 0x102C, $i, 0xF000) -shr 12); if ($st -eq 2) { $on++ } elseif ($st -eq 1) { $off++ } }
    return ("{0} rows: {1} checked, {2} unchecked" -f $n, $on, $off)
}
function Run-Lists([int]$Id, [string]$Theme) {
    $main = Get-Main $Id
    # Find > Options > Ignore: the names list (CEditListBox with checkbox icons)
    Guard-Mine
    $known = Get-Tops $Id
    Post-Cmd $main 741
    $f = Wait-New $Id $known 12
    if ($f -eq [IntPtr]::Zero) { Not-Driven 'core-dlg-find-ignore' $Theme 'Find > Options > Ignore' 'whole dialog' 'normal' 'the Find window did not open' }
    else {
        Start-Sleep -Milliseconds 1200
        $k2 = Get-Tops $Id
        [void][P512]::PostMessageW($f, 0x0111, [IntPtr]2293, [IntPtr]::Zero)   # CM_FIND_IGNORE
        $d = Wait-New $Id $k2 10
        if ($d -eq [IntPtr]::Zero) { Not-Driven 'core-dlg-find-ignore' $Theme 'Find > Options > Ignore' 'whole dialog' 'normal' 'CM_FIND_IGNORE opened no window' }
        else {
            Start-Sleep -Milliseconds 800
            $lb = @(Kids $d | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2531 -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
            $cnt = if ($lb) { [N512]::Send($lb, 0x018B, 0, 0) } else { -1 }   # LB_GETCOUNT
            $b = Dialog-Bitmap $d
            if ($b) {
                Save-Cap $b 'core-dlg-find-ignore' $Theme 'Find > Options > Ignore (names list)' 'whole dialog' 'normal' ("the list of ignored folders with checkbox icons (finddlg2.cpp, CreateCheckboxImagelist); {0} rows (the last may be the empty new-item row)" -f $cnt)
                if ($lb) { Save-Crop $b (Win-Rel $d $lb) 4 'core-list-find-ignore' $Theme 'Find > Options > Ignore' 'control: the names list (checkbox icons)' 'normal' 'as the dialog opened (the first row selected)' }
                $b.Dispose()
            }
            # the first row's checkbox toggled with Space (the dialog works on a copy; it is cancelled)
            if ($lb -and $cnt -ge 2) {
                [void][N512]::Send($lb, 0x0186, 0, 0)   # LB_SETCURSEL 0
                [void][P512]::PostMessageW($d, 0x0028, $lb, [IntPtr]1); Start-Sleep -Milliseconds 300
                [N512]::Key($lb, 0x20); Start-Sleep -Milliseconds 700
                $b = Dialog-Bitmap $d
                if ($b) {
                    Save-Cap $b 'core-dlg-find-ignore-toggled' $Theme 'Find > Options > Ignore (names list)' 'whole dialog, the first row toggled with Space' 'checked/unchecked' 'the first row''s checkbox toggled once (Space) so that both states show; the dialog works on a copy and is cancelled - nothing saved'
                    Save-Crop $b (Win-Rel $d $lb) 4 'core-list-find-ignore-toggled' $Theme 'Find > Options > Ignore' 'control: the names list, the first row toggled' 'checked/unchecked' 'compare with core-list-find-ignore: the first row in the other state'
                    $b.Dispose()
                }
            }
            elseif ($lb) { Not-Driven 'core-list-find-ignore-toggled' $Theme 'Find > Options > Ignore' 'control: the names list, a row toggled' 'checked/unchecked' ("the list has {0} rows" -f $cnt) }
            [void](Close-Dlg $d); Start-Sleep -Milliseconds 400
        }
        [void](Close-Dlg $f); Start-Sleep -Milliseconds 600
        Close-Strays $Id $known
    }
    # Options > Import Settings from Salamander: the source page, Next (reads the source, imports
    # nothing), the groups page (a check box list view), Cancel
    Guard-Mine
    $known = Get-Tops $Id
    Post-Cmd $main 2948
    $p0 = Wait-New $Id $known 12
    if ($p0 -eq [IntPtr]::Zero) { Not-Driven 'core-dlg-import-groups' $Theme 'Import Settings from Salamander' 'whole dialog' 'normal' 'command 2948 opened no window' }
    else {
        Start-Sleep -Milliseconds 1000
        Capture-Dialog $Id $p0 'core-dlg-import-source' $Theme 'Import Settings from Salamander - source page'
        $ok = @(Kids $p0 | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 1 -and [Drv098f]::Cls($_) -eq 'Button' }) | Select-Object -First 1
        if ($ok -and [P512]::IsWindowEnabled($ok)) {
            $k2 = Get-Tops $Id
            Post-Cmd $p0 1   # Next: the source is read, nothing is imported
            $p1 = Wait-New $Id $k2 15
            if ($p1 -ne [IntPtr]::Zero) {
                Start-Sleep -Milliseconds 1200
                $lv = @(Kids $p1 | Where-Object { [Drv098f]::Cls($_) -eq 'SysListView32' -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
                if ($lv) {
                    $st = List-States $lv
                    $b = Dialog-Bitmap $p1
                    if ($b) {
                        Save-Cap $b 'core-dlg-import-groups' $Theme 'Import Settings from Salamander - groups page' 'whole dialog' 'normal' ("the groups list view with check boxes (cfgimpdlg.cpp, LVS_EX_CHECKBOXES): {0}; reached with Next from the source page (read-only), cancelled - nothing imported" -f $st)
                        Save-Crop $b (Win-Rel $p1 $lv) 4 'core-list-import-groups' $Theme 'Import Settings from Salamander - groups page' 'control: the groups list (check boxes)' 'checked/unchecked' $st
                        $b.Dispose()
                    }
                }
                else { Capture-Dialog $Id $p1 'core-dlg-import-next' $Theme 'Import Settings from Salamander - after Next'; Not-Driven 'core-dlg-import-groups' $Theme 'Import Settings from Salamander - groups page' 'whole dialog' 'normal' ("Next opened [{0}] without a list view (captured as core-dlg-import-next)" -f (Tail ([Drv098f]::Txt($p1)) 50)) }
                [void](Close-Dlg $p1 -AllowOk:(-not $lv)); Start-Sleep -Milliseconds 600
            }
            else { Not-Driven 'core-dlg-import-groups' $Theme 'Import Settings from Salamander - groups page' 'whole dialog' 'normal' 'Next opened no window' }
        }
        else { Not-Driven 'core-dlg-import-groups' $Theme 'Import Settings from Salamander - groups page' 'whole dialog' 'normal' 'the source page offers no source (Next disabled)' }
        foreach ($h in @(Get-Tops $Id | Where-Object { $known -notcontains $_ })) { [void](Close-Dlg $h) }
        Close-Strays $Id $known
    }
    # Options > Archivers Autoconfiguration: the list of found archivers (no disk scan at the start)
    Guard-Mine
    $known = Get-Tops $Id
    Post-Cmd $main 685
    $ac = Wait-New $Id $known 15
    if ($ac -eq [IntPtr]::Zero) { Not-Driven 'core-dlg-autoconfig' $Theme 'Archivers Autoconfiguration' 'whole dialog' 'normal' 'command 685 opened no window' }
    else {
        Start-Sleep -Milliseconds 2500
        $lv = @(Kids $ac | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 1017 }) | Select-Object -First 1
        $st = if ($lv) { List-States $lv } else { 'list 1017 not found' }
        $b = Dialog-Bitmap $ac
        if ($b) {
            Save-Cap $b 'core-dlg-autoconfig' $Theme 'Archivers Autoconfiguration' 'whole dialog' 'normal' ("the found archivers' list view with check boxes (packac.cpp): {0}; the known locations only, no disk scan; cancelled - nothing changed" -f $st)
            if ($lv) { Save-Crop $b (Win-Rel $ac $lv) 4 'core-list-autoconfig' $Theme 'Archivers Autoconfiguration' 'control: the archivers list (check boxes)' 'checked/unchecked' $st }
            $b.Dispose()
        }
        [void](Close-Dlg $ac); Start-Sleep -Milliseconds 600
        Close-Strays $Id $known
    }
    Sync $Id
}

# ---- M-8: control-state crops ---------------------------------------------------------------------
function State-Crop([IntPtr]$D, [IntPtr]$Ctl, [string]$CapId, [string]$Theme, [string]$Window, [string]$What, [string]$State, [string]$Notes = '', [switch]$Plain) {
    if ($Plain) { $b = Dialog-Bitmap $D } else { $cc = Config-Capture $D; $b = $cc.B }
    if ($null -eq $b) { Not-Driven $CapId $Theme $Window $What $State 'the capture blocked'; return $null }
    $fw = [P512]::FocusOf($D); $foc = ($fw -eq $Ctl -or [P512]::GetParent($fw) -eq $Ctl)
    Save-Crop $b (Win-Rel $D $Ctl) 6 $CapId $Theme $Window $What $State ("{0}; the thread's focus is on this control: {1}" -f $Notes, $foc)
    return $b
}
function Run-States([int]$Id, [string]$Theme) {
    $main = Get-Main $Id
    $script:EditSelOn = $null
    [void](Do-ChangeDir $Id $Left); Sync $Id
    $lists = Get-Lists $Id
    # an indeterminate checkbox: Change Attributes for files and folders of mixed attributes
    if ($lists.Count) { Post-Click $lists[0] 60 6 }
    Post-Cmd $main 842; Sync $Id; Start-Sleep -Milliseconds 500
    $known = Get-Tops $Id
    Post-Cmd $main 748
    $d = Wait-New $Id $known 12
    if ($d -ne [IntPtr]::Zero) {
        Start-Sleep -Milliseconds 1000
        $ind = @(Kids $d | Where-Object { (Is-Checkbox $_) -and [Drv098f]::IsWindowVisible($_) -and ([P512]::Send($_, 0x00F0, [IntPtr]::Zero, [IntPtr]::Zero)).ToInt64() -eq 2 }) | Select-Object -First 1
        if ($ind) { $b = State-Crop $d $ind 'core-state-checkbox-indeterminate' $Theme 'Change Attributes (all items selected)' ("control: checkbox '{0}'" -f (Tail ([Drv098f]::Txt($ind)) 40)) 'indeterminate' 'BST_INDETERMINATE: the selection mixes items with and without the attribute' -Plain; if ($b) { $b.Dispose() } }
        else { Not-Driven 'core-state-checkbox-indeterminate' $Theme 'Change Attributes' 'control: checkbox' 'indeterminate' 'no checkbox of the dialog was BST_INDETERMINATE' }
        [void](Close-Dlg $d); Start-Sleep -Milliseconds 400
    }
    else { Not-Driven 'core-state-checkbox-indeterminate' $Theme 'Change Attributes' 'control: checkbox' 'indeterminate' 'command 748 opened no window' }
    Close-Strays $Id $known
    # push buttons: Select (mask) - OK is the default; then OK focused; then Cancel focused
    Guard-Mine
    $known = Get-Tops $Id
    Post-Cmd $main 841
    $d = Wait-New $Id $known 12
    if ($d -ne [IntPtr]::Zero) {
        Start-Sleep -Milliseconds 900
        $okb = @(Kids $d | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 1 -and [Drv098f]::Cls($_) -eq 'Button' }) | Select-Object -First 1
        $cab = @(Kids $d | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2 -and [Drv098f]::Cls($_) -eq 'Button' }) | Select-Object -First 1
        # the mask field has the focus with its whole text selected as the dialog opens
        $fw = [P512]::FocusOf($d)
        if ($fw -ne [IntPtr]::Zero -and [Cap416]::Cls($fw) -eq 'Edit') {
            $es = [N512]::Send($fw, 0x00B0, 0, 0); $s0 = $es -band 0xFFFF; $s1 = ($es -shr 16) -band 0xFFFF
            if ($s1 -gt $s0) {
                $box = $fw; if ([Cap416]::Cls([P512]::GetParent($fw)) -eq 'ComboBox') { $box = [P512]::GetParent($fw) }
                $b = State-Crop $d $box 'core-state-edit-focused-selected' $Theme 'Select (mask)' 'control: edit (of a drop-down combo) with selected text' 'focused+selected' ("the mask field as the dialog opens; EM_GETSEL {0}..{1} of '{2}'" -f $s0, $s1, (Tail ([Drv098f]::Txt($fw)) 30)) -Plain
                if ($b) { $b.Dispose(); $script:EditSelOn = 'Select (mask)' }
            }
        }
        if ($okb -and $cab) {
            $def = { param($h) if (([P512]::Style($h) -band 0xF) -eq 1) { 'BS_DEFPUSHBUTTON' } else { 'BS_PUSHBUTTON' } }
            $b = State-Crop $d $okb 'core-state-button-default' $Theme 'Select (mask)' 'control: push button OK' 'default' ("OK at rest, the focus in the mask field; style {0}" -f (& $def $okb)) -Plain; if ($b) { $b.Dispose() }
            [void][P512]::PostMessageW($d, 0x0028, $okb, [IntPtr]1); Start-Sleep -Milliseconds 600
            $b = State-Crop $d $okb 'core-state-button-default-focused' $Theme 'Select (mask)' 'control: push button OK' 'default+focused' ("WM_NEXTDLGCTL to OK; style {0}" -f (& $def $okb)) -Plain
            if ($b) { Save-Cap $b 'core-state-buttons-default-focused' $Theme 'Select (mask)' 'whole dialog, OK focused' 'focused'; $b.Dispose() }
            [void][P512]::PostMessageW($d, 0x0028, $cab, [IntPtr]1); Start-Sleep -Milliseconds 600
            $b = State-Crop $d $cab 'core-state-button-focused-nondefault' $Theme 'Select (mask)' 'control: push button Cancel' 'focused' ("WM_NEXTDLGCTL to Cancel (not the dialog's default id); Cancel style {0}, OK style {1} - Windows makes a focused push button the temporary default" -f (& $def $cab), (& $def $okb)) -Plain
            if ($b) {
                Save-Crop $b (Win-Rel $d $okb) 6 'core-state-button-default-while-other-focused' $Theme 'Select (mask)' 'control: push button OK while Cancel is focused' 'normal' ("OK style {0}" -f (& $def $okb))
                Save-Cap $b 'core-state-buttons-cancel-focused' $Theme 'Select (mask)' 'whole dialog, Cancel focused' 'focused'
                $b.Dispose()
            }
        }
        else { Not-Driven 'core-state-button-default' $Theme 'Select (mask)' 'control: push buttons' 'default' 'OK / Cancel not found' }
        [void](Close-Dlg $d); Start-Sleep -Milliseconds 400
    }
    else { Not-Driven 'core-state-button-default' $Theme 'Select (mask)' 'control: push buttons' 'default' 'command 841 opened no window' }
    Close-Strays $Id $known
    Post-Cmd $main 844; Sync $Id
    # Configuration: the other states, each on the first page that has the control
    Guard-Mine
    $known = Get-Tops $Id
    Post-Cmd $main 686
    $h = Find-Holder $Id $known
    if ($h -eq [IntPtr]::Zero) { Not-Driven 'core-state-config' $Theme 'Configuration' 'control states' 'normal' 'command 686 opened no window'; return }
    Start-Sleep -Milliseconds 1500
    $tree = @(Kids $h | Where-Object { [Drv098f]::Cls($_) -eq 'SysTreeView32' }) | Select-Object -First 1
    $items = Tree-Items $tree
    $want = [ordered]@{ chkfocus = $null; chkdisabled = $null; droplist = $null; combodisabled = $null; listbox = $null; editsel = $script:EditSelOn; spin = $null }
    $firstChecked = $null
    foreach ($it in $items) {
        Guard-Mine
        if (-not @($want.Keys | Where-Object { -not $want[$_] }).Count -and $firstChecked) { break }
        Select-Item $tree $it.H; Start-Sleep -Milliseconds 900
        $page = Current-Page $h
        if (-not $page) { continue }
        $ctls = @(Kids $page | Where-Object { [Drv098f]::IsWindowVisible($_) })
        $win = "Configuration > " + $it.Path
        $chk = @($ctls | Where-Object { Is-Checkbox $_ })
        $en = @($chk | Where-Object { [P512]::IsWindowEnabled($_) })
        if (-not $firstChecked) { $firstChecked = @($en | Where-Object { ([P512]::Send($_, 0x00F0, [IntPtr]::Zero, [IntPtr]::Zero)).ToInt64() -eq 1 }) | Select-Object -First 1; if ($firstChecked) { $fcItem = $it } }
        if (-not $want.chkfocus -and $en.Count) {
            $c = $en[0]
            [void][P512]::PostMessageW($h, 0x0028, $c, [IntPtr]1); Start-Sleep -Milliseconds 600
            $b = State-Crop $h $c 'core-state-checkbox-focused' $Theme $win ("control: checkbox '{0}'" -f (Tail ([Drv098f]::Txt($c)) 40)) 'focused' 'WM_NEXTDLGCTL; the focus rectangle is drawn only when the keyboard cues are on'
            if ($b) { $b.Dispose() }; $want.chkfocus = $it.Path
            [void][P512]::PostMessageW($h, 0x0028, $tree, [IntPtr]1); Start-Sleep -Milliseconds 300
        }
        if (-not $want.chkdisabled) {
            $c = @($chk | Where-Object { -not [P512]::IsWindowEnabled($_) -and ([P512]::Send($_, 0x00F0, [IntPtr]::Zero, [IntPtr]::Zero)).ToInt64() -eq 1 }) | Select-Object -First 1
            if ($c) { $b = State-Crop $h $c 'core-state-checkbox-disabled-checked' $Theme $win ("control: checkbox '{0}'" -f (Tail ([Drv098f]::Txt($c)) 40)) 'disabled+checked' 'as the page shows it'; if ($b) { $b.Dispose() }; $want.chkdisabled = $it.Path }
        }
        if (-not $want.droplist) {
            $c = @($ctls | Where-Object { [Cap416]::Cls($_) -eq 'ComboBox' -and [P512]::IsWindowEnabled($_) -and ([P512]::Style($_) -band 3) -eq 3 }) | Select-Object -First 1
            if ($c) {
                $b = State-Crop $h $c 'core-state-combo-droplist-rest' $Theme $win 'control: drop-down list combo box' 'normal' 'CBS_DROPDOWNLIST at rest'; if ($b) { $b.Dispose() }
                [void][P512]::PostMessageW($h, 0x0028, $c, [IntPtr]1); Start-Sleep -Milliseconds 600
                $b = State-Crop $h $c 'core-state-combo-droplist-focused' $Theme $win 'control: drop-down list combo box' 'focused' 'CBS_DROPDOWNLIST focused (WM_NEXTDLGCTL)'; if ($b) { $b.Dispose() }
                [void][P512]::PostMessageW($h, 0x0028, $tree, [IntPtr]1); Start-Sleep -Milliseconds 300
                $want.droplist = $it.Path
            }
        }
        if (-not $want.combodisabled) {
            $c = @($ctls | Where-Object { [Cap416]::Cls($_) -eq 'ComboBox' -and -not [P512]::IsWindowEnabled($_) }) | Select-Object -First 1
            if ($c) { $b = State-Crop $h $c 'core-state-combo-disabled' $Theme $win 'control: combo box' 'disabled' ("style 0x{0:X}" -f [P512]::Style($c)); if ($b) { $b.Dispose() }; $want.combodisabled = $it.Path }
        }
        if (-not $want.listbox) {
            $c = @($ctls | Where-Object { [Cap416]::Cls($_) -eq 'ListBox' -and [P512]::IsWindowEnabled($_) -and [N512]::Send($_, 0x018B, 0, 0) -gt 0 }) | Select-Object -First 1
            if ($c) {
                $sel = [N512]::Send($c, 0x0188, 0, 0); $setNote = ''
                if ($sel -lt 0) { [void][N512]::Send($c, 0x0186, 0, 0); $setNote = '; the first row selected by the probe (LB_SETCURSEL, no notification; the dialog is cancelled)' }
                $b = State-Crop $h $c 'core-state-listbox-selected-unfocused' $Theme $win 'control: list box with a selected row' 'selected-row' ("the focus elsewhere (the tree){0}" -f $setNote); if ($b) { $b.Dispose() }
                [void][P512]::PostMessageW($h, 0x0028, $c, [IntPtr]1); Start-Sleep -Milliseconds 600
                $b = State-Crop $h $c 'core-state-listbox-selected-focused' $Theme $win 'control: list box with a selected row' 'focused+selected-row' 'WM_NEXTDLGCTL'; if ($b) { $b.Dispose() }
                [void][P512]::PostMessageW($h, 0x0028, $tree, [IntPtr]1); Start-Sleep -Milliseconds 300
                $want.listbox = $it.Path
            }
        }
        if (-not $want.editsel) {
            $c = @($ctls | Where-Object { [Cap416]::Cls($_) -eq 'Edit' -and [P512]::IsWindowEnabled($_) -and [Cap416]::Cls([P512]::GetParent($_)) -ne 'ComboBox' -and ((Rect-Of $_).right - (Rect-Of $_).left) -ge 40 -and [Drv098f]::Txt($_) }) | Select-Object -First 1
            if ($c) {
                [void][P512]::PostMessageW($h, 0x0028, $c, [IntPtr]1); Start-Sleep -Milliseconds 600
                $es = [N512]::Send($c, 0x00B0, 0, 0)   # EM_GETSEL: LOWORD start, HIWORD end
                $b = State-Crop $h $c 'core-state-edit-focused-selected' $Theme $win 'control: edit with selected text' 'focused+selected' ("WM_NEXTDLGCTL selects the whole text; EM_GETSEL {0}..{1}" -f ($es -band 0xFFFF), (($es -shr 16) -band 0xFFFF)); if ($b) { $b.Dispose() }
                [void][P512]::PostMessageW($h, 0x0028, $tree, [IntPtr]1); Start-Sleep -Milliseconds 300
                $want.editsel = $it.Path
            }
        }
        if (-not $want.spin) {
            $c = @($ctls | Where-Object { [Cap416]::Cls($_) -eq 'msctls_updown32' -and [P512]::IsWindowEnabled($_) }) | Select-Object -First 1
            if ($c) {
                # the rest state: the page painted and two crops of the spin equal (the first capture after a page
                # change was blank once); the hot state counts only against a stable rest
                $r = Win-Rel $h $c; $x0 = [Math]::Max(0, $r[0]); $y0 = [Math]::Max(0, $r[1])
                $cropDiff = { param($a, $b) if (-not $a -or -not $b) { return -2 }; $cw = [Math]::Min([Math]::Min($a.Width, $b.Width), $r[2]) - $x0; $ch = [Math]::Min([Math]::Min($a.Height, $b.Height), $r[3]) - $y0; if ($cw -le 0 -or $ch -le 0) { return -2 }; $ca = $a.Clone((New-Object Drawing.Rectangle $x0, $y0, $cw, $ch), [Drawing.Imaging.PixelFormat]::Format32bppRgb); $cb = $b.Clone((New-Object Drawing.Rectangle $x0, $y0, $cw, $ch), [Drawing.Imaging.PixelFormat]::Format32bppRgb); $n = [P512]::Diff($ca, $cb); $ca.Dispose(); $cb.Dispose(); return $n }
                [void][P512]::RepaintTimed($h, 10000); Start-Sleep -Milliseconds 800
                $b0 = (Config-Capture $h).B; $stable = $false
                for ($k = 0; $k -lt 4 -and $b0; $k++) { Start-Sleep -Milliseconds 400; $bx = (Config-Capture $h).B; $same = ((& $cropDiff $b0 $bx) -eq 0); $b0.Dispose(); $b0 = $bx; if ($same) { $stable = $true; break } }
                if ($b0) { Save-Crop $b0 $r 6 'core-state-spin-rest' $Theme $win 'control: spin (up-down)' 'normal' ('at rest; two equal captures: {0}' -f $stable) }
                $sr = Rect-Of $c; $lp = [IntPtr]((([int](($sr.bottom - $sr.top) / 4)) -shl 16) -bor ([int](($sr.right - $sr.left) / 2)))
                [void][P512]::PostMessageW($c, 0x0200, [IntPtr]::Zero, $lp); Start-Sleep -Milliseconds 500
                $b1 = (Config-Capture $h).B
                $dd = if ($stable) { & $cropDiff $b0 $b1 } else { -3 }
                Rows 'SPIN-HOT' $Theme ("{0}: {1} pixels of the spin differ between a stable rest and the posted mouse move ({2})" -f $win, $dd, $(if ($dd -gt 0) { 'the hot state was drawn' } elseif ($dd -eq -3) { 'the rest state never settled - not measured' } else { 'no hot state drawn - not drivable this way' }))
                if ($dd -gt 0) { Save-Crop $b1 $r 6 'core-state-spin-hot' $Theme $win 'control: spin (up-down), its upper half hot' 'hot' 'a WM_MOUSEMOVE posted over the upper arrow (no real mouse on the hidden desktop)' }
                else { Not-Driven 'core-state-spin-hot' $Theme $win 'control: spin (up-down), hot' 'hot' 'a posted WM_MOUSEMOVE draws no hot state (the up-down control tracks the real cursor, which the hidden desktop does not move); the rest state is core-state-spin-rest' }
                [void][P512]::PostMessageW($c, 0x02A3, [IntPtr]::Zero, [IntPtr]::Zero)   # WM_MOUSELEAVE
                if ($b0) { $b0.Dispose() }; if ($b1) { $b1.Dispose() }
                $want.spin = $it.Path
            }
        }
    }
    # a disabled checked checkbox: none on any page - one checked box disabled for the capture only
    if (-not $want.chkdisabled -and $firstChecked) {
        Select-Item $tree $fcItem.H; Start-Sleep -Milliseconds 900
        [void][P512]::EnableWindow($firstChecked, $false); Start-Sleep -Milliseconds 500
        $b = State-Crop $h $firstChecked 'core-state-checkbox-disabled-checked' $Theme ("Configuration > " + $fcItem.Path) ("control: checkbox '{0}'" -f (Tail ([Drv098f]::Txt($firstChecked)) 40)) 'disabled+checked' 'no page shows a disabled checked box: this checked box was disabled by the probe (EnableWindow) for the capture and enabled again; the dialog is cancelled'
        if ($b) { $b.Dispose() }
        [void][P512]::EnableWindow($firstChecked, $true); Start-Sleep -Milliseconds 300
        $want.chkdisabled = $fcItem.Path
    }
    $names = @{ chkfocus = 'core-state-checkbox-focused'; chkdisabled = 'core-state-checkbox-disabled-checked'; droplist = 'core-state-combo-droplist-focused'; combodisabled = 'core-state-combo-disabled'; listbox = 'core-state-listbox-selected-focused'; editsel = 'core-state-edit-focused-selected'; spin = 'core-state-spin-hot' }
    foreach ($k in @($want.Keys)) { if (-not $want[$k]) { Not-Driven $names[$k] $Theme 'Configuration' 'control state' 'normal' 'no page of Configuration has such a control' } else { Out ("  state {0} {1}: on {2}" -f $k, $Theme, $want[$k]) } }
    [void](Close-Dlg $h); Start-Sleep -Milliseconds 600
    Close-Strays $Id $known
    Sync $Id
}

# ---- M-10: another DPI ----------------------------------------------------------------------------
function Run-Dpi([int]$Id, [string]$Theme) {
    $why = 'the program has no per-process DPI seam (no command-line option or TC_PROBE_* variable for the DPI; searched src/ for one) and the hidden desktop runs at the system DPI (96); changing the display scaling is not allowed - person step: check the checkboxes, a sheet tab strip, the spins and the viewer menus at 150 % on a real desktop'
    foreach ($e in @(@('core-dpi150-checkbox', 'Configuration > General at 150 %', 'control: checkbox'), @('core-dpi150-tabstrip', 'a property sheet at 150 % (e.g. a plug-in configuration)', 'tab strip'), @('core-dpi150-spin', 'Configuration at 150 %', 'control: spin'), @('core-dpi150-viewer-menu', 'Internal viewer menus at 150 %', 'popup'))) {
        Not-Driven $e[0] $Theme $e[1] $e[2] 'normal' $why
    }
}

function Want([string]$Section) { return (-not $Only -or (@($Only.Split(',') | ForEach-Object { $_.Trim() }) -contains $Section)) }
function Run-Theme([string]$ThemeName) {
    $t = $ThemeName.ToLowerInvariant()
    $mode = if ($t -eq 'dark') { 1 } else { 0 }
    & reg.exe add $CfgKey /v 'Theme Mode' /t REG_DWORD /d $mode /f | Out-Null
    Guard-Mine
    Out ("---- theme {0}" -f $t)
    $id = Start-Tc512
    try {
        # filesnew and usermenudlg repeat parts of menus / dialogs: they run only when named in -Only
        $sections = @(@('main', { Run-Main $id $t }), @('menus', { Run-Menus $id $t }), @('config', { Run-Config $id $t }), @('dialogs', { Run-Dialogs $id $t }),
            @('viewer', { Run-Viewer $id $t }), @('lists', { Run-Lists $id $t }), @('states', { Run-States $id $t }), @('dpi', { Run-Dpi $id $t }),
            @('filesnew', { Run-FilesNew $id $t }), @('usermenudlg', { Run-Dialog $id 926 'core-dlg-usermenu' $t 'User menu editor (Configuration opened on its page)' 1.5 -Notes 'M-5: captured once the page painted (two equal captures, blank / glyphless page retried)' }))
        foreach ($s in $sections) {
            if (-not (Want $s[0])) { continue }
            if (-not $Only -and @('filesnew', 'usermenudlg') -contains $s[0]) { continue }
            $sw = [Diagnostics.Stopwatch]::StartNew()
            try { & $s[1] } catch { Rethrow-Foreign; Out ("  SECTION {0} {1} FAILED: {2} @ {3}" -f $s[0], $t, $_.Exception.Message, $_.ScriptStackTrace); Close-Strays $id @() }
            Out ("  section {0} {1}: {2:0} s" -f $s[0], $t, $sw.Elapsed.TotalSeconds)
            if (-not (Test-Alive $id)) { Out ("  the program ended during section {0} - restarted" -f $s[0]); $id = Start-Tc512 }
        }
        if ($t -eq 'default' -and (Want 'live')) {
            try { Run-Live $id } catch { Rethrow-Foreign; Out ("  SECTION live FAILED: {0} @ {1}" -f $_.Exception.Message, $_.ScriptStackTrace) }
        }
    }
    finally { if (-not $script:Foreign) { Stop-Tc $id } }
}

# ---- the run -------------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc512_core_backup.reg'
$exit = 0
$existed = $false
try {
    if (Test-Path -LiteralPath $backup) {
        # an earlier run of this probe was interrupted: its backup is the user's key - restore it first
        Out ("a backup of an interrupted run was found ({0}) - restoring it first" -f $backup)
        $ok0 = Restore-Reg $backup $true
        if (-not $ok0) { throw 'the leftover backup could not be restored - stop' }
        Remove-Item -LiteralPath $backup -Force
    }
    $existed = Backup-Reg $backup
    Out ("dark512_core {0} on {1}; OS {2}; themes {3}; only '{4}'" -f $Label, $Exe, [Environment]::OSVersion.Version, ($ThemeList -join ','), $Only)
    # the fixture: a small tree under %TEMP%\tc512probe
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    foreach ($d in @($Left, $Right, "$Left\docs", "$Left\images", "$Left\src", "$Right\backup", "$Right\notes")) { NewDir $d }
    WriteFile "$Left\readme.txt" "Tandem Commander probe fixture`r`nline 2`r`n"
    WriteFile "$Left\notes.md" "# Notes`r`n`r`n- one`r`n- two`r`n"
    WriteFile "$Left\data.csv" "a,b,c`r`n1,2,3`r`n"
    WriteFile "$Left\src\main.cpp" "int main() { return 0; }`r`n"
    WriteFile "$Left\docs\guide.txt" "guide`r`n"
    WriteFile "$Right\todo.txt" "todo`r`n"
    WriteFile "$Right\notes\a.txt" "a`r`n"
    WriteFile "$Right\report.md" "# Report`r`n"
    # the viewer's file in a folder of its own (the panels of the other sections stay as they were)
    NewDir $ViewDir
    WriteFile $ViewFile ((1..40 | ForEach-Object { "Line {0:00}: Tandem Commander internal viewer probe text - the quick brown fox jumps over the lazy dog." -f $_ }) -join "`r`n")
    $img = New-Object Drawing.Bitmap 120, 80
    $gr = [Drawing.Graphics]::FromImage($img); $gr.Clear([Drawing.Color]::FromArgb(60, 120, 180)); $gr.FillEllipse([Drawing.Brushes]::Orange, 20, 10, 60, 50); $gr.Dispose()
    $img.Save("$Left\image.png", [Drawing.Imaging.ImageFormat]::Png); $img.Dispose()
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::CreateFromDirectory("$Left\docs", "$Left\archive.zip")
    Set-Config
    # the delete confirmation is on (a Delete row must only ever show the question)
    & reg.exe add "$CfgKey\Confirmation" /v 'Files or Dirs Del' /t REG_DWORD /d 1 /f | Out-Null
    # the Recycle Bin off: the program then asks itself (with it on the shell deletes without a question)
    & reg.exe add $CfgKey /v 'Use Recycle Bin' /t REG_DWORD /d 0 /f | Out-Null
    foreach ($th in $ThemeList) {
        try { Run-Theme $th } catch { Rethrow-Foreign; Out ("THEME {0} FAILED: {1} @ {2}" -f $th, $_.Exception.Message, $_.ScriptStackTrace) }
        Guard-Mine
    }
    # DEFAULT-SAME: the Default captures of this label against the before run's
    if ($Label -ne $BeforeLabel -and (Test-Path $BeforeDir)) {
        foreach ($f in @(Get-ChildItem -LiteralPath $BeforeDir -Filter 'core-*__default.png')) {
            $b = Join-Path $CapDir $f.Name
            if (-not (Test-Path $b)) { if (-not $Only) { Rows 'DEFAULT-SAME' 'default' ("{0}: missing in this run" -f $f.Name) }; continue }
            $x = New-Object Drawing.Bitmap $f.FullName; $y = New-Object Drawing.Bitmap $b
            $d = [P512]::Diff($x, $y); $x.Dispose(); $y.Dispose()
            Rows 'DEFAULT-SAME' 'default' ("{0}: {1} pixels differ from {2}{3}" -f $f.Name, $d, $BeforeLabel, $(if ($d -lt 0) { ' (a different size)' } else { '' }))
        }
    }
}
catch {
    if ($script:Foreign -or $_.Exception.Message -like 'FOREIGN*') { $script:Foreign = $true }
    else { Out ("PROBE ERROR: {0} @ {1}" -f $_.Exception.Message, $_.ScriptStackTrace); $exit = 1 }
}
finally {
    if ($script:Foreign) {
        # the maintainer's copy shares the key: the probe's own instance is ended without saving, the key is not touched
        foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
        Out ("ABORTED: foreign instance ({0}); the registry key was NOT restored - the backup stays in {1}; restore it when no foreign copy runs" -f $script:ForeignWhat, $backup)
        $exit = 2
    }
    else {
        foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
        Start-Sleep -Milliseconds 600
        $restored = Restore-Reg $backup $existed
        if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
        Out ("registry restored+identical: {0}" -f $restored)
        if (-not $restored) { $exit = 3 }
    }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { }
    # the index: this probe's lines in index_core.tsv - a full run writes it anew, a run with -Only
    # keeps the lines of the entries it did not capture again (same id and theme); then index.tsv is
    # rebuilt as the header + index_core.tsv + the other probes' index_*.tsv (index_plugins.tsv)
    $hdr = "id`ttheme`tfile`twindow`twhat`tstate`tnotes"
    $mine = @($script:Index)
    $coreFile = Join-Path $CapDir 'index_core.tsv'
    $coreLines = $mine
    if ($Only -and (Test-Path -LiteralPath $coreFile)) {
        $now = @{}; foreach ($l in $mine) { $c = $l -split "`t"; $now[$c[0] + '|' + $c[1]] = 1 }
        $old = @([IO.File]::ReadAllLines($coreFile) | Select-Object -Skip 1 | Where-Object { $_ -and -not $now.ContainsKey((($_ -split "`t")[0]) + '|' + (($_ -split "`t")[1])) })
        $coreLines = @($old) + $mine
    }
    [IO.File]::WriteAllLines($coreFile, [string[]](@($hdr) + $coreLines), $Utf8)
    $others = @()
    foreach ($o in @(Get-ChildItem -LiteralPath $CapDir -Filter 'index_*.tsv' | Where-Object { $_.Name -ne 'index_core.tsv' } | Sort-Object Name)) {
        $others += @([IO.File]::ReadAllLines($o.FullName) | Select-Object -Skip 1 | Where-Object { $_ })
    }
    [IO.File]::WriteAllLines((Join-Path $CapDir 'index.tsv'), [string[]](@($hdr) + $coreLines + $others), $Utf8)
    Out ("index.tsv rebuilt: {0} core lines + {1} lines of the other probes' index files" -f $coreLines.Count, $others.Count)
    $nd = @($mine | Where-Object { $_ -match "`tNOT DRIVEN" }).Count
    $dk = @($mine | Where-Object { ($_ -split "`t")[1] -eq 'dark' -and ($_ -split "`t")[2] -ne '-' }).Count
    $df = @($mine | Where-Object { ($_ -split "`t")[1] -eq 'default' -and ($_ -split "`t")[2] -ne '-' }).Count
    Out ("captures: dark {0}, default {1}; NOT DRIVEN entries {2}; ROWS lines {3}" -f $dk, $df, $nd, $script:RowCount)
    try { $Mtx.ReleaseMutex() } catch { }
}
exit $exit
