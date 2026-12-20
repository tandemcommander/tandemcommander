@echo off
rem Feature 514: builds diskmap_nomem_harness.exe against a source tree.
rem   build_harness.cmd <repository root> <output folder>
setlocal
set "VS=%ProgramFiles%\Microsoft Visual Studio\2022\Community"
if not exist "%VS%\VC\Auxiliary\Build\vcvars64.bat" for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath`) do set "VS=%%i"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "R=%~f1"
set "D=%R%\src\plugins\diskmap"
if not exist "%~f2" mkdir "%~f2"
pushd "%~f2"
cl /nologo /MP /J /EHsc /MDd /Zi /O1 /std:c++latest /W3 /DDEBUG /D_DEBUG /D_MT /DWIN32 /D_WINDOWS /DOPENSAL_VERSION /DCALLSTK_DISABLE ^
  /I"%D%\DiskMapPlugin" /I"%D%\DiskMap" /I"%R%\src\plugins\shared" /I"%R%\src\common" /I"%D%\vcxproj" ^
  "%~dp0diskmap_nomem_harness.cpp" "%D%\DiskMap\TreeMap.FileData.CZDirectory.cpp" "%D%\DiskMap\TreeMap.FileData.CZFile.cpp" ^
  "%D%\DiskMap\TreeMap.Graphics.CCushionGraphics.cpp" "%R%\src\plugins\shared\auxtools.cpp" "%R%\src\plugins\shared\dbg.cpp" ^
  /Fe:diskmap_nomem_harness.exe /link user32.lib gdi32.lib shell32.lib ole32.lib advapi32.lib comctl32.lib
set "E=%ERRORLEVEL%"
popd
exit /b %E%
