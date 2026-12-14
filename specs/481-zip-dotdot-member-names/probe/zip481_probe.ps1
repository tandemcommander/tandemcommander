<#
.SYNOPSIS
    Feature 481 probe: the ZIP plug-in never writes outside the target folder for member names with
    "..", "." components, a trailing dot or a device name, and the cleaned names keep each member's
    identity when members are deleted or replaced.

.DESCRIPTION
    Fixtures (under %TEMP%\tc481p): mkdotdot481.py (-MkFix, next to this script) writes the archives
    into <row>\a\b\src; the target <row>\a\b\tgt starts empty. Two levels above tgt is <row>\a, so a
    member "../../x" written as stored lands in <row>\a\x - outside tgt and src.
      UNP-DOTDOT   Alt+F9 (851) on dotdot481.zip, target tgt -> tgt holds escape1.txt, escape2.txt,
                   x\escape3.txt, sub\a.txt, trail_, _CON, _con.txt, ok.txt with their data; nothing
                   outside tgt; no window
      COPY-DOTDOT  dotdot481.zip opened in the left panel, Select All (842), Copy (727) to tgt -> same
      UNP-PLAIN    Alt+F9 on plain481.zip (safe names only)  -> ok.txt, dir\inner.txt, Readme unchanged
      UNP-WINNAMES Alt+F9 on winnames481.zip (trail., CON, con.txt, ok.txt - no climbing member, so the old
                   plug-in reaches them; review 1 of 481) -> trail_, _CON, _con.txt, ok.txt with their data
      DEL-CON      del481.zip in the left panel, Home, Down (the member shown as _CON), Delete (729),
                   Yes -> the archive holds keep.txt only
      DEL-TWIN     twin481.zip (members "a." and "a_", both shown as a_), Home, Down, Delete, Yes ->
                   exactly one member left, the other one untouched
      ADD-OVER     add481.zip (members CON = "old", keep.txt) in the right panel; the left panel's
                   folder holds the file _CON = "new"; Home, Down, Copy (727), OK, Yes -> the archive
                   holds keep.txt and _CON = "new" (the member shown as _CON was replaced, never
                   duplicated)
    END rows: the instance answers, closes with exit code 0, no crash report, no stray window.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII. Built on specs\480-zip-unshrink-bounds\probe\zip480_probe.ps1.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$MkFix,
    [string]$Python = 'python',
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Lib
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $MkFix) { $MkFix = Join-Path $Here 'mkdotdot481.py' }
$MkFix = (Resolve-Path -LiteralPath $MkFix).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -eq $_ }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

