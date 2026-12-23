@echo off
rem Feature 544: builds the stand-in mail programs of the sandbox probe into <out>\bin.   build_standins.cmd <out folder>
if "%~1"=="" (echo usage: build_standins.cmd ^<out folder^> & exit /b 2)
call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
set "P=%~dp0"
md "%~1\bin\pkg" 2>nul
md "%~1\obj" 2>nul
cd /d "%~1\bin" || exit /b 1
set "C=cl /nologo /MT /EHsc /D_CRT_SECURE_NO_WARNINGS /Fo..\obj\ "
%C% /LD /DWITH_W /Fe:fakemapi_w.dll "%P%fakemapi.cpp" user32.lib || exit /b 1
%C% /LD /Fe:fakemapi_a.dll "%P%fakemapi.cpp" user32.lib || exit /b 1
%C% /LD /DWITH_W /Fe:fakemapi_other.dll "%P%fakemapi.cpp" user32.lib || exit /b 1
%C% /Fe:fakemail.exe "%P%fakemail.cpp" shell32.lib user32.lib || exit /b 1
%C% /Fe:mapicall.exe "%P%mapicall.cpp" || exit /b 1
%C% /Fe:measure_mail_app.exe "%P%measure_mail_app.cpp" shlwapi.lib ole32.lib shell32.lib uuid.lib || exit /b 1
del *.lib *.exp 2>nul
copy /y fakemail.exe pkg >nul
copy /y "%P%pkg\AppxManifest.xml" pkg >nul
powershell -NoProfile -Command "Add-Type -AssemblyName System.Drawing; $b = New-Object Drawing.Bitmap 150,150; $b.Save((Join-Path (Get-Location) 'pkg\logo.png')); $b.Dispose()"
exit /b 0
