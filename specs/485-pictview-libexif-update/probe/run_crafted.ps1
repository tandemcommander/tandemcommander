# SPDX-FileCopyrightText: 2026 Tandem Commander contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Runs every crafted input (make_cve_inputs.py) through one harness build and prints one row per
# file: PASS = parsed without an ASan error or exception, CRASH = the first error line.
#   -Harness  exif_asan_harness.exe of one library build
#   -Inputs   the folder make_cve_inputs.py wrote
param(
    [Parameter(Mandatory = $true)][string]$Harness,
    [Parameter(Mandatory = $true)][string]$Inputs
)
$pass = 0; $crash = 0
foreach ($f in Get-ChildItem $Inputs | Sort-Object Name) {
    $out = & $Harness file $f.FullName 2>&1 | Out-String
    $code = $LASTEXITCODE
    $err = ($out -split "`n" | Where-Object { $_ -match 'ERROR: AddressSanitizer|CRASH \(exception' } | Select-Object -First 1)
    $where = ($out -split "`n" | Where-Object { $_ -match '^\s+#[0-2] .* in (exif|mnote)_' } | Select-Object -First 1)
    if ($code -eq 0 -and $out -match 'ok,') {
        $pass++
        '{0,-24} PASS  {1}' -f $f.Name, (($out -split "`n" | Where-Object { $_ -match 'ok,' }) -join '').Trim()
    }
    else {
        $crash++
        '{0,-24} CRASH exit 0x{1:X8} {2} {3}' -f $f.Name, $code, ("$err".Trim() -replace '==\d+==', '' -replace ' on (unknown )?address.*', ''), (("$where" -replace '.* in ', '' -replace 'D:\\Projects\\tandemcommander\\', '' -replace 'C:\\Users\\[^ ]*\\', '')).Trim()
    }
}
"TOTAL: PASS $pass / CRASH $crash"
