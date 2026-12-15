<#
.SYNOPSIS
    Feature 491 probe: Undelete never writes a deleted file's NTFS stream outside the disk cache (F3)
    or outside the restore target (Copy) when the stream's name, read from the volume, holds '\',
    '/' or ':'; such a stream is skipped with a Skip / Skip all / Cancel box, the file's own data and
    its well-named streams are still copied. A name only of dots and spaces is a real stream name
    (review 1 of 491): restored without a box.

.DESCRIPTION
    Fixtures under %TEMP%\tc491_un (removed at the end): make_images491.py writes small NTFS images,
    each with one deleted file "ntthird.txt" (its data, maybe a crafted stream, then a stream
    "Zone.Identifier"). Per image, one program instance (left panel: an empty folder, right panel:
    the case's output folder <case root>\x\out):
      OPEN     Change Directory "del:<image>\{All Deleted Files}": the listing opens.
      VIEW     End (focus the file), F3: the box of a stream with an unusable name answered with the case's
               button (Skip / Skip all / Cancel), other boxes Skip / Yes / OK. PASS when the program
               lived, the case's number of boxes appeared (each naming the stream) and the viewer opened
               or not as the case expects (Cancel and a record of only a crafted stream: no viewer).
      VESCAPE  no file of an escape name in %TEMP% or its parent (where a stream "\..\..\x" of the
               cache copy %TEMP%\SALnnnn.tmp\ntthird.txt lands); a file found is removed.
      RESTORE  Select All, Copy (F5) into the output folder, boxes answered as on F3: the case's number
               of boxes, each naming the stream (Skip all: one box for two crafted streams).
      ESCAPE   no file under the case root outside the output folder.
      KEPT     dots: the stream ".. " (a usable name) is among the restored file's streams.
      CONTENT  restored cases: out\ntthird.txt holds the file's own data (the colon case replaced it
               before) and its stream Zone.Identifier the well-named stream's data; Cancel and a record
               of only a crafted stream: nothing written in the target.
      END      the instance closes normally: exit 0, no stray window, no new crash report.
    Run with -Expect before on the build before the fix: the same rows (FAIL = the defect).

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

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')

$Root = $TempRoot + '\tc491_un'
$StartDir = $Root + '\start'
$ImgDir = $Root + '\img'
$AllDeleted = '{All Deleted Files}'
$TempParent = Split-Path -Parent $TempRoot

function Sync([int]$Id) { [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000) }
function Start-P([string]$Left, [string]$Right) {
    $a = @('-t', 'T491', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $Right), '-p', '1')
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
function Outcome($Id, $r) {
    if ($r.Fatal) { return 'FATAL' }
    if ($r.Died -or -not (Test-Alive $Id)) { return 'CRASH' }
    if ($r.TimedOut) { return 'HANG' }
    $m = Get-Main $Id
    if ($m -eq [IntPtr]::Zero -or -not [Drv098f]::Send($m, 0, 0, 0, 10000)) { return 'HANG' }
    return 'ok'
}
# answers the box of a stream with an unusable name with $StreamPick (Skip 173 / Skip all 174 / Cancel 2),
# every other box with Skip (173) / Yes (6) / OK (1) until the program is idle; records the boxes;
# a window that is not a dialog (the viewer) is recorded by its title and closed
function Drive([int]$Id, [double]$Seconds, [int]$StreamPick = 173) {
    $res = [pscustomobject]@{ Boxes = New-Object System.Collections.ArrayList; Viewer = ''; Fatal = $null; Died = $false; TimedOut = $false }
    $seen = @{}; $idleSince = $null
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        if ($sw.Elapsed.TotalSeconds -gt $Seconds) { $res.TimedOut = $true; break }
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
            if ($sw.Elapsed.TotalSeconds - [double]$seen[$key] -lt 0.8) { continue }
            if ([Drv098f]::Cls($h) -ne '#32770') {
                $res.Viewer = [Drv098f]::Txt($h)
                [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
                $seen.Remove($key); Start-Sleep -Milliseconds 900; continue
            }
            $btn = Buttons $h
            $ids = @($btn | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) })
            if (($ids.Count -eq 1 -and $ids[0] -eq 2) -or ($ids.Count -eq 0)) { continue }   # progress
            [void]$res.Boxes.Add((Tail $d 220))
            $pick = $null
            $order = @(173, 6, 1); if ($d -match 'stream') { $order = @($StreamPick) }
            foreach ($w in $order) { $pick = $btn | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $w } | Select-Object -First 1; if ($pick) { break } }
            if ($pick) { Click $pick } else { Close-Win $h }
            $seen.Remove($key); Start-Sleep -Milliseconds 600
        }
        Start-Sleep -Milliseconds 150
    }
    return $res
}
function Facts($r) {
    $o = 'ok'
    if ($r.Fatal) { $o = 'FATAL' } elseif ($r.Died) { $o = 'CRASH' } elseif ($r.TimedOut) { $o = 'HANG' }
    return $o
}
function BoxText($r) { if ($r.Boxes.Count) { return ' [' + (($r.Boxes | Select-Object -First 3) -join ' || ') + ']' } else { return '' } }
# files under $dir (recursive), full paths
function FilesUnder([string]$dir) {
    if (-not [IO.Directory]::Exists($LP + $dir)) { return @() }
    return @([IO.Directory]::GetFiles($LP + $dir, '*', [IO.SearchOption]::AllDirectories) | ForEach-Object { $_.Substring($LP.Length) })
}
function Read-Stream([string]$file, [string]$stream) {
    try { return ((Get-Content -LiteralPath $file -Stream $stream -Raw -Encoding Ascii -ErrorAction Stop) -as [string]) } catch { return $null }
}
function Read-Main([string]$file) {
    try { return [IO.File]::ReadAllText($file, (New-Object Text.ASCIIEncoding)) } catch { return $null }
}
# the escape targets of F3: two folders up from %TEMP%\SALnnnn.tmp\ntthird.txt (= %TEMP%), and one more
function View-Escapes([string]$name) {
    $hits = @()
    if (-not $name) { return $hits }
    foreach ($d in @($TempRoot, $TempParent)) {
        $p = Join-Path $d $name
        if ([IO.File]::Exists($p)) { $hits += $p; Remove-Item -LiteralPath $p -Force -ErrorAction SilentlyContinue }
    }
    return $hits
}

