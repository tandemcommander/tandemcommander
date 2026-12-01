<#
.SYNOPSIS
    Feature 444 probe: a plug-in hot key on an F-key (or a numeric-keypad key) runs its command, and
    such a key never runs a command bound to a letter.

.DESCRIPTION
    The plug-in command is Undelete's "Recover Deleted Files and Directories..." (menu item ID 1 of
    the plug-in whose DLL is undelete\undelete.spl; its default hot key Ctrl+Shift+U). Between the
    program starts the probe writes the item's stored hot key in the plug-in's Menu key (HotKey,
    LOBYTE virtual key, HIBYTE HOTKEYF_*, bit 16 HOTKEY_DIRTY = assigned by the user), as Plugins
    Manager stores it.

    Keys: the probe attaches its thread to the program's input queue, sets the modifiers in the
    shared key state and SENDS WM_KEYDOWN / WM_SYSKEYDOWN + key-up to the panel list (the technique
    of specs/346-shift-f6-inplace-rename/probe/rip346_probe.ps1), so the key reaches
    CFilesWindow::OnSysKeyDown and Plugins.HandleKeyDown. No SendInput: no real keyboard. A window
    of the program that opens within 4 s is recorded and closed; "Undelete" in its title or text
    is the command running.

    Rows:
      Start 1 - Undelete on Ctrl+Shift+U (0x0355):
        U-RUNS      Ctrl+Shift+U opens Undelete (control: a letter binding still runs)
        F6-NOT-U    Ctrl+Shift+F6 opens nothing (before 444 it was looked up as Ctrl+Shift+U)
      Start 2 - Undelete on Ctrl+Alt+F6 (0x10675):
        F6-RUNS     Ctrl+Alt+F6 opens Undelete (before 444 it never ran)
        U-NOT-F6    Ctrl+Alt+U opens nothing
      Start 3 - Undelete on Ctrl+Alt+A (0x10641):
        A-RUNS      Ctrl+Alt+A opens Undelete
        NUM1-NOT-A  Ctrl+Alt+Numpad1 opens nothing (before 444 it was looked up as Ctrl+Alt+A)
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string]$Lib
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

