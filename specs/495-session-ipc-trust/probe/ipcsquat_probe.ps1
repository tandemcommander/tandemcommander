<#
.SYNOPSIS
    Session IPC objects (the process list and the copy-hook memory) and a hostile writer of the
    same session.

.DESCRIPTION
    The process list (mapping, mutex, two events) and the copy-hook mutex, map and paste event were
    session objects with an Everyone GENERIC_ALL descriptor; the readers trusted the item count and
    the mapped size; the copy-hook mutex was waited for without a bound at the start. The probe
    plays the hostile writer of the same session (the run is Medium IL, the same user) and drives:
      DESC       the program's objects: the DACL names no Everyone, names the user, the label is the
                 program's integrity level; the copy-hook objects do not exist (no shell extension)
      COUNTSTART a running copy A, the writer sets the item count to 0xFFFFFFFF: a second copy B
                 starts (main window, no crash)
      COUNTTASKS the writer sets the count to 600: A's Tasks dialog opens and A survives
      SMALL      no copy runs; the writer pre-creates the objects with a 4 KB section claiming 200
                 items: the program starts (main window, no crash)
      SQUATLOW   no copy runs; the writer pre-creates the objects with a Low mandatory label (the
                 stand-in for a lower-IL squatter of an elevated copy's names), then sends BREAK
                 for the started copy through them: the copy is not broken
      HOLD       the writer holds the copy-hook mutex: the start is not hung
      PASTE      a running copy, the writer points the copy-hook map at its main window and fires
                 the paste event: the main window keeps answering (no 5 s freeze)
      BREAKCTL   control: BREAK sent through the program's own objects by the same user at the same
                 level still breaks the copy (the boundary is user + integrity level; a negative
                 control for the rows above - the writer works)
      ACTIVATE   control: "only one instance" still hands a second start to the running copy
                 (-o, title prefix) - the process list still works between copies
    -Naming old = the names up to 0.6.0; new = <base>_<user SID>_<integrity RID hex>.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [ValidateSet('old', 'new')][string]$Naming = 'new',
    [string]$Label,
    [string]$OutFile,
    [string]$Repo,
    [string[]]$Only
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (-not $Repo) { $Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path }
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -eq $_ }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs (it shares the process list the probe writes)'; exit 99 }

. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')

