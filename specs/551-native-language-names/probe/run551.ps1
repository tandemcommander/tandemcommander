<#
.SYNOPSIS
    Feature 551: runs names551.ps1 for several languages and themes side by side, each in a portable copy of its own.
.EXAMPLE
    powershell -File run551.ps1 -Exe D:\b\Debug_x64_portable -Label after -Work D:\tc551 -Runs english:dark,czech:default,russian:dark,russian:default:plugin
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$Label, [string]$Work = 'D:\tc551',
      [string]$Runs = 'english:default,english:dark,czech:dark,russian:default,chinesesimplified:dark,russian:default:plugin', [int]$Wait = 150)
$Repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\..'))
$out = Join-Path $Work ('shots_' + $Label)
[void](New-Item -ItemType Directory -Force $out)
$jobs = foreach ($run in $Runs.Split(',')) {
    $f = $run.Split(':'); $name = $run.Replace(':', '_')
    $plug = $f.Count -gt 2
    $copy = Join-Path $Work ($Label + '_' + $name + '_portable')
    # the program with the one plug-in the probe needs
    & robocopy.exe $Exe $copy /MIR /XD Intermediate settings saltests plugins start551 /XF *.pdb /NFL /NDL /NJH /NJS /NP /MT:8 | Out-Null
    & robocopy.exe ($Exe + '\plugins\zip') ($copy + '\plugins\zip') /MIR /XD Intermediate /XF *.pdb /NFL /NDL /NJH /NJS /NP /MT:8 | Out-Null
    # the list of the installed plug-ins names only this one
    $ver = [IO.File]::ReadAllLines($Exe + '\plugins\plugins.ver')
    [IO.File]::WriteAllLines(($copy + '\plugins\plugins.ver'), [string[]](@($ver[0]) + @($ver | Where-Object { $_ -like '*:zip\*' })))
    if ($plug) { Remove-Item -LiteralPath ($copy + '\plugins\zip\lang\' + $f[0] + '.slg') -Force }
    $cmd = 'powershell -NoProfile -ExecutionPolicy Bypass -File ' + $PSScriptRoot + '\names551.ps1 -Exe ' + $copy + '\tandemcommander.exe -OutDir ' + $out + ' -Lang ' + $f[0] + ' -Theme ' + $f[1]
    if ($plug) { $cmd += ' -Plugin' }
    Start-Job -Name $name -ArgumentList $Repo, ($out + '\run_' + $name + '.txt'), $cmd, $Wait -ScriptBlock {
        param($r, $log, $c, $w) & powershell -NoProfile -ExecutionPolicy Bypass -File "$r\tools\run_on_hidden_desktop.ps1" -Log $log -WaitSeconds $w -CommandLine $c
    }
}
$jobs | Wait-Job -Timeout ($Wait + 30) | Out-Null
foreach ($run in $Runs.Split(',')) { '=== ' + $Label + ' ' + $run; Get-Content (Join-Path $out ('run_' + $run.Replace(':', '_') + '.txt')) -ErrorAction SilentlyContinue }
