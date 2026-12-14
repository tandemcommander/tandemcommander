<#
.SYNOPSIS
    Feature 485 probe: PictView's Exif information window on photos with crafted Exif blocks.

.DESCRIPTION
    Fixtures under %TEMP%\tc485\p (removed at the end, explicit root only), made by
    probe\mkfix485.py: a real 64 x 48 JPEG picture with one crafted Exif block each (control,
    rational - CVE-2012-2814 class, xp - CVE-2012-2813, nikon - CVE-2012-2837). Each row opens one
    file in PictView (F3 from the panel) and posts CMD_IMG_EXIF (115) to the viewer:

      EXIF  the Exif window must open, its list (2121) must hold the tags (titles in column 0,
            among them the row's expected one), and the program must still run after it
      END   the program answers, closes normally (exit 0) and wrote no bug report

    Before the fix (EXIF.DLL with libexif 0.6.20) the crafted rows end the program or read past the
    data; after it every row passes. The EXIF.DLL under test is the one beside the plug-in of -Exe.

    The product's registry key is exported before, restored and SHA-256-verified after. MUST run
    through tools\run_on_hidden_desktop.ps1. Refuses while another tandemcommander.exe runs. Exit
    code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$OutFile,
    [string[]]$Only,
    [string]$RepoRoot
)
$ErrorActionPreference = 'Stop'
if (-not $RepoRoot) { $RepoRoot = Join-Path $PSScriptRoot '..\..\..' }   # $PSScriptRoot is empty in a parameter default (5.1)
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or ($Only -contains $n) -or (@($Only | Where-Object { $n -like $_ }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('REFUSED: tandemcommander.exe already runs: ' + (($others | ForEach-Object { '' + $_.Id + ' ' + $_.Path }) -join '; ')); exit 99 }

. (Join-Path $RepoRoot 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
if (-not ('Drv485' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
public static class Drv485
{
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr VirtualAllocEx(IntPtr p, IntPtr addr, UIntPtr size, uint type, uint protect);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool VirtualFreeEx(IntPtr p, IntPtr addr, UIntPtr size, uint type);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool ReadProcessMemory(IntPtr p, IntPtr addr, byte[] buf, UIntPtr size, out UIntPtr done);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool WriteProcessMemory(IntPtr p, IntPtr addr, byte[] buf, UIntPtr size, out UIntPtr done);
    public static long SendR(IntPtr h, uint msg, long w, long l)
    {
        IntPtr r; if (SendMessageTimeoutW(h, msg, (IntPtr)w, (IntPtr)l, 0, 15000, out r) == IntPtr.Zero) return -999; return r.ToInt64();
    }
    [DllImport("user32.dll", SetLastError = true, CharSet = CharSet.Unicode, EntryPoint = "SendMessageTimeoutW")] static extern IntPtr SendGetBuf(IntPtr h, uint msg, IntPtr w, [Out] char[] l, uint flags, uint timeout, out IntPtr result);
    public static string LbText(IntPtr combo, int index)
    {
        long len = SendR(combo, 0x0149, index, 0);
        if (len < 0) return null;
        var buf = new char[len + 2]; IntPtr r;
        SendGetBuf(combo, 0x0148, (IntPtr)index, buf, 0, 5000, out r);
        long n = r.ToInt64(); if (n < 0) return null; if (n > len) n = len;
        return new string(buf, 0, (int)n);
    }
    // the texts of column 'sub' of a list view of another (64-bit) process: LVM_GETITEMTEXTW with an
    // LVITEMW in that process's memory
    public static string[] LvTexts(IntPtr lv, int sub)
    {
        var res = new List<string>();
        long n = SendR(lv, 0x1004 /*LVM_GETITEMCOUNT*/, 0, 0);
        if (n <= 0) return res.ToArray();
        uint pid; GetWindowThreadProcessId(lv, out pid);
        IntPtr hp = OpenProcess(0x0008 | 0x0010 | 0x0020, false, pid);
        if (hp == IntPtr.Zero) return null;
        IntPtr mem = VirtualAllocEx(hp, IntPtr.Zero, (UIntPtr)4096, 0x3000, 0x04);
        if (mem == IntPtr.Zero) { CloseHandle(hp); return null; }
        try
        {
            for (int i = 0; i < n && i < 500; i++)
            {
                var item = new byte[88]; // LVITEMW, x64
                BitConverter.GetBytes(0x0001 /*LVIF_TEXT*/).CopyTo(item, 0);
                BitConverter.GetBytes(i).CopyTo(item, 4);
                BitConverter.GetBytes(sub).CopyTo(item, 8);
                BitConverter.GetBytes(mem.ToInt64() + 512).CopyTo(item, 24); // pszText
                BitConverter.GetBytes(1000).CopyTo(item, 32);                // cchTextMax
                UIntPtr done;
                if (!WriteProcessMemory(hp, mem, item, (UIntPtr)item.Length, out done)) return null;
                long len = SendR(lv, 0x1073 /*LVM_GETITEMTEXTW*/, i, mem.ToInt64());
                if (len < 0) { res.Add("<timeout>"); continue; }
                var b = new byte[2000];
                if (!ReadProcessMemory(hp, (IntPtr)(mem.ToInt64() + 512), b, (UIntPtr)2000, out done)) return null;
                var chars = new char[1000]; Buffer.BlockCopy(b, 0, chars, 0, 2000);
                int z = Array.IndexOf(chars, '\0'); if (z < 0) z = chars.Length;
                res.Add(new string(chars, 0, z));
            }
            return res.ToArray();
        }
        finally { VirtualFreeEx(hp, mem, UIntPtr.Zero, 0x8000); CloseHandle(hp); }
    }
}
'@
}

$Root = $TempRoot + '\tc485\p'
$StartDir = $Root + '\start'
$Fix = $Root + '\fix'
$Out = $Root + '\out'
function S([int[]]$codes) { return -join ($codes | ForEach-Object { [char]::ConvertFromUtf32($_) }) }
$Py = 'python'
$PvKey = $RegKey + '\Settings\Plugins Configuration\PictView'

function Exists([string]$p) { return [IO.File]::Exists($LP + $p) }
function Sync([int]$Id) { [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000) }
function Start-P([string]$Left) {
    $a = @('-t', 'T485', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $StartDir), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    Sync $p.Id
    Start-Sleep -Milliseconds 1500
    return $p.Id
}
function Kid([IntPtr]$Dlg, [int]$CtlId, [string]$Cls) { return @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId -and ((-not $Cls) -or [Drv098f]::Cls($_) -eq $Cls) }) | Select-Object -First 1 }
# 111's / 120's helpers (pv120_probe.ps1), copied
function Answer([int]$Id, [double]$Seconds = 25, [int[]]$WantIds = @(6, 2, 1), $Ignore = @()) {
    $r = [pscustomobject]@{ Messages = New-Object System.Collections.ArrayList; Fatal = $null }
    $seen = @{}; $idleSince = $null
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        if (-not (Test-Alive $Id)) { break }
        $boxes = @(Get-Tops $Id | Where-Object { @('#32770', 'OperationStatusWindow') -contains [Drv098f]::Cls($_) -and $Ignore -notcontains $_ -and [Drv098f]::IsWindowEnabled($_) })
        if (-not $boxes.Count) {
            if ($null -eq $idleSince) { $idleSince = $sw.Elapsed.TotalSeconds }
            if ($sw.Elapsed.TotalSeconds - $idleSince -gt 2.0) { break }
            Start-Sleep -Milliseconds 150; continue
        }
        $idleSince = $null
        foreach ($b in $boxes) {
            $key = $b.ToInt64()
            if (-not $seen.ContainsKey($key)) { $seen[$key] = $sw.Elapsed.TotalSeconds; continue }
            if ($sw.Elapsed.TotalSeconds - $seen[$key] -lt 0.7) { continue }
            $seen.Remove($key)
            $d = WinDesc $b
            if ($d -match $FatalRx) { $r.Fatal = $d; return $r }
            if ([Drv098f]::Cls($b) -eq 'OperationStatusWindow') {
                [void]$r.Messages.Add('[shell operation window] ' + (Esc ([Drv098f]::Txt($b))))
                [void][Drv098f]::PostMessageW($b, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
                Start-Sleep -Milliseconds 800; continue
            }
            [void]$r.Messages.Add($d)
            $btn = $null
            foreach ($w in $WantIds) { $btn = Buttons $b | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $w } | Select-Object -First 1; if ($btn) { break } }
            if ($btn) { Click $btn } else { Close-Win $b }
            Start-Sleep -Milliseconds 600
        }
    }
    return $r
}
function Msgs2($r) { if ($r.Messages.Count) { return ($r.Messages -join ' || ') } else { return 'no box' } }
function End-P([string]$Case, [int]$Id, $Before) {
    foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }
    Start-Sleep -Milliseconds 800
    [void](Answer $Id 6 @(6, 1))
    End-Row $Case $Id $null $Before
}
function Focus-File([int]$Id, [string]$Full) { [void](Do-ChangeDir $Id $Full); [void](Serve $Id 8); Sync $Id }
function Open-Viewer([int]$Id, [double]$Seconds = 30) {
    $known = Get-Tops $Id
    Post-Cmd (Get-Main $Id) 742
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        $w = @(Get-Tops $Id | Where-Object { $known -notcontains $_ -and [Drv098f]::Cls($_) -ne '#32770' }) | Select-Object -First 1
        if ($w) { Start-Sleep -Milliseconds 3000; return $w }
        Start-Sleep -Milliseconds 200
    }
    return [IntPtr]::Zero
}
function Close-Viewer([int]$Id, [IntPtr]$Wv) {
    if ($Wv -eq [IntPtr]::Zero -or -not [Drv098f]::IsWindow($Wv)) { return }
    [void][Drv098f]::PostMessageW($Wv, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt 8 -and [Drv098f]::IsWindow($Wv)) { Start-Sleep -Milliseconds 100 }
    [void](Answer $Id 3 @(6, 1))
}
function Title([IntPtr]$Wv) { return [Drv098f]::Txt($Wv) }
function Dims([string]$t) { if ($t -match '\((\d+) x (\d+) x ') { return ('{0}x{1}' -f $Matches[1], $Matches[2]) }; return '?' }
# CMD_IMG_EXIF in viewer $Wv: the Exif dialog's list texts (column 0), or $null when no dialog opened
function Exif-Dialog([int]$Id, [IntPtr]$Wv) {
    $known = Get-Tops $Id
    Post-Cmd $Wv 115
    $dlg = [IntPtr]::Zero; $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 6 -and $dlg -eq [IntPtr]::Zero) {
        $c = @(Get-Tops $Id | Where-Object { $known -notcontains $_ -and [Drv098f]::Cls($_) -eq '#32770' }) | Select-Object -First 1
        if ($c) { $dlg = $c } else { Start-Sleep -Milliseconds 200 }
    }
    if ($dlg -eq [IntPtr]::Zero) { return $null }
    Start-Sleep -Milliseconds 1000
    $lv = Kid $dlg 2121 'SysListView32'
    if (-not $lv) { $r = @('<a box, not the Exif dialog: ' + (WinDesc $dlg) + '>') }
    else { $r = @([Drv485]::LvTexts($lv, 0)) }
    Post-Cmd $dlg 2
    $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt 5 -and [Drv098f]::IsWindow($dlg)) { Start-Sleep -Milliseconds 100 }
    return , $r
}
function Make-Fixtures {
    NewDir $Fix
    $o = & $Py (Join-Path $PSScriptRoot 'mkfix485.py') $Fix 2>&1
    if ("$o" -notmatch 'ok') { throw ('fixtures: ' + "$o") }
}
function Fx([string]$name, [string]$dir) { NewDir $dir; [IO.File]::Copy($LP + $Fix + '\' + $name, $LP + $dir + '\' + $name, $true); return ($dir + '\' + $name) }

# $Case: row name; $Fixture: the file; $Want: a title the Exif window must list
function Run-Row([string]$Case, [string]$Fixture, [string]$Want) {
    if (-not (Want $Case)) { return }
    if ($Case -notmatch '^[a-z0-9-]+$') { throw "bad case name $Case" }
    $d = $Root + '\' + $Case
    $src = Fx $Fixture $d
    if (-not $src.StartsWith($Root + '\')) { throw "fixture outside the root: $src" }
    $id = 0; $before = Reports
    try {
        $id = Start-P $d
        Focus-File $id $src
        $w = Open-Viewer $id
        if ($w -eq [IntPtr]::Zero) { Row $Case 'OPEN' 'FAIL' 'no viewer'; return }
        $texts = Exif-Dialog $id $w
        Start-Sleep -Milliseconds 1500
        $alive = Test-Alive $id
        $n = if ($null -eq $texts) { -1 } else { $texts.Count }
        $has = ($null -ne $texts) -and (@($texts | Where-Object { $_ -eq $Want }).Count -gt 0)
        Row $Case 'EXIF' (V ($alive -and $n -gt 0 -and $has)) ("{0}: {1}; '{2}' listed {3}; program running {4}" -f $Fixture, $(if ($null -eq $texts) { 'no Exif window' } else { "Exif window, {0} entries: {1}" -f $n, (Esc ((@($texts) | Select-Object -First 12) -join ', ')) }), $Want, $has, $alive)
        if ($alive) { Close-Viewer $id $w }
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-P $Case $id $before } }
}

# ---- main ------------------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc485_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Make-Fixtures
    Set-Config
    $dll = Join-Path (Split-Path -Parent $Exe) 'plugins\pictview\exif.dll'
    Out ("pv485_probe (feature 485)")
    Out ("Program : {0}" -f $Exe)
    Out ("EXIF.DLL: {0}, {1} bytes, version {2}, SHA-256 {3}" -f $dll, (Get-Item $dll).Length, (Get-Item $dll).VersionInfo.FileVersion, (Get-FileHash -LiteralPath $dll).Hash)
    Out ("Date    : {0}; ACP {1}; desktop '{2}'; registry key existed {3}; backup SHA-256 {4}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), [Drv098f]::GetACP(), [DeskLib098]::Name(), $existed, $(if ($existed) { (Get-FileHash -LiteralPath $backup).Hash } else { '-' }))
    Out ''
    Run-Row 'control' 'control.jpg' 'XP Title'
    Run-Row 'rational' 'rational.jpg' 'Primary Chromaticities'
    Run-Row 'xp' 'xp.jpg' 'XP Title'
    Run-Row 'nikon' 'nikon.jpg' 'Maker Note'
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try {
        if ([IO.Directory]::Exists($LP + $Root)) {
            foreach ($f in @([IO.Directory]::GetFiles($LP + $Root, '*', 'AllDirectories'))) { [IO.File]::SetAttributes($f, 'Normal') }
            [IO.Directory]::Delete($LP + $Root, $true)
        }
    }
    catch { Out ("Fixture: could not delete $Root : " + $_.Exception.Message) }
    $leftover = @($Started | Where-Object { Test-Alive $_ })
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, $leftover.Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
