<#
.SYNOPSIS
    Feature 486 probe: the Registry Editor plug-in's Export never loses the .reg file it replaces -
    the export goes into a temporary file next to the target and only a successful, non-empty export
    takes the target's place; a failed export leaves the old file as it was and says so.

.DESCRIPTION
    Export is opened by the plug-in hot key Ctrl+Alt+Shift+E (technique of
    specs/474-regedt-registry-policy/probe/regtools474_probe.ps1, written into the plug-in's Menu key
    before the start); the probe fills "Export path" and "To file", presses OK and answers the
    "replace?" question. Fixture keys under HKCU\Software\TcProbeRegExport, files under
    %TEMP%\tcrx. Rows:
        NEW         a new target file: created with the key's export, no message
        REPLACE     an existing target, Yes: it holds the new export, no temporary file left
        ANSWER-NO   an existing target, No: the Export dialog again (cancelled), the target unchanged
        READONLY    an existing read-only target, Yes: it holds the new export
        KEY-GONE    the key is deleted while the question is shown, then Yes: reg.exe fails - the old
                    target stays as it was, an error message (main before 486: the target is gone)
        SLASH-NEW   a new target typed with forward slashes (C:/.../x.reg): created (review 1 of 486:
                    the temporary file was looked for in the process's current folder - refused)
        SLASH-OLD   the same over an existing target: replaced
        DOT         "dot.reg." typed while dot.reg exists: one question, dot.reg replaced (review 2: the
                    question checked "dot.reg." and was skipped, the replace then failed safely)
        UNICODE     a non-ASCII target name over an existing file: replaced
        QUOTE       a key whose name holds '"' onto an existing target: the export holds that key
                    (main: the quote ended reg.exe's argument - the export failed, the target was gone)
        NO-CREATE   the target's folder denies creating files (ACL) but allows deleting: the old target
                    stays, an error message (main: deleted, then the export could not write)
        WHOLE       the whole registry ("reg:\") onto an existing target: regedit.exe runs without
                    elevation and the target holds the export (main: CreateProcess 740 for an
                    administrator with UAC after the target was deleted - "Unable to start regedit.exe")
    Every row also checks that no tcr*.tmp is left in the target's folder.
    MUST run through tools\run_on_hidden_desktop.ps1. The product's registry key is exported,
    restored and verified; the fixture key and folder are removed. Exit code = number of FAIL rows.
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

if (-not ('TcRx' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;

public static class TcRx
{
    [StructLayout(LayoutKind.Sequential)] public struct MSG { public IntPtr hwnd; public uint message; public IntPtr wParam, lParam; public uint time; public int x, y; }
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint a, uint b, bool attach);
    [DllImport("user32.dll")] public static extern bool GetKeyboardState(byte[] s);
    [DllImport("user32.dll")] public static extern bool SetKeyboardState(byte[] s);
    [DllImport("user32.dll")] public static extern bool PeekMessageW(out MSG m, IntPtr h, uint a, uint b, uint remove);
    [DllImport("user32.dll", SetLastError = true)] public static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();

    // WM_SYSKEYDOWN + WM_SYSKEYUP sent to 'h' while the shared key state says Ctrl / Shift / Alt are
    // down (feature 444's technique)
    public static string KeyMods(IntPtr h, int vk, uint timeout)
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
            st[0x11] = 0x80; st[0xA2] = 0x80; st[0x10] = 0x80; st[0xA0] = 0x80; st[0x12] = 0x80; st[0xA4] = 0x80;
            if (!SetKeyboardState(st)) err = "SetKeyboardState failed";
            else
            {
                IntPtr res;
                if (SendMessageTimeoutW(h, 0x0104u, (IntPtr)vk, (IntPtr)0x20000001L, 0, timeout, out res) == IntPtr.Zero) err = "key-down not answered within the timeout";
                SendMessageTimeoutW(h, 0x0105u, (IntPtr)vk, (IntPtr)unchecked((int)0xE0000001), 0, timeout, out res);
            }
            SetKeyboardState(clean);
        }
        finally { AttachThreadInput(me, tid, false); }
        return err;
    }
}
'@
}

$Root = $TempRoot + '\tcrx'
$StartDir = $Root + '\start'
$OutDir = $Root + '\out'
$LockedDir = $Root + '\nocreate'
$FixKey = 'Software\TcProbeRegExport'
$RegPath = 'reg:\HKEY_CURRENT_USER\' + $FixKey
$PluginsKey = 'HKCU:\Software\Tandem Commander\Settings\Plugins'
$VK_E = 0x45
$HK_EXPORT = 0x10745   # HOTKEY_DIRTY | (Shift|Ctrl|Alt = 7) << 8 | 'E'
$Old = 'OLD CONTENT the user kept'
$Me = [Security.Principal.WindowsIdentity]::GetCurrent().User
$DenyCreate = New-Object Security.AccessControl.FileSystemAccessRule($Me, [Security.AccessControl.FileSystemRights]'CreateFiles, AppendData', [Security.AccessControl.AccessControlType]::Deny)

function New-Fixture {
    $hk = [Microsoft.Win32.Registry]::CurrentUser
    $k = $hk.CreateSubKey($FixKey + '\Data'); $k.SetValue('v', 'exported value'); $k.Close()
    $k = $hk.CreateSubKey($FixKey + '\Quote"Key'); $k.SetValue('q', 'quoted key value'); $k.Close()
}
function Remove-Fixture {
    try { [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKeyTree($FixKey, $false) } catch { Out ('Fixture key: ' + $_.Exception.Message) }
}
function Set-DenyCreate([bool]$On) {
    $acl = Get-Acl -LiteralPath $LockedDir
    if ($On) { $acl.AddAccessRule($DenyCreate) } else { [void]$acl.RemoveAccessRule($DenyCreate) }
    Set-Acl -LiteralPath $LockedDir -AclObject $acl
}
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
function FileState([string]$f) {
    if (-not [IO.File]::Exists($f)) { return [pscustomobject]@{ There = $false; Size = 0; Text = ''; Head = 'absent'; RO = $false } }
    $fi = New-Object IO.FileInfo($f)
    $t = ''
    if ($fi.Length -lt 1MB) { $t = [IO.File]::ReadAllText($f) }
    else {
        $s = [IO.File]::OpenRead($f)
        try { $b = New-Object byte[] 4096; $n = $s.Read($b, 0, 4096); $t = [Text.Encoding]::Unicode.GetString($b, 2, $n - 2) } finally { $s.Close() }
    }
    $head = ($t -replace "`r?`n", ' | ')
    if ($head.Length -gt 110) { $head = $head.Substring(0, 110) + '...' }
    return [pscustomobject]@{ There = $true; Size = $fi.Length; Text = $t; Head = $head; RO = [bool]($fi.Attributes -band [IO.FileAttributes]::ReadOnly) }
}
function Temps([string]$dir) { return @(Get-ChildItem -LiteralPath $dir -Filter 'tcr*.tmp' -Force -ErrorAction SilentlyContinue | ForEach-Object { $_.Name }) }

# serves the instance after OK of the Export dialog: answers the question with $Answer, OK on messages;
# a re-opened Export dialog is recorded and cancelled
function Serve-Export([int]$Id, [double]$Seconds, [int]$Answer) {
    $r = [pscustomobject]@{ Messages = New-Object System.Collections.ArrayList; Fatal = $null; Died = $false; TimedOut = $false }
    $seen = @{}; $idleSince = $null
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        if ($sw.Elapsed.TotalSeconds -gt $Seconds) { $r.TimedOut = $true; break }
        if (-not (Test-Alive $Id)) { $r.Died = $true; break }
        $wins = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })
        # the export waits on the main thread (the wait window may not show on the hidden desktop):
        # a main window that does not answer is busy, not idle
        if (-not $wins.Count -and -not [Drv098f]::Send((Get-Main $Id), 0, 0, 0, 500)) { $idleSince = $null; Start-Sleep -Milliseconds 200; continue }
        if (-not $wins.Count) {
            if ($null -eq $idleSince) { $idleSince = $sw.Elapsed.TotalSeconds }
            if ($sw.Elapsed.TotalSeconds - $idleSince -gt 2.0) { break }
            Start-Sleep -Milliseconds 100; continue
        }
        $idleSince = $null
        foreach ($h in $wins) {
            if (-not [Drv098f]::IsWindow($h)) { continue }
            $d = WinDesc $h
            if ($d -match $FatalRx) { $r.Fatal = $d; return $r }
            if (-not [Drv098f]::IsWindowEnabled($h)) { continue }
            $key = $h.ToInt64()
            if (-not $seen.ContainsKey($key)) { $seen[$key] = $sw.Elapsed.TotalSeconds; continue }
            $btn = Buttons $h
            $ids = @($btn | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) })
            if (($ids.Count -eq 1 -and $ids[0] -eq 2) -or ($ids.Count -eq 0)) { continue }   # the wait window
            if ($sw.Elapsed.TotalSeconds - [double]$seen[$key] -lt 0.6) { continue }
            $seen.Remove($key)
            if ([Drv098f]::Txt($h) -eq 'Export') { [void]$r.Messages.Add('Export dialog again'); Close-Win $h; Start-Sleep -Milliseconds 400; continue }
            [void]$r.Messages.Add($d)
            $pick = $btn | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $Answer } | Select-Object -First 1
            if (-not $pick) { $pick = $btn | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 1 } | Select-Object -First 1 }
            if ($pick) { Click $pick } else { Close-Win $h }
            Start-Sleep -Milliseconds 500
        }
        Start-Sleep -Milliseconds 150
    }
    return $r
}

