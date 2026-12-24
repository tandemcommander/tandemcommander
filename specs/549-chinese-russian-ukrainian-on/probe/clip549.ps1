<#
Feature 549, dot-sourced by ui546_probe.ps1 -Clip: the texts a window shows NOW (also those set while it runs), each one
measured against its control as layout549.py does for the templates. Clip549 returns one line per text that does not fit.
The font of the other process cannot be read: the dialog font of the program (MS Shell Dlg 2, 8 points) is assumed.
#>
Add-Type -TypeDefinition @'
using System; using System.Collections.Generic; using System.Runtime.InteropServices; using System.Text;
public static class Clip549
{
    [StructLayout(LayoutKind.Sequential)] struct RECT { public int L, T, R, B; }
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern int GetWindowLongW(IntPtr h, int i);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int DrawTextW(IntPtr dc, string s, int n, ref RECT r, uint f);
    [DllImport("gdi32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateFontW(int h, int w, int e, int o, int b, uint i, uint u, uint s, uint c, uint p, uint q, uint r, uint a, string face);
    [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleDC(IntPtr dc);
    [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc, IntPtr o);
    static IntPtr dc; static int points;
    static void Size(string t, int w, uint f, out int cx, out int cy)
    {
        var r = new RECT(); r.R = Math.Max(w, 1); DrawTextW(dc, t, -1, ref r, 0x400 | 0x40 | f); cx = r.R; cy = r.B;
    }
    // "" = the text fits
    public static string Check(IntPtr h, string cls, string t, int pt)
    {
        if (string.IsNullOrWhiteSpace(t)) return "";
        if (dc == IntPtr.Zero) dc = CreateCompatibleDC(IntPtr.Zero);
        if (points != pt) { points = pt; SelectObject(dc, CreateFontW(-((pt * 192 + 72) / 144), 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 0, 0, "MS Shell Dlg 2")); }
        RECT c; if (!GetClientRect(h, out c) || c.R <= 0) return "";
        int st = GetWindowLongW(h, -16), cx, cy, pad = 0;
        if (cls == "Static")
        {
            int ty = st & 0x1F; uint np = (st & 0x80) != 0 ? 0x800u : 0;
            if (ty <= 2 && (st & 0xC000) == 0)
            {
                Size(t, c.R, 0x10 | np, out cx, out cy); int a, line; Size("Xg", c.R, 0, out a, out line);
                if (cx > c.R) return "WIDE " + cx + " > " + c.R;
                return cy > c.B + line / 4 ? "TALL " + cy + " > " + c.B : "";
            }
            if (ty == 0xB || ty == 0xC) { Size(t, c.R, (t.IndexOf((char)10) >= 0 ? 0u : 0x20u) | np, out cx, out cy); return cx > c.R ? "WIDE " + cx + " > " + c.R : ""; }
            return "";
        }
        if (cls != "Button") return "";
        int b = st & 0xF; if (b == 8 || b > 9 && b < 0xB) return "";
        if (b == 0xB || b <= 1 || (st & 0x1000) != 0) pad = 6; else pad = 16;
        if ((st & 0x2000) != 0 && b != 7)
        {
            Size(t, c.R - pad, 0x10, out cx, out cy);
            return cx > c.R - pad ? "WIDE " + (cx + pad) + " > " + c.R : cy > c.B + 2 ? "TALL " + cy + " > " + c.B : "";
        }
        Size(t, c.R, 0x20, out cx, out cy); return cx + pad > c.R ? "WIDE " + (cx + pad) + " > " + c.R : "";
    }
}
'@
