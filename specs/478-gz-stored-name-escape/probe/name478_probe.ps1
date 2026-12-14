<#
.SYNOPSIS
    Probe of the backlog item tar-a-gz-stored-name-with-dotdot-is-extracted-outside-target: a .gz file's
    stored original name is reduced to one safe name, and tar / cpio member names are made safe per
    component, so nothing is written outside the target folder or into an NTFS stream.

.DESCRIPTION
    Fixture per row (under the probe's %TEMP% folder): <row>\a\b\src\<archive> made by mkname478.py
    (next to this script), an empty target <row>\a\b\tgt. Anything written under <row> outside src and
    tgt is an escape and fails the row.
    Unpack rows: the left panel shows src, Home, End focuses the archive, Alt+F9 (851) opens the Unpack
    dialog, the path field (210) is set to tgt by WM_SETTEXT, the mask stays "*.*", OK, every box
    answered OK / Yes. The row passes when tgt holds exactly the wanted files, nothing is outside, and
    no box was shown.
      GZ-BS-UNP       stored name ..\..\esc478.txt          -> esc478.txt
      GZ-MIX-UNP      stored name up/..\..\esc478.txt       -> esc478.txt
      GZ-DEV-UNP      stored name Con.txt.                  -> _Con.txt_
      GZ-DOTDOT-UNP   stored name ..                        -> data478.bin (the archive's own name)
      GZ-EMPTY-UNP    stored name dir/                      -> data478.bin
      GZ-PLAIN-UNP    stored name plain478.txt              -> plain478.txt (unchanged)
      GZ-NONAME-UNP   no stored name                        -> data478.bin (unchanged)
      TAR-NAMES-UNP   a.txt, a.txt:hid, t.txt., CON, nul.txt, q?.txt, d./x.txt
                      -> a.txt, a.txt_hid, t.txt_, _CON, _nul.txt, q_.txt, d_/x.txt
      TAR-LINK-UNP    c:x.txt (L), hard link b.txt -> c:x.txt  -> c_x.txt = L, b.txt = L
      CPIO-NAMES-UNP  newc a.txt, a.txt:hid, t.txt.          -> a.txt, a.txt_hid, t.txt_
      GZ-DOTARC-UNP   archive named ..gz, no stored name     -> _ (the archive's name made safe, review 1)
      DEEP-AUX-UNP    ustar ok.txt + aux/ x 62 + f.txt (review 1) -> both, the folders _aux
    Copy rows: the left panel opens the archive, the right shows tgt; Select All (842), Copy (727),
    boxes OK.
      GZ-BS-COPY      as GZ-BS-UNP
      TAR-NAMES-COPY  as TAR-NAMES-UNP
      DEEP-AUX-COPY   as DEEP-AUX-UNP: the cleaned folder part exceeds the listing (review 1 of 478:
                      the whole archive failed to open) -> at open one "(206)" box naming the member,
                      ok.txt listed and copied
      DEEP-ABC-COPY   the same with abc/ (unchanged by the cleaning): both listed and copied, no box
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII. Built on specs\396-tar-dotdot-name\probe\dotdot_probe.ps1.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Lib,
    [string]$Python = 'python'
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
$Root = $TempRoot + '\tcname478'
$StartDir = $Root + '\start'
$MkFix = Join-Path $Here 'mkname478.py'

function Files-Under([string]$Dir) {
    if (-not [IO.Directory]::Exists($LP + $Dir)) { return @() }
    $base = ($LP + $Dir + '\')
    return @([IO.Directory]::GetFiles($LP + $Dir, '*', [IO.SearchOption]::AllDirectories) | ForEach-Object { $_.Substring($base.Length).Replace('\', '/') } | Sort-Object)
}
# files under the row folder that are neither the archive (src) nor in the target (tgt): escapes
function Outside([string]$RowDir) {
    return @(Files-Under $RowDir | Where-Object { -not $_.StartsWith('a/b/src/') -and -not $_.StartsWith('a/b/tgt/') })
}
# the NTFS streams of the files in tgt other than the main one (a name with ':' wrote one)
function Streams([string]$Tgt) {
    $out = @()
    foreach ($f in (Files-Under $Tgt)) {
        $p = $Tgt + '\' + $f.Replace('/', '\')
        try { $s = @(Get-Item -LiteralPath $p -Stream * -ErrorAction Stop | Where-Object { $_.Stream -ne ':$DATA' }) } catch { $s = @() }
        foreach ($x in $s) { $out += ($f + ':' + $x.Stream) }
    }
    return $out
}
function Content([string]$Tgt, [string]$Rel) { return [IO.File]::ReadAllText($LP + $Tgt + '\' + $Rel.Replace('/', '\')) }
# compares tgt with $Want (names compared as the file system does - case-insensitively): @(ok, facts)
function Check-Tgt([string]$Tgt, $Want) {
    $files = @(Files-Under $Tgt)
    $ok = ($files.Count -eq $Want.Count)
    $missing = @($Want.Keys | Where-Object { $files -notcontains $_ })
    $extra = @($files | Where-Object { -not $Want.Contains($_) })
    $bad = @($Want.Keys | Where-Object { $files -contains $_ -and (Content $Tgt $_) -cne $Want[$_] })
    $streams = @(Streams $Tgt)
    if ($missing.Count -or $bad.Count -or $extra.Count -or $streams.Count) { $ok = $false }
    $f = ('tgt: {0} of {1} files' -f $files.Count, $Want.Count)
    if ($missing.Count) { $f += ('; missing {0}: {1}' -f $missing.Count, ((@($missing | ForEach-Object { Esc $_ })) -join ', ')) }
    if ($extra.Count) { $f += ('; extra {0}: {1}' -f $extra.Count, ((@($extra | ForEach-Object { Esc $_ })) -join ', ')) }
    if ($bad.Count) { $f += ('; wrong content: ' + ((@($bad | ForEach-Object { Esc $_ })) -join ', ')) }
    if ($streams.Count) { $f += ('; streams: ' + ((@($streams | ForEach-Object { Esc $_ })) -join ', ')) }
    return @($ok, $f)
}
function Find-Btn([IntPtr]$Dlg, [int]$CtlId) {
    return (@([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::GetDlgCtrlID($_) -eq $CtlId }) | Select-Object -First 1)
}
function Set-Field([IntPtr]$Dlg, [int]$CtlId, [string]$Text) {
    $f = Find-Ctl $Dlg $CtlId
    if ($f -eq [IntPtr]::Zero) { throw "field $CtlId not found" }
    [void][Drv098f]::SetText($f, $Text, 5000)
    if ([Drv098f]::GetText($f, 5000) -cne $Text) { throw "field $CtlId did not take the text" }
}
function Make-Fixture([string]$Row, [string]$Arc) {
    $o = & $Python -I $MkFix $Row $Arc 2>&1
    if ($LASTEXITCODE -ne 0 -or -not [IO.File]::Exists($Arc)) { throw ('archive not made, exit ' + $LASTEXITCODE + ': ' + (($o | ForEach-Object { "$_" }) -join ' ')) }
}
function Verdict([string]$Case, [string]$RowDir, [string]$Tgt, $Want, [string]$Msgs, [string]$Fatal, [string]$Extra) {
    $c = Check-Tgt $Tgt $Want
    $out = @(Outside $RowDir)
    $asked = ($Msgs -ne 'no window')
    $ok = $c[0] -and (-not $Fatal) -and (-not $out.Count) -and (-not $asked)
    $o = if ($out.Count) { 'ESCAPED ' + ((@($out | ForEach-Object { Esc $_ })) -join ', ') } else { 'none' }
    Row $Case 'RUN' (V $ok) ('{0}; outside tgt: {1}; {2}windows: {3}' -f $c[1], $o, $Extra, (Tail $Msgs 300))
}

# Unpack (Alt+F9) of the whole archive into tgt
function Unpack-Row([string]$Case, [string]$ArcName, $Want) {
    if (-not (Want $Case)) { return }
    $d = $Root + '\' + $Case
    $arc = $d + '\a\b\src\' + $ArcName; $tgt = $d + '\a\b\tgt'
    try { NewDir ($d + '\a\b\src'); NewDir $tgt; Make-Fixture $Case $arc }
    catch { Row $Case 'RUN' 'NOT DRIVEN' ('fixture: ' + $_.Exception.Message); return }
    $id = 0; $fatal = $null; $before = Reports
    try {
        if (-not $arc.StartsWith($Root + '\') -or -not $tgt.StartsWith($Root + '\')) { throw ('path outside the fixture: ' + $tgt) }
        $id = Start-Tc ($d + '\a\b\src')
        Key $id 0x24; Key $id 0x23
        Start-Sleep -Milliseconds 500
        $dlg = Open-ByCmd $id 851 15
        if ($dlg -eq [IntPtr]::Zero) { throw 'Unpack (851) opened no window' }
        if ([Drv098f]::Txt($dlg) -ne 'Unpack') { throw ("851 opened '{0}', not the Unpack dialog" -f [Drv098f]::Txt($dlg)) }
        Start-Sleep -Milliseconds 400
        Set-Field $dlg 210 $tgt
        Click-Ok $dlg
        Start-Sleep -Milliseconds 800
        $msgs = Msgs (Serve $id 90 @(1, 6))
        $fatal = Fatal-Win $id
        End-Row $Case $id $fatal $before; $id = 0
        Verdict $Case $d $tgt $Want $msgs $fatal ''
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

# the archive opened in the left panel, Select All, Copy (F5) to tgt in the right panel
function Copy-Row([string]$Case, [string]$ArcName, $Want, [string]$OpenBox) {
    if (-not (Want $Case)) { return }
    $d = $Root + '\' + $Case
    $arc = $d + '\a\b\src\' + $ArcName; $tgt = $d + '\a\b\tgt'
    try { NewDir ($d + '\a\b\src'); NewDir $tgt; Make-Fixture $Case $arc }
    catch { Row $Case 'RUN' 'NOT DRIVEN' ('fixture: ' + $_.Exception.Message); return }
    $id = 0; $before = Reports
    try {
        if (-not $arc.StartsWith($Root + '\') -or -not $tgt.StartsWith($Root + '\')) { throw ('path outside the fixture: ' + $tgt) }
        $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'TNAME478', '-l', ('"{0}"' -f $arc), '-r', ('"{0}"' -f $tgt), '-p', '1') -PassThru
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
        $r = Serve $id 60 @(1, 6)
        # the Copy dialog itself is the expected window; any other one is a finding
        $other = @($r.Messages | Where-Object { -not ($_ -match "^\[#32770 'Copy'\]") })
        $msgs = if ($other.Count) { $other -join ' || ' } else { 'no window' }
        End-Row $Case $id $null $before; $id = 0
        if ($OpenBox) {
            # exactly the one expected box at open (all of its words), and nothing else
            $okOpen = ($openMsgs -ne 'no window') -and (-not $openMsgs.Contains(' || '))
            foreach ($w in ($OpenBox -split '\|')) { if (-not $openMsgs.Contains($w)) { $okOpen = $false } }
            if (-not $okOpen) { $msgs = 'UNEXPECTED AT OPEN ' + $openMsgs + ' || ' + $msgs }
        }
        elseif ($openMsgs -ne 'no window') { $msgs = 'AT OPEN ' + $openMsgs + ' || ' + $msgs }
        Verdict $Case $d $tgt $Want ($msgs -replace '^(.*) \|\| no window$', '$1') $null ('at open: ' + (Tail $openMsgs 160) + '; ')
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $null $before } }
}

$backup = Join-Path $env:TEMP 'tc478_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    Out ("name478_probe (stored .gz names, tar / cpio member names) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; ACP {2}; python {3}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, [Drv098f]::GetACP(), ((& $Python --version 2>&1) -join ' '))
    Out ''
    $gz = 'data478.bin.gz'
    Unpack-Row 'GZ-BS-UNP' $gz ([ordered]@{ 'esc478.txt' = 'G' })
    Unpack-Row 'GZ-MIX-UNP' $gz ([ordered]@{ 'esc478.txt' = 'G' })
    Unpack-Row 'GZ-DEV-UNP' $gz ([ordered]@{ '_Con.txt_' = 'G' })
    Unpack-Row 'GZ-DOTDOT-UNP' $gz ([ordered]@{ 'data478.bin' = 'G' })
    Unpack-Row 'GZ-EMPTY-UNP' $gz ([ordered]@{ 'data478.bin' = 'G' })
    Unpack-Row 'GZ-PLAIN-UNP' $gz ([ordered]@{ 'plain478.txt' = 'G' })
    Unpack-Row 'GZ-NONAME-UNP' $gz ([ordered]@{ 'data478.bin' = 'G' })
    $tarWant = [ordered]@{ 'a.txt' = 'A'; 'a.txt_hid' = 'H'; 't.txt_' = 'T'; '_CON' = 'C'; '_nul.txt' = 'N'; 'q_.txt' = 'Q'; 'd_/x.txt' = 'X' }
    Unpack-Row 'TAR-NAMES-UNP' 't.tar' $tarWant
    Unpack-Row 'TAR-LINK-UNP' 't.tar' ([ordered]@{ 'c_x.txt' = 'L'; 'b.txt' = 'L' })
    Unpack-Row 'CPIO-NAMES-UNP' 't.cpio' ([ordered]@{ 'a.txt' = 'A'; 'a.txt_hid' = 'H'; 't.txt_' = 'T' })
    Unpack-Row 'GZ-DOTARC-UNP' '..gz' ([ordered]@{ '_' = 'G' })
    $deepAux = ((@('_aux') * 62) -join '/') + '/f.txt'
    $deepAbc = ((@('abc') * 62) -join '/') + '/f.txt'
    Unpack-Row 'DEEP-AUX-UNP' 't.tar' ([ordered]@{ 'ok.txt' = 'O'; $deepAux = 'D' })
    Copy-Row 'GZ-BS-COPY' $gz ([ordered]@{ 'esc478.txt' = 'G' })
    Copy-Row 'TAR-NAMES-COPY' 't.tar' $tarWant
    Copy-Row 'DEEP-AUX-COPY' 't.tar' ([ordered]@{ 'ok.txt' = 'O' }) '(206)|_aux\_aux'
    Copy-Row 'DEEP-ABC-COPY' 't.tar' ([ordered]@{ 'ok.txt' = 'O'; $deepAbc = 'D' })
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
