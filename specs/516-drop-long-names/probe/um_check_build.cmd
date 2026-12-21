@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d %~dp0
set SRC=D:\Projects\tandemcommander\src\common
cl /nologo /std:c++latest /EHsc /J /DWIN32 /D_CRT_SECURE_NO_WARNINGS /I. /I%SRC% /I..\ um_check.cpp %SRC%\salclip.cpp %SRC%\salunicode.cpp /Fe:um_ok.exe user32.lib shell32.lib >build_ok.log 2>&1 || (type build_ok.log & exit /b 1)
um_ok.exe
echo ---- negative control (the unit check uses bytes)
copy /y %SRC%\salclip.cpp neg_salclip.cpp >nul
powershell -NoProfile -Command "(Get-Content -Raw -Encoding UTF8 neg_salclip.cpp).Replace('return SalNameUtf16UnitsU8(text) < SAL_MAX_PATH_W;', 'return (text == NULL ? 0 : (int)strlen(text)) < MAX_PATH;') | Set-Content -Encoding UTF8 neg_salclip.cpp"
cl /nologo /std:c++latest /EHsc /J /DWIN32 /D_CRT_SECURE_NO_WARNINGS /I. /I%SRC% /I..\ um_check.cpp neg_salclip.cpp %SRC%\salunicode.cpp /Fe:um_neg.exe user32.lib shell32.lib >build_neg.log 2>&1 || (type build_neg.log & exit /b 1)
um_neg.exe
exit /b 0
