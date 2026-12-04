@echo off
:: Feature 450 pair probe: runpair450.cmd old-first|new-first
:: The build before the change (build\tandemcommander\Debug_x64_before450) and this build
:: (build\tandemcommander\Debug_x64) share one engine data folder; run it through
:: tools\run_on_hidden_desktop.ps1. Both get the same extra engine arguments (a net-log and the
:: slowed lookup) - arguments that differ between two instances would themselves break the
:: second one (research R2).
setlocal
if /i not "%~1"=="old-first" if /i not "%~1"=="new-first" (
    echo usage: runpair450.cmd old-first^|new-first
    exit /b 2
)
set "ROOT=%~dp0..\..\.."
set "W=%TEMP%\tc450\pair-%~1"
if exist "%W%" rmdir /s /q "%W%"
mkdir "%W%"
set "WEBVIEW2_USER_DATA_FOLDER=%W%\udf"
set "WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS=--disable-background-networking --disable-sync --disable-component-update --disable-features=msWebOOUI,msPdfOOUI --log-net-log=%W%\netlog.json --host-resolver-rules="MAP codeview.invalid tcnope7731.local, MAP mdview.invalid tcnope7731.local""
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0f3pair450.ps1" -OldExe "%ROOT%\build\tandemcommander\Debug_x64_before450\tandemcommander.exe" -NewExe "%ROOT%\build\tandemcommander\Debug_x64\tandemcommander.exe" -Work "%W%" -Order %~1
set "PROBE_RC=%ERRORLEVEL%"
echo net-log (F3 -^> content, informational - an older keeper turns SmartScreen on for the folder):
python "%~dp0netlog450.py" "%W%\netlog*.json" "%W%\f3events.json"
echo probe exit %PROBE_RC%
exit /b %PROBE_RC%
