# Feature 448 probe: does the window jump at start-up because the panel tab strips appear late?
#
# Records every window event of the started program (WinEvent hook, out of context: create, show,
# hide, location change) in the order Windows queues them - the order is exact, the rectangles are
# read when the probe handles the event (normally at once; informational). For each start it reports:
#   - main shown at #n: the first EVENT_OBJECT_SHOW of the main window (the first visible state);
#   - strips: the event numbers at which each panel's tab strip (child id 958) was created and shown
#     (a child made visible while the main window is still hidden raises no show event);
#   - layout after show: location changes of the panels' directory lines (952), tab strips (958),
#     list boxes and the panels themselves after the main window was shown (a jump moves them).
# Verdict of a start (tabs on): both strips created before the main window was shown (and not shown
# only after it), both visible at the end, and no directory line or panel child moved its top after
# the main window was shown. Tabs off: no strip at any moment and no such move. A maximize started after the show (shortcut "maximized") changes widths, not tops.
#
# MUST run through tools\run_on_hidden_desktop.ps1. The registry key is exported first, restored and
# verified (hash) at the end. Pure ASCII.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$OutFile,
    [int]$Repeat = 10,
    [string]$Only = ''
)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')

if (-not ('Ev448' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
public static class Ev448
{
    public delegate void WinEventProc(IntPtr hook, uint ev, IntPtr hwnd, int idObject, int idChild, uint thread, uint time);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int left, top, right, bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int x, y; }
    [StructLayout(LayoutKind.Sequential)] public struct MSG { public IntPtr hwnd; public uint message; public IntPtr wParam, lParam; public uint time; public POINT pt; }
    [DllImport("user32.dll")] static extern IntPtr SetWinEventHook(uint min, uint max, IntPtr mod, WinEventProc cb, uint pid, uint tid, uint flags);
    [DllImport("user32.dll")] static extern bool UnhookWinEvent(IntPtr h);
    [DllImport("user32.dll")] static extern int GetMessageW(out MSG m, IntPtr h, uint a, uint b);
    [DllImport("user32.dll")] static extern bool TranslateMessage(ref MSG m);
    [DllImport("user32.dll")] static extern IntPtr DispatchMessageW(ref MSG m);
    [DllImport("user32.dll")] static extern bool PostThreadMessageW(uint tid, uint msg, IntPtr w, IntPtr l);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] static extern int GetDlgCtrlID(IntPtr h);
    [DllImport("user32.dll")] static extern IntPtr GetParent(IntPtr h);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr h, ref POINT p);

    public class E
    {
        public int Seq; public uint Ev; public long H; public uint Pid; public string Cls; public int Id; public long Parent;
        public bool Vis; public int L, T, W, Hgt;
    }
    static readonly List<E> events = new List<E>();
    static readonly object gate = new object();
    static WinEventProc keep;
    static uint hookTid;
    static Thread th;
    static int seq;

    public static void Start()
    {
        lock (gate) { events.Clear(); seq = 0; }
        var ready = new ManualResetEvent(false);
        th = new Thread(() =>
        {
            hookTid = GetCurrentThreadId();
            keep = Cb;
            // 0x8000 CREATE .. 0x800B LOCATIONCHANGE; WINEVENT_OUTOFCONTEXT (0) | WINEVENT_SKIPOWNPROCESS (2)
            IntPtr h = SetWinEventHook(0x8000, 0x800B, IntPtr.Zero, keep, 0, 0, 2);
            ready.Set();
            MSG m;
            while (GetMessageW(out m, IntPtr.Zero, 0, 0) > 0) { TranslateMessage(ref m); DispatchMessageW(ref m); }
            UnhookWinEvent(h);
        });
        th.IsBackground = true;
        th.Start();
        ready.WaitOne();
    }
    public static void Stop()
    {
        PostThreadMessageW(hookTid, 0x0012, IntPtr.Zero, IntPtr.Zero);
        th.Join(5000);
    }
    public static E[] Take(uint pid)
    {
        lock (gate) { return events.FindAll(e => e.Pid == pid).ToArray(); }
    }
    static void Cb(IntPtr hook, uint ev, IntPtr hwnd, int idObject, int idChild, uint thread, uint time)
    {
        if (idObject != 0 || idChild != 0 || hwnd == IntPtr.Zero) return;
        if (ev != 0x8000 && ev != 0x8002 && ev != 0x8003 && ev != 0x800B) return;
        uint pid; GetWindowThreadProcessId(hwnd, out pid);
        var e = new E();
        e.Ev = ev; e.H = hwnd.ToInt64(); e.Pid = pid;
        var sb = new StringBuilder(128); GetClassNameW(hwnd, sb, 128); e.Cls = sb.ToString();
        e.Id = GetDlgCtrlID(hwnd);
        IntPtr p = GetParent(hwnd); e.Parent = p.ToInt64();
        e.Vis = IsWindowVisible(hwnd);
        RECT r; GetWindowRect(hwnd, out r);
        POINT o = new POINT(); if (p != IntPtr.Zero) ClientToScreen(p, ref o);
        e.L = r.left - o.x; e.T = r.top - o.y; e.W = r.right - r.left; e.Hgt = r.bottom - r.top;
        lock (gate) { e.Seq = ++seq; events.Add(e); }
    }
}
'@
}

