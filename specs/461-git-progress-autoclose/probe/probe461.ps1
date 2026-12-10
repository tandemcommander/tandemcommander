<#
.SYNOPSIS
    Feature 461 probe: the Git Client's progress window for every operation, its auto-close after a
    clean success, the option that keeps it, the repository lock and the veil, the background
    fetch an operation waits for, an inactive tab's kept result (quickstart.md section 2).

.DESCRIPTION
    MUST run through tools\run_on_hidden_desktop.ps1 (fix_probe_lib.ps1 refuses the user's desktop).
    Fixture under the session scratchpad (probe461\fx), built with plain git and no network: a bare
    remote, the window's clone 'work' (its origin reached through the ext:: transport and
    slow_transport.py, delay / rate from the control file slow.ctl), the colleague's clone 'other'
    (also the second tab of the Git window). GIT_CONFIG_GLOBAL = a fixture file, GIT_CONFIG_NOSYSTEM=1.

    Observed through the Git window's probe seam (contracts/progress-window-461.md C7):
    TcGit.Locked, TcGit.Veil, TcGit.DoneNote, TcGit.ProgressHwnd, TcGit.StripKind, TcGit.Busy;
    the progress window's controls by id (gcprogress.h); the end of an operation independently by
    the git.exe children of the program (a Toolhelp snapshot): "closes <= 0.2 s after the end" is
    the window's disappearance minus the last git.exe child's exit before it.

    Sessions (the program restarted with other options; the registry key backed up once and
    restored at the end, its reg export hash compared):
      A  AutoCloseProgress=1 (default): R1 R2 R4 R5 R6 R7 R8 R9 R10 R12a R12b, 451 subset
      B  AutoCloseProgress=0: R3, R7b, R12c
      C  BackgroundFetch=1 every minute: R11
    Input is posted (no real keyboard / mouse on the hidden desktop); what needs a real device is
    recorded NOT DRIVEN. Pure ASCII. Exit code = FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Only = '',      # e.g. 'R1,R3' (rows); empty = all
    [string]$Tag = ''        # suffix of the result file
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs (the probe shares its registry key)'; exit 99 }
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$Scr = 'C:\Users\pavel\AppData\Local\Temp\claude\s\485578882131\scratchpad\probe461'
[void][IO.Directory]::CreateDirectory($Scr)
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
$ShotDir = Join-Path $Scr 'shots'
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
$script:ReportsAtStart = @(Reports)
$ResultFile = Join-Path $PSScriptRoot ('result_' + (Get-Date -Format 'yyyy-MM-dd') + $Tag + '.txt')
function Log([string]$s) { Out $s; Add-Content -LiteralPath $ResultFile -Value $s -Encoding ASCII }
Set-Content -LiteralPath $ResultFile -Value ("probe461 started " + (Get-Date -Format s) + "; exe " + $Exe + "; desktop " + [DeskLib098]::Name()) -Encoding ASCII
$script:Table = New-Object System.Collections.ArrayList
function Rec([string]$Row, [string]$Run, [string]$Verdict, [string]$Facts) {
    Log ('ROW {0,-5} {1,-28} {2,-10} {3}' -f $Row, $Run, $Verdict, $Facts)
    [void]$script:Table.Add([pscustomobject]@{ Row = $Row; Run = $Run; Verdict = $Verdict; Facts = $Facts })
}
function Want([string]$R) { return (-not $Only) -or (($Only -split ',') -contains $R) }

if (-not ('P461' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
public static class P461
{
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct PE32 { public uint dwSize, cntUsage, th32ProcessID; public IntPtr th32DefaultHeapID; public uint th32ModuleID, cntThreads, th32ParentProcessID; public int pcPriClassBase; public uint dwFlags; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string szExeFile; }
    [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr CreateToolhelp32Snapshot(uint f, uint p);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern bool Process32FirstW(IntPtr h, ref PE32 e);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern bool Process32NextW(IntPtr h, ref PE32 e);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    // the git.exe processes whose parent is 'pid'
    public static List<int> GitKidPids(int pid)
    {
        var l = new List<int>();
        IntPtr s = CreateToolhelp32Snapshot(2, 0);
        if (s == new IntPtr(-1)) return l;
        var e = new PE32(); e.dwSize = (uint)Marshal.SizeOf(typeof(PE32));
        try
        {
            if (Process32FirstW(s, ref e))
                do { if (e.th32ParentProcessID == (uint)pid && string.Equals(e.szExeFile, "git.exe", StringComparison.OrdinalIgnoreCase)) l.Add((int)e.th32ProcessID); }
                while (Process32NextW(s, ref e));
        }
        finally { CloseHandle(s); }
        return l;
    }
    public static int GitKids(int pid) { return GitKidPids(pid).Count; }

    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct GUITHREADINFO { public int cbSize, flags; public IntPtr hwndActive, hwndFocus, hwndCapture, hwndMenuOwner, hwndMoveSize, hwndCaret; public RECT rcCaret; }
    [DllImport("user32.dll")] static extern bool GetGUIThreadInfo(uint tid, ref GUITHREADINFO gi);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    static GUITHREADINFO Info(IntPtr anyWnd) { uint pid; uint tid = GetWindowThreadProcessId(anyWnd, out pid); var gi = new GUITHREADINFO(); gi.cbSize = Marshal.SizeOf(gi); GetGUIThreadInfo(tid, ref gi); return gi; }
    public static IntPtr Focus(IntPtr anyWnd) { return Info(anyWnd).hwndFocus; }
    public static IntPtr Active(IntPtr anyWnd) { return Info(anyWnd).hwndActive; }
    public static IntPtr MenuOwner(IntPtr anyWnd) { return Info(anyWnd).hwndMenuOwner; }
    [DllImport("user32.dll", EntryPoint = "GetWindowLongPtrW")] static extern IntPtr GetWindowLongPtr(IntPtr h, int i);
    public static long ExStyle(IntPtr h) { return GetWindowLongPtr(h, -20).ToInt64(); }
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out RECT r);
    public static string Rect(IntPtr h) { RECT r; if (!GetWindowRect(h, out r)) return ""; return r.Left + "," + r.Top + "-" + r.Right + "," + r.Bottom; }
    public static int ClientW(IntPtr h) { RECT r; GetClientRect(h, out r); return r.Right; }
    public static int ClientH(IntPtr h) { RECT r; GetClientRect(h, out r); return r.Bottom; }
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
    public static bool MoveBy(IntPtr h, int dx, int dy) { RECT r; if (!GetWindowRect(h, out r)) return false; return SetWindowPos(h, IntPtr.Zero, r.Left + dx, r.Top + dy, 0, 0, 0x0001 | 0x0004 | 0x0010); }
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    // DM_GETDEFID: MAKELONG(id, DC_HASDEFID) or 0
    public static long DefId(IntPtr dlg) { IntPtr r; if (SendMessageTimeoutW(dlg, 0x0400, IntPtr.Zero, IntPtr.Zero, 0, 3000, out r) == IntPtr.Zero) return -1; return r.ToInt64(); }
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, System.Text.StringBuilder s, int n);
    public delegate bool EnumProc(IntPtr hWnd, IntPtr lParam);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc cb, IntPtr l);
    // visible popup menus (#32768) of the process
    public static int Menus(int pid)
    {
        int n = 0;
        EnumWindows(delegate(IntPtr h, IntPtr p) { uint q; GetWindowThreadProcessId(h, out q); if (q == (uint)pid && IsWindowVisible(h)) { var sb = new System.Text.StringBuilder(64); GetClassNameW(h, sb, 64); if (sb.ToString() == "#32768") n++; } return true; }, IntPtr.Zero);
        return n;
    }
}
'@
}

$PwId = @{ Heading = 4510; Sub = 4511; Phase = 4512; Bar = 4513; Detail = 4514; Elapsed = 4515; Note = 4516; Output = 4517; Step0 = 4520
    BtnOutput = 4540; BtnCopy = 4541; BtnGoto = 4542; BtnBg = 4543; BtnCancel = 4544; BtnClose = 4545
}
$TxtKeptOption = 'This window stays open because closing it after a successful operation is turned off in the Git Client options.'
$TxtMessage = 'The remote or a hook sent a message. It is shown below.'
$TxtWaitBg = 'Waiting for the background download to finish...'

