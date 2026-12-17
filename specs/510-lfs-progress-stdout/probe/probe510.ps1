<#
.SYNOPSIS
    Feature 510 probe: while Git LFS downloads (its meter goes to stdout), the Git Client's progress
    window shows "Downloading Git LFS files" with a value on the bar and counts in the detail line -
    not "Contacting ...".

.DESCRIPTION
    MUST run through tools\run_on_hidden_desktop.ps1 (fix_probe_lib.ps1 refuses the user's desktop).
    Fixture C:\tc510_probe (plain git + git-lfs, no network): a bare remote 'remote.git' with six
    20 MB LFS files, the window's clone 'work' (cloned without smudging - pointers only). In 'work'
    a Git LFS custom standalone transfer agent (slow_lfs_agent.py, Python) copies each object from
    the remote's lfs\objects with a delay, so the download lasts about 9 s.
    GIT_CONFIG_GLOBAL = a fixture file, GIT_CONFIG_NOSYSTEM=1. The program's registry key is backed
    up first and restored at the end (export hashes compared); the saved tabs and the Git path are
    set aside (Set-GcProbeEnv, 466). A tandemcommander.exe this probe did not start is watched for
    during the whole run: when one appears the probe stops and leaves the key alone.

    Rows:
      L1 Fetch LFS Content: after the window first reads "Downloading Git LFS files" no sample reads
         the connecting text; the bar shows a value; the detail reads "n of m"; the taskbar shows a
         value; the objects arrived
      L2 Checkout LFS Files: the files become their content; no "Working..." after a "Checking out
         Git LFS files" sample (the phases seen are listed - the step is short)
      L3 Push of three new LFS files: the pre-push hook's upload meter (stdout) reads "Uploading Git
         LFS files" with a value on the bar; the objects and the branch reach the remote
      EXIT, BUGRPT, REGISTRY
    Pure ASCII. Exit code = FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Tag = '',
    [int]$DelayMs = 1500
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
$ExeDir = Split-Path -Parent $Exe
function Foreign-Tc {
    return @(Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object { $Started -notcontains $_.Id })
}
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs (the probe shares its registry key)'; exit 99 }
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$Scr = 'C:\tc510_probe'
[void][IO.Directory]::CreateDirectory($Scr)
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
$ShotDir = Join-Path $Scr 'shots'
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
$script:ReportsAtStart = @(Reports)
$ResultFile = Join-Path $PSScriptRoot ('result_' + (Get-Date -Format 'yyyy-MM-dd') + $Tag + '.txt')
function Log([string]$s) { Out $s; Add-Content -LiteralPath $ResultFile -Value $s -Encoding ASCII }
Set-Content -LiteralPath $ResultFile -Value ("probe510 started " + (Get-Date -Format s) + "; exe " + $Exe + "; desktop " + [DeskLib098]::Name()) -Encoding ASCII
$script:Table = New-Object System.Collections.ArrayList
function Rec([string]$Row, [string]$Run, [string]$Verdict, [string]$Facts) {
    Log ('ROW {0,-6} {1,-34} {2,-10} {3}' -f $Row, $Run, $Verdict, $Facts)
    [void]$script:Table.Add([pscustomobject]@{ Row = $Row; Run = $Run; Verdict = $Verdict; Facts = $Facts })
}

if (-not ('S510' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
public class Smp510
{
    public double T; public bool PwVis; public string Phase = "", Detail = ""; public int Marquee = -1; public int BarPos = -1; public long Taskbar = -1; public long Busy;
}
public static class S510
{
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr GetPropW(IntPtr h, string name);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern bool IsWindow(IntPtr h);
    [DllImport("user32.dll")] static extern IntPtr GetDlgItem(IntPtr h, int id);
    [DllImport("user32.dll", EntryPoint = "GetWindowLongPtrW")] static extern IntPtr GetWindowLongPtr(IntPtr h, int i);
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("user32.dll", SetLastError = true, CharSet = CharSet.Unicode, EntryPoint = "SendMessageTimeoutW")] static extern IntPtr SendGetText(IntPtr h, uint msg, IntPtr w, [Out] char[] l, uint flags, uint timeout, out IntPtr result);
    static long Prop(IntPtr h, string n) { return GetPropW(h, n).ToInt64(); }
    static string Text(IntPtr h)
    {
        if (h == IntPtr.Zero || !IsWindowVisible(h)) return "";
        var buf = new char[512]; IntPtr r;
        if (SendGetText(h, 0x000D, (IntPtr)512, buf, 2, 500, out r) == IntPtr.Zero) return "?";
        int n = (int)r.ToInt64(); if (n < 0) n = 0; if (n > 511) n = 511;
        return new string(buf, 0, n);
    }
    // samples every 'step' ms for at most 'ms'; stops 'tail' ms after the run is over (not busy, no window)
    public static List<Smp510> Run(IntPtr frame, int ms, int step, int tail)
    {
        var l = new List<Smp510>();
        var sw = System.Diagnostics.Stopwatch.StartNew();
        bool seen = false; double idle = -1;
        while (sw.ElapsedMilliseconds < ms && IsWindow(frame))
        {
            var s = new Smp510();
            s.T = sw.Elapsed.TotalSeconds;
            IntPtr pw = (IntPtr)Prop(frame, "TcGit.ProgressHwnd");
            s.PwVis = pw != IntPtr.Zero && IsWindow(pw) && IsWindowVisible(pw);
            s.Busy = Prop(frame, "TcGit.Busy");
            s.Taskbar = Prop(frame, "TcGit.TaskbarState");
            if (s.PwVis)
            {
                s.Phase = Text(GetDlgItem(pw, 4512));
                s.Detail = Text(GetDlgItem(pw, 4514));
                IntPtr bar = GetDlgItem(pw, 4513);
                if (bar != IntPtr.Zero && IsWindowVisible(bar))
                {
                    s.Marquee = (GetWindowLongPtr(bar, -16).ToInt64() & 0x08) != 0 ? 1 : 0;
                    IntPtr r; if (SendMessageTimeoutW(bar, 0x0408, IntPtr.Zero, IntPtr.Zero, 2, 500, out r) != IntPtr.Zero) s.BarPos = (int)r.ToInt64();
                }
            }
            l.Add(s);
            bool busy = s.PwVis || s.Busy != 0;
            if (busy) { seen = true; idle = -1; }
            else if (seen && idle < 0) idle = s.T;
            if (seen && idle >= 0 && (s.T - idle) * 1000 >= tail) break;
            System.Threading.Thread.Sleep(step);
        }
        return l;
    }
}
'@
}

$PwId = @{ BtnClose = 4545 }
$TxtDown = 'Downloading Git LFS files'
$TxtCheckout = 'Checking out Git LFS files'

# ---- fixture -----------------------------------------------------------------------------------
$FxRoot = $Scr + '\fx'
$Remote = $FxRoot + '\remote.git'
$Src = $FxRoot + '\src'
$Work = $FxRoot + '\work'
$GlobalCfg = $FxRoot + '\global.gitconfig'
$Agent = $Scr + '\slow_lfs_agent.py'
$Enc = New-Object Text.UTF8Encoding($false)
function G([string]$Dir, [string[]]$a) {
    $ErrorActionPreference = 'Continue'
    $out = & git.exe -C $Dir @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " in $Dir failed: " + ($out -join ' ')) }
    return (($out | ForEach-Object { "$_" }) -join "`n")
}
function Fwd([string]$p) { return $p.Replace('\', '/') }
function LfsObjects([string]$Dir) { $d = Join-Path $Dir '.git\lfs\objects'; if (-not (Test-Path -LiteralPath $d)) { return 0 }; return @(Get-ChildItem -LiteralPath $d -Recurse -File).Count }
function IsPointer([string]$File) {
    $b = New-Object byte[] 40
    $fs = [IO.File]::OpenRead($File); try { $n = $fs.Read($b, 0, 40) } finally { $fs.Close() }
    return ([Text.Encoding]::ASCII.GetString($b, 0, $n)).StartsWith('version https://git-lfs')
}
function Make-Fixture {
    if (Test-Path -LiteralPath $FxRoot) { Remove-Item -LiteralPath $FxRoot -Recurse -Force }
    [void][IO.Directory]::CreateDirectory($FxRoot)
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'slow_lfs_agent.py') -Destination $Agent -Force
    $cfg = "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n[advice]`n`tdetachedHead = false`n"
    [IO.File]::WriteAllText($GlobalCfg, $cfg, $Enc)
    G $FxRoot @('init', '-q', '--bare', $Remote) | Out-Null
    G $FxRoot @('init', '-q', '-b', 'main', $Src) | Out-Null
    G $Src @('lfs', 'install', '--local') | Out-Null
    G $Src @('lfs', 'track', '*.bin') | Out-Null
    $buf = New-Object byte[] (20 * 1024 * 1024)
    for ($i = 1; $i -le 6; $i++) {
        for ($k = 0; $k -lt $buf.Length; $k += 4096) { $buf[$k] = [byte]$i; $buf[$k + 1] = [byte]($k % 251) }
        [IO.File]::WriteAllBytes("$Src\big$i.bin", $buf)
    }
    G $Src @('add', '-A') | Out-Null
    G $Src @('commit', '-q', '-m', 'six LFS files') | Out-Null
    G $Src @('remote', 'add', 'origin', $Remote) | Out-Null
    G $Src @('push', '-q', '-u', 'origin', 'main') | Out-Null
    $env:GIT_LFS_SKIP_SMUDGE = '1'
    try { G $FxRoot @('clone', '-q', $Remote, $Work) | Out-Null } finally { $env:GIT_LFS_SKIP_SMUDGE = $null }
    G $Work @('lfs', 'install', '--local') | Out-Null
    $py = (Get-Command python.exe -ErrorAction Stop).Source
    G $Work @('config', 'lfs.standalonetransferagent', 'slow') | Out-Null
    G $Work @('config', 'lfs.customtransfer.slow.path', (Fwd $py)) | Out-Null
    G $Work @('config', 'lfs.customtransfer.slow.args', ('-u ' + (Fwd $Agent) + ' ' + (Fwd "$Remote\lfs\objects") + ' ' + $DelayMs)) | Out-Null
    G $Work @('config', 'lfs.customtransfer.slow.concurrent', 'false') | Out-Null
    $remoteObjs = @(Get-ChildItem -LiteralPath "$Remote\lfs\objects" -Recurse -File).Count
    Log ("Fixture {0}; remote LFS objects {1}; work LFS objects {2}; big1.bin pointer {3}; agent {4} ({5} ms per object)" -f $FxRoot, $remoteObjs, (LfsObjects $Work), (IsPointer "$Work\big1.bin"), $py, $DelayMs)
}

# ---- window helpers ----------------------------------------------------------------------------
function Check-Foreign { $f = @(Foreign-Tc); if ($f.Count) { $script:ForeignSeen = $true; throw ('FOREIGN: a tandemcommander.exe this probe did not start runs (pid ' + (($f | ForEach-Object { $_.Id }) -join ',') + ') - stopped, the key is left alone') } }
function Wait-Until([scriptblock]$Cond, [double]$Seconds = 10) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (& $Cond) { return $true }; Check-Foreign; Start-Sleep -Milliseconds 100 }
    return [bool](& $Cond)
}
function Busy([IntPtr]$Frame) { return [Tc449]::Prop($Frame, 'TcGit.Busy') -ne 0 }
function Idle([IntPtr]$Frame, [int]$Seconds = 40) { Start-Sleep -Milliseconds 300; [void](Wait-Until { -not (Busy $Frame) } $Seconds); Start-Sleep -Milliseconds 300 }
function GuardWork([IntPtr]$Frame) { $t = [Drv098f]::Txt($Frame); if ($t -notlike 'work *') { throw ("SAFETY: expected the work tab, active '" + $t + "'") } }
function Repo-Cmd([IntPtr]$Frame, [string]$Cmd) { GuardWork $Frame; Post-Cmd $Frame (Cid $Cmd) }
function Refresh-Wait([IntPtr]$Frame) { Repo-Cmd $Frame 'CM_REFRESH'; Idle $Frame; Start-Sleep -Milliseconds 300 }
function Find-Button([IntPtr]$W, [string]$Like) {
    foreach ($c in [Drv098f]::Kids($W)) { if ([Drv098f]::Cls($c) -eq 'Button' -and ([Drv098f]::Txt($c) -replace '&', '') -like $Like) { return $c } }
    return [IntPtr]::Zero
}
function PwHwnd([IntPtr]$Frame) { return [IntPtr][Tc449]::Prop($Frame, 'TcGit.ProgressHwnd') }
function KidAny([IntPtr]$Parent, [int]$CtlId) { foreach ($c in [Drv098f]::Kids($Parent)) { if ([Drv098f]::GetDlgCtrlID($c) -eq $CtlId) { return $c } }; return [IntPtr]::Zero }
function PwVis([IntPtr]$W) { return ($W -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($W) -and [Drv098f]::IsWindowVisible($W)) }
function Close-Pw([IntPtr]$W) { if (PwVis $W) { $c = KidAny $W $PwId.BtnClose; if ($c -ne [IntPtr]::Zero) { Click $c }; [void](Wait-Until { -not (PwVis $W) } 3) } }
function Others { return @(Get-Tops $script:id | Where-Object { $c = [Drv098f]::Cls($_); $c -ne $MainClass -and $c -ne $GitFrameClass -and [Tc449]::Prop($_, 'TcGit.Progress') -eq 0 -and [Drv098f]::IsWindowVisible($_) }) }
function Clean-Up {
    $l = PwHwnd $frame; if ($l -ne [IntPtr]::Zero) { Close-Pw $l }
    foreach ($h in @(Others)) { Log ('   leftover window closed: ' + (Tail (WinDesc $h) 300)); Post-Cmd $h 2; Start-Sleep -Milliseconds 300 }
    Idle $frame
}
# the phases in order of appearance, with their sample counts ("A x12 > B x30")
function Phase-Seq($Samples) {
    $seq = New-Object System.Collections.ArrayList
    foreach ($s in $Samples) {
        if (-not $s.PwVis) { continue }
        if ($seq.Count -eq 0 -or $seq[$seq.Count - 1].P -ne $s.Phase) { [void]$seq.Add([pscustomobject]@{ P = $s.Phase; N = 1 }) } else { $seq[$seq.Count - 1].N++ }
    }
    return (($seq | ForEach-Object { "'{0}' x{1}" -f (Esc $_.P), $_.N }) -join ' > ')
}
# runs a command and samples the window until the run is over
function Run-Sampled([string]$Cmd, [int]$Ms = 60000) {
    GuardWork $frame
    Post-Cmd $frame (Cid $Cmd)
    $l = [S510]::Run($frame, $Ms, 50, 1500)
    Check-Foreign
    return , $l
}

