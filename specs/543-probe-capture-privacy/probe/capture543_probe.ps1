# Feature 543: the shared capture helper (tools/probe_capture.ps1) on windows that paint all, some or nothing.
# NUMBERS ONLY: no picture is written to disk (one of our own painted form is, to %TEMP%, and deleted).
# The windows belong to a second process, as in a real probe. Run it with tools\run_on_hidden_desktop.ps1:
#   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\543-probe-capture-privacy\probe\result_after.txt `
#     -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\543-probe-capture-privacy\probe\capture543_probe.ps1"
param([switch]$Child)
$ErrorActionPreference = 'Stop'
if ($Child) {
    Add-Type -ReferencedAssemblies System.Drawing, System.Windows.Forms -TypeDefinition @'
using System; using System.Drawing; using System.Runtime.InteropServices; using System.Windows.Forms;
// a child that paints nothing, and a popup that changes its size while it paints: with both the first fill of the
// surface of a WS_CLIPCHILDREN window left out the child (review 2)
public class Hole543 : Control {
  public Hole543() { SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.Opaque, true); } protected override void OnPaint(PaintEventArgs e) { } }
// It does so only for the time it is asked for (0x8007): every change of size makes a new surface, and Windows gives them
// back slowly - left alone it took 60 GB in two minutes. The growing itself asks for the next paint: without the check
// before SetWindowPos it never ended (review 4).
public class Busy543 : Form { int until = Environment.TickCount;
  protected override void WndProc(ref Message m) { if (m.Msg == 0x8007) { until = Environment.TickCount + Math.Min(2000, m.WParam.ToInt32()); Invalidate(); return; } base.WndProc(ref m); }
  [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int hh, uint f);
  protected override void OnPaintBackground(PaintEventArgs e) { }
  protected override void OnPaint(PaintEventArgs e) { if (until - Environment.TickCount <= 0) return; SetWindowPos(Handle, IntPtr.Zero, 0, 0, 900, 620, 0x16); SetWindowPos(Handle, IntPtr.Zero, 0, 0, 600, 400, 0x16); Invalidate(); } }
