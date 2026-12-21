# Export the BUILT language modules (<language>.slg) back to .slt, so the menu captions the
# product really loads can be checked, not only the committed .slt sources.
# Usage: powershell -File export_built_slg.ps1 -OutRoot <folder> [-Config Debug] [-Modules a,b] [-Languages x,y]
param(
    [Parameter(Mandatory = $true)][string]$OutRoot,
    [string]$Config = 'Debug',
    [string[]]$Modules = @('salamand', 'filecomp', 'diskmap', 'ftp', 'zip'),
    [string[]]$Languages = @('czech', 'dutch', 'french', 'german', 'hungarian', 'romanian', 'slovak', 'spanish')
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
if (-not (Test-Path (Join-Path $repo 'salamand.sln')) -and -not (Test-Path (Join-Path $repo 'build.cmd'))) {
    $repo = (git rev-parse --show-toplevel).Replace('/', '\')
}
$buildDir = if ($env:OPENSAL_BUILD_DIR) { $env:OPENSAL_BUILD_DIR } else { Join-Path $repo 'build\' }
$outDir = Join-Path $buildDir ("tandemcommander\{0}_x64" -f $Config)
$translator = Join-Path $buildDir 'translator\Release\translator.exe'
if (-not (Test-Path $translator)) { Write-Output "ERROR: translator.exe not found at $translator"; exit 1 }
$genAtp = Join-Path $repo 'src\vcxproj\gen_atp.ps1'
$failed = 0
foreach ($lang in $Languages) {
    foreach ($m in $Modules) {
        $atpDir = Join-Path $OutRoot ("atp\{0}\{1}" -f $lang, $m)
        $sltDir = Join-Path $OutRoot $lang
        New-Item -ItemType Directory -Force -Path $atpDir, $sltDir | Out-Null
        $atp = & $genAtp -Module $m -Language $lang -RepoRoot $repo -OutDir $outDir -AtpDir $atpDir
        $atp = @($atp)[-1]
        Remove-Item -LiteralPath (Join-Path $sltDir "$m.slt") -Force -ErrorAction SilentlyContinue
        $p = Start-Process -FilePath $translator -ArgumentList @('-quiet-export-slt', $sltDir, $atp) -PassThru -WindowStyle Hidden
        if (-not $p.WaitForExit(30000)) { try { $p.Kill() } catch { }; Write-Output "TIMEOUT $lang/$m"; $failed++; continue }
        if ($p.ExitCode -ne 1) { Write-Output ("FAIL $lang/$m exit {0}" -f $p.ExitCode); $failed++; continue }
        Write-Output "exported $lang/$m"
    }
}
exit $failed
