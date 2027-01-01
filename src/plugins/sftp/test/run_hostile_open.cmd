@echo off
:: SPDX-License-Identifier: GPL-2.0-or-later
:: Builds and runs the CVE-2026-66032 regression (feature 476): hostile_open.c
:: compiled together with the vendored libssh2 sources (OpenSSL backend, the
:: plugin's own settings: /RTCc and /RTC1 stay off - see
:: src\common\dep\libssh2\readme.txt), driven by hostile_open_server.py (a
:: paramiko SFTP server; row okbad answers OPEN / OPENDIR with STATUS FX_OK and
:: an invalid SFTP header - the reproduction - okdrop with FX_OK and the end of
:: the connection, okhandle and nofile are controls). Needs Python with paramiko.
::
:: Usage: run_hostile_open.cmd [libssh2 folder]
::        (default: the vendored tree; another folder runs a negative control)
:: Exit:  0 = every row passed, 1 = a row failed, 2 = build or setup failed
setlocal

set "HERE=%~dp0"
set "LIBSSH2=%HERE%..\..\..\common\dep\libssh2"
if not "%~1"=="" set "LIBSSH2=%~1"
set "WORK=%TEMP%\sftp_hostile_%RANDOM%"
mkdir "%WORK%" 2>nul

:: locate the VS2022 developer environment
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSINSTALL="
if exist "%VSWHERE%" (
    for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%i"
)
if not defined VSINSTALL (
    for %%e in (Enterprise Professional Community BuildTools) do (
        if exist "%ProgramFiles%\Microsoft Visual Studio\2022\%%e\VC\Auxiliary\Build\vcvars64.bat" set "VSINSTALL=%ProgramFiles%\Microsoft Visual Studio\2022\%%e"
    )
)
if not defined VSINSTALL (
    echo ERROR: Visual Studio 2022 with C++ tools not found.
    exit /b 2
)
call "%VSINSTALL%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 2
call "%HERE%openssl_lib.cmd"
if errorlevel 1 exit /b 2

:: libssh2 translation units (crypto.c #includes the OpenSSL backend)
setlocal enabledelayedexpansion
set "L2SRC="
for %%f in (agent bcrypt_pbkdf channel comp chacha cipher-chachapoly crypt crypto global hostkey keepalive kex knownhost mac misc packet pem poly1305 publickey scp session sftp transport userauth userauth_kbd_packet version) do set "L2SRC=!L2SRC! "%LIBSSH2%\src\%%f.c""

pushd "%WORK%"
:: Debug CRT (/MDd + _DEBUG): _CrtCheckMemory at the end of every row.
cl /nologo /W3 /MDd /Od /Zi /D_DEBUG /D_CRT_SECURE_NO_WARNINGS /DWIN32 /D_WINDOWS ^
   /DLIBSSH2_OPENSSL /DLIBSSH2_API= ^
   /I"%LIBSSH2%\include" /I"%LIBSSH2%\src" /I"%OPENSSL_INC%" ^
   "%HERE%hostile_open.c" !L2SRC! ^
   /Fe:hostile_open.exe /link %OPENSSL_LIB% > "%WORK%\cl.txt" 2>&1
set "CLEXIT=%errorlevel%"
if %CLEXIT% neq 0 ( type "%WORK%\cl.txt" & popd & rmdir /s /q "%WORK%" 2>nul & echo COMPILE FAILED & exit /b 2 )
popd

python "%HERE%hostile_open_server.py" "%WORK%\hostile_open.exe"
set "RUNEXIT=%errorlevel%"

rmdir /s /q "%WORK%" 2>nul
exit /b %RUNEXIT%
