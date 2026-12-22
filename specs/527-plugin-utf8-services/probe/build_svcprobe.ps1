# Feature 527: builds the probe plug-in (svcprobe.cpp).
#   -Sdk old : with the plug-in SDK headers of commit 8e30da73b (interface 111) -> svcold.spl
#   -Sdk new : with the SDK of the working tree and /DSVC_NEW                    -> svcnew.spl
# Output folder: -OutDir (default %TEMP%\tc527\bin). Pure ASCII, Windows PowerShell 5.1 or 7.
param([ValidateSet('old', 'new')][string]$Sdk = 'old', [string]$OutDir = (Join-Path $env:TEMP 'tc527\bin'))
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$root = (Resolve-Path (Join-Path $here '..\..\..')).Path
$work = Join-Path $env:TEMP "tc527\build_$Sdk"
New-Item -ItemType Directory -Force $work, $OutDir | Out-Null
if ($Sdk -eq 'old') {
    $inc = Join-Path $work 'sdk'
    if (-not (Test-Path $inc)) {
        & git -C $root archive --format=zip -o "$work\sdk.zip" 8e30da73b src/plugins/shared
        if ($LASTEXITCODE -ne 0) { throw 'git archive failed' }
        Expand-Archive -LiteralPath "$work\sdk.zip" -DestinationPath $inc -Force
    }
    $inc = Join-Path $inc 'src\plugins\shared'
}
else { $inc = Join-Path $root 'src\plugins\shared' }
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
$def = Join-Path $work 'svc.def'
Set-Content -LiteralPath $def -Encoding ASCII -Value 'EXPORTS', ' SalamanderPluginEntry', ' SalamanderPluginGetReqVer'
$flag = if ($Sdk -eq 'new') { '/DSVC_NEW' } else { '' }
$bat = Join-Path $work 'b.cmd'
Set-Content -LiteralPath $bat -Encoding ASCII -Value @(
    '@echo off', "call `"$vcvars`" >nul", "cd /d `"$work`"",
    "cl /nologo /LD /MT /J /EHsc /W3 /O1 /D_CRT_SECURE_NO_WARNINGS $flag /I`"$inc`" /I`"$here`" `"$here\svcprobe.cpp`" /link /DEF:svc.def /OUT:`"$OutDir\svc$Sdk.spl`" user32.lib comctl32.lib comdlg32.lib shell32.lib")
& cmd.exe /c $bat
if ($LASTEXITCODE -ne 0) { throw "compile failed ($LASTEXITCODE)" }
Get-Item "$OutDir\svc$Sdk.spl" | Select-Object FullName, Length