$Root = $TempRoot + '\tc448'
$CfgKey = "$RegKey\Settings\Configuration"
$LeftKey = "$RegKey\Settings\Left Panel"
$RightKey = "$RegKey\Settings\Right Panel"
$WinKey = "$RegKey\Settings\Window"
$StripId = 958; $DirLineId = 952
$EvName = @{ 0x8000 = 'create'; 0x8002 = 'show'; 0x8003 = 'hide'; 0x800B = 'move' }

function D([string]$name) { return ($Root + '\' + $name) }
function RegSz([string]$key, [string]$name, [string]$val) { & reg.exe add $key /v $name /t REG_SZ /d $val /f | Out-Null }
function RegDw([string]$key, [string]$name, [int]$val) { & reg.exe add $key /v $name /t REG_DWORD /d $val /f | Out-Null }
function RegDelKey([string]$key) { & cmd.exe /c "reg delete `"$key`" /f >nul 2>&1" }

# the panel's tabs: paths, the active index; the legacy Path value is the active tab's location
function Seed-Tabs([string]$key, [string[]]$paths, [int]$active) {
    RegDelKey "$key\Tabs"
    if ($paths.Count -gt 1 -or $active -ge 0) {
        for ($i = 0; $i -lt $paths.Count; $i++) { RegSz "$key\Tabs\$i" 'Path' $paths[$i] }
    }
    RegDw $key 'Active Tab' ([Math]::Max(0, $active))
    RegSz $key 'Path' $paths[[Math]::Max(0, $active)]
}
function Seed-Base {
    Set-Config
    RegDw $CfgKey 'Panel Tabs' 1
    RegDw $CfgKey 'Theme Mode' 0
    RegDw $CfgKey 'Panel Tab Style' 0
    RegDw $WinKey 'Left' 40; RegDw $WinKey 'Top' 40; RegDw $WinKey 'Right' 1000; RegDw $WinKey 'Bottom' 700; RegDw $WinKey 'Show' 1
    Seed-Tabs $LeftKey @((D 'L0'), (D 'L1'), (D 'L2')) 1
    Seed-Tabs $RightKey @((D 'R0'), (D 'R1')) 0
}

function Start-448([string[]]$extra, [string]$style = 'Normal') {
    $a = @('-t', 'T448') + $extra
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru -WindowStyle $style
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $script:StartMsgs = New-Object System.Collections.ArrayList
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) {
        # a first start (no configuration) asks before the main window exists (language, ...): answer OK / Yes
        if (@(Get-Tops $p.Id).Count -gt 0) {
            $s = Serve $p.Id 4 @(1, 7) # OK (language); "Not now" to the import of Salamander's settings
            foreach ($m in $s.Messages) { [void]$script:StartMsgs.Add($m) }
        }
        Start-Sleep -Milliseconds 50
    }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    if ((Get-Process -Id $p.Id).Path -ine $Exe) { throw "pid $($p.Id) is not $Exe" }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    return $p.Id
}

# analyses the events of one start; returns an object with the facts and the verdict
function Analyse($evs, [bool]$tabsOn, [bool]$widthMayChange) {
    $mainShow = $evs | Where-Object { $_.Ev -eq 0x8002 -and $_.Cls -eq $MainClass } | Select-Object -First 1
    $res = [pscustomobject]@{ MainShow = -1; Strips = ''; StripsBefore = $false; StripCount = 0; Moves = @(); Verdict = 'FAIL'; Note = '' }
    if ($null -eq $mainShow) { $res.Note = 'main window never shown'; return $res }
    $res.MainShow = $mainShow.Seq
    $stripH = @($evs | Where-Object { $_.Id -eq $StripId -and $_.Parent -ne 0 } | ForEach-Object { $_.H } | Select-Object -Unique)
    $res.StripCount = $stripH.Count
    # a child shown while its top-level window is hidden raises no EVENT_OBJECT_SHOW: a strip is in place
    # before the show when it was created before it and not shown (made visible) only after it
    $facts = @(); $before = 0
    foreach ($h in $stripH) {
        $c = $evs | Where-Object { $_.H -eq $h -and $_.Ev -eq 0x8000 } | Select-Object -First 1
        $s = $evs | Where-Object { $_.H -eq $h -and $_.Ev -eq 0x8002 } | Select-Object -First 1
        $cs = if ($c) { $c.Seq } else { -1 }
        $ss = if ($s) { $s.Seq } else { -1 }
        $facts += ('created #{0} shown #{1}' -f $cs, $(if ($ss -lt 0) { '-' } else { $ss }))
        if ($cs -ge 0 -and $cs -lt $mainShow.Seq -and ($ss -lt 0 -or $ss -lt $mainShow.Seq)) { $before++ }
    }
    $res.Strips = ($facts -join '; ')
    $res.StripsBefore = ($stripH.Count -eq 2) -and ($before -eq 2)
    # panels = parents of the directory lines; watch them and their children with ids 950..958
    $panels = @($evs | Where-Object { $_.Id -eq $DirLineId -and $_.Parent -ne 0 } | ForEach-Object { $_.Parent } | Select-Object -Unique)
    $last = @{}
    foreach ($e in $evs) {
        $watched = ($panels -contains $e.Parent -and $e.Id -ge 950 -and $e.Id -le 958) -or ($panels -contains $e.H)
        if (-not $watched -or $e.Ev -ne 0x800B) { continue }
        $k = $e.H
        if ($e.Seq -gt $mainShow.Seq) {
            $prev = $last[$k]
            # tops that a jump moves: the strip (958), the directory line (952) and the file list (950); the
            # status line (951) is anchored to the panel's bottom and follows any change of the window's height
            $topWatched = @(950, 952, $StripId) -contains $e.Id
            $topMoved = $topWatched -and (($null -eq $prev) -or ($prev.T -ne $e.T))
            $sizeOnlyH = ($null -ne $prev) -and ($prev.T -eq $e.T) -and ($prev.Hgt -ne $e.Hgt)
            $kind = if ($panels -contains $e.H) { 'panel' } else { "id$($e.Id)" }
            $from = if ($prev) { "$($prev.L),$($prev.T) $($prev.W)x$($prev.Hgt)" } else { '?' }
            $res.Moves += [pscustomobject]@{ Seq = $e.Seq; Kind = $kind; TopMoved = $topMoved; HeightOnly = $sizeOnlyH; Text = ("#{0} {1}: {2} -> {3},{4} {5}x{6}" -f $e.Seq, $kind, $from, $e.L, $e.T, $e.W, $e.Hgt) }
        }
        $last[$k] = $e
    }
    $topMoves = @($res.Moves | Where-Object { $_.TopMoved -and $_.Kind -ne 'panel' })
    if ($tabsOn) {
        $ok = $res.StripsBefore -and ($topMoves.Count -eq 0)
    }
    else {
        $ok = ($stripH.Count -eq 0) -and ($topMoves.Count -eq 0)
    }
    if (-not $widthMayChange -and @($res.Moves | Where-Object { $_.Kind -ne 'panel' }).Count -gt 0 -and $ok) { $res.Note = 'children resized after show (tops kept)' }
    $res.Verdict = V $ok
    return $res
}

function Run-Case([string]$case, [string]$label, [bool]$tabsOn, [string[]]$extra = @(), [string]$style = 'Normal', [bool]$widthMayChange = $false, [scriptblock]$after = $null) {
    [Ev448]::Start()
    $id = 0
    try {
        $id = Start-448 $extra $style
        $srv = Serve $id 25 @(1, 7)
        Start-Sleep -Milliseconds 1500
        if ($after) { & $after $id }
        Start-Sleep -Milliseconds 500
    }
    finally { [Ev448]::Stop() }
    $evs = [Ev448]::Take([uint32]$id)
    $r = Analyse $evs $tabsOn $widthMayChange
    # the end state: the strips the panels show once the start-up is over (2 with tabs on, 0 off)
    $main = Get-Main $id
    $visible = @([Drv098f]::Kids($main) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $StripId -and [Drv098f]::IsWindowVisible($_) }).Count
    $wantVisible = if ($tabsOn) { 2 } else { 0 }
    if ($visible -ne $wantVisible) { $r.Verdict = 'FAIL'; $r.Note += " visible strips at the end: $visible" }
    $fatal = $srv.Fatal
    if ($fatal) { $r.Verdict = 'FAIL'; $r.Note += " FATAL: $fatal" }
    $all = @($script:StartMsgs) + @($srv.Messages)
    $msgs = if ($all.Count) { ' msgs: ' + ($all -join ' || ') } else { '' }
    Row $case 'start' $r.Verdict ("{0}: main shown #{1}; strips: {2} (count {3}, in place before the show: {4}, visible at the end: {5}); moves after show: {6} (tops: {7}) {8}{9}" -f $label, $r.MainShow, $r.Strips, $r.StripCount, $r.StripsBefore, $visible, @($r.Moves).Count, @($r.Moves | Where-Object { $_.TopMoved -and $_.Kind -ne 'panel' }).Count, $r.Note, $msgs)
    foreach ($m in @($r.Moves | Select-Object -First 12)) { Out ('             ' + $m.Text) }
    return $id
}

function Saved-Tabs([string]$key) {
    $out = @()
    for ($i = 0; $i -lt 30; $i++) {
        $v = & cmd.exe /c "reg query `"$key\Tabs\$i`" /v Path 2>nul"
        if ($LASTEXITCODE -ne 0) { break }
        $line = @($v | Where-Object { $_ -match '\sPath\s+REG_SZ\s+' })[0]
        $out += ($line -replace '^\s*Path\s+REG_SZ\s+', '')
    }
    $a = & cmd.exe /c "reg query `"$key`" /v `"Active Tab`" 2>nul"
    $act = (@($a | Where-Object { $_ -match 'Active Tab' })[0] -replace '^.*REG_DWORD\s+', '')
    return ('[{0}] active {1}' -f ($out -join ' | '), [Convert]::ToInt32($act, 16))
}
function Save-Now([int]$id) {
    # Options > Save Configuration (CM_SAVECONFIG): the tabs as the program holds them
    Post-Cmd (Get-Main $id) 687
    $s = Serve $id 15
    Start-Sleep -Milliseconds 800
}

$backup = Join-Path $env:TEMP 'tc448_backup.reg'
$existed = Backup-Reg $backup
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    foreach ($n in 'L0', 'L1', 'L2', 'R0', 'R1', 'C1', 'C2') { NewDir (D $n); WriteFile ((D $n) + '\a.txt') 'x' }
    Out ("startup448 on {0}" -f $Exe)
    $want = { param($c) ($Only -eq '') -or ($Only.Split(',') -contains $c) }

    if (& $want 'A') {
        # A: tabs on, 3 + 2 saved tabs, saved paths, restored window - the reported start (SC-001)
        for ($i = 1; $i -le $Repeat; $i++) {
            Seed-Base
            $id = Run-Case ("A$i") 'tabs on, 3+2 tabs, saved paths' $true
            if ($i -eq 1) {
                Save-Now $id
                $l = Saved-Tabs $LeftKey; $rr = Saved-Tabs $RightKey
                $exp = ('[{0} | {1} | {2}] active 1' -f (D 'L0'), (D 'L1'), (D 'L2'))
                $expR = ('[{0} | {1}] active 0' -f (D 'R0'), (D 'R1'))
                Row 'A1' 'saved' (V (($l -ieq $exp) -and ($rr -ieq $expR))) ("left {0}; right {1}" -f $l, $rr)
            }
            Stop-Tc $id
        }
    }
    if (& $want 'B') {
        # B: tabs on, start-up paths on the command line - the active tabs take them (FR-003)
        Seed-Base
        $id = Run-Case 'B' 'tabs on, -l/-r on the command line' $true @('-l', ('"{0}"' -f (D 'C1')), '-r', ('"{0}"' -f (D 'C2')))
        Save-Now $id
        $l = Saved-Tabs $LeftKey; $rr = Saved-Tabs $RightKey
        $exp = ('[{0} | {1} | {2}] active 1' -f (D 'L0'), (D 'C1'), (D 'L2'))
        $expR = ('[{0} | {1}] active 0' -f (D 'C2'), (D 'R1'))
        Row 'B' 'saved' (V (($l -ieq $exp) -and ($rr -ieq $expR))) ("left {0}; right {1}" -f $l, $rr)
        Stop-Tc $id
    }
    if (& $want 'C') {
        # C: tabs on, one tab per panel (no Tabs subkeys)
        Seed-Base
        Seed-Tabs $LeftKey @((D 'L0')) -1; Seed-Tabs $RightKey @((D 'R0')) -1
        $id = Run-Case 'C' 'tabs on, one tab each' $true
        Stop-Tc $id
    }
    if (& $want 'D') {
        # D: tabs on, saved placement maximized
        Seed-Base; RegDw $WinKey 'Show' 3
        $id = Run-Case 'D' 'tabs on, saved maximized' $true
        Stop-Tc $id
    }
    if (& $want 'E') {
        # E: tabs on, started maximized from the shortcut (SC_MAXIMIZE posted after the show: widths change)
        Seed-Base
        $id = Run-Case 'E' 'tabs on, started maximized (shortcut)' $true @() 'Maximized' $true
        Stop-Tc $id
    }
    if (& $want 'F') {
        # F: tabs on, started minimized, then restored: strips in place at the restore
        Seed-Base
        $id = Run-Case 'F' 'tabs on, started minimized' $true @() 'Minimized' $true {
            param($pid2)
            [void][Drv098f]::PostMessageW((Get-Main $pid2), 0x0112, [IntPtr]0xF120, [IntPtr]::Zero) # SC_RESTORE
            Start-Sleep -Milliseconds 1500
        }
        Stop-Tc $id
    }
    if (& $want 'G') {
        # G: tabs on, Dark theme
        Seed-Base; RegDw $CfgKey 'Theme Mode' 1
        $id = Run-Case 'G' 'tabs on, Dark theme' $true
        Stop-Tc $id
    }
    if (& $want 'H') {
        # H: tabs on, rounded tab style (423)
        Seed-Base; RegDw $CfgKey 'Panel Tab Style' 1
        $id = Run-Case 'H' 'tabs on, rounded style' $true
        Stop-Tc $id
    }
    if (& $want 'I') {
        # I: tabs on, the active tab's saved path no longer exists (the panel takes a rescue path)
        Seed-Base
        Seed-Tabs $LeftKey @((D 'L0'), (D 'GONE'), (D 'L2')) 1
        $id = Run-Case 'I' 'tabs on, saved path missing' $true
        Stop-Tc $id
    }
    if (& $want 'J') {
        # J: tabs off (SC-002), repeated
        for ($i = 1; $i -le $Repeat; $i++) {
            Seed-Base; RegDw $CfgKey 'Panel Tabs' 0
            Seed-Tabs $LeftKey @((D 'L0')) -1; Seed-Tabs $RightKey @((D 'R0')) -1
            $id = Run-Case ("J$i") 'tabs off' $false
            Stop-Tc $id
        }
    }
    if (& $want 'K') {
        # K: tabs on; at run time turn them off and on again (FR-007): the strips go and come back
        Seed-Base
        $id = Run-Case 'K' 'tabs on, toggled at run time' $true
        $main = Get-Main $id
        Post-Cmd $main 2884; $s1 = Serve $id 10; Start-Sleep -Milliseconds 600
        $off = @([Drv098f]::Kids($main) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $StripId -and [Drv098f]::IsWindowVisible($_) }).Count
        Post-Cmd $main 2884; $s2 = Serve $id 10; Start-Sleep -Milliseconds 600
        $on = @([Drv098f]::Kids($main) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $StripId -and [Drv098f]::IsWindowVisible($_) }).Count
        Row 'K' 'toggle' (V ($off -eq 0 -and $on -eq 2)) ("visible strips after off: {0}; after on: {1}; {2} | {3}" -f $off, $on, (Msgs $s1), (Msgs $s2))
        Stop-Tc $id
    }
    if (& $want 'L') {
        # L: no configuration at all (first start): starts without a jump as before (FR-005)
        RegDelKey $RegKey
        $id = Run-Case 'L' 'no configuration (first start)' $true
        Stop-Tc $id
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { }
    $pass = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $fail = @($script:Rows | Where-Object { $_.Verdict -ne 'PASS' }).Count
    Out ("SUMMARY: {0} PASS, {1} not PASS; registry restored+identical: {2}" -f $pass, $fail, $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
