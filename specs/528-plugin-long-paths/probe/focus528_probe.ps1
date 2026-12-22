<#
.SYNOPSIS
    Feature 528 probe: Registry Editor with keys and names over 259 bytes - the right item is
    focused, a typed path opens the key, nothing is cut, renamed or deleted by a cut name.

.DESCRIPTION
    Fixture HKCU\Software\TcProbe528 (made and removed by the probe). Rows:
      FOCUS    Find finds the value of 300 characters that lies beside a value named by its first
               259; Focus (command 850): the panel's focused item (its Quick Rename field) is the
               long one
      FOCUS-D  the same for a value in a key whose full path has about 480 characters
      LONG     a relative path typed below a key of 194 bytes, full path 294 bytes: the panel is there
      CJK      the same with letters of 3 bytes
      TOODEEP  a relative path that makes the key longer than the editor shows (512): a "too long"
               message, the panel stays
      NEWKEY   New key with a name of 540 characters: a "too long" message, the program is well
      DELCUT   Delete of a key of 150 letters where only 119 fit, beside a key named by its first
               119: the other key and the item stay, a "too long" message
      RENCUT   Quick Rename of that key to a short name: the key shown in the panel is not renamed
      DELMAX   Delete of the one value of a key whose name has 511 characters, the longest the panel
               shows: the value is gone, the program is well
      HIST     the settings saved at exit hold no cut form of a visited path
    MUST run through tools\run_on_hidden_desktop.ps1. The product's registry key is exported,
    restored and verified. Exit code = number of FAIL rows. Pure ASCII, PowerShell 5.1.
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
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like $_ }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')

