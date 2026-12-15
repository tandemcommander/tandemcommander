# Feature 500 negative control: each mutant of src\common\salhfscatalog.h must make TestHfsLinks500 fail.
# Builds only the saltests project, runs it, restores the header and rebuilds saltests at the end.
param([string]$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path)
$ErrorActionPreference = 'Stop'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -property installationPath
$msb = Join-Path $vs 'MSBuild\Current\Bin\MSBuild.exe'
$hdr = Join-Path $Repo 'src\common\salhfscatalog.h'
$proj = Join-Path $Repo 'src\vcxproj\saltests\saltests.vcxproj'
$env:OPENSAL_BUILD_DIR = (Join-Path $env:TEMP 'tc-hl\mbuild') + '\'
$exe = $env:OPENSAL_BUILD_DIR + 'tandemcommander\Debug_x64\saltests\saltests.exe'
$orig = [IO.File]::ReadAllBytes($hdr)
$text = [Text.Encoding]::UTF8.GetString($orig)
$mutants = [ordered]@{
    'data fork not checked'          = @('    if (!dataEmpty)', '    if (false && !dataEmpty)')
    'file link resource fork ignored' = @('creator == 0x6866732B && rsrcEmpty)', 'creator == 0x6866732B)')
    'link-chain flag not checked'    = @('(Be16(rec + 2) & hasLinkChain) != 0)', '(Be16(rec + 2) & hasLinkChain) >= 0)')
    'first rule: dir link forks empty' = @('creator == 0x4D414353 && (Be16', 'creator == 0x4D414353 && rsrcEmpty && (Be16')
    'link number from byte 40'       = @('        *linkNum = Be32(rec + 44);', '        *linkNum = Be32(rec + 40);')
    'leading zero accepted'          = @("    if (units > pre + 1 && Be16(nameBE + 2 * pre) == '0')", '    if (false)')
    'no 32-bit bound'                = @('    if (n > 0xFFFFFFFFULL)', '    if (false)')
    'private folder anywhere'        = @('        if (Be32(rec + 2) != 2 || nameLength', '        if (nameLength')
    'last iNode wins'                = @('return a.Num < b.Num; });', 'return a.Num < b.Num; }); std::reverse(Items.begin(), Items.end()); std::stable_sort(Items.begin(), Items.end(), [](const Item& a, const Item& b) { return a.Num < b.Num; });')
}
try {
    foreach ($k in $mutants.Keys) {
        $from, $to = $mutants[$k]
        if (-not $text.Contains($from)) { Write-Output ("{0}: PATTERN NOT FOUND" -f $k); continue }
        $m = $text.Replace($from, $to)
        [IO.File]::WriteAllBytes($hdr, [byte[]](0xEF, 0xBB, 0xBF) + [Text.Encoding]::UTF8.GetBytes($m.TrimStart([char]0xFEFF)))
        $b = & $msb $proj /m /nologo /v:q /p:Configuration=Debug /p:Platform=x64 2>&1
        if ($LASTEXITCODE -ne 0) { Write-Output ("{0}: BUILD FAILED {1}" -f $k, (($b | Select-String 'error' | Select-Object -First 2) -join ' ')); continue }
        $out = & $exe 2>&1
        $fails = @($out | Select-String 'TestHfsLinks500|salhfscatalog' ).Count
        Write-Output ("{0}: exit {1}; {2}; lines naming the test {3}" -f $k, $LASTEXITCODE, (($out | Select-Object -Last 1)), $fails)
    }
}
finally {
    [IO.File]::WriteAllBytes($hdr, $orig)
    $b = & $msb $proj /m /nologo /v:q /p:Configuration=Debug /p:Platform=x64 2>&1
    $out = & $exe 2>&1
    Write-Output ("restored: {0}" -f ($out | Select-Object -Last 1))
}
