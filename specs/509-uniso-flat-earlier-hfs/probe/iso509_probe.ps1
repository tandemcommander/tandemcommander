<#
.SYNOPSIS
    Feature 509: with the ISO plug-in's "Show Session As Directory" off, a multi-session image lists only its
    last data track. An earlier session's UDF / HFS+ / APFS / Xbox part is referred to by no later session,
    so its files were in no listing - and the listing was not marked incomplete: Unpack with "Delete
    archive after unpacking" extracted the last session and DELETED the image with the earlier session's
    files in it. Now such a track leaves the listing incomplete: the whole unpack fails, the image is kept.

.DESCRIPTION
    Seeds by feature 505's mkimg505.sh (WSL Ubuntu: xorriso -hfsplus, genisoimage) and img505.py, plus
    mkimg509.sh (udf1.iso); NRG images by img505.py:
      ms2.nrg    (505) two sessions: hybrid TC505A (ISO 9660 + HFS+) from 0, hybrid TC505B from sector 352
      ms5.nrg    two sessions: hyb_w.iso (hybrid TC505A with its ISO 9660 descriptors wiped = HFS+ only) from
                 0, hybrid TC505B from sector 352 - an earlier HFS+-only track
      msv.nrg    two sessions: udf1.iso (UDF + ISO 9660 TC509V) from 0, hybrid TC505B relocated after it - an
                 earlier UDF + ISO 9660 track
      ms.nrg     (505) two sessions: plain ISO 9660 TC505Q from 0, hybrid TC505B from 3174 - an earlier
                 ISO 9660-only track (control)
      msu.nrg    (505) two sessions: plain ISO 9660 TC505Q, then UDF + ISO 9660 TC505U - an earlier ISO
                 9660-only track before a UDF + ISO 9660 last session (control)
      msh.nrg    two sessions: plain ISO 9660 TC505Q from 0, hyb_w.iso (HFS+ only) from b.lba - an earlier ISO
                 9660-only track before a last session without an ISO 9660 part (review 1, S1)
    Unpack rows (as iso505_probe): Alt+F9 (851) of the image, target <row>\tgt, "Delete archive after
    unpacking" (6210) checked, OK; boxes answered OK / Yes / Skip; the xorriso hybrids' known "Cannot read
    sector #..." box is not counted. With -Flat "Show Session As Directory" = 0.
      R-FLAT   ms2.nrg -Flat: the last session's 704 files (ISO (TC505B)/top.txt, HFS (TC505B) tree), no box,
               the image KEPT. Before 509: the image DELETED (session 1's 704 files lost)
      R-FLATH  ms5.nrg -Flat: the same 704 files, the image KEPT. Before 509: DELETED
      R-FLATV  msv.nrg -Flat: the same 704 files, the image KEPT. Before 509: DELETED
      R-FLATQ  ms.nrg -Flat (control, unchanged): the same 704 files, the image DELETED (an earlier ISO
               9660-only session is taken as carried by the last session's directory, 334's design)
      R-FLATS  msu.nrg -Flat (control, unchanged): ISO (TC505U) and UDF (TC505U) u.txt / top.txt, the image
               DELETED
      R-FLATI  msh.nrg -Flat (review 1, S1): session 1 plain ISO 9660 TC505Q, session 2 hyb_w.iso (HFS+ only,
               from b.lba): the last session's HFS+ files under "TC505A", the image KEPT (no ISO 9660 directory
               is listed to carry session 1's q.bin). Before: DELETED
      R-MS2    ms2.nrg, session folders on (control, unchanged): every file of both sessions, DELETED
    Copy row (F5 of one file from inside the image, as iso505_probe):
      R-F5     ms2.nrg -Flat, HFS (TC505B)\top.txt -> TOPB, no box (the mark changes nothing for one file)
    Every row also fails on a program exit, a bug report, a fatal window, or a main window that does not
    answer within 30 s (End-Row). Without WSL Ubuntu every row is NOT DRIVEN.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII. Built on specs\505-uniso-hfs-listed-track\probe\iso505_probe.ps1.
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
$Root = $TempRoot + '\tc509'
$StartDir = $Root + '\start'
$KnownBox = 'Cannot read sector #'
$UnIsoKey = "$RegKey\Settings\Plugins Configuration\UnISO"

function WslPath([string]$p) { return ('/mnt/' + $p.Substring(0, 1).ToLower() + $p.Substring(2).Replace('\', '/')) }
function Tgt-Files([string]$Tgt) {
    if (-not [IO.Directory]::Exists($LP + $Tgt)) { return @() }
    $base = ($LP + $Tgt + '\')
    return @([IO.Directory]::GetFiles($LP + $Tgt, '*', [IO.SearchOption]::AllDirectories) | ForEach-Object { $_.Substring($base.Length).Replace('\', '/') } | Sort-Object)
}
function Content([string]$Tgt, [string]$Rel) { try { return [IO.File]::ReadAllText($LP + $Tgt + '\' + $Rel.Replace('/', '\'), (New-Object Text.ASCIIEncoding)) } catch { return '<none>' } }
function Short([string]$s) { if ($null -eq $s) { return '<null>' }; if ($s.Length -le 12) { return (Esc $s) }; return ((Esc $s.Substring(0, 12)) + ('...(' + $s.Length + ')')) }
function First5($a) { return ((@($a) | Select-Object -First 5) -join ', ') }
function Find-Btn([IntPtr]$Dlg, [int]$CtlId) {
    return (@([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::GetDlgCtrlID($_) -eq $CtlId }) | Select-Object -First 1)
}
function Set-Field([IntPtr]$Dlg, [int]$CtlId, [string]$Text) {
    $f = Find-Ctl $Dlg $CtlId
    if ($f -eq [IntPtr]::Zero) { throw "field $CtlId not found" }
    [void][Drv098f]::SetText($f, $Text, 5000)
    if ([Drv098f]::GetText($f, 5000) -cne $Text) { throw "field $CtlId did not take the text" }
}

# exactly the files of $Want (relative path -> content; paths compared without case) in tgt; @(ok, facts)
function Check-Files([string]$Tgt, $Want) {
    $files = @(Tgt-Files $Tgt)
    $byLow = @{}; foreach ($f in $files) { $byLow[$f.ToLowerInvariant()] = $f }
    $wantLow = @{}; foreach ($k in $Want.Keys) { $wantLow[$k.ToLowerInvariant()] = $k }
    $missing = @($Want.Keys | Where-Object { -not $byLow.ContainsKey($_.ToLowerInvariant()) } | Sort-Object)
    $extra = @($files | Where-Object { -not $wantLow.ContainsKey($_.ToLowerInvariant()) })
    $bad = @($Want.Keys | Where-Object { $byLow.ContainsKey($_.ToLowerInvariant()) } | Sort-Object | Where-Object {
            (Content $Tgt $byLow[$_.ToLowerInvariant()]) -cne $Want[$_] })
    $ok = ($missing.Count -eq 0 -and $extra.Count -eq 0 -and $bad.Count -eq 0)
    $f = ('files {0} (want {1})' -f $files.Count, $Want.Count)
    if ($missing.Count) { $f += ('; missing {0}: {1}' -f $missing.Count, (First5 @($missing | ForEach-Object { Esc $_ }))) }
    if ($extra.Count) { $f += ('; extra {0}: {1}' -f $extra.Count, (First5 @($extra | ForEach-Object { (Esc $_) + '=' + (Short (Content $Tgt $_)) }))) }
    if ($bad.Count) { $f += ('; wrong content {0}: {1}' -f $bad.Count, (First5 @($bad | ForEach-Object { (Esc $_) + '=' + (Short (Content $Tgt $byLow[$_.ToLowerInvariant()])) + ' (want ' + (Short $Want[$_]) + ')' }))) }
    return @($ok, $f)
}

# Unpack (Alt+F9) of the whole image into tgt with "Delete archive after unpacking"; $Box = a regex every
# box but the known one must match ('' = no box), answered by its first button (OK / Skip); $Boxes = how
# many (-1 = at least one); $Kept = the image must stay; $Flat = "Show Session As Directory" off for the row
function Unpack-Row([string]$Case, [string]$Iso, $Want, [string]$Box, [int]$Boxes, [switch]$Kept, [switch]$Flat) {
    if (-not (Want $Case)) { return }
    if (-not [IO.File]::Exists($Iso)) { Row $Case 'RUN' 'NOT DRIVEN' ('no image ' + $Iso); return }
    $d = $Root + '\' + $Case; $tgt = $d + '\tgt'; NewDir ($d + '\src'); NewDir $tgt
    $img = $d + '\src\' + [IO.Path]::GetFileName($Iso); [IO.File]::Copy($Iso, $LP + $img)
    & reg.exe add $UnIsoKey /v 'Show Session As Directory' /t REG_DWORD /d $(if ($Flat) { 0 } else { 1 }) /f | Out-Null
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
        $r = Serve $id 120 @(1, 6, 173)   # OK, Yes, Skip
        $msgs = Msgs $r
        $fatal = Fatal-Win $id
        End-Row $Case $id $fatal $before; $id = 0
        $c = Check-Files $tgt $Want
        $isKept = [IO.File]::Exists($LP + $img)
        $other = @($r.Messages | Where-Object { $_ -notmatch [regex]::Escape($KnownBox) })
        $n = $other.Count
        if ($Box) { $winOk = ($(if ($Boxes -lt 0) { $n -ge 1 } else { $n -eq $Boxes })) -and (@($other | Where-Object { $_ -notmatch $Box }).Count -eq 0) }
        else { $winOk = ($n -eq 0) }
        $ok = $c[0] -and (-not $fatal) -and $winOk -and ($isKept -eq [bool]$Kept)
        Row $Case 'RUN' (V $ok) ('{0}; image kept: {1} (want {2}); boxes as expected ({3}, {4} box(es)): {5}; fatal: {6}; windows: {7}' -f $c[1], $isKept, [bool]$Kept, $(if ($Box) { '"' + $Box + '"' } else { 'none' }), $n, $winOk, (Tail ([string]$fatal) 200), (Tail $msgs 400))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

# Copy (F5) of one file from inside the image: the left panel opens <image>\$Sub, the right one shows tgt;
# End focuses the last item ($Name - the folder's last file by name), F5 (727), the Copy dialog answered
# OK; tgt must then hold exactly $Name with $Content, no box but the Copy dialog
function Copy-Row([string]$Case, [string]$Iso, [string]$Sub, [string]$Name, [string]$Content, [switch]$Flat) {
    if (-not (Want $Case)) { return }
    if (-not [IO.File]::Exists($Iso)) { Row $Case 'RUN' 'NOT DRIVEN' ('no image ' + $Iso); return }
    $d = $Root + '\' + $Case; $tgt = $d + '\tgt'; NewDir ($d + '\src'); NewDir $tgt
    $img = $d + '\src\' + [IO.Path]::GetFileName($Iso); [IO.File]::Copy($Iso, $LP + $img)
    & reg.exe add $UnIsoKey /v 'Show Session As Directory' /t REG_DWORD /d $(if ($Flat) { 0 } else { 1 }) /f | Out-Null
    $id = 0; $before = Reports
    try {
        if (-not $img.StartsWith($Root + '\') -or -not $tgt.StartsWith($Root + '\')) { throw ('path outside the fixture: ' + $tgt) }
        $left = $img + '\' + $Sub
        $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'T509', '-l', ('"{0}"' -f $left), '-r', ('"{0}"' -f $tgt), '-p', '1') -PassThru
        [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p; $id = $p.Id
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $id) -and (Get-Main $id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
        if ((Get-Main $id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
        try { [void]$p.WaitForInputIdle(30000) } catch { }
        Start-Sleep -Milliseconds 2000
        $openMsgs = Msgs (Serve $id 10)
        $loc = Get-Loc $id
        if (-not $loc.StartsWith($left, [StringComparison]::OrdinalIgnoreCase)) { throw ('the image folder did not open; panel at: ' + (Tail $loc 80) + '; at open: ' + (Tail $openMsgs 160)) }
        Key $id 0x23
        Start-Sleep -Milliseconds 800
        Post-Cmd (Get-Main $id) 727
        $r = Serve $id 60 @(1, 6)
        # review 1, NOTE 1: serve again until no window but the main one is left (a progress window of the copy
        # still open at the first Serve's end made the END row's 30 s answer check flaky)
        $more = @(); $quiet = 0; $sw2 = [Diagnostics.Stopwatch]::StartNew()
        while ($quiet -lt 3 -and $sw2.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $id)) {
            Start-Sleep -Milliseconds 1000
            if (@(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass }).Count) {
                $quiet = 0; $more += @((Serve $id 5 @(1, 6)).Messages)
            }
            else { $quiet++ }
        }
        $r = [pscustomobject]@{ Messages = @(@($r.Messages) + $more) }
        $msgs = Msgs $r
        $fatal = Fatal-Win $id
        End-Row $Case $id $fatal $before; $id = 0
        $want = [ordered]@{}; $want[$Name] = $Content
        $c = Check-Files $tgt $want
        $boxes = @($r.Messages | Where-Object { $_ -notmatch "^\[#32770 'Copy'\]" -and $_ -notmatch [regex]::Escape($KnownBox) })
        $ok = $c[0] -and ($boxes.Count -eq 0) -and (-not $fatal)
        Row $Case 'RUN' (V $ok) ('{0}; at open: {1}; boxes besides the Copy dialog: {2}; fatal: {3}; windows: {4}' -f $c[1], (Tail $openMsgs 120), $boxes.Count, (Tail ([string]$fatal) 200), (Tail $msgs 300))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $null $before } }
}

# the HFS+ tree of a hybrid under $Pre ('HFS (TC505A)/'), contents with suffix $V
function Hfs-Tree([string]$Pre, [string]$V, $T) {
    $T[$Pre + 'a/one.txt'] = 'ONE' + $V
    $T[$Pre + 'top.txt'] = 'TOP' + $V
    $T[$Pre + 'm/zz.txt'] = 'ZZ' + $V
    for ($i = 1; $i -le 700; $i++) { $T[$Pre + ('m/e{0:D4}' -f $i)] = '' }
}

$backup = Join-Path $env:TEMP 'tc509_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    Out ("iso509_probe (feature 509) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed)
    Out ''

    $s = $Root + '\seeds'; NewDir $s
    $p505 = Join-Path $Here '..\..\505-uniso-hfs-listed-track\probe'
    $py = Join-Path $p505 'img505.py'
    $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    $mkOut = & wsl -d Ubuntu -- sh (WslPath ((Resolve-Path (Join-Path $p505 'mkimg505.sh')).Path)) (WslPath $s) 2>&1
    $mkOut += & wsl -d Ubuntu -- sh (WslPath (Join-Path $Here 'mkimg509.sh')) (WslPath $s) 2>&1
    $made = @()
    if ([IO.File]::Exists("$s\hyb_a.iso") -and [IO.File]::Exists("$s\hyb_b0.iso") -and [IO.File]::Exists("$s\s1.iso") -and [IO.File]::Exists("$s\udf2.iso") -and [IO.File]::Exists("$s\udf1.iso")) {
        $b = [IO.File]::ReadAllText("$s\b.lba").Trim(); $c = [IO.File]::ReadAllText("$s\c.lba").Trim(); $v = [IO.File]::ReadAllText("$s\v.lba").Trim()
        $made += & python -I $py relocate "$s\hyb_b0.iso" "$s\hyb_b.iso" $b 2>&1
        $made += & python -I $py relocate "$s\hyb_b0.iso" "$s\hyb_c.iso" $c 2>&1
        $made += & python -I $py relocate "$s\hyb_b0.iso" "$s\hyb_v.iso" $v 2>&1
        $made += & python -I $py wipeiso "$s\hyb_a.iso" "$s\hyb_w.iso" 2>&1
        $made += & python -I $py nrg "$s\ms.nrg" '1,1' "data:$s\s1.iso:0" "data:$s\hyb_b.iso:$b" 2>&1
        $made += & python -I $py nrg "$s\ms2.nrg" '1,1' "data:$s\hyb_a.iso:0" "data:$s\hyb_c.iso:$c" 2>&1
        $made += & python -I $py nrg "$s\msu.nrg" '1,1' "data:$s\s1.iso:0" "data:$s\udf2.iso:$b" 2>&1
        $made += & python -I $py nrg "$s\ms5.nrg" '1,1' "data:$s\hyb_w.iso:0" "data:$s\hyb_c.iso:$c" 2>&1
        $made += & python -I $py nrg "$s\msv.nrg" '1,1' "data:$s\udf1.iso:0" "data:$s\hyb_v.iso:$v" 2>&1
        $made += & python -I $py nrg "$s\msh.nrg" '1,1' "data:$s\s1.iso:0" "data:$s\hyb_w.iso:$b" 2>&1
    }
    $ErrorActionPreference = $old
    Out ("seeds: {0}" -f ((@([IO.Directory]::GetFiles($s, '*.*') | ForEach-Object { [IO.Path]::GetFileName($_) }) | Sort-Object) -join ','))
    foreach ($m in $made) { Out ('img505: ' + "$m") }
    if (-not [IO.File]::Exists("$s\udf1.iso")) { Out ('mkimg: ' + (($mkOut | ForEach-Object { "$_" }) -join ' ')) }
    Out ''

    $Q = New-Object string ([char]'Q'), (3000 * 2048)

    # the last session's files in the flat view (hybrid TC505B)
    $flat = [ordered]@{ 'ISO (TC505B)/top.txt' = 'TOPB' }; Hfs-Tree 'HFS (TC505B)/' 'B' $flat
    $ms2 = [ordered]@{ 'Session 01/ISO (TC505A)/top.txt' = 'TOPA'; 'Session 02/ISO (TC505B)/top.txt' = 'TOPB' }
    Hfs-Tree 'Session 01/HFS (TC505A)/' 'A' $ms2; Hfs-Tree 'Session 02/HFS (TC505B)/' 'B' $ms2
    $flatu = [ordered]@{ 'ISO (TC505U)/u.txt' = 'UDF1'; 'ISO (TC505U)/top.txt' = 'TOPU'; 'UDF (TC505U)/u.txt' = 'UDF1'; 'UDF (TC505U)/top.txt' = 'TOPU' }
    Unpack-Row 'R-FLAT' "$s\ms2.nrg" $flat -Flat -Kept
    Unpack-Row 'R-FLATH' "$s\ms5.nrg" $flat -Flat -Kept
    Unpack-Row 'R-FLATV' "$s\msv.nrg" $flat -Flat -Kept
    Unpack-Row 'R-FLATQ' "$s\ms.nrg" $flat -Flat
    Unpack-Row 'R-FLATS' "$s\msu.nrg" $flatu -Flat
    # review 1, S1: the listed last track is HFS+ only (no ISO 9660 directory carries session 1); an HFS+-only
    # track lists under its volume name
    $flati = [ordered]@{}; Hfs-Tree 'TC505A/' 'A' $flati
    Unpack-Row 'R-FLATI' "$s\msh.nrg" $flati -Flat -Kept
    Unpack-Row 'R-MS2' "$s\ms2.nrg" $ms2
    Copy-Row 'R-F5' "$s\ms2.nrg" 'HFS (TC505B)' 'top.txt' 'TOPB' -Flat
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
