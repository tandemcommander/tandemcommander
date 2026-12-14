# Saltests mutants of src/common/salisz.h (feature 484): each mutant removes or weakens one check; the build of
# saltests must then report failures. The header is restored after every mutant. Built on
# specs\475-uniso-dmg-adc-bounds\probe\mutants475.ps1.
param([string]$Repo = (Get-Location).Path, [string[]]$Only)
$ErrorActionPreference = 'Stop'
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -version "[17.0,18.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$msb = "$vs\Msbuild\Current\Bin\MSBuild.exe"
$env:OPENSAL_BUILD_DIR = (Join-Path $Repo 'build') + '\'
$h = Join-Path $Repo 'src\common\salisz.h'
$exe = Join-Path $Repo 'build\tandemcommander\Debug_x64\saltests\saltests.exe'
$orig = [IO.File]::ReadAllBytes($h)
$text = [IO.File]::ReadAllText($h)
$mutants = [ordered]@{
    'sector size 0 allowed'       = @('    if (sectSize == 0 || blockSize == 0 ||', '    if (sectSize == 0 && false || blockSize == 0 ||')
    'chunk size 0 allowed'        = @('    if (sectSize == 0 || blockSize == 0 ||', '    if (sectSize == 0 ||')
    'no chunk size cap'           = @('blockSize > SAL_ISZ_MAX_BLOCK ||', '')
    'no divisibility'             = @(' || blockSize % sectSize != 0)', ')')
    'width 0 allowed'             = @('    if (ptrLen == 0 || ptrLen > SAL_ISZ_MAX_PTR_LEN)' + "`n" + '        return false;' + "`n" + '    if (nBlocks', '    if (ptrLen > SAL_ISZ_MAX_PTR_LEN)' + "`n" + '        return false;' + "`n" + '    if (nBlocks')
    'no width cap'                = @('    if (ptrLen == 0 || ptrLen > SAL_ISZ_MAX_PTR_LEN)' + "`n" + '        return false;' + "`n" + '    if (nBlocks', '    if (ptrLen == 0)' + "`n" + '        return false;' + "`n" + '    if (nBlocks')
    'count 0 allowed'             = @('    if (nBlocks == 0 || nBlocks > SAL_ISZ_MAX_CHUNKS)', '    if (nBlocks > SAL_ISZ_MAX_CHUNKS)')
    'no count cap'                = @('    if (nBlocks == 0 || nBlocks > SAL_ISZ_MAX_CHUNKS)', '    if (nBlocks == 0)')
    'table start not checked'     = @('    if (ptrOffs > fileSize || tableBytes > fileSize - ptrOffs)', '    if (tableBytes > fileSize - ptrOffs)')
    'table end not checked'       = @('    if (ptrOffs > fileSize || tableBytes > fileSize - ptrOffs)', '    if (ptrOffs > fileSize)')
    'image 0 allowed'             = @('    if (totalSectors == 0 || totalSectors > full / sectSize)', '    if (totalSectors > full / sectSize)')
    'image above chunks allowed'  = @('    if (totalSectors == 0 || totalSectors > full / sectSize)', '    if (totalSectors == 0)')
    'extra chunks allowed'        = @('    if (imageSize <= full - blockSize)', '    if (false)')
    'pointer width 0 decoded'     = @('    if (ptrLen == 0 || ptrLen > SAL_ISZ_MAX_PTR_LEN)' + "`n" + '        return false;' + "`n" + '    unsigned long long size', '    if (ptrLen > SAL_ISZ_MAX_PTR_LEN)' + "`n" + '        return false;' + "`n" + '    unsigned long long size')
    'no compressed chunk cap'     = @('&& storedSize > SAL_ISZ_MAX_CHUNK_IN)', '&& false)')
    'bzip2 chunk not capped'      = @('(type == SAL_ISZ_CHUNK_ZLIB || type == SAL_ISZ_CHUNK_BZIP2)', '(type == SAL_ISZ_CHUNK_ZLIB)')
}
$results = @()
try {
    foreach ($k in $mutants.Keys) {
        if ($Only -and ($Only -notcontains $k)) { continue }
        $a = $mutants[$k][0]; $b = $mutants[$k][1]
        if (-not $text.Contains($a)) { $results += "$k : NOT APPLIED"; continue }
        [IO.File]::WriteAllText($h, $text.Replace($a, $b), (New-Object Text.UTF8Encoding $true))
        & $msb (Join-Path $Repo 'src\vcxproj\saltests\saltests.vcxproj') /p:Configuration=Debug /p:Platform=x64 /v:q /nologo | Out-Null
        $out = & $exe 2>&1
        $last = ($out | Select-Object -Last 1)
        $n = @($out | Where-Object { "$_" -match 'isz484_tests' }).Count
        $results += ('{0} : {1} (isz484 failures {2})' -f $k, $last, $n)
        [IO.File]::WriteAllBytes($h, $orig)
    }
}
finally {
    [IO.File]::WriteAllBytes($h, $orig)
    & $msb (Join-Path $Repo 'src\vcxproj\saltests\saltests.vcxproj') /p:Configuration=Debug /p:Platform=x64 /v:q /nologo | Out-Null
    $results += ('restored : ' + (& $exe 2>&1 | Select-Object -Last 1))
}
$results
