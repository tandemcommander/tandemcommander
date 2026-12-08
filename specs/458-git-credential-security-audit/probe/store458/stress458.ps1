# evidence/R2/stress.ps1 against store458.exe: three processes x 4 threads add users through the
# extracted GcCredStoreUpdate into one store (<exe folder>\st\Git Client), with a "scanner" process
# holding the files briefly (no delete sharing). Then verify (after one more write): every add
# reported successful is in the store, no add reported failed is in it (a false failure), and no
# ~RF*.TMP / .new-* file is left.
param([Parameter(Mandatory = $true)][string]$Exe, [int]$N = 60, [switch]$Scanner)
$d = Split-Path -Parent $Exe
$sd = Join-Path $d 'st\Git Client'
if (Test-Path $sd) { Remove-Item -Recurse -Force $sd }
$procs = @()
foreach ($tag in 'A', 'B', 'C') {
    $procs += Start-Process -FilePath $Exe -ArgumentList 'stress', $tag, $N -NoNewWindow -PassThru -RedirectStandardOutput (Join-Path $d "stress_$tag.txt")
}
if ($Scanner) { $scan = Start-Process -FilePath $Exe -ArgumentList 'stress', 'scan', 60000 -NoNewWindow -PassThru -RedirectStandardOutput (Join-Path $d 'stress_scan.txt') }
foreach ($p in $procs) {
    if (-not $p.WaitForExit(600000)) { $p.Kill(); 'KILLED' }
}
if ($Scanner) { if (-not $scan.WaitForExit(90000)) { $scan.Kill() }; Get-Content (Join-Path $d 'stress_scan.txt') }
foreach ($tag in 'A', 'B', 'C') { Get-Content (Join-Path $d "stress_$tag.txt") }
$v = Start-Process -FilePath $Exe -ArgumentList 'verify' -NoNewWindow -PassThru -RedirectStandardOutput (Join-Path $d 'stress_verify.txt')
$v.WaitForExit(120000) | Out-Null
Get-Content (Join-Path $d 'stress_verify.txt')
"verify exit $($v.ExitCode) (0 = nothing lost, no false failure, no litter)"