# opens Export by the hot key, fills it, presses OK; $OnQuestion runs while the "replace?" question
# is shown (before it is answered); returns the served result
function Do-Export([int]$Id, [string]$KeyPath, [string]$File, [int]$Answer, [scriptblock]$OnQuestion, [double]$Seconds) {
    $known = Get-Tops $Id
    $ke = [TcRx]::KeyMods((Get-LeftList $Id), $VK_E, 4000)
    $dlg = Wait-NewWin $Id $known 6
    if ($dlg -eq [IntPtr]::Zero -or [Drv098f]::Txt($dlg) -ne 'Export') { throw ('the Export dialog did not open (' + $ke + '): ' + $(if ($dlg -ne [IntPtr]::Zero) { WinDesc $dlg } else { 'no window' })) }
    $n = Find-Ctl $dlg 101; $f = Find-Ctl $dlg 102
    if (-not [Drv098f]::SetText($n, $KeyPath, 5000) -or -not [Drv098f]::SetText($f, $File, 5000)) { throw 'cannot fill the Export dialog' }
    $known = Get-Tops $Id
    Click-Ok $dlg
    if ($OnQuestion) {
        $q = Wait-NewWin $Id $known 8
        if ($q -eq [IntPtr]::Zero) { throw 'no question after OK' }
        & $OnQuestion
    }
    return (Serve-Export $Id $Seconds $Answer)
}

