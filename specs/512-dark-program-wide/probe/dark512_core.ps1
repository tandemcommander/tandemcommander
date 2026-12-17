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
$Repo = [IO.Path]::GetFullPath($Repo)
$Exe = [IO.Path]::GetFullPath($Exe)
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\416-fluent-icon-set\probe\capture416_lib.ps1')

# ---- one probe at a time (the plug-in probe uses the same mutex) --------------------------------
$Mtx = New-Object Threading.Mutex($false, 'Local\Tandem512Probe')
$gotMtx = $false
try { $gotMtx = $Mtx.WaitOne([TimeSpan]::FromMinutes(30)) } catch [Threading.AbandonedMutexException] { $gotMtx = $true }
if (-not $gotMtx) { Write-Output 'REFUSED: another probe holds the mutex'; exit 98 }
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; $Mtx.ReleaseMutex(); exit 99 }

$ProbeDir = Join-Path $Repo 'specs\512-dark-program-wide\probe'
$CapDir = Join-Path $ProbeDir ("captures_{0}" -f $Label)
$BeforeDir = Join-Path $ProbeDir ('captures_' + $BeforeLabel)
$Root = $TempRoot + '\tc512probe'
$Left = $Root + '\left'
$Right = $Root + '\right'
$StartDir = $Right
$CfgKey = "$RegKey\Settings\Configuration"
$PopupClass = 'PopupMenuClass'
$ThemeList = @($Themes.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ })
[void][IO.Directory]::CreateDirectory($CapDir)
# only this probe's captures are removed (the plug-in probe writes into the same folder)
Get-ChildItem -LiteralPath $CapDir -Filter 'core-*.png' -ErrorAction SilentlyContinue | Remove-Item -Force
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
    // the whole window (frame included) as the program paints it (PW_RENDERFULLCONTENT)
    public static Bitmap Whole(IntPtr h)
    {
        RECT r; GetWindowRect(h, out r);
        int w = Math.Max(1, r.right - r.left), hh = Math.Max(1, r.bottom - r.top);
        var bmp = new Bitmap(w, hh, PixelFormat.Format32bppRgb);
        using (var g = Graphics.FromImage(bmp)) { IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 2u); g.ReleaseHdc(dc); }
        return bmp;
    }
    public static Bitmap WholeTimed(IntPtr h, int ms) { var t = System.Threading.Tasks.Task.Run(() => Whole(h)); return t.Wait(ms) ? t.Result : null; }
    // the window's own surface (BitBlt from its window DC, no repaint asked)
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
    # the maintainer's own instance must never run beside the probe's (they share the registry key)
    foreach ($p in @(Get-Process tandemcommander -ErrorAction SilentlyContinue)) {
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
    Add-Index $Id $Theme $f $Window $What $State $Notes
}
# a part of a capture (a control with a margin) saved as its own capture
function Save-Crop($Bmp, $R, [int]$Margin, [string]$Id, [string]$Theme, [string]$Window, [string]$What, [string]$State, [string]$Notes = '') {
    $x0 = [Math]::Max(0, $R[0] - $Margin); $y0 = [Math]::Max(0, $R[1] - $Margin)
    $x1 = [Math]::Min($Bmp.Width, $R[2] + $Margin); $y1 = [Math]::Min($Bmp.Height, $R[3] + $Margin)
    if ($x1 -le $x0 -or $y1 -le $y0) { Not-Driven $Id $Theme $Window $What $State 'the control lies outside the capture'; return }
    $c = $Bmp.Clone((New-Object Drawing.Rectangle $x0, $y0, ($x1 - $x0), ($y1 - $y0)), [Drawing.Imaging.PixelFormat]::Format32bppRgb)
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
    return $b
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
    for ($s = 0; $s -lt 20; $s++) {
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
            for ($try = 0; $try -lt 4 -and $got.Count -lt 2; $try++) { foreach ($q in $got) { $q.Bmp.Dispose() }; $got = @(Try-Open $Id $bar $xs[$i] ([int[]]$s[2]) 2) }
            if ($got.Count -ge 2) {
                Save-Cap $got[1].Bmp $cid $Theme ("Main menu > {0} > {1}" -f $MenuTitles[$i], $s[1]) ("submenu {0}" -f $s[1]) 'normal' ("opened by keys {0} from a click on the bar; the submenu's first row is selected (opened from the keyboard)" -f (($s[2] | ForEach-Object { '0x{0:X2}' -f $_ }) -join ' '))
                Save-Cap $got[0].Bmp ($cid + '-parent') $Theme ("Main menu > {0}" -f $MenuTitles[$i]) ("the parent popup while {0} is open" -f $s[1]) 'selected-row' 'the item that opened the submenu is selected (hot)'
            }
            else { Not-Driven $cid $Theme ("Main menu > {0} > {1}" -f $MenuTitles[$i], $s[1]) ("submenu {0}" -f $s[1]) 'normal' 'the submenu did not open from the keyboard in 4 tries (or the item is disabled / hidden at this skill level)' }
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
    $b = Dialog-Bitmap $D
    if ($null -eq $b) { Not-Driven $CapId $Theme $Window 'whole dialog' 'normal' 'the repaint or the capture blocked for 15 s'; return }
    Save-Cap $b $CapId $Theme $Window 'whole dialog' 'normal' ("title '{0}'; class {1}{2}" -f (Tail ([Drv098f]::Txt($D)) 60), [Drv098f]::Cls($D), $(if ($Notes) { '; ' + $Notes } else { '' }))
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
                if ([P512]::Saturated($pxa, $b.Width, $b.Height, $x0, $r[1], $x0 + $sq, $r[3], 60) -lt 20) { $glyphless = $true; break }
            }
        }
        if ((-not $blank -and -not $glyphless) -or $retries -ge 4) { break }
        $retries++; Start-Sleep -Milliseconds 700
    }
    return [pscustomobject]@{ B = $b; Page = $page; Retries = $retries; Blank = $blank; Glyphless = $glyphless }
}
function Run-Config([int]$Id, [string]$Theme) {
    Guard-Mine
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

function Want([string]$Section) { return (-not $Only -or (@($Only.Split(',') | ForEach-Object { $_.Trim() }) -contains $Section)) }
function Run-Theme([string]$ThemeName) {
    $t = $ThemeName.ToLowerInvariant()
    $mode = if ($t -eq 'dark') { 1 } else { 0 }
    & reg.exe add $CfgKey /v 'Theme Mode' /t REG_DWORD /d $mode /f | Out-Null
    Guard-Mine
    Out ("---- theme {0}" -f $t)
    $id = Start-Tc512
    try {
        $sections = @(@('main', { Run-Main $id $t }), @('menus', { Run-Menus $id $t }), @('config', { Run-Config $id $t }), @('dialogs', { Run-Dialogs $id $t }))
        foreach ($s in $sections) {
            if (-not (Want $s[0])) { continue }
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
            if (-not (Test-Path $b)) { Rows 'DEFAULT-SAME' 'default' ("{0}: missing in this run" -f $f.Name); continue }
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
    # the index: this probe's lines in index_core.tsv, merged into index.tsv (other lines kept)
    $hdr = "id`ttheme`tfile`twindow`twhat`tstate`tnotes"
    $mine = @($script:Index)
    [IO.File]::WriteAllLines((Join-Path $CapDir 'index_core.tsv'), [string[]](@($hdr) + $mine), $Utf8)
    $idx = Join-Path $CapDir 'index.tsv'
    $keep = @()
    if (Test-Path -LiteralPath $idx) { $keep = @([IO.File]::ReadAllLines($idx) | Select-Object -Skip 1 | Where-Object { $_ -and $_ -notmatch '^core-' }) }
    # the other probes' own index files (index_plugins.tsv, ...) are merged too
    foreach ($o in @(Get-ChildItem -LiteralPath $CapDir -Filter 'index_*.tsv' | Where-Object { $_.Name -ne 'index_core.tsv' })) {
        foreach ($l in @([IO.File]::ReadAllLines($o.FullName) | Select-Object -Skip 1)) { if ($l -and $l -notmatch '^core-' -and $keep -notcontains $l) { $keep += $l } }
    }
    [IO.File]::WriteAllLines($idx, [string[]](@($hdr) + $keep + $mine), $Utf8)
    $nd = @($mine | Where-Object { $_ -match "`tNOT DRIVEN" }).Count
    $dk = @($mine | Where-Object { ($_ -split "`t")[1] -eq 'dark' -and ($_ -split "`t")[2] -ne '-' }).Count
    $df = @($mine | Where-Object { ($_ -split "`t")[1] -eq 'default' -and ($_ -split "`t")[2] -ne '-' }).Count
    Out ("captures: dark {0}, default {1}; NOT DRIVEN entries {2}; ROWS lines {3}" -f $dk, $df, $nd, $script:RowCount)
    try { $Mtx.ReleaseMutex() } catch { }
}
exit $exit
