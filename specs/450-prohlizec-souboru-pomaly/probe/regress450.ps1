<#
.SYNOPSIS
    Feature 450: runs a regression probe of an earlier feature against one build, with its own
    engine data folder and the product's registry key exported before and imported after.

.DESCRIPTION
    Run through tools\run_on_hidden_desktop.ps1. -Probe is the path of the earlier feature's
    probe script, -Exe the build, -Label before|after; extra arguments for the probe go into
    -ProbeArgs (a string). The probe's output goes to -OutFile (and the console). The registry
    is restored as in f3probe450.ps1 (probes of 262/408/424/430 do that themselves as well;
    081's does not). WEBVIEW2_USER_DATA_FOLDER points at a fresh folder under %TEMP%\tc450, so
    the probe's engine never shares the tree of an instance the user may have open.
    Exit code: the probe's.
#>
param(
    [Parameter(Mandatory = $true)][string]$Probe,
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Label,
    [Parameter(Mandatory = $true)][string]$OutFile,
    [string]$ProbeArgs = '',
    # the probes of 081 match English window titles ("Markdown Viewer"): run the program in
    # English (Configuration\Language = english.slg; the import below restores the user's value)
    [switch]$English
)
$ErrorActionPreference = 'Stop'
$RegKey = 'HKCU\Software\Tandem Commander'
$name = [IO.Path]::GetFileNameWithoutExtension($Probe)
$Work = Join-Path $env:TEMP ("tc450\regress-{0}-{1}" -f $name, $Label)
if (Test-Path -LiteralPath $Work) { Remove-Item -LiteralPath $Work -Recurse -Force }
New-Item -ItemType Directory -Force $Work | Out-Null
$env:WEBVIEW2_USER_DATA_FOLDER = Join-Path $Work 'udf'
Remove-Item Env:WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS -ErrorAction SilentlyContinue
$backup = Join-Path $Work 'reg_before.reg'
& reg.exe export $RegKey $backup /y | Out-Null
$hashBefore = (Get-FileHash -LiteralPath $backup).Hash
$rc = 1
try {
    if ($English) {
        Set-ItemProperty -LiteralPath 'HKCU:\Software\Tandem Commander\Settings\Configuration' -Name 'Language' -Value 'english.slg'
    }
    $cmd = "& '$Probe' -Exe '$Exe' $ProbeArgs"
    $out = @(powershell -NoProfile -ExecutionPolicy Bypass -Command $cmd 2>&1 | ForEach-Object { "$_" })
    $rc = $LASTEXITCODE
    $out | ForEach-Object { Write-Host $_ }
}
finally {
    foreach ($p in @(Get-CimInstance Win32_Process -Filter "Name='tandemcommander.exe'" | Where-Object { $_.ExecutablePath -eq (Resolve-Path -LiteralPath $Exe).Path })) {
        Write-Host "  left running by the probe: pid $($p.ProcessId) - ended"
        Stop-Process -Id $p.ProcessId -Force -ErrorAction SilentlyContinue
    }
    Start-Sleep -Seconds 2
    $ErrorActionPreference = 'Continue'
    & reg.exe import $backup 2>&1 | Out-Null
    $ErrorActionPreference = 'Stop'
    $after = Join-Path $Work 'reg_after.reg'
    & reg.exe export $RegKey $after /y | Out-Null
    $same = (Get-FileHash -LiteralPath $after).Hash -eq $hashBefore
    $note = "Registry (regress450): restored; identical=$same"
    if (-not $same) {
        $diff = @(Compare-Object (Get-Content -LiteralPath $backup) (Get-Content -LiteralPath $after) | ForEach-Object { '{0} {1}' -f $_.SideIndicator, $_.InputObject })
        $note += '; differs: ' + ($diff -join ' | ')
    }
    Write-Host $note
    [IO.File]::WriteAllLines($OutFile, [string[]](@("Probe $Probe", "Build $Exe ($Label)", "Exit $rc") + $out + @($note)), (New-Object Text.UTF8Encoding($false)))
}
exit $rc
