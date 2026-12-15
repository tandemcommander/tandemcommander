<#
.SYNOPSIS
    Feature 489 probe: the Undelete plug-in opens small NTFS, FAT12, FAT32 and exFAT disk images in
    which one on-disk value is out of range (make_images489.py) without corrupting memory, crashing
    or hanging - each damaged structure is skipped or the volume is refused with a message - and
    still lists and restores the deleted files of the well-formed images.

.DESCRIPTION
    Fixtures under %TEMP%\tc489_un (removed at the end): make_images489.py writes the images and
    cases.json. Per image, one program instance (left panel: an empty folder, right panel: the
    case's output folder):
      OPEN     Change Directory "del:<image>\{All Deleted Files}"; every box is answered (OK / Yes).
               fixed: PASS when the program lived through it - no fatal window (run-time check,
               heap check, assertion, crash report), not ended, answering WM_NULL - and either the
               listing opened or a message refused the volume. before: the outcome is reported
               (CRASH / FATAL / HANG / ok) - the control that the images reach the defects.
      RESTORE  when the listing opened: Select All, Copy (F5) into the output folder, every box
               answered (Skip / Yes / OK; the Damaged Filename dialog with C-caron and All).
               fixed: PASS when nothing fatal happened.
      CONTENT  base images, fat2, ntfs mix-kind (one data kind per stream: the resident copy),
               ntfs mark-dag (opened with "Show empty directories" off), exfat last-slot (a file
               entry in the directory's last slot; the rest still lists) and exfat renamed-qdel,
               moved8, deforder (a deleted folder below renamed or moved ones, opened at its real
               path - reviews 5 and 6 of 489):
               every expected deleted file's content is among the restored files.
      END      the instance closes normally: exit 0, no stray window, no new crash report.
    -Expect before marks OPEN / RESTORE rows INFO (the outcome is the measurement).
    NOT DRIVEN (recorded): raw volumes (admin rights), the Connect dialog's image box (route driven
    by 104's und-image row; the same RootPathFromFull path).

    MUST run through tools\run_on_hidden_desktop.ps1 (refuses on the Default desktop). Refuses
    while any tandemcommander.exe runs. HKCU\Software\Tandem Commander exported before, restored
    and SHA-256-verified after. Exit code = number of FAIL rows.

.NOTES
    Windows PowerShell 5.1 compatible; pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [ValidateSet('fixed', 'before')][string]$Expect = 'fixed',
    [string]$OutFile,
    [string[]]$Only,
    [double]$OpenSeconds = 45,
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('REFUSED: tandemcommander.exe already runs: ' + (($others | ForEach-Object { '' + $_.Id + ' ' + $_.Path }) -join '; ')); exit 99 }
if (-not ('Desk489' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class Desk489
{
    [DllImport("user32.dll")] public static extern IntPtr GetThreadDesktop(uint threadId);
    [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
    [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)] public static extern bool GetUserObjectInformationW(IntPtr h, int index, StringBuilder info, int length, out int needed);
    public static string Name()
    {
        var sb = new StringBuilder(256); int needed;
        if (!GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()), 2, sb, sb.Capacity * 2, out needed)) return "";
        return sb.ToString();
    }
}
'@
}
$deskName = [Desk489]::Name()
if (-not $deskName -or $deskName -ieq 'Default' -or $deskName -ieq 'Winlogon') { Write-Output ("REFUSED: this probe must run on a hidden desktop (tools\run_on_hidden_desktop.ps1); the current desktop is '{0}'" -f $deskName); exit 98 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')

$Fixed = ($Expect -eq 'fixed')
$Root = $TempRoot + '\tc489_un'
$StartDir = $Root + '\start'
$ImgDir = $Root + '\img'
$CCaron = [string][char]0x010C
$AllDeleted = '{All Deleted Files}'

function Sync([int]$Id) { [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000) }
function Kid([IntPtr]$Dlg, [int]$CtlId, [string]$Cls) { return @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId -and ((-not $Cls) -or [Drv098f]::Cls($_) -eq $Cls) }) | Select-Object -First 1 }
function Start-P([string]$Left, [string]$Right) {
    $a = @('-t', 'T489', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $Right), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    if ((Get-Process -Id $p.Id).Path -ine $Exe) { throw "pid $($p.Id) is not $Exe" }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    Sync $p.Id
    Start-Sleep -Milliseconds 1500
    return $p.Id
}
function Contents([string]$dir) {
    $m = @()
    if (-not [IO.Directory]::Exists($LP + $dir)) { return $m }
    foreach ($e in [IO.Directory]::GetFiles($LP + $dir, '*', [IO.SearchOption]::AllDirectories)) {
        $m += [IO.File]::ReadAllText($e, (New-Object Text.ASCIIEncoding))
    }
    return $m
}
# the outcome of a step: CRASH (the process ended), FATAL (a fatal window), HANG (no answer), ok
function Outcome($Id, $r) {
    if ($r.Fatal) { return 'FATAL' }
    if ($r.Died -or -not (Test-Alive $Id)) { return 'CRASH' }
    if ($r.TimedOut) { return 'HANG' }
    $m = Get-Main $Id
    if ($m -eq [IntPtr]::Zero -or -not [Drv098f]::Send($m, 0, 0, 0, 10000)) { return 'HANG' }
    return 'ok'
}

