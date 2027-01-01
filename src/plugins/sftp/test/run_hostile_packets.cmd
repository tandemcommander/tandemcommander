@echo off
:: SPDX-License-Identifier: GPL-2.0-or-later
:: Builds hostile_packets.cpp (build_client.cmd) and runs it against hostile_packets_server.py, an SSH
:: server written for this test that can send any packet (features 538, 564, 572, 573). Needs Python with
:: the cryptography package (paramiko brings it).
::
:: Usage: run_hostile_packets.cmd [row name part [MACs of the server]]
::        With the second argument every row runs against a server that offers these MACs only.
:: A change of libssh, of its patches, of sshlink.cpp or of sshkey.cpp runs the suite four times:
:: without arguments; with "" hmac-sha2-256-etm@openssh.com; with "" hmac-sha2-512-etm@openssh.com; and
:: with memory (every allocation fails once). They may run at the same time.
:: Exit:  0 = every row passed, 1 = a row failed, 2 = build or setup failed
setlocal
set "TRIES=0"
:pick_folder
set /a TRIES+=1
if %TRIES% gtr 50 ( echo ERROR: no work folder in "%TEMP%". & exit /b 2 )
set "WORK=%TEMP%\sftp_hostile_%RANDOM%%RANDOM%"
mkdir "%WORK%" 2>nul || goto pick_folder

call "%~dp0build_client.cmd" hostile_packets "%WORK%\hostile_packets.exe"
if errorlevel 1 ( rmdir /s /q "%WORK%" 2>nul & exit /b 2 )
set "MACS="
if not "%~2"=="" set MACS=--macs "%~2"
python "%~dp0hostile_packets_server.py" "%WORK%\hostile_packets.exe" "%~1" %MACS%
set "RUNEXIT=%errorlevel%"
rmdir /s /q "%WORK%" 2>nul
exit /b %RUNEXIT%
