<#
.SYNOPSIS
    Probe of the backlog item uncab-a-member-named-with-dotdot-is-extracted-outside-target: the UnCAB plug-in
    makes every member name safe (SalArcCleanItemPath, at listing and again before extraction), so nothing is
    written outside the target folder or into an NTFS stream, and it refuses a cabinet whose header names its
    next cabinet or disk otherwise than as a plain file name.

.DESCRIPTION
    Fixture per row (under the probe's %TEMP% folder): <row>\a\b\src\<cabinet> made by mkcab479.py (next to
    this script), an empty target <row>\a\b\tgt. Any file written under <row> outside src and tgt is an escape
    and fails the row (the fixture's own <row>\a\b\evil.cab of the NEXT rows excepted).
    Unpack rows: the left panel shows src, Home, Down focuses the (first) cabinet, Alt+F9 (851) opens the Unpack
    dialog, the path field (210) is set to tgt by WM_SETTEXT, the mask stays "*.*", OK, every box answered
    OK / Yes. Copy rows: the program starts with the cabinet open in the left panel and tgt in the right one;
    Select All (842), Copy (727), boxes OK. A row passes when tgt holds exactly the wanted files with their
    contents ("<stored name>"), no NTFS stream, nothing outside, and the windows are as wanted.
      DOTDOT-UNP / -COPY  ..\..\esc.txt, sub\..\..\up.txt, c.txt  -> esc.txt, sub\up.txt, c.txt; no window
      STREAM-UNP / -COPY  a.txt, a.txt:s, c.txt                   -> a.txt, a.txt_s, c.txt; no window
      DRIVE-UNP           C:\drv.txt, \root.txt, c.txt            -> drv.txt, root.txt, c.txt; no window
      DEV-UNP             CON, x\nul.txt, t.txt., c.txt           -> _CON, x\_nul.txt, t.txt_, c.txt; no window
      NEXTOK-UNP          first.cab (c.txt) -> next "second.cab" (s.txt), a valid set: both files, no window
      NEXT-UNP            first.cab (c.txt) -> next "..\evil.cab" (evil.txt, a valid second cabinet lying in
                          src\..): nothing extracted, one box naming the next volume
      NEXTDISK-UNP        first.cab -> next "second.cab", disk "..\D2": nothing extracted, the box
      NEXT-OPEN           first.cab of NEXT opened by the command line: the box, the panel stays outside
      NEXTOK-OPEN         first.cab of NEXTOK opened: no window, the panel inside the cabinet
      MAKECAB-UNP         a real set made by makecab.exe (default disk labels): both files, no window
      MKNODISK-UNP / -OPEN the same set with an empty disk label (review 1): both files / inside, no window
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII. Built on specs\478-gz-stored-name-escape\probe\name478_probe.ps1.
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
$Root = $TempRoot + '\tccab479'
$StartDir = $Root + '\start'
$MkFix = Join-Path $Here 'mkcab479.py'
# the words every refusal box of an unsafe next-cabinet name holds (IDS_UNSAFENEXTCAB)
$NextBox = 'next volume'

function Files-Under([string]$Dir) {
    if (-not [IO.Directory]::Exists($LP + $Dir)) { return @() }
    $base = ($LP + $Dir + '\')
    return @([IO.Directory]::GetFiles($LP + $Dir, '*', [IO.SearchOption]::AllDirectories) | ForEach-Object { $_.Substring($base.Length).Replace('\', '/') } | Sort-Object)
}
# files under the row folder that are neither the fixture (src, a/b/evil.cab) nor in the target (tgt): escapes
function Outside([string]$RowDir) {
    return @(Files-Under $RowDir | Where-Object { -not $_.StartsWith('a/b/src/') -and -not $_.StartsWith('a/b/tgt/') -and $_ -ne 'a/b/evil.cab' })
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
    if ($files.Count) { $f += (' (' + ((@($files | ForEach-Object { Esc $_ })) -join ', ') + ')') }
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
function Make-Fixture([string]$Case, [string]$Src, [string]$Arc) {
    if ($Case -eq 'makecab') { return (Make-MakecabSet $Src $null) }
    if ($Case -eq 'makecab-nodisk') { return (Make-MakecabSet $Src '') }
    $o = & $Python -I $MkFix $Case $Src 2>&1
    if ($LASTEXITCODE -ne 0 -or -not [IO.File]::Exists($LP + $Arc)) { throw ('cabinet not made, exit ' + $LASTEXITCODE + ': ' + (($o | ForEach-Object { "$_" }) -join ' ')) }
    return (($o | ForEach-Object { "$_" }) -join '; ')
}
# a real cabinet set made by Windows' makecab.exe (no compression): set1.cab holds c.txt (40000 x 'C') and
# the start of s.txt (40000 x 'S'), which continues into set2.cab / set3.cab - the control of a working set.
# $Label $null = makecab's default disk labels ("Disk 1", ...); '' = an empty DiskLabelTemplate: the headers
# store empty next-disk names (review 1 of 479: such a valid set was refused)
function Make-MakecabSet([string]$Src, $Label) {
    $w = [IO.Path]::GetDirectoryName($Src) + '\mk'
    NewDir $w
    [IO.File]::WriteAllText($w + '\c.txt', ('C' * 40000))
    [IO.File]::WriteAllText($w + '\s.txt', ('S' * 40000))
    $ddf = @('.Set CabinetNameTemplate=set*.cab', ('.Set DiskDirectoryTemplate=' + $Src), '.Set Compress=off', '.Set Cabinet=on',
        '.Set MaxDiskSize=51200', '.Set InfFileName=nul', '.Set RptFileName=nul')
    if ($null -ne $Label) { $ddf += ('.Set DiskLabelTemplate=' + $Label) }
    $ddf += @(($w + '\c.txt'), ($w + '\s.txt'))
    [IO.File]::WriteAllLines($w + '\d.ddf', [string[]]$ddf)
    Push-Location $w
    try { $o = & makecab.exe /F d.ddf 2>&1 } finally { Pop-Location }
    [IO.Directory]::Delete($w, $true)
    if (-not [IO.File]::Exists($Src + '\set1.cab')) { throw ('makecab made no set1.cab: ' + (($o | ForEach-Object { "$_" }) -join ' ')) }
    return ('makecab: ' + ((@([IO.Directory]::GetFiles($Src) | ForEach-Object { [IO.Path]::GetFileName($_) })) -join ', '))
}
# $Box: '' = no window wanted; else exactly one window holding these words
function Windows-Ok([string]$Msgs, [string]$Box) {
    if (-not $Box) { return ($Msgs -eq 'no window') }
    return ($Msgs -ne 'no window') -and (-not $Msgs.Contains(' || ')) -and $Msgs.Contains($Box)
}
function Verdict([string]$Case, [string]$RowDir, [string]$Tgt, $Want, [string]$Msgs, [string]$Fatal, [string]$Box, [string]$Extra) {
    $c = Check-Tgt $Tgt $Want
    $out = @(Outside $RowDir)
    $winOk = Windows-Ok $Msgs $Box
    $ok = $c[0] -and (-not $Fatal) -and (-not $out.Count) -and $winOk
    $o = if ($out.Count) { 'ESCAPED ' + ((@($out | ForEach-Object { Esc $_ })) -join ', ') } else { 'none' }
    $w = if ($Box) { "one box with '$Box'" } else { 'none' }
    Row $Case 'RUN' (V $ok) ('{0}; outside tgt: {1}; {2}windows (want {3}): {4}' -f $c[1], $o, $Extra, $w, (Tail $Msgs 300))
}
function New-Fixture([string]$Case, [string]$Fix, [string]$ArcName) {
    $d = $Root + '\' + $Case
    $src = $d + '\a\b\src'; $tgt = $d + '\a\b\tgt'; $arc = $src + '\' + $ArcName
    NewDir $src; NewDir $tgt
    if (-not $arc.StartsWith($Root + '\') -or -not $tgt.StartsWith($Root + '\')) { throw ('path outside the fixture: ' + $tgt) }
    $made = Make-Fixture $Fix $src $arc
    return @($d, $src, $tgt, $arc, $made)
}

# Unpack (Alt+F9) of the whole cabinet into tgt
function Unpack-Row([string]$Case, [string]$Fix, [string]$ArcName, $Want, [string]$Box) {
    if (-not (Want $Case)) { return }
    try { $f = New-Fixture $Case $Fix $ArcName; $d = $f[0]; $src = $f[1]; $tgt = $f[2] }
    catch { Row $Case 'RUN' 'NOT DRIVEN' ('fixture: ' + $_.Exception.Message); return }
    $id = 0; $fatal = $null; $before = Reports
    try {
        $id = Start-Tc $src
        Key $id 0x24; Key $id 0x28   # Home, Down: the first file (the first volume of a set), after ".."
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
        Verdict $Case $d $tgt $Want $msgs $fatal $Box ''
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

# the program started with the cabinet in the left panel and tgt in the right one; @(id, messages at open, location)
function Start-Open([string]$Arc, [string]$Tgt) {
    $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'TCAB479', '-l', ('"{0}"' -f $Arc), '-r', ('"{0}"' -f $Tgt), '-p', '1') -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p; $id = $p.Id
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $id) -and (Get-Main $id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    Start-Sleep -Milliseconds 2000
    $openMsgs = Msgs (Serve $id 10)
    $loc = Get-Loc $id
    return @($id, $openMsgs, $loc)
}

# Select All + Copy (F5) from the opened cabinet to tgt
function Copy-Row([string]$Case, [string]$Fix, [string]$ArcName, $Want) {
    if (-not (Want $Case)) { return }
    try { $f = New-Fixture $Case $Fix $ArcName; $d = $f[0]; $tgt = $f[2]; $arc = $f[3] }
    catch { Row $Case 'RUN' 'NOT DRIVEN' ('fixture: ' + $_.Exception.Message); return }
    $id = 0; $before = Reports
    try {
        $o = Start-Open $arc $tgt; $id = $o[0]; $openMsgs = $o[1]; $loc = $o[2]
        if (-not $loc.StartsWith($arc, [StringComparison]::OrdinalIgnoreCase)) { throw ('the cabinet did not open; panel at: ' + (Tail $loc 80) + '; at open: ' + (Tail $openMsgs 200)) }
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 800
        Post-Cmd (Get-Main $id) 727
        $r = Serve $id 60 @(1, 6)
        # the Copy dialog itself is the expected window; any other one is a finding
        $other = @($r.Messages | Where-Object { -not ($_ -match "^\[#32770 'Copy'\]") })
        $msgs = if ($other.Count) { $other -join ' || ' } else { 'no window' }
        End-Row $Case $id $null $before; $id = 0
        if ($openMsgs -ne 'no window') { $msgs = 'AT OPEN ' + $openMsgs + ' || ' + $msgs }
        Verdict $Case $d $tgt $Want ($msgs -replace '^(.*) \|\| no window$', '$1') $null '' ''
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $null $before } }
}

# the cabinet opened by the command line: $Inside = the panel must be inside it; $Box as in Windows-Ok
function Open-Row([string]$Case, [string]$Fix, [string]$ArcName, [switch]$Inside, [string]$Box) {
    if (-not (Want $Case)) { return }
    try { $f = New-Fixture $Case $Fix $ArcName; $d = $f[0]; $tgt = $f[2]; $arc = $f[3] }
    catch { Row $Case 'RUN' 'NOT DRIVEN' ('fixture: ' + $_.Exception.Message); return }
    $id = 0; $before = Reports
    try {
        $o = Start-Open $arc $tgt; $id = $o[0]; $openMsgs = $o[1]; $loc = $o[2]
        End-Row $Case $id $null $before; $id = 0
        $in = $loc.TrimEnd('\').StartsWith($arc, [StringComparison]::OrdinalIgnoreCase)
        $winOk = Windows-Ok $openMsgs $Box
        $out = @(Outside $d)
        $ok = ($in -eq [bool]$Inside) -and $winOk -and (-not $out.Count)
        $w = if ($Box) { "one box with '$Box'" } else { 'none' }
        Row $Case 'RUN' (V $ok) ('panel at: {0} (inside the cabinet: {1}, want {2}); outside: {3}; windows (want {4}): {5}' -f (Tail $loc 90), $in, [bool]$Inside, $out.Count, $w, (Tail $openMsgs 300))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $null $before } }
}

$backup = Join-Path $env:TEMP 'tc479_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    Out ("cab479_probe (UnCAB member and next-cabinet names) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; ACP {2}; python {3}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, [Drv098f]::GetACP(), ((& $Python --version 2>&1) -join ' '))
    Out ''
    $dotdot = [ordered]@{ 'esc.txt' = '<..\..\esc.txt>'; 'sub/up.txt' = '<sub\..\..\up.txt>'; 'c.txt' = '<c.txt>' }
    $stream = [ordered]@{ 'a.txt' = '<a.txt>'; 'a.txt_s' = '<a.txt:s>'; 'c.txt' = '<c.txt>' }
    Unpack-Row 'DOTDOT-UNP' 'dotdot' 'dotdot.cab' $dotdot ''
    Unpack-Row 'STREAM-UNP' 'stream' 'stream.cab' $stream ''
    Unpack-Row 'DRIVE-UNP' 'drive' 'drive.cab' ([ordered]@{ 'drv.txt' = '<C:\drv.txt>'; 'root.txt' = '<\root.txt>'; 'c.txt' = '<c.txt>' }) ''
    Unpack-Row 'DEV-UNP' 'dev' 'dev.cab' ([ordered]@{ '_CON' = '<CON>'; 'x/_nul.txt' = '<x\nul.txt>'; 't.txt_' = '<t.txt.>'; 'c.txt' = '<c.txt>' }) ''
    Unpack-Row 'NEXTOK-UNP' 'nextok' 'first.cab' ([ordered]@{ 'c.txt' = '<c.txt>'; 's.txt' = '<s.txt>' }) ''
    Unpack-Row 'MAKECAB-UNP' 'makecab' 'set1.cab' ([ordered]@{ 'c.txt' = ('C' * 40000); 's.txt' = ('S' * 40000) }) ''
    Unpack-Row 'MKNODISK-UNP' 'makecab-nodisk' 'set1.cab' ([ordered]@{ 'c.txt' = ('C' * 40000); 's.txt' = ('S' * 40000) }) ''
    Unpack-Row 'NEXT-UNP' 'next' 'first.cab' ([ordered]@{}) $NextBox
    Unpack-Row 'NEXTDISK-UNP' 'nextdisk' 'first.cab' ([ordered]@{}) $NextBox
    Copy-Row 'DOTDOT-COPY' 'dotdot' 'dotdot.cab' $dotdot
    Copy-Row 'STREAM-COPY' 'stream' 'stream.cab' $stream
    Open-Row 'NEXT-OPEN' 'next' 'first.cab' -Box $NextBox
    Open-Row 'NEXTOK-OPEN' 'nextok' 'first.cab' -Inside
    Open-Row 'MKNODISK-OPEN' 'makecab-nodisk' 'set1.cab' -Inside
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
