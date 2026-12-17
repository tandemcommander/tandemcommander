<#
.SYNOPSIS
    Feature 505: runs the regression probes of the ISO plug-in area (research.md R4) one after another, each
    through tools\run_on_hidden_desktop.ps1, into <OutDir>\regress_<NNN><Suffix>.txt, and prints one summary
    line a probe (its "Rows:" line).

.DESCRIPTION
    Run from the repository root (PowerShell): -Exe the program, -Suffix '' (after) or '_main' (the build of
    main), -Img366 the folder of img366.py's images (specs\366-uniso-form2-files\probe\img366.py).
    -Only takes probe numbers ("334,336f"). 336f = iso336_probe -FoldersOff. -Img367 the folder of
    img367.py's images (specs\367-uniso-form2-unmarked\probe\img367.py). 337r = 367's iso337_r367_probe.
    -MainExe: each probe also runs with the build of main right after (suffix '_main'). A probe is not run
    while a tandemcommander.exe runs (NOT RUN line).

.NOTES
    Windows PowerShell 5.1; pure ASCII.
#>
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Suffix = '',
    [string]$OutDir = 'specs\505-uniso-hfs-listed-track\probe',
    [string]$Img366,
    [string]$Img367,
    [string]$MainExe,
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
    # review 1 (M1): the other probes of the area whose rows reach CISOImage::UnpackFile or a changed reader
    '327'  = 'specs\327-uniso-safe-names\probe\iso327_probe.ps1'
    '328'  = 'specs\328-uniso-refused-entry\probe\iso328_probe.ps1'
    '335'  = 'specs\335-uniso-raw-track-lost\probe\iso335_probe.ps1'
    '337'  = 'specs\337-uniso-form2-partial\probe\iso337_probe.ps1'
    '337r' = 'specs\367-uniso-form2-unmarked\probe\iso337_r367_probe.ps1'
    '338'  = 'specs\338-uniso-skip-fails-unpack\probe\iso338_probe.ps1'
    '340'  = 'specs\340-nrg-session-count\probe\iso340_probe.ps1'
    '352'  = 'specs\352-uniso-ccd-session-bounds\probe\iso352_probe.ps1'
    '353'  = 'specs\353-uniso-noccd-sessions\probe\iso353_probe.ps1'
    '354'  = 'specs\354-uniso-cooked-sessions\probe\iso354_probe.ps1'
    '355'  = 'specs\355-uniso-raw-sessions\probe\iso355_probe.ps1'
    '358'  = 'specs\358-uniso-udf-vat-missing\probe\iso358_probe.ps1'
    '359'  = 'specs\359-uniso-udf-vat-cut\probe\iso359_probe.ps1'
    '360'  = 'specs\360-uniso-udf-vat-bound\probe\iso360_probe.ps1'
    '361'  = 'specs\361-uniso-udf-entry-bound\probe\iso361_probe.ps1'
    '362'  = 'specs\362-uniso-udf-folder-no-descs\probe\iso362_probe.ps1'
    '363'  = 'specs\363-uniso-udf-fid-bound\probe\iso363_probe.ps1'
    '364'  = 'specs\364-uniso-udf-folder-extents\probe\iso364_probe.ps1'
    '365'  = 'specs\365-nrg-ccd-track-tables\probe\iso365_probe.ps1'
    '367'  = 'specs\367-uniso-form2-unmarked\probe\iso367_probe.ps1'
    '370'  = 'specs\370-nrg-info-sessions\probe\iso370_probe.ps1'
    '377'  = 'specs\377-uniso-udf-metadata-order\probe\iso377_probe.ps1'
    '378'  = 'specs\378-uniso-udf-partition-maps\probe\iso378_probe.ps1'
    '401'  = 'specs\401-uniso-share-length\probe\iso401_probe.ps1'
    '402'  = 'specs\402-uniso-xbox-name-bound\probe\iso402_probe.ps1'
    '403'  = 'specs\403-uniso-dir-length\probe\iso403_probe.ps1'
    '475'  = 'specs\475-uniso-dmg-adc-bounds\probe\dmg475_probe.ps1'
    '484'  = 'specs\484-uniso-isz-header\probe\isz484_probe.ps1'
    '492'  = 'specs\492-uniso-met-again-mark\probe\iso492_probe.ps1'
    '499'  = 'specs\499-nrg-audio-names\probe\nrg499_probe.ps1'
    '501'  = 'specs\501-nrg-etnf-bounds\probe\nrg501_probe.ps1'
    '502'  = 'specs\502-nrg-cuex-index-records\probe\nrg502_probe.ps1'
    # feature 509 (review 2, N1): the flat listing of a multi-session image keeps an image with an earlier
    # session's UDF / HFS+ part (505's iso505_probe R-FLAT expects the deletion of before 509)
    '509'  = 'specs\509-uniso-flat-earlier-hfs\probe\iso509_probe.ps1'
}
# -MainExe: each probe runs with -Exe (suffix -Suffix) and then with -MainExe (suffix '_main'), so the pairs
# finished are complete even when a run is cut short
$runs = @(, @($Exe, $Suffix))
if ($MainExe) { $runs += , @($MainExe, '_main') }
foreach ($k in $probes.Keys) {
    if ($Only -and ($Only -notcontains $k)) { continue }
    foreach ($run in $runs) {
        $log = Join-Path $OutDir ('regress_{0}{1}.txt' -f $k, $run[1])
        if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output ('{0}{1}: NOT RUN (tandemcommander.exe runs)' -f $k, $run[1]); continue }
        $extra = ''
        if ($k -eq '336f') { $extra = ' -FoldersOff' }
        if ($k -eq '366') {
            if (-not $Img366) { Write-Output ('{0}: NOT RUN (no -Img366)' -f $k); continue }
            $extra = (' -ImgDir "{0}" -Lib {1}' -f $Img366, $lib)
        }
        if ($k -eq '367') {
            if (-not $Img367) { Write-Output ('{0}: NOT RUN (no -Img367)' -f $k); continue }
            $extra = (' -ImgDir "{0}" -Lib {1}' -f $Img367, $lib)
        }
        $cmd = ('powershell -NoProfile -ExecutionPolicy Bypass -File {0} -Exe "{1}" -Label regress505{2}{3}' -f $probes[$k], $run[0], $run[1], $extra)
        $sw = [Diagnostics.Stopwatch]::StartNew()
        & powershell -NoProfile -ExecutionPolicy Bypass -File tools\run_on_hidden_desktop.ps1 -Log $log -CommandLine $cmd *> $null
        $rows = @(Get-Content -LiteralPath $log -ErrorAction SilentlyContinue | Where-Object { $_ -match '^Rows:|^REFUSED' }) | Select-Object -Last 1
        Write-Output ('{0}{1}: {2} ({3:N0} s)' -f $k, $run[1], $rows, $sw.Elapsed.TotalSeconds)
    }
}
