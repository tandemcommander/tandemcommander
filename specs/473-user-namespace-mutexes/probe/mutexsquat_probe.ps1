<#
.SYNOPSIS
    Feature 473: named kernel objects another user could create first (squat) and so hang or
    misguide the program's start on a shared host.

.DESCRIPTION
    Up to 0.6.0 the configuration lock, the first-instance mark and the legacy-configuration
    session mark were mutexes Global\TandemCommander<Name>_<SID> with an Everyone descriptor: any
    user of the host could create them first. The probe stands in for that other user: it creates
    the same Global names itself (an Everyone descriptor, the configuration lock owned) and starts
    the program. Since 473 the three objects live in a private namespace bounded by the user's SID
    (boundary "TandemCommanderUser" + SID, alias "TandemCommander"), which only a token holding
    that SID can create.
      CTL       no squat: the main window shows; NS step: the program's objects are in the
                namespace (opened by the probe while it runs)
      LOADSAVE  Global\TandemCommanderLoadSaveRegistry_<SID> held: the main window still shows
                within 40 s, no lock box
      FIRSTCTL  no squat, a leftover %TEMP%\SALF473A.tmp: the TEMP clean-up question appears
                (answered No - nothing is deleted)
      FIRST     Global\TandemCommanderFirstInstance_<SID> exists: the question still appears
      LEGACYCTL no squat, fresh profile, closed normally: the configuration is saved to
                ...\Settings, no ...\0.1
      LEGACY    Global\TandemCommanderLegacyCfgSession_<SID> exists: the same
      TIMEOUT   the probe holds the configuration lock in the namespace (another copy of the
                same user that does not finish): after 15-25 s one box with Retry / Cancel;
                Cancel continues, the main window shows and no second box appears
      TIMEOUTRETRY  the same, Retry pressed and the holder lets go: one box, the start continues
      SAVING    the lock held in the namespace and the configuration marked "Save In Progress" (the
                holder's save running): Cancel - no damaged-configuration box, main window, the
                configuration neither renamed nor removed (review 2)
      SAVEDROP  (review 3) the holder's save stuck with the user menu cleared; Cancel, the holder
                finishes, this copy is closed normally: the menu survives (the session read the
                configuration without the lock and saves nothing back), the notice "may be
                incomplete" was shown, no "Save In Progress" mark is left
      SAVEDROPCTL  the same, the menu not cleared (the reviewer's control: the menu survives on
                every build; the notice and the read-only session are new)
      FALLBACK  Debug seam TC_PROBE_NO_USERNS=1 (namespace unavailable), the old global lock name
                held, a leftover TEMP folder: main window, no TEMP question (fail closed), no lock
                box, a normal close saves to Settings
      NSFOREIGN creating the namespace with a SID the token does not hold is refused (what another
                user would have to do to squat it); own SID: created (control)
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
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
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs (it would share the configuration lock the probe holds)'; exit 99 }

. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')

if (-not ('Sq473' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Threading;
using System.Runtime.InteropServices;
public static class Sq473 {
    [StructLayout(LayoutKind.Sequential)] public struct SA { public int nLength; public IntPtr lpSecurityDescriptor; public int bInheritHandle; }
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateMutexW(ref SA sa, bool owner, string name);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr OpenMutexW(uint access, bool inherit, string name);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool ReleaseMutex(IntPtr h);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateBoundaryDescriptorW(string name, uint flags);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool AddSIDToBoundaryDescriptor(ref IntPtr bd, IntPtr sid);
    [DllImport("kernel32.dll")] static extern void DeleteBoundaryDescriptor(IntPtr bd);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreatePrivateNamespaceW(ref SA sa, IntPtr bd, string alias);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr OpenPrivateNamespaceW(IntPtr bd, string alias);
    [DllImport("kernel32.dll")] static extern bool ClosePrivateNamespace(IntPtr h, uint flags);
    [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool ConvertStringSidToSidW(string s, out IntPtr sid);
    [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool ConvertStringSecurityDescriptorToSecurityDescriptorW(string sddl, uint rev, out IntPtr sd, IntPtr size);

    static SA MakeSA(string sddl) {
        SA sa = new SA(); sa.nLength = Marshal.SizeOf(typeof(SA));
        IntPtr sd; if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl, 1, out sd, IntPtr.Zero)) throw new Exception("sddl " + Marshal.GetLastWin32Error());
        sa.lpSecurityDescriptor = sd; return sa;
    }
    static IntPtr Boundary(string sidText) {
        IntPtr sid; if (!ConvertStringSidToSidW(sidText, out sid)) throw new Exception("sid " + Marshal.GetLastWin32Error());
        IntPtr bd = CreateBoundaryDescriptorW("TandemCommanderUser", 0);
        if (bd == IntPtr.Zero || !AddSIDToBoundaryDescriptor(ref bd, sid)) throw new Exception("boundary " + Marshal.GetLastWin32Error());
        return bd;
    }

    // a holder thread: creates (or opens) the mutex, owns it when asked, keeps it until Stop
    static Thread holder; static ManualResetEvent stop, ready; static string holderResult;
    public static string Hold(string name, bool own, bool inNamespace, string sid) {
        stop = new ManualResetEvent(false); ready = new ManualResetEvent(false); holderResult = "not started";
        holder = new Thread(() => {
            IntPtr ns = IntPtr.Zero, bd = IntPtr.Zero, m = IntPtr.Zero;
            try {
                SA sa = MakeSA("D:(A;;GA;;;WD)");
                if (inNamespace) {
                    bd = Boundary(sid);
                    SA nsa = MakeSA("D:P(A;;GA;;;" + sid + ")(A;;GA;;;SY)");
                    ns = CreatePrivateNamespaceW(ref nsa, bd, "TandemCommander");
                    if (ns == IntPtr.Zero) ns = OpenPrivateNamespaceW(bd, "TandemCommander");
                    if (ns == IntPtr.Zero) { holderResult = "namespace failed " + Marshal.GetLastWin32Error(); ready.Set(); return; }
                }
                m = CreateMutexW(ref sa, own, name);
                int e = Marshal.GetLastWin32Error();
                holderResult = m == IntPtr.Zero ? ("create failed " + e) : (e == 183 ? "opened existing" + (own ? " (owner? no)" : "") : "created" + (own ? ", owned" : ""));
                ready.Set();
                stop.WaitOne();
                if (m != IntPtr.Zero) { if (own) ReleaseMutex(m); CloseHandle(m); }
                if (ns != IntPtr.Zero) ClosePrivateNamespace(ns, 0);
                if (bd != IntPtr.Zero) DeleteBoundaryDescriptor(bd);
            }
            catch (Exception ex) { holderResult = "error " + ex.Message; ready.Set(); }
        });
        holder.IsBackground = true; holder.Start();
        ready.WaitOne(10000);
        return holderResult;
    }
    public static void Release() { if (stop != null) { stop.Set(); holder.Join(10000); stop = null; } }

    // which of the names exist in the namespace (the program's own objects)
    public static string NsObjects(string sid, string[] names) {
        IntPtr bd = Boundary(sid);
        IntPtr ns = OpenPrivateNamespaceW(bd, "TandemCommander");
        if (ns == IntPtr.Zero) { int e = Marshal.GetLastWin32Error(); DeleteBoundaryDescriptor(bd); return "namespace not found (" + e + ")"; }
        string r = "namespace open";
        foreach (string n in names) {
            IntPtr m = OpenMutexW(0x00100000, false, "TandemCommander\\" + n);
            r += "; " + n + " " + (m == IntPtr.Zero ? ("absent " + Marshal.GetLastWin32Error()) : "exists");
            if (m != IntPtr.Zero) CloseHandle(m);
        }
        ClosePrivateNamespace(ns, 0); DeleteBoundaryDescriptor(bd);
        return r;
    }
    public static string TryCreateNamespace(string sid) {
        IntPtr bd = Boundary(sid);
        SA nsa = MakeSA("D:P(A;;GA;;;WD)");
        IntPtr ns = CreatePrivateNamespaceW(ref nsa, bd, "TandemCommander");
        int e = Marshal.GetLastWin32Error();
        if (ns != IntPtr.Zero) ClosePrivateNamespace(ns, 1);
        DeleteBoundaryDescriptor(bd);
        return ns == IntPtr.Zero ? ("refused " + e) : "created";
    }
}
'@
}

$Sid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
$Root = $TempRoot + '\tc473'
$StartDir = $Root + '\start'
$PlantDir = $TempRoot + '\SALF473A.tmp'

function Fresh-Profile { & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1" }
function Key-Exists([string]$k) { & cmd.exe /c "reg query `"$k`" >nul 2>&1"; return ($LASTEXITCODE -eq 0) }

# answers one box by its buttons; never presses Abort (3) - on the TEMP question it deletes folders
#   TEMP question (Abort / Retry / Ignore = Yes / No / Focus): No (4)       -> tag TEMPQ
#   the lock box (Retry 4 + Cancel 2, nothing else): $LockPick              -> tag LOCKBOX
#   anything else: No (7), else OK (1), else closed
function Answer-Box([IntPtr]$H, $Msgs, [int]$LockPick, [string]$When) {
    $btn = Buttons $H
    $ids = @($btn | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) } | Sort-Object)
    $tag = ''; $want = @(7, 1)
    if (($ids -contains 3) -and ($ids -contains 4) -and ($ids -contains 5)) { $tag = 'TEMPQ '; $want = @(4) }
    elseif ($ids.Count -eq 2 -and ($ids -contains 2) -and ($ids -contains 4)) { $tag = 'LOCKBOX '; $want = @($LockPick) }
    elseif ((WinDesc $H) -match 'corrupted|Remove Configuration') { $tag = 'DAMAGED '; $want = @(2) }   # never "Remove Configuration" (1): Exit
    [void]$Msgs.Add($When + $tag + (WinDesc $H))
    $c = $null
    foreach ($id in $want) { $c = $btn | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $id } | Select-Object -First 1; if ($c) { break } }
    if ($c) { Click $c } else { Close-Win $H }
    # row TIMEOUTRETRY: the holder lets go right after Retry was pressed
    if ($tag -eq 'LOCKBOX ' -and $script:ReleaseOnLockBox) { Start-Sleep -Milliseconds 300; [Sq473]::Release(); $script:ReleaseOnLockBox = $false }
    Start-Sleep -Milliseconds 600
}
# starts the program, answers windows until the main window is visible; returns the facts
function Start-Watch([int]$Seconds = 40, [int]$LockPick = 4) {
    $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'T473', '-l', ('"{0}"' -f $StartDir), '-r', ('"{0}"' -f $StartDir), '-p', '1') -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $r = [pscustomobject]@{ Id = $p.Id; MainUp = $false; Exited = $false; Msgs = (New-Object System.Collections.ArrayList); Secs = 0.0 }
    $seen = @{}
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        if (-not (Test-Alive $p.Id)) { $r.Exited = $true; break }
        $main = Get-Main $p.Id
        if ($main -ne [IntPtr]::Zero -and [Drv098f]::IsWindowVisible($main)) { $r.MainUp = $true; break }
        foreach ($h in @(Get-Tops $p.Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) {
            if (-not [Drv098f]::IsWindow($h) -or -not [Drv098f]::IsWindowVisible($h)) { continue }
            $btn = Buttons $h; if (-not $btn.Count) { continue }
            $k = $h.ToInt64()
            if (-not $seen.ContainsKey($k)) { $seen[$k] = $sw.Elapsed.TotalSeconds; continue }
            if ($sw.Elapsed.TotalSeconds - [double]$seen[$k] -lt 0.8) { continue }
            $seen.Remove($k)
            Answer-Box $h $r.Msgs $LockPick ('{0:N1}s ' -f $sw.Elapsed.TotalSeconds)
        }
        Start-Sleep -Milliseconds 150
    }
    $r.Secs = $sw.Elapsed.TotalSeconds
    return $r
}
# after the main window: answers windows (No / OK) for a while, records them
function Serve-After([int]$Id, [double]$Seconds, $Msgs) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); $quiet = $null; $seen = @{}
    while ($sw.Elapsed.TotalSeconds -lt $Seconds -and (Test-Alive $Id)) {
        $w = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and [Drv098f]::IsWindowVisible($_) -and (Buttons $_).Count })
        if (-not $w.Count) { if ($null -eq $quiet) { $quiet = $sw.Elapsed.TotalSeconds }; if ($sw.Elapsed.TotalSeconds - $quiet -gt 4) { break }; Start-Sleep -Milliseconds 200; continue }
        $quiet = $null
        foreach ($h in $w) {
            $k = $h.ToInt64(); if (-not $seen.ContainsKey($k)) { $seen[$k] = $sw.Elapsed.TotalSeconds; continue }
            if ($sw.Elapsed.TotalSeconds - [double]$seen[$k] -lt 0.8) { continue }
            $seen.Remove($k)
            Answer-Box $h $Msgs 4 'after: '
        }
    }
}
# closes the program as a user would (WM_CLOSE), answering Yes / OK; TRUE = it ended by itself
function Close-Normally([int]$Id) {
    if (-not (Test-Alive $Id)) { return $false }
    [void][Drv098f]::PostMessageW((Get-Main $Id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 30 -and (Test-Alive $Id)) {
        foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and [Drv098f]::IsWindowVisible($_) -and (Buttons $_).Count })) {
            $btn = Buttons $h
            if (@($btn | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 3 }).Count) { $c = $btn | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 4 } | Select-Object -First 1 }   # never Abort (3)
            else { $c = $btn | Where-Object { @(6, 1) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1 }
            if ($c) { Click $c }
        }
        Start-Sleep -Milliseconds 300
    }
    $ended = -not (Test-Alive $Id)
    Kill-Mine $Id
    return $ended
}
function Facts($r) {
    $m = if ($r.Msgs.Count) { ($r.Msgs | ForEach-Object { Tail $_ 140 }) -join ' || ' } else { 'no window' }
    return ("main shown {0} after {1:N1} s; exited {2}; windows: {3}" -f $r.MainUp, $r.Secs, $r.Exited, $m)
}
function Has-Box($r, [string]$word) { return @($r.Msgs | Where-Object { $_ -match $word }).Count -gt 0 }

function Row-Start([string]$Case, [string]$Squat, [bool]$Own, [bool]$Plant, [bool]$CheckNs) {
    if (-not (Want $Case)) { return }
    $id = 0
    try {
        Fresh-Profile
        if ($Plant) { NewDir $PlantDir }
        $held = '-'
        if ($Squat) { $held = [Sq473]::Hold(('Global\' + $Squat + '_' + $Sid), $Own, $false, $Sid) }
        $r = Start-Watch 40
        $id = $r.Id
        $ns = ''
        if ($r.MainUp) {
            Serve-After $id 15 $r.Msgs
            if ($CheckNs) { $ns = '; NS: ' + [Sq473]::NsObjects($Sid, @('TandemCommanderLoadSaveRegistry', 'TandemCommanderFirstInstance')) }
        }
        $tempQ = Has-Box $r 'TEMPQ'
        $lockBox = Has-Box $r 'LOCKBOX'
        $ok = $r.MainUp -and -not $lockBox
        if ($Plant) { $ok = $ok -and $tempQ }
        if ($CheckNs) { $ok = $ok -and ($ns -match 'LoadSaveRegistry exists') -and ($ns -match 'FirstInstance exists') }
        Row $Case 'START' (V $ok) ("squat {0}: {1}; TEMP question {2}; {3}{4}" -f $(if ($Squat) { $Squat } else { '-' }), $held, $tempQ, (Facts $r), $ns)
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        if ($id -and (Test-Alive $id)) { Kill-Mine $id }
        [Sq473]::Release()
        if ($Plant -and [IO.Directory]::Exists($LP + $PlantDir)) { [IO.Directory]::Delete($LP + $PlantDir, $true) }
    }
}
function Row-Legacy([string]$Case, [string]$Squat) {
    if (-not (Want $Case)) { return }
    $id = 0
    try {
        Fresh-Profile
        $held = '-'
        if ($Squat) { $held = [Sq473]::Hold(('Global\' + $Squat + '_' + $Sid), $false, $false, $Sid) }
        $r = Start-Watch 40
        $id = $r.Id
        $ended = $false
        if ($r.MainUp) { Serve-After $id 10 $r.Msgs; $ended = Close-Normally $id }
        $set = Key-Exists ($RegKey + '\Settings\Configuration')
        $old = Key-Exists ($RegKey + '\0.1')
        $ok = $r.MainUp -and $ended -and $set -and -not $old
        Row $Case 'CLOSE' (V $ok) ("squat {0}: {1}; closed by itself {2}; saved to Settings {3}; 0.1 written {4}; {5}" -f $(if ($Squat) { $Squat } else { '-' }), $held, $ended, $set, $old, (Facts $r))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        if ($id -and (Test-Alive $id)) { Kill-Mine $id }
        [Sq473]::Release()
    }
}
# TIMEOUT: Cancel (2) on the lock box = continue without waiting; exactly one box in the whole start
# TIMEOUTRETRY: Retry (4), the holder then lets go; exactly one box, the start continues with the lock
function Row-Timeout([string]$Case, [int]$Pick) {
    if (-not (Want $Case)) { return }
    $id = 0
    try {
        Fresh-Profile
        $held = [Sq473]::Hold('TandemCommander\TandemCommanderLoadSaveRegistry', $true, $true, $Sid)
        $script:ReleaseOnLockBox = ($Pick -eq 4)
        $r = Start-Watch 90 $Pick
        $id = $r.Id
        if ($r.MainUp) { Serve-After $id 30 $r.Msgs }
        $boxes = @($r.Msgs | Where-Object { $_ -match 'LOCKBOX' }).Count
        $first = @($r.Msgs | Where-Object { $_ -match '^[0-9]' -and $_ -match 'LOCKBOX' } | ForEach-Object { [double](($_ -split 's ')[0] -replace ',', '.') } | Select-Object -First 1)
        $inTime = $first.Count -and $first[0] -ge 15 -and $first[0] -le 25
        $ok = $r.MainUp -and ($boxes -eq 1) -and $inTime -and (Test-Alive $id)
        Row $Case 'START' (V $ok) ("held in the namespace: {0}; lock boxes {1} (first at {2} s); {3}" -f $held, $boxes, $(if ($first.Count) { $first[0] } else { '-' }), (Facts $r))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        $script:ReleaseOnLockBox = $false
        if ($id -and (Test-Alive $id)) { Kill-Mine $id }
        [Sq473]::Release()
    }
}
# SAVING (review 2): the probe holds the lock in the namespace and the configuration carries the
# "Save In Progress" mark of that holder's running save; Cancel on the lock box: no damaged-
# configuration box (it offers to remove the configuration), the main window shows, the key is
# neither renamed nor removed
function Row-Saving {
    if (-not (Want 'SAVING')) { return }
    $id = 0
    try {
        Fresh-Profile
        & reg.exe add ($RegKey + '\Settings\Version') /v 'Configuration' /t REG_DWORD /d 106 /f | Out-Null
        & reg.exe add ($RegKey + '\Settings\Configuration') /v 'Language' /t REG_SZ /d 'english.slg' /f | Out-Null
        & reg.exe add ($RegKey + '\Settings') /v 'Save In Progress' /t REG_DWORD /d 1 /f | Out-Null
        $held = [Sq473]::Hold('TandemCommander\TandemCommanderLoadSaveRegistry', $true, $true, $Sid)
        $r = Start-Watch 90 2
        $id = $r.Id
        if ($r.MainUp) { Serve-After $id 15 $r.Msgs }
        $lockBox = Has-Box $r 'LOCKBOX'
        $damaged = Has-Box $r 'DAMAGED'
        $kept = Key-Exists ($RegKey + '\Settings\Configuration')
        $renamed = Key-Exists ($RegKey + '\Settings.corrupted.63A7CD13')
        $ok = $r.MainUp -and $lockBox -and -not $damaged -and $kept -and -not $renamed
        Row 'SAVING' 'START' (V $ok) ("held in the namespace: {0}; lock box {1}; damaged-configuration box {2}; Settings\Configuration kept {3}; renamed {4}; {5}" -f $held, $lockBox, $damaged, $kept, $renamed, (Facts $r))
    }
    catch { Row 'SAVING' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        if ($id -and (Test-Alive $id)) { Kill-Mine $id }
        [Sq473]::Release()
    }
}
# FALLBACK (Debug seam TC_PROBE_NO_USERNS=1: the namespace counts as unavailable), with the old global
# lock name held and a leftover TEMP folder: the start is not hung, no TEMP question (not the first
# copy - fail closed), no lock box; a normal close saves to Settings
function Row-Fallback {
    if (-not (Want 'FALLBACK')) { return }
    $id = 0
    try {
        Fresh-Profile
        NewDir $PlantDir
        $held = [Sq473]::Hold(('Global\TandemCommanderLoadSaveRegistry_' + $Sid), $true, $false, $Sid)
        $env:TC_PROBE_NO_USERNS = '1'
        $r = Start-Watch 40
        Remove-Item Env:TC_PROBE_NO_USERNS -ErrorAction SilentlyContinue
        $id = $r.Id
        $ended = $false
        if ($r.MainUp) { Serve-After $id 15 $r.Msgs; $ended = Close-Normally $id }
        $set = Key-Exists ($RegKey + '\Settings\Configuration')
        $tempQ = Has-Box $r 'TEMPQ'
        $lockBox = Has-Box $r 'LOCKBOX'
        $ok = $r.MainUp -and -not $tempQ -and -not $lockBox -and $ended -and $set
        Row 'FALLBACK' 'START' (V $ok) ("seam set; global lock name held: {0}; TEMP question {1}; lock box {2}; closed by itself {3}; saved to Settings {4}; {5}" -f $held, $tempQ, $lockBox, $ended, $set, (Facts $r))
    }
    catch { Row 'FALLBACK' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        Remove-Item Env:TC_PROBE_NO_USERNS -ErrorAction SilentlyContinue
        if ($id -and (Test-Alive $id)) { Kill-Mine $id }
        [Sq473]::Release()
        if ([IO.Directory]::Exists($LP + $PlantDir)) { [IO.Directory]::Delete($LP + $PlantDir, $true) }
    }
}
# SAVEDROP (review 3, the reviewer's reproduction): the holder is stuck in the middle of its save -
# the "Save In Progress" mark set, the user menu key cleared (SaveConfig clears a section before it
# writes it again) and not yet rewritten. Cancel on the lock box; then the holder finishes (menu
# restored, mark removed, lock released); this copy is closed normally (save on exit). PASS = the
# user menu survives, the "settings will not be saved" notice was shown and no mark is left.
# SAVEDROPCTL: the same without clearing the menu (the holder's save had not reached it yet).
function UM-Count { $o = & reg.exe query ($RegKey + '\Settings\User Menu') 2>$null; return @($o | Where-Object { $_ -match '\\User Menu\\[0-9]+$' }).Count }
function Row-SaveDrop([string]$Case, [bool]$Clear) {
    if (-not (Want $Case)) { return }
    $id = 0
    try {
        Fresh-Profile
        $r0 = Start-Watch 40
        $id = $r0.Id
        if ($r0.MainUp) { Serve-After $id 10 $r0.Msgs; [void](Close-Normally $id) }
        $id = 0
        $n0 = UM-Count
        if ($n0 -eq 0) {
            $k = $RegKey + '\Settings\User Menu\1'
            & reg.exe add $k /v 'Item Name' /t REG_SZ /d 'Probe473' /f | Out-Null
            & reg.exe add $k /v 'Command' /t REG_SZ /d 'notepad.exe' /f | Out-Null
            & reg.exe add $k /v 'Execute Through Shell' /t REG_DWORD /d 0 /f | Out-Null
            & reg.exe add $k /v 'Close Shell Window' /t REG_DWORD /d 0 /f | Out-Null
            $n0 = UM-Count
        }
        $um = Join-Path $env:TEMP 'tc473_um.reg'
        & reg.exe export ($RegKey + '\Settings\User Menu') $um /y | Out-Null
        $held = [Sq473]::Hold('TandemCommander\TandemCommanderLoadSaveRegistry', $true, $true, $Sid)
        & reg.exe add ($RegKey + '\Settings') /v 'Save In Progress' /t REG_DWORD /d 1 /f | Out-Null
        if ($Clear) {
            & reg.exe delete ($RegKey + '\Settings\User Menu') /f | Out-Null
            & reg.exe add ($RegKey + '\Settings\User Menu') /f | Out-Null
        }
        $r = Start-Watch 90 2
        $id = $r.Id
        if ($r.MainUp) { Serve-After $id 10 $r.Msgs }
        # the holder finishes its save
        & cmd.exe /c "reg import `"$um`" >nul 2>&1"
        & reg.exe delete ($RegKey + '\Settings') /v 'Save In Progress' /f | Out-Null
        [Sq473]::Release()
        if (Test-Path -LiteralPath $um) { Remove-Item -LiteralPath $um -Force }
        $n1 = UM-Count
        $ended = $false
        if ($r.MainUp) { Start-Sleep -Seconds 2; $ended = Close-Normally $id }
        $n2 = UM-Count
        & cmd.exe /c "reg query `"$RegKey\Settings`" /v `"Save In Progress`" >nul 2>&1"
        $markLeft = ($LASTEXITCODE -eq 0)
        $notice = Has-Box $r 'may be incomplete|ne\\u00FApln'   # the program's language: English, or Czech (the window text is escaped)
        $ok = $r.MainUp -and $ended -and ($n2 -eq $n0) -and $notice -and -not $markLeft
        Row $Case 'CLOSE' (V $ok) ("held: {0}; menu cleared by the holder {1}; user menu items before {2}, after the holder finished {3}, after this copy's close {4}; notice shown {5}; mark left {6}; closed {7}; {8}" -f $held, $Clear, $n0, $n1, $n2, $notice, $markLeft, $ended, (Facts $r))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        if ($id -and (Test-Alive $id)) { Kill-Mine $id }
        [Sq473]::Release()
    }
}
function Row-Foreign {
    if (-not (Want 'NSFOREIGN')) { return }
    try {
        $foreign = [Sq473]::TryCreateNamespace('S-1-5-21-1-2-3-1001')
        $svc = [Sq473]::TryCreateNamespace('S-1-5-19')
        $own = [Sq473]::TryCreateNamespace($Sid)
        $ok = ($foreign -eq 'refused 5') -and ($svc -eq 'refused 5') -and ($own -eq 'created')
        Row 'NSFOREIGN' 'NS' (V $ok) ("boundary with another user's SID: {0}; LocalService: {1}; own SID (control): {2}" -f $foreign, $svc, $own)
    }
    catch { Row 'NSFOREIGN' 'ERROR' 'FAIL' ($_.Exception.Message) }
}

$backup = Join-Path $env:TEMP 'tc473_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Out ("mutexsquat_probe {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; user SID {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, $Sid)
    Out ''
    Row-Foreign
    Row-Start 'CTL' '' $false $false $true
    Row-Start 'LOADSAVE' 'TandemCommanderLoadSaveRegistry' $true $false $false
    Row-Start 'FIRSTCTL' '' $false $true $false
    Row-Start 'FIRST' 'TandemCommanderFirstInstance' $false $true $false
    Row-Legacy 'LEGACYCTL' ''
    Row-Legacy 'LEGACY' 'TandemCommanderLegacyCfgSession'
    Row-Timeout 'TIMEOUT' 2
    Row-Timeout 'TIMEOUTRETRY' 4
    Row-Saving
    Row-SaveDrop 'SAVEDROPCTL' $false
    Row-SaveDrop 'SAVEDROP' $true
    Row-Fallback
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    [Sq473]::Release()
    Start-Sleep -Milliseconds 800
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    if ([IO.Directory]::Exists($LP + $PlantDir)) { [IO.Directory]::Delete($LP + $PlantDir, $true) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
