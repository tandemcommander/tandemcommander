<#  Runs the probes of the areas that use zlib, SQLite and libssh2 one after another (they share the
    registry key) and keeps their logs as regress_<n>.txt. ASCII, Windows PowerShell 5.1.
    powershell -File regress532.ps1 [-Only gdrive,484,...]  from the repository root. #>
param([string]$Only = 'gdrive,484,475,481,258,531', [string]$Exe = 'build\tandemcommander\Debug_x64\tandemcommander.exe', [string]$Label = 'after')
$here = 'specs\532-update-vendored-libs\probe'
$probes = [ordered]@{
    'gdrive' = "$here\gdrive532_probe.ps1"
    '484' = 'specs\484-uniso-isz-header\probe\isz484_probe.ps1'
    '475' = 'specs\475-uniso-dmg-adc-bounds\probe\dmg475_probe.ps1'
    '481' = 'specs\481-zip-dotdot-member-names\probe\zip481_probe.ps1'
    '258' = 'specs\258-sftp-drop-folder-upload\probe\sftp258_probe.ps1'
    '531' = 'specs\531-one-time-code-dpapi\probe\otp531_probe.ps1'
}
$bad = 0
foreach ($k in ($Only -split ',')) {
    if (Get-Process tandemcommander -ErrorAction SilentlyContinue) { "$k NOT RUN: tandemcommander.exe runs"; $bad++; continue }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $log = if ($k -eq 'gdrive') { "$here\result_$Label.txt" } else { "$here\regress_${k}_$Label.txt" }
    & powershell -NoProfile -File tools\run_on_hidden_desktop.ps1 -Log $log -WaitSeconds 1500 -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File $($probes[$k]) -Label r532 -Exe $Exe" | Out-Null
    $code = $LASTEXITCODE; if ($code) { $bad++ }
    '{0}: exit {1}, {2:n0} s, {3}' -f $k, $code, $sw.Elapsed.TotalSeconds, (@(Get-Content $log | Where-Object { $_ -match '^(Rows|TOTAL)' }) -join ' / ')
    Get-Content $log | Where-Object { $_ -cmatch '\bFAIL\b' -and $_ -notmatch '^Rows' }
    if ($code) { 'stopped at the first probe that failed'; break }
}
exit $bad
