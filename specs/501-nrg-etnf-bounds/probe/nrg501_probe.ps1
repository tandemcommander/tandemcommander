<#
.SYNOPSIS
    Feature 501: an NRG (Nero) image whose ETNF chunk claims a huge size no longer makes the ISO plug-in
    allocate and zero that size, and ETNF / ETN2 chunks no longer build a track per entry without bound.

.DESCRIPTION
    Images built by img501.py (next to this script) (audio tracks of raw sectors in an ETNF / ETN2 table, SINF, END!):
      ok.nrg       the control - two audio tracks of 10 sectors
      odd.nrg      ok, the ETNF chunk 4 bytes longer than its two entries
      t99.nrg      99 audio tracks of 2 sectors in one ETNF chunk (the most a disc has)
      past.nrg     an ETNF chunk claiming 0x40000000 bytes before ok's chunks (review 3 of 350, NOTE 1)
      huge.nrg     an ETNF chunk claiming 0xFFFFFFF0 bytes before ok's chunks (a 4 GiB allocation)
      inside.nrg   an ETNF chunk of 96 MiB of zeros within the image, then ok's chunks
      many.nrg     ETNF chunks of 99 zero entries back to back for 96 MiB, then ok's chunks
      etn2many.nrg the same with ETN2 chunks of 99 zero entries, then ok's chunks as ETN2
    Each row: the program starts with the image in the left panel (-l); the probe waits until the main
    window answers (at most 180 s), takes the time to that point and the process's peak working set,
    the boxes shown at the open and the panel's location; when the image opened, Select All (842) +
    Copy (727) must ask "Copy <n> files" and answer "Audio tracks cannot be extracted".
      E-OK, E-ODD   PASS = opened, 2 tracks listed
      E-T99         PASS = opened, 99 tracks listed
      E-PAST, E-HUGE  PASS = no crash, peak working set at most E-OK's + 150 MB, answering within 5 s
                    (the chunk does not fit the image: skipped, the chunk list ends at the end of the
                    file and the image does not open as NRG)
      E-INSIDE      PASS = opened, 2 tracks listed, within the bound
      E-MANY, E-ETN2MANY  PASS = no crash, within the bound (whether it opens is not checked)
    Review 1 (NOTE 1): a chunk the bounds skip gives no tracks, so the listing must be marked incomplete -
    a whole unpack with "Delete archive after unpacking" keeps the image. Seeds s1.iso / s2.iso by feature
    334's mkimg334.sh in WSL Ubuntu (genisoimage), two Mode 1 tracks in an ETNF table (img501.py d-kinds).
    Unpack rows (as feature 369's): the left panel shows <row>\src, Home, End focuses the image, Alt+F9
    (851), the target field (210) set to <row>\tgt, "Delete archive after unpacking" (6210) checked, OK.
      D-FIT    (control) PASS = Session 01/a.txt and Session 02/b.txt extracted, the image deleted
      D-ETNF   + an ETNF chunk of 100 entries: PASS = both files extracted, the image KEPT
      D-ETN2   + an ETN2 chunk of 100 entries: PASS = as D-ETNF
      D-CUEX   + a CUEX chunk larger than any disc's: PASS = as D-ETNF
    No window may show in an Unpack row. Without WSL Ubuntu the D rows are NOT DRIVEN.
    Every row also fails on a program exit, a bug report, a fatal window, or a main window that does
    not answer (End-Row).
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII. Built on specs\350-nrg-cuex-bounds\probe\nrg350_probe.ps1.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Lib,
    [string]$MkImg
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -eq $_ }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $Lib) { $Lib = Join-Path $Here '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
if (-not $MkImg) { $MkImg = Join-Path $Here '..\..\334-uniso-session-missing\probe\mkimg334.sh' }
. $Lib
$Root = $TempRoot + '\tc501'
$StartDir = $Root + '\start'
$script:OkPeak = -1

# opens $Nrg in the left panel; $Open = the image must open (else: must not crash); $Bound = the peak
# working set must stay within E-OK's + 150 MB and the window answer within 5 s
function Nrg-Row([string]$Case, [string]$Nrg, [bool]$Open, [bool]$Bound, [int]$Files = 2) {
    if (-not (Want $Case)) { return }
    if (-not [IO.File]::Exists($Nrg)) { Row $Case 'RUN' 'NOT DRIVEN' ('no image ' + $Nrg); return }
    $d = $Root + '\' + $Case; $tgt = $d + '\tgt'; NewDir $tgt
    $img = $d + '\' + [IO.Path]::GetFileName($Nrg); [IO.File]::Copy($Nrg, $LP + $img)
    $id = 0; $before = Reports
    try {
        if (-not $img.StartsWith($Root + '\') -or -not $tgt.StartsWith($Root + '\')) { throw ('path outside the fixture: ' + $tgt) }
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'T501', '-l', ('"{0}"' -f $img), '-r', ('"{0}"' -f $tgt), '-p', '1') -PassThru
        [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p; $id = $p.Id
        while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $id) -and (Get-Main $id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
        if ((Get-Main $id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
        try { [void]$p.WaitForInputIdle(30000) } catch { }
        while ($sw.Elapsed.TotalSeconds -lt 180 -and (Test-Alive $id) -and -not [Drv098f]::Send((Get-Main $id), 0, 0, 0, 1000)) { }
        $secs = $sw.Elapsed.TotalSeconds
        Start-Sleep -Milliseconds 2000
        $openMsgs = Msgs (Serve $id 10)
        $p.Refresh(); $peak = [math]::Round($p.PeakWorkingSet64 / 1MB)
        $loc = Get-Loc $id
        $opened = $loc.StartsWith($img, [StringComparison]::OrdinalIgnoreCase)
        $msgs = '<not copied>'
        if ($opened) {
            Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 800
            Post-Cmd (Get-Main $id) 727
            $msgs = Msgs (Serve $id 30 @(1, 6))
        }
        End-Row $Case $id $null $before; $id = 0
        $listed = ($msgs -match ('Copy {0} files' -f $Files)) -and ($msgs -match 'Audio tracks cannot be extracted')
        if ($Case -eq 'E-OK') { $script:OkPeak = $peak }
        $within = $true
        if ($Bound) { $within = ($script:OkPeak -ge 0) -and ($peak -le $script:OkPeak + 150) -and ($secs -le 5) }
        if ($Open) { $ok = $opened -and $listed -and $within } else { $ok = $within }
        Row $Case 'RUN' (V $ok) ('opened: {0} (want {1}; panel {2}); {11} tracks listed: {3}; peak working set {4} MB (E-OK {5} MB, bound {6}: {7}); answering after {8:N1} s; at the open: {9}; copy: {10}' -f $opened, $(if ($Open) { 'True' } else { 'any' }), (Tail $loc 60), $listed, $peak, $script:OkPeak, $Bound, $within, $secs, (Tail $openMsgs 300), (Tail $msgs 200), $Files)
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $null $before } }
}

# (review 1) from specs\369-nrg-sinf-chunk-size\probe\iso369_probe.ps1
function WslPath([string]$p) { return ('/mnt/' + $p.Substring(0, 1).ToLower() + $p.Substring(2).Replace('\', '/')) }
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

# the files of $Want (relative path -> content; compared without case) in tgt - exactly these; @(ok, facts)
function Check-Files([string]$Tgt, $Want) {
    $files = @(Tgt-Files $Tgt)
    $low = @($files | ForEach-Object { $_.ToLowerInvariant() })
    $missing = @($Want.Keys | Where-Object { $low -notcontains $_.ToLowerInvariant() })
    $bad = @($Want.Keys | Where-Object { $low -contains $_.ToLowerInvariant() } | Where-Object {
            $k = $_.ToLowerInvariant(); $real = @($files | Where-Object { $_.ToLowerInvariant() -eq $k })[0]
            (Content $Tgt $real) -cne $Want[$_] })
    $ok = ($files.Count -eq $Want.Count -and $missing.Count -eq 0 -and $bad.Count -eq 0)
    $f = ('files {0}: {1}' -f $files.Count, ((@($files | ForEach-Object { Esc $_ })) -join ', '))
    if ($missing.Count) { $f += ('; missing: ' + ($missing -join ', ')) }
    if ($bad.Count) { $f += ('; wrong content: ' + ($bad -join ', ')) }
    return @($ok, $f)
}

# Unpack (Alt+F9) of the whole image into tgt with "Delete archive after unpacking"; $Kept = the listing
# is marked incomplete (the image kept), else a control (the image deleted); no window may show in any row
function Unpack-Row([string]$Case, [string]$Img0, $Want, [switch]$Kept) {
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
        $r = Serve $id 90 @(1, 6)
        $msgs = Msgs $r
        $fatal = Fatal-Win $id
        End-Row $Case $id $fatal $before; $id = 0
        $c = Check-Files $tgt $Want
        $isKept = [IO.File]::Exists($LP + $img)
        $all = @(($msgs -split ' \|\| ') | Where-Object { $_ -ne 'no window' })
        $winOk = ($all.Count -eq 0)
        $ok = $c[0] -and (-not $fatal) -and $winOk -and ($isKept -eq [bool]$Kept)
        Row $Case 'RUN' (V $ok) ('{0}; files ok: {1}; image kept: {2} (want {3}); no window: {4}; fatal: {5}; windows: {6}' -f $c[1], $c[0], $isKept, [bool]$Kept, $winOk, (Tail ([string]$fatal) 200), (Tail $msgs 400))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

$backup = Join-Path $env:TEMP 'tc501_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    Out ("nrg501_probe (feature 501) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed)
    Out ''

    $s = $Root + '\seeds'; NewDir $s
    $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    $made = @()
    $kinds = @('ok', 'odd', 't99', 'past', 'huge', 'inside', 'many', 'etn2many')
    foreach ($k in $kinds) {
        if ((Want ('E-' + $k.ToUpperInvariant())) -or $k -eq 'ok') { $made += (& python -I (Join-Path $Here 'img501.py') $k "$s\$k.nrg" 2>&1 | ForEach-Object { "$_" }) }
    }
    $ErrorActionPreference = $old
    Out ('img501: ' + ($made -join '; '))
    if ($Only -and -not (Want 'E-OK') -and @($Only | Where-Object { $_.StartsWith('E-') }).Count) { $Only = @($Only) + 'E-OK' }
    Nrg-Row 'E-OK' "$s\ok.nrg" $true $false
    Nrg-Row 'E-ODD' "$s\odd.nrg" $true $false
    Nrg-Row 'E-T99' "$s\t99.nrg" $true $false 99
    Nrg-Row 'E-PAST' "$s\past.nrg" $false $true
    Nrg-Row 'E-HUGE' "$s\huge.nrg" $false $true
    Nrg-Row 'E-INSIDE' "$s\inside.nrg" $true $true
    Nrg-Row 'E-MANY' "$s\many.nrg" $false $true
    Nrg-Row 'E-ETN2MANY' "$s\etn2many.nrg" $false $true

    $dk = @('dfit', 'detnf', 'detn2', 'dcuex')
    if (@($dk | Where-Object { Want ('D-' + $_.Substring(1).ToUpperInvariant()) }).Count) {
        $ErrorActionPreference = 'Continue'
        $mk = & wsl -d Ubuntu -- sh (WslPath $MkImg) (WslPath $s) 2>&1
        $made = @()
        if ([IO.File]::Exists("$s\s1.iso") -and [IO.File]::Exists("$s\s2.iso")) {
            foreach ($k in $dk) { $made += (& python -I (Join-Path $Here 'img501.py') $k "$s\s1.iso" "$s\s2.iso" "$s\s2.lba" "$s\$k.nrg" 2>&1 | ForEach-Object { "$_" }) }
        }
        else { Out ('mkimg334.sh: ' + (($mk | ForEach-Object { "$_" }) -join ' ')) }
        $ErrorActionPreference = $old
        Out ('img501 (data): ' + ($made -join '; '))
        $both = [ordered]@{ 'Session 01/a.txt' = 'A1'; 'Session 02/b.txt' = 'B2' }
        Unpack-Row 'D-FIT' "$s\dfit.nrg" $both
        Unpack-Row 'D-ETNF' "$s\detnf.nrg" $both -Kept
        Unpack-Row 'D-ETN2' "$s\detn2.nrg" $both -Kept
        Unpack-Row 'D-CUEX' "$s\dcuex.nrg" $both -Kept
    }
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