public class TestForm543 : Form {
  public bool PaintIt; public bool TopOnly; public int Paints;
  protected override void OnPaintBackground(PaintEventArgs e) { if (PaintIt) e.Graphics.Clear(Color.FromArgb(10, 200, 30)); }
  protected override void OnPaint(PaintEventArgs e) { Paints++; }
  protected override void WndProc(ref Message m) {
    if (m.Msg == 0x8001) { BringToFront(); Size = new Size(m.WParam.ToInt32(), m.LParam.ToInt32()); return; }
    if (m.Msg == 0x8005) { int k = m.WParam.ToInt32(); var a = Screen.PrimaryScreen.Bounds; WindowState = k == 0 ? FormWindowState.Maximized : FormWindowState.Normal;
      if (k == 1) Bounds = new Rectangle(a.Left - 200, 100, 700, 450); if (k == 2) Bounds = new Rectangle(a.Left + 100, a.Bottom - 250, 700, 450); if (k == 3) Bounds = new Rectangle(150, 120, 700, 450); return; }
    if (m.Msg == 0x83 && TopOnly && m.WParam != IntPtr.Zero) { int l = Marshal.ReadInt32(m.LParam, 0), r = Marshal.ReadInt32(m.LParam, 8), b = Marshal.ReadInt32(m.LParam, 12); // WM_NCCALCSIZE
      base.WndProc(ref m); Marshal.WriteInt32(m.LParam, 0, l); Marshal.WriteInt32(m.LParam, 8, r); Marshal.WriteInt32(m.LParam, 12, b); return; }
    if (m.Msg == 0x8002) { System.Threading.Thread.Sleep(m.WParam.ToInt32()); return; }
    if (m.Msg == 0x8004) { var t = new Timer(); int end = Environment.TickCount + m.WParam.ToInt32(); bool big = false; t.Interval = 15;
      t.Tick += delegate { big = !big; Size = big ? new Size(900, 600) : new Size(700, 450); if (Environment.TickCount > end) { t.Stop(); Size = new Size(700, 450); } }; t.Start(); return; }
    if (m.Msg == 0x8003) { m.Result = (IntPtr)Paints; return; }
    base.WndProc(ref m); }
  public static void Run() {
    SetProcessDPIAware();
    var first = new Form(); first.Text = "tc543 hidden"; first.Show(); // takes the "hidden" of the process start
    var clip = new TestForm543(); clip.Text = "tc543 clip"; clip.StartPosition = FormStartPosition.Manual; clip.Bounds = new Rectangle(100, 100, 600, 400);
    var hole = new Hole543(); hole.Bounds = new Rectangle(40, 40, 300, 200); clip.Controls.Add(hole); clip.Show();
    var busy = new Busy543(); busy.Text = "tc543 busy"; busy.FormBorderStyle = FormBorderStyle.None; busy.StartPosition = FormStartPosition.Manual; busy.Bounds = new Rectangle(160, 140, 600, 400); busy.Show();
    string[] names = { "painted", "unpainted", "borderless", "menu", "child", "hung", "toponly" };
    for (int i = 0; i < names.Length; i++) {
      var f = new TestForm543(); f.Text = "tc543 " + names[i]; f.StartPosition = FormStartPosition.Manual; f.Bounds = new Rectangle(150 + 40 * i, 120 + 30 * i, 700, 450);
      f.PaintIt = names[i] == "painted"; f.TopOnly = names[i] == "toponly"; if (names[i] == "borderless") f.FormBorderStyle = FormBorderStyle.None;
      if (names[i] == "menu") { f.Menu = new MainMenu(new[] { new MenuItem("File"), new MenuItem("Edit") }); }
      if (names[i] == "child") { var p = new Panel(); p.Bounds = new Rectangle(50, 40, 200, 100); p.BackColor = Color.FromArgb(200, 10, 30); f.Controls.Add(p); }
      f.Show(); }
    // ends by itself: the parent may have been killed
    var life = new Timer(); life.Interval = 90000; life.Tick += delegate { Environment.Exit(3); }; life.Start();
    Application.Run(); }
  [DllImport("user32.dll")] static extern bool SetProcessDPIAware();
}
'@
    [TestForm543]::Run(); exit 0
}
. (Join-Path $PSScriptRoot '..\..\..\tools\probe_capture.ps1')
Add-Type -ReferencedAssemblies System.Drawing, System.Core -TypeDefinition @'
using System; using System.Collections.Generic; using System.Drawing; using System.Drawing.Imaging; using System.Runtime.InteropServices;
public static class T543 {
  [StructLayout(LayoutKind.Sequential)] public struct R { public int l, t, r, b; } [StructLayout(LayoutKind.Sequential)] public struct P { public int x, y; }
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowW(IntPtr c, string t);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowExW(IntPtr p, IntPtr a, IntPtr c, IntPtr t);
  [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out R r); [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out R r);
  [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr h, ref P p);
  [DllImport("user32.dll")] static extern IntPtr GetWindowDC(IntPtr h); [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h, IntPtr d); // probe-capture: control, counted only
  [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr d, uint f);                                                           // probe-capture: control, counted only
  [DllImport("gdi32.dll")] static extern bool BitBlt(IntPtr d, int x, int y, int w, int h, IntPtr s, int a, int b, uint r);
  public static Bitmap Raw(IntPtr h, bool print) { R r; GetWindowRect(h, out r); var b = new Bitmap(r.r - r.l, r.b - r.t, PixelFormat.Format32bppRgb);
    using (var g = Graphics.FromImage(b)) { IntPtr d = g.GetHdc(); if (print) PrintWindow(h, d, 2); else { IntPtr s = GetWindowDC(h); BitBlt(d, 0, 0, b.Width, b.Height, s, 0, 0, 0xCC0020); ReleaseDC(h, s); } g.ReleaseHdc(d); } return b; } // probe-capture: control, counted only
  // the number of colours; 99 when the only one is neither the grey of the helper nor the green of the painted form (black = not prepared)
  public static int Colours(Bitmap b) { int n = Distinct(b), p = b.GetPixel(b.Width / 2, b.Height / 2).ToArgb() & 0xFFFFFF; return n == 1 && p != 0x808080 && p != 0x0AC81E ? 99 : n; }
  static int Distinct(Bitmap b) { var c = new HashSet<int>(); var d = b.LockBits(new Rectangle(0, 0, b.Width, b.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb); var row = new int[b.Width];
    for (int y = 0; y < b.Height; y++) { Marshal.Copy(IntPtr.Add(d.Scan0, y * d.Stride), row, 0, b.Width); foreach (int p in row) c.Add(p & 0xFFFFFF); } b.UnlockBits(d); return c.Count; }
  public static bool RefusedElsewhere(Func<IntPtr, uint, Bitmap> f, IntPtr h) { bool r = false; var t = new System.Threading.Thread(delegate() { r = f(h, 2) == null; }); t.Start(); t.Join(); return r; }
  // colours in: the frame, the client area; share of the client area in the form's own green
  public static int[] Count(IntPtr h, Bitmap b) { R w, c; P o = new P(); GetWindowRect(h, out w); GetClientRect(h, out c); ClientToScreen(h, ref o); int x0 = o.x - w.l, y0 = o.y - w.t;
    var fr = new HashSet<int>(); var cl = new HashSet<int>(); long own = 0, n = 0;
    var d = b.LockBits(new Rectangle(0, 0, b.Width, b.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb); var row = new int[b.Width];
    for (int y = 0; y < b.Height; y++) { Marshal.Copy(IntPtr.Add(d.Scan0, y * d.Stride), row, 0, b.Width);
      for (int x = 0; x < b.Width; x++) { int p = row[x] & 0xFFFFFF; if (x >= x0 && x < x0 + c.r && y >= y0 && y < y0 + c.b) { cl.Add(p); n++; if (p == 0x0AC81E) own++; } else fr.Add(p); } }
    b.UnlockBits(d); if (cl.Count == 1 && !cl.Contains(0x808080) && !cl.Contains(0x0AC81E)) cl = new HashSet<int>(System.Linq.Enumerable.Range(1, 99)); return new[] { fr.Count, cl.Count, (int)(own * 100 / Math.Max(1, n)) }; }
}
'@
[void][T543]::SetProcessDPIAware()
$script:fail = 0; $script:nd = 0
function Row([string]$name, [bool]$ok, [string]$text) { if (-not $ok) { $script:fail++ }; '{0} {1,-34} {2}' -f $(if ($ok) { 'PASS' } else { 'FAIL' }), $name, $text }
function Stat($h, $b) { if ($null -eq $b) { return , @(-1, -1, -1) }; $s = [T543]::Count($h, $b); $b.Dispose(); , $s }
$p = Start-Process powershell -ArgumentList '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$PSCommandPath`"", '-Child' -PassThru -WindowStyle Hidden
try {
    $w = @{}
    foreach ($n in 'clip', 'busy', 'painted', 'unpainted', 'borderless', 'menu', 'child', 'hung', 'toponly') {
        for ($i = 0; $i -lt 150; $i++) { $w[$n] = [T543]::FindWindowW([IntPtr]::Zero, "tc543 $n"); if ($w[$n] -ne [IntPtr]::Zero) { break }; Start-Sleep -Milliseconds 100 }
        if ($w[$n] -eq [IntPtr]::Zero) { throw "no window $n" }
    }
    Start-Sleep -Milliseconds 500
    # first of all captures: a child nobody paints next to a window that changes its size while it paints
    foreach ($m in 'Client', 'Surface', 'RenderedClient') { [void][T543]::PostMessageW($w.busy, 0x8007, [IntPtr]1500, [IntPtr]::Zero); Start-Sleep -Milliseconds 100; $b = [TcProbeCapture]::$m($w.clip); $n = if ($b) { [T543]::Colours($b); $b.Dispose() } else { -1 }; Row "$m unpainted child, busy neighbour" ($n -eq 1) "$n colours $(if ($n -lt 0) { [TcProbeCapture]::Refusal })" }
    [void][T543]::PostMessageW($w.busy, 0x10, [IntPtr]::Zero, [IntPtr]::Zero)
    # controls: without the helper the screen shows (needs a many-coloured screen; a black one gives no control)
    $c = Stat $w.unpainted ([T543]::Raw($w.unpainted, $false)); $q = Stat $w.unpainted ([T543]::Raw($w.unpainted, $true))
    # a control that shows nothing (a uniform screen at that place; Windows kept the larger surface of an earlier size):
    # then the rows of the helper beside it prove nothing in this run
    function Control([string]$name, [int]$n, [string]$text, [int]$above = 50) { if ($n -gt $above) { Row $name $true $text } else { $script:nd++; 'NOT DRIVEN {0,-27} {1}' -f $name, "$text - nothing foreign to see in this run, run it again" } }
    Control 'control window DC, unpainted' $c[1] "without the helper: frame $($c[0]) client $($c[1]) colours"
    Control 'control PrintWindow, unpainted' $q[1] "without the helper: client $($q[1]) colours"
    foreach ($m in 'Surface', 'Window') {
        $s = Stat $w.painted ([TcProbeCapture]::$m($w.painted)); Row "$m painted" ($s -and $s[1] -eq 1 -and $s[2] -eq 100) "frame $($s[0]) client $($s[1]) own $($s[2])%"
        $s = Stat $w.unpainted ([TcProbeCapture]::$m($w.unpainted)); Row "$m unpainted" ($s -and $s[1] -eq 1 -and ($m -eq 'Window' -or $s[0] -eq 1)) "frame $($s[0]) client $($s[1])"
        $s = Stat $w.borderless ([TcProbeCapture]::$m($w.borderless)); Row "$m borderless" ($s -and $s[1] -eq 1) "client $($s[1])"
    }
    # flag 0 (WM_PRINT): Windows draws a classic frame into the surface, the mark is gone afterwards - twice in a row
    foreach ($m in 'Window', 'RenderedClient') { foreach ($n in 'painted', 'unpainted', 'menu', 'borderless') { foreach ($k in 1, 2) {
        $b = [TcProbeCapture]::$m($w[$n], 0); $t = [TcProbeCapture]::Refusal; $s = if ($m -eq 'Window') { Stat $w[$n] $b } elseif ($b) { $o = [T543]::Colours($b); $b.Dispose(); , @(0, $o) } else { , @(-1, -1) }
        Row "$m flag 0 $n $k" ($s[1] -eq 1) "client $($s[1])$(if ($s[1] -lt 0) { ': ' + $t })" } } }
    # the reason of a refusal on another thread is seen here; many small samples do not copy the whole window
    $s = [T543]::RefusedElsewhere([TcProbeCapture]::WindowCall, [IntPtr]0x7ffffff0); Row 'reason from another thread' ($s -and [TcProbeCapture]::Refusal -eq 'the window is gone') ([TcProbeCapture]::Refusal)
    # a window that changes its size all the time: refused or clean, never the screen
    # (review 4: a window that grew and shrank back between the check and the picture has the old size and a new surface)
    foreach ($n in 'unpainted', 'borderless') { foreach ($f in 0, 2, 'Client') { [void][T543]::PostMessageW($w[$n], 0x8004, [IntPtr]2500, [IntPtr]::Zero); $none = 0; $got = 0; $dirty = 0; $most = 1; $t0 = Get-Date
        while (((Get-Date) - $t0).TotalMilliseconds -lt 2500) { $b = if ($f -is [string]) { [TcProbeCapture]::Client($w[$n]) } else { [TcProbeCapture]::RenderedClient($w[$n], $f) }; if ($null -eq $b) { $none++ } else { $got++; $k = [T543]::Colours($b); if ($k -gt 1) { $dirty++; $most = [Math]::Max($most, $k) }; $b.Dispose() } }
        Row "resizing $n, $f" ($dirty -eq 0) "pictures $got, refused $none, not one colour $dirty$(if ($dirty) { " (up to $most colours)" })"; Start-Sleep -Milliseconds 300 } }
    # grown: the new area is not prepared - the screen (measured in research.md R1) or black, as Windows makes it
    foreach ($n in 'unpainted', 'borderless') {
        [void][T543]::SendMessageW($w[$n], 0x8001, [IntPtr]950, [IntPtr]640); Start-Sleep -Milliseconds 200
        $c = Stat $w[$n] ([T543]::Raw($w[$n], $true)); Control "control grown $n" $c[1] "without the helper: client $($c[1]) colours" 1
        foreach ($m in 'Window', 'Surface') { $s = Stat $w[$n] ([TcProbeCapture]::$m($w[$n])); Row "$m grown $n" ($s -and $s[1] -eq 1) "client $($s[1])" }
    }
    # a new surface each time: the picture shows the repaint, not the grey of before it (Windows composes an idle screen a few times a second)
    foreach ($m in 'Window', 'RenderedClient') { $n = 0; for ($i = 1; $i -le 12; $i++) { [void][T543]::SendMessageW($w.painted, 0x8001, [IntPtr](600 + 10 * $i), [IntPtr](400 + 10 * $i)); $b = [TcProbeCapture]::$m($w.painted)
            if ($b) { if (($b.GetPixel($b.Width / 2, $b.Height / 2).ToArgb() -band 0xFFFFFF) -eq 0x0AC81E) { $n++ }; $b.Dispose() } }; Row "$m shows the repaint" ($n -eq 12) "$n of 12" }
    # over the edges of the screen: nothing can be painted there, it is grey in the picture (review 3)
    $k = 0; foreach ($where in 'maximized', 'over the left edge', 'over the bottom edge') { [void][T543]::SendMessageW($w.unpainted, 0x8005, [IntPtr]$k, [IntPtr]::Zero); $k++; Start-Sleep -Milliseconds 300
        foreach ($m in 'Client', 'Surface', 'RenderedClient', 'Window') { $b = [TcProbeCapture]::$m($w.unpainted); $t = [TcProbeCapture]::Refusal; $n = if ($b) { $o = if ($m -eq 'Window') { $s = Stat $w.unpainted $b; $s[1] } else { [T543]::Colours($b); $b.Dispose() }; $o } else { -1 }
            Row "$m $where" ($n -eq 1) "$n colours$(if ($n -lt 0) { ': ' + $t })" } }
    # a program that keeps only the title bar of its frame, made taller: the title bar stays grey (review 4)
    foreach ($m in 'Client', 'Surface', 'RenderedClient', 'Window') { [void][T543]::SendMessageW($w.toponly, 0x8001, [IntPtr]700, [IntPtr]350); $b = [TcProbeCapture]::Surface($w.toponly); if ($b) { $b.Dispose() }
        [void][T543]::SendMessageW($w.toponly, 0x8001, [IntPtr]700, [IntPtr]640); Start-Sleep -Milliseconds 100; $b = [TcProbeCapture]::$m($w.toponly); $t = [TcProbeCapture]::Refusal
        $n = if ($b) { if ($m -eq 'Window') { $s = Stat $w.toponly $b; $s[1] } else { [T543]::Colours($b); $b.Dispose() } } else { -1 }; Row "$m title bar only, grown" ($n -eq 1) "$n colours$(if ($n -lt 0) { ': ' + $t })" }
    [void][T543]::SendMessageW($w.unpainted, 0x8005, [IntPtr]3, [IntPtr]::Zero)
    # a menu bar stays, the title bar goes
    $s = Stat $w.menu ([TcProbeCapture]::Surface($w.menu)); Row 'Surface menu bar kept' ($s -and $s[0] -gt 1 -and $s[0] -lt 300 -and $s[1] -eq 1) "frame with the menu bar $($s[0]) client $($s[1])"
    # a child control: only its area, its own colour
    $kid = [T543]::FindWindowExW($w.child, [IntPtr]::Zero, [IntPtr]::Zero, [IntPtr]::Zero)
    foreach ($m in 'Client', 'RenderedClient', 'Surface', 'Window') { $b = [TcProbeCapture]::$m($kid); $ok = $b -and $b.Width -eq 200 -and $b.Height -eq 100 -and (($b.GetPixel(5, 5).ToArgb() -band 0xFFFFFF) -eq 0xC80A1E); $t = if ($b) { "$($b.Width)x$($b.Height)"; $b.Dispose() } else { 'null' }; Row "$m child control" ([bool]$ok) $t }
    # no repaint once the window is prepared
    $b = [TcProbeCapture]::Surface($w.painted); $b.Dispose(); $n0 = [T543]::SendMessageW($w.painted, 0x8003, [IntPtr]::Zero, [IntPtr]::Zero); $b = [TcProbeCapture]::Surface($w.painted); $b.Dispose(); $n1 = [T543]::SendMessageW($w.painted, 0x8003, [IntPtr]::Zero, [IntPtr]::Zero)
    Row 'Surface asks for no repaint' ($n0 -eq $n1) "paints $n0 -> $n1"
    $b = [TcProbeCapture]::Client($w.painted); $b.Dispose(); $sw = [Diagnostics.Stopwatch]::StartNew(); for ($i = 0; $i -lt 50; $i++) { $b = [TcProbeCapture]::Client($w.painted); $b.Dispose() }; $ms = $sw.Elapsed.TotalMilliseconds / 50
    Row 'Client sampled 50 times' ($ms -lt 15) ('{0:n1} ms each' -f $ms)
    # the command line form
    $png = Join-Path $env:TEMP 'tc543_own.png'; & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot '..\..\..\tools\probe_capture.ps1') -Hwnd $w.painted -Path $png
    Row 'command line saves' ($LASTEXITCODE -eq 0 -and (Test-Path $png)) "exit $LASTEXITCODE"; Remove-Item $png -ErrorAction SilentlyContinue
    # a hung window gives no picture
    [TcProbeCapture]::TimeoutMs = 1500; [void][T543]::PostMessageW($w.hung, 0x8002, [IntPtr]12000, [IntPtr]::Zero); Start-Sleep -Milliseconds 300
    $t0 = Get-Date; $a = [TcProbeCapture]::Window($w.hung); $b = [TcProbeCapture]::Surface($w.hung); Row 'hung window refused' ($null -eq $a -and $null -eq $b) ('{0:n1} s' -f ((Get-Date) - $t0).TotalSeconds)
    Row 'hidden window refused' ($null -eq [TcProbeCapture]::Window([T543]::FindWindowW([IntPtr]::Zero, 'tc543 hidden'))) ''
    Row 'no window refused' ($null -eq [TcProbeCapture]::Window([IntPtr]0x7ffffff0)) ''
}
finally { if (-not $p.HasExited) { $p.Kill() } }
"failed rows: $script:fail, not driven: $script:nd"
exit $script:fail
