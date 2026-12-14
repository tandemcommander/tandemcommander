# SPDX-FileCopyrightText: 2026 Tandem Commander contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Mutation run: one harness process per seed, in parallel; each prints its last line (the
# "done ... no crash" line, or the CRASH line and the ASan error).
#   -Harness     exif_asan_harness.exe of one library build
#   -Seeds       the list of seed files (one path per line)
#   -Iterations  mutants per process
#   -SeedValues  the PRNG seeds (one process each)
param(
    [Parameter(Mandatory = $true)][string]$Harness,
    [Parameter(Mandatory = $true)][string]$Seeds,
    [long]$Iterations = 250000,
    [int[]]$SeedValues = @(1, 2, 3, 4)
)
$jobs = foreach ($s in $SeedValues) {
    Start-Job -ArgumentList $Harness, $Seeds, $Iterations, $s -ScriptBlock {
        param($h, $l, $n, $s)
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $out = & $h fuzz $l $n $s 2>&1 | Out-String
        $lines = $out -split "`n"
        $last = ($lines | Where-Object { $_ -match 'done:|CRASH' } | Select-Object -First 1)
        $err = ($lines | Where-Object { $_ -match 'ERROR: AddressSanitizer' } | Select-Object -First 1)
        $at = ($lines | Where-Object { $_ -match '^\s+#[0-2] .* in (exif|mnote)_' } | Select-Object -First 1)
        '{0,-3} {1,8:N0} s  {2} {3} {4}' -f $s, $sw.Elapsed.TotalSeconds, "$last".Trim(), ("$err".Trim() -replace '==\d+==', '' -replace ' on (unknown )?address.*', ''), ("$at" -replace '.* in ', '' -replace 'D:\\Projects\\tandemcommander\\', '').Trim()
    }
}
$jobs | Wait-Job | Receive-Job
$jobs | Remove-Job
