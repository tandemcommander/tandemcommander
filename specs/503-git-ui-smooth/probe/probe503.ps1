<#
.SYNOPSIS
    Feature 503 probe: is the Git Client's operation feedback smooth? Measures, on the hidden
    desktop, the repaints of the progress window while an operation runs and the visibility
    timeline of the progress window, the veil, the progress strip, the toolbar's locked look and the
    "repository changed" banner.

.DESCRIPTION
    MUST run through tools\run_on_hidden_desktop.ps1 (fix_probe_lib.ps1 refuses the user's desktop).
    Fixture under %TEMP%\tc503\fx, built with plain git and no network (as probe 461): a bare remote,
    the window's clone 'work' (origin through the ext:: transport and 461's slow_transport.py, delay /
    rate from the control file slow.ctl), the colleague's clone 'other' (also the second tab).
    GIT_CONFIG_GLOBAL = a fixture file, GIT_CONFIG_NOSYSTEM=1; the tester's saved tabs are set aside
    (Set-GcProbeEnv) and the registry key is backed up and restored (hash compared).

    Rows (each repeated -Runs times):
      SHORT   a quick pull (~0.5 s): the shown intervals of the progress window, the veil (and its
              alpha), the strip, the toolbar's locked look; a list view's height (a jump of the views)
      LONG    a pull receiving ~2 MB at a limited rate: while it runs - the progress window's height
              changes, the bar's marquee / determinate switches and its backward jumps, the phase texts
              and how long each stayed, the changes of the percent and detail texts per second, the
              repaints of the bar and the text lines (pixel markers, independent of the program) and,
              when the build has them, the window's own paint counters (TcGit.PwPaint / PwScreen)
      BANNER  a file changes while the window is not in front, then the window is activated
              (WM_ACTIVATE): how long the "repository changed" banner was shown; BANNER-TAB the same
              for a background tab switched to; BANNER-OFF with AutoRefresh off (the banner stays)
    Observed through window properties (TcGit.*), the controls by id and the frame's children by id
    (IDW_BANNER, IDW_PROGRESS, IDW_HISTORY); the veil is the frame's layered child. Pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [int]$Runs = 3,
    [string]$Only = '',
    [string]$Tag = '',
    [string]$RepoRoot = ''
)
$ErrorActionPreference = 'Stop'
[Threading.Thread]::CurrentThread.CurrentCulture = [Globalization.CultureInfo]::InvariantCulture # (ASCII numbers in the result)
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs (the probe shares its registry key)'; exit 99 }
$Repo = if ($RepoRoot) { (Resolve-Path -LiteralPath $RepoRoot).Path } else { (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path }
function Get-Sha256([string]$Path) { $sha = [System.Security.Cryptography.SHA256]::Create(); try { return [System.BitConverter]::ToString($sha.ComputeHash([System.IO.File]::ReadAllBytes($Path))) } finally { $sha.Dispose() } }
if (-not (Get-Command Get-FileHash -ErrorAction SilentlyContinue)) { function global:Get-FileHash([string]$LiteralPath) { [pscustomobject]@{ Hash = (Get-Sha256 $LiteralPath) } } }
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
$ShotDir = Join-Path $TempRoot 'tc503\shots'
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
$Relay = Join-Path $Repo 'specs\461-git-progress-autoclose\probe\slow_transport.py'
$ResultDir = if ($PSScriptRoot -and (Test-Path (Join-Path $PSScriptRoot '..\spec.md'))) { $PSScriptRoot } else { Join-Path $TempRoot 'tc503' }
$ResultFile = Join-Path $ResultDir ('result_' + (Get-Date -Format 'yyyy-MM-dd_HHmm') + $Tag + '.txt')
function Log([string]$s) { Out $s; Add-Content -LiteralPath $ResultFile -Value $s -Encoding ASCII }
Set-Content -LiteralPath $ResultFile -Value ("probe503 started " + (Get-Date -Format s) + "; exe " + $Exe + " (" + (Get-Item $Exe).LastWriteTime.ToString('s') + "); desktop " + [DeskLib098]::Name() + "; runs " + $Runs) -Encoding ASCII
$script:Table = New-Object System.Collections.ArrayList
function Rec([string]$Row, [string]$Run, [string]$Verdict, [string]$Facts) {
    Log ('ROW {0,-11} {1,-8} {2,-10} {3}' -f $Row, $Run, $Verdict, $Facts)
    [void]$script:Table.Add([pscustomobject]@{ Row = $Row; Run = $Run; Verdict = $Verdict; Facts = $Facts })
}
function Want([string]$R) { return (-not $Only) -or (($Only -split ',') -contains $R) }

if (-not ('S503' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public class Smp
{
    public double T; public long Pw; public bool PwVis; public int PwH; public int Veil; public bool VeilVis; public int VeilAlpha = -1;
    public int Strip; public bool StripVis; public int Locked; public int TbLocked = -1; public bool BannerVis; public int Stale = -1;
    public int HistH; public int Git = -1;
    public string Heading = "", Phase = "", Pct = "", Detail = ""; public int Marquee = -1; public int BarPos = -1; public bool BarVis;
    public long Paint = -1, Screen = -1;
}
public static class S503
{
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr GetPropW(IntPtr h, string name);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern bool IsWindow(IntPtr h);
    [DllImport("user32.dll")] static extern IntPtr GetDlgItem(IntPtr h, int id);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll", EntryPoint = "GetWindowLongPtrW")] static extern IntPtr GetWindowLongPtr(IntPtr h, int i);
    [DllImport("user32.dll")] static extern bool GetLayeredWindowAttributes(IntPtr h, out uint key, out byte alpha, out uint flags);
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("user32.dll", SetLastError = true, CharSet = CharSet.Unicode, EntryPoint = "SendMessageTimeoutW")] static extern IntPtr SendGetText(IntPtr h, uint msg, IntPtr w, [Out] char[] l, uint flags, uint timeout, out IntPtr result);
    [DllImport("user32.dll")] static extern IntPtr GetWindow(IntPtr h, uint cmd);
    [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr h);
    [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h, IntPtr dc);
    [DllImport("gdi32.dll")] static extern uint GetPixel(IntPtr dc, int x, int y);
    [DllImport("gdi32.dll")] static extern uint SetPixel(IntPtr dc, int x, int y, uint c);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct PE32 { public uint dwSize, cntUsage, th32ProcessID; public IntPtr th32DefaultHeapID; public uint th32ModuleID, cntThreads, th32ParentProcessID; public int pcPriClassBase; public uint dwFlags; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string szExeFile; }
    [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr CreateToolhelp32Snapshot(uint f, uint p);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern bool Process32FirstW(IntPtr h, ref PE32 e);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern bool Process32NextW(IntPtr h, ref PE32 e);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    public static int GitKids(int pid)
    {
        int n = 0;
        IntPtr s = CreateToolhelp32Snapshot(2, 0);
        if (s == new IntPtr(-1)) return -1;
        var e = new PE32(); e.dwSize = (uint)Marshal.SizeOf(typeof(PE32));
        try { if (Process32FirstW(s, ref e)) do { if (e.th32ParentProcessID == (uint)pid && string.Equals(e.szExeFile, "git.exe", StringComparison.OrdinalIgnoreCase)) n++; } while (Process32NextW(s, ref e)); }
        finally { CloseHandle(s); }
        return n;
    }
    public static long Prop(IntPtr h, string n) { return GetPropW(h, n).ToInt64(); }
    public static bool HasProp(IntPtr h, string n) { return GetPropW(h, n) != IntPtr.Zero; }
    static string Text(IntPtr h)
    {
        if (h == IntPtr.Zero) return "";
        var buf = new char[512]; IntPtr r;
        if (SendGetText(h, 0x000D, (IntPtr)512, buf, 2, 500, out r) == IntPtr.Zero) return "?";
        int n = (int)r.ToInt64(); if (n < 0) n = 0; if (n > 511) n = 511;
        return new string(buf, 0, n);
    }
    static int Height(IntPtr h) { RECT r; if (h == IntPtr.Zero || !GetWindowRect(h, out r)) return -1; return r.Bottom - r.Top; }
    // the frame's layered child (the veil) - created lazily by the program
    public static IntPtr FindVeil(IntPtr frame)
    {
        for (IntPtr c = GetWindow(frame, 5); c != IntPtr.Zero; c = GetWindow(c, 2))
            if ((GetWindowLongPtr(c, -20).ToInt64() & 0x80000) != 0) return c;
        return IntPtr.Zero;
    }
    const uint Magenta = 0x00FF00FF;
    // pixel markers: a pixel painted into a control from outside survives until the control paints it again
    public static Dictionary<int, int> Repaints = new Dictionary<int, int>();
    static Dictionary<int, IntPtr> Marked = new Dictionary<int, IntPtr>();
    static void Mark(IntPtr h) { IntPtr dc = GetDC(h); if (dc == IntPtr.Zero) return; SetPixel(dc, 1, 1, Magenta); SetPixel(dc, 2, 1, Magenta); ReleaseDC(h, dc); }
    static bool Marked1(IntPtr h) { IntPtr dc = GetDC(h); if (dc == IntPtr.Zero) return true; uint a = GetPixel(dc, 1, 1); ReleaseDC(h, dc); return a == Magenta; }
    public static void ResetMarks() { Repaints.Clear(); Marked.Clear(); }
    static void Markers(IntPtr pw, int[] ids)
    {
        foreach (int id in ids)
        {
            IntPtr c = GetDlgItem(pw, id);
            if (c == IntPtr.Zero || !IsWindowVisible(c)) continue;
            IntPtr was;
            if (!Marked.TryGetValue(id, out was) || was != c) { Marked[id] = c; Mark(c); continue; }
            if (!Marked1(c)) { int n; Repaints.TryGetValue(id, out n); Repaints[id] = n + 1; Mark(c); }
        }
    }
    // samples for 'ms' milliseconds every 'step' ms; 'texts' reads the progress window's lines and
    // counts repaints by markers (ids); stops early 'tail' ms after the run is idle again (no window,
    // no lock, no strip, no veil) when 'tail' > 0
    public static List<Smp> Run(IntPtr frame, int pid, int ms, int step, bool texts, int[] markIds, int idBanner, int idStrip, int idHistory, int tail)
    {
        var l = new List<Smp>();
        var sw = System.Diagnostics.Stopwatch.StartNew();
        IntPtr veil = IntPtr.Zero;
        bool seen = false; double idleSince = -1; long lastGit = -1000;
        int git = -1;
        while (sw.ElapsedMilliseconds < ms)
        {
            var s = new Smp();
            s.T = sw.Elapsed.TotalSeconds;
            if (!IsWindow(frame)) break;
            s.Pw = Prop(frame, "TcGit.ProgressHwnd");
            IntPtr pw = (IntPtr)s.Pw;
            s.PwVis = pw != IntPtr.Zero && IsWindowVisible(pw);
            s.PwH = s.PwVis ? Height(pw) : -1;
            s.Veil = (int)Prop(frame, "TcGit.Veil");
            if (veil == IntPtr.Zero || !IsWindow(veil)) veil = FindVeil(frame);
            s.VeilVis = veil != IntPtr.Zero && IsWindowVisible(veil);
            if (s.VeilVis) { uint k, f; byte a; if (GetLayeredWindowAttributes(veil, out k, out a, out f)) s.VeilAlpha = a; }
            s.Strip = (int)Prop(frame, "TcGit.StripKind");
            IntPtr strip = GetDlgItem(frame, idStrip);
            s.StripVis = strip != IntPtr.Zero && IsWindowVisible(strip);
            s.Locked = (int)Prop(frame, "TcGit.Locked");
            if (HasProp(frame, "TcGit.Seam503")) { s.TbLocked = (int)Prop(frame, "TcGit.TbLocked"); s.Stale = (int)Prop(frame, "TcGit.Stale"); }
            IntPtr banner = GetDlgItem(frame, idBanner);
            s.BannerVis = banner != IntPtr.Zero && IsWindowVisible(banner);
            s.HistH = Height(GetDlgItem(frame, idHistory));
            if (sw.ElapsedMilliseconds - lastGit >= 40) { git = GitKids(pid); lastGit = sw.ElapsedMilliseconds; }
            s.Git = git;
            if (texts && s.PwVis)
            {
                s.Heading = Text(GetDlgItem(pw, 4510));
                IntPtr ph = GetDlgItem(pw, 4512);
                s.Phase = ph != IntPtr.Zero && IsWindowVisible(ph) ? Text(ph) : "";
                IntPtr pc = GetDlgItem(pw, 4518);
                s.Pct = pc != IntPtr.Zero && IsWindowVisible(pc) ? Text(pc) : "";
                IntPtr de = GetDlgItem(pw, 4514);
                s.Detail = de != IntPtr.Zero && IsWindowVisible(de) ? Text(de) : "";
                IntPtr bar = GetDlgItem(pw, 4513);
                s.BarVis = bar != IntPtr.Zero && IsWindowVisible(bar);
                if (s.BarVis)
                {
                    s.Marquee = (GetWindowLongPtr(bar, -16).ToInt64() & 0x08) != 0 ? 1 : 0;
                    IntPtr r; if (SendMessageTimeoutW(bar, 0x0408, IntPtr.Zero, IntPtr.Zero, 2, 500, out r) != IntPtr.Zero) s.BarPos = (int)r.ToInt64();
                }
                if (HasProp(pw, "TcGit.PwPaint")) { s.Paint = Prop(pw, "TcGit.PwPaint"); s.Screen = Prop(pw, "TcGit.PwScreen"); }
                if (markIds != null) Markers(pw, markIds);
            }
            l.Add(s);
            bool busy = s.PwVis || s.Locked != 0 || s.StripVis || s.VeilVis || s.Git > 0 || s.TbLocked == 1;
            if (busy) { seen = true; idleSince = -1; }
            else if (seen && idleSince < 0) idleSince = s.T;
            if (tail > 0 && seen && idleSince >= 0 && (s.T - idleSince) * 1000 >= tail) break;
            System.Threading.Thread.Sleep(step);
        }
        return l;
    }
    // the intervals (start, end) during which f is true
    public static List<double[]> Spans(List<Smp> l, Func<Smp, bool> f)
    {
        var r = new List<double[]>(); double st = -1;
        foreach (var s in l) { bool v = f(s); if (v && st < 0) st = s.T; else if (!v && st >= 0) { r.Add(new[] { st, s.T }); st = -1; } }
        if (st >= 0) r.Add(new[] { st, l[l.Count - 1].T });
        return r;
    }
}
'@
}

# ---- fixture -----------------------------------------------------------------------------------
$FxRoot = $TempRoot + '\tc503\fx'
$Remote = $FxRoot + '\remote.git'
$Work = $FxRoot + '\work'
$Other = $FxRoot + '\other'
$GlobalCfg = $FxRoot + '\global.gitconfig'
$Ctl = $FxRoot + '\slow.ctl'
$Enc = New-Object Text.UTF8Encoding($false)
function G([string]$Dir, [string[]]$a) {
    $ErrorActionPreference = 'Continue'
    $out = & git.exe -C $Dir @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " in $Dir failed: " + ($out -join ' ')) }
    return (($out | ForEach-Object { "$_" }) -join "`n")
}
$script:Seq = 0
function Other-Push([string]$What, [int]$BigFiles = 0) {
    G $Other @('fetch', '-q', 'origin') | Out-Null
    G $Other @('checkout', '-q', '-B', 'main', 'origin/main') | Out-Null
    $script:Seq++
    [IO.File]::WriteAllText("$Other\change_$($script:Seq).txt", "$What`n", $Enc)
    if ($BigFiles -gt 0) {
        $rnd = New-Object Random ($script:Seq * 7919)
        foreach ($i in 1..$BigFiles) { $b = New-Object byte[] 6144; $rnd.NextBytes($b); [IO.File]::WriteAllBytes(("{0}\big_{1}_{2:D3}.bin" -f $Other, $script:Seq, $i), $b) }
    }
    G $Other @('add', '-A') | Out-Null
    G $Other @('commit', '-q', '-m', $What) | Out-Null
    G $Other @('push', '-q', 'origin', 'main') | Out-Null
}
function Slow([int]$DelayMs, [int]$Rate) { [IO.File]::WriteAllText($Ctl, "$DelayMs $Rate", (New-Object Text.ASCIIEncoding)) }
function Make-Fixture {
    if (Test-Path -LiteralPath $FxRoot) { Remove-Item -LiteralPath $FxRoot -Recurse -Force }
    [void][IO.Directory]::CreateDirectory($FxRoot)
    $py = (Get-Command python.exe | Where-Object { $_.Source -notlike '*WindowsApps*' } | Select-Object -First 1).Source
    $relay = $Relay -replace '\\', '/'
    $script:SlowUrl = 'ext::' + (($py -replace '\\', '/') -replace ' ', '% ') + ' ' + ($relay -replace ' ', '% ') + ' %S ' + (($Remote -replace '\\', '/') -replace ' ', '% ')
    $cfg = "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n[protocol `"ext`"]`n`tallow = always`n[advice]`n`tdetachedHead = false`n[pull]`n`trebase = false`n"
    [IO.File]::WriteAllText($GlobalCfg, $cfg, $Enc)
    if ($env:GIT_CONFIG_GLOBAL -ne $GlobalCfg) { throw 'the fixture Git configuration is not in effect' }
    Slow 0 10000000
    G $FxRoot @('init', '-q', '--bare', $Remote) | Out-Null
    G $FxRoot @('clone', '-q', $Remote, $Work) | Out-Null
    foreach ($i in 1..20) { [IO.File]::WriteAllText(("{0}\data_{1:D3}.txt" -f $Work, $i), "data $i`n", $Enc) }
    G $Work @('add', '-A') | Out-Null
    G $Work @('commit', '-q', '-m', 'Data') | Out-Null
    G $Work @('push', '-q', '-u', 'origin', 'main') | Out-Null
    G $FxRoot @('clone', '-q', $Remote, $Other) | Out-Null
    G $Work @('remote', 'set-url', 'origin', $script:SlowUrl) | Out-Null
    G $Work @('fetch', '-q', 'origin') | Out-Null
    # the Python of the relay: the environment the program inherits
    $env:TC451_SLOW_CTL = $Ctl
}