if (-not $Lib) { $Lib = Join-Path $Here '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
. $Lib
$Root = $TempRoot + '\tc481p'
$StartDir = $Root + '\start'

function Files-Under([string]$Dir) {
    if (-not [IO.Directory]::Exists($LP + $Dir)) { return @() }
    $base = ($LP + $Dir + '\')
    return @([IO.Directory]::GetFiles($LP + $Dir, '*', [IO.SearchOption]::AllDirectories) | ForEach-Object { $_.Substring($base.Length).Replace('\', '/') } | Sort-Object)
}
function Outside([string]$RowDir) {
    return @(Files-Under $RowDir | Where-Object { -not $_.StartsWith('a/b/src/') -and -not $_.StartsWith('a/b/tgt/') })
}
# tgt against the wanted name -> data table (names with '/')
function Check-Tgt([string]$Tgt, [hashtable]$Want) {
    $files = @(Files-Under $Tgt)
    $names = @($Want.Keys | Sort-Object)
    $missing = @($names | Where-Object { $files -notcontains $_ })
    $extra = @($files | Where-Object { $names -notcontains $_ })
    $bad = @()
    foreach ($w in $names) {
        if ($files -notcontains $w) { continue }
        $t = [IO.File]::ReadAllText($LP + $Tgt + '\' + $w.Replace('/', '\'))
        if ($t -cne $Want[$w]) { $bad += $w }
    }
    $ok = -not ($missing.Count -or $extra.Count -or $bad.Count)
    $f = ('tgt: {0} file(s) of {1}' -f $files.Count, $names.Count)
    if ($missing.Count) { $f += ('; missing: ' + ($missing -join ', ')) }
    if ($extra.Count) { $f += ('; extra: ' + ($extra -join ', ')) }
    if ($bad.Count) { $f += ('; WRONG DATA: ' + ($bad -join ', ')) }
    if ($ok) { $f += '; data identical' }
    return @($ok, $f)
}
function Set-Field([IntPtr]$Dlg, [int]$CtlId, [string]$Text) {
    $f = Find-Ctl $Dlg $CtlId
    if ($f -eq [IntPtr]::Zero) { throw "field $CtlId not found" }
    [void][Drv098f]::SetText($f, $Text, 5000)
    if ([Drv098f]::GetText($f, 5000) -cne $Text) { throw "field $CtlId did not take the text" }
}
function Make-Fixture([string]$SrcDir) {
    $o = & $Python -I $MkFix make $SrcDir 2>&1
    if ($LASTEXITCODE -ne 0) { throw ('mkdotdot481 failed, exit ' + $LASTEXITCODE + ': ' + (($o | ForEach-Object { "$_" }) -join ' ')) }
}
# the archive's members as "name=data" strings, sorted (stored names, exactly)
function Members([string]$Arc) {
    $o = @(& $Python -I $MkFix list $Arc 2>&1)
    if ($LASTEXITCODE -ne 0) { throw ('listing failed, exit ' + $LASTEXITCODE + ': ' + (($o | ForEach-Object { "$_" }) -join ' ')) }
    return @($o | ForEach-Object { ("$_" -replace "`t", '=') } | Sort-Object)
}
function Boxes($Msgs) { return @($Msgs | Where-Object { $_ -notmatch "^\[#32770 '(Copy|Unpack|Delete|Confirm[^']*)'\]" }) }
# Start the instance with the left / right panel paths; waits for the main window
function Start-Pair([string]$Left, [string]$Right, [string]$Active = '1') {
    $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'T481', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $Right), '-p', $Active) -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    Start-Sleep -Milliseconds 2000
    return $p.Id
}
function Prepare([string]$Case) {
    $d = $Root + '\' + $Case
    $src = $d + '\a\b\src'; $tgt = $d + '\a\b\tgt'
    NewDir $src; NewDir $tgt; Make-Fixture $src
    if (-not $src.StartsWith($Root + '\') -or -not $tgt.StartsWith($Root + '\')) { throw ('path outside the fixture: ' + $tgt) }
    return @($d, $src, $tgt)
}

$DotDotWant = @{
    'escape1.txt' = 'escape1'; 'escape2.txt' = 'escape2'; 'x/escape3.txt' = 'escape3'; 'sub/a.txt' = 'sub-a';
    'trail_' = 'trail'; '_CON' = 'con'; '_con.txt' = 'con-txt'; 'ok.txt' = 'ok'
}
$PlainWant = @{ 'ok.txt' = 'ok'; 'dir/inner.txt' = 'inner'; 'Readme' = 'readme' }
$WinNamesWant = @{ 'trail_' = 'trail'; '_CON' = 'con'; '_con.txt' = 'con-txt'; 'ok.txt' = 'ok' }

function Unpack-Row([string]$Case, [string]$ArcName, [hashtable]$Want) {
    if (-not (Want $Case)) { return }
    try { $d, $src, $tgt = Prepare $Case }
    catch { Row $Case 'RUN' 'NOT DRIVEN' ('fixture: ' + $_.Exception.Message); return }
    Get-ChildItem -LiteralPath $src -Filter '*.zip' | Where-Object { $_.Name -ne $ArcName } | Remove-Item -Force
    $id = 0; $fatal = $null; $before = Reports
    try {
        $id = Start-Pair $src $StartDir
        Key $id 0x24; Key $id 0x23
        Start-Sleep -Milliseconds 500
        $dlg = Open-ByCmd $id 851 15
        if ($dlg -eq [IntPtr]::Zero) { throw 'Unpack (851) opened no window' }
        if ([Drv098f]::Txt($dlg) -ne 'Unpack') { throw ("851 opened '{0}', not the Unpack dialog" -f [Drv098f]::Txt($dlg)) }
        Start-Sleep -Milliseconds 400
        Set-Field $dlg 210 $tgt
        Click-Ok $dlg
        Start-Sleep -Milliseconds 800
        $r = Serve $id 120 @(1, 6)
        $fatal = $r.Fatal; if (-not $fatal) { $fatal = Fatal-Win $id }
        End-Row $Case $id $fatal $before; $id = 0
        $msgs = @($r.Messages); if ($fatal) { $msgs += ('FATAL ' + $fatal) }
        $c = Check-Tgt $tgt $Want
        $out = @(Outside $d)
        $boxes = Boxes $msgs
        $ok = $c[0] -and (-not $out.Count) -and (-not $r.TimedOut) -and ($boxes.Count -eq 0)
        $o = if ($out.Count) { 'WRITTEN OUTSIDE ' + ($out -join ', ') } else { 'none' }
        $w = if ($boxes.Count) { $boxes -join ' || ' } else { 'no window' }
        Row $Case 'RUN' (V $ok) ('{0}; outside tgt: {1}; {2}windows: {3}' -f $c[1], $o, $(if ($r.TimedOut) { 'TIMED OUT; ' } else { '' }), (Tail $w 300))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

function Copy-Row([string]$Case, [string]$ArcName, [hashtable]$Want) {
    if (-not (Want $Case)) { return }
    try { $d, $src, $tgt = Prepare $Case }
    catch { Row $Case 'RUN' 'NOT DRIVEN' ('fixture: ' + $_.Exception.Message); return }
    $arc = $src + '\' + $ArcName
    $id = 0; $fatal = $null; $before = Reports
    try {
        $id = Start-Pair $arc $tgt
        $openMsgs = Msgs (Serve $id 10)
        $loc = Get-Loc $id
        if (-not $loc.StartsWith($arc, [StringComparison]::OrdinalIgnoreCase)) { throw ('the archive did not open; panel at: ' + (Tail $loc 80) + '; at open: ' + (Tail $openMsgs 200)) }
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 800
        Post-Cmd (Get-Main $id) 727
        $r = Serve $id 120 @(1, 6)
        $fatal = $r.Fatal; if (-not $fatal) { $fatal = Fatal-Win $id }
        End-Row $Case $id $fatal $before; $id = 0
        $msgs = @($r.Messages); if ($openMsgs -ne 'no window') { $msgs += ('AT OPEN ' + $openMsgs) }
        if ($fatal) { $msgs += ('FATAL ' + $fatal) }
        $c = Check-Tgt $tgt $Want
        $out = @(Outside $d)
        $boxes = Boxes $msgs
        $ok = $c[0] -and (-not $out.Count) -and (-not $r.TimedOut) -and ($boxes.Count -eq 0)
        $o = if ($out.Count) { 'WRITTEN OUTSIDE ' + ($out -join ', ') } else { 'none' }
        $w = if ($boxes.Count) { $boxes -join ' || ' } else { 'no window' }
        Row $Case 'RUN' (V $ok) ('{0}; outside tgt: {1}; {2}windows: {3}' -f $c[1], $o, $(if ($r.TimedOut) { 'TIMED OUT; ' } else { '' }), (Tail $w 300))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

# Delete the first item after '..' of the archive in the left panel; $Check gets the members after
function Delete-Row([string]$Case, [string]$ArcName, [scriptblock]$Check) {
    if (-not (Want $Case)) { return }
    try { $d, $src, $tgt = Prepare $Case }
    catch { Row $Case 'RUN' 'NOT DRIVEN' ('fixture: ' + $_.Exception.Message); return }
    $arc = $src + '\' + $ArcName
    $id = 0; $fatal = $null; $before = Reports
    try {
        $membersBefore = Members $arc
        $id = Start-Pair $arc $tgt
        $openMsgs = Msgs (Serve $id 10)
        $loc = Get-Loc $id
        if (-not $loc.StartsWith($arc, [StringComparison]::OrdinalIgnoreCase)) { throw ('the archive did not open; panel at: ' + (Tail $loc 80)) }
        Key $id 0x24; Key $id 0x28
        Start-Sleep -Milliseconds 600
        Post-Cmd (Get-Main $id) 729
        Start-Sleep -Milliseconds 1000
        $r = Serve $id 60 @(1, 6)
        $fatal = $r.Fatal; if (-not $fatal) { $fatal = Fatal-Win $id }
        End-Row $Case $id $fatal $before; $id = 0
        $after = Members $arc
        $res = & $Check $membersBefore $after
        $out = @(Outside $d)
        $ok = $res[0] -and (-not $out.Count) -and (-not $r.TimedOut) -and (-not $fatal)
        Row $Case 'RUN' (V $ok) ('members before: {0}; after: {1}; {2}; outside: {3}; windows: {4}' -f ($membersBefore -join ' | '), ($after -join ' | '), $res[1], $(if ($out.Count) { $out -join ', ' } else { 'none' }), (Tail (Msgs $r) 300))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

function Add-Row([string]$Case) {
    if (-not (Want $Case)) { return }
    try { $d, $src, $tgt = Prepare $Case }
    catch { Row $Case 'RUN' 'NOT DRIVEN' ('fixture: ' + $_.Exception.Message); return }
    $arc = $src + '\add481.zip'
    $id = 0; $fatal = $null; $before = Reports
    try {
        WriteFile ($tgt + '\_CON') 'new'
        $membersBefore = Members $arc
        $id = Start-Pair $tgt $arc
        $openMsgs = Msgs (Serve $id 10)
        Key $id 0x24; Key $id 0x28
        Start-Sleep -Milliseconds 600
        Post-Cmd (Get-Main $id) 727
        Start-Sleep -Milliseconds 1000
        $r = Serve $id 60 @(1, 6)
        $fatal = $r.Fatal; if (-not $fatal) { $fatal = Fatal-Win $id }
        End-Row $Case $id $fatal $before; $id = 0
        $after = Members $arc
        $want = @('_CON=new', 'keep.txt=keep') | Sort-Object
        $ok = (($after -join '|') -ceq ($want -join '|'))
        $out = @(Outside $d)
        $ok = $ok -and (-not $out.Count) -and (-not $r.TimedOut) -and (-not $fatal)
        Row $Case 'RUN' (V $ok) ('members before: {0}; after: {1}; wanted: {2}; outside: {3}; windows: {4}' -f ($membersBefore -join ' | '), ($after -join ' | '), ($want -join ' | '), $(if ($out.Count) { $out -join ', ' } else { 'none' }), (Tail (Msgs $r) 400))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

$backup = Join-Path $env:TEMP 'tc481_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    Out ("zip481_probe (ZIP member names with .., ., trailing dot, device names) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; ACP {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, [Drv098f]::GetACP())
    Out ''
    Unpack-Row 'UNP-DOTDOT' 'dotdot481.zip' $DotDotWant
    Copy-Row 'COPY-DOTDOT' 'dotdot481.zip' $DotDotWant
    Unpack-Row 'UNP-PLAIN' 'plain481.zip' $PlainWant
    Unpack-Row 'UNP-WINNAMES' 'winnames481.zip' $WinNamesWant
    Delete-Row 'DEL-CON' 'del481.zip' {
        param($b, $a)
        $ok = (($a -join '|') -ceq 'keep.txt=keep')
        return @($ok, 'wanted: keep.txt=keep')
    }
    Delete-Row 'DEL-TWIN' 'twin481.zip' {
        param($b, $a)
        $a = @($a)   # one member comes back as a plain string
        $ok = ($a.Count -eq 1) -and (($a[0] -ceq 'a.=dot') -or ($a[0] -ceq 'a_=underscore'))
        return @($ok, 'wanted: exactly one of a.=dot / a_=underscore')
    }
    Add-Row 'ADD-OVER'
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
