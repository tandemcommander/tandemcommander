# Feature 512 probes: which running tandemcommander.exe counts as a foreign copy that shares the
# probes' registry key (HKCU\Software\Tandem Commander). The portable edition (feature 428) keeps
# its configuration in a private hive persisted to <program>\settings\tandemcommander.reg and
# never touches that key, so the maintainer may keep it open while probes run (measured
# 2026-12-17: fix-log *The maintainer's portable copy and the probes' guard*). A copy counts as
# portable only when its folder has both README-portable.txt and settings\tandemcommander.reg;
# a copy whose path cannot be read, or without that marker, is foreign. Pure ASCII.
function Test-Tc512PortableCopy([string]$Path) {
    if (-not $Path) { return $false }
    $d = Split-Path -Parent $Path
    return (Test-Path -LiteralPath (Join-Path $d 'README-portable.txt')) -and (Test-Path -LiteralPath (Join-Path $d 'settings\tandemcommander.reg'))
}
# the running tandemcommander.exe processes that share the key (every copy but the portable edition)
function Get-Tc512KeyCopies {
    $r = @()
    foreach ($p in @(Get-Process tandemcommander -ErrorAction SilentlyContinue)) {
        $path = $null; try { $path = $p.Path } catch { }
        if (-not (Test-Tc512PortableCopy $path)) { $r += $p }
    }
    return $r # callers wrap it in @() - an empty result is then an empty array
}