# ---- window helpers ----------------------------------------------------------------------------
function Wait-Until([scriptblock]$Cond, [double]$Seconds = 10) { $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (& $Cond) { return $true }; Start-Sleep -Milliseconds 50 }; return [bool](& $Cond) }
function Busy([IntPtr]$F) { return [Tc449]::Prop($F, 'TcGit.Busy') -ne 0 }
function Idle([IntPtr]$F, [int]$Seconds = 40) { Start-Sleep -Milliseconds 300; [void](Wait-Until { -not (Busy $F) } $Seconds); Start-Sleep -Milliseconds 300 }
$FixtureTabs = @('work', 'other')
function Guard { $t = [Drv098f]::Txt($frame); foreach ($n in $FixtureTabs) { if ($t -like ($n + ' *')) { return } }; throw ("SAFETY: the active tab is not a fixture repository ('" + $t + "')") }
function GuardWork { $t = [Drv098f]::Txt($frame); if ($t -notlike 'work *') { throw ("SAFETY: expected the work tab, active '" + $t + "'") } }
function Refresh-Wait { Guard; Post-Cmd $frame (Cid 'CM_REFRESH'); Idle $frame; Start-Sleep -Milliseconds 300 }
function Back-To-Work { for ($i = 0; $i -lt 3 -and ([Drv098f]::Txt($frame)) -notlike 'work *'; $i++) { Post-Cmd $frame (Cid 'CM_NEXTTAB'); Start-Sleep -Milliseconds 700 }; GuardWork }
function KidAny([IntPtr]$P, [int]$CtlId) { foreach ($c in [Drv098f]::Kids($P)) { if ([Drv098f]::GetDlgCtrlID($c) -eq $CtlId) { return $c } }; return [IntPtr]::Zero }
function Find-Button([IntPtr]$W, [string]$Like) { foreach ($c in [Drv098f]::Kids($W)) { if ([Drv098f]::Cls($c) -eq 'Button' -and ([Drv098f]::Txt($c) -replace '&', '') -like $Like) { return $c } }; return [IntPtr]::Zero }
function Press([IntPtr]$W, [int]$B) { Post-Cmd $W $B; [void](Wait-Until { -not [Drv098f]::IsWindow($W) } 5) }
function Clean-Up {
    $h = [IntPtr][Tc449]::Prop($frame, 'TcGit.ProgressHwnd')
    if ($h -ne [IntPtr]::Zero -and [Drv098f]::IsWindowVisible($h)) { $c = Kid $h 4545; if ($c -ne [IntPtr]::Zero) { Click $c; Start-Sleep -Milliseconds 400 } }
    foreach ($t in @(Get-Tops $script:id)) { if ([Drv098f]::Cls($t) -eq '#32770' -and [Tc449]::Prop($t, 'TcGit.Progress') -eq 0) { Log ('   leftover box closed: ' + (Tail (WinDesc $t) 200)); Post-Cmd $t 2; Start-Sleep -Milliseconds 300 } }
    Idle $frame
}
function Start-Pull {
    GuardWork
    $known = Get-Tops $script:id
    Post-Cmd $frame (Cid 'CM_PULL')
    $w = Wait-NewWin $script:id $known 6
    if ($w -eq [IntPtr]::Zero) { return $false }
    Post-Cmd $w 1
    return $true
}
function F3([double]$v) { return ('{0:N3}' -f $v) }
function SpanText($spans) { if (-not $spans -or $spans.Count -eq 0) { return 'none' }; $o = @(); for ($i = 0; $i -lt $spans.Count; $i++) { $a = $spans[$i]; $o += ('{0:N2}-{1:N2} ({2:N0} ms)' -f $a[0], $a[1], (($a[1] - $a[0]) * 1000)) }; return ($o -join ', ') }
function Shortest($spans) { if (-not $spans -or $spans.Count -eq 0) { return -1 }; $m = 1e9; for ($i = 0; $i -lt $spans.Count; $i++) { $a = $spans[$i]; $m = [Math]::Min($m, ($a[1] - $a[0]) * 1000) }; return $m }
$IdBanner = Cid 'IDW_BANNER'; $IdStrip = Cid 'IDW_PROGRESS'; $IdHistory = Cid 'IDW_HISTORY'

