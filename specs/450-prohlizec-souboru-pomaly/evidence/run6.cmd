@echo off
set "W=C:\Users\pavel\AppData\Local\Temp\claude\s\965404219136\scratchpad\f3probe"
set "WEBVIEW2_USER_DATA_FOLDER=%W%\udf6"
set "WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS=--disable-background-networking --disable-sync --disable-component-update --disable-features=msWebOOUI,msPdfOOUI --log-net-log=%W%\netlog6.json --host-resolver-rules="MAP codeview.invalid tcnope7731.local""
powershell -NoProfile -ExecutionPolicy Bypass -File "%W%\f3probe.ps1" -Exe "D:\Projects\tandemcommander\build\tandemcommander\Release_x64\tandemcommander.exe" -Work "%W%"
