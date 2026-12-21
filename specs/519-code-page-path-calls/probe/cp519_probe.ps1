<#
.SYNOPSIS
    Feature 519 probe: the core's calls that took UTF-8 paths through code-page Windows functions -
    moving with permissions, the occupied space of compressed files, Drive Information in a mount
    folder, the UNC check-and-connect chain (Debug seam).

.DESCRIPTION
    The copy/move option "Copy security" is set in the probe's copy of the configuration
    (Configuration\Copy Move Options\1\Copy Security = 1). Rows:
      MOVE-<k>   <row>\src holds one item with an explicit access entry (Everyone: read, icacls);
                 left panel src, right panel dst; Home, Down, F6 (728), the dialogs answered OK.
                 PASS = no permission message, the item is in dst and gone from src, the target's
                 owner and group equal the source's and the explicit entry is there.
                 k = ASCII (control), CZ, ZH, LONG (a 300-character path), DIRCZ (a folder).
      OCC-<k>    <row>\occ is compressed (compact /c) before its files are made (they inherit it);
                 the folder focused, Calculate Occupied Space (739). PASS = no "compressed file size"
                 message. k = ASCII (control), INTL (Czech, Chinese and a 300-character path).
      DRV-<k>    <row>\<name> is a junction to the root of another volume (-Other, default D:\) - what
                 a mount folder is; the left panel shows it; Drive Information (752). PASS = the dialog
                 shows that volume's GUID. k = ASCII (name Zalohy), CZ (name with a-acute).
      UNC-<k>    Debug seam (TC_PROBE_UNC_LOG / _LIST_ERR / _CONNECT_ERR): Change Directory to
                 \\localhost\<share>\x with a share named with a-acute; PASS = the log names exactly
                 \\localhost\<share> for the step. k = BG (listing answers 2: the background attempt
                 runs for real), SIGNIN (listing answers 5, Windows' dialog answered 1223 by the seam).
    The fixture's junctions are removed (the link only) before anything else is deleted.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string]$Other = 'D:\',
    [string]$OccRoot,
    [string[]]$Only
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
if (-not ('Vol519' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class Vol519
{
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool GetVolumeNameForVolumeMountPointW(string mp, StringBuilder name, int len);
    public static string Volume(string mp) { var sb = new StringBuilder(100); return GetVolumeNameForVolumeMountPointW(mp, sb, 100) ? sb.ToString() : ""; }
}
'@
}
$Root = $TempRoot + '\tc519'
$StartDir = $Root + '\start'
$Aa = [string][char]0x00E1
$NameCZ = 'Zlu' + [char]0x0165 + 'ou' + [char]0x010D + 'k' + [char]0x00FD + ' k' + [char]0x016F + [char]0x0148
$NameZH = [string][char]0x4E2D + [char]0x6587 + [char]0x6587 + [char]0x4EF6
$Junctions = New-Object System.Collections.ArrayList
# the OCC-*-OTHER rows: a folder on another volume (default: the build folder, D:) - no junctions there
if (-not $OccRoot) { $OccRoot = Join-Path (Split-Path (Split-Path (Split-Path $Exe))) 'tc519_occ' }

function Start-Tc2([string]$Left, [string]$Right) {
    $a = @('-t', 'T519', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $Right), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    [void][Drv098f]::Send((Get-Main $p.Id), 0, 0, 0, 20000)
    Start-Sleep -Milliseconds 2000
    [void](Serve $p.Id 10)
    return $p.Id
}
# owner, group and DACL of a path as SDDL (\\?\ form: long paths too)
function Sddl([string]$p, [bool]$dir) {
    if ($dir) { $o = New-Object IO.DirectoryInfo ($LP + $p) } else { $o = New-Object IO.FileInfo ($LP + $p) }
    return $o.GetAccessControl([Security.AccessControl.AccessControlSections]'Owner,Group,Access').GetSecurityDescriptorSddlForm([Security.AccessControl.AccessControlSections]'Owner,Group,Access')
}
function SddlPart([string]$s, [string]$tag) { if ($s -match ($tag + ':([^:]*?)(?=[OGDS]:|$)')) { return $Matches[1] } return '' }
function Grant-Everyone([string]$p) {
    $out = & icacls.exe ($LP + $p) /grant '*S-1-1-0:(R)' 2>&1
    if ($LASTEXITCODE -ne 0) { throw ('icacls failed: ' + ($out -join ' ')) }
}

function Run-Move([string]$Case, [string]$Name, [bool]$Dir, [string]$Deep) {
    if (-not (Want $Case)) { return }
    $d = $Root + '\' + $Case
    $src = $d + '\src'; if ($Deep) { $src = $src + '\' + $Deep }
    $dst = $d + '\dst'; if ($Deep) { $dst = $dst + '\' + $Deep }
    NewDir $src; NewDir $dst
    $item = $src + '\' + $Name
    if ($Dir) { NewDir $item; WriteFile ($item + '\inner.txt') 'I' } else { WriteFile $item 'X' }
    Grant-Everyone $item
    $before = Sddl $item $Dir
    $id = 0; $rep = Reports
    try {
        $id = Start-Tc2 $src $dst
        Key $id 0x24; Key $id 0x28
        Start-Sleep -Milliseconds 400
        Post-Cmd (Get-Main $id) 728
        $r = Serve $id 40 @(1, 6)
        End-Row $Case $id $r.Fatal $rep; $id = 0
        $tgt = $dst + '\' + $Name
        if ($Dir) { $moved = [IO.Directory]::Exists($LP + $tgt) -and -not [IO.Directory]::Exists($LP + $item) }
        else { $moved = [IO.File]::Exists($LP + $tgt) -and -not [IO.File]::Exists($LP + $item) }
        $after = ''; if ($moved) { $after = Sddl $tgt $Dir }
        $msgs = Msgs $r
        $permMsg = $msgs.Contains('Owner or Permissions')
        $sameOwner = $moved -and ((SddlPart $before 'O') -eq (SddlPart $after 'O')) -and ((SddlPart $before 'G') -eq (SddlPart $after 'G'))
        $ace = $after -match '\(A;[^;]*;(FR|0x1200a9);;;WD\)'
        $ok = $moved -and -not $permMsg -and $sameOwner -and $ace
        Row $Case 'RUN' (V $ok) ("moved {0}; owner+group equal {1}; Everyone read entry {2}; path {3} chars; windows: {4}; target {5}" -f $moved, $sameOwner, $ace, $item.Length, $msgs, $after)
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $null $rep } }
}

function Run-Occ([string]$Case, [string[]]$Names, [string]$Deep, [string]$Base) {
    if (-not (Want $Case)) { return }
    if (-not $Base) { $Base = $Root }
    $d = $Base + '\' + $Case
    $occ = $d + '\occ'
    NewDir $occ
    $c = & compact.exe /c /q $occ 2>&1
    $sub = $occ; if ($Deep) { $sub = $occ + '\' + $Deep; NewDir $sub }
    foreach ($n in $Names) { [IO.File]::WriteAllText($LP + $occ + '\' + $n + '.txt', ('x' * 100000)) }
    if ($Deep) { [IO.File]::WriteAllText($LP + $sub + '\' + $NameCZ + '.txt', ('x' * 100000)) }
    $compressed = @(Get-ChildItem -LiteralPath ($LP + $occ) -Recurse -File | Where-Object { $_.Attributes -band [IO.FileAttributes]::Compressed }).Count
    $id = 0; $rep = Reports
    try {
        $id = Start-Tc2 $d $StartDir
        Key $id 0x24; Key $id 0x28
        Start-Sleep -Milliseconds 400
        Post-Cmd (Get-Main $id) 739
        $r = Serve $id 40 @(1, 6)
        End-Row $Case $id $r.Fatal $rep; $id = 0
        $msgs = Msgs $r
        $err = $msgs -match 'compressed file size'
        Row $Case 'RUN' (V ((-not $err) -and $compressed -gt 0)) ("compressed files {0}; compressed-size message {1}; windows: {2}" -f $compressed, $err, $msgs)
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $null $rep } }
}

function New-Junction([string]$Link, [string]$Target) {
    NewDir $Link
    [void]$Junctions.Add($Link)
    $out = & cmd.exe /c rmdir ('"' + $Link + '"') 2>&1
    $out = & cmd.exe /c mklink /J ('"' + $Link + '"') ('"' + $Target + '"') 2>&1
    if ($LASTEXITCODE -ne 0) { throw ('mklink failed: ' + ($out -join ' ')) }
}

function Run-Drv([string]$Case, [string]$Name) {
    if (-not (Want $Case)) { return }
    $vol = [Vol519]::Volume($Other)
    if (-not $vol) { Row $Case 'RUN' 'NOT DRIVEN' ("no volume behind " + $Other); return }
    $d = $Root + '\' + $Case
    NewDir $d
    $j = $d + '\' + $Name
    New-Junction $j $vol
    $id = 0; $rep = Reports
    try {
        $id = Start-Tc2 $j $StartDir
        $known = Get-Tops $id
        Post-Cmd (Get-Main $id) 752
        $w = Wait-NewWin $id $known 15
        $text = '<no window>'
        if ($w -ne [IntPtr]::Zero) {
            Start-Sleep -Milliseconds 800
            # the values are read-only edits (571 mount point, 572 GUID path): WM_GETTEXT, not GetWindowText
            $mp = ''; $gp = ''
            $c = Find-Ctl $w 571; if ($c -ne [IntPtr]::Zero) { $mp = [Drv098f]::GetText($c, 5000) }
            $c = Find-Ctl $w 572; if ($c -ne [IntPtr]::Zero) { $gp = [Drv098f]::GetText($c, 5000) }
            $text = ("mount point '{0}'; GUID path '{1}'" -f (Esc $mp), (Esc $gp))
            Close-Win $w
        }
        [void](Serve $id 10)
        End-Row $Case $id $null $rep; $id = 0
        $guid = $vol.Substring(4).TrimEnd('\')
        $ok = $text.Contains($guid)
        Row $Case 'RUN' (V $ok) ("expects {0}; dialog: {1}" -f $guid, $text)
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $null $rep } }
}

function Run-Unc([string]$Case, [string]$ListErr, [string]$ConnectErr, [string]$Expect) {
    if (-not (Want $Case)) { return }
    $share = 'Z' + $Aa + 'lohy519'
    $root = '\\localhost\' + $share
    $log = $TempRoot + '\tc519_unc_' + $Case + '.log'
    if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }
    $env:TC_PROBE_UNC_LOG = $log; $env:TC_PROBE_UNC_LIST_ERR = $ListErr; $env:TC_PROBE_UNC_CONNECT_ERR = $ConnectErr
    $id = 0; $rep = Reports
    try {
        $id = Start-Tc2 $StartDir $StartDir
        $known = Get-Tops $id
        $held = Do-ChangeDir $id ($root + '\x')
        # the answer (an error, the re-opened Change Directory) can take seconds: wait for it, then serve
        [void](Wait-NewWin $id $known 25)
        $r = Serve $id 40 @(1, 6)
        End-Row $Case $id $r.Fatal $rep; $id = 0
        $lines = @(); if (Test-Path -LiteralPath $log) { $lines = @([IO.File]::ReadAllLines($log, $Utf8)) }
        $want = $Expect + ' ' + $root
        $hit = @($lines | Where-Object { $_.StartsWith($want + ' ') -or $_ -ceq $want }).Count -gt 0
        $seamAbsent = $lines.Count -eq 0
        $verdict = V $hit
        Row $Case 'RUN' $verdict ("typed {0}; expects '{1} {2}'; log: {3}; windows: {4}" -f $held, $Expect, (Esc $root), $(if ($seamAbsent) { '<empty - no seam in this build>' } else { (($lines | ForEach-Object { Esc $_ }) -join ' / ') }), (Msgs $r))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        if ($id) { End-Row $Case $id $null $rep }
        Remove-Item Env:\TC_PROBE_UNC_LOG, Env:\TC_PROBE_UNC_LIST_ERR, Env:\TC_PROBE_UNC_CONNECT_ERR -ErrorAction SilentlyContinue
        if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }
    }
}

function Remove-Fixture {
    # the junctions lead to another volume's root: the links are removed first (rmdir of a junction
    # removes the link only); nothing is deleted while one is left
    foreach ($j in @($Junctions)) { if ([IO.Directory]::Exists($LP + $j)) { & cmd.exe /c rmdir ('"' + $j + '"') 2>&1 | Out-Null } }
    if ($OccRoot -and [IO.Directory]::Exists($LP + $OccRoot)) {
        if (@(Get-ChildItem -LiteralPath ($LP + $OccRoot) -Recurse -Directory -Attributes ReparsePoint -ErrorAction SilentlyContinue).Count) { Out ('Fixture: a link in ' + $OccRoot + ' - NOT deleted'); return $false }
        [IO.Directory]::Delete($LP + $OccRoot, $true)
    }
    if (-not [IO.Directory]::Exists($LP + $Root)) { return $true }
    $left = @(Get-ChildItem -LiteralPath ($LP + $Root) -Recurse -Directory -Attributes ReparsePoint -ErrorAction SilentlyContinue)
    if ($left.Count) { Out ('Fixture: a link is left - NOT deleted: ' + $left[0].FullName); return $false }
    [IO.Directory]::Delete($LP + $Root, $true)
    return (-not [IO.Directory]::Exists($LP + $Root))
}

$backup = Join-Path $env:TEMP 'tc519_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0; $fixtureGone = $false
try {
    if ([IO.Directory]::Exists($LP + $Root) -or [IO.Directory]::Exists($LP + $OccRoot)) { if (-not (Remove-Fixture)) { throw 'old fixture cannot be removed' } }
    NewDir $StartDir
    Set-Config
    & reg.exe add "$RegKey\Settings\Configuration\Copy Move Options\1" /v 'Copy Security' /t REG_DWORD /d 1 /f | Out-Null
    Out ("cp519_probe (feature 519) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; ACP {2}; other volume {3} = {4}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, [Drv098f]::GetACP(), $Other, [Vol519]::Volume($Other))
    Out ''
    $deep = ('L' * 120) + '\' + ('M' * 120)
    Run-Move 'MOVE-ASCII' 'plain.txt' $false ''
    Run-Move 'MOVE-CZ' ($NameCZ + '.txt') $false ''
    Run-Move 'MOVE-ZH' ($NameZH + '.txt') $false ''
    Run-Move 'MOVE-LONG' ($NameCZ + '.txt') $false $deep
    Run-Move 'MOVE-DIRCZ' $NameCZ $true ''
    Run-Occ 'OCC-ASCII' @('plain') ''
    Run-Occ 'OCC-INTL' @($NameCZ, $NameZH) $deep
    # a volume without 8.3 names: there the old code's short-name retry cannot help
    Run-Occ 'OCC-ASCII-OTHER' @('plain') '' $OccRoot
    Run-Occ 'OCC-INTL-OTHER' @($NameCZ, $NameZH) $deep $OccRoot
    Run-Drv 'DRV-ASCII' 'Zalohy'
    Run-Drv 'DRV-CZ' ('Z' + $Aa + 'lohy')
    Run-Unc 'UNC-BG' '2' '' 'background'
    Run-Unc 'UNC-SIGNIN' '5' '1223' 'connect'
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { $fixtureGone = Remove-Fixture } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, $fixtureGone, $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
