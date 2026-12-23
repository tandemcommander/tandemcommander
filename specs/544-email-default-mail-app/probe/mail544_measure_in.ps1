<#
Feature 544 measurement, INSIDE Windows Sandbox (started by mail544_sbx.ps1 -In mail544_measure_in.ps1): which client the
system's mapi32.dll calls, what names it gets, and what Windows says about the default mail app in several set-ups.
#>
param([switch]$Setup, [switch]$Heap, [string]$Label = '', [string]$Only = '')
$ErrorActionPreference = 'Continue'
if (-not (Test-Path 'C:\map\out')) { Write-Output 'NOT RUN: inside Windows Sandbox only'; exit 3 }
$b = 'C:\map\out\bin'
if ($Setup) {
    [void][IO.Directory]::CreateDirectory('C:\fake'); Copy-Item "$b\*" C:\fake -Recurse -Force; & icacls.exe C:\fake /grant 'Everyone:(OI)(CI)F' /T | Out-Null
    & reg.exe add 'HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\AppModelUnlock' /v AllowDevelopmentWithoutDevLicense /t REG_DWORD /d 1 /f | Out-Null
    foreach ($c in @(@('Client One', 'fakemapi_w.dll'), @('Client Two', 'fakemapi_a.dll'))) {
        $k = "HKLM\SOFTWARE\Clients\Mail\$($c[0])"
        & reg.exe add $k /ve /d $c[0] /f | Out-Null; & reg.exe add $k /v DLLPath /d "C:\fake\$($c[1])" /f | Out-Null
    }
    'set up'; exit 0
}
$res = "C:\map\out\results_$Label.txt"
function Say([string]$t) { [IO.File]::AppendAllText($res, $t + "`r`n") }
function Log { if (Test-Path C:\fake\mapi.log) { Get-Content C:\fake\mapi.log | ForEach-Object { Say "    $_" }; Remove-Item C:\fake\mapi.log } else { Say '    (no client called)' } }
Say ('ACP ' + [Text.Encoding]::Default.CodePage + ' build ' + [Environment]::OSVersion.Version)
Say 'mail keys:'; & reg.exe query 'HKLM\SOFTWARE\Clients\Mail' 2>&1 | ForEach-Object { Say "  $_" }
Say '== default app, fresh'; & C:\fake\measure_mail_app.exe 2>&1 | ForEach-Object { Say "  $_" }
[IO.File]::WriteAllText("C:\fake\voil$([char]0xe0).txt", 'x'); [IO.File]::WriteAllText("C:\fake\$([char]0x17e)lu$([char]0x165) $([char]0x3b1) $([char]0x65e5).txt", 'x')
foreach ($sel in 'Client One', 'Client Two') {
    & reg.exe add 'HKLM\SOFTWARE\Clients\Mail' /ve /d $sel /f | Out-Null
    & reg.exe add 'HKCU\SOFTWARE\Clients\Mail' /ve /d $sel /f | Out-Null
    foreach ($m in 'A', 'W', 'W 1252') { Say "== $sel, mapicall $m"; Say ('  ' + (& cmd.exe /c "C:\fake\mapicall.exe $m" 2>&1)); Log }
}
function RegDefault([string]$k, [string]$v) { [void](New-Item -Path "Registry::HKEY_CURRENT_USER\$k" -Force); Set-Item -Path "Registry::HKEY_CURRENT_USER\$k" -Value $v } # reg.exe asks and waits when PowerShell drops an empty argument
RegDefault 'Software\Classes\mailto\shell\open\command' '"C:\fake\fakemail.exe" -m "%1"'
[void](New-ItemProperty -Path 'Registry::HKEY_CURRENT_USER\Software\Classes\mailto' -Name 'URL Protocol' -Value '' -Force)
RegDefault 'Software\Classes\FakeEml\shell\open\command' '"C:\fake\fakemail.exe" "%1"'
[void](New-Item -Path 'Registry::HKEY_CURRENT_USER\Software\Classes\.eml\OpenWithProgids' -Force)
[void](New-ItemProperty -Path 'Registry::HKEY_CURRENT_USER\Software\Classes\.eml\OpenWithProgids' -Name 'FakeEml' -Value '' -Force)
Say '== default app: classes mailto = fakemail.exe'; & C:\fake\measure_mail_app.exe 2>&1 | ForEach-Object { Say "  $_" }
Remove-Item -Path 'Registry::HKEY_CURRENT_USER\Software\Classes\mailto' -Recurse -Force
Say '== packaged app'; try { Add-AppxPackage -Register C:\fake\pkg\AppxManifest.xml -ErrorAction Stop; Say '  registered' } catch { Say ('  ' + $_.Exception.Message) }
& C:\fake\measure_mail_app.exe 2>&1 | ForEach-Object { Say "  $_" }
[IO.File]::WriteAllText("C:\map\out\DONE_$Label", 'x')
