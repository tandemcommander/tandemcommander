@echo off
set "D=%~dp0"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%D%"
cl /nologo /std:c++latest /EHsc /W3 /utf-8 /I "%D%old" "%D%before_b.cpp" /Fe:"%D%before_b.exe" /Fo:"%D%before_b.obj" > "%D%cl_b.log" 2>&1
if errorlevel 1 (type "%D%cl_b.log" & exit /b 1)
"%D%before_b.exe"
