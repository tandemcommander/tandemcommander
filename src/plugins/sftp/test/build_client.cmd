@echo off
:: SPDX-License-Identifier: GPL-2.0-or-later
:: Builds a test client of the SFTP plug-in (feature 573): its source with sshlink.cpp and sshkey.cpp of
:: the plug-in, and the OpenSSL and libssh libraries built where build.cmd builds them.
::
:: Usage: build_client.cmd hostile_packets|link_load <exe to write>
:: Exit:  0 = built, 2 = not (the compiler's messages are shown)
setlocal
if "%~2"=="" ( echo usage: %~nx0 hostile_packets^|link_load EXE & exit /b 2 )
set "HERE=%~dp0"
set "DEP=%HERE%..\..\..\common\dep"
if not defined OPENSAL_BUILD_DIR set "OPENSAL_BUILD_DIR=%HERE%..\..\..\..\build\"
:: written as build.cmd writes it: another spelling of the same folder builds both libraries again
for %%d in ("%OPENSAL_BUILD_DIR%.") do set "OPENSAL_BUILD_DIR=%%~fd\"

:: locate the VS2022 developer environment
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSINSTALL="
if exist "%VSWHERE%" (
    for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%i"
)
if not defined VSINSTALL ( echo ERROR: Visual Studio 2022 with C++ tools not found. & exit /b 2 )
call "%VSINSTALL%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 2

:: two scripts started in the same second draw the same %RANDOM%: a folder that exists is not ours
set "TRIES=0"
:pick_folder
set /a TRIES+=1
if %TRIES% gtr 50 ( echo ERROR: no work folder in "%TEMP%". & exit /b 2 )
set "WORK=%TEMP%\sftp_client_%RANDOM%%RANDOM%"
mkdir "%WORK%" 2>nul || goto pick_folder

:: ... and when they build the libraries at the same time, one of them fails: it tries again
set "TRIES=0"
:build_libraries
set /a TRIES+=1
set "FAILED="
for %%l in (openssl libssh) do if not defined FAILED (
    msbuild "%DEP%\%%l\vcxproj\%%l.vcxproj" /nologo /v:m /p:Configuration=Debug /p:Platform=x64 > "%WORK%\out.txt" 2>&1 || set "FAILED=1"
)
if defined FAILED if %TRIES% lss 4 ( ping -n 16 127.0.0.1 >nul & goto build_libraries )
if defined FAILED goto failed

set "OBJ=%OPENSAL_BUILD_DIR%obj\Debug_x64"
:: Debug CRT (/MDd + _DEBUG): the clients check the heap and count what is left
pushd "%WORK%"
cl /nologo /MP /W3 /MDd /Od /Zi /RTC1 /RTCc /D_ALLOW_RTCc_IN_STL /std:c++latest /D_DEBUG /DWIN32 /D_WINDOWS /DLIBSSH_STATIC /D_CRT_SECURE_NO_WARNINGS ^
   /I"%DEP%\libssh\include" /I"%DEP%\openssl\include" "%HERE%%~1.cpp" "%HERE%..\sshlink.cpp" "%HERE%..\sshkey.cpp" ^
   /Fe:client.exe /link "%OBJ%\libssh\libssh.lib" "%OBJ%\openssl\openssl.lib" ws2_32.lib crypt32.lib user32.lib advapi32.lib iphlpapi.lib shell32.lib > out.txt 2>&1 || set "FAILED=1"
popd
if defined FAILED goto failed
copy /y "%WORK%\client.exe" "%~f2" >nul || set "FAILED=1"
rmdir /s /q "%WORK%" 2>nul
if defined FAILED exit /b 2
exit /b 0

:failed
type "%WORK%\out.txt"
rmdir /s /q "%WORK%" 2>nul
echo BUILD FAILED
exit /b 2
