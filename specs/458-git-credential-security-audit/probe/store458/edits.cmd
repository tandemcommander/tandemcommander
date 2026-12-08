@echo off
rem edits.cmd <out folder> <repository>: builds edits458.cpp twice - edits_before.exe (/DHEAD_SHAPE: the
rem Apply operation and the key copy of a8916bd1) and edits_after.exe (salgitcred.h) - and runs both
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~1"
for %%m in (before after) do (
  if "%%m"=="before" (set "DEF=/DHEAD_SHAPE") else (set "DEF=")
  call cl /nologo /EHsc /std:c++latest /W3 /utf-8 %%DEF%% /I "%~2\src\common" /I "%~2\src\saltests" "%~dp0edits458.cpp" /Fe:edits_%%m.exe /Fo:edits_%%m.obj > cl_edits_%%m.log 2>&1
  if errorlevel 1 (type cl_edits_%%m.log & exit /b 1)
  echo --- %%m
  "%~1\edits_%%m.exe"
)
