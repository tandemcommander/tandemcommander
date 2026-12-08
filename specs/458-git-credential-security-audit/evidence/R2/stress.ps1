# Two (or three) processes x 4 threads add users through the verbatim GcCredStoreUpdate into one
# store in this folder's "stress" subfolder; optional "scanner" process. Then every successful add
# must be in the store (no lost update) and no left copy may stay.
param([int]$N = 60, [switch]$Scanner)
$d = Split-Path -Parent $MyInvocation.MyCommand.Path
$exe = Join-Path $d 'store.exe'
$sd = Join-Path $d 'stress'
if (Test-Path $sd) { Remove-Item -Recurse -Force $sd }
$procs = @()
foreach ($tag in 'A', 'B', 'C') {
    $procs += Start-Process -FilePath $exe -ArgumentList 'stress', $tag, $N -NoNewWindow -PassThru -RedirectStandardOutput (Join-Path $d "stress_$tag.txt")
}
if ($Scanner) { $scan = Start-Process -FilePath $exe -ArgumentList 'stress', 'scan', 60000 -NoNewWindow -PassThru -RedirectStandardOutput (Join-Path $d 'stress_scan.txt') }
$fails = 0
foreach ($p in $procs) {
    if (-not $p.WaitForExit(420000)) { $p.Kill(); 'KILLED' }
    $fails += $p.ExitCode
}
if ($Scanner) { if (-not $scan.WaitForExit(90000)) { $scan.Kill() }; Get-Content (Join-Path $d 'stress_scan.txt') }
foreach ($tag in 'A', 'B', 'C') { Get-Content (Join-Path $d "stress_$tag.txt") }
$expected = 3 * 4 * $N - $fails
$v = Start-Process -FilePath $exe -ArgumentList 'verify', $expected -NoNewWindow -PassThru -RedirectStandardOutput (Join-Path $d 'stress_verify.txt')
$v.WaitForExit(120000) | Out-Null
Get-Content (Join-Path $d 'stress_verify.txt')
"failed updates $fails ; verify exit $($v.ExitCode) (0 = every successful add is in the store)"
