# Feature 454 extra test phase: the icon reader against refreshes (the crash the model walk met once).
#
# The walk crashed once (seed 1 det, step 272: an outside delete in a tree, the snooper's refresh):
# TRACE_C "Index is out of range (index = 0, Count = 0)" in IconThreadThreadFBody (fileswn1.cpp, the
# icon-overlay item read) while the panel thread waited in SleepIconCacheThread at the start of
# ChangePathToDisk inside RefreshDirectory. Suspected: the reader leaves ICSleepSection around
# IsCloudSyncRootPath (feature 059) and re-enters it without asking ICSleep - a SleepIconCacheThread
# that came in between returns at once (ICSleep = ICWorking) and the panel then replaces Files/Dirs
# while the reader still works on them.
#
# The test: a folder with -Files files (400) and 30 subfolders shown in the panel (-View tree|detailed);
# -Count refreshes are posted at random intervals (0-300 ms), every 10th after an outside create +
# delete. -Slow sets TC_PROBE_SLOW_SYNCROOT_QUERY (a Debug seam: the reader sleeps 250 ms in that
# window, as on a share that answers late). Pass: the process lives, no fatal box, no new bug report.
# Run it without -Slow as the control.
#
# MUST run through tools\run_on_hidden_desktop.ps1. Registry backed up and restored + verified. ASCII.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$OutDir = '',
    [ValidateSet('tree', 'detailed')][string]$View = 'tree',
    [int]$Count = 300,
    [int]$Seed = 1,
    [int]$Files = 400,
    [switch]$Slow
)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$MyOut = $OutDir
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\454-panel-tree-view\probe\tree454_lib.ps1')
$OutDir = $MyOut
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'tc454r_out' }
if (-not [IO.Directory]::Exists($OutDir)) { [void][IO.Directory]::CreateDirectory($OutDir) }

$Base = $TempRoot + '\tc454r'
$Root = $Base + '\root'
$StartDir = $Base + '\right'
$CfgKey = "$RegKey\Settings\Configuration"
$CM_REFRESH = 740; $CM_TREE = 2970; $CM_DETAILED = 2972
$VK_RIGHT = 0x27