if (-not ('IpcP' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Threading;
using System.Runtime.InteropServices;
public static class IpcP {
    [StructLayout(LayoutKind.Sequential)] public struct SA { public int nLength; public IntPtr lpSecurityDescriptor; public int bInheritHandle; }
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateMutexW(ref SA sa, bool owner, string name);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr OpenMutexW(uint access, bool inherit, string name);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateEventW(ref SA sa, bool manual, bool initial, string name);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr OpenEventW(uint access, bool inherit, string name);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateFileMappingW(IntPtr file, ref SA sa, uint protect, uint hi, uint lo, string name);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr OpenFileMappingW(uint access, bool inherit, string name);
    [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr MapViewOfFile(IntPtr h, uint access, uint hi, uint lo, UIntPtr size);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool UnmapViewOfFile(IntPtr p);
    [DllImport("kernel32.dll", SetLastError = true)] static extern uint WaitForSingleObject(IntPtr h, uint ms);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool ReleaseMutex(IntPtr h);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool SetEvent(IntPtr h);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll")] static extern uint GetTickCount();
    [DllImport("advapi32.dll", SetLastError = true)] static extern uint GetSecurityInfo(IntPtr h, int type, uint info, out IntPtr owner, out IntPtr group, out IntPtr dacl, out IntPtr sacl, out IntPtr sd);
    [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool ConvertSecurityDescriptorToStringSecurityDescriptorW(IntPtr sd, uint rev, uint info, out IntPtr s, out uint len);
    [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool ConvertStringSecurityDescriptorToSecurityDescriptorW(string sddl, uint rev, out IntPtr sd, IntPtr size);
    [DllImport("kernel32.dll")] static extern IntPtr LocalFree(IntPtr p);

    const uint READ_CONTROL = 0x00020000, SYNCHRONIZE = 0x00100000, MUTEX_MODIFY = 0x0001, EVENT_MODIFY = 0x0002;
    const uint FILE_MAP_WRITE = 0x0002, FILE_MAP_READ = 0x0004;
    // CProcessList (pack 4): Version 0, ItemsCount 4, ItemsStateUID 8, Items[500] x 56 from 12,
    // Todo 28012, TodoUID 28016, TodoTimestamp 28020, PID 28024, CommandLineParams 28028
    public const int OFF_COUNT = 4, OFF_TODO = 28012, OFF_TODOUID = 28016, OFF_TODOTS = 28020, OFF_PID = 28024;
    // CSalShExtSharedMem (pack 4): SalamanderMainWnd 548 (UINT64), PostMsgIndex 556
    public const int OFF_MAINWND = 548, OFF_POSTIDX = 556;

    static SA MakeSA(string sddl) {
        SA sa = new SA(); sa.nLength = Marshal.SizeOf(typeof(SA));
        IntPtr sd; if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl, 1, out sd, IntPtr.Zero)) throw new Exception("sddl " + Marshal.GetLastWin32Error());
        sa.lpSecurityDescriptor = sd; return sa;
    }
    static IntPtr OpenKind(string kind, uint access, string name) {
        if (kind == "mutex") return OpenMutexW(access, false, name);
        if (kind == "event") return OpenEventW(access, false, name);
        return OpenFileMappingW(access, false, name);
    }
    // the object's owner, DACL and label as SDDL, or "absent <error>"
    public static string Sddl(string kind, string name) {
        IntPtr h = OpenKind(kind, READ_CONTROL, name);
        if (h == IntPtr.Zero) return "absent " + Marshal.GetLastWin32Error();
        IntPtr o, g, d, s, sd;
        uint e = GetSecurityInfo(h, 6, 0x1 | 0x4 | 0x10, out o, out g, out d, out s, out sd);
        CloseHandle(h);
        if (e != 0) return "unreadable " + e;
        IntPtr str; uint len;
        string r = "?";
        if (ConvertSecurityDescriptorToStringSecurityDescriptorW(sd, 1, 0x1 | 0x4 | 0x10, out str, out len)) { r = Marshal.PtrToStringUni(str); LocalFree(str); }
        LocalFree(sd);
        return r;
    }
    public static bool Exists(string kind, string name) {
        IntPtr h = OpenKind(kind, SYNCHRONIZE, name);
        if (h == IntPtr.Zero) h = OpenKind(kind, READ_CONTROL, name);
        if (h == IntPtr.Zero) return Marshal.GetLastWin32Error() != 2;
        CloseHandle(h); return true;
    }

    // writes DWORDs / QWORDs (offset -> value) into the mapping under the mutex
    public static string Write(string mutexName, string mapName, int[] offsets, ulong[] values, int[] sizes) {
        IntPtr m = OpenMutexW(SYNCHRONIZE | MUTEX_MODIFY, false, mutexName);
        if (m == IntPtr.Zero) return "mutex not opened " + Marshal.GetLastWin32Error();
        IntPtr f = OpenFileMappingW(FILE_MAP_WRITE | FILE_MAP_READ, false, mapName);
        if (f == IntPtr.Zero) { int e = Marshal.GetLastWin32Error(); CloseHandle(m); return "mapping not opened " + e; }
        IntPtr v = MapViewOfFile(f, FILE_MAP_WRITE | FILE_MAP_READ, 0, 0, UIntPtr.Zero);
        if (v == IntPtr.Zero) { int e = Marshal.GetLastWin32Error(); CloseHandle(f); CloseHandle(m); return "view failed " + e; }
        uint w = WaitForSingleObject(m, 5000);
        if (w != 0 && w != 0x80) { UnmapViewOfFile(v); CloseHandle(f); CloseHandle(m); return "mutex wait " + w; }
        for (int i = 0; i < offsets.Length; i++) {
            if (sizes[i] == 8) Marshal.WriteInt64(v, offsets[i], (long)values[i]);
            else Marshal.WriteInt32(v, offsets[i], unchecked((int)(uint)values[i]));
        }
        ReleaseMutex(m);
        UnmapViewOfFile(v); CloseHandle(f); CloseHandle(m);
        return "written";
    }
    public static uint ReadDword(string mapName, int offset) {
        IntPtr f = OpenFileMappingW(FILE_MAP_READ, false, mapName);
        if (f == IntPtr.Zero) return 0xFFFFFFFF;
        IntPtr v = MapViewOfFile(f, FILE_MAP_READ, 0, 0, UIntPtr.Zero);
        uint r = v == IntPtr.Zero ? 0xFFFFFFFF : (uint)Marshal.ReadInt32(v, offset);
        if (v != IntPtr.Zero) UnmapViewOfFile(v);
        CloseHandle(f); return r;
    }
    public static string Fire(string eventName) {
        IntPtr e = OpenEventW(SYNCHRONIZE | EVENT_MODIFY, false, eventName);
        if (e == IntPtr.Zero) return "event not opened " + Marshal.GetLastWin32Error();
        bool ok = SetEvent(e); CloseHandle(e);
        return ok ? "fired" : "SetEvent failed";
    }
    public static uint Tick() { return GetTickCount(); }

    // squatting: the objects created first by the writer with 'sddl', kept until Unsquat
    static System.Collections.Generic.List<IntPtr> held = new System.Collections.Generic.List<IntPtr>();
    public static string Squat(string mutexName, string mapName, string ev1, string ev2, string sddl, uint mapSize, uint count) {
        SA sa = MakeSA(sddl);
        string r = "";
        IntPtr m = CreateMutexW(ref sa, false, mutexName); r += "mutex " + (m == IntPtr.Zero ? "failed " + Marshal.GetLastWin32Error() : "created"); if (m != IntPtr.Zero) held.Add(m);
        IntPtr f = CreateFileMappingW(new IntPtr(-1), ref sa, 0x04, 0, mapSize, mapName);
        r += "; mapping(" + mapSize + ") " + (f == IntPtr.Zero ? "failed " + Marshal.GetLastWin32Error() : "created");
        if (f != IntPtr.Zero) {
            held.Add(f);
            IntPtr v = MapViewOfFile(f, FILE_MAP_WRITE | FILE_MAP_READ, 0, 0, UIntPtr.Zero);
            if (v != IntPtr.Zero) { Marshal.WriteInt32(v, 0, 1); Marshal.WriteInt32(v, OFF_COUNT, (int)count); UnmapViewOfFile(v); }
        }
        IntPtr e1 = CreateEventW(ref sa, true, false, ev1); r += "; events " + (e1 == IntPtr.Zero ? "failed " + Marshal.GetLastWin32Error() : "created"); if (e1 != IntPtr.Zero) held.Add(e1);
        IntPtr e2 = CreateEventW(ref sa, true, false, ev2); if (e2 != IntPtr.Zero) held.Add(e2);
        return r;
    }
    public static void Unsquat() { foreach (IntPtr h in held) CloseHandle(h); held.Clear(); }

    // a holder thread: creates (or opens) the mutex and owns it until Release
    static Thread holder; static ManualResetEvent stop, ready; static string holderResult;
    public static string Hold(string name) {
        stop = new ManualResetEvent(false); ready = new ManualResetEvent(false); holderResult = "not started";
        holder = new Thread(() => {
            IntPtr m = IntPtr.Zero;
            try {
                SA sa = MakeSA("D:(A;;GA;;;WD)");
                m = CreateMutexW(ref sa, true, name);
                int e = Marshal.GetLastWin32Error();
                bool owned = m != IntPtr.Zero && (e != 183 || WaitForSingleObject(m, 3000) == 0);
                holderResult = m == IntPtr.Zero ? ("create failed " + e) : ((e == 183 ? "opened existing" : "created") + (owned ? ", owned" : ", NOT owned"));
                ready.Set();
                stop.WaitOne();
                if (m != IntPtr.Zero) { if (owned) ReleaseMutex(m); CloseHandle(m); }
            }
            catch (Exception ex) { holderResult = "error " + ex.Message; ready.Set(); }
        });
        holder.IsBackground = true; holder.Start();
        ready.WaitOne(10000);
        return holderResult;
    }
    public static void Release() { if (stop != null) { stop.Set(); holder.Join(10000); stop = null; } }
}
'@
}

$Sid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
$IlRid = 0x2000   # the run's level (Medium); the probe refuses to run at another level
$ilLine = (& "$env:SystemRoot\System32\whoami.exe" /groups | Select-String -Pattern 'S-1-16-(\d+)' | Select-Object -First 1)
if ($ilLine -and $ilLine.Matches[0].Groups[1].Value -ne '8192') { Write-Output ('REFUSED: the probe expects Medium IL, found ' + $ilLine.Matches[0].Value); exit 98 }
function N([string]$base) { if ($Naming -eq 'old') { return $base } else { return ('{0}_{1}_{2:X}' -f $base, $Sid, $IlRid) } }
$PL = N 'TandemCommander01ProcessList'
$PLM = N 'TandemCommander01ProcessListMutex'
$PLE = N 'TandemCommander01ProcessListEvent'
$PLP = N 'TandemCommander01ProcessListEventProcessed'
$CHM = N 'TCExten_SharedMemMutex1'
$CHS = N 'TCExten_SharedMem1'
$CHE = N 'TCExten_DoPasteEvent1'
# the copy-hook names of both namings (absent in both after the fix)
$CHAll = @('TCExten_SharedMemMutex1', 'TCExten_SharedMem1', 'TCExten_DoPasteEvent1') + @('TCExten_SharedMemMutex1', 'TCExten_SharedMem1', 'TCExten_DoPasteEvent1' | ForEach-Object { '{0}_{1}_{2:X}' -f $_, $Sid, $IlRid })
# the fixture lives in its own folder under %TEMP% (never the folder the probe is run from)
$Root = $TempRoot + '\tcipc_fx'
# the crash report box in any language names the issue tracker
$FatalRx = $FatalRx + '|tandemcommander/issues'
$StartDir = $Root + '\start'

function Start-Copy([string]$Title, [string[]]$Extra = @()) {
    $a = @('-t', $Title, '-l', ('"{0}"' -f $StartDir), '-r', ('"{0}"' -f $StartDir), '-p', '1') + $Extra
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    return $p
}
# waits for the main window; answers nothing; returns the facts
function Watch([System.Diagnostics.Process]$P, [int]$Seconds = 40) {
    $r = [pscustomobject]@{ Id = $P.Id; MainUp = $false; Exited = $false; Fatal = $null; Secs = 0.0 }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        if (-not (Test-Alive $P.Id)) { $r.Exited = $true; break }
        $f = Fatal-Win $P.Id; if ($f) { $r.Fatal = $f; break }
        $main = Get-Main $P.Id
        if ($main -ne [IntPtr]::Zero -and [Drv098f]::IsWindowVisible($main)) { $r.MainUp = $true; break }
        Start-Sleep -Milliseconds 150
    }
    $r.Secs = $sw.Elapsed.TotalSeconds
    if ($r.MainUp) { Start-Sleep -Milliseconds 1500; $f = Fatal-Win $P.Id; if ($f) { $r.Fatal = $f } }
    return $r
}
function F($r) { return ("main shown {0} after {1:N1} s; exited {2}{3}" -f $r.MainUp, $r.Secs, $r.Exited, $(if ($r.Fatal) { '; FATAL: ' + (Tail $r.Fatal 160) } else { '' })) }
function Up([string]$Title) { $p = Start-Copy $Title; $r = Watch $p 40; if (-not $r.MainUp -or $r.Fatal) { throw ('copy ' + $Title + ' did not start: ' + (F $r)) }; [void][Drv098f]::Send((Get-Main $p.Id), 0, 0, 0, 20000); Start-Sleep -Milliseconds 1500; return $p }
function Gone([int]$Id) { if (Test-Alive $Id) { Kill-Mine $Id } }
function Cleanup-Reports($Before) { $null = Take-Reports $Before }
# the copy's state some seconds after the hostile write: alive and answering, not broken
function Health([int]$Id, [double]$Seconds = 6) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); $fatal = $null
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (-not (Test-Alive $Id)) { break }; $fatal = Fatal-Win $Id; if ($fatal) { break }; Start-Sleep -Milliseconds 200 }
    $alive = Test-Alive $Id
    $resp = $false; if ($alive -and -not $fatal) { $resp = [Drv098f]::Send((Get-Main $Id), 0, 0, 0, 5000) }
    return [pscustomobject]@{ Alive = $alive; Fatal = $fatal; Resp = $resp }
}
function HF($h) { return ("alive {0}; answers {1}{2}" -f $h.Alive, $h.Resp, $(if ($h.Fatal) { '; FATAL: ' + (Tail $h.Fatal 160) } else { '' })) }