function Open-Deleted([int]$Id, [string]$Image) {
    # review 4 of 489: exfat-renamed is opened at the live path below renamed directories
    $target = 'del:' + $Image + '\' + $(if ($Image -like '*exfat-deforder*') { 'M\D\E' } elseif ($Image -like '*exfat-moved*') { 'M\B\Q\X' } elseif ($Image -like '*exfat-renamed*') { 'olddir\P\Q' } else { $AllDeleted })
    [void](Do-ChangeDir $Id $target)
    $r = Serve $Id $OpenSeconds @(1, 6)
    $o = Outcome $Id $r
    $loc = ''
    if ($o -eq 'ok') { Sync $Id; $loc = Get-Loc $Id }
    return [pscustomobject]@{ Outcome = $o; Listed = ($loc -like ('*' + $AllDeleted) -or $loc -like '*\P\Q' -or $loc -like '*\Q\X' -or $loc -like '*\D\E'); Loc = $loc; Msgs = (Msgs $r); Fatal = $r.Fatal }
}

# Select All + Copy (F5) into the other panel; answers the Damaged Filename dialog (C-caron, All on the
# first) and every other box (Skip / Yes / OK)
function Restore-All([int]$Id) {
    $res = [pscustomobject]@{ Prompts = 0; Boxes = New-Object System.Collections.ArrayList; Fatal = $null; Died = $false; TimedOut = $false }
    Post-Cmd (Get-Main $Id) 842; Start-Sleep -Milliseconds 1500; Sync $Id
    $dlg = Open-ByCmd $Id 727 15
    if ($dlg -eq [IntPtr]::Zero) { [void]$res.Boxes.Add('Copy (727) opened no window'); return $res }
    $d0 = WinDesc $dlg
    if ($d0 -match $FatalRx) { $res.Fatal = $d0; return $res }
    if ([Drv098f]::Cls($dlg) -eq '#32770' -and -not (Find-Ctl $dlg 210)) { [void]$res.Boxes.Add($d0); Click-Ok $dlg; return $res }
    Click-Ok $dlg
    $seen = @{}; $idleSince = $null
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        if ($sw.Elapsed.TotalSeconds -gt 90) { $res.TimedOut = $true; break }
        if (-not (Test-Alive $Id)) { $res.Died = $true; break }
        $wins = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })
        if (-not $wins.Count) {
            if ($null -eq $idleSince) { $idleSince = $sw.Elapsed.TotalSeconds }
            if ($sw.Elapsed.TotalSeconds - $idleSince -gt 2.5 -and [Drv098f]::IsWindowEnabled((Get-Main $Id))) { break }
            Start-Sleep -Milliseconds 150; continue
        }
        $idleSince = $null
        foreach ($h in $wins) {
            if (-not [Drv098f]::IsWindow($h)) { continue }
            $d = WinDesc $h
            if ($d -match $FatalRx) { $res.Fatal = $d; return $res }
            if (-not [Drv098f]::IsWindowEnabled($h)) { continue }
            $key = $h.ToInt64()
            if (-not $seen.ContainsKey($key)) { $seen[$key] = $sw.Elapsed.TotalSeconds; continue }
            if ($sw.Elapsed.TotalSeconds - [double]$seen[$key] -lt 0.6) { continue }
            $ed = Kid $h 1301 'Edit'; $all = Kid $h 1302 'Button'
            if ($ed -and $all) {
                $t = [Drv098f]::GetText($ed, 5000)
                $res.Prompts++
                $new = $CCaron; if ($t.Length -gt 1) { $new = $CCaron + $t.Substring(1) }
                [void][Drv098f]::SetText($ed, $new, 5000)
                if ($res.Prompts -eq 1) { Click $all } else { Click (Kid $h 1 'Button') }
                $seen.Remove($key); Start-Sleep -Milliseconds 700; continue
            }
            $btn = Buttons $h
            $ids = @($btn | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) })
            if (($ids.Count -eq 1 -and $ids[0] -eq 2) -or ($ids.Count -eq 0)) { continue }   # progress
            [void]$res.Boxes.Add((Tail $d 160))
            $pick = $null
            foreach ($w in @(173, 6, 1)) { $pick = $btn | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $w } | Select-Object -First 1; if ($pick) { break } }
            if ($pick) { Click $pick } else { Close-Win $h }
            $seen.Remove($key); Start-Sleep -Milliseconds 600
        }
        Start-Sleep -Milliseconds 150
    }
    return $res
}

