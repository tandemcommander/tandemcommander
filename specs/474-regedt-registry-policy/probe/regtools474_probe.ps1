<#
.SYNOPSIS
    Feature 474 probe: the Registry Editor plug-in honours the Windows policy DisableRegistryTools -
    with a non-zero value (user or machine) it refuses to open the registry, Find and Export with
    one message; with 0 / no value / another value type it works as before.

.DESCRIPTION
    The policy is set through the Debug seam of feature 474: the probe starts the program with
    TC_PROBE_REGTOOLS_USER_KEY = Software\TcProbe474\Pol\User and
    TC_PROBE_REGTOOLS_MACHINE_KEY = Software\TcProbe474\Pol\Machine (both under HKCU) and writes the
    value DisableRegistryTools there between the rows (the plug-in reads it at every step, so one
    start serves many rows). The real policy keys are never written. A browsing fixture is
    HKCU\Software\TcProbe474\Data\Sub. Against a build without the seam (main before 474) the
    policy is ignored: the blocked rows FAIL - the negative control.

    Rows (U = user value, M = machine value, '-' = absent):
      Start 1 (left panel on a disk folder; paths through Change Directory (862)):
        OPEN-NONE     U - M -         the registry opens, no message
        OPEN-U0       U 0             opens
        OPEN-U1       U 1             exactly one message "disabled by your administrator", the panel stays on disk
        OPEN-U2       U 2             the same
        OPEN-UFFFF    U 0xFFFFFFFF    the same
        OPEN-M1       M 1             the same
        OPEN-U0M1     U 0, M 1        the same (the user's 0 does not lift the machine's block)
        OPEN-USZ      U "1" (REG_SZ)  ignored: opens
        OPEN-UBIN     U 01 00 00 00 (REG_BINARY) blocks
        LIVE-REFRESH  open the registry with no value, set U 1, Ctrl+R (740): one message, the panel leaves the registry
        LIVE-CD       open the registry, set U 1, Change Directory to a subkey: one message, the panel leaves it
      Start 2 (plug-in hot keys, technique of specs/444-plugin-fkey-hotkeys/probe/hk444_probe.ps1:
               Find = Ctrl+Alt+Shift+F, Export = Ctrl+Alt+Shift+E, written into the plug-in's Menu key
               before the start, keys sent to the panel list):
        FIND-NONE     no value: the window "Windows Registry Search" opens (closed again)
        FIND-U1       U 1: the message, no search window
        EXPORT-NONE   no value: the "Export" dialog opens (cancelled)
        EXPORT-U1     U 1: the message, no Export dialog
      Start 3 (left panel given as reg:\HKEY_CURRENT_USER\Software\TcProbe474\Data on the command line):
        START-U1      U 1: one message at start, the panel is not in the registry
    NOT DRIVEN here: the real HKLM / HKCU policy keys (a standard user cannot write them; owed to a
    person on a machine with the Group Policy set).
    MUST run through tools\run_on_hidden_desktop.ps1. The product's registry key is exported,
    restored and verified; the fixture key is removed. Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')

if (-not ('Tc474' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;

public static class Tc474
{
    [StructLayout(LayoutKind.Sequential)] public struct MSG { public IntPtr hwnd; public uint message; public IntPtr wParam, lParam; public uint time; public int x, y; }
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint a, uint b, bool attach);
    [DllImport("user32.dll")] public static extern bool GetKeyboardState(byte[] s);
    [DllImport("user32.dll")] public static extern bool SetKeyboardState(byte[] s);
    [DllImport("user32.dll")] public static extern bool PeekMessageW(out MSG m, IntPtr h, uint a, uint b, uint remove);
    [DllImport("user32.dll", SetLastError = true)] public static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();

    // WM_KEYDOWN + WM_KEYUP (WM_SYSKEY* with Alt) sent to 'h' while the shared key state says
    // Ctrl / Shift / Alt are down (feature 444's technique)
    public static string KeyMods(IntPtr h, int vk, bool ctrl, bool shift, bool alt, uint timeout)
    {
        uint pid; uint tid = GetWindowThreadProcessId(h, out pid); uint me = GetCurrentThreadId();
        MSG m; PeekMessageW(out m, IntPtr.Zero, 0, 0, 0);
        if (!AttachThreadInput(me, tid, true)) return "AttachThreadInput failed";
        string err = "";
        try
        {
            var old = new byte[256];
            GetKeyboardState(old);
            var st = (byte[])old.Clone();
            foreach (int k in new int[] { 0x10, 0x11, 0x12, 0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5 }) st[k] = 0;
            var clean = (byte[])st.Clone();
            if (ctrl) { st[0x11] = 0x80; st[0xA2] = 0x80; }
            if (shift) { st[0x10] = 0x80; st[0xA0] = 0x80; }
            if (alt) { st[0x12] = 0x80; st[0xA4] = 0x80; }
            if (!SetKeyboardState(st)) err = "SetKeyboardState failed";
            else
            {
                IntPtr res;
                uint down = alt ? 0x0104u : 0x0100u, up = alt ? 0x0105u : 0x0101u;
                long lp = alt ? 0x20000001L : 1L;
                if (SendMessageTimeoutW(h, down, (IntPtr)vk, (IntPtr)lp, 0, timeout, out res) == IntPtr.Zero) err = "key-down not answered within the timeout";
                SendMessageTimeoutW(h, up, (IntPtr)vk, (IntPtr)unchecked((int)0xC0000001 | (int)(lp & 0x20000000L)), 0, timeout, out res);
            }
            SetKeyboardState(clean);
        }
        finally { AttachThreadInput(me, tid, false); }
        return err;
    }
}
'@
}

