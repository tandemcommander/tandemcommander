<#
Runs INSIDE Windows Sandbox (user session) for feature 546, started by sbx546.ps1 on the host: copies the
shared trees to the local disk and runs ui546_probe.ps1 with the Czech language for the new build and the one
before, in parallel groups of windows, and saltests --texts546. Results go to C:\out.
#>
param([Parameter(Mandatory = $true)][string]$Page, [string]$Only = '', [string]$Builds = 'new,base')
$ErrorActionPreference = 'Continue'
$env:TC_PROBE_ALLOW_VISIBLE_DESKTOP = '1'
$log = 'C:\out\in_' + $Page + '.log'
"start $(Get-Date -Format s) ACP $([Text.Encoding]::Default.CodePage)" | Out-File $log -Encoding utf8
$groups = if ($Only) { @($Only) } else { @('ABOUT,CFG,CORECFG,COREMSG,VIEW', 'CORE,CORE2,DISKMAP,FILECOMP,RENAMER', 'ZIP,7ZIP,TAR,UNCAB,UNISO,CHECKSUM,CODEVIEW,MDVIEW', 'DBVIEWER,PEVIEWER,PICTVIEW,REGEDT,UNDELETE,GITCLIENT,FOLDERS,PORTABLES,SFTP,FTP') }
$hasRx = '[\u010C\u010D\u010E\u010F\u011A\u011B\u0147\u0148\u0158\u0159\u0160\u0161\u0164\u0165\u016E\u016F\u017D\u017E]'
foreach ($b in $Builds -split ',') {
    $jobs = @(); $k = 0
    foreach ($g in $groups) {
        $k++; $tree = $env:TEMP + '\t_' + $b + $k
        if (-not (Test-Path $tree)) { robocopy ('C:\in\' + $b) $tree /E /NFL /NDL /NJH /NJS | Out-Null }
        $o = 'C:\out\part_{0}_{1}_{2}.txt' -f $b, $Page, $k
        # a hidden desktop for each group: the groups run at the same time
        $c = 'powershell -NoProfile -ExecutionPolicy Bypass -File C:\repo\specs\546-loadstr-ui-letters\probe\ui546_probe.ps1 -Tree {0} -Data C:\in\data -Words C:\in\rows\rows_{1}.txt -Tag {2}{3} -Language czech.slg -HasRx {4} -OutFile {5} -Only {6} -Shots C:\out\shots_{2}_{1} -Port {7} -Python C:\in\py\python.exe' -f $tree, $Page, $b, $k, $hasRx, $o, $g, (21600 + $k)
        $jobs += Start-Process powershell -PassThru -WindowStyle Hidden -ArgumentList ('-NoProfile -ExecutionPolicy Bypass -File C:\repo\tools\run_on_hidden_desktop.ps1 -WaitSeconds 1100 -Log C:\out\log_{0}_{1}_{2}.txt -CommandLine "{3}"' -f $b, $Page, $k, $c)
        Start-Sleep -Seconds 1
    }
    $jobs | Wait-Process -Timeout 1200 -ErrorAction SilentlyContinue
    $all = @(); $k = 0
    foreach ($g in $groups) { $k++; $o = 'C:\out\part_{0}_{1}_{2}.txt' -f $b, $Page, $k; if (Test-Path $o) { $all += [IO.File]::ReadAllLines($o) } else { $all += 'GROUP ' + $k + ' FAIL no result' } }
    [IO.File]::WriteAllLines(('C:\out\{0}_{1}.txt' -f $b, $Page), [string[]]$all)
    "$b done $(Get-Date -Format s)" | Out-File -Append $log -Encoding utf8
}
& C:\in\saltests\saltests.exe --texts546 2>&1 | Out-File ('C:\out\saltests_' + $Page + '.txt') -Encoding utf8
"end $(Get-Date -Format s)" | Out-File -Append $log -Encoding utf8
