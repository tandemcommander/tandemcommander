@echo off
rem cl.cmd <out folder> <repository> [-DG3_AFTER]: builds store458.exe (called by build.sh)
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~1"
cl /nologo /EHsc /std:c++latest /W3 /utf-8 /Zi %3 /I "%~1" /I "%~2\src\common" "%~dp0store458.cpp" /Fe:store458.exe > cl.log 2>&1
if errorlevel 1 (type cl.log & exit /b 1)
echo built %~1\store458.exe
