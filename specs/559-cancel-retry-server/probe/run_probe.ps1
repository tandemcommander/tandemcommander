# One GUI probe on the hidden desktop: refuses while a copy of the program runs, and when the maintainer starts his own copy meanwhile it
# ends the probe and leaves the registry key alone (the backup's path is printed).
#   run_probe.ps1 -Probe <script> -Label <name> -PArgs '<arguments>' [-Wait 1500]
param([string]$Probe, [string]$Label, [string]$PArgs = '', [int]$Wait = 1500)
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path; Set-Location $repo
$work = Join-Path $env:TEMP 'tc559'; [void](New-Item -ItemType Directory -Force $work)
$own = @([regex]::Matches($PArgs, '(?i)-Exe\s+"?([^"\s]+)') | ForEach-Object { [IO.Path]::GetFullPath($_.Groups[1].Value) })
function Foreign { @(Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $own -notcontains $_.Path }) }
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { "REFUSED ${Label}: a copy of the program runs"; exit 99 }
$b = "$work\$Label.before.reg"; $a = "$work\$Label.after.reg"; $log = "$work\$Label.txt"; Remove-Item -LiteralPath $log -ErrorAction SilentlyContinue
& reg.exe export 'HKCU\Software\Tandem Commander' $b /y | Out-Null
$env:PSModulePath = "$env:USERPROFILE\Documents\WindowsPowerShell\Modules;$env:ProgramFiles\WindowsPowerShell\Modules;$env:SystemRoot\system32\WindowsPowerShell\v1.0\Modules"
$t = [Diagnostics.Stopwatch]::StartNew()
$p = Start-Process powershell.exe -PassThru -WindowStyle Hidden -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File tools\run_on_hidden_desktop.ps1 -Log `"$log`" -WaitSeconds $Wait -CommandLine `"powershell -NoProfile -ExecutionPolicy Bypass -File $Probe $PArgs`""
$null = $p.Handle
while (-not $p.HasExited) {
    if (@(Foreign).Count) {
        & taskkill /pid $p.Id /t /f | Out-Null
        Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object { $own -contains $_.Path } | Stop-Process -Force
        "ABORTED ${Label}: a copy that is not the probe's started; the key was NOT restored, its state before the probe: $b"; exit 98
    }
    if ($t.Elapsed.TotalSeconds -gt $Wait + 60) { & taskkill /pid $p.Id /t /f | Out-Null; "ABORTED ${Label}: too long; the key's state before: $b"; exit 97 }
    Start-Sleep -Milliseconds 300
}
# at its time limit the hidden desktop leaves the probe itself running: it cleans up and restores the key on its own, and only then may this one
# look at the key (measured in 559: both restored at once and the key was gone)
$leaf = [IO.Path]::GetFileName($Probe)
for ($i = 0; $i -lt 1200 -and @(Get-CimInstance Win32_Process -Filter "name='powershell.exe'" | Where-Object { $_.CommandLine -like "*$leaf*" }).Count; $i++) {
    if ($i -ge 60) { Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object { $own -contains $_.Path } | Stop-Process -Force -ErrorAction SilentlyContinue }
    Start-Sleep -Milliseconds 500
}
Start-Sleep -Milliseconds 500
Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object { $own -contains $_.Path } | Stop-Process -Force -ErrorAction SilentlyContinue
& reg.exe export 'HKCU\Software\Tandem Commander' $a /y | Out-Null
$same = (Get-FileHash $b).Hash -eq (Get-FileHash $a).Hash
if (-not $same -and -not @(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { & reg.exe delete 'HKCU\Software\Tandem Commander' /f | Out-Null; & reg.exe import $b 2>&1 | Out-Null; & reg.exe export 'HKCU\Software\Tandem Commander' $a /y | Out-Null; $same = "restored now: $((Get-FileHash $b).Hash -eq (Get-FileHash $a).Hash)" }
Get-Content $log -ErrorAction SilentlyContinue
"$Label`: exit $($p.ExitCode), $([int]$t.Elapsed.TotalSeconds) s, registry key identical: $same"
if ($same -eq $true) { Remove-Item -LiteralPath $b, $a }
exit $p.ExitCode