function Row-Desc {
    if (-not (Want 'DESC')) { return }
    $a = $null
    try {
        $a = Up 'TDESC'
        $parts = @(); $ok = $true
        foreach ($o in @(@('mutex', $PLM), @('mapping', $PL), @('event', $PLE), @('event', $PLP))) {
            $s = [IpcP]::Sddl($o[0], $o[1])
            $noWorld = $s -notmatch ';WD\)'
            $user = $s -match [regex]::Escape($Sid)
            $label = $s -match 'S:.*\(ML;[^;]*;N[WRX]+[^;]*;;;(ME|S-1-16-8192)\)'
            $ok = $ok -and $noWorld -and $user -and $label -and ($s -notmatch '^absent')
            $parts += ('{0} {1}: {2}' -f $o[0], $o[1].Substring(0, [Math]::Min(36, $o[1].Length)), $s)
        }
        $ch = @($CHAll | Where-Object { [IpcP]::Exists('mutex', $_) -or [IpcP]::Exists('mapping', $_) -or [IpcP]::Exists('event', $_) })
        $ok = $ok -and ($ch.Count -eq 0)
        Row 'DESC' 'OBJ' (V $ok) (($parts -join ' | ') + ('; copy-hook objects present: {0}' -f $(if ($ch.Count) { $ch -join ', ' } else { 'none' })))
    }
    catch { Row 'DESC' 'ERROR' 'FAIL' ($_.Exception.Message) }
    finally { if ($a) { Gone $a.Id } }
}
function Row-CountStart {
    if (-not (Want 'COUNTSTART')) { return }
    $a = $null; $b = $null; $before = Reports
    try {
        $a = Up 'TCNTA'
        $w = [IpcP]::Write($PLM, $PL, @([IpcP]::OFF_COUNT), @([uint64]4294967295), @(4))
        $b = Start-Copy 'TCNTB'
        $r = Watch $b 40
        $ha = Health $a.Id 2
        $ok = $r.MainUp -and -not $r.Fatal -and -not $r.Exited
        Row 'COUNTSTART' 'START' (V $ok) ("write count 0xFFFFFFFF: {0}; copy B: {1}; copy A: {2}" -f $w, (F $r), (HF $ha))
    }
    catch { Row 'COUNTSTART' 'ERROR' 'FAIL' ($_.Exception.Message) }
    finally { if ($b) { Gone $b.Id }; if ($a) { Gone $a.Id }; Cleanup-Reports $before }
}
function Row-CountTasks {
    if (-not (Want 'COUNTTASKS')) { return }
    $a = $null; $before = Reports
    try {
        $a = Up 'TTASK'
        $w = [IpcP]::Write($PLM, $PL, @([IpcP]::OFF_COUNT), @([uint64]600), @(4))
        $known = Get-Tops $a.Id
        Post-Cmd (Get-Main $a.Id) 856   # CM_TASKLIST
        $dlg = Wait-NewWin $a.Id $known 8
        $h = Health $a.Id 4
        $dlgText = if ($dlg -and $dlg -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($dlg)) { WinDesc $dlg } else { 'no dialog' }
        $ok = $h.Alive -and -not $h.Fatal -and $h.Resp -and ($dlgText -ne 'no dialog') -and ($dlgText -notmatch $FatalRx)
        if ($dlg -and $dlg -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($dlg)) { Close-Win $dlg; Start-Sleep -Milliseconds 500 }
        Row 'COUNTTASKS' 'TASKS' (V $ok) ("write count 600: {0}; Tasks dialog: {1}; copy A: {2}" -f $w, (Tail $dlgText 120), (HF $h))
    }
    catch { Row 'COUNTTASKS' 'ERROR' 'FAIL' ($_.Exception.Message) }
    finally { if ($a) { Gone $a.Id }; Cleanup-Reports $before }
}
function Row-Small {
    if (-not (Want 'SMALL')) { return }
    $a = $null; $before = Reports
    try {
        $sq = [IpcP]::Squat($PLM, $PL, $PLE, $PLP, 'D:(A;;GA;;;WD)', 4096, 200)
        $a = Start-Copy 'TSMALL'
        $r = Watch $a 40
        $ok = $r.MainUp -and -not $r.Fatal -and -not $r.Exited
        Row 'SMALL' 'START' (V $ok) ("pre-created, 4 KB section claiming 200 items: {0}; {1}" -f $sq, (F $r))
    }
    catch { Row 'SMALL' 'ERROR' 'FAIL' ($_.Exception.Message) }
    finally { if ($a) { Gone $a.Id }; [IpcP]::Unsquat(); Cleanup-Reports $before }
}
function Row-SquatLow {
    if (-not (Want 'SQUATLOW')) { return }
    $a = $null; $before = Reports
    try {
        $sq = [IpcP]::Squat($PLM, $PL, $PLE, $PLP, 'D:(A;;GA;;;WD)S:(ML;;NW;;;LW)', 65536, 0)
        $a = Start-Copy 'TSQUAT'
        $r = Watch $a 40
        if (-not $r.MainUp) { throw ('the copy did not start: ' + (F $r)) }
        Start-Sleep -Milliseconds 1500
        $uid = [IpcP]::ReadDword($PL, [IpcP]::OFF_TODOUID)
        $w = [IpcP]::Write($PLM, $PL, @([IpcP]::OFF_TODO, [IpcP]::OFF_TODOUID, [IpcP]::OFF_TODOTS, [IpcP]::OFF_PID), @([uint64]2, [uint64]($uid + 1), [uint64][IpcP]::Tick(), [uint64]$a.Id), @(4, 4, 4, 4))
        $fire = [IpcP]::Fire($PLE)
        $h = Health $a.Id 6
        $ok = $h.Alive -and -not $h.Fatal -and $h.Resp
        Row 'SQUATLOW' 'BREAK' (V $ok) ("pre-created with a Low label: {0}; BREAK through them: {1}, {2}; copy: {3}" -f $sq, $w, $fire, (HF $h))
    }
    catch { Row 'SQUATLOW' 'ERROR' 'FAIL' ($_.Exception.Message) }
    finally { if ($a) { Gone $a.Id }; [IpcP]::Unsquat(); Cleanup-Reports $before }
}
function Row-Hold {
    if (-not (Want 'HOLD')) { return }
    $a = $null; $before = Reports
    try {
        $held = [IpcP]::Hold($CHM)
        $a = Start-Copy 'THOLD'
        $r = Watch $a 40
        $ok = $r.MainUp -and -not $r.Fatal
        Row 'HOLD' 'START' (V $ok) ("copy-hook mutex held: {0}; {1}" -f $held, (F $r))
    }
    catch { Row 'HOLD' 'ERROR' 'FAIL' ($_.Exception.Message) }
    finally { [IpcP]::Release(); if ($a) { Gone $a.Id }; Cleanup-Reports $before }
}
function Row-Paste {
    if (-not (Want 'PASTE')) { return }
    $a = $null; $before = Reports
    try {
        $a = Up 'TPASTE'
        $main = Get-Main $a.Id
        $w = [IpcP]::Write($CHM, $CHS, @([IpcP]::OFF_MAINWND, [IpcP]::OFF_POSTIDX), @([uint64]$main.ToInt64(), [uint64]7), @(8, 4))
        $fire = if ($w -eq 'written') { [IpcP]::Fire($CHE) } else { 'not fired' }
        Start-Sleep -Milliseconds 600
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $resp = [Drv098f]::Send($main, 0, 0, 0, 1500)
        $ms = $sw.ElapsedMilliseconds
        $h = Health $a.Id 1
        $ok = $resp -and $h.Alive -and -not $h.Fatal
        Row 'PASTE' 'FREEZE' (V $ok) ("forged paste: {0}, {1}; WM_NULL answered {2} after {3} ms; copy: {4}" -f $w, $fire, $resp, $ms, (HF $h))
    }
    catch { Row 'PASTE' 'ERROR' 'FAIL' ($_.Exception.Message) }
    finally { if ($a) { Start-Sleep -Seconds 5; Gone $a.Id }; Cleanup-Reports $before }
}
function Row-BreakCtl {
    if (-not (Want 'BREAKCTL')) { return }
    $a = $null; $before = Reports
    try {
        $a = Up 'TBRK'
        $uid = [IpcP]::ReadDword($PL, [IpcP]::OFF_TODOUID)
        $w = [IpcP]::Write($PLM, $PL, @([IpcP]::OFF_TODO, [IpcP]::OFF_TODOUID, [IpcP]::OFF_TODOTS, [IpcP]::OFF_PID), @([uint64]2, [uint64]($uid + 1), [uint64][IpcP]::Tick(), [uint64]$a.Id), @(4, 4, 4, 4))
        $fire = [IpcP]::Fire($PLE)
        $h = Health $a.Id 8
        $broken = (-not $h.Alive) -or [bool]$h.Fatal -or (-not $h.Resp)
        Row 'BREAKCTL' 'BREAK' (V $broken) ("same user, same level, the program's own objects: {0}, {1}; copy: {2}" -f $w, $fire, (HF $h))
    }
    catch { Row 'BREAKCTL' 'ERROR' 'FAIL' ($_.Exception.Message) }
    finally { if ($a) { Gone $a.Id }; Cleanup-Reports $before }
}
function Row-Activate {
    if (-not (Want 'ACTIVATE')) { return }
    $a = $null; $b = $null; $before = Reports
    try {
        $a = Up 'TACTA'
        $b = Start-Copy 'TACTB499' @('-o')
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 20 -and (Test-Alive $b.Id)) { Start-Sleep -Milliseconds 200 }
        $bGone = -not (Test-Alive $b.Id)
        Start-Sleep -Milliseconds 1500
        $title = [Drv098f]::Txt((Get-Main $a.Id))
        $h = Health $a.Id 1
        $ok = $bGone -and $h.Alive -and ($title -match 'TACTB499')
        Row 'ACTIVATE' 'ONEINST' (V $ok) ("second start with -o ended by itself {0} (after {1:N1} s); A's title '{2}'; copy A: {3}" -f $bGone, $sw.Elapsed.TotalSeconds, (Tail $title 60), (HF $h))
    }
    catch { Row 'ACTIVATE' 'ERROR' 'FAIL' ($_.Exception.Message) }
    finally { if ($b) { Gone $b.Id }; if ($a) { Gone $a.Id }; Cleanup-Reports $before }
}

$backup = Join-Path $env:TEMP 'tcipc_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Out ("ipcsquat_probe {0} (naming {1})" -f $Label, $Naming)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; user SID {2}; level 0x{3:X}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, $Sid, $IlRid)
    Out ''
    Row-Desc
    Row-CountStart
    Row-CountTasks
    Row-Small
    Row-SquatLow
    Row-Hold
    Row-Paste
    Row-BreakCtl
    Row-Activate
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    [IpcP]::Release(); [IpcP]::Unsquat()
    Start-Sleep -Milliseconds 800
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
