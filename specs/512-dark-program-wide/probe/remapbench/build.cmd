@echo off
rem Feature 512: builds remapbench.cpp twice - /Od (the Debug build the probes run) and /O2 (Release)
setlocal
call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~dp0"
cl /nologo /EHsc /std:c++latest /Od /Fe:remapbench_od.exe /Fo:remapbench_od.obj remapbench.cpp user32.lib kernel32.lib >nul || exit /b 1
cl /nologo /EHsc /std:c++latest /O2 /Fe:remapbench_o2.exe /Fo:remapbench_o2.obj remapbench.cpp user32.lib kernel32.lib >nul || exit /b 1
echo --- /Od (Debug)
.\remapbench_od.exe
echo --- /O2 (Release)
.\remapbench_o2.exe
