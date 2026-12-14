<#
.SYNOPSIS
    Feature 488 probe: F3 on crafted RPM packages (the TAR plug-in's RPM viewer) and opening cpio
    archives whose member stores a name size of 0, next to well-formed controls.

.DESCRIPTION
    Fixtures from mkrpm488.py (beside this script), one folder per row under %TEMP%\tc488.

    View rows (VIEW-*): the left panel shows the row's folder, Home + End focus t.rpm, View (F3,
    command 742). Every new window is collected for 10 s (boxes answered OK); the dump the viewer
    shows is read from the disk cache (%TEMP%\SAL*.tmp\rpm_dump.txt, made during the row).
      VIEW-OK, VIEW-EDGE        well-formed (EDGE: a BIN entry and a STRING ending at the section's
                                last byte) -> the viewer, no box, every value printed
      VIEW-<entry row>          one index entry of the main header (SIG-: of the signature header)
                                points outside the data section (STR-FAR, I64-COUNT, I16-WRAP,
                                BIN-PAST, STR-NONUL, ARR-PAST) -> the viewer, that entry's Data line
                                says it is damaged, the good entries printed as for VIEW-OK
      VIEW-OVERLAP, VIEW-SIG-OVERLAP  4000 BIN entries each covering the whole section (review 1)
                                -> the last entry's Data says "not shown", the good entries printed
      VIEW-SCAN                 65,000 STRING entries over 4 MB without a NUL (review 2) -> within the
                                10 s, the last entry "not shown", the good entries printed
      VIEW-SIG-BIG              a signature ending exactly at the 32 KB read buffer's end (review 2 N4)
                                -> the viewer, every value
      VIEW-<size row>           the header declares more than the file holds (IDX-HUGE, SEC-HUGE,
                                SEC-PAST) -> a box "Corrupted file header record.", no viewer
    Panel rows (OPEN-*): the left panel is started on <row>\t.cpio (or t.rpm) - the archive is opened.
      OPEN-CPIO-<fmt>-OK, OPEN-RPMCPIO-NEWC-OK  -> the panel is inside the archive, no box
      OPEN-CPIO-<fmt>-NAME0, OPEN-RPMCPIO-NEWC-NAME0  (a member whose name size is 0)
                                -> a box "Corrupted file header record.", the program keeps running
      OPEN-RPMHDR-IDX-HUGE, OPEN-RPMHDR-SEC-PAST  (an rpm whose main header declares 0xFFFFFFFF entries
                                / a section larger than the file) -> a box "Corrupted file header record."
      OPEN-Z-OK                 a tar compressed to .Z (9-bit codes) -> the panel is inside t.tar.Z, no box
      OPEN-Z-BITS8              the same stream declaring 8 bits per code -> a box "Unknown flags ..."
    Every row: the program ends with exit code 0, no bug report, no fatal window.

    MUST run through tools\run_on_hidden_desktop.ps1; refuses while tandemcommander.exe runs; the
    product's registry key is exported, restored and SHA-256-verified; the fixture is deleted.
    Exit code = FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII. Style of specs\482-dbf-record-bounds\probe\dbv482_probe.ps1.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Lib,
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('NOT RUN: tandemcommander.exe already runs: ' + (($others | ForEach-Object { '' + $_.Id + ' ' + $_.Path }) -join '; ')); exit 3 }

