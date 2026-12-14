param([string]$Exe, [string]$Fixtures, [string]$OutDir)
# Feature 482: runs the ASan harness on every fixture; prints per file: refused / opened / ASAN heap-buffer-overflow.
# With -OutDir, the harness's whole output per file is saved there (<name>.txt) to compare cell bytes of two builds.
if ($OutDir) { New-Item -ItemType Directory -Force $OutDir | Out-Null }
Get-ChildItem -LiteralPath $Fixtures -Filter *.dbf | Sort-Object Name | ForEach-Object {
    $out = & $Exe $_.FullName 2>&1 | Out-String
    if ($OutDir) {
        # keep only the harness's own lines (ASan's report holds addresses that differ per run)
        ($out -split "`r?`n" | Where-Object { $_ -match '^(status=|refused|recordSize=|GetRecord=|field |  bytes:|opened)' }) -join "`r`n" |
            Set-Content -LiteralPath (Join-Path $OutDir ($_.Name + '.txt')) -Encoding ascii
    }
    $verdict = if ($out -match 'refused') { 'refused' }
               elseif ($out -match 'heap-buffer-overflow') { 'ASAN heap-buffer-overflow' }
               elseif ($out -match 'ERROR: AddressSanitizer: (\S+)') { "ASAN $($Matches[1])" }
               elseif ($out -match 'opened, all reads done') { 'opened, reads inside the record' }
               else { 'other: ' + ($out -replace '\s+', ' ').Substring(0, [Math]::Min(200, $out.Length)) }
    "{0,-30} {1}" -f $_.Name, $verdict
}
