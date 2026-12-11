<#
    462: the regression probes of the Git window's tabs and page (452 light + dark, 459, 460) on the
    build after 462, one after another on the hidden desktop. Each writes its result into this folder
    (regress452_light.txt, regress452_dark.txt, regress459.txt, regress460.txt) and its shots into a
    folder of its own here. The probes back up and restore the product's registry key themselves.
#>
param([string]$Exe = (Join-Path $PSScriptRoot '..\..\..\build\tandemcommander\Debug_x64\tandemcommander.exe'))
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$exe = (Resolve-Path -LiteralPath $Exe).Path
$hidden = Join-Path $repo 'tools\run_on_hidden_desktop.ps1'
$runs = @(
    @{ Name = 'regress452_light'; Probe = 'specs\452-git-client-new-tab-panel\probe\probe452.ps1'; Extra = '-Theme light' },
    @{ Name = 'regress452_dark'; Probe = 'specs\452-git-client-new-tab-panel\probe\probe452.ps1'; Extra = '-Theme dark' },
    @{ Name = 'regress459'; Probe = 'specs\459-git-window-always-tab\probe\probe459.ps1'; Extra = '' },
    @{ Name = 'regress460'; Probe = 'specs\460-git-sidebar-expand-state\probe\probe460.ps1'; Extra = '' }
)
foreach ($r in $runs) {
    $log = Join-Path $PSScriptRoot ($r.Name + '.txt')
    $shots = Join-Path $PSScriptRoot ('shots_' + $r.Name)
    $probe = Join-Path $repo $r.Probe
    $cmd = "powershell -NoProfile -ExecutionPolicy Bypass -File `"$probe`" -Exe `"$exe`" -ShotDir `"$shots`" $($r.Extra)"
    & powershell -NoProfile -ExecutionPolicy Bypass -File $hidden -Log $log -CommandLine $cmd -WaitSeconds 1800 | Out-Null
    $fails = @(Get-Content -LiteralPath $log | Where-Object { $_ -match '\sFAIL\s' }).Count
    $pass = @(Get-Content -LiteralPath $log | Where-Object { $_ -match '\sPASS\s' }).Count
    Write-Output ("{0}: {1} PASS, {2} FAIL lines; {3}" -f $r.Name, $pass, $fails, ((Get-Content -LiteralPath $log | Select-String 'Registry|FAIL rows|identical' | ForEach-Object { $_.Line }) -join ' / '))
}
