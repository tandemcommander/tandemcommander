@echo off
:: SPDX-License-Identifier: GPL-2.0-or-later
:: The OpenSSL library for the test programs of the SFTP plug-in (feature 572): called by the
:: run_*.cmd scripts here after vcvars64.bat. Builds src\common\dep\openssl (Debug x64) where
:: build.cmd builds it, so that it is built once, and sets for the caller
::   OPENSSL_INC  its public headers
::   OPENSSL_LIB  the library with the system libraries it needs
:: Exit: 0 = ready, 2 = the library was not built (the compiler's messages are shown)
if not defined OPENSAL_BUILD_DIR set "OPENSAL_BUILD_DIR=%~dp0..\..\..\..\build\"
set "OPENSSL_INC=%~dp0..\..\..\common\dep\openssl\include"
set "OPENSSL_LOG=%TEMP%\sftp_openssl_%RANDOM%%RANDOM%.txt"
:: two scripts started together build it at the same time and one of them fails: it tries again
set "OPENSSL_TRY=0"
:openssl_build
set /a OPENSSL_TRY+=1
msbuild "%~dp0..\..\..\common\dep\openssl\vcxproj\openssl.vcxproj" /nologo /v:m /p:Configuration=Debug /p:Platform=x64 > "%OPENSSL_LOG%" 2>&1
if errorlevel 1 if %OPENSSL_TRY% lss 4 ( ping -n 16 127.0.0.1 >nul & goto openssl_build )
if errorlevel 1 ( type "%OPENSSL_LOG%" & del "%OPENSSL_LOG%" & echo OPENSSL BUILD FAILED & exit /b 2 )
del "%OPENSSL_LOG%"
for %%d in ("%OPENSAL_BUILD_DIR%.") do set "OPENSSL_LIB="%%~fd\obj\Debug_x64\openssl\openssl.lib" ws2_32.lib crypt32.lib user32.lib advapi32.lib"
exit /b 0