# ---- session -----------------------------------------------------------------------------------
$GcKey = "$RegKey\Settings\Plugins Configuration\GITCLIENT"
function Start-Session {
    Set-Config
    Set-GcProbeEnv
    foreach ($k in @{ AutoCloseProgress = 1; BackgroundFetch = 0; QuickSync = 0 }.GetEnumerator()) { & reg.exe add "$GcKey\Options" /v $k.Key /t REG_DWORD /d $k.Value /f | Out-Null }
    $script:StartDir = $Work
    $script:id = Start-Tc $Work
    Start-Sleep -Milliseconds 1200
    $ke = Open-GitFromPanel $script:id (Get-LeftList $script:id)
    $trusted = 0
    $script:frame = [IntPtr]::Zero
    $tsw = [Diagnostics.Stopwatch]::StartNew()
    while ($tsw.Elapsed.TotalSeconds -lt 15) {
        foreach ($h in @(Get-Tops $script:id)) { if ((Find-Button $h 'Trust and Open') -ne [IntPtr]::Zero) { $trusted++; Post-Cmd $h 100; Start-Sleep -Milliseconds 500 } }
        $script:frame = Get-GitFrame $script:id
        if ($script:frame -ne [IntPtr]::Zero -and [Tc449]::Prop($script:frame, 'TcGit.HistoryRows') -gt 0) { break }
        Start-Sleep -Milliseconds 200
    }
    if ($script:frame -eq [IntPtr]::Zero) {
        foreach ($h in @(Get-Tops $script:id)) { Log ('   window: ' + (Tail (WinDesc $h) 600)) }
        throw "no Git window (key '$ke')"
    }
    [void][Tc449]::ShowWindow($script:frame, 9); [Tc449]::Size($script:frame, 1280, 800)
    Idle $script:frame
    GuardWork $script:frame
    Log ("SESSION: pid {0}; Git window '{1}'; trust answered {2}" -f $script:id, (Esc ([Drv098f]::Txt($script:frame))), $trusted)
}
function End-Session {
    if (-not $script:id -or -not (Test-Alive $script:id)) { return }
    [void][Drv098f]::PostMessageW($script:frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not [Drv098f]::IsWindow($script:frame) } 10)
    [void][Drv098f]::PostMessageW((Get-Main $script:id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not (Test-Alive $script:id) } 20)
    $alive = Test-Alive $script:id
    if ($alive) { Log ('   still running at exit: ' + (Tail ((@(Get-Tops $script:id | ForEach-Object { WinDesc $_ })) -join ' || ') 400)); Kill-Mine $script:id }
    Rec 'EXIT' 'program ends cleanly' (V ((-not $alive) -and (ExitCodeOf $script:id) -eq '0x00000000')) ("exit code {0}" -f (ExitCodeOf $script:id))
}

