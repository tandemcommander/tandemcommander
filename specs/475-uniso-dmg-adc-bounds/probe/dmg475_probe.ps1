<#
.SYNOPSIS
    DMG images and the ISO plug-in's DMG reader (feature 475): crafted ADC blocks, property list ranges and
    block tables must be refused with a message box - never a write or read outside the block, a crash, the
    core's "Insufficient memory" box, or a deleted image; valid DMGs (ADC, zlib, bzip2, raw) unpack whole.

.DESCRIPTION
    Images by img475.py (written from scratch: an inner plain ISO 9660 image with TOP.TXT and BIG.TXT,
    stored in DMG chunks; see the script). Every row unpacks the whole image (Alt+F9) with "Delete archive
    after unpacking" checked:
      V-ADC V-ZLIB V-BZIP2 V-RAW            valid images - PASS = top.txt and big.txt with their content, no
                                            window, the image deleted
      A-OVER A-REF A-BACK A-TRUNC A-SHORT A-TRUNC3 A-PAD A-FILE
                                            sector 0 a crafted ADC chunk (A-PAD: every ADC chunk
                                            valid plus one trailing input byte; A-FILE: the damaged chunk
                                            inside BIG.TXT, read only at extraction) - PASS = no fatal window, the ADC
                                            block-error box, no memory box, the image kept
      P-UNDER P-PAST P-NODATA B-HUGE B-INPAST B-SHORTMISH B-COPYPAST
                                            a crafted property list or block table - PASS = no fatal window,
                                            the property-list box, no memory box, the image kept
      B-GAP                                 review 1: no block holds sector 0 - PASS = the "does not contain a
                                            data block" box, no fatal window, the image kept
    Unpack: the left panel shows <row>\src, Home, End focuses the image, Alt+F9 (851), the target field (210)
    set to <row>\tgt, "Delete archive after unpacking" (6210) checked, OK. A memory box is answered Ignore
    (5: the allocation returns NULL, never Abort - it ends the program). Every row also fails on a program
    exit, a bug report, a fatal window (a Debug CRT heap-corruption report included), or a main window that
    does not answer within 10 s (End-Row).
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII. Built on specs\403-uniso-dir-length\probe\iso403_probe.ps1.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Lib
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -eq $_ }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $Lib) { $Lib = Join-Path $Here '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
. $Lib
$Root = $TempRoot + '\tc475'
$StartDir = $Root + '\start'
$AdcErr = 'ADC-compressed block failed'
$PlistErr = 'valid Property List'

function Tgt-Files([string]$Tgt) {
    if (-not [IO.Directory]::Exists($LP + $Tgt)) { return @() }
    $base = ($LP + $Tgt + '\')
    return @([IO.Directory]::GetFiles($LP + $Tgt, '*', [IO.SearchOption]::AllDirectories) | ForEach-Object { $_.Substring($base.Length).Replace('\', '/') } | Sort-Object)
}
function Content([string]$Tgt, [string]$Rel) { try { return [IO.File]::ReadAllText($LP + $Tgt + '\' + $Rel.Replace('/', '\')) } catch { return '<none>' } }
function Find-Btn([IntPtr]$Dlg, [int]$CtlId) {
    return (@([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::GetDlgCtrlID($_) -eq $CtlId }) | Select-Object -First 1)
}
function Set-Field([IntPtr]$Dlg, [int]$CtlId, [string]$Text) {
    $f = Find-Ctl $Dlg $CtlId
    if ($f -eq [IntPtr]::Zero) { throw "field $CtlId not found" }
    [void][Drv098f]::SetText($f, $Text, 5000)
    if ([Drv098f]::GetText($f, 5000) -cne $Text) { throw "field $CtlId did not take the text" }
}

# exactly the files of $Want (relative path -> content, $null = any; compared without case) in tgt; @(ok, facts)
function Check-Files([string]$Tgt, $Want) {
    $files = @(Tgt-Files $Tgt)
    $low = @($files | ForEach-Object { $_.ToLowerInvariant() })
    $missing = @($Want.Keys | Where-Object { $low -notcontains $_.ToLowerInvariant() })
    $bad = @($Want.Keys | Where-Object { $low -contains $_.ToLowerInvariant() } | Where-Object {
            $k = $_.ToLowerInvariant(); $real = @($files | Where-Object { $_.ToLowerInvariant() -eq $k })[0]
            $Want[$_] -ne $null -and (Content $Tgt $real) -cne $Want[$_] })
    $ok = ($files.Count -eq $Want.Count -and $missing.Count -eq 0 -and $bad.Count -eq 0)
    $f = ('files {0}: {1}' -f $files.Count, ((@($files | ForEach-Object { Esc $_ })) -join ', '))
    if ($missing.Count) { $f += ('; missing: ' + ($missing -join ', ')) }
    if ($bad.Count) { $f += ('; wrong content: ' + ($bad -join ', ')) }
    return @($ok, $f)
}

# Unpack (Alt+F9) of the whole image into tgt with "Delete archive after unpacking". $Rx empty = a valid image:
# PASS needs the files of $Want, no window and the image deleted; else a crafted image: PASS needs a window
# matching $Rx, no memory box and the image kept (the files extracted are only reported).
function Unpack-Row([string]$Case, [string]$Img0, $Want, [string]$Rx) {
    if (-not (Want $Case)) { return }
    if (-not [IO.File]::Exists($Img0)) { Row $Case 'RUN' 'NOT DRIVEN' ('no image ' + $Img0); return }
    $d = $Root + '\' + $Case; $tgt = $d + '\tgt'; NewDir ($d + '\src'); NewDir $tgt
    $img = $d + '\src\' + [IO.Path]::GetFileName($Img0); [IO.File]::Copy($Img0, $LP + $img)
    $id = 0; $fatal = $null; $before = Reports
    try {
        if (-not $img.StartsWith($Root + '\') -or -not $tgt.StartsWith($Root + '\')) { throw ('path outside the fixture: ' + $tgt) }
        $id = Start-Tc ($d + '\src')
        Key $id 0x24; Key $id 0x23
        Start-Sleep -Milliseconds 500
        $dlg = Open-ByCmd $id 851 15
        if ($dlg -eq [IntPtr]::Zero) { throw 'Unpack (851) opened no window' }
        if ([Drv098f]::Txt($dlg) -ne 'Unpack') { throw ("851 opened '{0}', not the Unpack dialog" -f [Drv098f]::Txt($dlg)) }
        Start-Sleep -Milliseconds 400
        Set-Field $dlg 210 $tgt
        $btn = Find-Btn $dlg 6210
        if (-not $btn -or -not [Drv098f]::IsWindowEnabled($btn)) { throw 'the box "Delete archive after unpacking" (6210) is missing or disabled' }
        [void][Drv098f]::Send($btn, 0x00F1, 1, 0, 5000)   # BM_SETCHECK BST_CHECKED
        Click-Ok $dlg
        Start-Sleep -Milliseconds 800
        $r = Serve $id 90 @(1, 6, 5)   # 5 = Ignore of the memory box (never Abort)
        $msgs = Msgs $r
        $fatal = $r.Fatal
        if (-not $fatal) { $fatal = Fatal-Win $id }
        $died = $r.Died
        End-Row $Case $id $fatal $before; $id = 0
        $c = Check-Files $tgt $Want
        $kept = [IO.File]::Exists($LP + $img)
        $nWin = $r.Messages.Count
        $mem = ($msgs -match 'Insufficient memory')
        if ($Rx) {
            $nErr = @($r.Messages | Where-Object { "$_" -match $Rx }).Count
            $ok = (-not $fatal) -and (-not $died) -and (-not $r.TimedOut) -and $nErr -ge 1 -and (-not $mem) -and $kept
            Row $Case 'RUN' (V $ok) ('crafted: {0}; image kept: {1} (want True); windows {2} (expected box {3}, memory box {4}); died: {5}; timed out: {6}; fatal: {7}; windows: {8}' -f $c[1], $kept, $nWin, $nErr, $mem, $died, $r.TimedOut, (Tail ([string]$fatal) 300), (Tail $msgs 600))
        }
        else {
            $ok = $c[0] -and (-not $fatal) -and (-not $died) -and $nWin -eq 0 -and (-not $r.TimedOut) -and (-not $kept)
            Row $Case 'RUN' (V $ok) ('valid: {0}; files ok: {1}; image kept: {2} (want False); windows {3} (want 0); died: {4}; timed out: {5}; fatal: {6}; windows: {7}' -f $c[1], $c[0], $kept, $nWin, $died, $r.TimedOut, (Tail ([string]$fatal) 300), (Tail $msgs 600))
        }
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

$backup = Join-Path $env:TEMP 'tc475_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    Out ("dmg475_probe {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed)
    Out ''

    $s = $Root + '\seeds'; NewDir $s
    $py = Join-Path $Here 'img475.py'
    $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    $made = @()
    $cases = @('vadc', 'vzlib', 'vbzip2', 'vraw', 'vadcpad', 'aover', 'aref', 'aback', 'atrunc', 'ashort', 'atrunc3', 'afile', 'punder', 'ppast', 'pnodata', 'bhuge', 'binpast', 'bshortmish', 'bgap', 'bcopypast')
    foreach ($k in $cases) { $made += & python -I $py $k ("$s\" + $k + '.dmg') 2>&1 }
    $ErrorActionPreference = $old
    Out ("seeds: {0}" -f ((@([IO.Directory]::GetFiles($LP + $s, '*.*') | ForEach-Object { [IO.Path]::GetFileName($_) }) | Sort-Object) -join ','))
    foreach ($m in $made) { Out ('img475: ' + "$m") }
    Out ''

    $big = [IO.File]::ReadAllText((Join-Path $Here 'big475.txt'))
    $tb = [ordered]@{ 'top.txt' = 'TOP'; 'big.txt' = $big }
    $none = [ordered]@{}
    Unpack-Row 'V-ADC' "$s\vadc.dmg" $tb ''
    Unpack-Row 'V-ZLIB' "$s\vzlib.dmg" $tb ''
    Unpack-Row 'V-BZIP2' "$s\vbzip2.dmg" $tb ''
    Unpack-Row 'V-RAW' "$s\vraw.dmg" $tb ''
    Unpack-Row 'A-OVER' "$s\aover.dmg" $none $AdcErr
    Unpack-Row 'A-REF' "$s\aref.dmg" $none $AdcErr
    Unpack-Row 'A-BACK' "$s\aback.dmg" $none $AdcErr
    Unpack-Row 'A-TRUNC' "$s\atrunc.dmg" $none $AdcErr
    Unpack-Row 'A-SHORT' "$s\ashort.dmg" $none $AdcErr
    Unpack-Row 'A-TRUNC3' "$s\atrunc3.dmg" $none $AdcErr
    Unpack-Row 'A-PAD' "$s\vadcpad.dmg" $none $AdcErr
    Unpack-Row 'A-FILE' "$s\afile.dmg" $none $AdcErr
    Unpack-Row 'P-UNDER' "$s\punder.dmg" $none $PlistErr
    Unpack-Row 'P-PAST' "$s\ppast.dmg" $none $PlistErr
    Unpack-Row 'P-NODATA' "$s\pnodata.dmg" $none $PlistErr
    Unpack-Row 'B-HUGE' "$s\bhuge.dmg" $none $PlistErr
    Unpack-Row 'B-INPAST' "$s\binpast.dmg" $none $PlistErr
    Unpack-Row 'B-SHORTMISH' "$s\bshortmish.dmg" $none $PlistErr
    Unpack-Row 'B-GAP' "$s\bgap.dmg" $none 'does not contain a data block'
    Unpack-Row 'B-COPYPAST' "$s\bcopypast.dmg" $none $PlistErr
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
