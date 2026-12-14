<#
.SYNOPSIS
    Feature 483 probe: the Git Client's trust question comes for a hook whose file name differs
    from Git's hook name only in letter case.

.DESCRIPTION
    Fixtures under C:\tc455_probe\h483_* (the 455 probe library's root), built with plain git; the
    program and the probe's git run with GIT_CONFIG_GLOBAL = C:\tc455_probe\global.gitconfig and
    GIT_CONFIG_NOSYSTEM=1. Each repository is opened in the one Git window (Change Directory +
    Ctrl+Shift+G); a trust question is answered with Open Safely (IDOK), so no hook runs.

    Rows:
      HOOK-LOWER   .git\hooks\post-checkout (control): the question lists "Hook: post-checkout"
      HOOK-MIXED   .git\hooks\Post-Checkout: the question lists "Hook: Post-Checkout"
      HOOK-EXE     .git\hooks\PRE-COMMIT.EXE: the question lists "Hook: PRE-COMMIT.EXE"
      HOOK-SAMPLE  only git's sample hooks plus post-checkout.SAMPLE: no question
      LEAKS-483, EXIT-483, BUGREPORTS-483
    MUST run through tools\run_on_hidden_desktop.ps1. The product's registry key is backed up and
    restored. Exit code = number of FAIL rows. Pure ASCII.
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
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot 'shots' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
. (Join-Path $Repo 'specs\455-git-client-audit\probe\probe455_lib.ps1')
$script:ReportsAtStart = @(Reports)
Out ("Exe: {0}; gitclient.spl {1}" -f $Exe, (Get-FileHash -LiteralPath (Join-Path (Split-Path $Exe) 'plugins\gitclient\gitclient.spl')).Hash.Substring(0, 16))

$Names = @('h483_start', 'h483_lower', 'h483_mixed', 'h483_exe', 'h483_sample')
function FX([string]$n) { return (Join-Path $FxBase $n) }
$HookText = "#!/bin/sh`nexit 0`n"
function Make-Fixtures {
    New-Repo (FX 'h483_start')
    $d = FX 'h483_lower'; New-Repo $d; WriteF "$d\.git\hooks\post-checkout" $HookText
    $d = FX 'h483_mixed'; New-Repo $d; WriteF "$d\.git\hooks\Post-Checkout" $HookText
    $d = FX 'h483_exe'; New-Repo $d; WriteF "$d\.git\hooks\PRE-COMMIT.EXE" $HookText
    # (git init writes no post-checkout.sample: the upper-case suffix is the file's own name)
    $d = FX 'h483_sample'; New-Repo $d; WriteF "$d\.git\hooks\post-checkout.SAMPLE" $HookText
}
function Hooks-Of([string]$n) { return ((Get-ChildItem -LiteralPath ((FX $n) + '\.git\hooks') -File | ForEach-Object { $_.Name }) -join ',') }

$fails = 0
$regFile = Join-Path $env:TEMP ('tc483_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg; $env:GIT_CONFIG_NOSYSTEM = '1'
    Fx-Reset $Names
    Make-Fixtures
    Out ("Fixtures under {0}; mixed hooks: {1}; sample hooks: {2}" -f $FxBase, (Hooks-Of 'h483_mixed'), (Hooks-Of 'h483_sample'))

    Set-Config
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    Set-GcOptions @{ RestoreTabs = 0; BackgroundFetch = 0; ConfirmHarmless = 0 } $null
    $StartDir = FX 'h483_start' # (the right panel's folder; the 098 library's default does not exist here)
    $id = Start-Tc (FX 'h483_start')
    Start-Sleep -Milliseconds 1000

    # the start repository has no finding: the Git window opens without a question
    $r = Open-Repo $id (FX 'h483_start') @() 30
    $frame = $r[0]
    if ($frame -eq [IntPtr]::Zero) {
        $tops = @(Get-Tops $id | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ })
        throw ('no Git window; seen: ' + (J $r[1]) + '; top windows: ' + ($tops -join ' || '))
    }
    Out ("start repository windows: {0}" -f (J $r[1]))

    $cases = @(
        @{ Case = 'HOOK-LOWER'; Dir = 'h483_lower'; Hook = 'post-checkout'; Ask = $true; Step = 'hooks\post-checkout (control): the trust question lists it' },
        @{ Case = 'HOOK-MIXED'; Dir = 'h483_mixed'; Hook = 'Post-Checkout'; Ask = $true; Step = 'hooks\Post-Checkout: the trust question lists it' },
        @{ Case = 'HOOK-EXE'; Dir = 'h483_exe'; Hook = 'PRE-COMMIT.EXE'; Ask = $true; Step = 'hooks\PRE-COMMIT.EXE: the trust question lists it' },
        @{ Case = 'HOOK-SAMPLE'; Dir = 'h483_sample'; Hook = ''; Ask = $false; Step = 'sample hooks only (with post-checkout.SAMPLE): no question' }
    )
    foreach ($w in $cases) {
        $answers = if ($w.Ask) { @(1) } else { @() }
        $r = Open-Repo $id (FX $w.Dir) $answers
        $q = J $r[1]
        $title = if ($r[0] -ne [IntPtr]::Zero) { Frame-Title $r[0] } else { '<no frame>' }
        $opened = $title -like ($w.Dir + ' *')
        if ($w.Ask) {
            $ok = $opened -and @($r[1]).Count -ge 1 -and $q -like ('*{list:*Hook: ' + $w.Hook + '*')
        }
        else {
            $ok = $opened -and @($r[1]).Count -eq 0
        }
        Row $w.Case $w.Step (V $ok) ("opened {0} ('{1}'); windows: {2}" -f $opened, (Esc $title), $q)
    }

    End-Program $id '483'
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    $env:GIT_CONFIG_GLOBAL = $oldGlobal; $env:GIT_CONFIG_NOSYSTEM = $null
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Children $p; Kill-Mine $p } }
    $restored = Restore-Reg $regFile $existed
    Out ("registry restored: {0}" -f $restored)
    Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Row 'BUGREPORTS-483' 'bug reports written during the run' (V ($newReports.Count -eq 0)) ("{0} new: {1}" -f $newReports.Count, ($newReports -join ', '))
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails }
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows
