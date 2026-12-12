<#
.SYNOPSIS
    Feature 466: runs probe I2 of feature 449 once per simulated tester's setting (-PreSet) and with
    a skewed row height (-RowHSkew 12, the negative control of the selection checks), each on the
    hidden desktop, results in this folder (result_i2_<label>.txt). Then the summary lines.
    Run from the repository root: powershell -File specs\466-i2-probe-diff-rows\probe\run_variants466.ps1
    Pure ASCII.
#>
param([string]$Exe = 'build\tandemcommander\Debug_x64\tandemcommander.exe', [string[]]$Only)
$runs = [ordered]@{
    'ctx2'  = '-PreSet ctx2'
    'sbs'   = '-PreSet sbs'
    'ws'    = '-PreSet ws'
    'place' = '-PreSet place'
    'tabs'  = '-PreSet tabs'
    'skew12' = '-RowHSkew 12'
}
foreach ($label in $runs.Keys) {
    if ($Only -and $Only -notcontains $label) { continue }
    $log = "specs\466-i2-probe-diff-rows\probe\result_i2_$label.txt"
    $cmd = "powershell -NoProfile -ExecutionPolicy Bypass -File specs\449-git-client-plugin\probe\probe_i2.ps1 -Exe $Exe -ShotDir $env:TEMP\tc466_shots " + $runs[$label]
    & powershell -File tools\run_on_hidden_desktop.ps1 -Log $log -CommandLine $cmd | Out-Null
    $lines = @(Get-Content $log)
    $fails = @($lines | Where-Object { $_ -match ' FAIL ' } | ForEach-Object { ($_ -split '\s{2,}')[0] })
    "{0}: {1}; FAIL rows: {2}; {3}" -f $label, (($lines | Where-Object { $_ -like 'FAIL rows:*' }) -join ''), ($fails -join ', '), (($lines | Where-Object { $_ -like 'Registry:*' }) -replace 'SHA-256.*', '')
}