$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $Lib) { $Lib = Join-Path $Here '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
. $Lib
$Root = $TempRoot + '\tc488'
$StartDir = $Root + '\start'
$MkRpm = Join-Path $Here 'mkrpm488.py'
$Damaged = 'Corrupted file header record'

function Make-Fixture([string]$Row, [string]$Out) {
    $o = & $Python -I $MkRpm $Row $Out 2>&1
    if ($LASTEXITCODE -ne 0 -or -not [IO.File]::Exists($Out)) { throw ('fixture not made, exit ' + $LASTEXITCODE + ': ' + (($o | ForEach-Object { "$_" }) -join ' ')) }
}
function Start-P([string]$Left) {
    $a = @('-t', 'T488', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $StartDir), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    if ((Get-Process -Id $p.Id).Path -ine $Exe) { throw "pid $($p.Id) is not $Exe" }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    return $p.Id
}
function Press([IntPtr]$Box, [int[]]$Ids) {
    foreach ($w in $Ids) { $b = Buttons $Box | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $w } | Select-Object -First 1; if ($b) { Click $b; Start-Sleep -Milliseconds 600; return } }
    Close-Win $Box; Start-Sleep -Milliseconds 600
}
# collects the new windows of $Id for $Seconds: boxes (#32770) are recorded and answered OK, the first
# other window is returned as the viewer; ends early 2 s after a viewer appeared or when the program ended
function Watch([int]$Id, $Known, [double]$Seconds) {
    $r = [pscustomobject]@{ Boxes = New-Object System.Collections.ArrayList; Viewer = [IntPtr]::Zero; Fatal = $null; Died = $false }
    $sw = [Diagnostics.Stopwatch]::StartNew(); $seenViewer = $null; $quiet = $null
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        if (-not (Test-Alive $Id)) { $r.Died = $true; break }
        $new = @(Get-Tops $Id | Where-Object { $Known -notcontains $_ -and [Drv098f]::Cls($_) -ne $MainClass -and [Drv098f]::IsWindowVisible($_) })
        foreach ($h in $new) {
            $d = WinDesc $h
            if ($d -match $FatalRx) { $r.Fatal = $d; return $r }
            if ([Drv098f]::Cls($h) -eq '#32770') {
                if (-not [Drv098f]::IsWindowEnabled($h)) { continue }
                Start-Sleep -Milliseconds 400
                [void]$r.Boxes.Add((WinDesc $h)); Press $h @(1, 2)
            }
            elseif ($r.Viewer -eq [IntPtr]::Zero) { $r.Viewer = $h; $seenViewer = $sw.Elapsed.TotalSeconds }
        }
        if ($null -ne $seenViewer -and $sw.Elapsed.TotalSeconds - $seenViewer -gt 2) { break }
        Start-Sleep -Milliseconds 200
    }
    return $r
}
function Boxes($r) { if ($r.Boxes.Count) { return (($r.Boxes | ForEach-Object { Tail $_ 160 }) -join ' || ') } else { return 'none' } }
# the text of the dump file(s) the disk cache got during the row
function Read-Dump($T0) {
    $files = @([IO.Directory]::GetDirectories($LP + $TempRoot, 'SAL*.tmp') | Where-Object { [IO.Directory]::GetCreationTime($_) -ge $T0 } |
        ForEach-Object { [IO.Directory]::GetFiles($_, 'rpm_dump.txt', [IO.SearchOption]::AllDirectories) } | Where-Object { $_ })
    if (-not $files.Count) { return $null }
    return [IO.File]::ReadAllText($files[0])
}
# the Data text (with its continuation lines) of the last entry of the signature (-Sig) or main header
function Last-Data([string]$Dump, [switch]$Sig) {
    $i = $Dump.IndexOf('Archive header:')
    if ($i -lt 0) { return $null }
    $part = $(if ($Sig) { $Dump.Substring(0, $i) } else { $Dump.Substring($i) })
    $j = $part.LastIndexOf('Data: ')
    if ($j -lt 0) { return $null }
    $rest = $part.Substring($j + 6)
    $k = $rest.IndexOf('Section: ')
    if ($k -ge 0) { $rest = $rest.Substring(0, $k) }
    return (($rest -replace '\s+', ' ').Trim())
}
# what every well-formed entry prints (the good part of each crafted file)
$GoodMain = @('tc488', '1.0', 'Probe package of feature 488', '3 4', '33188 33152', '1234567890123 7', 'a.txt', 'bb.txt', 'ccc', 'xyz', '01 02', 'AA BB CC DD')
$GoodSig = @('4242', '00 01 02 03 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F')
function Missing-Good([string]$Dump) {
    $flat = ($Dump -replace '\s+', ' ')
    return @(@($GoodMain + $GoodSig) | Where-Object { -not $flat.Contains($_) })
}

