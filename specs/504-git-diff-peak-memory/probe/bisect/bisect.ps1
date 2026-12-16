# Feature 504: builds the Git Client plug-in of each commit (buildplug.ps1) into a copy of the program
# under %TEMP%\tc_p8m\tree and runs probe504.ps1 against it (only the copy is changed).
# PowerShell reads a hash like 378e2900 as a number: quote such commits.
param([string[]]$Commits, [string]$Cases = 'UNSTAGED')
$t = "$env:TEMP\tc_p8m"
$Commits = @($Commits | ForEach-Object { $_ -split ',' } | Where-Object { $_ })
Set-Location D:\Projects\tandemcommander
foreach ($c in $Commits) {
    try { & "$t\buildplug.ps1" -Commit $c } catch { "BUILD FAILED $c : $_"; continue }
    $log = "$t\result_bisect_$c.txt"
    powershell -File tools\run_on_hidden_desktop.ps1 -Log $log -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File D:\Projects\tandemcommander\specs\504-git-diff-peak-memory\probe\probe504.ps1 -Repo D:\Projects\tandemcommander -Exe $t\tree\tandemcommander.exe -ShotDir $t\shots_bisect -Cases $Cases" | Out-Null
    "== $c"
    Get-Content $log | Select-String '^Exe|^P8|FAIL rows|ERROR|Registry' | ForEach-Object { $_.Line }
}
