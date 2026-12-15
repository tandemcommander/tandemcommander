<#
.SYNOPSIS
    Feature 490 probe: the ZIP plug-in's Implode (method 6) decoder stops at the end of a member's
    compressed data with its data-error message instead of reading the program's memory behind its input
    buffer (crash, or memory written into the file), and valid imploded members still extract byte for byte.

.DESCRIPTION
    Fixtures (under %TEMP%\tc490p): mkimplode490.py (next to this script; the valid members are confirmed
    by 7-Zip, fix-log.md) writes the archives into <row>\a\b\src and the originals into <row>\a\b\src\orig;
    the target <row>\a\b\tgt starts empty.
    Unpack rows: the left panel shows src, Home, End focuses the archive, Alt+F9 (851), the path field
    (210) set to tgt, OK; every box answered Skip (173) when offered, else OK / Yes.
    Copy rows: the left panel opens the archive, the right shows tgt; Select All (842), Copy (727).
      VALID-UNP / VALID-COPY   valid490.zip (7 members: 4 KiB / 8 KiB window, with / without literal tree,
                               text, random, zeros, 1 byte, a stream of exactly 16,384 bytes whose last
                               code needs look-ahead past its last byte)
                               -> all seven byte-identical to the originals, no box
      SHORT-UNP / SHORT-COPY   short490.zip: trees and a few codes, then the data ends; the header claims
                               200 MB (the old decoder read the heap behind its buffer until it crashed)
                               -> one "Error in compressed data." box offering Skip, Skip, nothing in tgt
      MIXED-UNP                the short member, then a stored ok.txt  -> the box, Skip, ok.txt extracted
      BADTREE-UNP              a literal tree description of 255 codes, then a stored ok.txt (review
                               finding: the member was dropped without a message)
                               -> the box, Skip, ok.txt extracted
    END rows: the instance answers, closes with exit code 0, no crash report, no stray window.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII. Built on specs\480-zip-unshrink-bounds\probe\zip480_probe.ps1.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$MkImplode,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Lib
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (-not $MkImplode) { $MkImplode = Join-Path (Split-Path -Parent $MyInvocation.MyCommand.Path) 'mkimplode490.py' }
$MkImplode = (Resolve-Path -LiteralPath $MkImplode).Path
$RepoRoot = (Resolve-Path -LiteralPath (Join-Path (Split-Path -Parent $MyInvocation.MyCommand.Path) '..\..\..')).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -eq $_ }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $Lib) { $Lib = Join-Path $Here '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
. $Lib
$Root = $TempRoot + '\tc490p'
$StartDir = $Root + '\start'
$DataErr = 'Error in compressed data.'

function Files-Under([string]$Dir) {
    if (-not [IO.Directory]::Exists($LP + $Dir)) { return @() }
    $base = ($LP + $Dir + '\')
    return @([IO.Directory]::GetFiles($LP + $Dir, '*', [IO.SearchOption]::AllDirectories) | ForEach-Object { $_.Substring($base.Length).Replace('\', '/') } | Sort-Object)
}
function Outside([string]$RowDir) {
    return @(Files-Under $RowDir | Where-Object { -not $_.StartsWith('a/b/src/') -and -not $_.StartsWith('a/b/tgt/') })
}
# tgt against the wanted names; each wanted file compared byte for byte with src\orig\<name>
function Check-Tgt([string]$Tgt, [string]$SrcDir, [string[]]$Want) {
    $files = @(Files-Under $Tgt)
    $missing = @($Want | Where-Object { $files -notcontains $_ })
    $extra = @($files | Where-Object { $Want -notcontains $_ })
    $bad = @()
    foreach ($w in $Want) {
        if ($files -notcontains $w) { continue }
        $a = (Get-FileHash -LiteralPath ($Tgt + '\' + $w)).Hash
        $b = (Get-FileHash -LiteralPath ($SrcDir + '\orig\' + $w)).Hash
        if ($a -ne $b) { $bad += $w }
    }
    $ok = -not ($missing.Count -or $extra.Count -or $bad.Count)
    $f = ('tgt: {0} file(s) of {1}' -f $files.Count, $Want.Count)
    if ($missing.Count) { $f += ('; missing: ' + ($missing -join ', ')) }
    if ($extra.Count) { $f += ('; extra: ' + ($extra -join ', ')) }
    if ($bad.Count) { $f += ('; NOT IDENTICAL: ' + ($bad -join ', ')) }
    if ($ok -and $Want.Count) { $f += '; identical' }
    return @($ok, $f)
}
function Set-Field([IntPtr]$Dlg, [int]$CtlId, [string]$Text) {
    $f = Find-Ctl $Dlg $CtlId
    if ($f -eq [IntPtr]::Zero) { throw "field $CtlId not found" }
    [void][Drv098f]::SetText($f, $Text, 5000)
    if ([Drv098f]::GetText($f, 5000) -cne $Text) { throw "field $CtlId did not take the text" }
}
function Make-Fixture([string]$SrcDir) {
    $o = & python $MkImplode $SrcDir $RepoRoot 2>&1
    if ($LASTEXITCODE -ne 0) { throw ('mkimplode490 failed, exit ' + $LASTEXITCODE + ': ' + (($o | ForEach-Object { "$_" }) -join ' ')) }
}
# $Box: $null = no window expected; otherwise the crafted member's name (for the record): exactly one
# data-error box with Skip must appear (the box shows the name in a control the window description does not list)
function Verdict([string]$Case, [string]$RowDir, [string]$Tgt, [string]$SrcDir, [string[]]$Want, $Msgs, [string]$Box, [bool]$TimedOut) {
    $c = Check-Tgt $Tgt $SrcDir $Want
    $out = @(Outside $RowDir)
    $boxes = @($Msgs | Where-Object { $_ -notmatch "^\[#32770 '(Copy|Unpack)'\]" })
    $ok = $c[0] -and (-not $out.Count) -and (-not $TimedOut)
    if ($Box) { $ok = $ok -and ($boxes.Count -eq 1) -and $boxes[0].Contains($DataErr) -and $boxes[0].Contains('[Button id=173] &Skip') }
    else { $ok = $ok -and ($boxes.Count -eq 0) }
    $o = if ($out.Count) { 'WRITTEN OUTSIDE ' + ($out -join ', ') } else { 'none' }
    $w = if ($boxes.Count) { $boxes -join ' || ' } else { 'no window' }
    Row $Case 'RUN' (V $ok) ('{0}; outside tgt: {1}; {2}windows: {3}' -f $c[1], $o, $(if ($TimedOut) { 'TIMED OUT; ' } else { '' }), (Tail $w 300))
}

function Unpack-Row([string]$Case, [string]$ArcName, [string[]]$Want, [string]$Box) {
    if (-not (Want $Case)) { return }
    $d = $Root + '\' + $Case
    $src = $d + '\a\b\src'; $arc = $src + '\' + $ArcName; $tgt = $d + '\a\b\tgt'
    try { NewDir $src; NewDir $tgt; Make-Fixture $src }
    catch { Row $Case 'RUN' 'NOT DRIVEN' ('fixture: ' + $_.Exception.Message); return }
    # only the archive of the row stays in src (Home, End must focus it); the originals move aside
    Get-ChildItem -LiteralPath $src -Filter '*.zip' | Where-Object { $_.Name -ne $ArcName } | Remove-Item -Force
    $id = 0; $fatal = $null; $before = Reports
    try {
        if (-not $arc.StartsWith($Root + '\') -or -not $tgt.StartsWith($Root + '\')) { throw ('path outside the fixture: ' + $tgt) }
        $id = Start-Tc $src
        Key $id 0x24; Key $id 0x23
        Start-Sleep -Milliseconds 500
        $dlg = Open-ByCmd $id 851 15
        if ($dlg -eq [IntPtr]::Zero) { throw 'Unpack (851) opened no window' }
        if ([Drv098f]::Txt($dlg) -ne 'Unpack') { throw ("851 opened '{0}', not the Unpack dialog" -f [Drv098f]::Txt($dlg)) }
        Start-Sleep -Milliseconds 400
        Set-Field $dlg 210 $tgt
        Click-Ok $dlg
        Start-Sleep -Milliseconds 800
        $r = Serve $id 120 @(173, 1, 6)
        $fatal = $r.Fatal; if (-not $fatal) { $fatal = Fatal-Win $id }
        $timedOut = $r.TimedOut
        End-Row $Case $id $fatal $before; $id = 0
        $msgs = @($r.Messages)
        if ($fatal) { $msgs += ('FATAL ' + $fatal) }
        Verdict $Case $d $tgt $src $Want $msgs $Box $timedOut
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

function Copy-Row([string]$Case, [string]$ArcName, [string[]]$Want, [string]$Box) {
    if (-not (Want $Case)) { return }
    $d = $Root + '\' + $Case
    $src = $d + '\a\b\src'; $arc = $src + '\' + $ArcName; $tgt = $d + '\a\b\tgt'
    try { NewDir $src; NewDir $tgt; Make-Fixture $src }
    catch { Row $Case 'RUN' 'NOT DRIVEN' ('fixture: ' + $_.Exception.Message); return }
    $id = 0; $fatal = $null; $before = Reports
    try {
        if (-not $arc.StartsWith($Root + '\') -or -not $tgt.StartsWith($Root + '\')) { throw ('path outside the fixture: ' + $tgt) }
        $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'T490', '-l', ('"{0}"' -f $arc), '-r', ('"{0}"' -f $tgt), '-p', '1') -PassThru
        [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p; $id = $p.Id
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $id) -and (Get-Main $id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
        if ((Get-Main $id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
        try { [void]$p.WaitForInputIdle(30000) } catch { }
        Start-Sleep -Milliseconds 2000
        $openMsgs = Msgs (Serve $id 10)
        $loc = Get-Loc $id
        if (-not $loc.StartsWith($arc, [StringComparison]::OrdinalIgnoreCase)) { throw ('the archive did not open; panel at: ' + (Tail $loc 80) + '; at open: ' + (Tail $openMsgs 200)) }
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 800
        Post-Cmd (Get-Main $id) 727
        $r = Serve $id 120 @(173, 1, 6)
        $fatal = $r.Fatal; if (-not $fatal) { $fatal = Fatal-Win $id }
        $timedOut = $r.TimedOut
        End-Row $Case $id $fatal $before; $id = 0
        $msgs = @($r.Messages)
        if ($openMsgs -ne 'no window') { $msgs += ('AT OPEN ' + $openMsgs) }
        if ($fatal) { $msgs += ('FATAL ' + $fatal) }
        Verdict $Case $d $tgt $src $Want $msgs $Box $timedOut
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

$backup = Join-Path $env:TEMP 'tc490_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    Out ("zip490_probe (ZIP Implode members, short and valid) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; ACP {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, [Drv098f]::GetACP())
    Out ''
    $valid = @('lit4k_code.txt', 'lit8k_boundary16k.bin', 'lit8k_one.bin', 'lit8k_text.txt', 'nolit4k_random.bin', 'nolit4k_zeros.bin', 'nolit8k_mixed.bin')
    Unpack-Row 'VALID-UNP' 'valid490.zip' $valid $null
    Copy-Row 'VALID-COPY' 'valid490.zip' $valid $null
    Unpack-Row 'SHORT-UNP' 'short490.zip' @() 'short.bin'
    Copy-Row 'SHORT-COPY' 'short490.zip' @() 'short.bin'
    Unpack-Row 'MIXED-UNP' 'mixed490.zip' @('ok.txt') 'short.bin'
    Unpack-Row 'BADTREE-UNP' 'badtree490.zip' @('ok.txt') 'badtree.bin'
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
