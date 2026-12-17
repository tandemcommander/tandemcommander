@echo off
rem Feature 512: builds chkbench.cpp twice - /Od (the Debug build the probes run) and /O2 (Release)
setlocal
call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~dp0"
cl /nologo /EHsc /std:c++latest /Od /Fe:chkbench_od.exe /Fo:chkbench_od.obj chkbench.cpp >nul || exit /b 1
cl /nologo /EHsc /std:c++latest /O2 /Fe:chkbench_o2.exe /Fo:chkbench_o2.obj chkbench.cpp >nul || exit /b 1
echo built
