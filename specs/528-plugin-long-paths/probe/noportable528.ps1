<#
.SYNOPSIS
    Feature 528: runs a GUI probe while a portable copy of the program (feature 428) may be open.
.DESCRIPTION
    The portable edition keeps its settings in its own folder and never touches the registry key the
    probes back up and restore, so it is no conflict. The guards of the probes ask Get-Process for any
    tandemcommander.exe; here that question leaves out the portable copies (README-portable.txt beside
    the program). Every other copy still stops the probe. Usage: noportable528.ps1 <probe> <its arguments>
#>
param([Parameter(Mandatory = $true, Position = 0)][string]$Probe, [Parameter(ValueFromRemainingArguments = $true)]$Rest)
function Get-Process {
    $p = @(Microsoft.PowerShell.Management\Get-Process @args)
    $p | Where-Object { -not ($_.ProcessName -eq 'tandemcommander' -and $_.Path -and (Test-Path -LiteralPath (Join-Path (Split-Path -Parent $_.Path) 'README-portable.txt'))) }
}
$h = @{}; $name = $null
foreach ($a in @($Rest)) { if ("$a" -match '^-([A-Za-z]\w*)$') { if ($name) { $h[$name] = $true }; $name = $Matches[1] } elseif ($name) { $h[$name] = $a; $name = $null } }
if ($name) { $h[$name] = $true }
& $Probe @h
exit $LASTEXITCODE