# ---- rows --------------------------------------------------------------------------------------
function Row-L1 {
    Refresh-Wait $frame
    $before = LfsObjects $Work
    $l = Run-Sampled 'CM_LFS_FETCH'
    $vis = @($l | Where-Object { $_.PwVis })
    $down = @($vis | Where-Object { $_.Phase -eq $TxtDown })
    $first = if ($down.Count) { $down[0].T } else { -1 }
    $contactAfter = @($vis | Where-Object { $first -ge 0 -and $_.T -ge $first -and $_.Phase -like 'Contacting*' })
    $contactAll = @($vis | Where-Object { $_.Phase -like 'Contacting*' })
    $bar = @($down | Where-Object { $_.Marquee -eq 0 -and $_.BarPos -gt 0 })
    $detail = @($down | Where-Object { $_.Detail -match '^\d+ of \d+' })
    $task = @($down | Where-Object { $_.Taskbar -eq 1 })
    $after = LfsObjects $Work
    $dur = if ($l.Count) { $l[$l.Count - 1].T } else { 0 }
    $ok = $down.Count -ge 10 -and $contactAfter.Count -eq 0 -and $bar.Count -gt 0 -and $detail.Count -gt 0 -and $task.Count -gt 0 -and $after -ge 6
    $lastDetail = if ($detail.Count) { $detail[$detail.Count - 1].Detail } else { '' }
    $maxBar = ($down | Measure-Object -Property BarPos -Maximum).Maximum
    Rec 'L1' 'Fetch LFS Content: phase, bar, detail' (V $ok) ("samples {0} over {1:N1} s, window visible {2}; '{3}' {4} (from {5:N2} s); contacting {6} (after the first LFS phase {7}); bar value samples {8} (max {9}); detail 'n of m' {10} (last '{11}'); taskbar value {12}; LFS objects {13} -> {14}" -f $l.Count, $dur, $vis.Count, $TxtDown, $down.Count, $first, $contactAll.Count, $contactAfter.Count, $bar.Count, $maxBar, $detail.Count, (Esc $lastDetail), $task.Count, $before, $after)
    Log ('   L1 phases: ' + (Tail (Phase-Seq $l) 900))
    Clean-Up
}
function Row-L2 {
    # (the previous run's lock and veil are held about 1 s after a success - 461 / 503: a command
    # posted in that time is not taken)
    [void](Wait-Until { [Tc449]::Prop($frame, 'TcGit.Locked') -eq 0 -and -not (Busy $frame) } 15)
    Start-Sleep -Milliseconds 2500
    Refresh-Wait $frame
    $l = Run-Sampled 'CM_LFS_CHECKOUT'
    $vis = @($l | Where-Object { $_.PwVis })
    $co = @($vis | Where-Object { $_.Phase -eq $TxtCheckout })
    $first = if ($co.Count) { $co[0].T } else { -1 }
    $workingAfter = @($vis | Where-Object { $first -ge 0 -and $_.T -ge $first -and $_.Phase -like 'Working*' })
    $ptr = @(1..6 | Where-Object { IsPointer "$Work\big$_.bin" }).Count
    $ok = $ptr -eq 0 -and $workingAfter.Count -eq 0
    Rec 'L2' 'Checkout LFS Files' (V $ok) ("files still pointers {0}/6; window visible samples {1}; '{2}' {3}; 'Working...' after it {4}; phases {5}" -f $ptr, $vis.Count, $TxtCheckout, $co.Count, $workingAfter.Count, (Tail (Phase-Seq $l) 400))
    foreach ($h in @(Others)) { Log ('   L2 other window: ' + (Tail (WinDesc $h) 600)) }
    $items = Read-CommandLog $script:id $frame
    if ($items) { foreach ($i in @($items | Where-Object { $_ -match ' lfs ' })) { Log ('   command log (lfs): ' + (Tail $i 300)) } }
    Clean-Up
}
function Row-L3 {
    # three new LFS files, committed outside the window; the push's pre-push hook uploads them through
    # the slow agent and prints Git LFS's "Uploading LFS objects" meter on stdout
    $buf = New-Object byte[] (5 * 1024 * 1024)
    for ($i = 7; $i -le 9; $i++) {
        for ($k = 0; $k -lt $buf.Length; $k += 4096) { $buf[$k] = [byte]$i; $buf[$k + 2] = [byte]($k % 241) }
        [IO.File]::WriteAllBytes("$Work\up$i.bin", $buf)
    }
    G $Work @('add', '-A') | Out-Null
    G $Work @('commit', '-q', '-m', 'three new LFS files') | Out-Null
    $remoteBefore = @(Get-ChildItem -LiteralPath "$Remote\lfs\objects" -Recurse -File).Count
    [void](Wait-Until { [Tc449]::Prop($frame, 'TcGit.Locked') -eq 0 -and -not (Busy $frame) } 15)
    Start-Sleep -Milliseconds 2500
    Refresh-Wait $frame
    GuardWork $frame
    $known = Get-Tops $script:id
    Post-Cmd $frame (Cid 'CM_PUSH')
    $w = Wait-NewWin $script:id $known 6
    if ($w -eq [IntPtr]::Zero) { Rec 'L3' 'Push uploads LFS objects' 'FAIL' 'no Push window'; return }
    Post-Cmd $w 1
    $l = [S510]::Run($frame, 60000, 50, 1500)
    Check-Foreign
    $vis = @($l | Where-Object { $_.PwVis })
    $up = @($vis | Where-Object { $_.Phase -eq 'Uploading Git LFS files' })
    $bar = @($up | Where-Object { $_.Marquee -eq 0 -and $_.BarPos -ge 0 })
    $remoteAfter = @(Get-ChildItem -LiteralPath "$Remote\lfs\objects" -Recurse -File).Count
    $same = (G $Remote @('rev-parse', 'main')) -eq (G $Work @('rev-parse', 'main'))
    $ok = $up.Count -ge 5 -and $bar.Count -gt 0 -and $remoteAfter -eq $remoteBefore + 3 -and $same
    Rec 'L3' 'Push uploads LFS objects' (V $ok) ("samples {0}, window visible {1}; 'Uploading Git LFS files' {2}; bar value samples {3}; remote LFS objects {4} -> {5}; remote main = local {6}" -f $l.Count, $vis.Count, $up.Count, $bar.Count, $remoteBefore, $remoteAfter, $same)
    Log ('   L3 phases: ' + (Tail (Phase-Seq $l) 900))
    Clean-Up
}

