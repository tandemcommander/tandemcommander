<#
Runs INSIDE Windows Sandbox (user session) for feature 549, started by sbx549.ps1 on the host: runs ui546_probe.ps1
in each language, four groups of windows at the same time. Results go to C:\out.
#>
param([Parameter(Mandatory = $true)][string]$Page, [string]$Only = '', [string]$Languages = 'russian,ukrainian,chinesesimplified')
$ErrorActionPreference = 'Continue'
$env:TC_PROBE_ALLOW_VISIBLE_DESKTOP = '1'
$log = 'C:\out\in_' + $Page + '.log'
"start $(Get-Date -Format s) ACP $([Text.Encoding]::Default.CodePage)" | Out-File $log -Encoding utf8
$groups = if ($Only) { @($Only) } else { @('ABOUT,CFG,CORECFG,COREMSG,VIEW', 'CORE,CORE2,DISKMAP,FILECOMP,RENAMER', 'ZIP,7ZIP,TAR,UNCAB,UNISO,CHECKSUM,CODEVIEW,MDVIEW', 'DBVIEWER,PEVIEWER,PICTVIEW,REGEDT,UNDELETE,GITCLIENT,FOLDERS,PORTABLES,SFTP,FTP') }
foreach ($b in $Languages -split ',') {
    $hasRx = if ($b -eq 'chinesesimplified') { '[\u4E00-\u9FFF]' } else { '[\u0400-\u04FF]' }
    $jobs = @(); $k = 0
    foreach ($g in $groups) {
        $k++; $tree = $env:TEMP + '\t_' + $k
        robocopy 'C:\in\new' $tree /MIR /NFL /NDL /NJH /NJS | Out-Null
        $o = 'C:\out\part_{0}_{1}_{2}.txt' -f $b, $Page, $k
        # a hidden desktop for each group: the groups run at the same time
        $c = 'powershell -NoProfile -ExecutionPolicy Bypass -File C:\repo\specs\546-loadstr-ui-letters\probe\ui546_probe.ps1 -Tree {0} -Data C:\in\data -Words C:\in\rows\{2}_{1}.txt -Tag {2}{3} -Language {2}.slg -HasRx {4} -OutFile {5} -Only {6} -Shots C:\out\shots_{2}_{1} -Port {7} -Python C:\in\py\python.exe' -f $tree, $Page, $b, $k, $hasRx, $o, $g, (21600 + $k)
        $jobs += Start-Process powershell -PassThru -WindowStyle Hidden -ArgumentList ('-NoProfile -ExecutionPolicy Bypass -File C:\repo\tools\run_on_hidden_desktop.ps1 -WaitSeconds 1100 -Log C:\out\log_{0}_{1}_{2}.txt -CommandLine "{3}"' -f $b, $Page, $k, $c)
        Start-Sleep -Seconds 1
    }
    $jobs | Wait-Process -Timeout 1200 -ErrorAction SilentlyContinue
    $all = @(); $k = 0
    foreach ($g in $groups) { $k++; $o = 'C:\out\part_{0}_{1}_{2}.txt' -f $b, $Page, $k; if (Test-Path $o) { $all += [IO.File]::ReadAllLines($o) } else { $all += 'GROUP ' + $k + ' FAIL no result' } }
    [IO.File]::WriteAllLines(('C:\out\{0}_{1}.txt' -f $b, $Page), [string[]]$all)
    "$b done $(Get-Date -Format s)" | Out-File -Append $log -Encoding utf8
}
"end $(Get-Date -Format s)" | Out-File -Append $log -Encoding utf8
