<#
.SYNOPSIS
    Feature 505: runs the regression probes of the ISO plug-in area (research.md R4) one after another, each
    through tools\run_on_hidden_desktop.ps1, into <OutDir>\regress_<NNN><Suffix>.txt, and prints one summary
    line a probe (its "Rows:" line).

.DESCRIPTION
    Run from the repository root (PowerShell): -Exe the program, -Suffix '' (after) or '_main' (the build of
    main), -Img366 the folder of img366.py's images (specs\366-uniso-form2-files\probe\img366.py).
    -Only takes probe numbers ("334,336f"). 336f = iso336_probe -FoldersOff.

.NOTES
    Windows PowerShell 5.1; pure ASCII.
#>
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Suffix = '',
    [string]$OutDir = 'specs\505-uniso-hfs-listed-track\probe',
    [string]$Img366,
    [string[]]$Only
)
$ErrorActionPreference = 'Stop'
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
$lib = 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1'
$probes = [ordered]@{
    '322'  = 'specs\322-uniso-hfs-btree-joliet\probe\iso322_probe.ps1'
    '329'  = 'specs\329-uniso-other-readers-refused\probe\iso329_probe.ps1'
    '330'  = 'specs\330-iso-unreadable-folder\probe\iso330_probe.ps1'
    '332'  = 'specs\332-uniso-hfs-skipped-records\probe\iso332_probe.ps1'
    '333'  = 'specs\333-uniso-hfs-part-missing\probe\iso333_probe.ps1'
    '334'  = 'specs\334-uniso-session-missing\probe\iso334_probe.ps1'
    '336'  = 'specs\336-uniso-form2-uncovered\probe\iso336_probe.ps1'
    '336f' = 'specs\336-uniso-form2-uncovered\probe\iso336_probe.ps1'
    '339'  = 'specs\339-uniso-hfs-fork-content\probe\iso339_probe.ps1'
    '349'  = 'specs\349-uniso-hfs-folder-order\probe\iso349_probe.ps1'
    '356'  = 'specs\356-uniso-udf-rest\probe\iso356_probe.ps1'
    '366'  = 'specs\366-uniso-form2-files\probe\iso366_probe.ps1'
    '368'  = 'specs\368-uniso-multi-extent\probe\iso368_probe.ps1'
    '400'  = 'specs\400-uniso-walk-after-unreadable\probe\iso400_probe.ps1'
    '500'  = 'specs\500-uniso-hfs-hard-links\probe\iso500_probe.ps1'
}
foreach ($k in $probes.Keys) {
    if ($Only -and ($Only -notcontains $k)) { continue }
    $log = Join-Path $OutDir ('regress_{0}{1}.txt' -f $k, $Suffix)
    $extra = ''
    if ($k -eq '336f') { $extra = ' -FoldersOff' }
    if ($k -eq '366') {
        if (-not $Img366) { Write-Output ('{0}: NOT RUN (no -Img366)' -f $k); continue }
        $extra = (' -ImgDir "{0}" -Lib {1}' -f $Img366, $lib)
    }
    $cmd = ('powershell -NoProfile -ExecutionPolicy Bypass -File {0} -Exe "{1}" -Label regress505{2}{3}' -f $probes[$k], $Exe, $Suffix, $extra)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    & powershell -NoProfile -ExecutionPolicy Bypass -File tools\run_on_hidden_desktop.ps1 -Log $log -CommandLine $cmd *> $null
    $rows = @(Get-Content -LiteralPath $log -ErrorAction SilentlyContinue | Where-Object { $_ -match '^Rows:' }) | Select-Object -Last 1
    Write-Output ('{0}: {1} ({2:N0} s)' -f $k, $rows, $sw.Elapsed.TotalSeconds)
}
