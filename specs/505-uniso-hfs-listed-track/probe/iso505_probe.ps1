<#
.SYNOPSIS
    Feature 505: an HFS+ file of a disc image of more than one track is read by the file system of the track
    it was listed from. Before, CISOImage::UnpackFile chose the track by GetTrackFromExtent(CFilePos::Extent)
    as if Extent were a disc sector - for an HFS+ file it is the file's catalog record index, so the file was
    handed to another track's reader: an audio track (not extracted), another session's ISO 9660 reader
    (sectors of that session written under the file's name) or another session's HFS+ reader (that
    session's file of the same record index written under the name).

.DESCRIPTION
    Seeds by mkimg505.sh in WSL Ubuntu (xorriso -hfsplus, genisoimage); NRG images by img505.py:
      hyb_a.iso  ISO 9660 + HFS+ hybrid TC505A: HFS+ a/one.txt (ONEA), m/e0001..m/e0700 (empty), m/zz.txt
                 (ZZA), top.txt (TOPA); the ISO 9660 part holds top.txt only. 352 sectors; m/zz.txt is
                 catalog record 709, e0344 .. e0700 are records 352 and above
      mix.nrg    one session: track 1 hyb_a.iso, track 2 audio (300 sectors) from sector 352 - a mixed-mode
                 CD. Records 352 and above map to the audio track
      ms.nrg     two sessions: s1.iso (plain ISO 9660 TC505Q, q.bin = 3000 sectors of 'Q', 3174 sectors), then
                 a hybrid TC505B (as hyb_a, B contents) addressed from sector 3174. Every record maps to
                 session 1's ISO 9660 reader
      ms2.nrg    two sessions: hyb_a.iso, then the hybrid TC505B addressed from sector 352. Records below 352
                 map to session 1's HFS+ reader (its record of the same index)
      msu.nrg    two sessions: s1.iso, then a UDF + ISO 9660 hybrid TC505U (genisoimage -udf -C) from sector
                 3174: u.txt (UDF1), top.txt (TOPU) - a control of UDF files in a later session
      ms3.nrg    two sessions: hyb_a.iso, then the B tree under session 1's volume name TC505A from sector 352
                 (a later session of the same disc)
      ms4.nrg    two sessions: hyb_a.iso with its ISO 9660 descriptors wiped (img505.py wipeiso: an HFS+-only
                 track), then hyb_c.iso whose ISO 9660 record TOP.TXT points to sector 6 (img505.py setext) -
                 into session 1, whose HFS+ reader takes 6 as a catalog record index (review 1 of 505, S1)
    Unpack rows (as iso500_probe): the left panel shows <row>\src, Home, End focuses the image, Alt+F9 (851),
    target (210) <row>\tgt, "Delete archive after unpacking" (6210) checked, OK; boxes answered OK / Yes /
    Skip. The xorriso hybrids' known "Cannot read sector #..." box is not counted. Every row expects the
    files with their own contents (no -Before set: the build before 505 FAILS the defect rows).
      R-SEED   (control) hyb_a.iso alone: every file, no box, the image DELETED
      R-MIX    mix.nrg: every file with its content, no box; the image KEPT (the audio track of a one-session
               image is left out of the listing, feature 334). Before 505: m/zz.txt and e0344.. (358 files)
               not extracted (handed to the audio track's reader)
      R-MS     ms.nrg ("Session NN" folders): every file of both sessions with its content under its
               session's folder, no box, the image DELETED. Before 505: the HFS+ files written with session
               1's sectors (one.txt = 4 zero bytes), the image deleted; Session 02's HFS+ folder at the root
      R-MS2    ms2.nrg: every file, no box, the image DELETED. Before 505: the HFS+ folders of both sessions
               at the root, Session 02's HFS+ a/one.txt and top.txt written with session 1's ONEA / TOPA
      R-SAME   ms3.nrg: Session 01/HFS (TC505A) with A contents, Session 02/HFS (TC505A) with B contents, no
               box, the image DELETED. Before 505: both HFS+ parts in one folder "HFS (TC505A)" at the root
      R-FLAT   ms2.nrg with "Show Session As Directory" = 0 (only the last session is listed): its files,
               no box, the image DELETED. Before 505: HFS+ a/one.txt = ONEA, top.txt = TOPA
      R-UDF    (control) msu.nrg: every file of both sessions, no box, the image DELETED
      R-XISO   ms4.nrg: every HFS+ file of both sessions (session 1's under "TC505A": an HFS+-only track lists
               under its volume name), Session 02's ISO top.txt NOT written, exactly one box "Unknown track
               type." (the record points into the HFS+-only track 1), the image KEPT. Before the S1 fix:
               session 1's HFS+ reader read sector number 6 as a catalog record index
    Copy rows (F5 of one file from inside the image, UnpackOneFile; the left panel opens <image>\<folder>,
    End focuses the folder's last file, F5, the Copy dialog OK; boxes are served until no window but the main one
    is left for 3 s - a progress window still open at the first Serve's end made R-F5MIX's END row flaky, review 1):
      R-F5     ms2.nrg, "Show Session As Directory" = 0, HFS (TC505B)\top.txt -> TOPB. Before 505: TOPA
      R-F5MIX  mix.nrg, HFS (TC505A)\m\zz.txt -> ZZA. Before 505: not copied
    Files are compared exactly (relative path without case, content byte for byte as text); the facts name
    the count and the first missing / extra / wrong ones. Every row also fails on a program exit, a bug
    report, a fatal window, or a main window that does not answer within 30 s (End-Row).
    Without WSL Ubuntu every row is NOT DRIVEN.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII. Built on specs\500-uniso-hfs-hard-links\probe\iso500_probe.ps1.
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
$Root = $TempRoot + '\tc505'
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
        $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'T505', '-l', ('"{0}"' -f $left), '-r', ('"{0}"' -f $tgt), '-p', '1') -PassThru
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

$backup = Join-Path $env:TEMP 'tc505_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    Out ("iso505_probe (feature 505) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed)
    Out ''

    $s = $Root + '\seeds'; NewDir $s
    $py = Join-Path $Here 'img505.py'
    $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    $mkOut = & wsl -d Ubuntu -- sh (WslPath (Join-Path $Here 'mkimg505.sh')) (WslPath $s) 2>&1
    $made = @()
    if ([IO.File]::Exists("$s\hyb_a.iso") -and [IO.File]::Exists("$s\hyb_b0.iso") -and [IO.File]::Exists("$s\s1.iso") -and [IO.File]::Exists("$s\udf2.iso")) {
        $b = [IO.File]::ReadAllText("$s\b.lba").Trim(); $c = [IO.File]::ReadAllText("$s\c.lba").Trim()
        $made += & python -I $py relocate "$s\hyb_b0.iso" "$s\hyb_b.iso" $b 2>&1
        $made += & python -I $py relocate "$s\hyb_b0.iso" "$s\hyb_c.iso" $c 2>&1
        $made += & python -I $py relocate "$s\hyb_d0.iso" "$s\hyb_d.iso" $c 2>&1
        $made += & python -I $py nrg "$s\mix.nrg" '2' "data:$s\hyb_a.iso:0" "audio:300:$c" 2>&1
        $made += & python -I $py nrg "$s\ms.nrg" '1,1' "data:$s\s1.iso:0" "data:$s\hyb_b.iso:$b" 2>&1
        $made += & python -I $py nrg "$s\ms2.nrg" '1,1' "data:$s\hyb_a.iso:0" "data:$s\hyb_c.iso:$c" 2>&1
        $made += & python -I $py nrg "$s\msu.nrg" '1,1' "data:$s\s1.iso:0" "data:$s\udf2.iso:$b" 2>&1
        $made += & python -I $py nrg "$s\ms3.nrg" '1,1' "data:$s\hyb_a.iso:0" "data:$s\hyb_d.iso:$c" 2>&1
        $made += & python -I $py wipeiso "$s\hyb_a.iso" "$s\hyb_w.iso" 2>&1
        $made += & python -I $py setext "$s\hyb_c.iso" "$s\hyb_x.iso" 'TOP.TXT' 6 $c 2>&1
        $made += & python -I $py nrg "$s\ms4.nrg" '1,1' "data:$s\hyb_w.iso:0" "data:$s\hyb_x.iso:$c" 2>&1
    }
    $ErrorActionPreference = $old
    Out ("seeds: {0}" -f ((@([IO.Directory]::GetFiles($s, '*.*') | ForEach-Object { [IO.Path]::GetFileName($_) }) | Sort-Object) -join ','))
    foreach ($m in $made) { Out ('img505: ' + "$m") }
    if (-not [IO.File]::Exists("$s\hyb_a.iso")) { Out ('mkimg505.sh: ' + (($mkOut | ForEach-Object { "$_" }) -join ' ')) }
    Out ''

    $Q = New-Object string ([char]'Q'), (3000 * 2048)

    $t = [ordered]@{ 'ISO (TC505A)/top.txt' = 'TOPA' }; Hfs-Tree 'HFS (TC505A)/' 'A' $t
    Unpack-Row 'R-SEED' "$s\hyb_a.iso" $t

    $mix = [ordered]@{ 'ISO (TC505A)/top.txt' = 'TOPA' }; Hfs-Tree 'HFS (TC505A)/' 'A' $mix
    $ms = [ordered]@{ 'Session 01/q.bin' = $Q; 'Session 02/ISO (TC505B)/top.txt' = 'TOPB' }; Hfs-Tree 'Session 02/HFS (TC505B)/' 'B' $ms
    $ms2 = [ordered]@{ 'Session 01/ISO (TC505A)/top.txt' = 'TOPA'; 'Session 02/ISO (TC505B)/top.txt' = 'TOPB' }
    Hfs-Tree 'Session 01/HFS (TC505A)/' 'A' $ms2; Hfs-Tree 'Session 02/HFS (TC505B)/' 'B' $ms2
    $flat = [ordered]@{ 'ISO (TC505B)/top.txt' = 'TOPB' }; Hfs-Tree 'HFS (TC505B)/' 'B' $flat
    $msu = [ordered]@{ 'Session 01/q.bin' = $Q; 'Session 02/ISO (TC505U)/u.txt' = 'UDF1'; 'Session 02/ISO (TC505U)/top.txt' = 'TOPU'; 'Session 02/UDF (TC505U)/u.txt' = 'UDF1'; 'Session 02/UDF (TC505U)/top.txt' = 'TOPU' }
    $same = [ordered]@{ 'Session 01/ISO (TC505A)/top.txt' = 'TOPA'; 'Session 02/ISO (TC505A)/top.txt' = 'TOPB' }
    Hfs-Tree 'Session 01/HFS (TC505A)/' 'A' $same; Hfs-Tree 'Session 02/HFS (TC505A)/' 'B' $same
    Unpack-Row 'R-MIX' "$s\mix.nrg" $mix -Kept
    Unpack-Row 'R-MS' "$s\ms.nrg" $ms
    Unpack-Row 'R-MS2' "$s\ms2.nrg" $ms2
    Unpack-Row 'R-SAME' "$s\ms3.nrg" $same
    # feature 509 keeps this image (session 1's HFS+ part is in no flat listing): R-FLAT FAILS from 509 on - by
    # design; its current form is specs\509-uniso-flat-earlier-hfs\probe\iso509_probe.ps1 R-FLAT (image KEPT)
    Unpack-Row 'R-FLAT' "$s\ms2.nrg" $flat -Flat
    Copy-Row 'R-F5' "$s\ms2.nrg" 'HFS (TC505B)' 'top.txt' 'TOPB' -Flat
    Copy-Row 'R-F5MIX' "$s\mix.nrg" 'HFS (TC505A)\m' 'zz.txt' 'ZZA'
    Unpack-Row 'R-UDF' "$s\msu.nrg" $msu
    # an HFS+-only track lists under its volume name (no "HFS (...)" folder)
    $xiso = [ordered]@{}; Hfs-Tree 'Session 01/TC505A/' 'A' $xiso; Hfs-Tree 'Session 02/HFS (TC505B)/' 'B' $xiso
    Unpack-Row 'R-XISO' "$s\ms4.nrg" $xiso '\] Unknown track type\.' 1 -Kept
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