# ---- fixture -----------------------------------------------------------------------------------
$FxRoot = $Scr + '\fx'
$Remote = $FxRoot + '\remote.git'
$Work = $FxRoot + '\work'
$Other = $FxRoot + '\other'
$GlobalCfg = $FxRoot + '\global.gitconfig'
$Ctl = $FxRoot + '\slow.ctl'
$SlowLog = $FxRoot + '\slow.log'
$Enc = New-Object Text.UTF8Encoding($false)
function G([string]$Dir, [string[]]$a) {
    $ErrorActionPreference = 'Continue'
    $out = & git.exe -C $Dir @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " in $Dir failed: " + ($out -join ' ')) }
    return (($out | ForEach-Object { "$_" }) -join "`n")
}
function Rev([string]$Dir, [string]$Ref) { $ErrorActionPreference = 'Continue'; $o = & git.exe -C $Dir rev-parse --verify --quiet $Ref 2>$null; if ($LASTEXITCODE -ne 0) { return '' }; return "$o".Trim() }
$script:Seq = 0
# the remote's main is in the work branch (pulled): HEAD equals it, or - after R13's merge commit -
# contains it (probe fix 9)
function Has-Remote { $r = Rev $Remote 'main'; if (-not $r) { return $false }; $ErrorActionPreference = 'Continue'; & git.exe -C $Work merge-base --is-ancestor $r HEAD 2>$null; return ($LASTEXITCODE -eq 0) }
function Commit-In([string]$Dir, [string]$What) {
    $script:Seq++
    [IO.File]::WriteAllText("$Dir\file_$($script:Seq).txt", "$What`n", $Enc)
    G $Dir @('add', '-A') | Out-Null
    G $Dir @('commit', '-q', '-m', $What) | Out-Null
}
function Other-Push([string]$What) {
    G $Other @('fetch', '-q', 'origin') | Out-Null
    G $Other @('checkout', '-q', '-B', 'main', 'origin/main') | Out-Null
    foreach ($i in 1..3) { $k = (($script:Seq * 3 + $i) % 250) + 1; [IO.File]::AppendAllText(("{0}\data_{1:D3}.txt" -f $Other, $k), "`n$What`n", $Enc) }
    Commit-In $Other $What
    G $Other @('push', '-q', 'origin', 'main') | Out-Null
}
function Slow([int]$DelayMs, [int]$Rate = 30000, [string]$Extra = '') { [IO.File]::WriteAllText($Ctl, ("$DelayMs $Rate $Extra").Trim(), (New-Object Text.ASCIIEncoding)) }
function Make-Fixture {
    if (Test-Path -LiteralPath $FxRoot) { Remove-Item -LiteralPath $FxRoot -Recurse -Force }
    [void][IO.Directory]::CreateDirectory($FxRoot)
    $py = if (Test-Path 'C:\Python315\python.exe') { 'C:\Python315\python.exe' } else { (Get-Command python.exe | Where-Object { $_.Source -notlike '*WindowsApps*' } | Select-Object -First 1).Source }
    $relay = (Join-Path $PSScriptRoot 'slow_transport.py') -replace '\\', '/'
    $script:SlowUrl = 'ext::' + (($py -replace '\\', '/') -replace ' ', '% ') + ' ' + ($relay -replace ' ', '% ') + ' %S ' + (($Remote -replace '\\', '/') -replace ' ', '% ')
    $cfg = "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n[protocol `"ext`"]`n`tallow = always`n[advice]`n`tdetachedHead = false`n"
    [IO.File]::WriteAllText($GlobalCfg, $cfg, $Enc)
    Slow 0 10000000
    G $FxRoot @('init', '-q', '--bare', $Remote) | Out-Null
    G $FxRoot @('clone', '-q', $Remote, $Work) | Out-Null
    $rnd = New-Object Random 461
    foreach ($c in 1..3) {
        foreach ($i in 1..250) {
            $b = New-Object byte[] 2048; $rnd.NextBytes($b)
            [IO.File]::WriteAllText(("{0}\data_{1:D3}.txt" -f $Work, $i), [Convert]::ToBase64String($b), $Enc)
        }
        G $Work @('add', '-A') | Out-Null
        G $Work @('commit', '-q', '-m', "Data $c") | Out-Null
    }
    # a tracked file for the diff window (R10): 30 lines
    [IO.File]::WriteAllText("$Work\diffme.txt", ((1..30 | ForEach-Object { "line $_ of the diff fixture" }) -join "`n") + "`n", $Enc)
    G $Work @('add', '-A') | Out-Null
    G $Work @('commit', '-q', '-m', 'Diff fixture') | Out-Null
    G $Work @('push', '-q', '-u', 'origin', 'main') | Out-Null
    G $FxRoot @('clone', '-q', $Remote, $Other) | Out-Null
    G $Work @('remote', 'set-url', 'origin', $script:SlowUrl) | Out-Null
    G $Work @('fetch', '-q', 'origin') | Out-Null
}
function Read-Shared([string]$Path) {
    try { $fs = New-Object IO.FileStream($Path, [IO.FileMode]::Open, [IO.FileAccess]::Read, ([IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete)); try { $sr = New-Object IO.StreamReader($fs); return $sr.ReadToEnd() } finally { $fs.Dispose() } }
    catch { return '' }
}
function Relay-Starts { return @((Read-Shared $SlowLog) -split "`n" | Where-Object { $_ -match ' start ' }) }

# ---- window helpers ----------------------------------------------------------------------------
function Wait-Until([scriptblock]$Cond, [double]$Seconds = 10) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (& $Cond) { return $true }; Start-Sleep -Milliseconds 50 }
    return [bool](& $Cond)
}
function Busy([IntPtr]$Frame) { return [Tc449]::Prop($Frame, 'TcGit.Busy') -ne 0 }
function Idle([IntPtr]$Frame, [int]$Seconds = 40) { Start-Sleep -Milliseconds 300; [void](Wait-Until { -not (Busy $Frame) } $Seconds); Start-Sleep -Milliseconds 300 }
function Refresh-Wait([IntPtr]$Frame) { Repo-Cmd $Frame 'CM_REFRESH'; Idle $Frame; Start-Sleep -Milliseconds 300 }
$FixtureTabs = @('work', 'other')
function Guard([IntPtr]$Frame) {
    $t = [Drv098f]::Txt($Frame)
    foreach ($n in $FixtureTabs) { if ($t -like ($n + ' *')) { return } }
    throw ("SAFETY: the active tab is not a fixture repository ('" + $t + "') - the probe stops")
}
function GuardWork([IntPtr]$Frame) { $t = [Drv098f]::Txt($Frame); if ($t -notlike 'work *') { throw ("SAFETY: expected the work tab, active '" + $t + "'") } }
function Repo-Cmd([IntPtr]$Frame, [string]$Cmd) { Guard $Frame; Post-Cmd $Frame (Cid $Cmd) }
function Open-Form([IntPtr]$Frame, [string]$Cmd, [int]$Seconds = 6) { Guard $Frame; $known = Get-Tops $script:id; Post-Cmd $Frame (Cid $Cmd); return (Wait-NewWin $script:id $known $Seconds) }
function Press([IntPtr]$W, [int]$Button) { Post-Cmd $W $Button; [void](Wait-Until { -not [Drv098f]::IsWindow($W) } 5) }
function Find-Button([IntPtr]$W, [string]$Like) {
    foreach ($c in [Drv098f]::Kids($W)) { if ([Drv098f]::Cls($c) -eq 'Button' -and ([Drv098f]::Txt($c) -replace '&', '') -like $Like) { return $c } }
    return [IntPtr]::Zero
}
function PwHwnd([IntPtr]$Frame) { return [IntPtr][Tc449]::Prop($Frame, 'TcGit.ProgressHwnd') }
function Strip([IntPtr]$Frame) { return [int][Tc449]::Prop($Frame, 'TcGit.StripKind') }
function Taskbar([IntPtr]$Frame) { return [int][Tc449]::Prop($Frame, 'TcGit.TaskbarState') }
function LockP([IntPtr]$Frame) { return [int][Tc449]::Prop($Frame, 'TcGit.Locked') }
function VeilP([IntPtr]$Frame) { return [int][Tc449]::Prop($Frame, 'TcGit.Veil') }
function NoteP([IntPtr]$Frame) { return [int][Tc449]::Prop($Frame, 'TcGit.DoneNote') }
function KidAny([IntPtr]$Parent, [int]$CtlId) { foreach ($c in [Drv098f]::Kids($Parent)) { if ([Drv098f]::GetDlgCtrlID($c) -eq $CtlId) { return $c } }; return [IntPtr]::Zero }
function PwText([IntPtr]$W, [int]$CtlId) { $c = Kid $W $CtlId; if ($c -eq [IntPtr]::Zero) { return '' }; return [Drv098f]::GetText($c, 3000) }
function PwTextAny([IntPtr]$W, [int]$CtlId) { $c = KidAny $W $CtlId; if ($c -eq [IntPtr]::Zero) { return '' }; return [Drv098f]::GetText($c, 3000) }
function PwClick([IntPtr]$W, [int]$CtlId) { $c = Kid $W $CtlId; if ($c -eq [IntPtr]::Zero) { return $false }; Click $c; return $true }
function PwButtons([IntPtr]$W) { return ((@([Drv098f]::Kids($W) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::IsWindowVisible($_) } | ForEach-Object { ([Drv098f]::Txt($_) -replace '&', '') + $(if ([Drv098f]::IsWindowEnabled($_)) { '' } else { '(off)' }) })) -join ',') }
function PwVis([IntPtr]$W) { return ($W -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($W) -and [Drv098f]::IsWindowVisible($W)) }
function OutShown([IntPtr]$W) { $o = KidAny $W $PwId.Output; return ($o -ne [IntPtr]::Zero -and [Drv098f]::IsWindowVisible($o)) }
function PwFull([IntPtr]$W) {
    if ($W -eq [IntPtr]::Zero -or -not [Drv098f]::IsWindow($W)) { return '<no window>' }
    return ("visible {0}; title '{1}'; heading '{2}'; sub '{3}'; phase '{4}'; note '{5}'; buttons [{6}]; output shown {7}; output '{8}'" -f [Drv098f]::IsWindowVisible($W), (Esc ([Drv098f]::Txt($W))), (Esc (PwTextAny $W $PwId.Heading)), (Esc (PwText $W $PwId.Sub)), (Esc (PwText $W $PwId.Phase)), (Esc (PwTextAny $W $PwId.Note)), (PwButtons $W), (OutShown $W), (Tail ((PwTextAny $W $PwId.Output) -replace "`r`n", ' | ') 300))
}
function Close-Pw([IntPtr]$W) { if (PwVis $W) { [void](PwClick $W $PwId.BtnClose); [void](Wait-Until { -not (PwVis $W) } 3) } }
function Post-Key([IntPtr]$H, [int]$Vk) { [void][Drv098f]::PostMessageW($H, 0x0100, [IntPtr]$Vk, [IntPtr]1); [void][Drv098f]::PostMessageW($H, 0x0101, [IntPtr]$Vk, [IntPtr](-1073741823)) }
function Back-To-Work {
    for ($i = 0; $i -lt 3 -and ([Drv098f]::Txt($frame)) -notlike 'work *'; $i++) { Post-Cmd $frame (Cid 'CM_NEXTTAB'); Start-Sleep -Milliseconds 600 }
    GuardWork $frame
}
# closes the leftovers of a row: a kept window, boxes of the program (not the main / Git windows)
function Clean-Up {
    $l = PwHwnd $frame; if ($l -ne [IntPtr]::Zero) { Close-Pw $l }
    foreach ($h in @(Get-Tops $script:id)) {
        $c = [Drv098f]::Cls($h)
        if ($c -eq '#32770' -and [Tc449]::Prop($h, 'TcGit.Progress') -eq 0) { Log ('   leftover box closed: ' + (Tail (WinDesc $h) 300)); Post-Cmd $h 2; Start-Sleep -Milliseconds 300 }
        elseif ([Tc449]::Prop($h, 'TcGit.Progress') -ne 0 -and [Drv098f]::IsWindowVisible($h)) { Close-Pw $h }
    }
    Idle $frame
}
function TabsShot([string]$Name) {
    $t = Kid $frame (Cid 'IDW_TABS'); if ($t -eq [IntPtr]::Zero) { return '' }
    $f = Join-Path $ShotDir ($Name + '.png')
    [void][Tc449]::RedrawWindow($t, [IntPtr]::Zero, [IntPtr]::Zero, 0x0001 -bor 0x0100); Start-Sleep -Milliseconds 200
    $e = [Tc449]::Shot($t, $f); if ($e) { return '' }
    return $f
}
function Pixels-Differ([string]$A, [string]$B) {
    if (-not $A -or -not $B -or -not (Test-Path $A) -or -not (Test-Path $B)) { return -1 }
    Add-Type -AssemblyName System.Drawing
    # (PowerShell names are case-insensitive: $a would be the parameter $A - probe fix 2)
    $bmA = $null; $bmB = $null
    try {
        $bmA = [Drawing.Bitmap]::FromFile($A); $bmB = [Drawing.Bitmap]::FromFile($B)
        if ($bmA.Width -ne $bmB.Width -or $bmA.Height -ne $bmB.Height) { return 999999 }
        $n = 0
        for ($x = 0; $x -lt $bmA.Width; $x += 1) { for ($y = 0; $y -lt $bmA.Height; $y += 1) { if ($bmA.GetPixel($x, $y).ToArgb() -ne $bmB.GetPixel($x, $y).ToArgb()) { $n++ } } }
        return $n
    }
    finally { if ($bmA) { $bmA.Dispose() }; if ($bmB) { $bmB.Dispose() } }
}

