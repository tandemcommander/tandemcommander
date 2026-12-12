<#
.SYNOPSIS
    Feature 466 control: runs a probe of main (before 466) with the tester's saved Git Client tabs
    removed for the run, as 461's regression did by hand: the whole key is exported first, the
    OpenTabs values deleted, the probe run on the hidden desktop, then the key deleted and the
    export imported (hash compared). Run from the repository root:
    powershell -File specs\466-i2-probe-diff-rows\probe\control_old466.ps1 -Probe probe_i4 -Label i4_main
    Pure ASCII.
#>
param([Parameter(Mandatory = $true)][string]$Probe, [Parameter(Mandatory = $true)][string]$Label,
    [string]$Exe = 'build\tandemcommander\Debug_x64\tandemcommander.exe')
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$key = 'HKCU\Software\Tandem Commander'
$dir = 'specs\449-git-client-plugin\probe'
$old = Join-Path $dir ("_main_{0}.ps1" -f $Probe)
$bak = Join-Path $env:TEMP ('tc466_control_' + [Guid]::NewGuid().ToString('N') + '.reg')
& git show ("main:{0}/{1}.ps1" -f ($dir -replace '\\', '/'), $Probe) | Set-Content -LiteralPath $old -Encoding ascii
# (466 review 1: a failed export must stop here - the finally below deletes the key and imports $bak)
& cmd.exe /c "reg export `"$key`" `"$bak`" /y >nul 2>&1"
if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $bak) -or (Get-Item -LiteralPath $bak).Length -lt 100) { Remove-Item -LiteralPath $old -Force -ErrorAction SilentlyContinue; throw "reg export failed - nothing changed" }
try {
    & cmd.exe /c "reg delete `"$key\Settings\Plugins Configuration\GITCLIENT`" /v OpenTabs /f >nul 2>&1"
    & cmd.exe /c "reg delete `"$key\Settings\Plugins Configuration\GITCLIENT`" /v OpenTabsActive /f >nul 2>&1"
    $log = "specs\466-i2-probe-diff-rows\probe\result_$Label.txt"
    & powershell -File tools\run_on_hidden_desktop.ps1 -Log $log -CommandLine ("powershell -NoProfile -ExecutionPolicy Bypass -File {0} -Exe {1} -ShotDir {2}" -f $old, $Exe, (Join-Path $env:TEMP "tc466_shots_$Label")) | Out-Null
    $l = @(Get-Content $log)
    "{0}: {1}; FAIL: {2}" -f $Label, (($l | Where-Object { $_ -like 'FAIL rows:*' }) -join ''), (($l | Where-Object { $_ -match ' FAIL ' } | ForEach-Object { ($_ -split '\s{2,}')[0] }) -join ', ')
}
finally {
    Remove-Item -LiteralPath $old -Force -ErrorAction SilentlyContinue
    & cmd.exe /c "reg delete `"$key`" /f >nul 2>&1"
    & cmd.exe /c "reg import `"$bak`" >nul 2>&1"
    $chk = "$bak.check"
    & reg.exe export $key $chk /y | Out-Null
    $same = ((Get-FileHash $bak).Hash -eq (Get-FileHash $chk).Hash)
    "Control registry restored; identical={0}" -f $same
    Remove-Item -LiteralPath $chk -Force
    # review 2: the export holds the whole key (stored passwords too) - never left in %TEMP% once restored
    if ($same) { Remove-Item -LiteralPath $bak -Force } else { "Backup kept for a manual restore: $bak" }
}
