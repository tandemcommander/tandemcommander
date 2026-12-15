<#
.SYNOPSIS
    Feature 494 probe: Registry Editor - Enter on a subkey while the panel shows a key whose full
    path is longer than 259 characters must not write past the top-index cache (CTopIndexMem).

.DESCRIPTION
    Fixture (HKCU\Software\TcProbe494, created and removed by the probe):
      s\t\u                     the short chain (control)
      A\B\C\D  A = 200 x 'a', B = 130 x 'b', C = 130 x 'c', D = 'd'
               user part of A     = 239 characters (reachable by Change Directory: 243 bytes)
               user part of A\B   = 370 characters (pushed into the cache when entering C)
               user part of A\B\C = 501 characters (pushed when entering D; the panel's limit is 511)
    Each row starts the program on a disk folder, changes the left panel to the base key with
    Change Directory (862), then walks down with Home, Down, Enter (row 1 of a key is its only
    subkey: keys are listed before values, the "(Default)" value is always listed) and back up
    with Home, Enter (".." is row 0), and reads the panel's location from Change Directory.
      SHORT  base reg:\...\s, down t, u, back up twice: the panel is at the base, no fatal window
      DEEP   base reg:\...\A, down B, C, D, back up three times: the panel is at the base, no
             fatal window, the program ends cleanly (before the fix: Push copies 370 and 501
             characters into WCHAR Path[MAX_PATH] - TopIndexesCount is overwritten with 'b'
             characters and the next TopIndexes[TopIndexesCount++] writes far outside the object)
    MUST run through tools\run_on_hidden_desktop.ps1. The product's registry key is exported,
    restored and verified. Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Repo,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (-not $Repo) { $Repo = Join-Path $PSScriptRoot '..\..\..' }
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
$Root = $TempRoot + '\tc494'
$StartDir = $Root + '\start'
$FixKey = 'Software\TcProbe494'
$FsPrefix = 'reg:\HKEY_CURRENT_USER\' + $FixKey
$UserPrefix = '\HKEY_CURRENT_USER\' + $FixKey
$A = 'a' * 200
$B = 'b' * 130
$C = 'c' * 130
$D = 'd'

function New-Fixture {
    $hk = [Microsoft.Win32.Registry]::CurrentUser
    foreach ($k in @(($FixKey + '\s\t\u'), ($FixKey + '\' + $A + '\' + $B + '\' + $C + '\' + $D))) {
        $h = $hk.CreateSubKey($k); $h.Close()
    }
}
function Remove-Fixture {
    try { [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKeyTree($FixKey, $false) } catch { Out ('Fixture key: ' + $_.Exception.Message) }
}
function Same([string]$a, [string]$b) { return [string]::Equals($a.TrimEnd('\'), $b.TrimEnd('\'), [StringComparison]::OrdinalIgnoreCase) }
function Show([string]$s) { if ($null -eq $s) { return '<null>' }; return ('{0} ({1} bytes)' -f (Tail $s 60), (U8Len $s)) }
function PostKey([int]$Id, [int]$Vk) {
    $l = Get-LeftList $Id
    [void][Drv098f]::PostMessageW($l, 0x0100, [IntPtr]$Vk, [IntPtr]1)
    [void][Drv098f]::PostMessageW($l, 0x0101, [IntPtr]$Vk, [IntPtr]0xC0000001L)
}
# one step: keys posted, then the instance served until idle; $null or the fatal window / death
function Step([int]$Id, [int[]]$Keys) {
    foreach ($k in $Keys) { PostKey $Id $k; Start-Sleep -Milliseconds 150 }
    Start-Sleep -Milliseconds 400
    $r = Serve $Id 15
    if ($r.Died) { return 'the process died' }
    if ($r.Fatal) { return $r.Fatal }
    $f = Fatal-Win $Id
    if ($f) { return $f }
    $script:StepMsgs = $r.Messages.Count
    return $null
}

function Run-Case([string]$Case, [string]$Base, [int]$Down, [string]$Note) {
    if (-not (Want $Case)) { return }
    $id = 0; $before = Reports; $fatal = $null
    try {
        $id = Start-Tc $StartDir
        $okBase = Do-ChangeDir $id $Base
        $r0 = Serve $id 15
        $loc0 = Get-Loc $id
        if (-not (Same $loc0 $Base)) { Row $Case 'SETUP' 'FAIL' ('the panel is not at the base key: ' + (Show $loc0) + '; field held text ' + $okBase + '; windows: ' + (Msgs $r0)); return }
        $trail = @()
        for ($i = 1; $i -le $Down -and -not $fatal; $i++) {
            $e = Step $id @(0x24, 0x28, 0x0D)   # Home, Down, Enter: into the only subkey
            if ($e) { $fatal = ('down ' + $i + ': ' + $e) } else { $trail += ('down ' + $i + ' (' + $script:StepMsgs + ' msg)') }
        }
        for ($i = 1; $i -le $Down -and -not $fatal; $i++) {
            $e = Step $id @(0x24, 0x0D)         # Home, Enter: ".."
            if ($e) { $fatal = ('up ' + $i + ': ' + $e) } else { $trail += ('up ' + $i + ' (' + $script:StepMsgs + ' msg)') }
        }
        if ($fatal) { Row $Case 'RUN' 'FAIL' ($Note + '; done: ' + ($trail -join ', ') + '; FAILED AT ' + $fatal); return }
        $loc = Get-Loc $id
        Row $Case 'RUN' (V (Same $loc $Base)) ("{0}; done: {1}; location {2}; expected {3}" -f $Note, ($trail -join ', '), (Show $loc), (Show $Base))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { $f = $null; if ($fatal -and $fatal -notmatch 'died') { $f = Fatal-Win $id }; End-Row $Case $id $f $before } }
}

$backup = Join-Path $env:TEMP 'tc494_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Remove-Fixture
    New-Fixture
    Set-Config
    Out ("topindex494_probe (feature 494) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; user part of A {2}, A\B {3}, A\B\C {4}, A\B\C\D {5} characters" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, ($UserPrefix + '\' + $A).Length, ($UserPrefix + '\' + $A + '\' + $B).Length, ($UserPrefix + '\' + $A + '\' + $B + '\' + $C).Length, ($UserPrefix + '\' + $A + '\' + $B + '\' + $C + '\' + $D).Length)
    Out ''
    Run-Case 'SHORT' ($FsPrefix + '\s') 2 'control: every pushed path is short'
    Run-Case 'DEEP' ($FsPrefix + '\' + $A) 3 'pushed paths of 239, 370 and 501 characters'
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    Remove-Fixture
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; fixture key removed: {5}; registry restored+identical: {6}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), ($null -eq [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($FixKey)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
