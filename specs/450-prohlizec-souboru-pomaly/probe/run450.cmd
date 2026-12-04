@echo off
:: Feature 450 probe run: run450.cmd before|after keeper|nokeeper|burst|rearm
:: Run it through tools\run_on_hidden_desktop.ps1. "before" = build\tandemcommander\Debug_x64_before450
:: (the build before the change), "after" = build\tandemcommander\Debug_x64. Each run gets a fresh
:: engine data folder and a net-log under %TEMP%\tc450 (not kept in the repository: a net-log
:: holds the machine's network details); the made-up hosts are mapped to a .local name whose
:: lookup takes several seconds to fail (the slow-DNS condition of GitHub #38).
setlocal
if "%~1"=="" goto usage
if "%~2"=="" goto usage
set "ROOT=%~dp0..\..\.."
if /i "%~1"=="before" (set "EXE=%ROOT%\build\tandemcommander\Debug_x64_before450\tandemcommander.exe") else if /i "%~1"=="after" (set "EXE=%ROOT%\build\tandemcommander\Debug_x64\tandemcommander.exe") else goto usage
set "W=%TEMP%\tc450\%~1-%~2"
if exist "%W%" rmdir /s /q "%W%"
mkdir "%W%"
set "WEBVIEW2_USER_DATA_FOLDER=%W%\udf"
set "WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS=--disable-background-networking --disable-sync --disable-component-update --disable-features=msWebOOUI,msPdfOOUI --log-net-log=%W%\netlog.json --host-resolver-rules="MAP codeview.invalid tcnope7731.local, MAP mdview.invalid tcnope7731.local""
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0f3probe450.ps1" -Exe "%EXE%" -Work "%W%" -Scenario %~2
set "PROBE_RC=%ERRORLEVEL%"
if "%PROBE_RC%"=="3" exit /b 3
echo net-log (F3 -^> content, limit 500 ms):
python "%~dp0netlog450.py" "%W%\netlog*.json" "%W%\f3events.json" --limit-ms 500
set "NL_RC=%ERRORLEVEL%"
echo probe exit %PROBE_RC%, net-log exit %NL_RC%
if not "%PROBE_RC%"=="0" exit /b 1
if not "%NL_RC%"=="0" exit /b 1
exit /b 0
:usage
echo usage: run450.cmd before^|after keeper^|nokeeper^|burst^|rearm
exit /b 2
