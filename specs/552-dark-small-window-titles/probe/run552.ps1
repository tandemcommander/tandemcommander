<#
.SYNOPSIS
    Feature 552: runs titles552.ps1 on two portable builds (before, after) side by side; every part in a copy of its own.
.DESCRIPTION
    The build before is the portable edition of 0.7.0 (commit a7e00ebf0). -Work must lie outside the repository; the runner makes
    the tree of folders for the case 'wait' there. Every part writes run_<build>_<part>.txt and its pictures below -Out.
.EXAMPLE
    powershell -File run552.ps1 -Before D:\b\Release_x64_portable -After D:\a\Debug_x64_portable -Work D:\tc552
#>
param([string]$Before, [string]$After, [Parameter(Mandatory = $true)][string]$Work, [string]$Out = (Join-Path $Work 'shots'),
      [string]$Parts = 'dark0,default0,dark1,default1,dark2,default2,dark3,default3', [int]$Wait = 150)
$Repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\..'))
$defs = @{ dark0 = '-Theme dark -Cases wait'; default0 = '-Theme default -Cases wait'
           dark1 = '-Theme dark -Cases save,import,exec'; default1 = '-Theme default -Cases save,import,exec'
           dark2 = '-Theme dark -Cases switch'; default2 = '-Theme default -Cases switch'
           dark3 = '-Theme dark -Cases sheet'; default3 = '-Theme default -Cases sheet' }
[void][IO.Directory]::CreateDirectory($Out)
$big = Join-Path $Work 'fx\tree\big'
if (-not (Test-Path $big)) { foreach ($i in 0..119) { foreach ($j in 0..129) { [void][IO.Directory]::CreateDirectory("$big\d$i\e$j") } } }
$jobs = foreach ($part in $Parts.Split(',')) {
    foreach ($b in @(@('before', $Before), @('after', $After))) {
        if (-not $b[1]) { continue }
        $copy = Join-Path $Work ($b[0] + '_' + $part + '_portable')
        & robocopy.exe $b[1] $copy /MIR /XD Intermediate settings saltests /XF *.pdb /NFL /NDL /NJH /NJS /NP /MT:8 | Out-Null
        $cmd = 'powershell -NoProfile -ExecutionPolicy Bypass -File ' + $PSScriptRoot + '\titles552.ps1 ' + $defs[$part] + ' -Exe ' + $copy + '\tandemcommander.exe -OutDir ' + $Out + '\' + $b[0] + ' -Fixture ' + $Work + '\fx'
        Start-Job -Name ($b[0] + ' ' + $part) -ArgumentList $Repo, ($Out + '\run_' + $b[0] + '_' + $part + '.txt'), $cmd, $Wait -ScriptBlock {
            param($r, $log, $c, $w) & powershell -NoProfile -ExecutionPolicy Bypass -File "$r\tools\run_on_hidden_desktop.ps1" -Log $log -WaitSeconds $w -CommandLine $c
        }
    }
}
$jobs | Wait-Job -Timeout ($Wait + 30) | Out-Null
foreach ($j in $jobs) { $j.Name; $j | Receive-Job | Where-Object { $_ -notmatch '^KID|exit code 0' } | ForEach-Object { '    ' + $_ } }
