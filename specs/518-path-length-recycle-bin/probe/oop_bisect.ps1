param([string]$Out, [string]$Mode = 'local')
$d = Split-Path -Parent $MyInvocation.MyCommand.Path
$base = $env:TEMP + '\tc518oop'
$sid = [System.Security.Principal.WindowsIdentity]::GetCurrent().User.Value
$bin = $base.Substring(0, 2) + '\$Recycle.Bin\' + $sid
[void][IO.Directory]::CreateDirectory($base)
$lines = @()
$k = 0
function Try1([int]$n, [int]$seg) {
    $script:k++
    $b = $base + '\t' + $script:k
    $t = $d + '\b.txt'
    cmd /c ('""' + $d + '\oop_lpa.exe" ' + $Mode + ' ' + $n + ' "' + $b + '" 1 ' + $seg + ' > "' + $t + '" 2>&1"')
    $o = (Get-Content -LiteralPath $t) -join ' / '
    $comps = if ($o -match 'comps=(\d+)') { [int]$Matches[1] } else { -1 }
    $ok = $o -match 'exists after=0'
    return @($ok, $comps)
}
foreach ($seg in @(5, 10, 20, 50, 100, 200, 255)) {
    $lo = 0; $loC = 0; $hi = 0; $hiC = 0
    $r = Try1 280 $seg
    if (-not $r[0]) { $lines += ("seg $seg : 280 refused (comps " + $r[1] + ")"); continue }
    $lo = 280; $loC = $r[1]
    $hi = 8000
    $r = Try1 $hi $seg
    if ($r[0]) { $lines += ("seg $seg : 8000 recycled (comps " + $r[1] + ")"); continue }
    $hiC = $r[1]
    while ($hi - $lo -gt 8) {
        $m = [int](($lo + $hi) / 2)
        $r = Try1 $m $seg
        if ($r[0]) { $lo = $m; $loC = $r[1] } else { $hi = $m; $hiC = $r[1] }
    }
    $lines += ("seg $seg : recycled at $lo units ($loC comps), refused at $hi units ($hiC comps)")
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
$lines += ('base ' + $base + ' (' + $base.Length + ' units)')
$lines | Set-Content -LiteralPath $Out -Encoding UTF8