function Run-Case($c) {
    $Case = $c.case
    $caseRoot = $Root + '\c_' + $Case
    $out = $caseRoot + '\x\out'; NewDir $out
    $escapes = @($c.escapes)
    $id = 0; $before = Reports; $fatal = $null
    foreach ($e in $escapes) { [void](View-Escapes $e) }   # a leftover of an earlier run
    try {
        $id = Start-P $StartDir $out
        [void](Do-ChangeDir $id ('del:' + $ImgDir + '\' + $c.image + '\' + $AllDeleted))
        $r = Serve $id $OpenSeconds @(1, 6)
        $o = Outcome $id $r
        $loc = ''
        if ($o -eq 'ok') { Sync $id; $loc = Get-Loc $id }
        $listed = ($loc -like ('*' + $AllDeleted))
        if ($r.Fatal) { $fatal = $r.Fatal }
        Row $Case 'OPEN' (V ($o -eq 'ok' -and $listed)) ("{0}; listed {1}; windows: {2}" -f $o, $listed, (Tail (Msgs $r) 200))
        if (-not $listed) { return }

        # F3 on the deleted file (the last item of the listing); the stream box answered with the case's button
        Key $id 0x23
        Post-Cmd (Get-Main $id) 742
        $v = Drive $id 40 ([int]$c.pick)
        $vo = Facts $v
        if ($v.Fatal) { $fatal = $v.Fatal }
        $vbox = @($v.Boxes | Where-Object { $_ -match 'stream' }).Count
        $viewerOk = ([bool]$v.Viewer -eq [bool]$c.viewer)
        Row $Case 'VIEW' (V ($vo -eq 'ok' -and $vbox -eq [int]$c.boxes -and $v.Boxes.Count -eq [int]$c.boxes -and $viewerOk)) ("{0}; answer {1}; viewer '{2}' (expected {3}); boxes {4} (naming the stream {5}, expected {6}){7}" -f $vo, $c.pick, (Tail $v.Viewer 80), $c.viewer, $v.Boxes.Count, $vbox, $c.boxes, (BoxText $v))
        if ($vo -ne 'ok') { return }
        if ($escapes.Count) {
            $esc = @(); foreach ($e in $escapes) { $esc += @(View-Escapes $e) }
            Row $Case 'VESCAPE' (V ($esc.Count -eq 0)) ("escape files outside the cache: {0}" -f $(if ($esc.Count) { ($esc -join ', ') + ' (removed)' } else { 'none' }))
        }

        # Copy (F5) everything into the output folder
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 1500; Sync $id
        $dlg = Open-ByCmd $id 727 15
        if ($dlg -eq [IntPtr]::Zero) { Row $Case 'RESTORE' 'FAIL' 'Copy (727) opened no window'; return }
        Click-Ok $dlg
        $rr = Drive $id 90 ([int]$c.pick)
        $ro = Facts $rr
        if ($rr.Fatal) { $fatal = $rr.Fatal }
        $rbox = @($rr.Boxes | Where-Object { $_ -match 'stream' }).Count
        Row $Case 'RESTORE' (V ($ro -eq 'ok' -and $rbox -eq [int]$c.boxes -and $rr.Boxes.Count -eq [int]$c.boxes)) ("{0}; answer {1}; boxes {2} (naming the stream {3}, expected {4}){5}" -f $ro, $c.pick, $rr.Boxes.Count, $rbox, $c.boxes, (BoxText $rr))
        if ($ro -ne 'ok') { return }

        $all = @(FilesUnder $caseRoot)
        $outside = @($all | Where-Object { -not $_.StartsWith($out + '\', [StringComparison]::OrdinalIgnoreCase) })
        Row $Case 'ESCAPE' (V ($outside.Count -eq 0)) ("files outside the target folder: {0}" -f $(if ($outside.Count) { $outside -join ', ' } else { 'none' }))
        $inside = @($all | Where-Object { $_.StartsWith($out + '\', [StringComparison]::OrdinalIgnoreCase) } | ForEach-Object { Split-Path -Leaf $_ })
        $f = $out + '\ntthird.txt'
        if ($c.restored) {
            $mainNow = Read-Main $f
            $goodNow = Read-Stream $f 'Zone.Identifier'
            $mainOk = ($mainNow -ceq $c.main); $goodOk = ($goodNow -ceq $c.good)
            # a usable name of dots and spaces (review 1 of 491) is restored as a stream of the file
            $streams = @(); try { $streams = @(Get-Item -LiteralPath $f -Stream * -ErrorAction Stop | ForEach-Object { $_.Stream }) } catch { }
            $keptMissing = @(@($c.kept) | Where-Object { $_ -and ($streams -notcontains $_) })
            if (@($c.kept).Count) { Row $Case 'KEPT' (V ($keptMissing.Count -eq 0)) ("streams of the restored file: {0}; expected kept: {1}" -f (($streams | ForEach-Object { "'" + $_ + "'" }) -join ', '), ((@($c.kept) | ForEach-Object { "'" + $_ + "'" }) -join ', ')) }
            Row $Case 'CONTENT' (V ($mainOk -and $goodOk)) ("own data {0}{1}; Zone.Identifier {2}; files in the target: {3}" -f $(if ($mainOk) { 'intact' } else { 'WRONG' }), $(if (-not $mainOk -and $null -ne $mainNow -and $mainNow.StartsWith('TC491 crafted')) { ' (replaced by the crafted stream)' } elseif ($null -eq $mainNow) { ' (missing)' } else { '' }), $(if ($goodOk) { 'restored' } elseif ($null -eq $goodNow) { 'missing' } else { 'WRONG' }), ($inside -join ', '))
        }
        else {
            Row $Case 'CONTENT' (V ($inside.Count -eq 0)) ("nothing of the file written (expected); files in the target: {0}" -f $(if ($inside.Count) { $inside -join ', ' } else { 'none' }))
        }
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        if ($id) {
            foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { if (-not $fatal) { [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) } }
            Start-Sleep -Milliseconds 800
            End-Row $Case $id $fatal $before
        }
        foreach ($e in $escapes) { [void](View-Escapes $e) }
    }
}

# ---- main ---------------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc491_un_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir $ImgDir
    $gen = & $Python (Join-Path $PSScriptRoot 'make_images491.py') $ImgDir 2>&1
    $cases = Get-Content -LiteralPath ($ImgDir + '\cases.json') -Raw | ConvertFrom-Json
    Set-Config
    Out ("undel491_probe (feature 491), expect: {0}" -f $Expect)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed)
    Out ("Images  : {0}" -f (($gen | ForEach-Object { '' + $_ }) -join ' '))
    Out ''
    foreach ($c in $cases) {
        if ($Only -and -not ($Only | Where-Object { $c.case -like $_ })) { continue }
        Run-Case $c
    }
    if (-not $Only) {
        Row 'nd' 'ROUTE' 'NOT DRIVEN' 'an encrypted (EFS) deleted file: the raw EFS import names its streams inside the backup format; needs an EFS certificate and an encrypted record'
        Row 'nd' 'ROUTE' 'NOT DRIVEN' 'raw volumes (\\.\X:): admin rights; the same CopyFile route as an image'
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
