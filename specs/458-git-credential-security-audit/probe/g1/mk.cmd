@echo off
rem mk.cmd <old|new> : builds drv.cpp against the HEAD header copy (old) or the working tree (new)
set "D=%~dp0"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%D%"
set INC=D:\Projects\tandemcommander\src\common
if "%1"=="old" set "INC=%D%old"
cl /nologo /std:c++latest /EHsc /W3 /utf-8 /I "%INC%" /I D:\Projects\tandemcommander\src\saltests "%D%drv.cpp" /Fe:"%D%drv_%1.exe" /Fo:"%D%drv_%1.obj" > "%D%cl_%1.log" 2>&1
if errorlevel 1 (type "%D%cl_%1.log" & exit /b 1)
"%D%drv_%1.exe"