if (-not $Lib) { $Lib = Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
. $Lib

if (-not ('Tc444' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;

public static class Tc444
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
    // Ctrl / Shift / Alt are down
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

$Root = $TempRoot + '\tc444'
$R = $Root + '\R'
$StartDir = $Root + '\start'
$PluginsKey = 'HKCU:\Software\Tandem Commander\Settings\Plugins'

$VK_F6 = 0x75; $VK_NUMPAD1 = 0x61; $VK_U = 0x55; $VK_A = 0x41
$HK_CTRL_SHIFT_U = 0x0355       # HOTKEYF_CONTROL|HOTKEYF_SHIFT = 3
$HK_CTRL_ALT_F6 = 0x10675       # HOTKEY_DIRTY | (HOTKEYF_CONTROL|HOTKEYF_ALT = 6) << 8 | VK_F6
$HK_CTRL_ALT_A = 0x10641        # HOTKEY_DIRTY | 6 << 8 | 'A'

# the Menu\<n> key of Undelete's item ID 1, or $null
function Find-UndeleteItem {
    if (-not (Test-Path -LiteralPath $PluginsKey)) { return $null }
    foreach ($p in Get-ChildItem -LiteralPath $PluginsKey) {
        $dll = (Get-ItemProperty -LiteralPath $p.PSPath -ErrorAction SilentlyContinue).DLL
        if ($dll -notlike 'undelete*') { continue }
        $menu = Join-Path $p.PSPath 'Menu'
        if (-not (Test-Path -LiteralPath $menu)) { return $null }
        foreach ($m in Get-ChildItem -LiteralPath $menu) {
            if ((Get-ItemProperty -LiteralPath $m.PSPath -ErrorAction SilentlyContinue).ID -eq 1) { return $m.PSPath }
        }
    }
    return $null
}
function Set-HotKey([string]$Item, [int]$Value) {
    Set-ItemProperty -LiteralPath $Item -Name 'HotKey' -Value $Value -Type DWord
    return ('0x{0:X}' -f (Get-ItemProperty -LiteralPath $Item).HotKey)
}
# sends the key to the panel list; returns the description of a window that opened (closed again), or 'no window'
function Press([int]$Id, [int]$Vk, [bool]$Ctrl, [bool]$Shift, [bool]$Alt) {
    $known = Get-Tops $Id
    $ke = [Tc444]::KeyMods((Get-LeftList $Id), $Vk, $Ctrl, $Shift, $Alt, 4000)
    $w = Wait-NewWin $Id $known 4
    $d = 'no window'
    if ($w -ne [IntPtr]::Zero) { $d = WinDesc $w; Close-Win $w; Start-Sleep -Milliseconds 500 }
    $srv = Serve $Id 10 @(2)
    if ($srv.Messages.Count) { $d += ' || then: ' + (Msgs $srv) }
    # a modal window opened by the key keeps the key-down unanswered until it closes: the timeout
    # matters only when nothing opened
    if ($ke -and $w -eq [IntPtr]::Zero) { $d += " (key: $ke)" }
    return $d
}
function IsUndelete([string]$d) { return $d -match 'Undelete|Recover Deleted|Select disk' }
function End-Run([int]$Id) {
    if ($Id -and (Test-Alive $Id)) {
        $f = Fatal-Win $Id
        if ($f) { Row 'RUN' 'FATAL' 'FAIL' $f }
        Stop-Tc $Id
    }
}

function Run-Start([string]$Case, [int]$HotKey, [scriptblock]$Rows) {
    $id = 0
    try {
        $item = Find-UndeleteItem
        if (-not $item) { Row $Case 'SETUP' 'FAIL' 'the Undelete menu item (ID 1) is not in the configuration'; return }
        $stored = Set-HotKey $item $HotKey
        $id = Start-Tc $R
        Row $Case 'START' (V ((Get-Main $id) -ne [IntPtr]::Zero)) ("Undelete item stored hot key {0}; left panel in {1}" -f $stored, (Esc $R))
        & $Rows $id
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { End-Run $id }
}

# ---------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc444_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    NewDir ($R + '\Dir1')
    [IO.File]::WriteAllText($LP + $R + '\a.txt', 'A')
    Set-Config
    Out ("hk444_probe (feature 444) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; fixture {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, (Esc $R))
    Out ''

    if (-not (Find-UndeleteItem)) {
        # a fresh configuration: one start and a normal close writes the plug-ins' menus
        $id0 = Start-Tc $R
        Stop-Tc $id0
    }

    Run-Start 'S1' $HK_CTRL_SHIFT_U {
        param($id)
        $d = Press $id $VK_U $true $true $false
        Row 'S1' 'U-RUNS' (V (IsUndelete $d)) ("Ctrl+Shift+U (bound): " + $d)
        $d = Press $id $VK_F6 $true $true $false
        Row 'S1' 'F6-NOT-U' (V (-not (IsUndelete $d))) ("Ctrl+Shift+F6 (not bound): " + $d)
    }
    Run-Start 'S2' $HK_CTRL_ALT_F6 {
        param($id)
        $d = Press $id $VK_F6 $true $false $true
        Row 'S2' 'F6-RUNS' (V (IsUndelete $d)) ("Ctrl+Alt+F6 (bound): " + $d)
        $d = Press $id $VK_U $true $false $true
        Row 'S2' 'U-NOT-F6' (V (-not (IsUndelete $d))) ("Ctrl+Alt+U (not bound): " + $d)
    }
    Run-Start 'S3' $HK_CTRL_ALT_A {
        param($id)
        $d = Press $id $VK_A $true $false $true
        Row 'S3' 'A-RUNS' (V (IsUndelete $d)) ("Ctrl+Alt+A (bound): " + $d)
        $d = Press $id $VK_NUMPAD1 $true $false $true
        Row 'S3' 'NUM1-NOT-A' (V (-not (IsUndelete $d))) ("Ctrl+Alt+Numpad1 (not bound): " + $d)
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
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