# ---- one observed run ----------------------------------------------------------------------------
# $T0: started when the operation's command was given. $Opt: At = @(@{ Name; Ms (after the window
# appeared; AtStart = after T0); Do = { param($pw) ... } }), Every = { param($pw) } while running,
# After (s after the window went), Observe (s a kept end state is watched), Timeout
function Watch-Run([Diagnostics.Stopwatch]$T0, [hashtable]$Opt) {
    $S = @{ tWin = -1.0; tGone = -1.0; goneHow = ''; tLock1 = -1.0; tLock0 = -1.0; tVeil1 = -1.0; tVeil0 = -1.0; tNote1 = -1.0; tNote0 = -1.0; tEnd = -1.0
        falls = New-Object Collections.Generic.List[double]; rises = New-Object Collections.Generic.List[double]
        heads = New-Object Collections.Generic.List[string]; phases = New-Object Collections.Generic.List[string]; events = New-Object Collections.Generic.List[string]
        strips = New-Object Collections.Generic.HashSet[int]; pw = [IntPtr]::Zero; boxes = New-Object Collections.Generic.List[string]; activeAtAppear = ''; notedTwice = $false; lockAgain = $false; endDesc = ''; final = '' }
    if ($null -eq $T0) { throw 'Watch-Run: the operation did not start (no stopwatch) - refused or no dialog' }
    $timeout = if ($Opt.ContainsKey('Timeout')) { $Opt.Timeout } else { 45 }
    $after = if ($Opt.ContainsKey('After')) { $Opt.After } else { 5.0 }
    $observe = if ($Opt.ContainsKey('Observe')) { $Opt.Observe } else { 4.0 }
    $at = if ($Opt.ContainsKey('At')) { @($Opt.At) } else { @() }
    $done = @{}
    $known = @(Get-Tops $script:id)
    $prevGit = [P461]::GitKids($script:id); if ($prevGit -gt 0) { $S.rises.Add(0) }
    $nextBox = 0.0
    while ($T0.Elapsed.TotalSeconds -lt $timeout) {
        $now = $T0.Elapsed.TotalSeconds
        $h = PwHwnd $frame
        if ($S.pw -eq [IntPtr]::Zero -and $h -ne [IntPtr]::Zero) {
            $S.pw = $h; $S.tWin = $now
            $act = [P461]::Active($frame)
            $S.activeAtAppear = $(if ($act -eq $h) { 'PROGRESS WINDOW ACTIVE' } else { 'active ' + $act + ' (not the progress window)' })
            $S.events.Add(('{0:N3} window appeared at {1}; {2}; focus {3}' -f $now, [P461]::Rect($h), $S.activeAtAppear, [P461]::Focus($frame)))
        }
        elseif ($h -ne [IntPtr]::Zero -and $h -ne $S.pw) { $S.events.Add(('{0:N3} another run window {1} (old {2})' -f $now, $h, $S.pw)); $S.pw = $h }
        $pw = $S.pw
        $vis = PwVis $pw
        $wL = LockP $frame; $wV = VeilP $frame; $wN = NoteP $frame
        if ($wL -eq 1 -and $S.tLock1 -lt 0) { $S.tLock1 = $now }
        if ($wL -eq 0 -and $S.tLock1 -ge 0 -and $S.tLock0 -lt 0) { $S.tLock0 = $now }
        elseif ($wL -eq 1 -and $S.tLock0 -ge 0) { $S.events.Add(('{0:N3} locked again' -f $now)); $S.lockAgain = $true; $S.tLock0 = -1 }
        if ($wV -eq 1 -and $S.tVeil1 -lt 0) { $S.tVeil1 = $now }
        if ($wV -eq 0 -and $S.tVeil1 -ge 0 -and $S.tVeil0 -lt 0) { $S.tVeil0 = $now }
        elseif ($wV -eq 1 -and $S.tVeil0 -ge 0) { $S.events.Add(('{0:N3} veil again' -f $now)); $S.tVeil0 = -1 }
        if ($wN -eq 1 -and $S.tNote1 -lt 0) { $S.tNote1 = $now }
        if ($wN -eq 0 -and $S.tNote1 -ge 0 -and $S.tNote0 -lt 0) { $S.tNote0 = $now }
        elseif ($wN -eq 1 -and $S.tNote0 -ge 0) { $S.notedTwice = $true; $S.tNote0 = -1; $S.tNote1 = $now }
        $wg = [P461]::GitKids($script:id)
        if ($prevGit -gt 0 -and $wg -eq 0) { $S.falls.Add($now) }
        if ($prevGit -eq 0 -and $wg -gt 0) { $S.rises.Add($now) }
        $prevGit = $wg
        [void]$S.strips.Add((Strip $frame))
        if ($vis) {
            $hd = PwTextAny $pw $PwId.Heading
            if ($hd -and ($S.heads.Count -eq 0 -or $S.heads[$S.heads.Count - 1] -ne $hd)) { $S.heads.Add($hd) }
            $ph = PwText $pw $PwId.Phase
            if ($ph -and ($S.phases.Count -eq 0 -or $S.phases[$S.phases.Count - 1] -ne $ph) -and $S.phases.Count -lt 40) { $S.phases.Add($ph) }
            if ($S.tEnd -lt 0 -and $hd -and $hd -notlike '*...') { $S.tEnd = $now; $S.events.Add(('{0:N3} end state shown: {1}' -f $now, $hd)) }
            if ($S.tEnd -ge 0 -and -not $S.endDesc -and $now - $S.tEnd -ge 0.5) { $S.endDesc = PwFull $pw }
        }
        foreach ($a in $at) {
            if ($done.ContainsKey($a.Name)) { continue }
            $base = if ($a.AtStart) { 0 } else { $S.tWin }
            if ($base -ge 0 -and ($now - $base) * 1000 -ge $a.Ms) {
                $done[$a.Name] = $true
                $r = & $a.Do $pw
                $S.events.Add(('{0:N3} {1}: {2}' -f $T0.Elapsed.TotalSeconds, $a.Name, $r))
            }
        }
        if ($Opt.Every -and $vis -and $S.tEnd -lt 0) { [void](& $Opt.Every $pw) }
        if ($now -ge $nextBox) {
            $nextBox = $now + 0.3
            foreach ($b in @(Get-Tops $script:id)) {
                if ($known -contains $b -or $b -eq $pw -or -not [Drv098f]::IsWindowVisible($b)) { continue }
                $known += $b
                if ([Tc449]::Prop($b, 'TcGit.Progress') -ne 0 -or [Drv098f]::Cls($b) -eq 'TandemGitClientFrame') { continue }
                $S.boxes.Add(('{0:N3} {1}' -f $now, (Tail (WinDesc $b) 300)))
            }
        }
        if ($pw -ne [IntPtr]::Zero -and $S.tGone -lt 0 -and -not $vis) { $S.tGone = $now; $S.goneHow = $(if ([Drv098f]::IsWindow($pw)) { 'hidden' } else { 'destroyed' }) }
        elseif ($S.tGone -ge 0 -and $vis) { $S.events.Add(('{0:N3} window visible again' -f $now)); $S.tGone = -1 }
        $pending = @($at | Where-Object { -not $done.ContainsKey($_.Name) }).Count
        if ($pending -eq 0 -and $Opt.StopAfterActions) { break }
        if ($pending -eq 0) {
            if ($S.tGone -ge 0 -and -not $Opt.KeepWatching -and $now - $S.tGone -ge $after) { break }
            if ($S.tEnd -ge 0 -and $vis -and $now - $S.tEnd -ge $observe) { break }
            if ($pw -eq [IntPtr]::Zero -and $now -gt 1.5 -and $wg -eq 0 -and $S.falls.Count -gt 0 -and $now - $S.falls[$S.falls.Count - 1] -ge $after) { break }
        }
        Start-Sleep -Milliseconds 10
    }
    $S.final = PwFull $S.pw
    $S.tStop = $T0.Elapsed.TotalSeconds
    return [pscustomobject]$S
}
# the last git.exe exit at or before t (the operation's end); -1 = none
function LastFall($S, [double]$T) { $best = -1.0; foreach ($f in $S.falls) { if ($f -le $T + 0.02 -and $f -gt $best) { $best = $f } }; return $best }
function F([double]$v) { if ($v -lt 0) { return 'n/a' }; return ('{0:N3}' -f $v) }
function Dump($S, [string]$Label) {
    Log ("   [{0}] tWin {1}; tLock1 {2}; tVeil1 {3}; tEnd(state) {4}; git exits [{5}]; tGone {6} ({7}); tLock0 {8}; tVeil0 {9}; tNote1 {10}; tNote0 {11}; strips [{12}]; heads [{13}]" -f $Label, (F $S.tWin), (F $S.tLock1), (F $S.tVeil1), (F $S.tEnd), (($S.falls | ForEach-Object { '{0:N3}' -f $_ }) -join ','), (F $S.tGone), $S.goneHow, (F $S.tLock0), (F $S.tVeil0), (F $S.tNote1), (F $S.tNote0), (($S.strips | Sort-Object) -join ','), (Esc ($S.heads -join ' > ')))
    if ($S.phases.Count) { Log ('   phases: ' + (Esc (($S.phases | Select-Object -First 12) -join ' / '))) }
    if ($S.events.Count) { Log ('   events: ' + (Esc ($S.events -join ' ; '))) }
    if ($S.boxes.Count) { Log ('   other windows: ' + ($S.boxes -join ' || ')) }
    if ($S.endDesc) { Log ('   end+0.5s: ' + $S.endDesc) }
    Log ('   final: ' + $S.final)
}
# the pull dialog, OK; returns the stopwatch started at OK (or $null)
# closes a result window the tab still shows (a kept success with the option off) - probe fix 11
function Close-Kept {
    $h = PwHwnd $frame
    if ($h -ne [IntPtr]::Zero -and (PwVis $h)) { Close-Pw $h; Start-Sleep -Milliseconds 300; Log ("   closed a kept window; locked now {0}" -f (LockP $frame)) }
}
function Start-Pull([scriptblock]$PreOk) {
    GuardWork $frame
    $w = Open-Form $frame 'CM_PULL'
    if ($w -eq [IntPtr]::Zero) { return $null }
    if ($PreOk) { [void](& $PreOk $w) }
    $t0 = [Diagnostics.Stopwatch]::StartNew()
    Post-Cmd $w 1
    return $t0
}
function Start-Form([string]$Cmd) {
    GuardWork $frame
    $w = Open-Form $frame $Cmd
    if ($w -eq [IntPtr]::Zero) { return $null }
    $t0 = [Diagnostics.Stopwatch]::StartNew()
    Post-Cmd $w 1
    return $t0
}
# the clean-success verdict (R1 / R2 / R8)
function Clean-Verdict($S, [bool]$Pulled) {
    $lf = LastFall $S $S.tGone
    $dClose = if ($S.tGone -ge 0 -and $lf -ge 0) { $S.tGone - $lf } else { 99 }
    $noteDur = if ($S.tNote1 -ge 0 -and $S.tNote0 -ge 0) { $S.tNote0 - $S.tNote1 } else { -1 }
    $c = [ordered]@{
        appear03   = ($S.tWin -ge 0 -and $S.tLock1 -ge 0 -and ($S.tWin - $S.tLock1) -ge 0.25 -and ($S.tWin - $S.tLock1) -le 0.5)
        noActivate = ($S.activeAtAppear -notlike 'PROGRESS*')
        # the window went at the run's end without ever showing an ended view (its heading never left
        # '...'): FinishRun closes it in the same step; the git.exe exits are sampled (a short process
        # is missed, the refresh after the end adds later ones) - reported, not judged (probe fix 1)
        noEndView  = (@($S.heads | Where-Object { $_ -notlike '*...' }).Count -eq 0 -and $S.heads.Count -gt 0)
        destroyed  = ($S.goneHow -eq 'destroyed')
        lockDuring = ($S.tLock1 -ge 0 -and $S.tLock1 -lt $S.tGone)
        lockEnds   = ($S.tLock0 -ge 0 -and [Math]::Abs($S.tLock0 - $S.tGone) -le 0.15)
        veil03     = ($S.tVeil1 -ge 0 -and [Math]::Abs($S.tVeil1 - $S.tWin) -le 0.12)
        veilEnds   = ($S.tVeil0 -ge 0 -and [Math]::Abs($S.tVeil0 - $S.tGone) -le 0.15)
        note       = ($S.tNote1 -ge 0 -and [Math]::Abs($S.tNote1 - $S.tGone) -le 0.2 -and $noteDur -ge 3.6 -and $noteDur -le 4.6)
        strip1     = ($S.strips.Contains(1))
        noBox      = ($S.boxes.Count -eq 0)
        pulled     = $Pulled
    }
    $bad = @($c.Keys | Where-Object { -not $c[$_] })
    $facts = ('appeared {0} s after OK; {1}; window gone {2} s after the last sampled git exit ({3}); lock {4}..{5}; veil {6}..{7}; note {8}..{9} ({10} s); strip kinds [{11}]; pulled {12}' -f (F $S.tWin), $S.activeAtAppear, (F $dClose), $S.goneHow, (F $S.tLock1), (F $S.tLock0), (F $S.tVeil1), (F $S.tVeil0), (F $S.tNote1), (F $S.tNote0), (F $noteDur), (($S.strips | Sort-Object) -join ','), $Pulled)
    if ($bad.Count) { $facts += '; FAILED CHECKS: ' + ($bad -join ',') }
    return @{ Ok = ($bad.Count -eq 0); Facts = $facts; Bad = $bad; DClose = $dClose }
}

# ---- sessions --------------------------------------------------------------------------------------
$GcKey = "$RegKey\Settings\Plugins Configuration\GITCLIENT"
function Start-Session([string]$Name, [hashtable]$Opts) {
    Set-Config
    $hex = -join ([Text.Encoding]::UTF8.GetBytes($Other + "`n") | ForEach-Object { $_.ToString('X2') })
    & reg.exe add $GcKey /v 'OpenTabs' /t REG_BINARY /d $hex /f | Out-Null
    foreach ($k in $Opts.Keys) { & reg.exe add "$GcKey\Options" /v $k /t REG_DWORD /d $Opts[$k] /f | Out-Null }
    $script:StartDir = $Work
    $script:id = Start-Tc $Work
    Start-Sleep -Milliseconds 1200
    $ke = Open-GitFromPanel $script:id (Get-LeftList $script:id)
    $trusted = @()
    $tsw = [Diagnostics.Stopwatch]::StartNew()
    while ($tsw.Elapsed.TotalSeconds -lt 12) {
        foreach ($h in @(Get-Tops $script:id)) { if ($trusted -contains $h) { continue }; if ((Find-Button $h 'Trust and Open') -ne [IntPtr]::Zero) { $trusted += $h; Press $h 100 } }
        $gf = Get-GitFrame $script:id
        if ($gf -ne [IntPtr]::Zero -and [int][Tc449]::Prop($gf, 'TcGit.Tabs') -ge 2) { break }
        Start-Sleep -Milliseconds 200
    }
    $script:frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $script:id; $script:frame -ne [IntPtr]::Zero } 15)
    if ($script:frame -eq [IntPtr]::Zero) { throw "no Git window (key '$ke')" }
    $script:FrameAt = [Diagnostics.Stopwatch]::StartNew()
    [void](Wait-Until { [Tc449]::Prop($script:frame, 'TcGit.HistoryRows') -gt 0 } 15)
    [void][Tc449]::ShowWindow($script:frame, 9); [Tc449]::Size($script:frame, 1280, 800)
    Idle $script:frame
    [void](Wait-Until { [int][Tc449]::Prop($script:frame, 'TcGit.Tabs') -ge 2 } 10)
    Start-Sleep -Milliseconds 800
    Log ("SESSION {0}: pid {1}; Git window '{2}'; tabs {3}; trust answered {4}; options {5}" -f $Name, $script:id, (Esc ([Drv098f]::Txt($script:frame))), [Tc449]::Prop($script:frame, 'TcGit.Tabs'), $trusted.Count, (($Opts.Keys | ForEach-Object { "$_=$($Opts[$_])" }) -join ' '))
    Back-To-Work
}
function End-Session {
    if (-not $script:id -or -not (Test-Alive $script:id)) { return }
    $dbg = [Tc449Dbg]::Start($script:id)
    [void][Drv098f]::PostMessageW($script:frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not [Drv098f]::IsWindow($script:frame) } 10)
    [void][Drv098f]::PostMessageW((Get-Main $script:id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not (Test-Alive $script:id) } 20)
    $leak = $false
    if (Test-Alive $script:id) { $tops = @(Get-Tops $script:id | ForEach-Object { WinDesc $_ }); $leak = ($tops -join ' ') -match 'Detected memory leaks'; Log ('   still running at exit: ' + (Tail ($tops -join ' || ') 400)) }
    Stop-Tc $script:id
    $lines = @([Tc449Dbg]::Stop())
    $leakLines = @($lines | Where-Object { $_ -match 'Detected memory leaks|normal block at' })
    Rec 'EXIT' $script:SessionName (V ((ExitCodeOf $script:id) -eq '0x00000000' -and -not $leak -and $leakLines.Count -eq 0)) ("exit code {0}; leak box {1}; leak lines {2} ({3})" -f (ExitCodeOf $script:id), $leak, $leakLines.Count, (Tail (($leakLines | Select-Object -First 3) -join ' / ') 200))
}

