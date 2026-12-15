@echo off
:: Probe run of feature 497: run_wvfail.cmd before|after <scenario>
:: Run it through tools\run_on_hidden_desktop.ps1. "before" = build\tandemcommander\Debug_x64_before497
:: (the build before the change), "after" = build\tandemcommander\Debug_x64. Each run gets a fresh
:: engine data folder under %TEMP%\tc497 (never the user's), so an instance the user runs is not touched.
setlocal
if "%~1"=="" goto usage
if "%~2"=="" goto usage
set "ROOT=%~dp0..\..\.."
set "BD=%OPENSAL_BUILD_DIR%"
if "%BD%"=="" set "BD=%ROOT%\build"
if /i "%~1"=="before" (set "EXE=%BD%\tandemcommander\Debug_x64_before497\tandemcommander.exe") else if /i "%~1"=="after" (set "EXE=%BD%\tandemcommander\Debug_x64\tandemcommander.exe") else goto usage
set "W=%TEMP%\tc497\%~1-%~2"
if exist "%W%" rmdir /s /q "%W%"
mkdir "%W%"
set "WEBVIEW2_USER_DATA_FOLDER=%W%\udf"
:: the host's probe seam of Debug builds (webhost.cpp HostProbeSeam, feature 497)
set "TC_WEBHOST_PROBE_LOG=%W%\seam.log"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0wvfail_probe.ps1" -Exe "%EXE%" -Work "%W%" -Scenario %~2
exit /b %ERRORLEVEL%
:usage
echo usage: run_wvfail.cmd before^|after gpu-code^|gpu-md^|utility-code^|renderer-code^|renderer-md^|renderer-limit^|browser-code^|all
exit /b 2