function Reset-Reg {
    & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
    if ($existed) { & cmd.exe /c "reg import `"$backup`" >nul 2>&1" }
    & cmd.exe /c "reg query `"$RegKey\Settings\Configuration`" >nul 2>&1 || (reg query `"$RegKey\0.1\Configuration`" >nul 2>&1 && reg copy `"$RegKey\0.1`" `"$RegKey\Settings`" /s /f >nul 2>&1)"
    Set-Config
    foreach ($v in @(@('Use Recycle Bin', 0), @('Tree Remember Expansion', 1), @('Panel Tabs', 1))) { & reg.exe add "$CfgKey" /v $v[0] /t REG_DWORD /d $v[1] /f | Out-Null }
    & cmd.exe /c "reg delete `"$RegKey\Settings\Left Panel`" /f >nul 2>&1"
}

$backup = Join-Path $env:TEMP 'tc454r_reg_backup.reg'
$existed = Backup-Reg $backup
Tl-Init
if ([IO.File]::Exists($TlRefuse)) { [IO.File]::Delete($TlRefuse) }
if ($Slow) { $env:TC_PROBE_SLOW_SYNCROOT_QUERY = '1' } else { Remove-Item Env:\TC_PROBE_SLOW_SYNCROOT_QUERY -ErrorAction SilentlyContinue }
$verdict = 'ERROR'; $detail = ''
$sw = [Diagnostics.Stopwatch]::StartNew()
$i = 0
try {
    Out (("Feature 454 icon reader race; exe {0}; view {1}; slow sync-root query {2}; {3} refreshes; seed {4}; {5}" -f $Exe, $View, [bool]$Slow, $Count, $Seed, (Get-Date -Format s)) + "; $Files files")
    Reset-Reg
    if ([IO.Directory]::Exists($LP + $Base)) { [IO.Directory]::Delete($LP + $Base, $true) }
    NewDir $StartDir; NewDir $Root
    $exts = @('.txt', '.ini', '.bat', '.log', '.cfg', '.xml', '.csv', '.md')
    for ($k = 0; $k -lt $Files; $k++) { WriteFile ("{0}\f{1:D5}{2}" -f $Root, $k, $exts[$k % $exts.Count]) 'x' }
    for ($k = 0; $k -lt 30; $k++) { NewDir ("{0}\d{1:D2}" -f $Root, $k); for ($m = 0; $m -lt 10; $m++) { WriteFile ("{0}\d{1:D2}\g{2}.txt" -f $Root, $k, $m) 'y' } }
    $before = @(Reports)
    $id = Start-Tc $Root
    Tl-PostCmd $id $(if ($View -eq 'tree') { $CM_TREE } else { $CM_DETAILED })
    $null = Tl-Settle $id 3
    if ($View -eq 'tree') { $d = Tl-Dump $id; foreach ($n in @('d00', 'd05', 'd10')) { if (Tl-FocusRow $id $d $n) { Tl-Keys $id $VK_RIGHT; $null = Tl-Settle $id 1; $d = Tl-Dump $id } } }
    $rng = New-Object System.Random $Seed
    $fatal = ''
    for ($i = 1; $i -le $Count; $i++) {
        if ($i % 10 -eq 0) { $f = "$Root\new$i.txt"; WriteFile $f 'n'; Start-Sleep -Milliseconds 20; [IO.File]::Delete($LP + $f) }
        Tl-PostCmd $id $CM_REFRESH
        Start-Sleep -Milliseconds ($rng.Next(300))
        if (-not (Test-Alive $id)) { $fatal = 'the process ended'; break }
        $bx = @(Tl-Boxes $id)
        $fb = @($bx | Where-Object { $_ -match $FatalRx })
        if ($fb.Count) { $fatal = $fb -join ' || '; $null = Tl-Boxes $id -Close; Start-Sleep -Milliseconds 1500; $null = Tl-Boxes $id -Close; break }
        if ($bx.Count) { $null = Tl-Boxes $id -Close }
    }
    if (-not $fatal -and -not (Tl-Settle $id 2)) { $fatal = 'HANG: a barrier was not handled in 30 s' }
    Start-Sleep -Milliseconds 1500
    foreach ($n in @((Reports) | Where-Object { $before -notcontains $_ })) { Copy-Item -LiteralPath (Join-Path $ReportDir $n) -Destination $OutDir -Force } # kept whole for the stacks
    $rep = @(Take-Reports $before)
    if ($fatal -or $rep.Count) { $verdict = 'FAIL'; $detail = ("after {0} refreshes: {1}; reports: {2}" -f $i, (($fatal -replace '\s+', ' ')), ($rep -join ' | ')) }
    else { $verdict = 'PASS'; $detail = "$Count refreshes, the process alive" }
    if (Test-Alive $id) { Stop-Tc $id }
}
catch { $detail = $_.Exception.Message + ' @ ' + $_.ScriptStackTrace }
finally {
    foreach ($p in @($Started)) { try { if ($p -is [int] -and $p -gt 0 -and (Test-Alive $p)) { Stop-Process -Id $p -Force } } catch { } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Base)) { [IO.Directory]::Delete($LP + $Base, $true) } } catch { Out ('fixture: cannot remove: ' + $_.Exception.Message) }
    Out ("RESULT iconrace view {0} slow {1}: {2} - {3}" -f $View, [bool]$Slow, $verdict, $detail)
    Out ("SUMMARY: {0:N0} s; registry restored+identical: {1}" -f $sw.Elapsed.TotalSeconds, $restored)
    [IO.File]::WriteAllLines((Join-Path $OutDir ("out_iconrace_{0}_{1}.txt" -f $View, $(if ($Slow) { 'slow' } else { 'plain' }))), [string[]]$script:Lines, (New-Object Text.ASCIIEncoding))
}
