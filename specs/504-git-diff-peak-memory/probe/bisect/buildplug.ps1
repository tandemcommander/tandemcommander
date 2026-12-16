<#
  Builds the Git Client plug-in, its English language module and tcgitaskpass (Debug x64, rebuilt)
  of commit <Commit> in the scratch worktree <Wt> into the build folder <Out>, then copies them
  into the program copy <Tree>.
#>
param(
    [Parameter(Mandatory = $true)][string]$Commit,
    [string]$Wt = "$env:TEMP\tc_p8m\wt",
    [string]$Out = "$env:TEMP\tc_p8m\bld\",
    [string]$Tree = "$env:TEMP\tc_p8m\tree"
)
$ErrorActionPreference = 'Stop'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$msb = Join-Path $vs 'Msbuild\Current\Bin\MSBuild.exe'
& git -C $Wt checkout -q --detach $Commit
if ($LASTEXITCODE -ne 0) { throw "checkout $Commit failed" }
$env:OPENSAL_BUILD_DIR = $Out
$bin = Join-Path $Out 'tandemcommander\Debug_x64\plugins\gitclient'
foreach ($p in 'gitclient', 'lang_gitclient', 'tcgitaskpass') {
    $proj = Join-Path $Wt "src\plugins\gitclient\vcxproj\$p.vcxproj"
    if (-not (Test-Path -LiteralPath $proj)) { "  (no $p at $Commit)"; continue }
    $o = & $msb $proj /t:Rebuild /m /nologo /v:minimal /p:Configuration=Debug /p:Platform=x64 2>&1
    if ($LASTEXITCODE -ne 0) { $o | Select-String 'error' | Select-Object -First 5 | ForEach-Object { "  $_" }; throw "build of $p at $Commit failed" }
}
Copy-Item -LiteralPath (Join-Path $bin 'gitclient.spl') -Destination (Join-Path $Tree 'plugins\gitclient\gitclient.spl') -Force
$slg = Get-ChildItem -LiteralPath $bin -Recurse -Filter 'english.slg' | Select-Object -First 1
if ($slg) { Copy-Item -LiteralPath $slg.FullName -Destination (Join-Path $Tree 'plugins\gitclient\lang\english.slg') -Force } else { '  (no english.slg built)' }
$ap = Join-Path $bin 'tcgitaskpass.exe'
if (Test-Path -LiteralPath $ap) { Copy-Item -LiteralPath $ap -Destination (Join-Path $Tree 'plugins\gitclient\tcgitaskpass.exe') -Force }
"built {0}: spl {1}, slg {2}" -f $Commit, (Get-FileHash -LiteralPath (Join-Path $bin 'gitclient.spl')).Hash.Substring(0, 16), $(if ($slg) { $slg.FullName.Substring($Out.Length) } else { '-' })
