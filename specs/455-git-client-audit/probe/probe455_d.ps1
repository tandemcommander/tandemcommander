<#
.SYNOPSIS
    Feature 455 probe, part D: G4-PUSHDIALOG - the Push dialog's defaults for a branch whose
    branch.<b>.pushRemote differs from its upstream's remote.

.DESCRIPTION
    Part C's G4-PUSHDEST runs with QuickSync on: CM_PUSH then runs a plain "git push" and Git
    itself applies pushRemote, so that row passes with the plug-in from before 455 too. The 455
    fix (G4, GcPushDefaults in gcdialogs.cpp) is in the Push dialog, which opens with QuickSync
    off. This part opens the dialog, records its combo boxes' text (remote, remote branch) and
    presses Push: the commit must reach the pushRemote ("backup"), not the upstream ("origin").

    MUST run through tools\run_on_hidden_desktop.ps1. Exit code = number of FAIL rows. Pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$ShotDir
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot 'shots_d' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
. (Join-Path $PSScriptRoot 'probe455_lib.ps1')
$script:ReportsAtStart = @(Reports)
Out ("Exe: {0}; gitclient.spl {1}" -f $Exe, (Get-FileHash -LiteralPath (Join-Path (Split-Path $Exe) 'plugins\gitclient\gitclient.spl')).Hash.Substring(0, 16))

$Names = @('d_g4', 'd_g4o', 'd_g4b')
function FX([string]$n) { return (Join-Path $FxBase $n) }
function Make-Fixtures {
    foreach ($n in 'd_g4o', 'd_g4b') { G $FxBase @('init', '-q', '--bare', (FX $n)) | Out-Null }
    $d = FX 'd_g4'; New-Repo $d
    G $d @('remote', 'add', 'origin', (FX 'd_g4o')) | Out-Null; G $d @('remote', 'add', 'backup', (FX 'd_g4b')) | Out-Null
    G $d @('push', '-q', '-u', 'origin', 'main') | Out-Null
    G $d @('config', 'branch.main.pushRemote', 'backup') | Out-Null
    WriteF "$d\n.txt" "to push`n"; Commit $d 'To push'
}

$fails = 0
$regFile = Join-Path $env:TEMP ('tc455d_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg; $env:GIT_CONFIG_NOSYSTEM = '1'
    $env:TC455_CTL = $CtlFile; $env:TC455_SLOW_LOG = $SlowLog; $env:TC455_REAL_GIT = $RealGit
    Fx-Reset $Names
    [void](Build-Helpers)
    Make-Fixtures
    Out ("Fixtures under {0}" -f $FxBase)

    Set-Config
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    Set-GcOptions @{ RestoreTabs = 0; BackgroundFetch = 0; QuickSync = 0; ConfirmHarmless = 0 } @{ GitPath = (Join-Path $BinDir 'git.exe') }
    $StartDir = FX 'd_g4'
    $id = Start-Tc (FX 'd_g4')
    Start-Sleep -Milliseconds 1000

    # ---- G4-PUSHDIALOG
    $r = Open-Repo $id (FX 'd_g4'); $frame = $r[0]; if ($frame -eq [IntPtr]::Zero) { throw 'no Git window' }
    [Tc449]::Size($frame, 1280, 800)
    $o0 = Rev (FX 'd_g4o') 'main'
    $script:Combos = ''
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_PUSH') } @(1, 1) 6 { param($w) $script:Combos = (@(Kids-Of $w 'ComboBox') | ForEach-Object { "'" + [Drv098f]::GetText($_, 3000) + "'" }) -join ', '; [void](Snap $w 'g4_pushdialog') }
    Idle $frame 20
    [void](Wait-Until { (Rev (FX 'd_g4b') 'main') -eq (Rev (FX 'd_g4') 'HEAD') } 8)
    $toBackup = (Rev (FX 'd_g4b') 'main') -eq (Rev (FX 'd_g4') 'HEAD'); $originSame = (Rev (FX 'd_g4o') 'main') -eq $o0
    $dialog = (J $s) -like "*'Push'*"
    Row 'G4-PUSHDIALOG' 'Push dialog (QuickSync off), branch.main.pushRemote=backup: defaults to backup, Push goes there' (V ($dialog -and $toBackup -and $originSame -and $script:Combos -like "'backup'*")) ("dialog {0}; combos {1}; backup has HEAD {2}; origin unchanged {3}; windows: {4}" -f $dialog, $script:Combos, $toBackup, $originSame, (J $s))
    End-Program $id 'D'
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    Set-Ctl @()
    $env:GIT_CONFIG_GLOBAL = $oldGlobal; $env:GIT_CONFIG_NOSYSTEM = $null
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Children $p; Kill-Mine $p } }
    [void](Restore-Reg $regFile $existed)
    Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Row 'BUGREPORTS-D' 'bug reports written during the run' (V ($newReports.Count -eq 0)) ("{0} new: {1}" -f $newReports.Count, ($newReports -join ', '))
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails }
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows
