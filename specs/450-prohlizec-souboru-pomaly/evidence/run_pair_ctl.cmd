@echo off
set "W=C:\Users\pavel\AppData\Local\Temp\claude\s\965404219136\scratchpad\f3probe"
set "WEBVIEW2_USER_DATA_FOLDER=%W%\udf_pair_ctl"
set "PAIR_ORDER=%1"
set "PAIR_EXTRA="
powershell -NoProfile -ExecutionPolicy Bypass -File "%W%\f3pair.ps1" -Exe "D:\Projects\tandemcommander\build\tandemcommander\Release_x64\tandemcommander.exe" -Work "%W%"
