<#
.SYNOPSIS
    Feature 549 in Windows Sandbox, run on the HOST: the program in Chinese, Russian and Ukrainian under the system
    code pages 1250 and 1252, which have none of their letters.
.DESCRIPTION
    Made from sbx546.ps1. For each code page: the page is written, the sandbox restarted, then sbx549_in.ps1 runs
    ui546_probe.ps1 with -Language for each language. Release build only (no debug runtime there). Afterwards
    "same546.py out\russian_1252.txt out\russian_1250.txt" compares the texts: the same under both.
    -New   portable Release tree      -Data  the folder of "mkfix546.py data" + "mkdata549.py"
    -Rows  folder with <language>_<page>.txt ("mkfix546.py rows": the lost words)   -Py  a folder with python.exe
    The sandbox is stopped at the end. Nothing of it touches the settings of the host.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$New,
    [Parameter(Mandatory = $true)][string]$Data,
    [Parameter(Mandatory = $true)][string]$Rows,
    [Parameter(Mandatory = $true)][string]$Out,
    [string]$Py = 'C:\Program Files\Python314',
    [string[]]$Pages = @('1252', '1250'),
    [string]$Only = '',
    [string]$Languages = 'russian,ukrainian,chinesesimplified',
    [string]$Repo
)
$ErrorActionPreference = 'Stop'
if (-not $Repo) { $Repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..\..')).Path }   # empty in a param() default of 5.1
if ($Pages.Count -eq 1) { $Pages = $Pages[0] -split ',' }
[void][IO.Directory]::CreateDirectory($Out); $Out = (Resolve-Path -LiteralPath $Out).Path
$Log = Join-Path $Out 'host.log'
function Say([string]$s) { $l = '{0} {1}' -f (Get-Date -Format 'HH:mm:ss'), $s; Write-Host $l; Add-Content -LiteralPath $Log -Value $l -Encoding UTF8 }
function Wsb([string[]]$A) { $ErrorActionPreference = 'Continue'; $r = & wsb.exe @A 2>&1; return ($r | ForEach-Object { "$_" } | Out-String).Trim() }
function Exec-System([string]$Cmd) { return (Wsb @('exec', '--id', $script:Id, '-r', 'System', '-c', $Cmd)) }
function Exec-User([string]$Cmd) { return (Wsb @('exec', '--id', $script:Id, '-r', 'ExistingLogin', '-c', $Cmd)) }
function Connect {
    $l = Join-Path $Out ('connect_' + (Get-Date -Format 'HHmmss') + '.log')
    $al = '-NoProfile -ExecutionPolicy Bypass -File "{0}" -Log "{1}" -WaitSeconds 7000 -CommandLine "wsb connect --id {2}"' -f (Join-Path $Repo 'tools\run_on_hidden_desktop.ps1'), $l, $script:Id
    Start-Process -WindowStyle Hidden -FilePath 'powershell.exe' -ArgumentList $al | Out-Null
}
function Wait-Ready([int]$Seconds) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); $connected = $false
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        [void](Exec-System 'cmd /c echo sys > C:\out\ping_sys.txt')
        if (Test-Path -LiteralPath (Join-Path $Out 'ping_sys.txt')) {
            Remove-Item -LiteralPath (Join-Path $Out 'ping_sys.txt') -Force
            if (-not $connected) { Connect; $connected = $true; Start-Sleep -Seconds 12 }
            [void](Exec-User 'cmd /c echo usr > C:\out\ping_usr.txt')
            if (Test-Path -LiteralPath (Join-Path $Out 'ping_usr.txt')) { Remove-Item -LiteralPath (Join-Path $Out 'ping_usr.txt') -Force; Say 'sandbox ready'; return }
            if ($sw.Elapsed.TotalSeconds -gt 120 -and ($sw.Elapsed.TotalSeconds % 120) -lt 6) { Connect }
        }
        Start-Sleep -Seconds 4
    }
    throw 'the sandbox did not become ready'
}
$script:Id = $null; $bad = 0
try {
    $script:Id = ((Wsb @('start', '--raw')) | ConvertFrom-Json).Id
    Say ('sandbox ' + $script:Id)
    $sw = [Diagnostics.Stopwatch]::StartNew(); $shared = $false
    while (-not $shared -and $sw.Elapsed.TotalSeconds -lt 300) {   # shares are refused while the sandbox still starts
        Start-Sleep -Seconds 6
        $r = Wsb @('share', '--id', $script:Id, '-f', $Out, '-s', 'C:\out', '-w')
        [void](Exec-System 'cmd /c echo sys > C:\out\ping_share.txt')
        $shared = Test-Path -LiteralPath (Join-Path $Out 'ping_share.txt')
    }
    if (-not $shared) { throw ('the output folder could not be shared: ' + $r) }
    Remove-Item -LiteralPath (Join-Path $Out 'ping_share.txt') -Force
    foreach ($s in @(@($New, 'C:\in\new'), @($Data, 'C:\in\data'), @($Rows, 'C:\in\rows'), @($Py, 'C:\in\py'), @($Repo, 'C:\repo'))) {
        $r = Wsb @('share', '--id', $script:Id, '-f', (Resolve-Path -LiteralPath $s[0]).Path, '-s', $s[1]); if ($r) { Say ('share ' + $s[1] + ': ' + $r) }
    }
    foreach ($page in $Pages) {
        $oem = if ($page -eq '1250') { '852' } else { '850' }
        [void](Exec-System ('cmd /c reg add HKLM\SYSTEM\CurrentControlSet\Control\Nls\CodePage /v ACP /t REG_SZ /d ' + $page + ' /f'))
        [void](Exec-System ('cmd /c reg add HKLM\SYSTEM\CurrentControlSet\Control\Nls\CodePage /v OEMCP /t REG_SZ /d ' + $oem + ' /f'))
        [void](Exec-System 'shutdown /r /t 1'); Say ('code page ' + $page + ', restarting'); Start-Sleep -Seconds 25; Wait-Ready 900
        [void](Exec-User ('powershell -NoProfile -ExecutionPolicy Bypass -File C:\repo\specs\549-chinese-russian-ukrainian-on\probe\sbx549_in.ps1 -Page ' + $page + $(if ($Only) { ' -Only ' + $Only }) + ' -Languages ' + $Languages))
        foreach ($b in $Languages -split ',') {
            $f = Join-Path $Out ($b + '_' + $page + '.txt')
            if (-not (Test-Path -LiteralPath $f)) { Say ('ROW ' + $b + ' ' + $page + ' FAIL no result'); $bad++; continue }
            $l = @([IO.File]::ReadAllLines($f)); $fails = @($l | Where-Object { $_ -match '^\S+ .* FAIL ' })
            Say ('ROW {0} {1}: {2}; {3}' -f $b, $page, $l[0], ($l | Where-Object { $_ -match '^Rows' }))
            $bad += $fails.Count; $fails | ForEach-Object { Say ('   ' + $_.Substring(0, [Math]::Min(260, $_.Length))) }
        }
    }
}
catch { Say ('ERROR ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace); $bad++ }
finally { if ($script:Id) { [void](Wsb @('stop', '--id', $script:Id)); Say 'sandbox stopped' }; Say ('failed rows: ' + $bad) }
exit $bad