$Root = $TempRoot + '\tc474'
$StartDir = $Root + '\start'
$FixKey = 'Software\TcProbe474'
$PolUser = $FixKey + '\Pol\User'
$PolMachine = $FixKey + '\Pol\Machine'
$DataPath = 'reg:\HKEY_CURRENT_USER\' + $FixKey + '\Data'
$PluginsKey = 'HKCU:\Software\Tandem Commander\Settings\Plugins'
$Refused = 'disabled by your administrator'
$VK_F = 0x46; $VK_E = 0x45
$HK_FIND = 0x10746     # HOTKEY_DIRTY | (Shift|Ctrl|Alt = 7) << 8 | 'F'
$HK_EXPORT = 0x10745   # ... | 'E'

function New-Fixture {
    $hk = [Microsoft.Win32.Registry]::CurrentUser
    foreach ($k in @(($FixKey + '\Data\Sub'), $PolUser, $PolMachine)) { $h = $hk.CreateSubKey($k); $h.Close() }
}
function Remove-Fixture {
    try { [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKeyTree($FixKey, $false) } catch { Out ('Fixture key: ' + $_.Exception.Message) }
}
# one hive's value: $null = absent; an int = REG_DWORD; 'sz' = REG_SZ "1"; 'bin' = REG_BINARY 01 00 00 00
function Set-PolValue([string]$Key, $Value) {
    $h = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($Key)
    try {
        if ($null -eq $Value) { $h.DeleteValue('DisableRegistryTools', $false) }
        elseif ($Value -is [string] -and $Value -eq 'sz') { $h.SetValue('DisableRegistryTools', '1', [Microsoft.Win32.RegistryValueKind]::String) }
        elseif ($Value -is [string] -and $Value -eq 'bin') { $h.SetValue('DisableRegistryTools', [byte[]](1, 0, 0, 0), [Microsoft.Win32.RegistryValueKind]::Binary) }
        else { $h.SetValue('DisableRegistryTools', [int]$Value, [Microsoft.Win32.RegistryValueKind]::DWord) }
    }
    finally { $h.Close() }
}
function Set-Pol($User, $Machine) { Set-PolValue $PolUser $User; Set-PolValue $PolMachine $Machine }
function Same([string]$a, [string]$b) { return [string]::Equals($a.TrimEnd('\'), $b.TrimEnd('\'), [StringComparison]::OrdinalIgnoreCase) }
function InReg([string]$loc) { return $loc -like 'reg:*' }
function CountRefusals($r) { return @($r.Messages | Where-Object { $_ -match $Refused }).Count }
# back to the disk folder (no policy involved)
function To-Disk([int]$Id) { [void](Do-ChangeDir $Id $StartDir); [void](Serve $Id 10) }

function Open-Row([int]$Id, [string]$Case, $User, $Machine, [bool]$Blocked) {
    if (-not (Want $Case)) { return }
    try {
        Set-Pol $User $Machine
        $held = Do-ChangeDir $Id $DataPath
        $r = Serve $Id 15
        $loc = Get-Loc $Id
        $n = CountRefusals $r
        # (the core re-opens Change Directory after any refused typed path - the probe closes it)
        $other = @($r.Messages | Where-Object { $_ -notmatch $Refused -and $_ -ne 'Change Directory dialog opened' }).Count
        if ($Blocked) { $ok = ($n -eq 1) -and ($other -eq 0) -and (Same $loc $StartDir) }
        else { $ok = ($r.Messages.Count -eq 0) -and (Same $loc $DataPath) }
        Row $Case 'OPEN' (V $ok) ("U {0}, M {1}; expected {2}; field held the path {3}; location {4}; refusals {5}; windows: {6}" -f $User, $Machine, $(if ($Blocked) { 'refused' } else { 'opens' }), $held, (Esc $loc), $n, (Msgs $r))
        if ($r.Fatal) { Row $Case 'FATAL' 'FAIL' $r.Fatal }
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { Set-Pol $null $null; if (InReg (Get-Loc $Id)) { To-Disk $Id } }
}

function Live-Row([int]$Id, [string]$Case, [scriptblock]$Act) {
    if (-not (Want $Case)) { return }
    try {
        Set-Pol $null $null
        [void](Do-ChangeDir $Id $DataPath)
        $r0 = Serve $Id 10
        $loc0 = Get-Loc $Id
        if (-not (Same $loc0 $DataPath)) { Row $Case 'SETUP' 'FAIL' ('the registry did not open with no value: ' + (Esc $loc0) + '; windows: ' + (Msgs $r0)); return }
        Set-Pol 1 $null
        & $Act $Id
        $r = Serve $Id 15
        $loc = Get-Loc $Id
        $n = CountRefusals $r
        $ok = ($n -eq 1) -and (-not (InReg $loc))
        Row $Case 'LIVE' (V $ok) ("opened at {0}; U set to 1; location now {1}; refusals {2}; windows: {3}" -f (Esc $loc0), (Esc $loc), $n, (Msgs $r))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { Set-Pol $null $null; if (InReg (Get-Loc $Id)) { To-Disk $Id } }
}

# the Menu\<n> key of the Registry Editor's item 'ItemId', or $null
function Find-RegedtItem([int]$ItemId) {
    if (-not (Test-Path -LiteralPath $PluginsKey)) { return $null }
    foreach ($p in Get-ChildItem -LiteralPath $PluginsKey) {
        $dll = (Get-ItemProperty -LiteralPath $p.PSPath -ErrorAction SilentlyContinue).DLL
        if ($dll -notlike 'regedt*') { continue }
        $menu = Join-Path $p.PSPath 'Menu'
        if (-not (Test-Path -LiteralPath $menu)) { return $null }
        foreach ($m in Get-ChildItem -LiteralPath $menu) {
            if ((Get-ItemProperty -LiteralPath $m.PSPath -ErrorAction SilentlyContinue).ID -eq $ItemId) { return $m.PSPath }
        }
    }
    return $null
}
# sends the key to the panel list; the description of every window that opened (each closed / answered)
function Press([int]$Id, [int]$Vk) {
    $known = Get-Tops $Id
    $ke = [Tc474]::KeyMods((Get-LeftList $Id), $Vk, $true, $true, $true, 4000)
    $w = Wait-NewWin $Id $known 4
    $d = 'no window'
    if ($w -ne [IntPtr]::Zero) {
        $d = WinDesc $w
        $b = Buttons $w | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2 } | Select-Object -First 1
        if ($b) { Click $b } else { Close-Win $w }
        Start-Sleep -Milliseconds 700
    }
    $srv = Serve $Id 10 @(2)
    if ($srv.Messages.Count) { $d += ' || then: ' + (Msgs $srv) }
    if ($ke -and $w -eq [IntPtr]::Zero) { $d += " (key: $ke)" }
    return $d
}
function Key-Row([int]$Id, [string]$Case, [int]$Vk, $User, [string]$WindowRx, [bool]$Blocked) {
    if (-not (Want $Case)) { return }
    try {
        Set-Pol $User $null
        $d = Press $Id $Vk
        $refused = $d -match $Refused
        $opened = $d -match $WindowRx
        if ($Blocked) { $ok = $refused -and -not $opened } else { $ok = $opened -and -not $refused }
        Row $Case 'KEY' (V $ok) ("U {0}; expected {1}; {2}" -f $User, $(if ($Blocked) { 'the message, no window of the command' } else { 'the command''s window' }), $d)
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { Set-Pol $null $null }
}

function End-Run([int]$Id) {
    if ($Id -and (Test-Alive $Id)) {
        $f = Fatal-Win $Id
        if ($f) { Row 'RUN' 'FATAL' 'FAIL' $f }
        Stop-Tc $Id
    }
}

$backup = Join-Path $env:TEMP 'tc474_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
$oldU = $env:TC_PROBE_REGTOOLS_USER_KEY; $oldM = $env:TC_PROBE_REGTOOLS_MACHINE_KEY
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Remove-Fixture
    New-Fixture
    Set-Config
    $env:TC_PROBE_REGTOOLS_USER_KEY = $PolUser
    $env:TC_PROBE_REGTOOLS_MACHINE_KEY = $PolMachine
    Out ("regtools474_probe (feature 474) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; seam user {2}, machine {3}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, $PolUser, $PolMachine)
    Out ''

    # ---- start 1: opening the registry
    $id = 0
    try {
        $id = Start-Tc $StartDir
        Open-Row $id 'OPEN-NONE' $null $null $false
        Open-Row $id 'OPEN-U0' 0 $null $false
        Open-Row $id 'OPEN-U1' 1 $null $true
        Open-Row $id 'OPEN-U2' 2 $null $true
        Open-Row $id 'OPEN-UFFFF' (-1) $null $true
        Open-Row $id 'OPEN-M1' $null 1 $true
        Open-Row $id 'OPEN-U0M1' 0 1 $true
        Open-Row $id 'OPEN-USZ' 'sz' $null $false
        Open-Row $id 'OPEN-UBIN' 'bin' $null $true
        Live-Row $id 'LIVE-REFRESH' { param($i) Post-Cmd (Get-Main $i) 740 }
        Live-Row $id 'LIVE-CD' { param($i) [void](Do-ChangeDir $i ($DataPath + '\Sub')) }
    }
    catch { Row 'START1' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { End-Run $id }

    # ---- start 2: Find and Export through plug-in hot keys
    if ((Want 'FIND') -or (Want 'EXPORT')) {
        $id = 0
        try {
            if (-not (Find-RegedtItem 1)) { $id0 = Start-Tc $StartDir; Stop-Tc $id0 }   # a fresh configuration writes the menus at close
            $fi = Find-RegedtItem 1; $ei = Find-RegedtItem 4
            if (-not $fi -or -not $ei) { Row 'START2' 'SETUP' 'FAIL' 'the Registry Editor menu items 1 / 4 are not in the configuration' }
            else {
                Set-ItemProperty -LiteralPath $fi -Name 'HotKey' -Value $HK_FIND -Type DWord
                Set-ItemProperty -LiteralPath $ei -Name 'HotKey' -Value $HK_EXPORT -Type DWord
                $id = Start-Tc $StartDir
                Key-Row $id 'FIND-NONE' $VK_F $null 'Windows Registry Search' $false
                Key-Row $id 'FIND-U1' $VK_F 1 'Windows Registry Search' $true
                Key-Row $id 'EXPORT-NONE' $VK_E $null "'Export'" $false
                Key-Row $id 'EXPORT-U1' $VK_E 1 "'Export'" $true
            }
        }
        catch { Row 'START2' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
        finally { End-Run $id }
    }

    # ---- start 3: a panel in the registry at start
    if (Want 'START-U1') {
        $id = 0
        try {
            Set-Pol 1 $null
            $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'T474', '-l', ('"{0}"' -f $DataPath), '-r', ('"{0}"' -f $StartDir), '-p', '1') -PassThru
            [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p; $id = $p.Id
            $sw = [Diagnostics.Stopwatch]::StartNew()
            while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $id) -and (Get-Main $id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
            $r = Serve $id 30
            $loc = Get-Loc $id
            $n = CountRefusals $r
            Row 'START-U1' 'START' (V (($n -eq 1) -and -not (InReg $loc))) ("left panel given as {0}; location {1}; refusals {2}; windows: {3}" -f $DataPath, (Esc $loc), $n, (Msgs $r))
        }
        catch { Row 'START-U1' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
        finally { Set-Pol $null $null; End-Run $id }
    }
    Row 'REAL-KEYS' 'HKLM/HKCU' 'NOT DRIVEN' 'the real policy keys cannot be written by a standard user - a person check on a machine with the Group Policy set'
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $env:TC_PROBE_REGTOOLS_USER_KEY = $oldU; $env:TC_PROBE_REGTOOLS_MACHINE_KEY = $oldM
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    Remove-Fixture
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; fixture key removed: {5}; registry restored+identical: {6}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), ($null -eq [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($FixKey)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
