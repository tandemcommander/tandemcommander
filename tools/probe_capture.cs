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
    [DllImport("gdi32.dll")] static extern IntPtr CreateSolidBrush(int color);
    [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr o);
    [DllImport("gdi32.dll")] static extern bool BitBlt(IntPtr d, int x, int y, int w, int h, IntPtr s, int sx, int sy, uint rop);
    [DllImport("gdi32.dll")] static extern bool GdiFlush();

    public const int Grey = 0x808080;      // the colour of everything nobody painted
    public static int TimeoutMs = 10000;   // how long a window may take to repaint or to render itself

    [ThreadStatic] static string why;
    // why the last picture of this thread was refused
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
        if (!GetWindowRect(h, out w) || !GetClientRect(h, out c)) return false;
        POINT o = new POINT();
        if (!ClientToScreen(h, ref o)) return false;
        left = Math.Max(0, o.x - w.left);
        top = Math.Max(0, o.y - w.top);
        right = left;   // a scroll bar of the window itself lies between the client area and the border
        bottom = left;
        MENUBARINFO m = new MENUBARINFO();
        m.cbSize = Marshal.SizeOf(typeof(MENUBARINFO));
        if (GetMenuBarInfo(h, unchecked((int)0xFFFFFFFD) /*OBJID_MENU*/, 0, ref m) && m.rcBar.bottom > m.rcBar.top)
            top = Math.Max(0, Math.Min(top, m.rcBar.top - w.top)); // the program paints its menu bar
        return top > 0;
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
        IntPtr dc = GetWindowDC(root);
        if (dc == IntPtr.Zero) return No("no window DC");
        IntPtr brush = CreateSolidBrush(Grey);
        RECT all = new RECT();
        all.right = r.right - r.left;
        all.bottom = r.bottom - r.top;
        bool filled = FillRect(dc, ref all, brush) != 0;
        GdiFlush();
        DeleteObject(brush);
        ReleaseDC(root, dc);
        // RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW | RDW_FRAME
        if (!filled) return No("the surface could not be filled");
        return Timed(delegate() { return RedrawWindow(root, IntPtr.Zero, IntPtr.Zero, 0x1 | 0x4 | 0x80 | 0x100 | 0x400); }) || No("the window did not repaint in time");
    }

    static bool Shown(IntPtr root)
    {
        if (root == IntPtr.Zero || !IsWindow(root)) return No("the window is gone");
        if (!IsWindowVisible(root)) return No("the window is hidden");
        return !IsIconic(root) || No("the window is minimized");
    }

    // a copy of the surface of the top-level window, frame as it is
    static Bitmap RawSurface(IntPtr root)
    {
        RECT r;
        if (!GetWindowRect(root, out r)) return null;
        int w = r.right - r.left, hh = r.bottom - r.top;
        if (w <= 0 || hh <= 0) return null;
        Bitmap b = new Bitmap(w, hh, PixelFormat.Format32bppRgb);
        bool ok;
        using (Graphics g = Graphics.FromImage(b))
        {
            IntPtr dc = g.GetHdc(), src = GetWindowDC(root);
            ok = src != IntPtr.Zero && BitBlt(dc, 0, 0, w, hh, src, 0, 0, 0x00CC0020 /*SRCCOPY*/);
            if (src != IntPtr.Zero) ReleaseDC(root, src);
            g.ReleaseHdc(dc);
        }
        if (!ok) { b.Dispose(); return null; }
        return b;
    }

    // true when every pixel of the DWM frame is still the grey of Neutralize
    static bool FrameIsGrey(IntPtr root, Bitmap b)
    {
        int l, t, r, m;
        if (!Frame(root, out l, out t, out r, out m)) return false; // no mark: the caller prepares the window
        int w = b.Width, hh = b.Height;
        BitmapData d = b.LockBits(new Rectangle(0, 0, w, hh), ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb);
        try
        {
            int[] row = new int[w];
            for (int y = 0; y < hh; y++)
            {
                Marshal.Copy(new IntPtr(d.Scan0.ToInt64() + (long)y * d.Stride), row, 0, w);
                bool whole = y < t || y >= hh - m;
                for (int x = 0; x < w; x++)
                {
                    if (!whole && x == l) x = Math.Max(l, w - r);
                    if (x < w && (row[x] & 0xFFFFFF) != Grey) return false;
                }
            }
        }
        finally { b.UnlockBits(d); }
        return true;
    }

    // The surface of the top-level window with nothing foreign in it, or null. Asks for a repaint only when the
    // surface is not the prepared one. marked = the grey mark is there; false for a window without a DWM frame
    // and for a program that paints its own frame: these are prepared before every capture.
    static Bitmap SafeSurface(IntPtr root, out bool marked)
    {
        Bitmap b;
        return Ready(root, true, out marked, out b) ? b : null;
    }

    // the same without the picture when 'want' is false (a popup lives for a moment only: no needless copies)
    static bool Ready(IntPtr root, bool want, out bool marked, out Bitmap b)
    {
        int l, t, r, m;
        marked = false;
        b = null;
        if (!Shown(root)) return false;
        bool frame = Frame(root, out l, out t, out r, out m);
        if (frame)
        {
            b = RawSurface(root);
            if (b == null) return No("the surface could not be read");
            marked = FrameIsGrey(root, b);
            if (marked && want) return true;
            b.Dispose();
            b = null;
            if (marked) return true;
        }
        RECT before;
        if (!GetWindowRect(root, out before)) return No("the window is gone");
        if (!Neutralize(root)) return false;
        if (frame || want)
        {
            b = RawSurface(root);
            if (b == null) return No("the surface could not be read");
            marked = frame && FrameIsGrey(root, b);
            if (!want) { b.Dispose(); b = null; }
        }
        if (SameSize(root, before)) return true; // else a new surface meanwhile
        if (b != null) { b.Dispose(); b = null; }
        return No("the window changed its size");
    }

    static bool SameSize(IntPtr h, RECT r)
    {
        RECT n;
        return GetWindowRect(h, out n) && n.right - n.left == r.right - r.left && n.bottom - n.top == r.bottom - r.top;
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
    public static Bitmap Surface(IntPtr h)
    {
        IntPtr root = Root(h);
        bool marked;
        Bitmap b = SafeSurface(root, out marked);
        if (b == null) return null;
        MaskFrame(root, b);
        if (root == h) return b;
        using (b) return Cut(b, root, h, false);
    }

    // the client area of a window or control, from the surface
    public static Bitmap Client(IntPtr h)
    {
        IntPtr root = Root(h);
        bool marked;
        Bitmap b = SafeSurface(root, out marked);
        if (b == null) return null;
        MaskFrame(root, b);
        using (b) return Cut(b, root, h, true);
    }

    static Bitmap Cut(Bitmap b, IntPtr root, IntPtr h, bool client)
    {
        RECT w, r;
        if (!GetWindowRect(root, out w) || !GetWindowRect(h, out r)) return null;
        if (client)
        {
            RECT c;
            POINT o = new POINT();
            if (!GetClientRect(h, out c) || !ClientToScreen(h, ref o)) return null;
            r.left = o.x; r.top = o.y; r.right = o.x + c.right; r.bottom = o.y + c.bottom;
        }
        int cw = r.right - r.left, ch = r.bottom - r.top;
        if (cw <= 0 || ch <= 0) return null;
        Bitmap res = new Bitmap(cw, ch, PixelFormat.Format32bppRgb);
        using (Graphics g = Graphics.FromImage(res))
        {
            g.Clear(Color.FromArgb(128, 128, 128)); // a control reaching out of its window
            g.DrawImage(b, new Rectangle(0, 0, cw, ch), new Rectangle(r.left - w.left, r.top - w.top, cw, ch), GraphicsUnit.Pixel);
        }
        return res;
    }

    // the window (or control) as Windows renders it, title bar included
    public static Bitmap Window(IntPtr h) { return Window(h, 2 /*PW_RENDERFULLCONTENT*/); }

    // flags of PrintWindow: 2 = as composed, 0 = the window paints itself (WM_PRINT)
    public static Bitmap Window(IntPtr h, uint flags)
    {
        IntPtr root = Root(h);
        RECT whole, r;
        bool marked;
        if (!GetWindowRect(root, out whole)) { No("the window is gone"); return null; }
        Bitmap none;
        if (!Ready(root, false, out marked, out none)) return null;
        if (!GetWindowRect(h, out r)) { No("the window is gone"); return null; }
        int w = r.right - r.left, hh = r.bottom - r.top;
        if (w <= 0 || hh <= 0) { No("the window is empty"); return null; }
        Bitmap b = new Bitmap(w, hh, PixelFormat.Format32bppRgb);
        bool ok = Timed(delegate()
        {
            using (Graphics g = Graphics.FromImage(b))
            {
                IntPtr dc = g.GetHdc();
                bool done = PrintWindow(h, dc, flags);
                g.ReleaseHdc(dc);
                return done;
            }
        });
        if (!ok) { No("the window did not render itself in time"); return null; } // b may still be in use by the thread left behind: not disposed
        // the surface may have been made again while the window was rendering itself
        bool good = SameSize(root, whole) && SameSize(h, r);
        if (good && marked)
            using (Bitmap again = RawSurface(root)) good = again != null && FrameIsGrey(root, again);
        if (!good) { b.Dispose(); No("the window changed its size or its surface"); return null; }
        return b;
    }

    // the client area of a window or control as Windows renders it (WebView2 and other composed content too)
    public static Bitmap RenderedClient(IntPtr h) { return RenderedClient(h, 2); }
    public static Bitmap RenderedClient(IntPtr h, uint flags)
    {
        IntPtr root = Root(h);
        using (Bitmap b = Window(root, flags))
            return b == null ? null : Cut(b, root, h, true);
    }

    // for the C# code of a probe, which cannot name this class: assign one to a static field of it
    public static readonly Func<IntPtr, uint, Bitmap> WindowCall = Window;
    public static readonly Func<IntPtr, uint, Bitmap> RenderedClientCall = RenderedClient;
    public static readonly Func<IntPtr, Bitmap> SurfaceCall = Surface;
    public static readonly Func<IntPtr, Bitmap> ClientCall = Client;
}