# ---- rows ------------------------------------------------------------------------------------------
function Row-R1 {
    foreach ($n in 1..3) {
        Other-Push "R1 run $n"; Refresh-Wait $frame; Slow 1000 30000
        $t0 = Start-Pull; if (-not $t0) { Rec 'R1' "run $n" 'FAIL' 'no Pull dialog'; continue }
        $S = Watch-Run $t0 @{ After = 5.0 }
        $pulled = (Has-Remote)
        $v = Clean-Verdict $S $pulled
        Rec 'R1' "clean pull run $n" (V $v.Ok) $v.Facts
        Dump $S "R1 run $n"
        $script:R8 += , $S
        Clean-Up
    }
}
function Row-R2 {
    $variants = [ordered]@{
        'click'  = @{ At = @(@{ Name = 'click'; Ms = 150; Do = { param($pw) $cx = [int]([P461]::ClientW($pw) / 2); Post-Click $pw $cx 12; [void][Drv098f]::PostMessageW($pw, 0x0006, [IntPtr]2, [IntPtr]::Zero); 'WM_MOUSEMOVE/LBUTTONDOWN/UP at (' + $cx + ',12) + WM_ACTIVATE(WA_CLICKACTIVE) posted' } }) }
        'hover'  = @{ At = @(@{ Name = 'cursor'; Ms = 50; Do = { param($pw) $c = ([P461]::Rect($pw)); 'SetCursorPos not usable on the hidden desktop (no input desktop); WM_MOUSEMOVE / WM_NCMOUSEMOVE posted every loop until the end; rect ' + $c } }); Every = { param($pw) $lp = [IntPtr]((40 -shl 16) -bor 60); [void][Drv098f]::PostMessageW($pw, 0x0200, [IntPtr]::Zero, $lp); [void][Drv098f]::PostMessageW($pw, 0x00A0, [IntPtr]2, $lp) } }
        'output' = @{ At = @(@{ Name = 'show-output'; Ms = 150; Do = { param($pw) $c = PwClick $pw $PwId.BtnOutput; Start-Sleep -Milliseconds 200; "Show Output clicked $c; output shown $(OutShown $pw)" } }) }
        'move'   = @{ At = @(@{ Name = 'move'; Ms = 150; Do = { param($pw) $a = [P461]::Rect($pw); $ok = [P461]::MoveBy($pw, 70, 50); [void][Drv098f]::PostMessageW($pw, 0x0232, [IntPtr]::Zero, [IntPtr]::Zero); "SetWindowPos +70,+50 $ok ($a -> $([P461]::Rect($pw))) + WM_EXITSIZEMOVE posted" } }) }
        'all'    = @{ At = @(@{ Name = 'all'; Ms = 150; Do = { param($pw) [void](PwClick $pw $PwId.BtnOutput); Post-Click $pw 30 12; [void][Drv098f]::PostMessageW($pw, 0x0006, [IntPtr]2, [IntPtr]::Zero); $ok = [P461]::MoveBy($pw, -40, 30); Start-Sleep -Milliseconds 150; "output shown $(OutShown $pw), click, activate, moved $ok" } }); Every = { param($pw) [void][Drv098f]::PostMessageW($pw, 0x0200, [IntPtr]::Zero, [IntPtr]((40 -shl 16) -bor 60)) } }
    }
    foreach ($k in $variants.Keys) {
        foreach ($n in 1..3) {
            Other-Push "R2 $k $n"; Refresh-Wait $frame; Slow 1200 30000
            $t0 = Start-Pull; if (-not $t0) { Rec 'R2' "$k run $n" 'FAIL' 'no Pull dialog'; continue }
            $o = $variants[$k].Clone(); $o.After = 5.0
            $S = Watch-Run $t0 $o
            $pulled = (Has-Remote)
            $v = Clean-Verdict $S $pulled
            $acted = @($S.events | Where-Object { $_ -match ' (click|cursor|show-output|move|all): ' }).Count -gt 0
            Rec 'R2' "$k run $n" (V ($v.Ok -and $acted)) ("interaction done {0}; {1}" -f $acted, $v.Facts)
            Dump $S "R2 $k $n"
            $script:R8 += , $S
            Clean-Up
        }
    }
    Rec 'R2' 'real pointer resting over the window' 'NOT DRIVEN' 'SetCursorPos / GetCursorPos fail on a desktop that is not the input desktop (measured 2026-12-10: error 5); WM_MOUSEMOVE posted instead - a person check (quickstart 3)'
}
function Row-R3 {
    $how = @('close-button', 'esc-key', 'close-box')
    foreach ($n in 1..3) {
        Other-Push "R3 run $n"; Refresh-Wait $frame; Slow 1000 30000
        $obs = if ($n -eq 1) { 30.0 } else { 5.0 }
        $t0 = Start-Pull; if (-not $t0) { Rec 'R3' "run $n" 'FAIL' 'no Pull dialog'; continue }
        $S = Watch-Run $t0 @{ Observe = $obs; Timeout = 60 }
        $pw = $S.pw
        $kept = (PwVis $pw) -and $S.tEnd -ge 0
        $note = if ($kept) { PwTextAny $pw $PwId.Note } else { '' }
        $hd = if ($kept) { PwTextAny $pw $PwId.Heading } else { '' }
        $L1 = LockP $frame; $V1 = VeilP $frame; $N1 = $S.tNote1
        $def = if ($kept) { [P461]::DefId($pw) } else { -1 }
        $keptFor = if ($kept) { $S.tStop - $S.tEnd } else { 0 }
        # acknowledge
        $m = $how[$n - 1]
        switch ($m) {
            'close-button' { [void](PwClick $pw $PwId.BtnClose) }
            'esc-key' { Post-Key $pw 0x1B }
            'close-box' { [void][Drv098f]::PostMessageW($pw, 0x0112, [IntPtr]0xF060, [IntPtr]::Zero) }
        }
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $gone = Wait-Until { -not (PwVis $pw) } 3; $tg = $sw.Elapsed.TotalSeconds
        [void](Wait-Until { (LockP $frame) -eq 0 } 1)
        $L2 = LockP $frame; $V2 = VeilP $frame
        Start-Sleep -Milliseconds 600; $N2 = NoteP $frame
        $pulled = (Has-Remote)
        $ok = $kept -and $hd -eq 'Pull finished.' -and $note -eq $TxtKeptOption -and $L1 -eq 1 -and $V1 -eq 1 -and $N1 -lt 0 -and $gone -and $L2 -eq 0 -and $V2 -eq 0 -and $N2 -eq 0 -and $pulled -and (($def -band 0xFFFF) -eq $PwId.BtnClose)
        Rec 'R3' "option off run $n ($m)" (V $ok) ("kept {0} ({1:N1} s after the end, observed); heading '{2}'; note '{3}'; default button {4}; while kept: locked {5} veil {6} note-ever {7}; {8}: gone {9} in {10:N2} s; after: locked {11} veil {12} note {13}; appeared {14} s; pulled {15}" -f $kept, $keptFor, (Esc $hd), (Esc $note), ($def -band 0xFFFF), $L1, $V1, ($N1 -ge 0), $m, $gone, $tg, $L2, $V2, $N2, (F $S.tWin), $pulled)
        Dump $S "R3 run $n"
        Clean-Up
    }
}
function Row-R4 {
    foreach ($n in 1..3) {
        Other-Push "R4 warn $n"; Refresh-Wait $frame; Slow 1000 30000 'warn'
        $t0 = Start-Pull; if (-not $t0) { Rec 'R4' "pull warn run $n" 'FAIL' 'no Pull dialog'; continue }
        $S = Watch-Run $t0 @{ Observe = 4.0 }
        $pw = $S.pw; $kept = (PwVis $pw) -and $S.tEnd -ge 0
        $note = if ($kept) { PwTextAny $pw $PwId.Note } else { '' }
        $out = if ($kept) { PwTextAny $pw $PwId.Output } else { '' }
        $L = LockP $frame; $Vv = VeilP $frame
        $ok = $kept -and $note -eq $TxtMessage -and (OutShown $pw) -and $out -like '*fixture remote warning line*' -and $L -eq 1 -and $Vv -eq 1 -and $S.tNote1 -lt 0
        Rec 'R4' "pull with warning run $n" (V $ok) ("kept {0} {1:N1} s after the end; note '{2}'; output shown {3}, has the warning {4}; locked {5} veil {6}; status note ever {7}" -f $kept, ($S.tStop - $S.tEnd), (Esc $note), (OutShown $pw), ($out -like '*fixture remote warning line*'), $L, $Vv, ($S.tNote1 -ge 0))
        Dump $S "R4 warn $n"
        Close-Pw $pw
        Start-Sleep -Milliseconds 300
        Rec 'R4' "  ack run $n" (V ((LockP $frame) -eq 0 -and (VeilP $frame) -eq 0)) ("after Close: locked {0} veil {1}" -f (LockP $frame), (VeilP $frame))
        Clean-Up
    }
    Slow 0 10000000
    # a push whose remote's post-receive hook prints (remote: ...)
    $hook = "$Remote\hooks\post-receive"
    [IO.File]::WriteAllText($hook, "#!/bin/sh`necho 'fixture post-receive says hello' >&2`nexit 0`n", $Enc)
    try {
        G $Work @('pull', '-q', '--ff-only') | Out-Null
        Commit-In $Work 'R4 push with a hook message'; Refresh-Wait $frame; Slow 1000 30000
        $t0 = Start-Form 'CM_PUSH'
        if (-not $t0) { Rec 'R4' 'push hook message' 'FAIL' 'no Push dialog' }
        else {
            $S = Watch-Run $t0 @{ Observe = 4.0 }
            $pw = $S.pw; $kept = (PwVis $pw) -and $S.tEnd -ge 0
            $note = if ($kept) { PwTextAny $pw $PwId.Note } else { '' }
            $out = if ($kept) { PwTextAny $pw $PwId.Output } else { '' }
            $pushed = (Has-Remote)
            $ok = $kept -and $note -eq $TxtMessage -and $out -like '*fixture post-receive says hello*' -and (LockP $frame) -eq 1 -and $pushed
            Rec 'R4' 'push, post-receive hook prints' (V $ok) ("kept {0}; heading '{1}'; note '{2}'; output has the hook's line {3}; locked {4}; pushed {5}" -f $kept, (Esc (PwTextAny $pw $PwId.Heading)), (Esc $note), ($out -like '*fixture post-receive says hello*'), (LockP $frame), $pushed)
            Dump $S 'R4 push'
            Close-Pw $pw
        }
    }
    finally { Remove-Item -LiteralPath $hook -Force -ErrorAction SilentlyContinue }
    Clean-Up
}
function Row-R5 {
    foreach ($n in 1..2) {
        Other-Push "R5 run $n"; Refresh-Wait $frame; Slow 10000 30000
        $originBefore = Rev $Work 'origin/main'
        $t0 = Start-Form 'CM_FETCH'; if (-not $t0) { Rec 'R5' "run $n" 'FAIL' 'no Fetch dialog'; continue }
        $via = if ($n -eq 1) { 'Cancel button' } else { 'Enter (IDOK, the default button)' }
        $S = Watch-Run $t0 @{ Observe = 3.0; Timeout = 30; At = @(
                @{ Name = 'defid'; Ms = 200; Do = { param($pw) $d = [P461]::DefId($pw); $script:R5Def = $d -band 0xFFFF; "DM_GETDEFID $($d -band 0xFFFF); Esc posted"; Post-Key $pw 0x1B } },
                @{ Name = 'cancel'; Ms = 800; Do = { param($pw) $script:R5Head = PwTextAny $pw $PwId.Heading; if ($n -eq 1) { "Cancel clicked $(PwClick $pw $PwId.BtnCancel) (heading before: $($script:R5Head))" } else { Post-Cmd $pw 1; "IDOK posted (heading before: $($script:R5Head))" } } }) }
        $pw = $S.pw
        $kept = (PwVis $pw) -and $S.tEnd -ge 0
        $hd = PwTextAny $pw $PwId.Heading; $note = PwTextAny $pw $PwId.Note
        $L = LockP $frame; $Vv = VeilP $frame
        $unchanged = (Rev $Work 'origin/main') -eq $originBefore
        $escIgnored = $script:R5Head -like 'Fetch...'
        Close-Pw $pw; Start-Sleep -Milliseconds 300
        $L2 = LockP $frame; $V2 = VeilP $frame
        $ok = $kept -and $hd -like 'Fetch was cancelled*' -and $L -eq 1 -and $Vv -eq 1 -and $L2 -eq 0 -and $V2 -eq 0 -and $unchanged -and $script:R5Def -eq $PwId.BtnCancel -and $escIgnored -and $S.tNote1 -lt 0
        Rec 'R5' "cancel run $n ($via)" (V $ok) ("default button while running {0}; Esc at +0.2 s ignored {1}; kept {2} {3:N1} s after the end; heading '{4}'; note '{5}'; while kept locked {6} veil {7}; after Close locked {8} veil {9}; origin unchanged {10}; status note ever {11}" -f $script:R5Def, $escIgnored, $kept, ($S.tStop - $S.tEnd), (Esc $hd), (Esc $note), $L, $Vv, $L2, $V2, $unchanged, ($S.tNote1 -ge 0))
        Dump $S "R5 run $n"
        Clean-Up
    }
    Slow 0 10000000; Refresh-Wait $frame
}
function Row-R6 {
    foreach ($n in 1..2) {
        Other-Push "R6 run $n"; Refresh-Wait $frame
        if ($n -eq 1) { Slow 0 10000000 } else { Slow 1500 30000 }
        Rename-Item -LiteralPath $Remote -NewName 'remote.git.off'
        try {
            $t0 = Start-Pull
            $S = if ($t0) { Watch-Run $t0 @{ Observe = 3.0; Timeout = 30 } } else { $null }
        }
        finally { Rename-Item -LiteralPath ($FxRoot + '\remote.git.off') -NewName 'remote.git' }
        if (-not $S) { Rec 'R6' "run $n" 'FAIL' 'no Pull dialog'; continue }
        $pw = $S.pw
        $kept = (PwVis $pw) -and $S.tEnd -ge 0
        $hd = PwTextAny $pw $PwId.Heading
        $sk = Strip $frame; $L = LockP $frame; $Vv = VeilP $frame
        $out = PwTextAny $pw $PwId.Output
        Close-Pw $pw; Start-Sleep -Milliseconds 300
        $sk2 = Strip $frame; $L2 = LockP $frame; $V2 = VeilP $frame
        $ok = $kept -and $hd -eq 'Pull failed.' -and $sk -eq 4 -and $L -eq 1 -and $Vv -eq 1 -and $sk2 -eq 0 -and $L2 -eq 0 -and $V2 -eq 0 -and $S.boxes.Count -eq 0
        Rec 'R6' ("failed pull run $n (" + $(if ($n -eq 1) { 'fails at once' } else { 'fails after 1.5 s' }) + ')') (V $ok) ("window at {0} s; kept {1} {2:N1} s after the end; heading '{3}'; strip {4} (451 failure panel = 4); locked {5} veil {6}; output '{7}'; after Close strip {8} locked {9} veil {10}; other windows {11}" -f (F $S.tWin), $kept, ($S.tStop - $S.tEnd), (Esc $hd), $sk, $L, $Vv, (Tail ($out -replace "`r`n", ' | ') 160), $sk2, $L2, $V2, $S.boxes.Count)
        Dump $S "R6 run $n"
        Clean-Up
    }
    Slow 0 10000000; G $Work @('pull', '-q', '--ff-only') | Out-Null; Refresh-Wait $frame
    # 451 regression: PUSH-FAIL (the remote's pre-receive hook refuses): error view, strip 4, taskbar 3
    $refuse = "$Remote\hooks\pre-receive"
    [IO.File]::WriteAllText($refuse, "#!/bin/sh`necho 'fixture refuses this push' >&2`nexit 1`n", $Enc)
    try {
        Commit-In $Work 'R6 push refused'; Refresh-Wait $frame; Slow 1500 30000
        $t0 = Start-Form 'CM_PUSH'
        $S = Watch-Run $t0 @{ Observe = 3.0; Timeout = 30 }
        $pw = $S.pw
        $hd = PwTextAny $pw $PwId.Heading; $note = PwTextAny $pw $PwId.Note; $out = PwTextAny $pw $PwId.Output
        $sk = Strip $frame; $tb = Taskbar $frame; $L = LockP $frame
        $shot = if (PwVis $pw) { Snap $pw 'r6_push_failed' } else { '' }
        Close-Pw $pw; Start-Sleep -Milliseconds 300
        $ok = (PwVis $pw) -eq $false -and $hd -like 'Push failed*' -and $out -like '*fixture refuses this push*' -and $note -like '*refused*' -and $sk -eq 4 -and $tb -eq 3 -and $L -eq 1 -and (Strip $frame) -eq 0 -and (Taskbar $frame) -eq 0 -and (LockP $frame) -eq 0
        Rec '451' 'PUSH-FAIL regression' (V $ok) ("heading '{0}'; note '{1}'; output has the remote's line {2}; strip {3}; taskbar {4}; locked {5}; after Close strip {6} taskbar {7} locked {8}; {9}" -f (Esc $hd), (Tail $note 120), ($out -like '*fixture refuses this push*'), $sk, $tb, $L, (Strip $frame), (Taskbar $frame), (LockP $frame), $shot)
        Dump $S 'PUSH-FAIL'
    }
    finally { Remove-Item -LiteralPath $refuse -Force -ErrorAction SilentlyContinue }
    Slow 0 10000000; G $Work @('push', '-q', 'origin', 'main') | Out-Null; Clean-Up; Refresh-Wait $frame
}
function Row-R7([string]$Label) {
    $ops = @(@{ N = 'stage all'; C = 'CM_STAGEALL'; F = { (([Tc449]::Prop($frame, 'TcGit.Staged')) -ge 1) } }, @{ N = 'unstage all'; C = 'CM_UNSTAGEALL'; F = { (([Tc449]::Prop($frame, 'TcGit.Staged')) -eq 0) } }, @{ N = 'stage all again'; C = 'CM_STAGEALL'; F = { (([Tc449]::Prop($frame, 'TcGit.Staged')) -ge 1) } })
    [IO.File]::WriteAllText("$Work\quick.txt", "quick`n", $Enc)
    Repo-Cmd $frame 'CM_FILESTATUS'; Refresh-Wait $frame
    foreach ($o in $ops) {
        $f0 = [P461]::Focus($frame); $a0 = [P461]::Active($frame)
        $t0 = [Diagnostics.Stopwatch]::StartNew()
        Repo-Cmd $frame $o.C
        $S = Watch-Run $t0 @{ After = 5.0; Timeout = 12 }
        $f1 = [P461]::Focus($frame); $a1 = [P461]::Active($frame)
        $done = & $o.F
        if ($Label -like 'option off*') {
            # the option off: a run of 0.3 s or more keeps its window (FR-013) and the lock until Close;
            # a quicker one leaves nothing but the status note (probe fix 10)
            $pw = $S.pw
            if ($pw -ne [IntPtr]::Zero -and (PwVis $pw)) {
                $note = PwTextAny $pw $PwId.Note; $head = PwTextAny $pw $PwId.Heading; $lk = LockP $frame
                Close-Pw $pw; Start-Sleep -Milliseconds 300; $lk2 = LockP $frame
                $ok = $note -like '*turned off*' -and $head -notlike '*...' -and $lk -eq 1 -and $lk2 -eq 0 -and $S.tNote1 -lt 0 -and $done -and $f0 -eq $f1 -and $a0 -eq $a1
                Rec 'R7' "$Label $($o.N)" (V $ok) ("ran 0.3 s or more: kept; heading '{0}'; note '{1}'; locked {2}; after Close locked {3}; status note ever {4}; result {5}" -f (Esc $head), (Esc $note), $lk, $lk2, ($S.tNote1 -ge 0), $done)
            }
            else {
                $ok = $S.pw -eq [IntPtr]::Zero -and $S.tNote1 -ge 0 -and $done -and $f0 -eq $f1 -and $a0 -eq $a1
                Rec 'R7' "$Label $($o.N)" (V $ok) ("quicker than 0.3 s: window {0}; status note {1}; result {2}" -f ($S.pw -ne [IntPtr]::Zero), ($S.tNote1 -ge 0), $done)
            }
            Dump $S "R7 $($o.N)"
            continue
        }
        $dur = if ($S.falls.Count) { $S.falls[0] } else { -1 }
        $span = if ($S.tLock1 -ge 0 -and $S.tLock0 -ge 0) { $S.tLock0 - $S.tLock1 } else { -1 }
        $winOk = if ($span -ge 0 -and $span -lt 0.25) { $S.pw -eq [IntPtr]::Zero -and $S.tVeil1 -lt 0 } elseif ($span -gt 0.45) { $S.pw -ne [IntPtr]::Zero -and $S.goneHow -eq 'destroyed' } else { $true }
        $ok = $winOk -and $S.tNote1 -ge 0 -and $S.tNote0 -ge 0 -and ($S.tNote0 - $S.tNote1) -ge 3.6 -and $f0 -eq $f1 -and $a0 -eq $a1 -and $done
        Rec 'R7' "$Label $($o.N)" (V $ok) ("run (lock) {9} s, git ended {0} s after the command; window {1} (wanted only from 0.3 s); veil ever {2}; lock seen {3}; status note {4}..{5}; focus same {6}; active same {7}; result {8}" -f (F $dur), ($S.pw -ne [IntPtr]::Zero), ($S.tVeil1 -ge 0), ($S.tLock1 -ge 0), (F $S.tNote1), (F $S.tNote0), ($f0 -eq $f1), ($a0 -eq $a1), $done, (F $span))
        Dump $S "R7 $($o.N)"
    }
    Repo-Cmd $frame 'CM_UNSTAGEALL'; Idle $frame
    # with the option off this run keeps its window and the lock too: close it, or every later
    # command of the tab is refused (probe fix 11)
    Start-Sleep -Milliseconds 500; Close-Kept
    Remove-Item -LiteralPath "$Work\quick.txt" -Force; Refresh-Wait $frame
}
function Row-R8 {
    $wins = @(); $veils = @(); $veilEnds = @(); $locks = @()
    foreach ($S in $script:R8) {
        if ($S.tWin -ge 0 -and $S.tLock1 -ge 0) { $wins += ($S.tWin - $S.tLock1) }
        if ($S.tVeil1 -ge 0 -and $S.tWin -ge 0) { $veils += ($S.tVeil1 - $S.tWin) }
        if ($S.tVeil0 -ge 0 -and $S.tGone -ge 0) { $veilEnds += ($S.tVeil0 - $S.tGone) }
        if ($S.tLock1 -ge 0) { $locks += $S.tLock1 }
    }
    if (-not $wins.Count) { Rec 'R8' 'window + veil timing' 'FAIL' 'no runs measured'; return }
    $st = { param($a) if (-not $a.Count) { return 'none' }; $m = ($a | Measure-Object -Minimum -Maximum -Average); ('min {0:N3} avg {1:N3} max {2:N3} (n {3})' -f $m.Minimum, $m.Average, $m.Maximum, $m.Count) }
    $ok = @($wins | Where-Object { $_ -lt 0.25 -or $_ -gt 0.5 }).Count -eq 0 -and @($veils | Where-Object { [Math]::Abs($_) -gt 0.12 }).Count -eq 0 -and $veils.Count -eq $wins.Count -and @($veilEnds | Where-Object { [Math]::Abs($_) -gt 0.15 }).Count -eq 0 -and $veilEnds.Count -eq $wins.Count
    Rec 'R8' 'window and veil at ~0.3 s, veil off at the end' (V $ok) ("window after the run's start (lock on): {0}; veil minus window: {1}; veil off minus window gone: {2}; lock on after OK: {3}" -f (& $st $wins), (& $st $veils), (& $st $veilEnds), (& $st $locks))
}
function DetailsMsg { $c = KidAny $frame (Cid 'IDW_DETAILSMSG'); if ($c -eq [IntPtr]::Zero) { return '<no details>' }; return ([Drv098f]::GetText($c, 3000) -replace "`r`n", ' | ') }
function Side { return ('{0}/{1}' -f [Tc449]::Prop($frame, 'TcGit.SideKind'), [Tc449]::Prop($frame, 'TcGit.SideSection')) }
function HistRowY([int]$R) { return (22 + $R * 24 + 12) }
function Row-R9 {
    Repo-Cmd $frame 'CM_HISTORY'; Start-Sleep -Milliseconds 800
    $hist = Kid $frame (Cid 'IDW_HISTORY'); $side = Kid $frame (Cid 'IDW_SIDEBAR'); $chg = Kid $frame (Cid 'IDW_CHANGED')
    if ($hist -eq [IntPtr]::Zero -or $side -eq [IntPtr]::Zero) { Rec 'R9' 'views' 'FAIL' ("history {0} sidebar {1} changed {2}" -f $hist, $side, $chg); return }
    # negative controls (not locked): the same posted input reaches the views
    Post-Click $hist 60 (HistRowY 0); Start-Sleep -Milliseconds 900
    $m0 = DetailsMsg; $fh = [P461]::Focus($frame)
    Post-Key $hist 0x28; Start-Sleep -Milliseconds 900; $m1 = DetailsMsg
    Post-Click $hist 60 (HistRowY 0); Start-Sleep -Milliseconds 900; $m2 = DetailsMsg
    $fChg = [IntPtr]::Zero; if ($chg -ne [IntPtr]::Zero) { Post-Click $chg 40 (22 + 12); Start-Sleep -Milliseconds 400; $fChg = [P461]::Focus($frame) }
    $s0 = Side; Post-Key $side 0x28; Start-Sleep -Milliseconds 600; $s1 = Side; Post-Key $side 0x26; Start-Sleep -Milliseconds 600
    Repo-Cmd $frame 'CM_HISTORY'; Start-Sleep -Milliseconds 600
    Post-Click $hist 60 (HistRowY 0); Start-Sleep -Milliseconds 900
    $ctlHist = $m0 -ne $m1 -and $m2 -eq $m0
    $ctlFocus = $fChg -eq $chg -and $fh -eq $hist
    $ctlSide = $s0 -ne $s1
    Rec 'R9' 'negative control (not locked)' (V ($ctlHist -and $ctlFocus -and $ctlSide)) ("history: posted Down changes the details '{0}' -> '{1}' ({2}), posted click back '{3}'; posted click focuses history {4}, changed list {5}; sidebar posted Down {6} -> {7}" -f (Tail $m0 40), (Tail $m1 40), ($m0 -ne $m1), (Tail $m2 40), ($fh -eq $hist), ($fChg -eq $chg), $s0, $s1)
    foreach ($n in 1..2) {
        Other-Push "R9 run $n"; Refresh-Wait $frame
        Repo-Cmd $frame 'CM_HISTORY'; Start-Sleep -Milliseconds 500; Post-Click $hist 60 (HistRowY 0); Start-Sleep -Milliseconds 900
        Slow 8000 30000
        $script:R9 = @{}
        $t0 = Start-Pull; if (-not $t0) { Rec 'R9' "run $n" 'FAIL' 'no Pull dialog'; continue }
        $S = Watch-Run $t0 @{ After = 2.0; Timeout = 40; At = @(
                @{ Name = 'input'; Ms = 300; Do = { param($pw) $script:R9.M0 = DetailsMsg; $script:R9.F0 = [P461]::Focus($frame); $script:R9.S0 = Side; $script:R9.L = LockP $frame
                        Post-Click $hist 60 (HistRowY 3); Post-Key $hist 0x28; Post-Key $hist 0x22
                        [void][Drv098f]::PostMessageW($hist, 0x0204, [IntPtr]2, [IntPtr](((HistRowY 2) -shl 16) -bor 60)); [void][Drv098f]::PostMessageW($hist, 0x0205, [IntPtr]::Zero, [IntPtr](((HistRowY 2) -shl 16) -bor 60))
                        Post-Key $side 0x28; Post-Click $side 40 60
                        if ($chg -ne [IntPtr]::Zero) { Post-Click $chg 40 34 }
                        "locked $($script:R9.L); posted to history: click row 3, Down, PgDn, right click; sidebar: Down, click; changed list: click" } },
                @{ Name = 'compare'; Ms = 1300; Do = { param($pw) $script:R9.M1 = DetailsMsg; $script:R9.F1 = [P461]::Focus($frame); $script:R9.S1 = Side; $script:R9.Menus = [P461]::Menus($script:id)
                        $script:R9.Known = @(Get-Tops $script:id)
                        foreach ($c in 'CM_FETCH', 'CM_PULL', 'CM_PUSH') { Post-Cmd $frame (Cid $c) }
                        "details same $($script:R9.M0 -eq $script:R9.M1); focus same $($script:R9.F0 -eq $script:R9.F1); sidebar $($script:R9.S0) -> $($script:R9.S1); menus $($script:R9.Menus); posted CM_FETCH, CM_PULL, CM_PUSH" } },
                @{ Name = 'cmds'; Ms = 2300; Do = { param($pw) $new = @(Get-Tops $script:id | Where-Object { $script:R9.Known -notcontains $_ -and [Drv098f]::IsWindowVisible($_) }); $script:R9.NewWins = $new.Count; $script:R9.NewDesc = (($new | ForEach-Object { Tail (WinDesc $_) 120 }) -join ' || ')
                        foreach ($w in $new) { Post-Cmd $w 2 }
                        $script:R9.HeadBeforeEsc = PwTextAny $pw $PwId.Heading
                        Post-Key $pw 0x1B; Post-Cmd $pw 2; [void][Drv098f]::PostMessageW($pw, 0x0112, [IntPtr]0xF060, [IntPtr]::Zero); [void][Drv098f]::PostMessageW($pw, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
                        "new windows after the commands $($script:R9.NewWins) $($script:R9.NewDesc); posted Esc, IDCANCEL, SC_CLOSE, WM_CLOSE to the progress window" } },
                @{ Name = 'escCheck'; Ms = 2900; Do = { param($pw) $script:R9.PwAfterEsc = PwVis $pw; $script:R9.HeadAfterEsc = PwTextAny $pw $PwId.Heading; $script:R9.LockAfterEsc = LockP $frame
                        Post-Cmd $frame (Cid 'CM_NEXTTAB'); "window visible $($script:R9.PwAfterEsc); heading '$($script:R9.HeadAfterEsc)'; locked $($script:R9.LockAfterEsc); posted CM_NEXTTAB" } },
                @{ Name = 'away'; Ms = 3600; Do = { param($pw) $script:R9.TabAway = [Drv098f]::Txt($frame); $script:R9.LockAway = LockP $frame; $script:R9.VeilAway = VeilP $frame; $script:R9.PwAway = PwVis $pw; $script:R9.PropAway = PwHwnd $frame
                        Guard $frame; Post-Cmd $frame (Cid 'CM_HISTORY'); "tab '$(Esc $script:R9.TabAway)'; locked $($script:R9.LockAway); veil $($script:R9.VeilAway); window visible $($script:R9.PwAway); prop $($script:R9.PropAway)" } },
                @{ Name = 'otherHome'; Ms = 4200; Do = { param($pw) Post-Click $hist 60 (HistRowY 0); 'posted click on row 0 of the other tab history' } },
                @{ Name = 'otherDown'; Ms = 5100; Do = { param($pw) $script:R9.Mo0 = DetailsMsg; Post-Key $hist 0x28; 'details ' + (Tail $script:R9.Mo0 40) + '; posted Down' } },
                @{ Name = 'otherCheck'; Ms = 6000; Do = { param($pw) $script:R9.Mo1 = DetailsMsg; Post-Cmd $frame (Cid 'CM_PREVTAB'); "other tab details changed $($script:R9.Mo0 -ne $script:R9.Mo1) ('$(Tail $script:R9.Mo1 40)'); posted CM_PREVTAB" } },
                @{ Name = 'back'; Ms = 6600; Do = { param($pw) $script:R9.TabBack = [Drv098f]::Txt($frame); $script:R9.LockBack = LockP $frame; $script:R9.VeilBack = VeilP $frame; $script:R9.PwBack = PwVis $pw; "tab '$(Esc $script:R9.TabBack)'; locked $($script:R9.LockBack); veil $($script:R9.VeilBack); window visible $($script:R9.PwBack)" } }) }
        $pulled = (Has-Remote)
        $r = $script:R9
        $okIn = $r.L -eq 1 -and $r.M0 -eq $r.M1 -and $r.F0 -eq $r.F1 -and $r.S0 -eq $r.S1 -and $r.Menus -eq 0
        $okCmd = $r.NewWins -eq 0
        $okEsc = $r.PwAfterEsc -and $r.HeadAfterEsc -eq 'Pull...' -and $r.LockAfterEsc -eq 1
        $okTab = $r.TabAway -like 'other *' -and $r.LockAway -eq 0 -and $r.VeilAway -eq 0 -and -not $r.PwAway -and $r.PropAway -eq [IntPtr]::Zero -and $r.Mo0 -ne $r.Mo1 -and $r.TabBack -like 'work *' -and $r.LockBack -eq 1 -and $r.VeilBack -eq 1 -and $r.PwBack
        $okEnd = $pulled -and $S.goneHow -eq 'destroyed' -and $S.tLock0 -ge 0 -and [Math]::Abs($S.tLock0 - $S.tGone) -le 0.15 -and (LockP $frame) -eq 0
        Rec 'R9' "run $n views take no input" (V $okIn) ("locked {0}; details same {1}; focus same {2} ({3}); sidebar {4} -> {5}; popup menus {6}" -f $r.L, ($r.M0 -eq $r.M1), ($r.F0 -eq $r.F1), $r.F1, $r.S0, $r.S1, $r.Menus)
        Rec 'R9' "run $n repo commands refused" (V $okCmd) ("CM_FETCH / CM_PULL / CM_PUSH posted while locked: new windows {0} {1}" -f $r.NewWins, $r.NewDesc)
        Rec 'R9' "run $n Esc/close do nothing" (V $okEsc) ("after Esc, IDCANCEL, SC_CLOSE, WM_CLOSE: visible {0}; heading '{1}'; locked {2}" -f $r.PwAfterEsc, (Esc $r.HeadAfterEsc), $r.LockAfterEsc)
        Rec 'R9' "run $n tab switch works" (V $okTab) ("away: tab '{0}' locked {1} veil {2} window visible {3} prop {4}; other tab's history reacts {5}; back: tab '{6}' locked {7} veil {8} window visible {9}" -f (Esc $r.TabAway), $r.LockAway, $r.VeilAway, $r.PwAway, $r.PropAway, ($r.Mo0 -ne $r.Mo1), (Esc $r.TabBack), $r.LockBack, $r.VeilBack, $r.PwBack)
        Rec 'R9' "run $n end unlocks" (V $okEnd) ("pulled {0}; window {1} at {2}; lock off at {3}; locked now {4} (lock off/on during the run = the probe's tab switch: {5})" -f $pulled, $S.goneHow, (F $S.tGone), (F $S.tLock0), (LockP $frame), $S.lockAgain)
        Dump $S "R9 run $n"
        Back-To-Work; Clean-Up
    }
    Slow 0 10000000
    Rec 'R9' 'real keys / Shift+F10 / Apps key' 'NOT DRIVEN' 'keys are posted WM_KEYDOWN (the filter sees the same message); the real keyboard and the context-menu keys need an input desktop - a person check'
}
function Diff-Body([IntPtr]$Dw) {
    $best = [IntPtr]::Zero; $bestH = 0
    foreach ($c in [Drv098f]::Kids($Dw)) {
        if (-not [Drv098f]::IsWindowVisible($c)) { continue }
        if (([P461]::ExStyle($c) -band 0x80000) -ne 0) { continue }
        $r = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($c, [ref]$r)
        if (($r.Bottom - $r.Top) -gt $bestH) { $best = $c; $bestH = $r.Bottom - $r.Top }
    }
    return $best
}
function Diff-Veil([IntPtr]$Dw) {
    foreach ($c in [Drv098f]::Kids($Dw)) { if ([Drv098f]::Cls($c) -eq 'TandemGitClientWidget' -and ([P461]::ExStyle($c) -band 0x80000) -ne 0 -and [Drv098f]::GetParent($c) -eq $Dw) { return @{ H = $c; Vis = [Drv098f]::IsWindowVisible($c); Rect = [P461]::Rect($c); Cw = [P461]::ClientW($Dw); Ch = [P461]::ClientH($Dw); Vw = [P461]::ClientW($c); Vh = [P461]::ClientH($c) } } }
    return @{ H = [IntPtr]::Zero; Vis = $false }
}
function Diff-Click([IntPtr]$Dw, [IntPtr]$Body, [int]$Row) {
    $rh = [int][Tc449]::Prop($Dw, 'TcGit.RowH'); if ($rh -le 0) { $rh = 20 }
    Post-Click $Body 120 ($Row * $rh + [int]($rh / 2)); Start-Sleep -Milliseconds 250
    return [int][Tc449]::Prop($Dw, 'TcGit.Sel')
}
function Row-R10 {
    [IO.File]::WriteAllText("$Work\diffme.txt", ((1..30 | ForEach-Object { if ($_ -ge 10 -and $_ -le 15) { "line $_ CHANGED for R10" } else { "line $_ of the diff fixture" } }) -join "`n") + "`n", $Enc)
    Refresh-Wait $frame
    Repo-Cmd $frame 'CM_FILESTATUS'; Start-Sleep -Milliseconds 600
    $uns = Kid $frame (Cid 'IDW_UNSTAGED')
    if ($uns -eq [IntPtr]::Zero) { Rec 'R10' 'diff window' 'FAIL' 'unstaged list not visible'; return }
    SendKey $uns 0x24; Start-Sleep -Milliseconds 300
    $known = Get-Tops $script:id
    Repo-Cmd $frame 'CM_SHOWDIFF'
    $dw = Wait-NewWin $script:id $known 8
    if ($dw -eq [IntPtr]::Zero -or [Drv098f]::Cls($dw) -ne 'TandemGitClientDiff') { Rec 'R10' 'diff window' 'FAIL' ("no diff window ({0})" -f $(if ($dw -ne [IntPtr]::Zero) { WinDesc $dw } else { 'none' })); return }
    [void](Wait-Until { [Tc449]::Prop($dw, 'TcGit.Rows') -gt 0 } 8)
    $body = Diff-Body $dw
    # negative control: find the hunk header (selects the hunk: Sel >= 2) and a changed line (Sel 1)
    $hdr = -1; $one = -1
    for ($r = 0; $r -lt 25 -and ($hdr -lt 0 -or $one -lt 0); $r++) { $s = Diff-Click $dw $body $r; if ($s -ge 2 -and $hdr -lt 0) { $hdr = $r }; if ($s -eq 1 -and $one -lt 0 -and $hdr -ge 0) { $one = $r } }
    $selBase = if ($one -ge 0) { Diff-Click $dw $body $one } else { -1 }
    $selHdr = if ($hdr -ge 0) { Diff-Click $dw $body $hdr } else { -1 }
    $selBase = if ($one -ge 0) { Diff-Click $dw $body $one } else { -1 }
    $ctl = $hdr -ge 0 -and $one -ge 0 -and $selHdr -ge 2 -and $selBase -eq 1
    Rec 'R10' 'negative control (not locked)' (V $ctl) ("diff '{0}'; rows {1}; posted click: hunk header row {2} selects {3}, changed line row {4} selects {5}" -f (Esc ([Drv098f]::Txt($dw))), [Tc449]::Prop($dw, 'TcGit.Rows'), $hdr, $selHdr, $one, $selBase)
    if (-not $ctl) { Rec 'R10' 'diff window veiled' 'NOT DRIVEN' 'the negative control did not select - the probe cannot tell'; [void][Drv098f]::PostMessageW($dw, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); return }
    foreach ($n in 1..2) {
        Other-Push "R10 run $n"; Refresh-Wait $frame
        if ($n -eq 2) { [void](Wait-Until { [Tc449]::Prop($dw, 'TcGit.Rows') -gt 0 } 5); $selBase = Diff-Click $dw $body $one }
        Slow 3000 30000
        $script:R10 = @{}
        $t0 = Start-Pull; if (-not $t0) { Rec 'R10' "run $n" 'FAIL' 'no Pull dialog'; continue }
        if ($n -eq 1) {
            $S = Watch-Run $t0 @{ After = 1.5; Timeout = 30; At = @(
                    @{ Name = 'veil'; Ms = 200; Do = { param($pw) $script:R10.V = Diff-Veil $dw; $script:R10.Sel0 = [int][Tc449]::Prop($dw, 'TcGit.Sel'); Post-Click $body 120 ($hdr * [int][Tc449]::Prop($dw, 'TcGit.RowH') + 5); Post-Key $body 0x74; "diff veil visible $($script:R10.V.Vis) rect $($script:R10.V.Rect) size $($script:R10.V.Vw)x$($script:R10.V.Vh) of client $($script:R10.V.Cw)x$($script:R10.V.Ch); sel $($script:R10.Sel0); posted click on the hunk header, F5" } },
                    @{ Name = 'sel'; Ms = 900; Do = { param($pw) $script:R10.Sel1 = [int][Tc449]::Prop($dw, 'TcGit.Sel'); $script:R10.Alive = [Drv098f]::IsWindow($dw); "sel $($script:R10.Sel1); diff window alive $($script:R10.Alive)" } }) }
            $v2 = Diff-Veil $dw
            Start-Sleep -Milliseconds 800
            [void](Wait-Until { [Tc449]::Prop($dw, 'TcGit.Rows') -gt 0 } 5)
            $selAfter = Diff-Click $dw $body $hdr
            $r = $script:R10
            $ok = $r.V.Vis -and $r.V.Vw -eq $r.V.Cw -and $r.V.Vh -eq $r.V.Ch -and $r.Sel0 -eq $r.Sel1 -and $r.Alive -and -not $v2.Vis -and $selAfter -ge 2
            Rec 'R10' 'run 1 diff window veiled, input dropped' (V $ok) ("during: veil visible {0} ({1}x{2} of client {3}x{4}); sel before {5} after posted header click {6}; after the end: veil visible {7}; posted header click selects {8}" -f $r.V.Vis, $r.V.Vw, $r.V.Vh, $r.V.Cw, $r.V.Ch, $r.Sel0, $r.Sel1, $v2.Vis, $selAfter)
            Dump $S 'R10 run 1'
        }
        else {
            $S = Watch-Run $t0 @{ After = 1.5; Timeout = 30; At = @(
                    @{ Name = 'esc'; Ms = 300; Do = { param($pw) $script:R10.Lk = LockP $frame; Post-Key $body 0x1B; "Esc posted to the diff window, repository locked $($script:R10.Lk)" } },
                    @{ Name = 'escCheck'; Ms = 1000; Do = { param($pw) $script:R10.Closed = -not [Drv098f]::IsWindow($dw); "diff window closed $($script:R10.Closed)" } }) }
            Rec 'R10' 'run 2 Esc closes a locked diff window' (V ($script:R10.Closed -and $script:R10.Lk -eq 1)) ("closed {0}; the repository was locked when Esc was posted {1}" -f $script:R10.Closed, $script:R10.Lk)
            Dump $S 'R10 run 2'
        }
        Clean-Up
    }
    if ([Drv098f]::IsWindow($dw)) { [void][Drv098f]::PostMessageW($dw, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 400 }
    Slow 0 10000000
    G $Work @('checkout', '--', 'diffme.txt') | Out-Null; Refresh-Wait $frame
}
function Row-R12-Session-A {
    # a) clean success while the tab is not active: unlocked quietly, nothing shown on return
    foreach ($n in 1..2) {
        Other-Push "R12a run $n"; Refresh-Wait $frame; Slow 2500 30000
        $t0 = Start-Pull
        $S = Watch-Run $t0 @{ After = 0.2; Timeout = 30; StopAfterActions = $true; At = @(@{ Name = 'away'; Ms = 200; Do = { param($pw) Post-Cmd $frame (Cid 'CM_NEXTTAB'); Start-Sleep -Milliseconds 400; "tab '$(Esc ([Drv098f]::Txt($frame)))'; window visible $(PwVis $pw)" } }) }
        [void](Wait-Until { (Has-Remote) } 20); Start-Sleep -Milliseconds 1500
        $awayPw = PwHwnd $frame
        Post-Cmd $frame (Cid 'CM_PREVTAB'); Start-Sleep -Milliseconds 700
        $tab = [Drv098f]::Txt($frame); $pwb = PwHwnd $frame; $L = LockP $frame; $Vv = VeilP $frame
        $ok = $tab -like 'work *' -and $pwb -eq [IntPtr]::Zero -and $L -eq 0 -and $Vv -eq 0 -and -not (PwVis $S.pw)
        Rec 'R12' "a: clean success on an inactive tab run $n" (V $ok) ("back on '{0}': run window prop {1}; old window visible {2} (exists {3}); locked {4} veil {5}; status note {6}" -f (Esc $tab), $pwb, (PwVis $S.pw), [Drv098f]::IsWindow($S.pw), $L, $Vv, (NoteP $frame))
        Dump $S "R12a run $n"
        Back-To-Work; Clean-Up
    }
    # b) a cancel, then the tab left before the cancel ended: kept, shown on return
    Other-Push 'R12b'; Refresh-Wait $frame; Slow 10000 30000
    $t0 = Start-Form 'CM_FETCH'
    $S = Watch-Run $t0 @{ After = 0.2; Timeout = 30; StopAfterActions = $true; At = @(@{ Name = 'cancel+away'; Ms = 500; Do = { param($pw) $c = PwClick $pw $PwId.BtnCancel; Post-Cmd $frame (Cid 'CM_NEXTTAB'); Start-Sleep -Milliseconds 400; "Cancel clicked $c; tab '$(Esc ([Drv098f]::Txt($frame)))'; window visible $(PwVis $pw)" } }) }
    [void](Wait-Until { [P461]::GitKids($script:id) -eq 0 } 15); Start-Sleep -Milliseconds 2000
    $awayVis = PwVis $S.pw; $marked = TabsShot 'r12b_tabs_marked'
    Post-Cmd $frame (Cid 'CM_PREVTAB'); Start-Sleep -Milliseconds 800
    $pwb = PwHwnd $frame; $hd = PwTextAny $pwb $PwId.Heading; $L = LockP $frame; $Vv = VeilP $frame
    Close-Pw $pwb; Start-Sleep -Milliseconds 300
    $L2 = LockP $frame
    Post-Cmd $frame (Cid 'CM_NEXTTAB'); Start-Sleep -Milliseconds 700; $plain = TabsShot 'r12b_tabs_plain'; Post-Cmd $frame (Cid 'CM_PREVTAB'); Start-Sleep -Milliseconds 600
    $diff = Pixels-Differ $marked $plain
    $ok = -not $awayVis -and $pwb -ne [IntPtr]::Zero -and $hd -like 'Fetch was cancelled*' -and $L -eq 1 -and $Vv -eq 1 -and $L2 -eq 0 -and $diff -gt 0
    Rec 'R12' 'b: cancel, tab left; shown on return' (V $ok) ("away: window visible {0}; back: window {1} heading '{2}' locked {3} veil {4}; after Close locked {5}; tab strip pixels differing marked vs plain {6} ({7}, {8})" -f $awayVis, $pwb, (Esc $hd), $L, $Vv, $L2, $diff, $marked, $plain)
    Dump $S 'R12b'
    Back-To-Work; Clean-Up; Slow 0 10000000
}
function Row-R12-Session-B {
    Other-Push 'R12c'; Close-Kept; Refresh-Wait $frame; Slow 2500 30000
    $t0 = Start-Pull
    if (-not $t0) { Rec 'R12' 'c: option off, kept result of an inactive tab' 'FAIL' ('no Pull dialog (locked ' + (LockP $frame) + ')'); Slow 0 10000000; return }
    $S = Watch-Run $t0 @{ After = 0.2; Timeout = 30; StopAfterActions = $true; At = @(@{ Name = 'away'; Ms = 200; Do = { param($pw) Post-Cmd $frame (Cid 'CM_NEXTTAB'); Start-Sleep -Milliseconds 400; "tab '$(Esc ([Drv098f]::Txt($frame)))'; window visible $(PwVis $pw)" } }) }
    [void](Wait-Until { (Has-Remote) } 20); [void](Wait-Until { [P461]::GitKids($script:id) -eq 0 } 10); Start-Sleep -Milliseconds 1500
    $awayVis = PwVis $S.pw; $marked = TabsShot 'r12c_tabs_marked'
    Post-Cmd $frame (Cid 'CM_PREVTAB'); Start-Sleep -Milliseconds 800
    $pwb = PwHwnd $frame; $hd = PwTextAny $pwb $PwId.Heading; $note = PwTextAny $pwb $PwId.Note; $L = LockP $frame; $Vv = VeilP $frame
    Close-Pw $pwb; Start-Sleep -Milliseconds 300
    $L2 = LockP $frame
    Post-Cmd $frame (Cid 'CM_NEXTTAB'); Start-Sleep -Milliseconds 700; $plain = TabsShot 'r12c_tabs_plain'; Post-Cmd $frame (Cid 'CM_PREVTAB'); Start-Sleep -Milliseconds 600
    $diff = Pixels-Differ $marked $plain
    $ok = -not $awayVis -and $pwb -ne [IntPtr]::Zero -and $hd -eq 'Pull finished.' -and $note -eq $TxtKeptOption -and $L -eq 1 -and $Vv -eq 1 -and $L2 -eq 0 -and $diff -gt 0
    Rec 'R12' 'c: option off, kept result of an inactive tab' (V $ok) ("away: window visible {0}; back: window {1} heading '{2}' note '{3}' locked {4} veil {5}; after Close locked {6}; tab strip pixels differing marked vs plain {7}" -f $awayVis, $pwb, (Esc $hd), (Tail $note 60), $L, $Vv, $L2, $diff)
    Dump $S 'R12c'
    Back-To-Work; Clean-Up; Slow 0 10000000
    Rec 'R12' 'the tab mark is the Info icon' 'NOT DRIVEN' ('pixels of the tab strip differ (above); the icon''s look is a person check - shots in ' + $ShotDir)
}
function Row-R11 {
    # the frame's background-fetch timer fires 60 s after the window was created (BackgroundFetchMinutes=1)
    Other-Push 'R11'
    Slow 20000 30000
    $before = @(Relay-Starts).Count
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $got = Wait-Until { @(Relay-Starts).Count -gt $before } 95
    $bgAt = $script:FrameAt.Elapsed.TotalSeconds
    if (-not $got) { Rec 'R11' 'operation during a background fetch' 'NOT DRIVEN' ("no background fetch started within {0:N0} s of the window (relay starts {1})" -f $sw.Elapsed.TotalSeconds, @(Relay-Starts).Count); return }
    $bgLine = (Relay-Starts)[-1]
    Start-Sleep -Milliseconds 1500
    $busy = Busy $frame
    Slow 1500 30000
    $starts0 = @(Relay-Starts).Count
    $t0 = Start-Pull
    if (-not $t0) { Rec 'R11' 'operation during a background fetch' 'FAIL' 'no Pull dialog (refused?)'; return }
    $S = Watch-Run $t0 @{ After = 2.0; Timeout = 40 }
    $starts = @(Relay-Starts)
    $pulled = (Has-Remote)
    $waitSeen = @($S.phases | Where-Object { $_ -eq $TxtWaitBg }).Count -gt 0
    $busyBox = @($S.boxes | Where-Object { $_ -match 'Another operation is running' }).Count
    $ok = $pulled -and $busyBox -eq 0 -and $S.boxes.Count -eq 0 -and $starts.Count -gt $starts0 -and $S.goneHow -eq 'destroyed'
    Rec 'R11' 'pull started while the background fetch runs' (V $ok) ("background fetch started {0:N1} s after the window ('{1}'); tab busy flag then {2}; pull: other windows {3} (busy box {4}); 'Waiting for the background download' seen {5}; relay starts after OK {6}; pulled {7}; window {8} {9} s after the last git exit" -f $bgAt, (Tail $bgLine 60), $busy, $S.boxes.Count, $busyBox, $waitSeen, ($starts.Count - $starts0), $pulled, $S.goneHow, (F ($S.tGone - (LastFall $S $S.tGone))))
    if (-not $waitSeen) { Log '   (the waiting phase is shown only while the cancelled background fetch has not ended; it ended before the window''s 0.3 s - not a failure)' }
    Dump $S 'R11'
    Log ('   relay log: ' + (Esc (((Read-Shared $SlowLog) -split "`n" | Select-Object -Last 4) -join ' / ')))
    Clean-Up; Slow 0 10000000
}

# R13 (review 1 MUST-2): the merge started by the answer to the pull's Merge / Rebase question keeps
# its window with the "asked" note; once per session (the answer is remembered for the repository)
function Row-R13 {
    Commit-In $Work 'R13 local'; Other-Push 'R13 remote'; Refresh-Wait $frame; Slow 600 30000
    $known = @(Get-Tops $script:id)
    $t0 = Start-Pull; if (-not $t0) { Rec 'R13' 'merge after the question' 'FAIL' 'no Pull dialog'; return }
    $q = [IntPtr]::Zero
    [void](Wait-Until { foreach ($h in @(Get-Tops $script:id)) { if ($known -notcontains $h -and [Drv098f]::IsWindowVisible($h) -and (Find-Button $h 'Merge') -ne [IntPtr]::Zero) { $script:q13 = $h; return $true } }; return $false } 30)
    $q = $script:q13
    if (-not $q -or $q -eq [IntPtr]::Zero) { Rec 'R13' 'merge after the question' 'FAIL' 'no Merge / Rebase question'; Clean-Up; return }
    $tq = $t0.Elapsed.TotalSeconds
    Post-Cmd $q 1
    $pw = [IntPtr]::Zero; $ended = $false
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 40) {
        $h = PwHwnd $frame; if ($h -ne [IntPtr]::Zero) { $pw = $h }
        if ($pw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($pw)) { $hd = PwTextAny $pw $PwId.Heading; if ($hd -and $hd -notlike '*...') { $ended = $true; break } }
        if ($sw.Elapsed.TotalSeconds -gt 3 -and -not (Busy $frame) -and $pw -eq [IntPtr]::Zero -and (LockP $frame) -eq 0) { break }
        Start-Sleep -Milliseconds 100
    }
    Start-Sleep -Milliseconds 3000
    $vis = PwVis $pw; $head = if ($pw -ne [IntPtr]::Zero) { PwTextAny $pw $PwId.Heading } else { '' }; $note = if ($pw -ne [IntPtr]::Zero) { PwTextAny $pw $PwId.Note } else { '' }
    $lk = LockP $frame; $vl = VeilP $frame
    $merged = (Rev $Work 'HEAD^2') -eq (Rev $Remote 'main')
    Close-Pw $pw; Start-Sleep -Milliseconds 300
    $lk2 = LockP $frame
    $ok = $ended -and $vis -and $note -like '*asked you a question*' -and $lk -eq 1 -and $vl -eq 1 -and $lk2 -eq 0 -and $merged
    Rec 'R13' 'merge after the question kept' (V $ok) ("question at {0:N2} s, answered Merge; merge run ended {1}; kept 3 s later {2}; heading '{3}'; note '{4}'; locked {5} veil {6}; after Close locked {7}; merge commit {8}" -f $tq, $ended, $vis, (Esc $head), (Esc $note), $lk, $vl, $lk2, $merged)
    Clean-Up
}

# R14 (review 1 MUST-1): a locked diff window opens no context menu (WM_CONTEXTMENU posted - what
# Shift+F10 and the menu key send); after the end the same message opens it (negative control)
function Row-R14 {
    [IO.File]::WriteAllText("$Work\diffme14.txt", ((1..30 | ForEach-Object { if ($_ -ge 10 -and $_ -le 15) { "line $_ CHANGED for R14" } else { "line $_ of the R14 fixture" } }) -join "`n") + "`n", $Enc)
    Refresh-Wait $frame
    Repo-Cmd $frame 'CM_FILESTATUS'; Start-Sleep -Milliseconds 600
    $uns = Kid $frame (Cid 'IDW_UNSTAGED')
    if ($uns -eq [IntPtr]::Zero) { Rec 'R14' 'diff window' 'FAIL' 'unstaged list not visible'; return }
    SendKey $uns 0x24; Start-Sleep -Milliseconds 300
    $known = Get-Tops $script:id
    Repo-Cmd $frame 'CM_SHOWDIFF'
    $dw = Wait-NewWin $script:id $known 8
    if ($dw -eq [IntPtr]::Zero -or [Drv098f]::Cls($dw) -ne 'TandemGitClientDiff') { Rec 'R14' 'diff window' 'FAIL' 'no diff window'; return }
    [void](Wait-Until { [Tc449]::Prop($dw, 'TcGit.Rows') -gt 0 } 8)
    $body = Diff-Body $dw
    Other-Push 'R14 run'; Refresh-Wait $frame; Slow 3000 30000
    $script:R14 = @{}
    $t0 = Start-Pull; if (-not $t0) { Rec 'R14' 'locked diff window' 'FAIL' 'no Pull dialog'; return }
    $S = Watch-Run $t0 @{ After = 1.5; Timeout = 30; At = @(
            @{ Name = 'menu'; Ms = 400; Do = { param($pw) $script:R14.Lk = LockP $frame; [void][Drv098f]::PostMessageW($body, 0x007B, $body, [IntPtr](-1)); "WM_CONTEXTMENU posted to the diff body, locked $($script:R14.Lk)" } },
            @{ Name = 'count'; Ms = 1000; Do = { param($pw) $script:R14.M = [P461]::Menus($script:id); "popup menus $($script:R14.M)" } }) }
    if ($script:R14.M -gt 0) { [void][Drv098f]::PostMessageW($dw, 0x001F, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 300 }
    Start-Sleep -Milliseconds 800
    [void][Drv098f]::PostMessageW($body, 0x007B, $body, [IntPtr](-1)); Start-Sleep -Milliseconds 700
    $after = [P461]::Menus($script:id)
    foreach ($m in 1..3) { if ([P461]::Menus($script:id) -gt 0) { [void][Drv098f]::PostMessageW($dw, 0x001F, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 300 } }
    $ok = $script:R14.Lk -eq 1 -and $script:R14.M -eq 0 -and $after -ge 1
    Rec 'R14' 'locked diff window: no context menu' (V $ok) ("locked when posted {0}; menus while locked {1}; after the end (control) {2}; menus left {3}" -f $script:R14.Lk, $script:R14.M, $after, [P461]::Menus($script:id))
    Rec 'R14' 'Shift+F10 with a real keyboard' 'NOT DRIVEN' 'GetKeyState(VK_SHIFT) is not set by posted messages - a person check'
    [void][Drv098f]::PostMessageW($dw, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 500
    Remove-Item -LiteralPath "$Work\diffme14.txt" -Force; Clean-Up
}

# ---- run -------------------------------------------------------------------------------------------
$fails = 0
$regFile = Join-Path $Scr ('reg_backup_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$hashBefore = (Get-FileHash -LiteralPath $regFile).Hash
Log ("Registry backup {0}; reg export SHA-256 before {1}" -f $regFile, $hashBefore)
$oldGlobal = $env:GIT_CONFIG_GLOBAL
$script:R8 = @()
$script:id = 0
$AllPids = New-Object System.Collections.ArrayList
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    $env:GIT_CONFIG_NOSYSTEM = '1'
    $env:TC451_SLOW_CTL = $Ctl
    $env:TC451_SLOW_LOG = $SlowLog
    Make-Fixture
    Log ("Fixture {0}; slow URL {1}" -f $FxRoot, $script:SlowUrl)

    # ---- session A: the option on (default) ----
    if (@('R1', 'R2', 'R4', 'R5', 'R6', 'R7', 'R8', 'R9', 'R10', 'R12', 'R13', 'R14') | Where-Object { Want $_ }) {
        $script:SessionName = 'A'
        Start-Session 'A (AutoCloseProgress=1)' @{ AutoCloseProgress = 1; BackgroundFetch = 0 }
        [void]$AllPids.Add($script:id)
        Other-Push 'warmup'; Slow 0 10000000
        $t0 = Start-Pull; if ($t0) { Idle $frame; Start-Sleep -Milliseconds 1500; Clean-Up }
        Log ("warm-up pulled: {0}" -f ((Has-Remote)))
        if (Want 'R7') { Row-R7 'option on:' }
        if ((Want 'R1') -or (Want 'R8')) { Row-R1 }
        if ((Want 'R2') -or (Want 'R8')) { Row-R2 }
        if (Want 'R8') { Row-R8 }
        if (Want 'R4') { Row-R4 }
        if (Want 'R5') { Row-R5 }
        if (Want 'R6') { Row-R6 }
        if (Want 'R9') { Row-R9 }
        if (Want 'R10') { Row-R10 }
        if (Want 'R12') { Row-R12-Session-A }
        if (Want 'R14') { Row-R14 }
        if (Want 'R13') { Row-R13 }
        End-Session
    }
    # ---- session B: the option off ----
    if (@('R3', 'R7', 'R12') | Where-Object { Want $_ }) {
        $script:SessionName = 'B'
        Start-Session 'B (AutoCloseProgress=0)' @{ AutoCloseProgress = 0; BackgroundFetch = 0 }
        [void]$AllPids.Add($script:id)
        if (Want 'R3') { Row-R3 }
        if (Want 'R7') { Row-R7 'option off:' }
        if (Want 'R12') { Row-R12-Session-B }
        End-Session
    }
    # ---- session C: the background fetch every minute ----
    if (Want 'R11') {
        $script:SessionName = 'C'
        Slow 20000 30000
        Start-Session 'C (BackgroundFetch=1, 1 min)' @{ AutoCloseProgress = 1; BackgroundFetch = 1; BackgroundFetchMinutes = 1 }
        [void]$AllPids.Add($script:id)
        Row-R11
        End-Session
    }
}
catch {
    Log ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    # only what this probe started: its program instances (by PID) and their git.exe children
    # (each step on its own: a failing one - the system out of commit memory, 2026-12-10 - must not
    # skip the registry restore below; probe fix 8)
    foreach ($p in $Started) {
        try { foreach ($g in @([P461]::GitKidPids($p))) { try { Stop-Process -Id $g -Force -ErrorAction Stop; Log "   stopped git.exe $g (child of $p)" } catch { } } } catch { Log ('   git children not listed: ' + $_.Exception.Message) }
        try { if (Test-Alive $p) { Kill-Mine $p; Log "   stopped the program $p" } } catch { try { Stop-Process -Id $p -Force -ErrorAction Stop; Log "   stopped the program $p (Stop-Process)" } catch { Log ('   COULD NOT STOP the program ' + $p) } }
    }
    $env:GIT_CONFIG_GLOBAL = $oldGlobal
    $env:GIT_CONFIG_NOSYSTEM = $null
    $env:TC451_SLOW_CTL = $null
    $env:TC451_SLOW_LOG = $null
    $ok = $false
    for ($try = 1; $try -le 3 -and -not $ok; $try++) { try { $ok = Restore-Reg $regFile $existed } catch { Log ("   registry restore attempt $try failed: " + $_.Exception.Message); Start-Sleep -Seconds 2 } }
    if (-not $ok) { Log ("REGISTRY NOT RESTORED - restore by hand: reg delete `"$RegKey`" /f, then reg import `"$regFile`"") }
    foreach ($l in $script:Lines) { if ($l -like 'Registry:*') { Add-Content -LiteralPath $ResultFile -Value $l -Encoding ASCII } }
    $after = Join-Path $Scr 'reg_after_restore.reg'
    & cmd.exe /c "reg export `"$RegKey`" `"$after`" /y >nul 2>&1"
    $hashAfter = (Get-FileHash -LiteralPath $after).Hash
    Log ("REGISTRY: export before {0}; export after restore {1}; identical {2}" -f $hashBefore, $hashAfter, ($hashBefore -eq $hashAfter))
    if ($hashBefore -ne $hashAfter) { $fails++ }
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Rec 'BUGRPT' 'bug reports during the run' (V ($newReports.Count -eq 0)) ("{0} {1}" -f $newReports.Count, ($newReports -join ', '))
Log ''
Log 'SUMMARY'
foreach ($g in ($script:Table | Group-Object Row)) {
    $p = @($g.Group | Where-Object { $_.Verdict -eq 'PASS' }).Count; $f = @($g.Group | Where-Object { $_.Verdict -eq 'FAIL' }).Count; $nd = @($g.Group | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Log ('{0,-6} PASS {1}  FAIL {2}  NOT DRIVEN {3}' -f $g.Name, $p, $f, $nd)
}
$failRows = @($script:Table | Where-Object { $_.Verdict -eq 'FAIL' }).Count + $fails
Log ("FAIL rows: {0}" -f $failRows)
exit $failRows
