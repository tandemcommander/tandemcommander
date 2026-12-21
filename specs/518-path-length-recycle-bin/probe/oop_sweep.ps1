param([string]$Out, [string]$Mode = 'local')
$d = Split-Path -Parent $MyInvocation.MyCommand.Path
$base = $env:TEMP + '\tc518oop'
$sid = [System.Security.Principal.WindowsIdentity]::GetCurrent().User.Value
$bin = $base.Substring(0, 2) + '\$Recycle.Bin\' + $sid
[void][IO.Directory]::CreateDirectory($base)
$lines = @()
$k = 0
$cases = @()
foreach ($u in 250..290) { $cases += ,@($u, 8) }
foreach ($u in @(1000, 3000)) { $cases += ,@($u, 200) }
foreach ($c in $cases) {
    $k++
    $b = $base + '\t' + $k
    $t = $d + '\s.txt'
    cmd /c ('""' + $d + '\oop_lpa.exe" ' + $Mode + ' ' + $c[0] + ' "' + $b + '" 1 ' + $c[1] + ' > "' + $t + '" 2>&1"')
    $o = (Get-Content -LiteralPath $t) -join ' / '
    $short = if ($o -match 'short=(\d+)') { $Matches[1] } else { '?' }
    $comps = if ($o -match 'comps=(\d+)') { $Matches[1] } else { '?' }
    $ok = if ($o -match 'exists after=0') { 'recycled' } elseif ($o -match 'exists after=1') { 'refused' } else { 'error: ' + $o }
    $lines += ('seg {0} units {1} separators {2} short {3}: {4}' -f $c[1], $c[0], $comps, $short, $ok)
}
foreach ($f in @(Get-ChildItem -LiteralPath $bin -Force -Filter '$I*' -ErrorAction SilentlyContinue)) {
    $by = [IO.File]::ReadAllBytes($f.FullName)
    if ($by.Length -lt 28) { continue }
    $cnt = [BitConverter]::ToInt32($by, 24)
    $p = [Text.Encoding]::Unicode.GetString($by, 28, [Math]::Max(0, ($cnt - 1) * 2))
    if ($p.StartsWith('\\?\')) { $p = $p.Substring(4) }
    if ($p.StartsWith($base + '\', [StringComparison]::OrdinalIgnoreCase)) {
        $r = Join-Path $bin ('$R' + $f.Name.Substring(2))
        if ([IO.Directory]::Exists('\\?\' + $r)) { [IO.Directory]::Delete('\\?\' + $r, $true) } elseif ([IO.File]::Exists('\\?\' + $r)) { [IO.File]::Delete('\\?\' + $r) }
        Remove-Item -LiteralPath $f.FullName -Force
    }
}
if ([IO.Directory]::Exists('\\?\' + $base)) { [IO.Directory]::Delete('\\?\' + $base, $true) }
$lines | Set-Content -LiteralPath $Out -Encoding UTF8
