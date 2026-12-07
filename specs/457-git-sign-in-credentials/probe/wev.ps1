if (-not ('WEv' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
public static class WEv {
    public delegate void WinEventProc(IntPtr hook, uint ev, IntPtr hwnd, int idObj, int idChild, uint thread, uint time);
    [DllImport("user32.dll")] static extern IntPtr SetWinEventHook(uint min, uint max, IntPtr mod, WinEventProc proc, uint pid, uint tid, uint flags);
    [DllImport("user32.dll")] static extern bool UnhookWinEvent(IntPtr h);
    [DllImport("user32.dll")] static extern bool PeekMessageW(out MSG m, IntPtr h, uint a, uint b, uint r);
    [DllImport("user32.dll")] static extern bool TranslateMessage(ref MSG m);
    [DllImport("user32.dll")] static extern IntPtr DispatchMessageW(ref MSG m);
    [DllImport("user32.dll")] static extern int GetDlgCtrlID(IntPtr h);
    [DllImport("user32.dll")] static extern IntPtr GetAncestor(IntPtr h, uint f);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
    [DllImport("user32.dll")] static extern bool GetCursorPos(out POINT p);
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int x, y; }
    [StructLayout(LayoutKind.Sequential)] public struct MSG { public IntPtr hwnd; public uint message; public IntPtr w; public IntPtr l; public uint time; public int x; public int y; }
    static Dictionary<string, int> Counts = new Dictionary<string, int>();
    static List<string> First = new List<string>();
    static WinEventProc keep;
    static uint t0;
    public static string CursorText() { POINT p; GetCursorPos(out p); return p.x + "," + p.y; }
    static string Name(uint ev) {
        switch (ev) {
            case 0x8000: return "CREATE"; case 0x8001: return "DESTROY"; case 0x8002: return "SHOW"; case 0x8003: return "HIDE";
            case 0x8004: return "REORDER"; case 0x8005: return "FOCUS"; case 0x8006: return "SELECTION"; case 0x800A: return "STATECHANGE";
            case 0x800B: return "LOCATIONCHANGE"; case 0x800C: return "NAMECHANGE"; case 0x800E: return "VALUECHANGE";
            case 0x8017: return "CLOAKED"; case 0x8018: return "UNCLOAKED"; case 0x8019: return "LIVEREGION"; case 0x8020: return "TEXTSELCHANGED";
            case 0x8030: return "TEXTEDIT_CONVERSIONTARGETCHANGED";
            default: return "0x" + ev.ToString("X4");
        }
    }
    static string Desc(IntPtr h) {
        var c = new StringBuilder(64); GetClassNameW(h, c, 64);
        var root = GetAncestor(h, 2);
        var t = new StringBuilder(60); GetWindowTextW(root, t, 60);
        return "[" + t + "] " + c + "#" + GetDlgCtrlID(h);
    }
    public static void Reset() { Counts.Clear(); First.Clear(); t0 = 0; }
    public static void Run(uint pid, int ms) {
        keep = (hk, ev, hwnd, o, ch, th, tm) => {
            if (hwnd == IntPtr.Zero) return;
            if (t0 == 0) t0 = tm;
            string k = Name(ev) + " obj" + o + " " + Desc(hwnd);
            int n; Counts.TryGetValue(k, out n); Counts[k] = n + 1;
            if (First.Count < 40) First.Add("+" + (tm - t0) + "ms " + k);
        };
        IntPtr h = SetWinEventHook(0x8000, 0x80FF, IntPtr.Zero, keep, pid, 0, 0x0000);
        var sw = System.Diagnostics.Stopwatch.StartNew();
        MSG m;
        while (sw.ElapsedMilliseconds < ms) {
            while (PeekMessageW(out m, IntPtr.Zero, 0, 0, 1)) { TranslateMessage(ref m); DispatchMessageW(ref m); }
            System.Threading.Thread.Sleep(5);
        }
        UnhookWinEvent(h);
    }
    public static string[] Report(int top) {
        var r = new List<string>();
        r.Add("total events: " + Counts.Values.Sum());
        foreach (var kv in Counts.OrderByDescending(x => x.Value).Take(top)) r.Add(string.Format("{0,5}  {1}", kv.Value, kv.Key));
        r.Add("first events:");
        r.AddRange(First);
        return r.ToArray();
    }
}
'@
}
if (-not ('PxMark' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class PxMark {
    [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr h);
    [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h, IntPtr dc);
    [DllImport("gdi32.dll")] static extern uint GetPixel(IntPtr dc, int x, int y);
    [DllImport("gdi32.dll")] static extern IntPtr CreateSolidBrush(uint c);
    [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr o);
    [DllImport("user32.dll")] static extern int FillRect(IntPtr dc, ref RECT r, IntPtr b);
    [DllImport("user32.dll")] static extern long GetWindowLongPtrW(IntPtr h, int i);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int l, t, r, b; }
    public const uint Magenta = 0x00FF00FF;
    // paints a 6x6 magenta block at (x, y) of the window's client area; returns the pixel read back
    public static uint Mark(IntPtr h, int x, int y) {
        IntPtr dc = GetDC(h); var r = new RECT { l = x, t = y, r = x + 6, b = y + 6 };
        IntPtr br = CreateSolidBrush(Magenta); FillRect(dc, ref r, br); DeleteObject(br);
        uint p = GetPixel(dc, x + 2, y + 2); ReleaseDC(h, dc); return p;
    }
    public static uint Read(IntPtr h, int x, int y) { IntPtr dc = GetDC(h); uint p = GetPixel(dc, x + 2, y + 2); ReleaseDC(h, dc); return p; }
    public static string Style(IntPtr h) { return "0x" + GetWindowLongPtrW(h, -16).ToString("X8"); }
}
'@
}
function Find-Btn([IntPtr]$W, [string]$Like) {
    foreach ($c in [Drv098f]::Kids($W)) { if ([Drv098f]::Cls($c) -eq 'Button' -and ([Drv098f]::Txt($c) -replace '&', '') -like $Like) { return $c } }
    return [IntPtr]::Zero
}