function Run-Case($c) {
    $Case = $c.image -replace '\.img$', ''
    $out = $Root + '\out_' + $Case; NewDir $out
    $id = 0; $before = Reports; $fatal = $null
    # review 3 of 489: mark-dag is opened with "Show empty directories" off (the marking of the
    # directories that hold deleted files runs only then); every other image with the default (on).
    # The whole key is restored at the end.
    $cfg = 'HKCU:\Software\Tandem Commander\Settings\Plugins Configuration\UNDELETE'
    if (-not (Test-Path -LiteralPath $cfg)) { [void](New-Item -Path $cfg) }
    Set-ItemProperty -LiteralPath $cfg -Name 'Show Empty Dirs' -Value ([int]($c.mutation -ne 'mark-dag')) -Type DWord
    try {
        $id = Start-P $StartDir $out
        $o = Open-Deleted $id ($ImgDir + '\' + $c.image)
        $facts = ("{0}; listed {1}; windows: {2}" -f $o.Outcome, $o.Listed, (Tail $o.Msgs 300))
        if ($o.Fatal) { $fatal = $o.Fatal }
        # the images whose content is checked must list (a refusal is a FAIL there - review 4 of 489:
        # the healthy exfat-renamed answered "Path not found." and passed); the others may be refused
        $mustList = @('base', 'renamed', 'renamed-qdel', 'moved8', 'deforder', 'fat2', 'mix-kind', 'last-slot', 'mark-dag') -contains $c.mutation
        if ($Fixed) { $v = V ($o.Outcome -eq 'ok' -and ($o.Listed -or (-not $mustList -and $o.Msgs -ne 'no window'))) } else { $v = 'INFO' }
        Row $Case 'OPEN' $v $facts
        if ($o.Outcome -ne 'ok') { return }
        if (-not $o.Listed) { return }
        $r = Restore-All $id
        $ro = 'ok'
        if ($r.Fatal) { $ro = 'FATAL'; $fatal = $r.Fatal } elseif ($r.Died) { $ro = 'CRASH' } elseif ($r.TimedOut) { $ro = 'HANG' }
        $got = @(Contents $out)
        if ($Fixed) { $v = V ($ro -eq 'ok') } else { $v = 'INFO' }
        Row $Case 'RESTORE' $v ("{0}; files restored {1}; damaged-name prompts {2}; boxes {3}{4}" -f $ro, $got.Count, $r.Prompts, $r.Boxes.Count, $(if ($r.Boxes.Count) { ' [' + (($r.Boxes | Select-Object -First 4) -join ' || ') + ']' } else { '' }))
        if ($mustList) {
            $miss = @($c.files | Where-Object { $got -notcontains $_.content } | ForEach-Object { $_.name })
            Row $Case 'CONTENT' (V ($miss.Count -eq 0)) ("expected {0} deleted file(s), restored {1}; missing: {2}" -f @($c.files).Count, $got.Count, $(if ($miss.Count) { $miss -join ', ' } else { 'none' }))
        }
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        if ($id) {
            foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { if (-not $fatal) { [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) } }
            Start-Sleep -Milliseconds 800
            if ($Fixed) { End-Row $Case $id $fatal $before }
            else {
                if (Test-Alive $id) { Kill-Mine $id }
                $rep = Take-Reports $before
                Row $Case 'END' 'INFO' ("crash reports {0}{1}" -f $rep.Count, $(if ($rep.Count) { ' [' + ($rep -join ' ;; ') + ']' } else { '' }))
            }
        }
    }
}

# ---- main ---------------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc489_un_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir $ImgDir
    $gen = & $Python (Join-Path $PSScriptRoot 'make_images489.py') $ImgDir 2>&1
    $cases = Get-Content -LiteralPath ($ImgDir + '\cases.json') -Raw | ConvertFrom-Json
    Set-Config
    Out ("undel489_probe (feature 489), expect: {0}" -f $Expect)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; desktop '{1}'; registry key existed {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $deskName, $existed)
    Out ("Images  : {0}" -f (($gen | ForEach-Object { '' + $_ }) -join ' '))
    Out ''
    foreach ($c in $cases) {
        $n = $c.image -replace '\.img$', ''
        if ($Only -and -not ($Only | Where-Object { $n -like $_ })) { continue }
        Run-Case $c
    }
    if (-not $Only) {
        foreach ($nd in @('raw volumes (\\.\X:): opening a volume needs admin rights; the same snapshot parsers read it',
                          'the Connect dialog image box: driven by 104 (und-image); it ends in the same RootPathFromFull / CVolume::Open')) { Row 'nd' 'ROUTE' 'NOT DRIVEN' $nd }
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ("Fixture: could not delete $Root : " + $_.Exception.Message) }
    $leftover = @($Started | Where-Object { Test-Alive $_ })
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, $leftover.Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
