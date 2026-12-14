@echo off
rem build_harness.cmd <repo-root> <out-dir> : builds harness.exe with ASan against <repo-root>'s dbflib.cpp
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
set ROOT=%~1
set OUT=%~2
if not exist "%OUT%" mkdir "%OUT%"
cl /nologo /EHsc /Zi /Od /MD /fsanitize=address /utf-8 /I "%ROOT%\src\plugins\dbviewer\dbflib" /I "%ROOT%\src\plugins\shared" /Fo"%OUT%\\" /Fd"%OUT%\\" /Fe"%OUT%\harness.exe" "%~dp0harness.cpp" "%ROOT%\src\plugins\dbviewer\dbflib\dbflib.cpp" /link /INCREMENTAL:NO
if errorlevel 1 exit /b 1
copy /y "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\14.40.33807\bin\Hostx64\x64\clang_rt.asan_dynamic-x86_64.dll" "%OUT%\" >nul
exit /b 0
