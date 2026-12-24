<#
.SYNOPSIS
    Feature 547 in Windows Sandbox, run on the HOST: chdir547_probe.ps1 with -Sandbox (row LEAVES) for the program
    before (-Base) and after (-New).

.DESCRIPTION
    -New / -Base  folders with the program; a Debug build needs ucrtbased.dll, vcruntime140d.dll, vcruntime140_1d.dll,
                  msvcp140d.dll and concrt140d.dll beside it (the sandbox has no debug runtime)
    -Out          results; the sandbox is stopped at the end; nothing of it touches the settings of the host
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$New,
    [string]$Base,
    [Parameter(Mandatory = $true)][string]$Out,
    [string]$Repo
)
$ErrorActionPreference = 'Stop'
if (-not $Repo) { $Repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..\..')).Path }
[void][IO.Directory]::CreateDirectory($Out); $Out = (Resolve-Path -LiteralPath $Out).Path
$Log = Join-Path $Out 'host.log'
function Say([string]$s) { $l = '{0} {1}' -f (Get-Date -Format 'HH:mm:ss'), $s; Write-Host $l; Add-Content -LiteralPath $Log -Value $l -Encoding UTF8 }
function Wsb([string[]]$A) { $ErrorActionPreference = 'Continue'; $r = & wsb.exe @A 2>&1; return ($r | ForEach-Object { "$_" } | Out-String).Trim() }
function Exec-System([string]$Cmd) { return (Wsb @('exec', '--id', $script:Id, '-r', 'System', '-c', $Cmd)) }
function Exec-User([string]$Cmd) { return (Wsb @('exec', '--id', $script:Id, '-r', 'ExistingLogin', '-c', $Cmd)) }
function Connect {
    $l = Join-Path $Out ('connect_' + (Get-Date -Format 'HHmmss') + '.log')
    $al = '-NoProfile -ExecutionPolicy Bypass -File "{0}" -Log "{1}" -WaitSeconds 1500 -CommandLine "wsb connect --id {2}"' -f (Join-Path $Repo 'tools\run_on_hidden_desktop.ps1'), $l, $script:Id
    Start-Process -WindowStyle Hidden -FilePath 'powershell.exe' -ArgumentList $al | Out-Null
}
function Pinged([string]$Name, [bool]$User) {
    $f = Join-Path $Out $Name; $c = 'cmd /c echo x > C:\out\' + $Name
    [void]$(if ($User) { Exec-User $c } else { Exec-System $c })
    if (Test-Path -LiteralPath $f) { Remove-Item -LiteralPath $f -Force; return $true }; return $false
}
function Wait-Ready([int]$Seconds) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); $connected = $false
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        if (Pinged 'ping_sys.txt' $false) {
            if (-not $connected) { Connect; $connected = $true; Start-Sleep -Seconds 8 }
            if (Pinged 'ping_usr.txt' $true) { Say 'sandbox ready'; return }
        }
        Start-Sleep -Seconds 3
    }
    throw 'the sandbox did not become ready'
}
$script:Id = $null; $bad = 0
try {
    $script:Id = ((Wsb @('start', '--raw')) | ConvertFrom-Json).Id; Say ('sandbox ' + $script:Id)
    $sw = [Diagnostics.Stopwatch]::StartNew(); $shared = $false
    while (-not $shared -and $sw.Elapsed.TotalSeconds -lt 180) { Start-Sleep -Seconds 4; [void](Wsb @('share', '--id', $script:Id, '-f', $Out, '-s', 'C:\out', '-w')); $shared = Pinged 'ping_share.txt' $false }
    if (-not $shared) { throw 'the output folder could not be shared' }
    foreach ($s in @(@($New, 'C:\in\new'), @($Base, 'C:\in\base'), @($Repo, 'C:\repo'))) { if ($s[0]) { $r = Wsb @('share', '--id', $script:Id, '-f', (Resolve-Path -LiteralPath $s[0]).Path, '-s', $s[1]); if ($r) { Say ('share ' + $s[1] + ': ' + $r) } } }
    Wait-Ready 180
    $builds = @($(if ($Base) { 'base' }), 'new') | Where-Object { $_ }
    foreach ($b in $builds) {
        [void](Exec-User ('powershell -NoProfile -ExecutionPolicy Bypass -File C:\repo\specs\547-chdir-hide-plugin-option\probe\sbx547_in.ps1 -Build ' + $b))
        $f = Join-Path $Out ('sandbox_' + $b + '.txt')
        if (-not (Test-Path -LiteralPath $f)) { Say ('ROW ' + $b + ' FAIL no result'); $bad++; continue }
        $l = @([IO.File]::ReadAllLines($f)); Say ('{0}: {1}' -f $b, ($l | Where-Object { $_ -match '^Rows' }))
        $l | Where-Object { $_ -match '^\S+ .* (FAIL|NOT DRIVEN) |^BEH +LEAVES' -and $_ -notmatch '^Rows' } | ForEach-Object { Say ('   ' + $_.Substring(0, [Math]::Min(420, $_.Length))) }
        if ($b -eq 'new') { $bad += @($l | Where-Object { $_ -match '^\S+ .* FAIL ' -and $_ -notmatch '^Rows' }).Count }
    }
}
catch { Say ('ERROR ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace); $bad++ }
finally { if ($script:Id) { [void](Wsb @('stop', '--id', $script:Id)); Say 'sandbox stopped' }; Say ('failed rows: ' + $bad) }
exit $bad
