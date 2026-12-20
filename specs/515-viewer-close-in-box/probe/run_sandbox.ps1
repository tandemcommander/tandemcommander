<#
.SYNOPSIS
    Feature 515: runs sbx_run.ps1 (hcf3_probe.ps1 rows with page heap and both LongPathsEnabled
    values) in Windows Sandbox and waits for it.
.DESCRIPTION
    Maps the repository and the build tree read-only and -Out writable; no network, no clipboard
    redirection. Waits for <Out>\DONE (at most -Minutes), then prints the summary lines.
    Windows Sandbox runs one instance at a time; it is a separate VM - the host's registry, page
    heap settings and clipboard stay untouched.
.EXAMPLE
    powershell -File specs\515-viewer-close-in-box\probe\run_sandbox.ps1 -Build build\tandemcommander\Release_x64 -Out $env:TEMP\tchc_sbx_after
#>
param(
    [Parameter(Mandatory = $true)][string]$Build,
    [Parameter(Mandatory = $true)][string]$Out,
    [string]$Repo,
    [string]$Phases = 'A,B,C',
    [string]$RowsB = '',
    [int]$Minutes = 60
)
$ErrorActionPreference = 'Stop'
# Windows PowerShell 5.1 leaves $PSScriptRoot empty in parameter defaults
if (-not $Repo) { $Repo = (Resolve-Path (Join-Path (Split-Path -Parent $MyInvocation.MyCommand.Path) '..\..\..')).Path }
$Build = (Resolve-Path $Build).Path
if (Test-Path $Out) { if (@(Get-ChildItem $Out).Count) { throw "the output folder $Out is not empty" } }
else { New-Item -ItemType Directory -Force $Out | Out-Null }
$Out = (Resolve-Path $Out).Path
$cmd = 'powershell -NoProfile -ExecutionPolicy Bypass -File C:\map\repo\specs\515-viewer-close-in-box\probe\sbx_run.ps1 -Phases ' + $Phases
if ($RowsB) { $cmd += ' -RowsB ' + $RowsB }
$wsb = @"
<Configuration>
  <Networking>Disable</Networking>
  <ClipboardRedirection>Disable</ClipboardRedirection>
  <PrinterRedirection>Disable</PrinterRedirection>
  <AudioInput>Disable</AudioInput>
  <VideoInput>Disable</VideoInput>
  <MemoryInMB>8192</MemoryInMB>
  <MappedFolders>
    <MappedFolder><HostFolder>$Repo</HostFolder><SandboxFolder>C:\map\repo</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder>
    <MappedFolder><HostFolder>$Build</HostFolder><SandboxFolder>C:\map\rel</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder>
    <MappedFolder><HostFolder>$Out</HostFolder><SandboxFolder>C:\map\out</SandboxFolder><ReadOnly>false</ReadOnly></MappedFolder>
  </MappedFolders>
  <LogonCommand><Command>$cmd</Command></LogonCommand>
</Configuration>
"@
$wsbFile = Join-Path $env:TEMP ('tchc515-' + [guid]::NewGuid().ToString('N') + '.wsb')
[IO.File]::WriteAllText($wsbFile, $wsb)
Start-Process -FilePath (Join-Path $env:WINDIR 'System32\WindowsSandbox.exe') -ArgumentList ('"' + $wsbFile + '"')
$sw = [Diagnostics.Stopwatch]::StartNew()
while (-not (Test-Path (Join-Path $Out 'DONE')) -and $sw.Elapsed.TotalMinutes -lt $Minutes) { Start-Sleep 10 }
Remove-Item $wsbFile -Force -ErrorAction SilentlyContinue
if (-not (Test-Path (Join-Path $Out 'DONE'))) { Write-Output "TIMEOUT after $Minutes min"; exit 2 }
Get-ChildItem $Out -Filter 'sbx-*.txt' | Where-Object { $_.Name -notmatch 'console' } | ForEach-Object {
    Write-Output ('{0}: {1}' -f $_.Name, ((Get-Content $_.FullName | Where-Object { $_ -like 'Rows:*' }) -join ' '))
}
exit 0
