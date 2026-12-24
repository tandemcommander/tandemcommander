<#
.SYNOPSIS
    Feature 550: runs the probes on two builds (before, after) side by side; every part in a portable copy of its own.
.EXAMPLE
    powershell -File run550.ps1 -Before D:\b\Debug_x64_portable -After D:\a\Debug_x64_portable -Work D:\tc550_run -Out D:\tc550_run\shots -Parts dark,default,rest,sftp,ftp
#>
param([string]$Before, [string]$After, [Parameter(Mandatory = $true)][string]$Work, [Parameter(Mandatory = $true)][string]$Out,
      [string]$Parts = 'dark,default,rest,sftp,ftp', [int]$Wait = 240, [int]$Port = 2270)
$Repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\..'))
$defs = @{
    dark = 'panel550.ps1 -Themes dark -Only main'; default = 'panel550.ps1 -Themes default -Only main'
    rest = 'panel550.ps1 -Themes dark,default -Only full,tree'; dpi = 'panel550.ps1 -Themes dark,default -Only dpi'
    sftp = 'panel550.ps1 -Only sftp'; perf = 'panel550.ps1 -Only perf'
    ftp = 'ftp550.ps1 -Themes dark -Dpis 0'; ftpdef = 'ftp550.ps1 -Themes default -Dpis 0'; btn = 'ftp550.ps1 -Themes dark -Dpis 120,144,192'
}
$n = 0
$jobs = foreach ($part in $Parts.Split(',')) {
    foreach ($b in @(@('before', $Before, 'srv1'), @('after', $After, 'srv2'))) {
        if (-not $b[1]) { continue }
        $n++
        $copy = Join-Path $Work ($b[0] + '_' + $part + '_portable')
        & robocopy.exe $b[1] $copy /MIR /XD Intermediate settings saltests /XF *.pdb /NFL /NDL /NJH /NJS /NP /MT:8 | Out-Null
        $cmd = 'powershell -NoProfile -ExecutionPolicy Bypass -File ' + $PSScriptRoot + '\' + $defs[$part] + ' -Exe ' + $copy + '\tandemcommander.exe -OutDir ' + $Out + '\' + $b[0] + ' -Port ' + ($Port + $n)
        if ($part -eq 'sftp') { $cmd += ' -Srv D:\tc550_fx\' + $b[2] }
        Start-Job -Name ($b[0] + ' ' + $part) -ArgumentList $Repo, ($Out + '\run_' + $b[0] + '_' + $part + '.txt'), $cmd, $Wait -ScriptBlock {
            param($r, $log, $c, $w) & powershell -NoProfile -ExecutionPolicy Bypass -File "$r\tools\run_on_hidden_desktop.ps1" -Log $log -WaitSeconds $w -CommandLine $c
        }
    }
}
$jobs | Wait-Job -Timeout ($Wait + 30) | Out-Null
foreach ($j in $jobs) { $j.Name; $j | Receive-Job | Where-Object { $_ -notmatch '^KID|exit code 0' } | ForEach-Object { '    ' + $_ } }