if (-not ('Drv528' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using Microsoft.Win32;
using Microsoft.Win32.SafeHandles;
public static class Drv528
{
    [DllImport("advapi32.dll", CharSet = CharSet.Unicode)] static extern int RegSetValueExW(SafeRegistryHandle h, string name, int reserved, int type, byte[] data, int size);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("user32.dll")] static extern bool PostMessageW(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool attach);
    [DllImport("user32.dll")] static extern bool GetKeyboardState(byte[] k);
    [DllImport("user32.dll")] static extern bool SetKeyboardState(byte[] k);
    [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr VirtualAllocEx(IntPtr p, IntPtr a, UIntPtr size, uint type, uint protect);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool VirtualFreeEx(IntPtr p, IntPtr a, UIntPtr size, uint type);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool WriteProcessMemory(IntPtr p, IntPtr a, byte[] b, int n, out IntPtr w);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool ReadProcessMemory(IntPtr p, IntPtr a, byte[] b, int n, out IntPtr r);
    // a value with exactly these bytes (RegistryKey.SetValue always adds the terminators)
    public static int SetRaw(string subKey, string name, int type, byte[] data)
    {
        using (RegistryKey k = Registry.CurrentUser.CreateSubKey(subKey))
            return RegSetValueExW(k.Handle, name, 0, type, data, data.Length);
    }
    public static long SendR(IntPtr h, uint msg, long w, long l)
    {
        IntPtr r; if (SendMessageTimeoutW(h, msg, (IntPtr)w, (IntPtr)l, 0, 15000, out r) == IntPtr.Zero) return -999; return r.ToInt64();
    }
    // a key with modifiers (bit 1 Ctrl, bit 2 Shift) - the method of features 100-124
    public static string ModKey(IntPtr target, int vk, int mods)
    {
        uint pid; uint tid = GetWindowThreadProcessId(target, out pid);
        uint me = GetCurrentThreadId();
        if (!AttachThreadInput(me, tid, true)) return "AttachThreadInput failed " + Marshal.GetLastWin32Error();
        var saved = new byte[256]; GetKeyboardState(saved);
        try
        {
            var k = (byte[])saved.Clone();
            if ((mods & 2) != 0) { k[0x10] = k[0xA0] = 0x80; }
            if ((mods & 1) != 0) { k[0x11] = k[0xA2] = 0x80; }
            if (!SetKeyboardState(k)) return "SetKeyboardState failed";
            PostMessageW(target, 0x0100, (IntPtr)vk, (IntPtr)1);
            IntPtr r; SendMessageTimeoutW(target, 0, IntPtr.Zero, IntPtr.Zero, 0, 3000, out r);
            Thread.Sleep(300);
            return "ok";
        }
        finally
        {
            SetKeyboardState(saved);
            PostMessageW(target, 0x0101, (IntPtr)vk, unchecked((IntPtr)0xC0000001));
            AttachThreadInput(me, tid, false);
        }
    }
    // selects and focuses one item of a list view of another process (LVM_SETITEMSTATE)
    public static bool SelItem(IntPtr lv, int item)
    {
        uint pid; GetWindowThreadProcessId(lv, out pid);
        IntPtr hp = OpenProcess(0x0008 | 0x0010 | 0x0020 | 0x0400, false, pid);
        if (hp == IntPtr.Zero) return false;
        try
        {
            IntPtr mem = VirtualAllocEx(hp, IntPtr.Zero, (UIntPtr)128u, 0x3000, 0x04);
            if (mem == IntPtr.Zero) return false;
            try
            {
                var lvi = new byte[128];
                BitConverter.GetBytes(3).CopyTo(lvi, 12); BitConverter.GetBytes(3).CopyTo(lvi, 16);
                IntPtr w, r;
                if (!WriteProcessMemory(hp, mem, lvi, 128, out w)) return false;
                return SendMessageTimeoutW(lv, 0x102B, (IntPtr)item, mem, 0, 5000, out r) != IntPtr.Zero && r != IntPtr.Zero;
            }
            finally { VirtualFreeEx(hp, mem, UIntPtr.Zero, 0x8000); }
        }
        finally { CloseHandle(hp); }
    }
    // the text of a list view cell of another process (LVM_GETITEMTEXTW, x64 LVITEMW), up to its NUL
    public static string LvText(IntPtr lv, int item, int sub)
    {
        uint pid; GetWindowThreadProcessId(lv, out pid);
        IntPtr hp = OpenProcess(0x0008 | 0x0010 | 0x0020 | 0x0400, false, pid);
        if (hp == IntPtr.Zero) return null;
        try
        {
            const int lvSize = 128, cch = 4096;
            IntPtr mem = VirtualAllocEx(hp, IntPtr.Zero, (UIntPtr)(uint)(lvSize + cch * 2), 0x3000, 0x04);
            if (mem == IntPtr.Zero) return null;
            try
            {
                var lvi = new byte[lvSize];
                BitConverter.GetBytes(1).CopyTo(lvi, 0);
                BitConverter.GetBytes(item).CopyTo(lvi, 4);
                BitConverter.GetBytes(sub).CopyTo(lvi, 8);
                long textPtr = mem.ToInt64() + lvSize;
                BitConverter.GetBytes(textPtr).CopyTo(lvi, 24);
                BitConverter.GetBytes(cch).CopyTo(lvi, 32);
                IntPtr w;
                if (!WriteProcessMemory(hp, mem, lvi, lvSize, out w)) return null;
                IntPtr r;
                if (SendMessageTimeoutW(lv, 0x1073, (IntPtr)item, mem, 0, 5000, out r) == IntPtr.Zero) return null;
                var buf = new byte[cch * 2];
                IntPtr rd;
                if (!ReadProcessMemory(hp, (IntPtr)textPtr, buf, buf.Length, out rd)) return null;
                string t = Encoding.Unicode.GetString(buf);
                int z = t.IndexOf('\0'); if (z >= 0) t = t.Substring(0, z);
                return t;
            }
            finally { VirtualFreeEx(hp, mem, UIntPtr.Zero, 0x8000); }
        }
        finally { CloseHandle(hp); }
    }
}
'@
}

$Root = $TempRoot + '\tc528'
$StartDir = $Root + '\start'
$FixKey = 'Software\TcProbe528'
$Fs = 'reg:\HKEY_CURRENT_USER\' + $FixKey
$script:HotKeyNote = 'not set'
$V259 = 'v' * 259
$V300 = $V259 + ('w' * 41)
$DeepSub = 'D\' + ('d' * 200) + '\' + ('e' * 220)
$X = 'x' * 150
$R = 'r' * 100
$C = -join (1..40 | ForEach-Object { [char](0x4E00 + $_) })
$T = -join (1..40 | ForEach-Object { [char](0x5E00 + $_) })
$Cut = 'K\' + ('a' * 180) + '\'
$Cut += 'b' * (391 - ($FixKey + '\' + $Cut).Length)     # the key shown: 391 characters, 119 are left for a name
$NameLong = 'c' * 150
$NameCut = 'c' * 119

function Kid([IntPtr]$Dlg, [int]$CtlId) { return @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId }) | Select-Object -First 1 }
function Sync([int]$Id) { [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000) }
function U16([string]$s) { return [Text.Encoding]::Unicode.GetBytes($s) }
# Registry Editor's Find command gets Ctrl+Shift+G for this session (the 118/121/124 method)
function Set-HotKeys {
    $plugins = 'HKCU:\Software\Tandem Commander\Settings\Plugins'
    if (-not (Test-Path $plugins)) { return 'no Plugins key' }
    $notes = @()
    foreach ($k in @(Get-ChildItem $plugins)) {
        $dll = (Get-ItemProperty $k.PSPath -ErrorAction SilentlyContinue).DLL
        if (-not $dll -or $dll -notmatch 'regedt\.spl$') { continue }
        $menu = Join-Path $k.PSPath 'Menu'
        if (-not (Test-Path $menu)) { $notes += 'regedt: no Menu key'; continue }
        $set = 0
        foreach ($mi in @(Get-ChildItem $menu)) {
            if ((Get-ItemProperty $mi.PSPath -ErrorAction SilentlyContinue).ID -eq 1) { Set-ItemProperty -LiteralPath $mi.PSPath -Name 'HotKey' -Value 0x10347 -Type DWord; $set++ }
        }
        $notes += ("regedt.spl id 1: {0}" -f $set)
    }
    return ($notes -join '; ')
}


function SubKey([string]$k) { return [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($FixKey + '\' + $k) }
# below HKEY_CURRENT_USER 511 characters
$Max = 'M\' + ('m' * 200) + '\' + ('o' * 100) + '\'
$Max += 'n' * (511 - ($FixKey + '\' + $Max).Length)
function Has([string]$k) { $h = SubKey $k; if ($h) { $h.Close(); return $true }; return $false }
function New-Fixture {
    foreach ($k in @('F', $DeepSub, ($X + '\' + $R), ($C + '\' + $T), ($Cut + '\' + $NameLong), ($Cut + '\' + $NameCut))) {
        $h = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($FixKey + '\' + $k); $h.Close()
    }
    foreach ($v in @($V259, $V300)) { [void][Drv528]::SetRaw(($FixKey + '\F'), $v, 1, (U16 ('data' + [char]0))) }
    [void][Drv528]::SetRaw(($FixKey + '\' + $DeepSub), 'deepneedle', 1, (U16 ('data' + [char]0)))
    $h = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($FixKey + '\' + $Max); $h.Close()
    [void][Drv528]::SetRaw(($FixKey + '\' + $Max), 'onlyvalue', 1, (U16 ('data' + [char]0)))
}
function Remove-Fixture { try { [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKeyTree($FixKey, $false) } catch { Out ('Fixture key: ' + $_.Exception.Message) } }
function Same([string]$a, [string]$b) { return [string]::Equals($a.TrimEnd('\'), $b.TrimEnd('\'), [StringComparison]::OrdinalIgnoreCase) }
function Show([string]$s) { if ($null -eq $s) { return '<null>' }; return ('{0} ({1} bytes)' -f (Tail $s 40), (U8Len $s)) }
# the whole name of the focused item: the field of Quick Rename (754), closed without a change
function Focused([int]$Id) {
    $dlg = Open-ByCmd $Id 754
    if ($dlg -eq [IntPtr]::Zero) { return '<no rename dialog>' }
    $ctl = Find-Ctl $dlg 101
    $t = '<no field: ' + (WinDesc $dlg) + '>'; if ($ctl -ne [IntPtr]::Zero) { $t = [Drv098f]::GetText($ctl, 5000) }
    Close-Win $dlg; Start-Sleep -Milliseconds 300
    return $t
}
function Case([string]$Name, [scriptblock]$Do) {
    if (-not (Want $Name)) { return }
    $id = 0; $before = Reports
    try { $id = Start-Tc $StartDir; & $Do $id }
    catch { Row $Name 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Name $id $null $before } }
}
function Find-Focus([string]$Name, [int]$Id, [string]$Under, [string]$Pattern, [string]$WantItem, [string]$WantLoc) {
    [void](Do-ChangeDir $Id $Under); [void](Serve $Id 10); Sync $Id
    $known = Get-Tops $Id
    $note = [Drv528]::ModKey((Get-LeftList $Id), 0x47, 3)
    $fw = Wait-NewWin $Id $known 10
    if ($fw -eq [IntPtr]::Zero) { Row $Name 'RUN' 'NOT DRIVEN' ("Ctrl+Shift+G opened no window (key {0}; {1})" -f $note, $script:HotKeyNote); return }
    Start-Sleep -Milliseconds 600
    foreach ($cb in @(@(142, 0), @(145, 1), @(146, 0), @(147, 0), @(150, 0), @(143, 1))) { $h = Kid $fw $cb[0]; if ($h) { [void][Drv098f]::Send($h, 0x00F1, $cb[1], 0, 5000) } }
    [void][Drv098f]::SetText((Kid $fw 136), $Pattern, 5000)
    Click (Kid $fw 1)
    $lv = Kid $fw 149; $n = 0
    for ($i = 0; $i -lt 40 -and $n -lt 1; $i++) { Start-Sleep -Milliseconds 300; $n = [Drv528]::SendR($lv, 0x1004, 0, 0) }
    Start-Sleep -Milliseconds 800
    $n = [Drv528]::SendR($lv, 0x1004, 0, 0)
    $found = [Drv528]::LvText($lv, 0, 0)
    $sel = [Drv528]::SelItem($lv, 0)
    Post-Cmd $fw 850
    Start-Sleep -Milliseconds 2500
    $boxes = @(Get-Tops $Id | Where-Object { $_ -ne $fw -and [Drv098f]::Cls($_) -eq '#32770' } | ForEach-Object { WinDesc $_ })
    Close-Win $fw; $r = Serve $Id 10
    $item = Focused $Id
    [void](Serve $Id 5)
    $loc = Get-Loc $Id
    $ok = $item -ceq $WantItem -and (Same $loc $WantLoc) -and $boxes.Count -eq 0
    Row $Name 'RUN' (V $ok) ("found {0} item(s), first {1}, selected {2}; focused {3}, wanted {4}; location {5} right {6}; boxes [{7}]" -f $n, (Show $found), $sel, (Show $item), (Show $WantItem), (Show $loc), (Same $loc $WantLoc), ($boxes -join ' || '))
}
function Type-Path([string]$Name, [int]$Id, [string]$Base, [string]$Typed, [string]$Expect, [bool]$Told) {
    [void](Do-ChangeDir $Id $Base); $r0 = Serve $Id 10; $l0 = Get-Loc $Id
    $held = Do-ChangeDir $Id $Typed; $r = Serve $Id 15; $loc = Get-Loc $Id
    $ok = (Same $l0 $Base) -and (Same $loc $Expect) -and (((Msgs $r) -match 'too long') -eq $Told) -and ($Told -or $r.Messages.Count -eq 0)
    Row $Name 'RUN' (V $ok) ("base reached {0}; typed {1} bytes (held {2}); location {3}, right {4}; windows: {5}" -f (Same $l0 $Base), (U8Len $Typed), $held, (Show $loc), (Same $loc $Expect), (Msgs $r))
}
# the panel at the key of 391 characters, the long name focused
function At-Cut([int]$Id) {
    [void](Do-ChangeDir $Id ($Fs + '\' + $Cut)); $r = Serve $Id 10; Sync $Id
    [void][Drv528]::ModKey((Get-LeftList $Id), 0x23, 0); [void][Drv528]::ModKey((Get-LeftList $Id), 0x26, 0); Sync $Id   # End is the default value, the key is above it
    return $r
}

$backup = Join-Path $env:TEMP 'tc528_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Remove-Fixture; New-Fixture
    Set-Config
    $script:HotKeyNote = Set-HotKeys
    Out ("focus528_probe (feature 528) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; hot keys: {2}; deep key {3} characters, key of DELCUT {4}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, $script:HotKeyNote, ($Fs + '\' + $DeepSub).Length, ($FixKey + '\' + $Cut).Length)
    Out ''
    Case 'FOCUS' { param($id) Find-Focus 'FOCUS' $id ($Fs + '\F') ('w' * 20) $V300 ($Fs + '\F') }
    Case 'FOCUS-D' { param($id) Find-Focus 'FOCUS-D' $id ($Fs + '\D') 'deepneedle' 'deepneedle' ($Fs + '\' + $DeepSub) }
    Case 'LONG' { param($id) Type-Path 'LONG' $id ($Fs + '\' + $X) $R ($Fs + '\' + $X + '\' + $R) $false }
    Case 'CJK' { param($id) Type-Path 'CJK' $id ($Fs + '\' + $C) $T ($Fs + '\' + $C + '\' + $T) $false }
    Case 'TOODEEP' { param($id) Type-Path 'TOODEEP' $id ($Fs + '\' + $X) (('q' * 200) + '\' + ('q' * 200)) ($Fs + '\' + $X) $true }
    Case 'NEWKEY' {
        param($id)
        [void](Do-ChangeDir $id ($Fs + '\F')); [void](Serve $id 10)
        $dlg = Open-ByCmd $id 730
        if ($dlg -eq [IntPtr]::Zero) { Row 'NEWKEY' 'RUN' 'NOT DRIVEN' 'no dialog'; return }
        [void][Drv098f]::SetText((Find-Ctl $dlg 101), ('n' * 540), 5000)
        Click-Ok $dlg; Start-Sleep -Milliseconds 800
        $told = ''; $fatal = ''
        foreach ($h in (Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' })) { $d = WinDesc $h; if ($d -match $FatalRx) { $fatal = $d }; if ($d -match 'too long') { $told = $d; Click-Ok $h } }
        Start-Sleep -Milliseconds 800
        if (-not $fatal) { foreach ($h in (Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' })) { Close-Win $h } }
        Row 'NEWKEY' 'RUN' (V ($told -and -not $fatal -and (Test-Alive $id))) ("message: {0}; fatal: {1}" -f (Tail $told 160), (Tail $fatal 300))
    }
    Case 'DELCUT' {
        param($id)
        $r0 = At-Cut $id; $f = Focused $id
        Post-Cmd (Get-Main $id) 729; Start-Sleep -Milliseconds 600
        $r = Serve $id 15
        $ok = $f -ceq $NameLong -and (Has ($Cut + '\' + $NameCut)) -and (Has ($Cut + '\' + $NameLong)) -and ((Msgs $r) -match 'too long')
        Row 'DELCUT' 'RUN' (V $ok) ("focused {0}; the key named by the first 119 letters is there: {1}; the item is there: {2}; windows: {3}" -f (Show $f), (Has ($Cut + '\' + $NameCut)), (Has ($Cut + '\' + $NameLong)), (Tail (Msgs $r) 500))
        if (-not (Has ($Cut + '\' + $NameCut))) { $h = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($FixKey + '\' + $Cut + '\' + $NameCut); $h.Close() }
    }
    Case 'DELMAX' {
        param($id)
        [void](Do-ChangeDir $id ($Fs + '\' + $Max)); $r0 = Serve $id 10; Sync $id; $l = Get-Loc $id
        [void][Drv528]::ModKey((Get-LeftList $id), 0x23, 0); Sync $id; $f = Focused $id
        Post-Cmd (Get-Main $id) 729; Start-Sleep -Milliseconds 600
        $r = Serve $id 15
        $h = SubKey $Max; $names = @(); if ($h) { $names = @($h.GetValueNames()); $h.Close() }
        $ok = (Same $l ($Fs + '\' + $Max)) -and $f -ceq 'onlyvalue' -and $h -and $names -notcontains 'onlyvalue' -and (Test-Alive $id)
        Row 'DELMAX' 'RUN' (V $ok) ("key of {0} characters shown {1}; focused {2}; key there {3}; values left {4}; windows: {5}" -f ($FixKey + '\' + $Max).Length, (Same $l ($Fs + '\' + $Max)), (Show $f), ($null -ne $h), $names.Count, (Tail (Msgs $r) 500))
    }
    Case 'RENCUT' {
        param($id)
        $r0 = At-Cut $id
        $dlg = Open-ByCmd $id 754
        if ($dlg -eq [IntPtr]::Zero) { Row 'RENCUT' 'RUN' 'NOT DRIVEN' 'no dialog'; return }
        $f = [Drv098f]::GetText((Find-Ctl $dlg 101), 5000)
        [void][Drv098f]::SetText((Find-Ctl $dlg 101), 'short', 5000)
        Click-Ok $dlg; Start-Sleep -Milliseconds 600
        $r = Serve $id 15
        $ok = $f -ceq $NameLong -and (Has ($Cut + '\' + $NameLong)) -and (Has ($Cut + '\' + $NameCut)) -and -not (Has ($Cut + '\short')) -and ((Msgs $r) -match 'too long')
        Row 'RENCUT' 'RUN' (V $ok) ("focused {0}; the item is there: {1}; its neighbour: {2}; a key 'short' was made: {3}; windows: {4}" -f (Show $f), (Has ($Cut + '\' + $NameLong)), (Has ($Cut + '\' + $NameCut)), (Has ($Cut + '\short')), (Tail (Msgs $r) 500))
    }
    if (Want 'HIST') {
        $dump = Join-Path $env:TEMP 'tc528_hist.reg'
        & cmd.exe /c "reg export `"$RegKey\Settings`" `"$dump`" /y >nul 2>&1"
        $okPaths = @('F', 'D', $DeepSub, $X, ($X + '\' + $R), $C, ($C + '\' + $T), $Cut, $Max) | ForEach-Object { ($Fs + '\' + $_) }
        # what a user typed is kept as typed (the fields' histories)
        $okPaths += $Fs
        $bad = @(); $seen = 0; $long = 0
        foreach ($m in [regex]::Matches([IO.File]::ReadAllText($dump), '="([^\r\n]*TcProbe528[^\r\n]*)"')) {
            $v = $m.Groups[1].Value.Replace('\\', '\').Replace('\"', '"'); $seen++
            $i = $v.IndexOf('reg:\'); if ($i -ge 0) { $v = $v.Substring($i) } else { $v = 'reg:' + $v.Substring($v.IndexOf('\HKEY')) }
            if ($v.Length -gt 259) { $long++ }
            if (-not @($okPaths | Where-Object { Same $_ $v }).Count) { $bad += (Show $v) }
        }
        Remove-Item -LiteralPath $dump -Force -ErrorAction SilentlyContinue
        Row 'HIST' 'RUN' $(if (-not $seen) { 'NOT DRIVEN' } else { V ($bad.Count -eq 0) }) ("stored texts with the fixture's key: {0}, over 259 characters: {1}; not one of the visited paths: {2} {3}" -f $seen, $long, $bad.Count, ($bad -join ' | '))
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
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