function Row-View([string]$Kind) {
    $case = 'VIEW-' + $Kind
    if (-not (Want $case)) { return }
    $d = $Root + '\' + $case
    try { NewDir $d; Make-Fixture $Kind ($d + '\t.rpm') }
    catch { Row $case 'RUN' 'NOT DRIVEN' ('fixture: ' + $_.Exception.Message); return }
    $before = Reports; $id = 0; $t0 = (Get-Date).AddSeconds(-2)
    try {
        $id = Start-P $d
        $w0 = Watch $id @() 4
        Key $id 0x24; Key $id 0x23; Start-Sleep -Milliseconds 400   # Home, End: t.rpm
        $known = Get-Tops $id
        Post-Cmd (Get-Main $id) 742                                   # CM_VIEW (F3)
        $w = Watch $id $known 10
        $dump = $null; if ($w.Viewer -ne [IntPtr]::Zero) { $dump = Read-Dump $t0 }
        $alive = Test-Alive $id
        $facts = 'boxes: {0}; viewer: {1}; dump: {2}' -f (Boxes $w), $(if ($w.Viewer -ne [IntPtr]::Zero) { "'" + (Tail ([Drv098f]::Txt($w.Viewer)) 60) + "'" } else { 'none' }),
            $(if ($null -eq $dump) { 'none' } else { '' + $dump.Length + ' chars' })
        if (-not $alive) { Row $case 'VIEW' 'FAIL' ('the program ended after F3; ' + $facts); return }
        if ($w.Fatal) { Row $case 'VIEW' 'FAIL' ('fatal window: ' + (Tail $w.Fatal 200)); return }
        $sizeRow = @('IDX-HUGE', 'SEC-HUGE', 'SEC-PAST') -contains ($Kind -replace '^SIG-', '')
        if (@('OK', 'EDGE', 'SIG-EDGE', 'SIG-BIG') -contains $Kind) {
            $miss = @(); $ok = ($null -ne $dump) -and ($w.Boxes.Count -eq 0)
            if ($null -ne $dump) {
                $miss = @(Missing-Good $dump)
                if ($Kind -like '*EDGE') {
                    $flat = ($dump -replace '\s+', ' ')
                    foreach ($t in @('45 4E 44', 'Data: END')) { if (-not $flat.Contains($t)) { $miss += $t } }
                }
                if ($dump.Contains('damaged')) { $miss += '(a damaged mark)' }
            }
            $ok = $ok -and ($miss.Count -eq 0)
            Row $case 'VIEW' (V $ok) ('expected: the viewer, no box, every value; missing: ' + $(if ($miss.Count) { ($miss | ForEach-Object { Esc $_ }) -join ', ' } else { 'none' }) + '; ' + $facts)
        }
        elseif ($sizeRow) {
            $ok = ($w.Viewer -eq [IntPtr]::Zero) -and ((Boxes $w) -match $Damaged)
            Row $case 'VIEW' (V $ok) ('expected: a box "' + $Damaged + '.", no viewer; ' + $facts)
        }
        else {
            $data = $null; $miss = @()
            if ($null -ne $dump) { $data = Last-Data $dump -Sig:($Kind -like 'SIG-*'); $miss = @(Missing-Good $dump) }
            $mark = $(if ($Kind -like '*OVERLAP' -or $Kind -eq 'SCAN') { 'not shown' } else { 'damaged' })
            $ok = ($null -ne $data) -and $data.StartsWith($mark) -and ($miss.Count -eq 0)
            Row $case 'VIEW' (V $ok) ('expected: the crafted entry marked damaged, the good ones printed; crafted Data: {0}; good missing: {1}; {2}' -f $(if ($null -eq $data) { '<none>' } else { "'" + (Tail $data 160) + "'" }), $(if ($miss.Count) { ($miss | ForEach-Object { Esc $_ }) -join ', ' } else { 'none' }), $facts)
        }
        if ($w.Viewer -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($w.Viewer)) { [void][Drv098f]::PostMessageW($w.Viewer, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 800 }
    }
    catch { Row $case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $case $id (Fatal-Win $id) $before } }
}