function Export-Row([int]$Id, [string]$Case, [string]$KeyPath, [string]$File, [string]$Prep, [int]$Answer, [scriptblock]$OnQuestion, [scriptblock]$Judge, [double]$Seconds = 30, [string]$Existing = '') {
    if (-not (Want $Case)) { return }
    try {
        $dir = [IO.Path]::GetDirectoryName($File)
        if ($Existing) { [IO.File]::WriteAllText($Existing, $Old) }
        if ($Prep -ne 'none') { [IO.File]::WriteAllText($File, $Old) }
        if ($Prep -eq 'readonly') { [IO.File]::SetAttributes($File, [IO.FileAttributes]::ReadOnly) }
        $r = Do-Export $Id $KeyPath $File $Answer $OnQuestion $Seconds
        $st = FileState $File
        $tmp = Temps $dir
        $v = & $Judge $st $r
        $ok = $v[0] -and ($tmp.Count -eq 0) -and -not $r.Fatal -and -not $r.TimedOut
        Row $Case 'EXPORT' (V $ok) ("{0}; target: size {1}, read-only {2}: {3}; temporary files left: {4}; windows: {5}{6}" -f $v[1], $st.Size, $st.RO, (Esc $st.Head), $(if ($tmp.Count) { $tmp -join ', ' } else { 'none' }), (Msgs $r), $(if ($r.TimedOut) { ' (TIMED OUT)' } else { '' }))
        if ($r.Fatal) { Row $Case 'FATAL' 'FAIL' $r.Fatal }
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        try { if ([IO.File]::Exists($File)) { [IO.File]::SetAttributes($File, [IO.FileAttributes]::Normal); [IO.File]::Delete($File) } } catch { Out ('cleanup: ' + $_.Exception.Message) }
        try { if ($Existing -and [IO.File]::Exists($Existing)) { [IO.File]::Delete($Existing) } } catch { Out ('cleanup: ' + $_.Exception.Message) }
    }
}
function HasKey($st, [string]$name) { return $st.There -and $st.Text -like ('*[HKEY_CURRENT_USER\' + $FixKey + '\' + $name + ']*') }
function Errors($r) { return @($r.Messages | Where-Object { $_ -match 'error|Unable|Cannot' }).Count }
function Questions($r) { return @($r.Messages | Where-Object { $_ -match 'already exist' }).Count }

function End-Run([int]$Id) {
    if ($Id -and (Test-Alive $Id)) {
        $f = Fatal-Win $Id
        if ($f) { Row 'RUN' 'FATAL' 'FAIL' $f }
        Stop-Tc $Id
    }
}

$backup = Join-Path $env:TEMP 'tcrx_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir $OutDir; NewDir $LockedDir
    Remove-Fixture
    New-Fixture
    Set-Config
    Out ("regexport_probe (feature 486) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; fixture HKCU\{2}, files {3}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, $FixKey, $Root)
    Out ''
    $id = 0
    try {
        if (-not (Find-RegedtItem 4)) { $id0 = Start-Tc $StartDir; Stop-Tc $id0 }   # a fresh configuration writes the menus at close
        $ei = Find-RegedtItem 4
        if (-not $ei) { Row 'START' 'SETUP' 'FAIL' 'the Registry Editor menu item 4 (Export) is not in the configuration' }
        else {
            Set-ItemProperty -LiteralPath $ei -Name 'HotKey' -Value $HK_EXPORT -Type DWord
            $id = Start-Tc $StartDir

            Export-Row $id 'NEW' ($RegPath + '\Data') ($OutDir + '\new.reg') 'none' 6 $null {
                param($st, $r) @(((HasKey $st 'Data') -and $r.Messages.Count -eq 0), 'expected: created with the key, no message') }

            Export-Row $id 'REPLACE' ($RegPath + '\Data') ($OutDir + '\replace.reg') 'old' 6 $null {
                param($st, $r) @(((HasKey $st 'Data') -and $st.Text -notlike ('*' + $Old + '*') -and (Questions $r) -eq 1 -and (Errors $r) -eq 0), 'expected: the new export, only the question') }

            Export-Row $id 'ANSWER-NO' ($RegPath + '\Data') ($OutDir + '\no.reg') 'old' 7 $null {
                param($st, $r) @(($st.There -and $st.Text -eq $Old -and @($r.Messages | Where-Object { $_ -eq 'Export dialog again' }).Count -eq 1), 'expected: unchanged, the Export dialog again') }

            Export-Row $id 'READONLY' ($RegPath + '\Data') ($OutDir + '\readonly.reg') 'readonly' 6 $null {
                param($st, $r) @(((HasKey $st 'Data') -and (Errors $r) -eq 0), 'expected: the new export') }

            $gone = { [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($FixKey + '\Gone').Close() }
            & $gone
            Export-Row $id 'KEY-GONE' ($RegPath + '\Gone') ($OutDir + '\gone.reg') 'old' 6 { [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKeyTree($FixKey + '\Gone', $false) } {
                param($st, $r) @(($st.There -and $st.Text -eq $Old -and (Errors $r) -ge 1), 'expected: the old file as it was, an error message') }

            Export-Row $id 'QUOTE' ($RegPath + '\Quote"Key') ($OutDir + '\quote.reg') 'old' 6 $null {
                param($st, $r) @(((HasKey $st 'Quote"Key') -and $st.Text -like '*"q"="quoted key value"*' -and (Errors $r) -eq 0), 'expected: the export of the key Quote"Key') }

            # review 1: a path typed with forward slashes (worked before 486: reg.exe takes it as it is)
            Export-Row $id 'SLASH-NEW' ($RegPath + '\Data') (($OutDir + '\slashnew.reg') -replace '\\', '/') 'none' 6 $null {
                param($st, $r) @(((HasKey $st 'Data') -and $r.Messages.Count -eq 0), 'expected: created through the forward-slash path, no message') }

            Export-Row $id 'SLASH-OLD' ($RegPath + '\Data') (($OutDir + '\slashold.reg') -replace '\\', '/') 'old' 6 $null {
                param($st, $r) @(((HasKey $st 'Data') -and (Questions $r) -eq 1 -and (Errors $r) -eq 0), 'expected: the new export through the forward-slash path') }

            # review 2: a name typed with a trailing dot means the file without it (Windows drops it) -
            # the question and the replace must see that same file
            if (Want 'DOT') {
                $dotFile = $OutDir + '\dot.reg'
                Export-Row $id 'DOT' ($RegPath + '\Data') ($dotFile + '.') 'none' 6 $null {
                    param($st, $r) @(((Questions $r) -eq 1 -and (Errors $r) -eq 0 -and (HasKey (FileState $dotFile) 'Data')), 'expected: one question, dot.reg holds the new export') } 30 $dotFile
            }
            # a non-ASCII target name (UTF-8 path through the W layer)
            $uni = $OutDir + '\' + [string][char]0x017E + [string][char]0x20AC + [string][char]0x0436 + 'uni.reg'
            Export-Row $id 'UNICODE' ($RegPath + '\Data') $uni 'old' 6 $null {
                param($st, $r) @(((HasKey $st 'Data') -and (Questions $r) -eq 1 -and (Errors $r) -eq 0), 'expected: the new export in the non-ASCII file') }

            if (Want 'NO-CREATE') {
                [IO.File]::WriteAllText($LockedDir + '\locked.reg', $Old)
                Set-DenyCreate $true
                try {
                    Export-Row $id 'NO-CREATE' ($RegPath + '\Data') ($LockedDir + '\locked.reg') 'keep' 6 $null {
                        param($st, $r) @(($st.There -and $st.Text -eq $Old -and (Errors $r) -ge 1), 'expected: the old file as it was, an error message') }
                }
                finally { Set-DenyCreate $false }
            }

            Export-Row $id 'WHOLE' 'reg:\' ($OutDir + '\whole.reg') 'old' 6 $null {
                param($st, $r) @(($st.There -and $st.Size -gt 1MB -and $st.Text -like 'Windows Registry Editor Version 5.00*' -and (Errors $r) -eq 0), 'expected: the whole registry exported (> 1 MB)') } 600
        }
    }
    catch { Row 'RUN' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { End-Run $id }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    Remove-Fixture
    try { if ([IO.Directory]::Exists($LockedDir)) { Set-DenyCreate $false } } catch { }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $rg = @(Get-Process regedit -ErrorAction SilentlyContinue).Count
    if ($rg) { Out ("regedit.exe processes still running: {0}" -f $rg) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; fixture key removed: {5}; registry restored+identical: {6}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), ($null -eq [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($FixKey)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
