@echo off
setlocal enabledelayedexpansion
::
:: build.cmd - feature 537: builds bufharness.exe with PictView's engine source included.
:: Usage:  build.cmd <repository root> <wicengine.cpp to test> <output folder>
:: (an older engine source needs its own wicengine.h beside it only when that header changed)
::
set "HERE=%~dp0"
set "ROOT=%~f1"
set "ENGINE=%~f2"
set "OUT=%~f3"
set "PV=%ROOT%\src\plugins\pictview"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VS_TMP=%TEMP%\tc537_vs_%RANDOM%.txt"
"!VSWHERE!" -latest -version "[17.0,18.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath > "!VS_TMP!" 2>nul
set /p VSPATH=<"!VS_TMP!"
del "!VS_TMP!" >nul 2>&1
call "!VSPATH!\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul 2>&1
if not exist "%OUT%" mkdir "%OUT%"
set "ENGINE_FWD=%ENGINE:\=/%"
cl /nologo /O2 /W3 /EHsc /MD /J /std:c++latest /D NDEBUG /D WIN32 /D _WINDOWS /D _WIN64 /D _MT /D WINVER=0x0601 /D _WIN32_WINNT=0x0601 /D _WIN32_IE=0x0800 /D _CRT_SECURE_NO_WARNINGS /D _SCL_SECURE_NO_WARNINGS /D ENABLE_PROPERTYDIALOG "/DWICENGINE_CPP=\"%ENGINE_FWD%\"" /I "%PV%" /I "%PV%\exif" /I "%PV%\exif\libexif" /I "%ROOT%\src\plugins\shared" /I "%ROOT%\src\common" /Fo"%OUT%\\" /Fe"%OUT%\bufharness.exe" "%HERE%bufharness.cpp" /link ole32.lib oleaut32.lib user32.lib gdi32.lib shell32.lib comdlg32.lib advapi32.lib windowscodecs.lib > "%OUT%\build.log" 2>&1
if errorlevel 1 (type "%OUT%\build.log" & exit /b 1)
exit /b 0
