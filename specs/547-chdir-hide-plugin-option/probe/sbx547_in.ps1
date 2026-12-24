<#
Runs INSIDE Windows Sandbox (user session) for feature 547, started by sbx547.ps1 on the host.
#>
param([Parameter(Mandatory = $true)][string]$Build)
$ErrorActionPreference = 'Continue'
$env:TC_PROBE_ALLOW_VISIBLE_DESKTOP = '1'
$tree = "$env:TEMP\t_$Build"
robocopy "C:\in\$Build" $tree /E /MT:16 /NFL /NDL /NJH /NJS | Out-Null
& powershell -NoProfile -ExecutionPolicy Bypass -File C:\repo\specs\547-chdir-hide-plugin-option\probe\chdir547_probe.ps1 -Exe "$tree\tandemcommander.exe" -Label "sandbox_$Build" -Behaviour -Sandbox -Languages english -Themes default -Repo C:\repo -OutFile "$env:TEMP\r.txt" *> "C:\out\in_$Build.log"
if (Test-Path "$env:TEMP\r.txt") { Move-Item "$env:TEMP\r.txt" "C:\out\sandbox_$Build.txt" -Force }
