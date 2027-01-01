// The shared capture helper of the GUI probes (feature 543,
// specs/543-probe-capture-privacy/contracts/probe-capture.md). Loaded by
// tools/probe_capture.ps1; C# 5 only (Windows PowerShell 5.1).
//
// Why it exists: the surface of a window starts as a copy of what is on the
// screen at that place. On the hidden desktop of the probes that is the
// maintainer's real screen, and every pixel nobody paints keeps it: the frame
// DWM draws elsewhere (features 511, 512), but also an unpainted client area -
// and PrintWindow returns it as well as the window DC does (measured, 543).
// So the whole surface is first filled grey and the window repainted; what
// stays unpainted is grey in the picture. A surface is made again when the
// window grows, with the screen in it again: the grey of the DWM frame, which
// no program paints, is the mark that the surface is still the prepared one.
// A picture that cannot be guaranteed is not taken (null).
//
// The screen itself (CopyFromScreen, a copy from GetDC(0)) is never read.

using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Threading;

public static class TcProbeCapture
{
    [StructLayout(LayoutKind.Sequential)]
    struct RECT { public int left, top, right, bottom; }
    [StructLayout(LayoutKind.Sequential)]
    struct POINT { public int x, y; }
    [StructLayout(LayoutKind.Sequential)]
    struct MENUBARINFO { public int cbSize; public RECT rcBar; public IntPtr hMenu, hwndMenu; public int flags; }

    [DllImport("user32.dll")] static extern bool IsWindow(IntPtr h);
    [DllImport("user32.dll")] static extern bool IsIconic(IntPtr h);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern IntPtr GetAncestor(IntPtr h, uint flags);
    [DllImport("user32.dll", EntryPoint = "GetWindowLongW")] static extern int GetWindowLong(IntPtr h, int i);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr h, ref POINT p);
    [DllImport("user32.dll")] static extern bool GetMenuBarInfo(IntPtr h, int obj, int item, ref MENUBARINFO m);
    [DllImport("user32.dll")] static extern IntPtr GetWindowDC(IntPtr h);
    [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h, IntPtr dc);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
    [DllImport("user32.dll")] static extern int FillRect(IntPtr dc, ref RECT r, IntPtr brush);
    [DllImport("user32.dll")] static extern bool RedrawWindow(IntPtr h, IntPtr r, IntPtr rgn, uint flags);
    [DllImport("user32.dll", SetLastError = true)]
    static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint ms, out IntPtr res);
    delegate void WinEventProc(IntPtr hook, uint ev, IntPtr h, int obj, int child, uint thread, uint time);
    [DllImport("user32.dll")] static extern IntPtr SetWinEventHook(uint first, uint last, IntPtr mod, WinEventProc f, uint pid, uint tid, uint flags);
    [DllImport("user32.dll")] static extern bool UnhookWinEvent(IntPtr hook);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [StructLayout(LayoutKind.Sequential)]
    struct MSG { public IntPtr hwnd; public uint message; public IntPtr w, l; public uint time; public POINT p; }
    [DllImport("user32.dll")] static extern bool PeekMessageW(out MSG m, IntPtr h, uint first, uint last, uint remove);
    delegate bool MonitorProc(IntPtr monitor, IntPtr dc, ref RECT r, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumDisplayMonitors(IntPtr dc, IntPtr clip, MonitorProc f, IntPtr l);
    [DllImport("dwmapi.dll")] static extern int DwmFlush();
    [DllImport("gdi32.dll")] static extern IntPtr CreateSolidBrush(int color);
    [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr o);
    [DllImport("gdi32.dll")] static extern bool BitBlt(IntPtr d, int x, int y, int w, int h, IntPtr s, int sx, int sy, uint rop);
    [DllImport("gdi32.dll")] static extern bool GdiFlush();

    public const int Grey = 0x808080;      // the colour of everything nobody painted
    public static int TimeoutMs = 10000;   // how long a window may take to repaint or to render itself

    static volatile string why; // not per thread: probes take a picture on a worker thread and ask on their own
    // why the last picture was refused
    public static string Refusal { get { return why; } }
    static bool No(string reason) { why = reason; return false; }

    static IntPtr Root(IntPtr h) { return GetAncestor(h, 2 /*GA_ROOT*/); }

    // the DWM frame of a top-level window as widths from its edges; false = the window has none
    static bool Frame(IntPtr h, out int left, out int top, out int right, out int bottom)
    {
        left = top = right = bottom = 0;
        int style = GetWindowLong(h, -16);
        if ((style & 0x40000000) != 0 || (style & 0x00C00000) != 0x00C00000) return false; // WS_CHILD, no WS_CAPTION
        RECT w, c;
        if (!GetWindowRect(h, out w)) return false;
        if (!Area(h, true, out c)) return false;
        left = Math.Max(0, c.left - w.left);
        top = Math.Max(0, c.top - w.top);
        right = left;   // a scroll bar of the window itself lies between the client area and the border
        bottom = left;
        MENUBARINFO m = new MENUBARINFO();
        m.cbSize = Marshal.SizeOf(typeof(MENUBARINFO));
        if (GetMenuBarInfo(h, unchecked((int)0xFFFFFFFD) /*OBJID_MENU*/, 0, ref m) && m.rcBar.bottom > m.rcBar.top)
            top = Math.Max(0, Math.Min(top, m.rcBar.top - w.top)); // the program paints its menu bar
        return top > 0;
    }

    // Sees every change of size or place, hide and show of the top-level window from its making to Changed(). A window
    // that grows and shrinks back between two looks has the old size and a new surface, with the screen in it, and
    // only the grey mark would tell - which a window without a DWM frame does not have and PrintWindow with flag 0
    // removes (measured, 543: 1 of 91 pictures of a frameless window showed the screen). Windows queues the event of a change before the next change
    // begins, so when the size is the old one again, the event is there.
    sealed class Watch : IDisposable
    {
        readonly IntPtr root, hook;
        readonly WinEventProc proc; // kept: Windows calls it as long as the hook lives
        bool changed;
        public Watch(IntPtr root)
        {
            this.root = root;
            proc = delegate(IntPtr k, uint ev, IntPtr h, int obj, int child, uint thread, uint time)
            {
                if (h == this.root && obj == 0 /*OBJID_WINDOW*/ && (ev == 0x800B /*LOCATIONCHANGE*/ || ev == 0x8002 /*SHOW*/ || ev == 0x8003 /*HIDE*/)) changed = true;
            };
            uint pid, tid = GetWindowThreadProcessId(root, out pid);
            hook = tid == 0 ? IntPtr.Zero : SetWinEventHook(0x8002, 0x800B, IntPtr.Zero, proc, pid, tid, 0 /*WINEVENT_OUTOFCONTEXT*/);
        }
        // the events come while this thread asks for a message; its own messages stay in the queue
        public bool Changed()
        {
            MSG m;
            if (hook == IntPtr.Zero) return true; // not seen = not proven
            PeekMessageW(out m, IntPtr.Zero, 0, 0, 0 /*PM_NOREMOVE*/);
            return changed;
        }
        public void Dispose() { if (hook != IntPtr.Zero) UnhookWinEvent(hook); }
    }

    // takes a picture while the window is watched; a window that changed meanwhile gets two more tries
    static Bitmap Watched(IntPtr h, Func<Bitmap> take)
    {
        IntPtr root = Root(h);
        for (int n = 0; ; n++)
        {
            bool changed;
            Bitmap b;
            using (Watch w = new Watch(root)) { b = take(); changed = w.Changed(); }
            if (b != null && !changed) return b;
            if (b != null) { b.Dispose(); No("the window changed its size or its place"); }
            if (!changed || n == 2 || !IsWindow(root)) return null;
        }
    }

    static bool Answers(IntPtr h)
    {
        IntPtr res;
        return SendMessageTimeoutW(h, 0 /*WM_NULL*/, IntPtr.Zero, IntPtr.Zero, 2 /*SMTO_ABORTIFHUNG*/, (uint)TimeoutMs, out res) != IntPtr.Zero;
    }

    // runs f on a worker thread; false when it did not end in time or failed (the thread is left behind:
    // it waits in a call to a window that does not answer)
    static bool Timed(Func<bool> f)
    {
        bool ok = false;
        Thread t = new Thread(delegate() { try { ok = f(); } catch (Exception) { ok = false; } });
        t.IsBackground = true;
        t.Start();
        return t.Join(TimeoutMs) && ok;
    }

    // Fills the whole surface of the top-level window of h grey and lets the window repaint all of itself.
    public static bool Neutralize(IntPtr h)
    {
        IntPtr root = Root(h);
        RECT r;
        if (!Shown(root)) return false;
        if (!Answers(root)) return No("the window does not answer");
        if (!GetWindowRect(root, out r)) return No("the window is gone");
        if (!FillGrey(root, r)) return false;
        // RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW | RDW_FRAME
        return Timed(delegate() { return RedrawWindow(root, IntPtr.Zero, IntPtr.Zero, 0x1 | 0x4 | 0x80 | 0x100 | 0x400); }) || No("the window did not repaint in time");
    }

    // Fills the surface grey until every pixel of it was seen grey. One FillRect is not enough: the window DC of a
    // WS_CLIPCHILDREN window sometimes leaves out the area of a child, and FillRect still succeeds (measured, 543
    // review 2: the child then showed the screen under a grey frame). What was grey once and is not grey later has
    // been painted by the window. Not reached: the mark is taken away again and the window is refused.
    // Outside of the monitors (a maximized window reaches over the edges) a DC paints nothing and what is there stays:
    // it is not asked to be grey, HideOffScreen makes it grey in every picture (measured, 543 review 3).
    static bool FillGrey(IntPtr root, RECT r)
    {
        int w = r.right - r.left, hh = r.bottom - r.top;
        if (w <= 0 || hh <= 0) return No("the window is empty");
        DwmFlush(); // a change of size still under way makes the surface again
        bool[] seen = new bool[w * hh];
        int left = seen.Length;
        RECT[] monitors = Monitors();
        if (!Inside(monitors, r))
        {
            for (int y = 0, k = 0; y < hh; y++)
                for (int x = 0; x < w; x++, k++)
                    if (!OnMonitor(monitors, r.left + x, r.top + y)) { seen[k] = true; left--; }
            if (left == 0) return No("the window is outside of the screen");
        }
        for (int n = 0; n < 12 && left > 0; n++)
        {
            if (n > 5) Thread.Sleep(10);
            if (!Fill(root, 0, 0, w, hh, Grey)) return No("the surface could not be filled");
            using (Bitmap b = Copy(root, r))
            {
                if (b == null) return No("the surface could not be read");
                BitmapData d = b.LockBits(new Rectangle(0, 0, w, hh), ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb);
                try
                {
                    int[] row = new int[w];
                    for (int y = 0, k = 0; y < hh; y++)
                    {
                        Marshal.Copy(new IntPtr(d.Scan0.ToInt64() + (long)y * d.Stride), row, 0, w);
                        for (int x = 0; x < w; x++, k++)
                            if (!seen[k] && (row[x] & 0xFFFFFF) == Grey) { seen[k] = true; left--; }
                    }
                }
                finally { b.UnlockBits(d); }
            }
            if (!SamePlace(root, r)) { Fill(root, 0, 0, w, hh, 0); return No("the window changed its size or its place"); }
        }
        if (left == 0) return true;
        Fill(root, 0, 0, w, hh, 0);
        return No("the surface could not be filled whole");
    }

    static RECT[] Monitors()
    {
        List<RECT> all = new List<RECT>();
        EnumDisplayMonitors(IntPtr.Zero, IntPtr.Zero, delegate(IntPtr m, IntPtr dc, ref RECT r, IntPtr l) { all.Add(r); return true; }, IntPtr.Zero);
        return all.ToArray();
    }

    // paints grey what of a picture of the area r lies outside of the monitors
    static void HideOffScreen(Bitmap b, RECT r)
    {
        RECT[] monitors = Monitors();
        if (Inside(monitors, r)) return;
        using (Graphics g = Graphics.FromImage(b))
        using (SolidBrush br = new SolidBrush(Color.FromArgb(128, 128, 128)))
        {
            foreach (RECT m in monitors)
                g.ExcludeClip(new Rectangle(m.left - r.left, m.top - r.top, m.right - m.left, m.bottom - m.top));
            g.FillRectangle(br, 0, 0, b.Width, b.Height);
        }
    }

    static bool Inside(RECT[] monitors, RECT r)
    {
        foreach (RECT m in monitors)
            if (r.left >= m.left && r.top >= m.top && r.right <= m.right && r.bottom <= m.bottom) return true;
        return false;
    }

    static bool OnMonitor(RECT[] monitors, int x, int y)
    {
        foreach (RECT m in monitors)
            if (x >= m.left && x < m.right && y >= m.top && y < m.bottom) return true;
        return false;
    }

    static bool Fill(IntPtr root, int x, int y, int w, int h, int color)
    {
        IntPtr dc = GetWindowDC(root);
        if (dc == IntPtr.Zero) return false;
        IntPtr brush = CreateSolidBrush(color);
        RECT all = new RECT();
        all.left = x; all.top = y; all.right = x + w; all.bottom = y + h;
        bool ok = FillRect(dc, ref all, brush) != 0;
        GdiFlush();
        DeleteObject(brush);
        ReleaseDC(root, dc);
        return ok;
    }

    static bool Shown(IntPtr root)
    {
        if (root == IntPtr.Zero || !IsWindow(root)) return No("the window is gone");
        if (!IsWindowVisible(root)) return No("the window is hidden");
        return !IsIconic(root) || No("the window is minimized");
    }

    // a copy of a rectangle (screen coordinates) of the surface of the top-level window as it is; grey outside of it
    static Bitmap Copy(IntPtr root, RECT part)
    {
        RECT r;
        int w = part.right - part.left, hh = part.bottom - part.top;
        if (w <= 0 || hh <= 0 || !GetWindowRect(root, out r)) return null;
        int x0 = Math.Max(part.left, r.left), y0 = Math.Max(part.top, r.top);
        int x1 = Math.Min(part.right, r.right), y1 = Math.Min(part.bottom, r.bottom);
        Bitmap b = new Bitmap(w, hh, PixelFormat.Format32bppRgb);
        bool ok = true;
        using (Graphics g = Graphics.FromImage(b))
        {
            if (x0 > part.left || y0 > part.top || x1 < part.right || y1 < part.bottom) g.Clear(Color.FromArgb(128, 128, 128));
            if (x1 > x0 && y1 > y0)
            {
                IntPtr dc = g.GetHdc(), src = GetWindowDC(root);
                ok = src != IntPtr.Zero && BitBlt(dc, x0 - part.left, y0 - part.top, x1 - x0, y1 - y0, src, x0 - r.left, y0 - r.top, 0x00CC0020 /*SRCCOPY*/);
                if (src != IntPtr.Zero) ReleaseDC(root, src);
                g.ReleaseHdc(dc);
            }
        }
        if (!ok) { b.Dispose(); return null; }
        return b;
    }

    // true when every pixel of the DWM frame is still the grey of Neutralize: then the surface has been the prepared
    // one until now, and so is every copy taken from it before this check. Reads the frame only (a probe that samples
    // a small area many times a second must not copy the whole window each time).
    // The frame proves it only when it was read in every row and every column of the window that is on a monitor: with
    // the side and bottom borders off the screen, or taken away by the program, the title bar stays grey although the
    // window grew downwards (543 review 4). Then the window is prepared before every picture.
    static bool Marked(IntPtr root)
    {
        int l, t, r, m;
        RECT w;
        if (!Frame(root, out l, out t, out r, out m) || !GetWindowRect(root, out w)) return false; // no mark: the caller prepares the window
        if (w.right <= w.left || w.bottom <= w.top) return false;
        RECT[] monitors = Monitors();
        bool[] rows = new bool[w.bottom - w.top], cols = new bool[w.right - w.left];
        if (!GreyPart(root, w, monitors, rows, cols, w.left, w.top, w.right, w.top + t)
            || !GreyPart(root, w, monitors, rows, cols, w.left, w.bottom - m, w.right, w.bottom)
            || !GreyPart(root, w, monitors, rows, cols, w.left, w.top + t, w.left + l, w.bottom - m)
            || !GreyPart(root, w, monitors, rows, cols, w.right - r, w.top + t, w.right, w.bottom - m)) return false;
        bool any = false;
        foreach (RECT o in monitors)
        {
            if (o.left >= w.right || o.right <= w.left || o.top >= w.bottom || o.bottom <= w.top) continue;
            any = true;
            for (int y = Math.Max(o.top, w.top); y < Math.Min(o.bottom, w.bottom); y++)
                if (!rows[y - w.top]) return false;
            for (int x = Math.Max(o.left, w.left); x < Math.Min(o.right, w.right); x++)
                if (!cols[x - w.left]) return false;
        }
        return any;
    }

    // rows, cols: where a pixel on a monitor was read; those outside cannot be painted and say nothing
    static bool GreyPart(IntPtr root, RECT w, RECT[] monitors, bool[] rows, bool[] cols, int left, int top, int right, int bottom)
    {
        if (right <= left || bottom <= top) return true;
        RECT part = new RECT();
        part.left = left; part.top = top; part.right = right; part.bottom = bottom;
        bool whole = Inside(monitors, part);
        using (Bitmap b = Copy(root, part))
        {
            if (b == null) return false;
            BitmapData d = b.LockBits(new Rectangle(0, 0, b.Width, b.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb);
            try
            {
                int[] row = new int[b.Width];
                for (int y = 0; y < b.Height; y++)
                {
                    Marshal.Copy(new IntPtr(d.Scan0.ToInt64() + (long)y * d.Stride), row, 0, row.Length);
                    for (int x = 0; x < row.Length; x++)
                    {
                        if (!whole && !OnMonitor(monitors, left + x, top + y)) continue;
                        if ((row[x] & 0xFFFFFF) != Grey) return false;
                        int ry = top + y - w.top, cx = left + x - w.left;
                        if (ry >= 0 && ry < rows.Length) rows[ry] = true;
                        if (cx >= 0 && cx < cols.Length) cols[cx] = true;
                    }
                }
            }
            finally { b.UnlockBits(d); }
            return true;
        }
    }

    // Makes the surface of the top-level window the prepared one and copies the area of h from it (area: 0 = nothing,
    // 1 = h, 2 = the client area of h) with nothing foreign in it. Asks for a repaint only when the surface is not the
    // prepared one. marked = the grey mark is there; false for a window without a DWM frame and for a program that
    // paints its own frame: these are prepared before every picture.
    static bool Ready(IntPtr root, IntPtr h, int area, out bool marked, out Bitmap b)
    {
        int l, t, r, m;
        marked = false;
        b = null;
        if (!Shown(root)) return false;
        RECT before;
        if (!GetWindowRect(root, out before)) return No("the window is gone");
        bool frame = Frame(root, out l, out t, out r, out m);
        if (frame)
        {
            if (area != 0 && (b = Part(root, h, area)) == null) return No("the surface could not be read");
            marked = Marked(root);
            if (marked && SamePlace(root, before)) return true;
            if (b != null) { b.Dispose(); b = null; }
        }
        if (!GetWindowRect(root, out before)) return No("the window is gone");
        if (!Neutralize(root)) return false;
        if (area != 0 && (b = Part(root, h, area)) == null) return No("the surface could not be read");
        marked = frame && Marked(root);
        if (SamePlace(root, before)) return true; // else a new surface meanwhile
        if (b != null) { b.Dispose(); b = null; }
        return No("the window changed its size or its place");
    }

    static Bitmap Part(IntPtr root, IntPtr h, int area)
    {
        RECT r;
        if (!Area(h, area == 2, out r)) return null;
        Bitmap b = Copy(root, r);
        if (b != null) HideOffScreen(b, r);
        return b;
    }

    // the window or its client area on the screen
    static bool Area(IntPtr h, bool client, out RECT r)
    {
        if (!GetWindowRect(h, out r)) return false;
        if (!client) return true;
        RECT c;
        POINT o = new POINT(), e = new POINT();
        if (!GetClientRect(h, out c)) return false;
        e.x = c.right; e.y = c.bottom;
        if (!ClientToScreen(h, ref o) || !ClientToScreen(h, ref e)) return false;
        r.left = Math.Min(o.x, e.x); r.right = Math.Max(o.x, e.x); // a right-to-left window counts from its right edge
        r.top = o.y; r.bottom = e.y;
        return true;
    }

    // the same size (else a new surface) and place (else a part that was off the screen may be on it now)
    static bool SamePlace(IntPtr h, RECT r)
    {
        RECT n;
        return GetWindowRect(h, out n) && n.left == r.left && n.top == r.top && n.right == r.right && n.bottom == r.bottom;
    }

    // Fills the DWM frame of a whole-window picture grey (title bar and borders); the menu bar stays.
    public static void MaskFrame(IntPtr h, Bitmap b)
    {
        int l, t, r, m;
        if (!Frame(h, out l, out t, out r, out m)) return;
        using (Graphics g = Graphics.FromImage(b))
        using (SolidBrush br = new SolidBrush(Color.FromArgb(128, 128, 128)))
        {
            g.FillRectangle(br, 0, 0, b.Width, t);
            g.FillRectangle(br, 0, 0, l, b.Height);
            g.FillRectangle(br, b.Width - r, 0, r, b.Height);
            g.FillRectangle(br, 0, b.Height - m, b.Width, m);
        }
    }

    // what the window painted, without asking it to repaint when it is prepared; the frame is grey
    public static Bitmap Surface(IntPtr h) { return Watched(h, delegate() { return TakeSurface(h); }); }
    static Bitmap TakeSurface(IntPtr h)
    {
        IntPtr root = Root(h);
        bool marked;
        Bitmap b;
        if (!Ready(root, h, 1, out marked, out b)) return null;
        if (root == h) MaskFrame(root, b);
        return b;
    }

    // the client area of a window or control, from the surface
    public static Bitmap Client(IntPtr h) { return Watched(h, delegate() { return TakeClient(h); }); }
    static Bitmap TakeClient(IntPtr h)
    {
        bool marked;
        Bitmap b;
        return Ready(Root(h), h, 2, out marked, out b) ? b : null;
    }

    // the window (or control) as Windows renders it, title bar included
    public static Bitmap Window(IntPtr h) { return Window(h, 2 /*PW_RENDERFULLCONTENT*/); }

    // flags of PrintWindow: 2 = as composed, 0 = the window paints itself (WM_PRINT)
    // With 0 Windows draws a classic frame into the surface and so removes the mark (measured, 543): the mark is
    // checked before, only the size and the events of Watch after, and the next picture prepares the window again.
    public static Bitmap Window(IntPtr h, uint flags) { return Watched(h, delegate() { return TakeWindow(h, flags); }); }
    static Bitmap TakeWindow(IntPtr h, uint flags)
    {
        IntPtr root = Root(h);
        RECT whole, r;
        bool marked;
        if (!GetWindowRect(root, out whole)) { No("the window is gone"); return null; }
        Bitmap none;
        if (!Ready(root, root, 0, out marked, out none)) return null;
        if (!GetWindowRect(h, out r)) { No("the window is gone"); return null; }
        int w = r.right - r.left, hh = r.bottom - r.top;
        if (w <= 0 || hh <= 0) { No("the window is empty"); return null; }
        Bitmap b = new Bitmap(w, hh, PixelFormat.Format32bppRgb);
        bool ok = false;
        for (int n = 0; n < 6; n++)
        {
            ok = Timed(delegate()
            {
                using (Graphics g = Graphics.FromImage(b))
                {
                    IntPtr dc = g.GetHdc();
                    bool done = PrintWindow(h, dc, flags);
                    g.ReleaseHdc(dc);
                    return done;
                }
            });
            if (!ok || (flags & 2) == 0 || !Stale(root, r, b)) break;
            DwmFlush(); // the next composed picture
        }
        if (!ok) { No("the window did not render itself in time"); return null; } // b may still be in use by the thread left behind: not disposed
        // the surface may have been made again while the window was rendering itself
        bool good = SamePlace(root, whole) && SamePlace(h, r);
        if (good && marked && (flags & 2) != 0) good = Marked(root);
        if (!good) { b.Dispose(); No("the window changed its size, its place or its surface"); return null; }
        HideOffScreen(b, r);
        return b;
    }

    // With flag 2 PrintWindow gives the last picture Windows composed, which can still be the one from between the grey
    // fill and the repaint (Windows composes an idle screen a few times a second; measured, 543: whole menus came out
    // grey), or from between the window and its controls (measured, 571: the texts of About missing in 12 of 42 pictures,
    // in none of the surface). True when the picture differs from what the window painted: a newer one is worth waiting for.
    // Where the surface is grey the window painted nothing, or its content is only composed (WebView2): not compared.
    static bool Stale(IntPtr root, RECT r, Bitmap b)
    {
        using (Bitmap now = Copy(root, r))
        {
            if (now == null) return false;
            Rectangle all = new Rectangle(0, 0, b.Width, b.Height);
            BitmapData p = b.LockBits(all, ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb);
            BitmapData q = now.LockBits(all, ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb);
            try
            {
                int[] a = new int[b.Width], c = new int[b.Width];
                for (int y = 0; y < b.Height; y++)
                {
                    Marshal.Copy(new IntPtr(p.Scan0.ToInt64() + (long)y * p.Stride), a, 0, a.Length);
                    Marshal.Copy(new IntPtr(q.Scan0.ToInt64() + (long)y * q.Stride), c, 0, c.Length);
                    for (int x = 0; x < a.Length; x++)
                        if ((c[x] & 0xFFFFFF) != Grey && (a[x] & 0xFFFFFF) != (c[x] & 0xFFFFFF)) return true;
                }
            }
            finally { b.UnlockBits(p); now.UnlockBits(q); }
            return false;
        }
    }

    // the client area of a window or control as Windows renders it (WebView2 and other composed content too)
    public static Bitmap RenderedClient(IntPtr h) { return RenderedClient(h, 2); }
    // cut out while the window is still watched: a size read later belongs to another picture (543 review 4)
    public static Bitmap RenderedClient(IntPtr h, uint flags) { return Watched(h, delegate() { return TakeRenderedClient(h, flags); }); }
    static Bitmap TakeRenderedClient(IntPtr h, uint flags)
    {
        IntPtr root = Root(h);
        using (Bitmap b = TakeWindow(root, flags))
        {
            RECT w, r;
            if (b == null) return null;
            if (!GetWindowRect(root, out w) || !Area(h, true, out r)) { No("the window is gone"); return null; }
            if (r.right <= r.left || r.bottom <= r.top) { No("the client area is empty"); return null; }
            Bitmap res = new Bitmap(r.right - r.left, r.bottom - r.top, PixelFormat.Format32bppRgb);
            using (Graphics g = Graphics.FromImage(res))
            {
                g.Clear(Color.FromArgb(128, 128, 128)); // a control reaching out of its window
                g.DrawImage(b, new Rectangle(0, 0, res.Width, res.Height), new Rectangle(r.left - w.left, r.top - w.top, res.Width, res.Height), GraphicsUnit.Pixel);
            }
            return res;
        }
    }

    // for the C# code of a probe, which cannot name this class: assign one to a static field of it
    public static readonly Func<IntPtr, uint, Bitmap> WindowCall = Window;
    public static readonly Func<IntPtr, uint, Bitmap> RenderedClientCall = RenderedClient;
    public static readonly Func<IntPtr, Bitmap> SurfaceCall = Surface;
    public static readonly Func<IntPtr, Bitmap> ClientCall = Client;
}
