<#
.SYNOPSIS
    Feature 482 probe: F3 on DBF files whose fields do not fit their record, and on well-formed ones.

.DESCRIPTION
    Fixtures from make_dbf.py (beside this script), each in its own folder under %TEMP%\tc482 (the
    memo control with its .dbt). One program instance per file: the left panel shows the folder, Home +
    Down focus the .dbf, View (F3, command 742) opens it.

      BAD-<name>  a crafted file: PASS when the viewer did not open it as a DBF - its Properties
                  dialog lists no "Header size" / "Record size" (the DBF reader refused it and the
                  viewer's CSV reader showed it as text, as for every file that is not a DBF), or a
                  box appeared; FAIL when it was opened as a DBF (a record the viewer reads past)
      OK-<name>   a well-formed file: PASS when it opens as a DBF (Properties lists the record size)
                  and no message box appears
      END         each instance ends with exit code 0, no stray window, no bug report

    MUST run through tools\run_on_hidden_desktop.ps1; refuses while tandemcommander.exe runs; the
    product's registry key is exported, restored and SHA-256-verified; the fixture is deleted.
    Exit code = FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII. Style of specs\130-plugin-mixed-templates\probe\plugmix_probe.ps1.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$OutFile,
    [string[]]$Only
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('NOT RUN: tandemcommander.exe already runs: ' + (($others | ForEach-Object { '' + $_.Id + ' ' + $_.Path }) -join '; ')); exit 3 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')

$Root = $TempRoot + '\tc482'
$StartDir = $Root + '\start'
$Crafted = @('char_past_record', 'foxpro_char_64k', 'date_short', 'foxpro_cur_short', 'record_size_0',
             'header_short', 'dbase7_char_past_record', 'dbase7_header_short', 'dbase2_char_past_record')
$Valid = @('ok_dbase2', 'ok_dbase3', 'ok_dbase7', 'ok_memo')

function Sync([int]$Id) { [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000) }
function Kid([IntPtr]$Dlg, [int]$CtlId) { return @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId }) | Select-Object -First 1 }
function Start-P([string]$Left) {
    $a = @('-t', 'T482', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $StartDir), '-p', '1')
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
function End-P([string]$Case, [int]$Id, $Before) { End-Row $Case $Id (Fatal-Win $Id) $Before }
# the text of a core message box (control 2477) among the new windows, or $null
function Find-Box([int]$Id, $Known) {
    foreach ($h in @(Get-Tops $Id | Where-Object { $Known -notcontains $_ -and [Drv098f]::Cls($_) -eq '#32770' })) {
        $st = Kid $h 2477
        if ($st) { return [pscustomobject]@{ Win = $h; Text = [Drv098f]::GetText($st, 5000) } }
    }
    return $null
}

function Make-Fixture {
    NewDir $StartDir
    $fx = $Root + '\fx'
    NewDir $fx
    $py = & python (Join-Path $PSScriptRoot 'make_dbf.py') $fx 2>&1
    if ($LASTEXITCODE -ne 0) { throw ('make_dbf.py failed: ' + ($py -join ' ')) }
    foreach ($n in @($Crafted + $Valid)) {
        NewDir ($Root + '\' + $n)
        foreach ($f in @(Get-ChildItem -LiteralPath $fx -Filter ($n + '.*'))) { [IO.File]::Move($f.FullName, ($Root + '\' + $n + '\' + $f.Name)) }
    }
    return ('{0} folders under {1}' -f ($Crafted.Count + $Valid.Count), $Root)
}

# The viewer's Properties dialog (CM_PROPERTIES 10003 to the viewer window; text in control 12201):
# a file the DBF reader opened lists "Header size" and "Record size"; a file it refused is opened by the
# viewer's CSV reader (CDatabase::Open falls back to CSV for every file that is not a DBF) and lists
# neither. Returns the text, or $null when no dialog appeared.
function Get-Props([int]$Id, [IntPtr]$Viewer) {
    $known = Get-Tops $Id
    [void][Drv098f]::PostMessageW($Viewer, 0x0111, [IntPtr]10003, [IntPtr]::Zero)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 10) {
        foreach ($h in @(Get-Tops $Id | Where-Object { $known -notcontains $_ -and [Drv098f]::Cls($_) -eq '#32770' })) {
            $e = Kid $h 12201
            if ($e) {
                Start-Sleep -Milliseconds 500
                $t = [Drv098f]::GetText($e, 5000)
                Press $h @(1, 2)
                return $t
            }
        }
        Start-Sleep -Milliseconds 200
    }
    return $null
}

function Row-View([string]$Name, [bool]$Bad) {
    $case = $(if ($Bad) { 'BAD-' } else { 'OK-' }) + $Name
    if (-not (Want $case)) { return }
    $before = Reports; $id = 0
    try {
        $id = Start-P ($Root + '\' + $Name)
        Key $id 0x24; Key $id 0x28                                   # Home: "..", Down: the .dbf
        $known = Get-Tops $id
        Post-Cmd (Get-Main $id) 742                                  # CM_VIEW (F3)
        $box = $null; $viewer = [IntPtr]::Zero
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 8 -and (Test-Alive $id) -and -not $box) {
            $box = Find-Box $id $known
            if ($viewer -eq [IntPtr]::Zero) { $viewer = @(Get-Tops $id | Where-Object { $known -notcontains $_ -and [Drv098f]::Cls($_) -like 'DBVIEWER*' }) | Select-Object -First 1; if (-not $viewer) { $viewer = [IntPtr]::Zero } }
            if ($viewer -ne [IntPtr]::Zero -and $sw.Elapsed.TotalSeconds -gt 3) { break }
            Start-Sleep -Milliseconds 250
        }
        if (-not (Test-Alive $id)) { Row $case 'VIEW' 'FAIL' 'the program ended after F3'; return }
        if ($box) { $bt = $box.Text; Press $box.Win @(1, 2); Start-Sleep -Milliseconds 600 } else { $bt = $null }
        $props = $null
        if ($viewer -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($viewer)) { $props = Get-Props $id $viewer }
        $asDbf = ($null -ne $props) -and $props.Contains('Record size') -and $props.Contains('Header size')
        $facts = "box: {0}; viewer window: {1}; Properties: {2}" -f $(if ($bt) { "'" + (Esc $bt) + "'" } else { 'none' }),
            $(if ($viewer -ne [IntPtr]::Zero) { 'yes' } else { 'no' }),
            $(if ($null -eq $props) { 'no dialog' } else { "'" + (Tail ($props -replace "`r`n", ' | ') 400) + "'" })
        if ($Bad) {
            # refused by the DBF reader: not shown as a DBF (shown as text by the CSV reader, or a box)
            Row $case 'VIEW' (V (-not $asDbf -and ($null -ne $props -or $bt))) ('expected: not opened as a DBF; ' + $facts)
        }
        else {
            Row $case 'VIEW' (V ($asDbf -and -not $bt)) ('expected: opened as a DBF, no box; ' + $facts)
        }
        foreach ($h in @(Get-Tops $id | Where-Object { $known -notcontains $_ })) { [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 600 }
        Start-Sleep -Milliseconds 800
    }
    catch { Row $case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-P $case $id $before } }
}
function Press([IntPtr]$Box, [int[]]$Ids) {
    foreach ($w in $Ids) { $b = Buttons $Box | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $w } | Select-Object -First 1; if ($b) { Click $b; Start-Sleep -Milliseconds 600; return } }
    Close-Win $Box; Start-Sleep -Milliseconds 600
}

# ---- main ---------------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc482_backup.reg'
$existed = Backup-Reg $backup
$regHash = $(if ($existed) { (Get-FileHash -LiteralPath $backup).Hash } else { '(no key)' })
$restored = $false; $nf = 0
try {
    $fx = Make-Fixture
    Set-Config
    Out 'dbv482_probe (feature 482)'
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; desktop '{1}'; registry key existed {2}; export SHA-256 {3}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), [DeskLib098]::Name(), $existed, $regHash)
    Out ("Fixture : {0}" -f $fx)
    Out ''
    foreach ($n in $Crafted) { Row-View $n $true }
    foreach ($n in $Valid) { Row-View $n $false }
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