function Row-Open([string]$Kind) {
    $case = 'OPEN-' + $Kind
    if (-not (Want $case)) { return }
    $d = $Root + '\' + $case
    $arc = $d + '\t.' + $(if ($Kind -like 'RPM*') { 'rpm' } elseif ($Kind -like 'Z-*') { 'tar.Z' } else { 'cpio' })
    try { NewDir $d; Make-Fixture $Kind $arc }
    catch { Row $case 'RUN' 'NOT DRIVEN' ('fixture: ' + $_.Exception.Message); return }
    $before = Reports; $id = 0
    try {
        if (-not $arc.StartsWith($Root + '\')) { throw ('path outside the fixture: ' + $arc) }
        $id = Start-P $arc
        $w = Watch $id @() 8
        $alive = Test-Alive $id
        if (-not $alive) { Row $case 'OPEN' 'FAIL' ('the program ended while opening the archive; boxes: ' + (Boxes $w)); return }
        if ($w.Fatal) { Row $case 'OPEN' 'FAIL' ('fatal window: ' + (Tail $w.Fatal 200)); return }
        [void][Drv098f]::Send((Get-Main $id), 0, 0, 0, 20000)
        $loc = Get-Loc $id
        $inside = $loc.StartsWith($arc, [StringComparison]::OrdinalIgnoreCase)
        if ($Kind -like '*-NAME0' -or $Kind -like 'RPMHDR-*') {
            $ok = ((Boxes $w) -match $Damaged)
            Row $case 'OPEN' (V $ok) ('expected: a box "' + $Damaged + '."; boxes: ' + (Boxes $w) + '; panel: ' + (Esc $loc))
        }
        elseif ($Kind -eq 'Z-BITS8') {
            $ok = ((Boxes $w) -match 'Unknown flags') -and -not $inside
            Row $case 'OPEN' (V $ok) ('expected: a box "Unknown flags ...", not inside; boxes: ' + (Boxes $w) + '; panel: ' + (Esc $loc))
        }
        else {
            $ok = $inside -and ($w.Boxes.Count -eq 0)
            Row $case 'OPEN' (V $ok) ('expected: inside the archive, no box; boxes: ' + (Boxes $w) + '; panel: ' + (Esc $loc))
        }
    }
    catch { Row $case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $case $id (Fatal-Win $id) $before } }
}

# ---- main ---------------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc488_backup.reg'
$existed = Backup-Reg $backup
$regHash = $(if ($existed) { (Get-FileHash -LiteralPath $backup).Hash } else { '(no key)' })
$restored = $false; $nf = 0
try {
    NewDir $StartDir
    Set-Config
    Out 'rpm488_probe (feature 488)'
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; desktop '{1}'; registry key existed {2}; export SHA-256 {3}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), [DeskLib098]::Name(), $existed, $regHash)
    Out ("Fixture : {0}" -f $Root)
    Out ''
    foreach ($k in @('OK', 'EDGE', 'STR-FAR', 'I64-COUNT', 'I16-WRAP', 'BIN-PAST', 'STR-NONUL', 'ARR-PAST', 'IDX-HUGE', 'SEC-HUGE', 'SEC-PAST', 'OVERLAP', 'SCAN',
                     'SIG-EDGE', 'SIG-BIG', 'SIG-OVERLAP', 'SIG-STR-FAR', 'SIG-BIN-PAST', 'SIG-STR-NONUL', 'SIG-IDX-HUGE', 'SIG-SEC-PAST')) { Row-View $k }
    foreach ($k in @('CPIO-NEWC-OK', 'CPIO-NEWC-NAME0', 'CPIO-ODC-OK', 'CPIO-ODC-NAME0', 'CPIO-BIN-OK', 'CPIO-BIN-NAME0', 'RPMCPIO-NEWC-OK', 'RPMCPIO-NEWC-NAME0',
                     'RPMHDR-IDX-HUGE', 'RPMHDR-SEC-PAST', 'Z-OK', 'Z-BITS8')) { Row-Open $k }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } }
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
