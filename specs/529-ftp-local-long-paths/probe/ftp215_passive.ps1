<#
.SYNOPSIS
    Feature 529: runs feature 215's FTP probe (specs\215-ftp-long-name-command\probe\ftp215_probe.ps1)
    with the FTP plug-in in PASSIVE mode.

.DESCRIPTION
    215's probe uses the FTP settings found in the registry; with "Passive Mode" 0 the plug-in opens a
    listening socket for every transfer, and a new copy of the program raises a Windows Firewall
    prompt on the maintainer's desktop (run 527). This wrapper sets
    HKCU\Software\Tandem Commander\Settings\Plugins Configuration\FTP\Passive Mode to 1 for the run
    and puts the value back as it was (or deletes it when it did not exist). It refuses to start
    while a non-portable copy of the program runs (they share the key). Must run through
    tools\run_on_hidden_desktop.ps1, as the probe itself.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$OutFile,
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'
$key = 'HKCU:\Software\Tandem Commander\Settings\Plugins Configuration\FTP'
$exeFull = (Resolve-Path -LiteralPath $Exe).Path
$foreign = @(Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object {
        $p = $null; try { $p = $_.Path } catch { }
        # the portable edition keeps its settings beside the program (feature 428), never in HKCU
        -not ($p -and [IO.File]::Exists((Join-Path (Split-Path -Parent $p) 'settings\tandemcommander.reg')))
    })
if ($foreign.Count) { throw ('a copy of the program shares the registry key (pid ' + (($foreign | ForEach-Object { $_.Id }) -join ',') + '): not started') }

$hadKey = Test-Path -LiteralPath $key
$old = $null
if ($hadKey) { $old = (Get-ItemProperty -LiteralPath $key -Name 'Passive Mode' -ErrorAction SilentlyContinue).'Passive Mode' }
if (-not $hadKey) { New-Item -Path $key -Force | Out-Null }
Set-ItemProperty -LiteralPath $key -Name 'Passive Mode' -Value 1 -Type DWord
try {
    $probe = Join-Path $PSScriptRoot '..\..\215-ftp-long-name-command\probe\ftp215_probe.ps1'
    $a = @{ Exe = $exeFull; Python = $Python }
    if ($OutFile) { $a.OutFile = $OutFile }
    & $probe @a
}
finally {
    # 215's probe restores the whole key it exported (with Passive Mode 1); the maintainer's value back
    if ($null -ne $old) { Set-ItemProperty -LiteralPath $key -Name 'Passive Mode' -Value $old -Type DWord }
    elseif (Test-Path -LiteralPath $key) { Remove-ItemProperty -LiteralPath $key -Name 'Passive Mode' -ErrorAction SilentlyContinue }
    $now = (Get-ItemProperty -LiteralPath $key -Name 'Passive Mode' -ErrorAction SilentlyContinue).'Passive Mode'
    Write-Output ("ftp215_passive: Passive Mode before {0}, during 1, after {1}" -f $(if ($null -eq $old) { '(none)' } else { $old }), $(if ($null -eq $now) { '(none)' } else { $now }))
}
