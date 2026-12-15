<#
.SYNOPSIS
    Feature 499: an NRG (Nero) image's audio tracks are listed under their CD-Text titles made UTF-8 and
    safe - before, "NN <title>" was listed with the title's bytes as stored (a backslash, a colon, a
    Latin-1 byte that is no UTF-8).

.DESCRIPTION
    Images built by img499.py (two audio tracks, CUEX / DAOX / CDTX / SINF / END!, the CD-Text titles
    of feature 331's CDTX layout):
      plain   control       "01 One", "02 Two"
      bslash  ..\..\X, a:b|c              -> "01 .._.._X", "02 a_b_c"
      latin1  Caf<E9>, na<EF>ve.          -> "01 Caf\u00E9", "02 na\u00EFve_"
      utf8    Caf<C3 A9> (valid UTF-8), x -> "01 Caf\u00E9" (kept), "02 x"
      empty   "", con                     -> "02 con", "Audio Track 01" (sorted by name)
      cp1252  Don<92>t, <93>x<94>         -> "01 Don\u2019t", "02 \u201Cx\u201D" (review 1: 0x80..0x9F as
                                             windows-1252, not ISO 8859-1's invisible C1 controls)
    Each row starts the program with the image in the left panel (-l) and checks it opened (Change
    Directory shows the image), then for each of the two tracks: Home, Down (the first track) or End (the
    last), Copy (727) - the copy question names the focused file; the probe answers it and the box
    "Audio tracks cannot be extracted" (nothing is written). PASS = both questions name the expected
    listed names. The question's text is shown escaped (\uXXXX for every non-ASCII character).
    Every row also fails on a program exit, a bug report, a fatal window, or a main window that does not
    answer (End-Row).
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
$Root = $TempRoot + '\tc499'
$StartDir = $Root + '\start'

# the copy question of the focused item (after the keys $Keys); its text, escaped
function Copy-Focused([int]$Id, [int[]]$Keys) {
    foreach ($k in $Keys) { Key $Id $k }
    Start-Sleep -Milliseconds 500
    Post-Cmd (Get-Main $Id) 727
    return (Msgs (Serve $Id 30 @(1, 6)))
}

# $First / $Last = the escaped listed names the copy questions of the first / last track must hold
function Nrg-Row([string]$Case, [string]$Nrg, [string]$First, [string]$Last) {
    if (-not (Want $Case)) { return }
    if (-not [IO.File]::Exists($Nrg)) { Row $Case 'RUN' 'NOT DRIVEN' ('no image ' + $Nrg); return }
    $d = $Root + '\' + $Case; NewDir $d
    $img = $d + '\' + [IO.Path]::GetFileName($Nrg); [IO.File]::Copy($Nrg, $LP + $img)
    $id = 0; $before = Reports
    try {
        if (-not $img.StartsWith($Root + '\')) { throw ('path outside the fixture: ' + $img) }
        $id = Start-Tc $img
        $openMsgs = Msgs (Serve $id 10)
        $loc = Get-Loc $id
        $opened = $loc.StartsWith($img, [StringComparison]::OrdinalIgnoreCase)
        $m1 = '<not copied>'; $m2 = '<not copied>'
        if ($opened) {
            $m1 = Copy-Focused $id @(0x24, 0x28)
            $m2 = Copy-Focused $id @(0x23)
        }
        $fatal = Fatal-Win $id
        End-Row $Case $id $fatal $before; $id = 0
        # the window texts are escaped (WinDesc: \uXXXX for every non-ASCII character), as the expected names
        $q1 = ('"{0}"' -f $First); $q2 = ('"{0}"' -f $Last)
        $ok1 = $m1.Contains($q1) -and ($m1 -match 'Audio tracks cannot be extracted')
        $ok2 = $m2.Contains($q2) -and ($m2 -match 'Audio tracks cannot be extracted')
        $ok = $opened -and $ok1 -and $ok2 -and (-not $fatal)
        Row $Case 'RUN' (V $ok) ('opened: {0} (panel {1}); first {2} named: {3}; last {4} named: {5}; at the open: {6}; fatal: {7}; first copy: {8}; last copy: {9}' -f $opened, (Tail $loc 60), $q1, $ok1, $q2, $ok2, (Tail $openMsgs 200), (Tail ([string]$fatal) 200), (Tail $m1 300), (Tail $m2 300))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $null $before } }
}

$backup = Join-Path $env:TEMP 'tc499_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    Out ("nrg499_probe (feature 499) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed)
    Out ''

    $s = $Root + '\seeds'; NewDir $s
    $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    $made = @()
    foreach ($k in @('plain', 'bslash', 'latin1', 'utf8', 'empty', 'cp1252')) { $made += (& python -I (Join-Path $Here 'img499.py') $k "$s\$k.nrg" 2>&1 | ForEach-Object { "$_" }) }
    $ErrorActionPreference = $old
    Out ('img499: ' + ($made -join '; '))
    Nrg-Row 'L-PLAIN' "$s\plain.nrg" '01 One' '02 Two'
    Nrg-Row 'L-BSLASH' "$s\bslash.nrg" '01 .._.._X' '02 a_b_c'
    Nrg-Row 'L-LATIN1' "$s\latin1.nrg" '01 Caf\u00E9' '02 na\u00EFve_'
    Nrg-Row 'L-UTF8' "$s\utf8.nrg" '01 Caf\u00E9' '02 x'
    Nrg-Row 'L-EMPTY' "$s\empty.nrg" '02 con' 'Audio Track 01'
    Nrg-Row 'L-CP1252' "$s\cp1252.nrg" '01 Don\u2019t' '02 \u201Cx\u201D'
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
