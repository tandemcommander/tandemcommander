param([string]$Match = 'tcrbm', [switch]$Purge)
# Lists (and with -Purge removes) the Recycle Bin entries of the current user whose original path
# contains $Match - only the fixtures of this measurement. Reads the $I files (format 2).
$sid = [System.Security.Principal.WindowsIdentity]::GetCurrent().User.Value
foreach ($drive in 'C:', 'D:') {
    $bin = Join-Path $drive ('$Recycle.Bin\' + $sid)
    if (-not (Test-Path -LiteralPath $bin)) { continue }
    Get-ChildItem -LiteralPath $bin -Force -Filter '$I*' | ForEach-Object {
        $b = [System.IO.File]::ReadAllBytes($_.FullName)
        if ($b.Length -lt 28) { return }
        $ver = [BitConverter]::ToInt64($b, 0)
        if ($ver -eq 2) { $n = [BitConverter]::ToInt32($b, 24); $p = [System.Text.Encoding]::Unicode.GetString($b, 28, [Math]::Max(0, ($n - 1) * 2)) }
        else { $p = [System.Text.Encoding]::Unicode.GetString($b, 24, $b.Length - 24).TrimEnd([char]0) }
        if ($p -notlike "*$Match*") { return }
        $r = Join-Path $bin ('$R' + $_.Name.Substring(2))
        "{0} len={1} {2}" -f $_.Name, $p.Length, ($(if ($p.Length -gt 140) { $p.Substring(0, 70) + ' ... ' + $p.Substring($p.Length - 60) } else { $p }))
        if ($Purge) {
            if (Test-Path -LiteralPath $r) { cmd /c rmdir /s /q "\\?\$r" 2>$null; if (Test-Path -LiteralPath $r) { Remove-Item -LiteralPath $r -Force -Recurse -ErrorAction SilentlyContinue } }
            Remove-Item -LiteralPath $_.FullName -Force
        }
    }
}
