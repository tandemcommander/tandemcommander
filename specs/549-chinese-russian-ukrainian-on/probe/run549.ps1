<#
.SYNOPSIS
    Feature 549, on the host: every window ui546_probe.ps1 can open, in one language, on hidden desktops.
.DESCRIPTION
    The portable Release tree is copied below %TEMP%\549 (private configuration), the windows are split into four
    groups that run at the same time, each on its own hidden desktop. Result: <Out>\<Label>.txt with the rows and
    the CLIP lines (texts that do not fit their control), pictures in <Out>\<Label>.
    -Points 12  first gives all dialogs of the copy the font of 150 % (scale549.py), 16 = 200 %.
    The probe judges letters lost in a code page only by -Words; here (UTF-8 machine or not) the texts and
    pictures count. The Sandbox runs are sbx549.ps1.
#>
param(
    [Parameter(Mandatory = $true)][string]$Language,
    [Parameter(Mandatory = $true)][string]$Out,
    [string]$Tree = 'build\tandemcommander\Release_x64_portable',
    [string]$Data, [switch]$Dark, [int]$Points = 8, [string]$Only = '', [switch]$NoShots
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..\..')).Path
[void][IO.Directory]::CreateDirectory($Out); $Out = (Resolve-Path -LiteralPath $Out).Path
$work = Join-Path $env:TEMP '549'; [void][IO.Directory]::CreateDirectory($work)
$label = $Language + $(if ($Dark) { '_dark' } else { '_light' }) + $(if ($Points -ne 8) { '_' + $Points })
$rx = switch ($Language) { 'chinesesimplified' { '[\u4E00-\u9FFF]' } 'ukrainian' { '[\u0400-\u04FF]' } 'russian' { '[\u0400-\u04FF]' } default { '[\u0080-\uFFFF]' } }
$groups = if ($Only) { @($Only) } else { @('ABOUT,CFG,CORECFG,COREMSG,VIEW', 'CORE,CORE2,DISKMAP,FILECOMP,RENAMER', 'ZIP,7ZIP,TAR,UNCAB,UNISO,CHECKSUM,CODEVIEW,MDVIEW', 'DBVIEWER,PEVIEWER,PICTVIEW,REGEDT,UNDELETE,GITCLIENT,FOLDERS,PORTABLES,SFTP,FTP') }
if (-not $Data) { $Data = Join-Path $work 'data'; if (-not (Test-Path -LiteralPath $Data)) { & python -I (Join-Path $repo 'specs\546-loadstr-ui-letters\probe\mkfix546.py') data $Data 'C:\Program Files\7-Zip\7z.exe' | Out-Null; & python -I (Join-Path $PSScriptRoot 'mkdata549.py') $Data } }
$rows = Join-Path $work ('rows_' + $Language + '.txt')
& python -I (Join-Path $repo 'specs\546-loadstr-ui-letters\probe\mkfix546.py') rows $Tree ($Language + '.slg') 1252 $rows | Out-Null
$salt = 0; foreach ($c in $label.ToCharArray()) { $salt = ($salt * 7 + [int]$c) % 300 }
$jobs = @(); $k = 0
foreach ($g in $groups) {
    $k++; $t = Join-Path $work ('t_' + $label + $k)
    & robocopy.exe $Tree $t /MIR /XD settings /NFL /NDL /NJH /NJS /NP | Out-Null
    if ($Points -ne 8) { & python -I (Join-Path $PSScriptRoot 'scale549.py') $t ($Language + '.slg') $Points | Out-Null }
    $o = Join-Path $Out ('part_{0}_{1}.txt' -f $label, $k)
    if (Test-Path -LiteralPath $o) { Remove-Item -LiteralPath $o -Confirm:$false }
    $c = 'powershell -NoProfile -ExecutionPolicy Bypass -File {0}\specs\546-loadstr-ui-letters\probe\ui546_probe.ps1 -Tree {1} -Data {2} -Words {3} -Tag {4}{5} -Language {6}.slg -HasRx {7} -OutFile {8} -Only {9} -Port {10} -Clip -ClipPoints {11}{12}{13}' -f $repo, $t, $Data, $rows, $label, $k, $Language, $rx, $o, $g, (21000 + $salt * 4 + $k), $Points, $(if ($Dark) { ' -Dark' }), $(if (-not $NoShots) { ' -Shots ' + (Join-Path $Out ($label + '\g' + $k)) })
    $jobs += Start-Process powershell -PassThru -WindowStyle Hidden -ArgumentList ('-NoProfile -ExecutionPolicy Bypass -File {0}\tools\run_on_hidden_desktop.ps1 -WaitSeconds 1100 -Log {1} -CommandLine "{2}"' -f $repo, (Join-Path $Out ('log_{0}_{1}.txt' -f $label, $k)), $c)
    Start-Sleep -Milliseconds 700
}
$jobs | Wait-Process -Timeout 1200 -ErrorAction SilentlyContinue
$all = @(); $k = 0
foreach ($g in $groups) { $k++; $o = Join-Path $Out ('part_{0}_{1}.txt' -f $label, $k); if (Test-Path -LiteralPath $o) { $all += [IO.File]::ReadAllLines($o); Remove-Item -LiteralPath $o -Confirm:$false } else { $all += "GROUP $k FAIL no result" }; Remove-Item -LiteralPath (Join-Path $work ('t_' + $label + $k)) -Recurse -Force -Confirm:$false -ErrorAction SilentlyContinue }
[IO.File]::WriteAllLines((Join-Path $Out ($label + $(if ($Only) { '_only' }) + '.txt')), [string[]]$all)
$all | Where-Object { $_ -match '^Rows|GROUP|PROBE ERROR' }
$all | Where-Object { $_ -match '^\S+ .* FAIL ' } | ForEach-Object { $_.Substring(0, [Math]::Min(300, $_.Length)) }
'CLIP lines: ' + @($all | Where-Object { $_ -match '^\s+CLIP ' }).Count
