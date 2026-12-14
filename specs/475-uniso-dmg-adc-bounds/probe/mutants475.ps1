# Saltests mutants of src/common/saldmg.h (feature 475): each mutant removes one bound; the build of
# saltests must then report failures. The header is restored after every mutant.
param([string]$Repo = (Get-Location).Path, [string[]]$Only)
$ErrorActionPreference = 'Stop'
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -version "[17.0,18.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$msb = "$vs\Msbuild\Current\Bin\MSBuild.exe"
$env:OPENSAL_BUILD_DIR = (Join-Path $Repo 'build') + '\'
$h = Join-Path $Repo 'src\common\saldmg.h'
$exe = Join-Path $Repo 'build\tandemcommander\Debug_x64\saltests\saltests.exe'
$orig = [IO.File]::ReadAllBytes($h)
$text = [IO.File]::ReadAllText($h)
$mutants = [ordered]@{
    'no offset bound'            = @('        if (ofs > o)', '        if (false && ofs > o)')
    'no token output bound'      = @("        if (outSize - o < len)`r`n        {`r`n            res = SAL_ADC_OVERFLOW;`r`n            break;`r`n        }`r`n        const", "        if (false)`r`n        {`r`n            res = SAL_ADC_OVERFLOW;`r`n            break;`r`n        }`r`n        const")
    'no literal input bound'     = @('            if (inSize - i - 1 < len)', '            if (false && inSize - i - 1 < len)')
    'trailing input ignored'     = @('    if (res == SAL_ADC_OK && i < inSize)', '    if (false && res == SAL_ADC_OK && i < inSize)')
    'plist end before start'     = @('        if (sizeField < ofs || sizeField > footerPos)', '        if (sizeField > footerPos)')
    'mish header not required'   = @('    if (decodedLen < SAL_DMG_MISH_HEADER)', '    if (decodedLen < 0)')
    'no compressed output cap'   = @('(outSize > SAL_DMG_MAX_BLOCK_OUT || inSize == 0', '(inSize == 0')
    'no input range check'       = @('        if (inSize > fileSize - absIn)', '        if (false)')
    'no COPY output range'       = @('        if (type == SAL_DMG_TYPE_COPY && outSize > fileSize - absIn)', '        if (false)')
    'no sector limit'            = @('    if (sectorNumber >= SAL_DMG_MAX_SECTORS || sectorCount >= SAL_DMG_MAX_SECTORS || partOfs > SAL_DMG_MAX_IMAGE)', '    if (partOfs > SAL_DMG_MAX_IMAGE)')
    'no image end limit'         = @('    if (outPos + outSize > SAL_DMG_MAX_IMAGE - partOfs)', '    if (false)')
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
        $n = @($out | Where-Object { "$_" -match 'dmg475_tests' }).Count
        $results += ('{0} : {1} (dmg475 failures {2})' -f $k, $last, $n)
        [IO.File]::WriteAllBytes($h, $orig)
    }
}
finally {
    [IO.File]::WriteAllBytes($h, $orig)
    & $msb (Join-Path $Repo 'src\vcxproj\saltests\saltests.vcxproj') /p:Configuration=Debug /p:Platform=x64 /v:q /nologo | Out-Null
    $results += ('restored : ' + (& $exe 2>&1 | Select-Object -Last 1))
}
$results
