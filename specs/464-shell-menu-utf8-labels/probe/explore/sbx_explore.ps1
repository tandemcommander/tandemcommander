# Runs inside Windows Sandbox (user session): copies the shared build to the local disk and runs the
# exploratory capture of issue #40 on the sandbox's own desktop.
param([string]$Build = 'C:\tc\base', [string]$Tag = 'sbx', [string]$Exe = 'tandemcommander.exe', [string]$Lang = 'czech.slg', [string]$ImportReg, [switch]$Twice, [string]$WaitFile)
$ErrorActionPreference = 'Continue'
$log = "C:\out\$Tag.log"
"start $(Get-Date -Format s) ACP=$([Text.Encoding]::Default.CodePage)" | Out-File $log
if ($ImportReg) { & reg.exe delete 'HKCU\Software\Tandem Commander' /f 2>$null | Out-Null; & reg.exe import $ImportReg 2>&1 | Out-File -Append $log; "imported $ImportReg" | Out-File -Append $log }
$local = 'C:\tclocal\' + $Tag
if (-not (Test-Path $local)) { robocopy $Build $local /E /NFL /NDL /NJH /NJS | Out-Null }
$env:TC40_REPO = 'C:\repo'
$env:TC_PROBE_ALLOW_VISIBLE_DESKTOP = '1'
& powershell -NoProfile -ExecutionPolicy Bypass -File C:\out\explore40.ps1 -Exe (Join-Path $local $Exe) -ShotDir "C:\out\shots_$Tag" -Lang $Lang -OutFile "C:\out\$Tag.out.txt" $(if ($Twice) { "-Twice" }) $(if ($WaitFile) { "-WaitFile"; $WaitFile }) *>> $log
"end $(Get-Date -Format s) exit=$LASTEXITCODE" | Out-File -Append $log