# ---- rows ----------------------------------------------------------------------------------------
# the minimum time an element must stay once shown to be readable (spec 503 FR: no flash)
$MinShownMs = 900
function Set-Origin([string]$Url) { G $Work @('remote', 'set-url', 'origin', $Url) | Out-Null }
function Row-Short([int]$n, [string]$Mode) {
    # fast: origin is the bare repository's path (no relay: ~0.3 - 0.6 s); relay: the slow relay with 100 ms
    if ($Mode -eq 'fast') { Set-Origin $Remote } else { Set-Origin $script:SlowUrl; Slow 100 10000000 }
    Other-Push "SHORT $n $Mode"; Refresh-Wait
    if (-not (Start-Pull)) { Rec 'SHORT' "run $n" 'FAIL' 'no Pull dialog'; return }
    $l = [S503]::Run($frame, $script:id, 8000, 5, $false, $null, $IdBanner, $IdStrip, $IdHistory, 1500)
    $win = [S503]::Spans($l, [Func[Smp, bool]] { param($s) $s.PwVis })
    $veil = [S503]::Spans($l, [Func[Smp, bool]] { param($s) $s.VeilVis })
    $strip = [S503]::Spans($l, [Func[Smp, bool]] { param($s) $s.StripVis })
    $seam = @($l | Where-Object { $_.TbLocked -ge 0 }).Count -gt 0
    # (assigned in the branches: an if statement's output is unrolled - probe fix 1)
    if ($seam) { $tb = [S503]::Spans($l, [Func[Smp, bool]] { param($s) $s.TbLocked -eq 1 }) } else { $tb = [S503]::Spans($l, [Func[Smp, bool]] { param($s) $s.Locked -ne 0 }) }
    $lock = [S503]::Spans($l, [Func[Smp, bool]] { param($s) $s.Locked -ne 0 })
    $git = [S503]::Spans($l, [Func[Smp, bool]] { param($s) $s.Git -gt 0 })
    $alphas = @($l | Where-Object { $_.VeilVis -and $_.VeilAlpha -ge 0 } | ForEach-Object { $_.VeilAlpha } | Select-Object -Unique)
    $hh = @($l | ForEach-Object { $_.HistH } | Where-Object { $_ -gt 0 } | Select-Object -Unique)
    $flash = @()
    foreach ($k in @(@('window', $win), @('veil', $veil), @('strip', $strip), @('toolbar', $tb))) { $m = Shortest $k[1]; if ($m -ge 0 -and $m -lt $MinShownMs) { $flash += ('{0} {1:N0} ms' -f $k[0], $m) } }
    $opMs = if ($lock.Count) { ($lock[0][1] - $lock[0][0]) * 1000 } else { -1 }
    $lastHead = ''
    $pwEnd = [IntPtr][Tc449]::Prop($frame, 'TcGit.ProgressHwnd'); if ($pwEnd -ne [IntPtr]::Zero) { $lastHead = 'KEPT WINDOW: ' + (Esc ([Drv098f]::GetText((KidAny $pwEnd 4510), 2000))) + '; ' }
    $facts = $lastHead + ('operation (lock) {0:N0} ms; window {1}; veil {2} (alphas {3}); strip {4}; toolbar locked look {5}{6}; list heights [{7}]; git {8}; samples {9}' -f $opMs, (SpanText $win), (SpanText $veil), ($alphas -join ','), (SpanText $strip), (SpanText $tb), $(if ($seam) { '' } else { ' (= lock, no seam)' }), ($hh -join ','), (SpanText $git), $l.Count)
    if ($flash.Count) { $facts += '; SHOWN SHORTER THAN ' + $MinShownMs + ' MS: ' + ($flash -join ', ') }
    if ($hh.Count -gt 1) { $facts += '; THE VIEWS JUMPED' }
    Set-Origin $script:SlowUrl
    Rec 'SHORT' ("{0} run {1}" -f $Mode, $n) (V ($flash.Count -eq 0 -and $hh.Count -le 1)) $facts
    Clean-Up
}
# SHOT (only with -Only SHOT): the window as the screen shows it while it runs and while a quick
# success stays its minimum second - every text control must have painted its text (more than one
# colour in its rectangle), the shots go into the result folder for a person
function Ink([string]$File, [IntPtr]$Win, [IntPtr]$Ctl) {
    if ($Ctl -eq [IntPtr]::Zero -or -not [Drv098f]::IsWindowVisible($Ctl)) { return -1 }
    $wr = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($Win, [ref]$wr)
    $cr = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($Ctl, [ref]$cr)
    Add-Type -AssemblyName System.Drawing
    $bmp = [Drawing.Bitmap]::FromFile($File)
    try {
        $set = @{}
        for ($y = $cr.Top - $wr.Top; $y -lt $cr.Bottom - $wr.Top; $y++) {
            for ($x = $cr.Left - $wr.Left; $x -lt $cr.Right - $wr.Left; $x++) {
                if ($x -ge 0 -and $y -ge 0 -and $x -lt $bmp.Width -and $y -lt $bmp.Height) { $set[$bmp.GetPixel($x, $y).ToArgb()] = 1 }
            }
        }
        return $set.Count
    } finally { $bmp.Dispose() }
}
# (503 review 1) the bar in a shot is full: its fill at 10 % and at 90 % of its width is the same colour
function BarFull([string]$File, [IntPtr]$Win, [IntPtr]$Ctl) {
    if ($Ctl -eq [IntPtr]::Zero) { return $false }
    $wr = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($Win, [ref]$wr)
    $cr = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($Ctl, [ref]$cr)
    Add-Type -AssemblyName System.Drawing
    $bmp = [Drawing.Bitmap]::FromFile($File)
    try {
        $y = [int](($cr.Top + $cr.Bottom) / 2) - $wr.Top
        $w = $cr.Right - $cr.Left
        $a = $bmp.GetPixel($cr.Left - $wr.Left + [int]($w * 0.1), $y).ToArgb()
        $b = $bmp.GetPixel($cr.Left - $wr.Left + [int]($w * 0.9), $y).ToArgb()
        return ($a -eq $b)
    } finally { $bmp.Dispose() }
}
function Row-Shot {
    Set-Origin $script:SlowUrl
    Other-Push 'SHOT' 320; Refresh-Wait; Slow 700 400000
    if (-not (Start-Pull)) { Rec 'SHOT' 'running' 'FAIL' 'no Pull dialog'; return }
    $script:pwS = [IntPtr]::Zero
    $seen = Wait-Until { $script:pwS = [IntPtr][Tc449]::Prop($frame, 'TcGit.ProgressHwnd'); $script:pwS -ne [IntPtr]::Zero -and ([Drv098f]::GetText((KidAny $script:pwS 4518), 100)) -like '*%*' } 25
    if (-not $seen) { Rec 'SHOT' 'running' 'FAIL' 'no running window with a percent'; Clean-Up; return }
    Start-Sleep -Milliseconds 600
    $f = Join-Path $ResultDir 'shot_running.png'
    $e = [Tc449]::Shot($script:pwS, $f)
    $ink = @{}
    foreach ($k in @(@('heading', 4510), @('sub', 4511), @('step1', 4520), @('step2', 4521), @('phase', 4512), @('percent', 4518), @('bar', 4513), @('detail', 4514), @('elapsed', 4515))) { $ink[$k[0]] = Ink $f $script:pwS (KidAny $script:pwS $k[1]) }
    $bad = @($ink.Keys | Where-Object { $ink[$_] -eq 0 -or $ink[$_] -eq 1 })
    $txt = (($ink.Keys | Sort-Object | ForEach-Object { "$_=$($ink[$_])" }) -join ' ')
    Rec 'SHOT' 'running' (V ($e -eq '' -and $bad.Count -eq 0)) ("colours per control (-1 hidden): $txt; shot $f $e" + $(if ($bad.Count) { '; NO INK: ' + ($bad -join ',') } else { '' }))
    [void](Wait-Until { [Tc449]::Prop($frame, 'TcGit.Locked') -eq 0 -and [Tc449]::Prop($frame, 'TcGit.ProgressHwnd') -eq 0 } 40)
    Clean-Up
    # a quick success: the window staying its second, disabled, "finished"
    Set-Origin $Remote
    Other-Push 'SHOT quick'; Refresh-Wait
    if (-not (Start-Pull)) { Rec 'SHOT' 'linger' 'FAIL' 'no Pull dialog'; Set-Origin $script:SlowUrl; return }
    $script:pwL = [IntPtr]::Zero
    $seen = Wait-Until { $script:pwL = [IntPtr][Tc449]::Prop($frame, 'TcGit.ProgressHwnd'); $script:pwL -ne [IntPtr]::Zero -and [Tc449]::Prop($frame, 'TcGit.Locked') -eq 0 -and [Drv098f]::IsWindowVisible($script:pwL) } 10
    if (-not $seen) { Rec 'SHOT' 'linger' 'FAIL' 'no window staying after the end'; Set-Origin $script:SlowUrl; Clean-Up; return }
    # (503 review 1: the shot right at the unlock could precede the window's repaint - wait for the
    # "finished" text, give the paint 120 ms, and check the pixels too: the bar full)
    [void](Wait-Until { ([Drv098f]::GetText((KidAny $script:pwL 4510), 200)) -like '*finished*' } 2)
    Start-Sleep -Milliseconds 120
    $stillThere = [Drv098f]::IsWindowVisible($script:pwL)
    $f2 = Join-Path $ResultDir 'shot_linger.png'
    $e2 = [Tc449]::Shot($script:pwL, $f2)
    $head = [Drv098f]::GetText((KidAny $script:pwL 4510), 200)
    $enabled = [Drv098f]::IsWindowEnabled($script:pwL)
    $btnOut = [Drv098f]::IsWindowEnabled((KidAny $script:pwL 4540))
    $hi = Ink $f2 $script:pwL (KidAny $script:pwL 4510)
    $full = BarFull $f2 $script:pwL (KidAny $script:pwL 4513)
    Rec 'SHOT' 'linger' (V ($stillThere -and $e2 -eq '' -and $head -like '*finished*' -and -not $enabled -and -not $btnOut -and $hi -gt 1 -and $full)) ("visible after 120 ms $stillThere; heading '$(Esc $head)'; enabled $enabled; Show Output button enabled $btnOut; heading colours $hi; bar full in the shot $full; shot $f2 $e2")
    Set-Origin $script:SlowUrl
    Clean-Up
}
function Row-Long([int]$n) {
    Set-Origin $script:SlowUrl
    Other-Push "LONG $n" 320; Refresh-Wait; Slow 700 400000
    [S503]::ResetMarks()
    if (-not (Start-Pull)) { Rec 'LONG' "run $n" 'FAIL' 'no Pull dialog'; return }
    $l = [S503]::Run($frame, $script:id, 40000, 10, $true, [int[]]@(4513, 4512, 4518, 4514, 4515), $IdBanner, $IdStrip, $IdHistory, 1500)
    $run = @($l | Where-Object { $_.PwVis -and $_.Heading -like '*...' })
    if ($run.Count -lt 10) { Rec 'LONG' "run $n" 'FAIL' ("the running window was seen in {0} samples only" -f $run.Count); Clean-Up; return }
    $dur = $run[$run.Count - 1].T - $run[0].T
    $heights = @($run | ForEach-Object { $_.PwH } | Select-Object -Unique)
    # height changes while running (back and forth)
    $hch = 0; for ($i = 1; $i -lt $run.Count; $i++) { if ($run[$i].PwH -ne $run[$i - 1].PwH) { $hch++ } }
    # the bar: mode switches and backward jumps
    $bars = @($run | Where-Object { $_.Marquee -ge 0 })
    $msw = 0; $back = 0; $backMax = 0; $modes = ''
    for ($i = 1; $i -lt $bars.Count; $i++) {
        if ($bars[$i].Marquee -ne $bars[$i - 1].Marquee) { $msw++ }
        if ($bars[$i].Marquee -eq 0 -and $bars[$i - 1].Marquee -eq 0 -and $bars[$i].BarPos -lt $bars[$i - 1].BarPos) { $back++; $backMax = [Math]::Max($backMax, $bars[$i - 1].BarPos - $bars[$i].BarPos) }
    }
    # the phase texts and how long each stayed
    $ph = New-Object Collections.Generic.List[object]
    foreach ($s in $run) { if ($ph.Count -eq 0 -or $ph[$ph.Count - 1].Text -ne $s.Phase) { $ph.Add([pscustomobject]@{ Text = $s.Phase; From = $s.T; To = $s.T }) } else { $ph[$ph.Count - 1].To = $s.T } }
    $inner = @(); if ($ph.Count -gt 2) { $inner = @($ph[1..($ph.Count - 2)]) }
    $shortPh = @($inner | Where-Object { ($_.To - $_.From) * 1000 -lt 600 })
    $phList = (($ph | Select-Object -First 14 | ForEach-Object { '{0} {1:N0}ms' -f (Esc $_.Text), (($_.To - $_.From) * 1000) }) -join ' / ')
    $pctCh = 0; $detCh = 0
    for ($i = 1; $i -lt $run.Count; $i++) { if ($run[$i].Pct -ne $run[$i - 1].Pct) { $pctCh++ }; if ($run[$i].Detail -ne $run[$i - 1].Detail) { $detCh++ } }
    $pctRate = $pctCh / [Math]::Max(0.1, $dur); $detRate = $detCh / [Math]::Max(0.1, $dur)
    $rep = [S503]::Repaints
    $repText = ((@(4513, 4512, 4518, 4514, 4515) | ForEach-Object { $c = 0; [void]$rep.TryGetValue($_, [ref]$c); '{0}={1:N1}/s' -f @{ 4513 = 'bar'; 4512 = 'phase'; 4518 = 'percent'; 4514 = 'detail'; 4515 = 'elapsed' }[$_], ($c / [Math]::Max(0.1, $dur)) }) -join ' ')
    $pp = @($run | Where-Object { $_.Paint -ge 0 })
    $paintText = if ($pp.Count -ge 2) { $dp = $pp[$pp.Count - 1].Paint - $pp[0].Paint; $ds = $pp[$pp.Count - 1].Screen - $pp[0].Screen; $dt = [Math]::Max(0.1, $pp[$pp.Count - 1].T - $pp[0].T); ('paints {0:N1}/s, straight to the screen {1:N1}/s' -f ($dp / $dt), ($ds / $dt)) } else { 'no paint counters in this build' }
    $screenRate = if ($pp.Count -ge 2) { ($pp[$pp.Count - 1].Screen - $pp[0].Screen) / [Math]::Max(0.1, $pp[$pp.Count - 1].T - $pp[0].T) } else { -1 }
    $bad = @()
    if ($hch -gt 0) { $bad += "height changed $hch times" }
    if ($msw -gt 2) { $bad += "bar mode switched $msw times" }
    if ($back -gt 0) { $bad += "bar jumped back $back times (max $backMax)" }
    if ($shortPh.Count -gt 0) { $bad += ("{0} phase texts shown < 600 ms" -f $shortPh.Count) }
    if ($pctRate -gt 4.5) { $bad += ('percent text {0:N1} changes/s' -f $pctRate) }
    if ($detRate -gt 4.5) { $bad += ('detail text {0:N1} changes/s' -f $detRate) }
    if ($screenRate -gt 0.5) { $bad += ('{0:N1} paints/s straight to the screen' -f $screenRate) }
    if ($screenRate -lt 0) { $bad += 'no paint counters' }
    $facts = ('running {0:N1} s ({1} samples); heights [{2}] changes {3}; bar mode switches {4}, backward jumps {5} (max {6}); phases: {7}; percent text {8:N1}/s, detail text {9:N1}/s; marker repaints {10}; {11}' -f $dur, $run.Count, ($heights -join ','), $hch, $msw, $back, $backMax, $phList, $pctRate, $detRate, $repText, $paintText)
    if ($bad.Count) { $facts += '; NOT SMOOTH: ' + ($bad -join ', ') }
    Rec 'LONG' "run $n" (V ($bad.Count -eq 0)) $facts
    Clean-Up
}
function Banner-Measure([string]$Label, [scriptblock]$Change, [scriptblock]$Activate, [bool]$ExpectBanner) {
    & $Change
    # the change is seen (the watcher) - up to 4 s; then the window is activated
    $l1 = [S503]::Run($frame, $script:id, 4000, 10, $false, $null, $IdBanner, $IdStrip, $IdHistory, 0)
    $seenB = @($l1 | Where-Object { $_.BannerVis }).Count -gt 0
    $seenS = @($l1 | Where-Object { $_.Stale -eq 1 }).Count -gt 0
    & $Activate
    $l2 = [S503]::Run($frame, $script:id, 4000, 5, $false, $null, $IdBanner, $IdStrip, $IdHistory, 0)
    $b2 = [S503]::Spans($l2, [Func[Smp, bool]] { param($s) $s.BannerVis })
    $hh = @(@($l1) + @($l2) | ForEach-Object { $_.HistH } | Where-Object { $_ -gt 0 } | Select-Object -Unique)
    $stale2 = @($l2 | Where-Object { $_.Stale -ge 0 } | Select-Object -Last 1)
    $facts = ('before the activation: banner seen {0}, stale seam {1}; after the activation: banner {2}; stale at the end {3}; list heights [{4}]' -f $seenB, $(if (@($l1 | Where-Object { $_.Stale -ge 0 }).Count) { $seenS } else { 'n/a' }), (SpanText $b2), $(if ($stale2.Count) { $stale2[0].Stale } else { 'n/a' }), ($hh -join ','))
    if ($ExpectBanner) {
        $ok = $seenB -and @($l2 | Select-Object -Last 1)[0].BannerVis
        Rec $Label $script:RunLabel (V $ok) ($facts + '; expected: the banner shown and kept (AutoRefresh off)')
    }
    else {
        $any = $seenB -or $b2.Count -gt 0
        $ok = (-not $any) -and ($hh.Count -le 1)
        if ($any) { $facts += '; THE BANNER FLASHED' }
        if ($hh.Count -gt 1) { $facts += '; THE VIEWS JUMPED' }
        Rec $Label $script:RunLabel (V $ok) $facts
    }
}

# ---- session -------------------------------------------------------------------------------------
$GcKey = "$RegKey\Settings\Plugins Configuration\GITCLIENT"
function Start-Session([hashtable]$Opts) {
    Set-Config
    Set-GcProbeEnv
    $hex = -join ([Text.Encoding]::UTF8.GetBytes($Other + "`n") | ForEach-Object { $_.ToString('X2') })
    & reg.exe add $GcKey /v 'OpenTabs' /t REG_BINARY /d $hex /f | Out-Null
    foreach ($k in $Opts.Keys) { & reg.exe add "$GcKey\Options" /v $k /t REG_DWORD /d $Opts[$k] /f | Out-Null }
    $script:StartDir = $Work
    $script:id = Start-Tc $Work
    Start-Sleep -Milliseconds 1200
    [void](Open-GitFromPanel $script:id (Get-LeftList $script:id))
    $trusted = @(); $tsw = [Diagnostics.Stopwatch]::StartNew()
    while ($tsw.Elapsed.TotalSeconds -lt 12) {
        foreach ($h in @(Get-Tops $script:id)) { if ($trusted -contains $h) { continue }; if ((Find-Button $h 'Trust and Open') -ne [IntPtr]::Zero) { $trusted += $h; Press $h 100 } }
        $gf = Get-GitFrame $script:id
        if ($gf -ne [IntPtr]::Zero -and [int][Tc449]::Prop($gf, 'TcGit.Tabs') -ge 2) { break }
        Start-Sleep -Milliseconds 200
    }
    $script:frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $script:id; $script:frame -ne [IntPtr]::Zero } 15)
    if ($script:frame -eq [IntPtr]::Zero) { throw 'no Git window' }
    [void](Wait-Until { [Tc449]::Prop($script:frame, 'TcGit.HistoryRows') -gt 0 } 15)
    [void][Tc449]::ShowWindow($script:frame, 9); [Tc449]::Size($script:frame, 1280, 800)
    Idle $script:frame
    Start-Sleep -Milliseconds 800
    Log ("SESSION: pid {0}; Git window '{1}'; tabs {2}; seam503 {3}; options {4}" -f $script:id, (Esc ([Drv098f]::Txt($script:frame))), [Tc449]::Prop($script:frame, 'TcGit.Tabs'), [S503]::HasProp($script:frame, 'TcGit.Seam503'), (($Opts.Keys | ForEach-Object { "$_=$($Opts[$_])" }) -join ' '))
    Back-To-Work
}
function End-Session {
    if (-not $script:id -or -not (Test-Alive $script:id)) { return }
    [void][Drv098f]::PostMessageW($script:frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not [Drv098f]::IsWindow($script:frame) } 10)
    [void][Drv098f]::PostMessageW((Get-Main $script:id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not (Test-Alive $script:id) } 20)
    if (Test-Alive $script:id) { Rec 'EXIT' '-' 'FAIL' ('still running: ' + (Tail ((@(Get-Tops $script:id | ForEach-Object { WinDesc $_ })) -join ' || ') 300)); Kill-Mine $script:id }
    else { Rec 'EXIT' '-' (V ((ExitCodeOf $script:id) -eq '0x00000000')) ('exit code ' + (ExitCodeOf $script:id)) }
}

$regFile = Join-Path $env:TEMP ('tc503_backup.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    $env:GIT_CONFIG_NOSYSTEM = '1'
    Make-Fixture
    Start-Session @{ AutoRefresh = 1; BackgroundFetch = 0 }
    if ($Only -and (Want 'SHOT')) { Row-Shot }
    for ($n = 1; $n -le $Runs; $n++) {
        $script:RunLabel = "run $n"
        if (Want 'SHORT') { Row-Short $n 'fast'; Row-Short $n 'relay' }
        if (Want 'LONG') { Row-Long $n }
        if (Want 'BANNER') {
            GuardWork
            Banner-Measure 'BANNER' { [IO.File]::WriteAllText("$Work\touched_$n.txt", "x`n", $Enc) } { [void][Drv098f]::PostMessageW($frame, 0x0006, [IntPtr]1, [IntPtr]::Zero) } $false
            Idle $frame
        }
        if (Want 'BANNER-TAB') {
            GuardWork
            Banner-Measure 'BANNER-TAB' { [IO.File]::WriteAllText("$Other\touched_other_$n.txt", "x`n", $Enc) } { Post-Cmd $frame (Cid 'CM_NEXTTAB') } $false
            Idle $frame; Back-To-Work
        }
    }
    End-Session
    if (Want 'BANNER-OFF') {
        Start-Session @{ AutoRefresh = 0; BackgroundFetch = 0 }
        $script:RunLabel = 'run 1'
        Banner-Measure 'BANNER-OFF' { [IO.File]::WriteAllText("$Work\touched_off.txt", "x`n", $Enc) } { [void][Drv098f]::PostMessageW($frame, 0x0006, [IntPtr]1, [IntPtr]::Zero) } $true
        End-Session
    }
}
catch { Log ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage) ; Rec 'PROBE' '-' 'FAIL' $_.Exception.Message }
finally {
    $env:GIT_CONFIG_GLOBAL = $oldGlobal
    $env:GIT_CONFIG_NOSYSTEM = $null
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Mine $p } }
    if (Restore-Reg $regFile $existed) { Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue; Log 'Registry: restored identical' }
    else { Log "Registry: NOT restored identical - the backup is kept: $regFile" }
}
$fails = @($script:Table | Where-Object { $_.Verdict -eq 'FAIL' }).Count
Log ("SUMMARY: {0} rows, {1} PASS, {2} FAIL" -f $script:Table.Count, @($script:Table | Where-Object { $_.Verdict -eq 'PASS' }).Count, $fails)
exit $fails
