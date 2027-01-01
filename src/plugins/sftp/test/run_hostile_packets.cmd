@echo off
:: SPDX-License-Identifier: GPL-2.0-or-later
:: Builds and runs the regression of the libssh2 fixes made after 1.11.1 (feature 538):
:: hostile_packets.c compiled together with the vendored libssh2 sources (OpenSSL backend, the
:: plugin's own settings: /RTCc and /RTC1 stay off - see src\common\dep\libssh2\readme.txt),
:: driven by hostile_packets_server.py, an SSH server written for this test that can send any
:: packet. Needs Python with the cryptography package (paramiko brings it).
::
:: Usage: run_hostile_packets.cmd [libssh2 folder [row name part [MACs of the server]]]
::        (default: the vendored tree; another folder runs a negative control; "" = the default)
::        With the third argument every row runs against a server that offers these MACs only
::        (feature 564). A change of the transport code of libssh2 runs the suite three times:
::        without arguments, then with "" "" and hmac-sha2-256-etm@openssh.com, the same
::        with hmac-sha2-512-etm@openssh.com. When libssh2 is replaced one day, the ETM
::        rows have to pass against the new version BEFORE it is shipped: before feature 538 a
::        server could crash the program with them.
:: Exit:  0 = every row passed, 1 = a row failed, 2 = build or setup failed
setlocal

set "HERE=%~dp0"
set "LIBSSH2=%HERE%..\..\..\common\dep\libssh2"
if not "%~1"=="" set "LIBSSH2=%~f1"
:: two runs started in the same second draw the same %RANDOM%: a folder that exists is not ours
set "TRIES=0"
:pick_folder
set /a TRIES+=1
if %TRIES% gtr 50 ( echo ERROR: no work folder in "%TEMP%". & exit /b 2 )
set "WORK=%TEMP%\sftp_hostile_%RANDOM%%RANDOM%"
mkdir "%WORK%" 2>nul || goto pick_folder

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
cl /nologo /MP /W3 /MDd /Od /Zi /D_DEBUG /D_CRT_SECURE_NO_WARNINGS /DWIN32 /D_WINDOWS ^
   /DLIBSSH2_OPENSSL /DLIBSSH2_API= ^
   /I"%LIBSSH2%\include" /I"%LIBSSH2%\src" /I"%OPENSSL_INC%" ^
   "%HERE%hostile_packets.c" !L2SRC! ^
   /Fe:hostile_packets.exe /link %OPENSSL_LIB% > "%WORK%\cl.txt" 2>&1
set "CLEXIT=%errorlevel%"
if %CLEXIT% neq 0 ( type "%WORK%\cl.txt" & popd & rmdir /s /q "%WORK%" 2>nul & echo COMPILE FAILED & exit /b 2 )
popd

:: a caller that only wants the program (feature 538's openssh538.py) names a file for it
if defined HOSTILE_EXE_OUT (
    copy /y "%WORK%\hostile_packets.exe" "%HOSTILE_EXE_OUT%" >nul
    rmdir /s /q "%WORK%" 2>nul
    exit /b 0
)

set "MACS="
if not "%~3"=="" set MACS=--macs "%~3"
python "%HERE%hostile_packets_server.py" "%WORK%\hostile_packets.exe" "%~2" %MACS%
set "RUNEXIT=%errorlevel%"

rmdir /s /q "%WORK%" 2>nul
exit /b %RUNEXIT%
