<#
Feature 560 probe, run on the HOST: the portable Release tree in a clean Windows (Windows Sandbox without network on a hidden desktop; the starter
is that of 557): the program starts without an installed Visual C++ runtime.
  -Tree  portable Release tree    -Out  output folder (results.txt)
#>
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Tree, [Parameter(Mandatory = $true)][string]$Out, [int]$Minutes = 6)
$ErrorActionPreference = 'Stop'
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$wsbExe = (Get-Command wsb.exe).Source
[void][IO.Directory]::CreateDirectory($Out); $Out = (Resolve-Path -LiteralPath $Out).Path; $Tree = (Resolve-Path -LiteralPath $Tree).Path
Remove-Item -LiteralPath (Join-Path $Out 'results.txt'), (Join-Path $Out 'DONE') -ErrorAction SilentlyContinue
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'sbx560_in.ps1') -Destination $Out -Force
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
    [void](Wsb @('share', '--id', $script:Id, '-f', $Tree, '-s', 'C:\map\tree'))
    Connect; Start-Sleep -Seconds 15
    $up = $false
    while (-not $up -and (Get-Date) -lt $deadline) {
        [void](Exec-User 'cmd /c echo u > C:\map\out\pingu.txt')
        $up = Test-Path -LiteralPath (Join-Path $Out 'pingu.txt')
        if (-not $up) { Start-Sleep -Seconds 5 }
    }
    if (-not $up) { throw 'no user session' }
    Remove-Item -LiteralPath (Join-Path $Out 'pingu.txt') -Force
    $c = 'powershell -NoProfile -ExecutionPolicy Bypass -STA -File C:\map\out\sbx560_in.ps1'
    $job = Start-Job -ScriptBlock { param($e, $i, $c) & $e exec --id $i -r ExistingLogin -c $c 2>&1 } -ArgumentList $wsbExe, $script:Id, $c
    while (-not (Test-Path -LiteralPath (Join-Path $Out 'DONE')) -and (Get-Date) -lt $deadline) { Start-Sleep -Seconds 2 }
    if (-not (Test-Path -LiteralPath (Join-Path $Out 'DONE'))) { $fails++; Say 'not finished' }
    Remove-Job $job -Force -ErrorAction SilentlyContinue
    $rows = @(Get-Content -LiteralPath (Join-Path $Out 'results.txt') -Encoding UTF8 -ErrorAction SilentlyContinue); $rows | ForEach-Object { Say $_ }
    $fails += @($rows | Where-Object { $_ -match '^FAIL' }).Count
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
