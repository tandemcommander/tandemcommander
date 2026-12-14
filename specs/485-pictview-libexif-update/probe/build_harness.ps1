# SPDX-FileCopyrightText: 2026 Tandem Commander contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Builds exif_asan_harness.exe (x64, /fsanitize=address) against a libexif source tree.
#   -ExifDir  the folder that holds 'libexif' and 'config.h' (src\plugins\pictview\exif)
#   -Out      an empty output folder
#   -Rule485  also build the 'list485' mode (the numbering of salexifnoteid.h; needs the tree's
#             src\common and a library that has the Canon / Olympus identify functions)
param(
    [Parameter(Mandatory = $true)][string]$ExifDir,
    [Parameter(Mandatory = $true)][string]$Out,
    [switch]$Rule485
)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
New-Item -ItemType Directory -Force $Out | Out-Null
# absolute paths: cl runs in $Out
$ExifDir = (Resolve-Path $ExifDir).Path
$Out = (Resolve-Path $Out).Path
$lib = Join-Path $ExifDir 'libexif'
$sources = @(Get-ChildItem -Recurse -Filter *.c $lib | Where-Object { $_.FullName -notmatch '\\apple\\' } | ForEach-Object { '"' + $_.FullName + '"' })
$harness = Join-Path $here 'exif_asan_harness.c'
$rsp = Join-Path $Out 'cl.rsp'
$lines = @('/nologo', '/c', '/Zi', '/Od', '/MD', '/fsanitize=address', '/W0', '/D_CRT_SECURE_NO_WARNINGS',
    '/DGETTEXT_PACKAGE=\"libexif\"', ('/I"' + $ExifDir + '"'), ('/I"' + $lib + '"'), ('/Fo"' + $Out + '\\"'), ('/Fd"' + $Out + '\vc.pdb"'),
    ('"' + $harness + '"')) + $sources
if ($Rule485) {
    $common = (Resolve-Path (Join-Path $here '..\..\..\src\common')).Path
    $lines = @('/DHARNESS_485', ('/I"' + $common + '"')) + $lines
}
# object names must not collide (two folders may hold files of one name)
Set-Content -Encoding ASCII $rsp $lines
$cmd = "call `"$vcvars`" >nul && cd /d `"$Out`" && cl @cl.rsp && link /nologo /DEBUG /OUT:exif_asan_harness.exe *.obj"
cmd /c $cmd
if ($LASTEXITCODE -ne 0) { throw "build failed ($LASTEXITCODE)" }
# the ASan runtime DLL beside the program
$asan = Get-ChildItem -Recurse -Filter clang_rt.asan_dynamic-x86_64.dll (Join-Path $vs 'VC\Tools\MSVC') | Where-Object { $_.FullName -match 'Hostx64\\x64' } | Select-Object -First 1
Copy-Item $asan.FullName $Out -Force
Write-Output "built $Out\exif_asan_harness.exe"