# ---- run ---------------------------------------------------------------------------------------
$fails = 0
$script:ForeignSeen = $false
$regFile = Join-Path $Scr ('reg_backup_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$hashBefore = (Get-FileHash -LiteralPath $regFile).Hash
Log ("Registry backup {0}; reg export SHA-256 before {1}" -f $regFile, $hashBefore)
$oldGlobal = $env:GIT_CONFIG_GLOBAL
$script:id = 0
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    $env:GIT_CONFIG_NOSYSTEM = '1'
    Make-Fixture
    Log ("git {0}; {1}" -f (& git.exe --version), (& git.exe lfs version))
    Start-Session
    Row-L1
    Row-L2
    Row-L3
    End-Session
}
catch {
    Log ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    foreach ($p in $Started) {
        try { if (Test-Alive $p) { Kill-Mine $p; Log "   stopped the program $p" } } catch { Log ('   COULD NOT STOP the program ' + $p) }
    }
    $env:GIT_CONFIG_GLOBAL = $oldGlobal
    $env:GIT_CONFIG_NOSYSTEM = $null
    if (@(Foreign-Tc).Count) {
        Log ("REGISTRY NOT RESTORED: a tandemcommander.exe this probe did not start runs - restore $regFile when it has ended (reg delete `"$RegKey`" /f, then reg import)")
        $fails++
    }
    else {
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
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Rec 'BUGRPT' 'bug reports during the run' (V ($newReports.Count -eq 0)) ("{0} {1}" -f $newReports.Count, ($newReports -join ', '))
Log ''
Log 'SUMMARY'
$p = @($script:Table | Where-Object { $_.Verdict -eq 'PASS' }).Count; $f = @($script:Table | Where-Object { $_.Verdict -eq 'FAIL' }).Count; $nd = @($script:Table | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
Log ('PASS {0}  FAIL {1}  NOT DRIVEN {2}' -f $p, $f, $nd)
$failRows = $f + $fails
Log ("FAIL rows: {0}" -f $failRows)
exit $failRows
