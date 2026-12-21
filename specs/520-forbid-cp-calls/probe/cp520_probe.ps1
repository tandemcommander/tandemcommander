<#
.SYNOPSIS
    Feature 520 probe: places whose code-page Windows call was replaced by the wide one and whose
    effect a user sees - a file:/// address in Change Directory, Drive Information of a mount folder.

.DESCRIPTION
    Rows:
      URL-<k>    Change Directory (862) with "file:///<folder>" (forward slashes); PASS = the panel
                 shows exactly <folder> and no message came. k = ASCII (control), CZ (Czech letters),
                 ZH (Chinese) - the code-page conversion passed these bytes through unchanged (PASS
                 before too) - and LONG (a folder of more than MAX_PATH characters: the code-page
                 conversion had a MAX_PATH buffer and refused it), PCT8 (the Chinese name %-escaped
                 as UTF-8 bytes, as a browser copies it: "%E4%B8%AD%E6%96%87" - the code-page
                 conversion passed the bytes through, PathCreateFromUrlW alone reads each %XX as one
                 letter; review 1) and PCT1 (a Latin-1 name escaped one byte per letter, as
                 UrlCreateFromPathW writes it: "%C1rv%EDz").
      DRV-<k>    Drive Information (752) in the left panel's folder; PASS = the file system name
                 (561), the capacity (554) and the free space (556) are shown. k = ASCII (C:\, the
                 control), CZ (a junction named with Czech letters to the root of -Other, a mount
                 folder).
      NET-INTL   the Disconnect dialog / mapped drive of a share named outside the code page:
                 needs a network share - NOT DRIVEN (owed to a person).
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    The junction is removed (the link only) before anything else is deleted.
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string]$Other = 'D:\',
    [string[]]$Only
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
# a copy of the normal edition shares the probe's registry key; the portable edition (README-portable.txt
# next to its program) keeps its own hive and is no conflict. Checked before and during every row.
$script:ProbePids = New-Object System.Collections.ArrayList
function Foreign-Copies {
    return @(Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object {
            $_.Id -notin $script:ProbePids -and -not ($_.Path -and (Test-Path -LiteralPath (Join-Path (Split-Path $_.Path) 'README-portable.txt')))
        })
}
function Guard { $f = Foreign-Copies; if ($f.Count) { throw ('FOREIGN: a normal-edition tandemcommander.exe started (pid ' + $f[0].Id + ') - the probe stops without touching the key') } }
if ((Foreign-Copies).Count) { Write-Output 'REFUSED: a normal-edition tandemcommander.exe already runs'; exit 99 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
# Windows PowerShell started from PowerShell 7 may not load the module of Get-FileHash (the registry
# check of Restore-Reg): the same SHA-256 through .NET
if (-not (Get-Command Get-FileHash -ErrorAction SilentlyContinue)) {
    function global:Get-FileHash([string]$LiteralPath) {
        $s = [IO.File]::OpenRead($LiteralPath)
        try { $h = [Security.Cryptography.SHA256]::Create().ComputeHash($s) } finally { $s.Dispose() }
        return [pscustomobject]@{ Hash = (($h | ForEach-Object { $_.ToString('X2') }) -join '') }
    }
}
if (-not ('Vol520' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class Vol520
{
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool GetVolumeNameForVolumeMountPointW(string mp, StringBuilder name, int len);
    public static string Volume(string mp) { var sb = new StringBuilder(100); return GetVolumeNameForVolumeMountPointW(mp, sb, 100) ? sb.ToString() : ""; }
}
'@
}
$Root = $TempRoot + '\tc520'
$StartDir = $Root + '\start'
$NameCZ = 'Zlu' + [char]0x0165 + 'ou' + [char]0x010D + 'k' + [char]0x00FD + ' k' + [char]0x016F + [char]0x0148
$NameZH = [string][char]0x4E2D + [char]0x6587 + [char]0x6587 + [char]0x4EF6
$Junctions = New-Object System.Collections.ArrayList

function Start-Tc2([string]$Left, [string]$Right) {
    $a = @('-t', 'T520', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $Right), '-p', '1')
    Guard
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$script:ProbePids.Add($p.Id)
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

function Esc-Utf8([string]$s) {
    return (([Text.Encoding]::UTF8.GetBytes($s) | ForEach-Object { if ($_ -lt 0x80) { [string][char]$_ } else { '%{0:X2}' -f $_ } }) -join '')
}
function Esc-Latin1([string]$s) {
    return (($s.ToCharArray() | ForEach-Object { if ([int]$_ -lt 0x80) { [string]$_ } else { '%{0:X2}' -f [int]$_ } }) -join '')
}
function Run-Url([string]$Case, [string]$Name, [string]$Escape = '') {
    if (-not (Want $Case)) { return }
    $target = $Root + '\' + $Case + '\' + $Name
    NewDir $target
    $url = 'file:///' + ($target -replace '\\', '/')
    if ($Escape -eq 'utf8') { $url = 'file:///' + (($Root + '\' + $Case) -replace '\\', '/') + '/' + (Esc-Utf8 $Name) }
    if ($Escape -eq 'latin1') { $url = 'file:///' + (($Root + '\' + $Case) -replace '\\', '/') + '/' + (Esc-Latin1 $Name) }
    $id = 0; $rep = Reports
    try {
        $id = Start-Tc2 $StartDir $StartDir
        $known = Get-Tops $id
        $held = Do-ChangeDir $id $url
        [void](Wait-NewWin $id $known 5)
        $r = Serve $id 20 @(1, 6)
        $msgs = Msgs $r
        $loc = Get-Loc $id
        End-Row $Case $id $r.Fatal $rep; $id = 0
        $ok = $held -and ($loc.TrimEnd('\') -ceq $target) -and $r.Messages.Count -eq 0
        Row $Case 'RUN' (V $ok) ("typed {0} ({1}); panel '{2}'; expects '{3}'; windows: {4}" -f $held, (Esc $url), (Esc $loc), (Esc $target), $msgs)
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
    $dir = $StartDir
    if ($Name) {
        $vol = [Vol520]::Volume($Other)
        if (-not $vol) { Row $Case 'RUN' 'NOT DRIVEN' ("no volume behind " + $Other); return }
        $d = $Root + '\' + $Case
        NewDir $d
        $dir = $d + '\' + $Name
        New-Junction $dir $vol
    }
    $id = 0; $rep = Reports
    try {
        $id = Start-Tc2 $dir $StartDir
        $known = Get-Tops $id
        Post-Cmd (Get-Main $id) 752
        $w = Wait-NewWin $id $known 15
        $fs = ''; $cap = ''; $free = ''
        if ($w -ne [IntPtr]::Zero) {
            Start-Sleep -Milliseconds 800
            $c = Find-Ctl $w 561; if ($c -ne [IntPtr]::Zero) { $fs = [Drv098f]::GetText($c, 5000) }
            $c = Find-Ctl $w 554; if ($c -ne [IntPtr]::Zero) { $cap = [Drv098f]::GetText($c, 5000) }
            $c = Find-Ctl $w 556; if ($c -ne [IntPtr]::Zero) { $free = [Drv098f]::GetText($c, 5000) }
            Close-Win $w
        }
        [void](Serve $id 10)
        End-Row $Case $id $null $rep; $id = 0
        $ok = ($fs -match '\S') -and ($cap -match '\d') -and ($free -match '\d')
        Row $Case 'RUN' (V $ok) ("folder '{0}'; file system '{1}'; capacity '{2}'; free '{3}'" -f (Esc $dir), (Esc $fs), (Esc $cap), (Esc $free))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $null $rep } }
}

function Remove-Fixture {
    foreach ($j in @($Junctions)) { if ([IO.Directory]::Exists($LP + $j)) { & cmd.exe /c rmdir ('"' + $j + '"') 2>&1 | Out-Null } }
    if (-not [IO.Directory]::Exists($LP + $Root)) { return $true }
    $left = @(Get-ChildItem -LiteralPath ($LP + $Root) -Recurse -Directory -Attributes ReparsePoint -ErrorAction SilentlyContinue)
    if ($left.Count) { Out ('Fixture: a link is left - NOT deleted: ' + $left[0].FullName); return $false }
    [IO.Directory]::Delete($LP + $Root, $true)
    return (-not [IO.Directory]::Exists($LP + $Root))
}

$backup = Join-Path $env:TEMP 'tc520_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0; $fixtureGone = $false
try {
    if ([IO.Directory]::Exists($LP + $Root)) { if (-not (Remove-Fixture)) { throw 'old fixture cannot be removed' } }
    NewDir $StartDir
    Set-Config
    Out ("cp520_probe (feature 520) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; ACP {2}; other volume {3} = {4}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, [Drv098f]::GetACP(), $Other, [Vol520]::Volume($Other))
    Out ''
    Run-Url 'URL-ASCII' 'Plain'; Guard
    Run-Url 'URL-CZ' $NameCZ; Guard
    Run-Url 'URL-ZH' $NameZH; Guard
    Run-Url 'URL-LONG' (('L' * 120) + '\' + ('M' * 120) + '\' + $NameCZ); Guard
    Run-Url 'URL-PCT8' $NameZH 'utf8'; Guard
    Run-Url 'URL-PCT1' ([string][char]0xC1 + 'rv' + [char]0xED + 'z') 'latin1'; Guard
    Run-Drv 'DRV-ASCII' ''; Guard
    Run-Drv 'DRV-CZ' ('Z' + [char]0x00E1 + 'lohy'); Guard
    if (Want 'NET-INTL') { Row 'NET-INTL' 'RUN' 'NOT DRIVEN' 'a network share named outside the code page is needed (Disconnect dialog, Connect dialog, mapped-drive label) - owed to a person' }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    # never restore the shared key while a normal-edition copy runs (it would write its state back
    # over it when closed): wait up to 20 minutes for it, else keep the backup for a person
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ((Foreign-Copies).Count -and $sw.Elapsed.TotalMinutes -lt 20) { Start-Sleep -Seconds 10 }
    if ((Foreign-Copies).Count) { Out ("Registry: NOT restored - a normal-edition copy still runs; restore from " + $backup) }
    else {
        try { $restored = Restore-Reg $backup $existed } catch { Out ('Registry: restore check failed - ' + $_.Exception.Message + '; backup kept: ' + $backup) }
        if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    }
    try { $fixtureGone = Remove-Fixture } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, $fixtureGone, $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
