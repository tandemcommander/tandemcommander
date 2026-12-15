<#
.SYNOPSIS
    Feature 493: the cost of the trust stamp check (SC-004) - the Debug export GcTest493Stamp of
    gitclient.spl times one full trust scan and 200 stamp checks of a repository with submodules,
    beside the time of the refresh's own Git runs (12 runs of a refresh, timed with plain git).

.DESCRIPTION
    Fixture C:\tc455_probe\c493_super: a repository with 5 submodules (each with a commit), plus
    C:\tc455_probe\c493_big: a repository with 3000 files. No program window, no registry. Pure ASCII.
#>
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Spl)
$ErrorActionPreference = 'Stop'
$Spl = (Resolve-Path -LiteralPath $Spl).Path
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
function Out([string]$t) { Write-Output $t }
. (Join-Path $Repo 'specs\455-git-client-audit\probe\probe455_lib.ps1')
$env:GIT_CONFIG_GLOBAL = $GlobalCfg; $env:GIT_CONFIG_NOSYSTEM = '1'
Fx-Reset @('c493_super', 'c493_big', 'c493_inc')
for ($i = 1; $i -le 5; $i++) { $n = "c493_sub$i"; Fx-Reset @($n); New-Repo (Join-Path $FxBase $n) }
$sup = Join-Path $FxBase 'c493_super'; New-Repo $sup
for ($i = 1; $i -le 5; $i++) { G $sup @('-c', 'protocol.file.allow=always', 'submodule', 'add', '--quiet', ((Join-Path $FxBase "c493_sub$i") -replace '\\', '/'), "s$i") | Out-Null }
Commit $sup 'subs'
$big = Join-Path $FxBase 'c493_big'; New-Repo $big
for ($i = 0; $i -lt 3000; $i++) { WriteF ("$big\d{0}\f{1}.txt" -f ($i % 30), $i) "x$i`n" }
Commit $big 'many'
# review 1 of 493 (S3): a repository with an include of a work-tree file and an onbranch include
$inc = Join-Path $FxBase 'c493_inc'; New-Repo $inc
for ($i = 0; $i -lt 3000; $i++) { WriteF ("$inc\d{0}\f{1}.txt" -f ($i % 30), $i) "x$i`n" }
WriteF "$inc\shared.gitconfig" "[core]`n`tautocrlf = false`n"; Commit $inc 'many'
G $inc @('config', 'include.path', '../shared.gitconfig') | Out-Null
G $inc @('config', 'includeIf.onbranch:other.path', '../branch.gitconfig') | Out-Null

# the seam harness (cost493.cpp), built under %TEMP% (never in the repository)
$work = Join-Path $env:TEMP 'tc493_cost'; [void][IO.Directory]::CreateDirectory($work)
$exe = Join-Path $work 'cost493.exe'
$vc = 'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat'
& cmd.exe /c "`"$vc`" >nul && cd /d `"$work`" && cl /nologo /EHsc /std:c++latest `"$PSScriptRoot\cost493.cpp`" >nul" | Out-Null
if (-not (Test-Path -LiteralPath $exe)) { throw 'cost493.exe was not built' }
foreach ($d in @($sup, $big, $inc)) {
    $rep = (& $exe $Spl $d $RealGit) -join ' '
    $sw = [Diagnostics.Stopwatch]::StartNew()
    for ($k = 0; $k -lt 5; $k++) { & $RealGit -C $d status --porcelain=v2 -z --branch --untracked-files=all --ignore-submodules=none | Out-Null }
    $status = $sw.Elapsed.TotalMilliseconds / 5
    $sw = [Diagnostics.Stopwatch]::StartNew()
    for ($k = 0; $k -lt 5; $k++) { & $RealGit -C $d rev-parse --verify --quiet HEAD | Out-Null }
    $small = $sw.Elapsed.TotalMilliseconds / 5
    Out ("{0}: {1}; git status {2:N1} ms, a small git run {3:N1} ms" -f (Split-Path $d -Leaf), $rep, $status, $small)
}
