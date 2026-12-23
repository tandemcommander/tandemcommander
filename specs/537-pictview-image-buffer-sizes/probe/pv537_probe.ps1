<#
.SYNOPSIS
    Feature 537 probe: PictView's viewer on small files whose headers claim huge pictures.

.DESCRIPTION
    Fixtures under %TEMP%\tc537p (removed at the end, explicit root only), made by fixtures.py. Each
    row opens one file in PictView (F3 from the panel):
      OPEN  a huge one gives "Not enough memory to process the image."; the small control no box
      TURN  the flat picture (1000 x 1, 72 x 300 dpi) is turned right and must still be shown
      INFO  CMD_IMG_PROP (114) then opens Image Information; its size (control 2107) must be exact

    The registry key is exported before, restored and verified after. MUST run through
    tools\run_on_hidden_desktop.ps1. Refuses while another tandemcommander.exe runs. Exit code =
    number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$OutFile,
    [string]$Only,   # rows to run, separated by commas
    [string]$RepoRoot
)
$ErrorActionPreference = 'Stop'
if (-not $RepoRoot) { $RepoRoot = Join-Path $PSScriptRoot '..\..\..' }
$Exe = (Resolve-Path -LiteralPath $Exe).Path
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('REFUSED: tandemcommander.exe already runs: ' + (($others | ForEach-Object { '' + $_.Id + ' ' + $_.Path }) -join '; ')); exit 99 }

. (Join-Path $RepoRoot 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
$Root = $TempRoot + '\tc537p'
$StartDir = $Root + '\start'
$Fix = $Root + '\fix'

function Exists([string]$p) { return [IO.File]::Exists($LP + $p) }
function Sync([int]$Id) { [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000) }
function Start-P([string]$Left) {
    $a = @('-t', 'T537', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $StartDir), '-p', '1')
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
        if ($w) { Start-Sleep -Milliseconds 1500; return $w }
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
function Row([string]$Case, [string]$Step, [string]$Verdict, [string]$Facts) {   # the library's, the facts cut (a killed program lists hundreds of boxes)
    if ($Facts.Length -gt 400) { $Facts = $Facts.Substring(0, 400) + '...' }
    [void]$script:Rows.Add([pscustomobject]@{ Case = $Case; Step = $Step; Verdict = $Verdict; Facts = $Facts })
    Out ('{0,-10} {1,-6} {2,-11} {3}' -f $Case, $Step, $Verdict, $Facts)
}
function Make-Fixtures {
    NewDir $Fix
    & python (Join-Path $PSScriptRoot 'fixtures.py') $Fix
    if ($LASTEXITCODE) { throw 'fixtures.py failed' }
    if (-not (Exists ($Fix + '\tif_40000x30000.tif'))) { throw 'fixtures were not made' }
}
function Run-Row([string]$Case, [string]$File, [bool]$Huge, [string]$WantSize, [int]$ThenCmd = 0) {
    if ($Only -and ($Only -split ',') -notcontains $Case) { return }
    $src = $Fix + '\' + $File
    $id = 0; $before = Reports
    try {
        $id = Start-P $Fix
        Focus-File $id $src
        $w = Open-Viewer $id
        if ($w -eq [IntPtr]::Zero) { Row $Case 'OPEN' 'FAIL' 'no viewer'; return }
        $msgs = Msgs2 (Answer $id 10 @(1, 2) @($w))
        if (-not $WantSize) {   # refused by the decoder when it is opened: nothing is known of the picture
            Row $Case 'OPEN' (V ($msgs -match 'damaged or has an unknown structure')) ("{0}: {1}" -f $File, $msgs)
            Close-Viewer $id $w; return
        }
        $ok = if ($Huge) { $msgs -match 'Not enough memory to process the image' } else { $msgs -eq 'no box' }
        Row $Case 'OPEN' (V $ok) ("{0}: {1}" -f $File, $msgs)
        $known = Get-Tops $id
        Post-Cmd $w 114
        $dlg = [IntPtr]::Zero; $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 6 -and $dlg -eq [IntPtr]::Zero) {
            $c = @(Get-Tops $id | Where-Object { $known -notcontains $_ -and [Drv098f]::Cls($_) -eq '#32770' }) | Select-Object -First 1
            if ($c) { $dlg = $c } else { Start-Sleep -Milliseconds 200 }
        }
        if ($dlg -eq [IntPtr]::Zero) { Row $Case 'INFO' 'FAIL' 'Image Information did not open'; return }
        Start-Sleep -Milliseconds 500
        $size = [Drv098f]::GetText((Kid $dlg 2107 ''), 5000); $fsize = [Drv098f]::GetText((Kid $dlg 2108 ''), 5000)
        $wantF = '{0} bytes' -f ([IO.FileInfo]$src).Length
        Row $Case 'INFO' (V ($size -eq $WantSize -and $fsize -eq $wantF)) ("size '{0}' (want '{1}'), file size '{2}' (want '{3}')" -f $size, $WantSize, $fsize, $wantF)
        Post-Cmd $dlg 2; Start-Sleep -Milliseconds 500
        if ($ThenCmd) {
            Post-Cmd $w $ThenCmd; Start-Sleep -Milliseconds 2500
            $t = Title $w
            Row $Case 'TURN' (V ((Test-Alive $id) -and $t -match '\(1 x 1000 x ')) ("turned right: alive {0}, title '{1}', boxes: {2}" -f (Test-Alive $id), (Esc $t), (Msgs2 (Answer $id 4 @(1, 2) @($w))))
        }
        Close-Viewer $id $w
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-P $Case $id $before } }
}

# ---- main ------------------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc537_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Make-Fixtures
    Set-Config
    Out ("pv537_probe (feature 537)")
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; ACP {1}; desktop '{2}'; registry key existed {3}; backup SHA-256 {4}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), [Drv098f]::GetACP(), [DeskLib098]::Name(), $existed, $(if ($existed) { (Get-FileHash -LiteralPath $backup).Hash } else { '-' }))
    Out ''
    Run-Row 'small' 'bmp_10x10.bmp' $false '400 bytes'
    Run-Row 'huge-4800M' 'tif_40000x30000.tif' $true '4800000000 bytes'
    Run-Row 'huge-3600M' 'png_30000x30000.png' $true '3600000000 bytes'
    Run-Row 'huge-row' 'tif_1073741840x1.tif' $true '4294967360 bytes'
    Run-Row 'huge-col' 'tif_1x1073741840.tif' $true '4294967360 bytes'
    Run-Row 'over-int' 'tif_2415919104x1.tif' $true ''
    Run-Row 'flat-turn' 'bmp_flat_1000x1.bmp' $false '4000 bytes' 127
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
