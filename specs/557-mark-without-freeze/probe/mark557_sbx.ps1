<#
Feature 557 probe, run on the HOST (the starter of 554): starts Windows Sandbox (no network, no clipboard redirection) on a hidden desktop
and runs mark557_in.ps1 in it: a ReFS disk and an exFAT disk are made only there. Never drives the program on the host, never touches its registry.
  -Builds  label=folder   (a Release_x64 output folder; the saltests of the same configuration is copied to -Out\saltests.exe before)
  -Out     output folder (results_<label>.txt, logs)
#>
[CmdletBinding()]
param(
    [string]$Builds = '',
    [Parameter(Mandatory = $true)][string]$Out,
    [string]$In = 'mark557_in.ps1',
    [string]$Only = '',
    [switch]$Heap,
    [string]$SevenZip = 'C:\Program Files\7-Zip',
    [int]$Minutes = 20
)
$ErrorActionPreference = 'Stop'
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..') -ErrorAction SilentlyContinue).Path
if (-not $Repo -or -not (Test-Path (Join-Path $Repo 'tools\regression\native.cs'))) { $Repo = (Get-Location).Path }
$wsbExe = (Get-Command wsb.exe).Source
[void][IO.Directory]::CreateDirectory($Out); $Out = (Resolve-Path -LiteralPath $Out).Path
Copy-Item -LiteralPath (Join-Path $PSScriptRoot $In) -Destination $Out -Force
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'mark557_probe.ps1') -Destination $Out -Force
Copy-Item -LiteralPath (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1') -Destination $Out -Force
Copy-Item -LiteralPath (Join-Path $Repo 'tools\run_on_hidden_desktop.ps1') -Destination $Out -Force
Copy-Item -Path (Join-Path $Repo 'tools\probe_capture.*') -Destination $Out -Force
function Say([string]$s) { $l = ('{0} {1}' -f (Get-Date -Format 'HH:mm:ss'), $s); Write-Output $l; Add-Content -LiteralPath (Join-Path $Out 'host.log') -Value $l -Encoding UTF8 }
function Wsb([string[]]$A) { $ErrorActionPreference = 'Continue'; $r = & $wsbExe @A 2>&1; return (($r | ForEach-Object { "$_" }) -join "`n").Trim() }
if ((Wsb @('list', '--raw')) -match '[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-') { Say 'REFUSED: a Windows Sandbox already runs'; exit 102 }
$script:Id = $null
function Exec-System([string]$c) { return (Wsb @('exec', '--id', $script:Id, '-r', 'System', '-c', $c)) }
function Exec-User([string]$c) { return (Wsb @('exec', '--id', $script:Id, '-r', 'ExistingLogin', '-c', $c)) }
function Connect {
    $al = '-NoProfile -ExecutionPolicy Bypass -File "{0}" -Log "{1}" -WaitSeconds 30000 -CommandLine "wsb connect --id {2}"' -f (Join-Path $Repo 'tools\run_on_hidden_desktop.ps1'), (Join-Path $Out ('connect_' + (Get-Date -Format 'HHmmss') + '.log')), $script:Id
    Start-Process -WindowStyle Hidden -FilePath 'powershell.exe' -ArgumentList $al | Out-Null
}
$fails = 0
$deadline = (Get-Date).AddMinutes($Minutes)
try {
    $cfg = '<Configuration><Networking>Disable</Networking><ClipboardRedirection>Disable</ClipboardRedirection><PrinterRedirection>Disable</PrinterRedirection><AudioInput>Disable</AudioInput><VideoInput>Disable</VideoInput><ProtectedClient>Disable</ProtectedClient><MemoryInMB>6144</MemoryInMB></Configuration>'
    $j = Wsb @('start', '--raw', '-c', $cfg)
    $script:Id = ($j | ConvertFrom-Json).Id
    Say "sandbox $($script:Id) started"
    $shared = $false
    while (-not $shared -and (Get-Date) -lt $deadline) {
        Start-Sleep -Seconds 8
        [void](Wsb @('share', '--id', $script:Id, '-f', $Out, '-s', 'C:\map\out', '-w'))
        [void](Exec-System 'cmd /c echo s > C:\map\out\ping.txt')
        $shared = Test-Path -LiteralPath (Join-Path $Out 'ping.txt')
    }
    if (-not $shared) { throw 'the output folder could not be shared' }
    Remove-Item -LiteralPath (Join-Path $Out 'ping.txt') -Force
    [void](Wsb @('share', '--id', $script:Id, '-f', (Join-Path $Repo 'tools\regression'), '-s', 'C:\map\regression'))
    [void](Wsb @('share', '--id', $script:Id, '-f', $SevenZip, '-s', 'C:\map\7z'))
    $list = @($Builds -split ',' | Where-Object { $_ } | ForEach-Object { , ($_ -split '=', 2) })
    foreach ($b in $list) { [void](Wsb @('share', '--id', $script:Id, '-f', (Resolve-Path -LiteralPath $b[1]).Path, '-s', ('C:\map\b_' + $b[0]))) }
    Connect; Start-Sleep -Seconds 15
    $up = $false
    while (-not $up -and (Get-Date) -lt $deadline) {
        [void](Exec-User 'cmd /c echo u > C:\map\out\pingu.txt')
        $up = Test-Path -LiteralPath (Join-Path $Out 'pingu.txt')
        if (-not $up) { Start-Sleep -Seconds 5 }
    }
    if (-not $up) { throw 'no user session' }
    Remove-Item -LiteralPath (Join-Path $Out 'pingu.txt') -Force
    Say 'user session ready; preparing the test folder'
    Say (Exec-System ('powershell -NoProfile -ExecutionPolicy Bypass -File C:\map\out\' + $In + ' -Setup' + $(if ($Heap) { ' -Heap' } else { '' })))
    foreach ($b in $list) {
        $done = Join-Path $Out ('DONE_' + $b[0]); Remove-Item -LiteralPath $done -Force -ErrorAction SilentlyContinue
        $c = 'powershell -NoProfile -ExecutionPolicy Bypass -STA -File C:\map\out\' + $In + ' -Label ' + $b[0] + $(if ($Only) { ' -Only ' + $Only } else { '' })
        $job = Start-Job -ScriptBlock { param($e, $i, $c) & $e exec --id $i -r ExistingLogin -c $c 2>&1 } -ArgumentList $wsbExe, $script:Id, $c
        while (-not (Test-Path -LiteralPath $done) -and (Get-Date) -lt $deadline) { Start-Sleep -Seconds 3; if ($job.State -ne 'Running') { Start-Sleep -Seconds 5; break } }
        if (-not (Test-Path -LiteralPath $done)) { $fails++; Say ("$($b[0]): not finished: " + ((Receive-Job $job -ErrorAction SilentlyContinue | Out-String).Trim())) }
        Remove-Job $job -Force -ErrorAction SilentlyContinue
        $rf = Join-Path $Out ('results_' + $b[0] + '.txt')
        if (Test-Path -LiteralPath $rf) { $rows = @(Get-Content -LiteralPath $rf -Encoding UTF8); $rows | ForEach-Object { Say ($b[0] + ' ' + $_) }; $fails += @($rows | Where-Object { $_ -match '^FAIL' }).Count }
    }
}
catch { $fails++; Say ('ERROR ' + $_.Exception.Message) }
finally {
    if ($script:Id) {
        [void](Wsb @('stop', '--id', $script:Id)); Start-Sleep -Seconds 3
        Get-CimInstance Win32_Process -Filter "Name='WindowsSandboxRemoteSession.exe'" -ErrorAction SilentlyContinue | Where-Object { $_.CommandLine -and $_.CommandLine.Contains($script:Id) } | ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
        Say 'sandbox stopped'
    }
}
Say "FAIL rows: $fails"
exit $fails
