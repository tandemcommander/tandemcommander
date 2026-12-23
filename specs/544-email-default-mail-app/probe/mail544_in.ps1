<#
Feature 544 probe, INSIDE Windows Sandbox (started by mail544_sbx.ps1). -Setup (as System) registers the stand-ins and page heap.
-Label <x>: the rows with the build C:\map\b_<x>, driven by window messages. The mail programs are stand-ins: fakemail.exe (notes what it
gets, copies the message file to C:\fake\eml_<pid>.eml), fakemapi_*.dll (a Simple MAPI client). Nothing is ever sent.
  M-DRAFT    the default app is no MAPI client, another program is the selected one: the default app gets the message file, the other nothing
  M-STORE    the same with a Store app
  M-LONG     200 + 5 characters long names, 10 times (page heap: the reported overrun), message file; M-LONGM the same through MAPI
  M-DEEP     a file with a path over 260 characters: the message file
  M-OWNW     the default app is a registered client, another one selected: its own DLL gets exact wide names and finds the files
  M-OWNA     its DLL has only the code-page function, Czech names (code page 1250): exact, the files are found
  M-OWNAJ    the same with voila-grave and Japanese names: never a similar name - the message file
  M-STUB     the client is reached through mapi32.dll and is the selected one: it is called     M-STUBNS  not selected: the message file
  M-FAIL     the client returns an error: one message of the program      M-ABORT  the user cancelled: none
  M-NOAPP    no default app: one message      M-BROWSER  Edge: one message names it      M-READ  a locked file: one message names it, nothing opens
  M-BIG      160 MB: one message, nothing opens
  M-WAIT     140 MB, the program slowed down: the wait window is visible after a second, Esc cancels, nothing opens, no message file is left
  M-ASK      two apps, no choice made: as M-NOAPP
  M-CLEAN    at the start of the program: an old message file goes, a new one, other files and the folder stay
  M-LINK     the folder is a junction: nothing behind it is deleted, a message instead of a draft
  M-EXIT     the message files younger than an hour are still there after the program ended
  LIFE       the program ended by itself, no crash report
#>
param([switch]$Setup, [switch]$Heap, [string]$Label = '', [string]$Only = '')
$ErrorActionPreference = 'Continue'
if (-not (Test-Path 'C:\map\out')) { Write-Output 'NOT RUN: inside Windows Sandbox only'; exit 3 }
if ($Setup) {
    if ($Heap) {
        & reg.exe add 'HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options\tandemcommander.exe' /v GlobalFlag /t REG_DWORD /d 0x02000000 /f | Out-Null
        & reg.exe add 'HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options\tandemcommander.exe' /v PageHeapFlags /t REG_DWORD /d 3 /f | Out-Null
    }
    foreach ($d in 'C:\fake', 'C:\P') { [void][IO.Directory]::CreateDirectory($d) }
    Copy-Item 'C:\map\out\bin\*' C:\fake -Recurse -Force
    foreach ($d in 'C:\fake', 'C:\P') { & icacls.exe $d /grant 'Everyone:(OI)(CI)F' /T | Out-Null }
    & reg.exe add 'HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\AppModelUnlock' /v AllowDevelopmentWithoutDevLicense /t REG_DWORD /d 1 /f | Out-Null
    # the rows switch these keys as the user
    & reg.exe add 'HKLM\SOFTWARE\Clients\Mail\Fake Mail' /ve /d 'Fake Mail' /f | Out-Null
    foreach ($k in 'HKLM:\SOFTWARE\Clients\Mail', 'HKLM:\SOFTWARE\RegisteredApplications') {
        $acl = Get-Acl $k; $acl.AddAccessRule((New-Object Security.AccessControl.RegistryAccessRule('Everyone', 'FullControl', 'ContainerInherit', 'None', 'Allow'))); Set-Acl $k $acl
    }
    'set up'; exit 0
}
$StateOut = "C:\map\out\$Label"; $StateName = $Label
[void][IO.Directory]::CreateDirectory($StateOut)
$Dst = "C:\TC_$Label"; & robocopy "C:\map\b_$Label" $Dst /E /NFL /NDL /NJH /NJS /NP | Out-Null
$Exe = "$Dst\tandemcommander.exe"
New-Item -ItemType Directory -Force C:\lib | Out-Null; Copy-Item C:\map\regression\* C:\lib -Force
[void][IO.Directory]::CreateDirectory('C:\tools'); Copy-Item C:\map\out\probe_capture.* C:\ -Force
. C:\lib\lib.ps1
$res = "C:\map\out\results_$Label.txt"; Remove-Item -LiteralPath $res -Force -ErrorAction SilentlyContinue
function Out-Row([string]$v, [string]$id, [string]$t) { [IO.File]::AppendAllText($res, ('{0} {1}: {2}' -f $v, $id, (Esc $t)) + "`r`n") }
function Want([string]$id) { return (-not $Only) -or (@($Only -split ';' | Where-Object { $id -ceq $_ }).Count -gt 0) }

& cmd.exe /c 'reg delete "HKCU\Software\Tandem Commander" /f >nul 2>&1'
$p = Start-Process -FilePath $Exe -ArgumentList @('-l', 'C:\', '-r', 'C:\') -PassThru
$sw = [Diagnostics.Stopwatch]::StartNew()
while ($sw.Elapsed.TotalSeconds -lt 10 -and -not $p.HasExited) { foreach ($h in [Tc523.Win]::Top([uint32]$p.Id)) { if ([Tc523.Win]::Cls($h) -eq '#32770') { [void][Tc523.Win]::Post($h, 0x0111, 1, 0) } }; Start-Sleep -Milliseconds 400 }
[void]$p.CloseMainWindow(); [void]$p.WaitForExit(20000); if (-not $p.HasExited) { $p.Kill() }
$k = 'HKCU\Software\Tandem Commander\Settings\Configuration'
& reg.exe add $k /v 'Language' /t REG_SZ /d 'english.slg' /f | Out-Null
& reg.exe add "$k\Confirmation" /v 'Close Salamander' /t REG_DWORD /d 0 /f | Out-Null
& reg.exe add "$k\Confirmation" /v 'Send Email' /t REG_DWORD /d 1 /f | Out-Null
& cmd.exe /c "reg export `"HKCU\Software\Tandem Commander`" `"$env:TEMP\tc523_config.reg`" /y >nul 2>&1"

# ---- the mail set-up of a row
$hkcu = 'Registry::HKEY_CURRENT_USER'; $mail = 'Registry::HKEY_LOCAL_MACHINE\SOFTWARE\Clients\Mail'; $regapps = 'Registry::HKEY_LOCAL_MACHINE\SOFTWARE\RegisteredApplications'
$edgeReg = (Get-ItemProperty $regapps -ErrorAction SilentlyContinue).'Microsoft Edge'
function SetDef([string]$key, [string]$v) { [void](New-Item -Path $key -Force -ErrorAction SilentlyContinue); Set-Item -Path $key -Value $v }
function SetVal([string]$key, [string]$n, [string]$v) { if (-not (Test-Path $key)) { [void](New-Item -Path $key -Force) }; [void](New-ItemProperty -Path $key -Name $n -Value $v -Force) }
Add-Type -Namespace P544 -Name Sh -MemberDefinition '[DllImport("shell32.dll")] public static extern void SHChangeNotify(int e, uint f, IntPtr a, IntPtr b); [DllImport("kernel32.dll")] public static extern IntPtr OpenThread(uint a, bool i, uint t); [DllImport("kernel32.dll")] public static extern uint SuspendThread(IntPtr h); [DllImport("kernel32.dll")] public static extern uint ResumeThread(IntPtr h); [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h); [DllImport("user32.dll")] public static extern void keybd_event(byte v, byte s, uint f, UIntPtr e); [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h); [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow(); [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, IntPtr p);'
$desk = '"C:\fake\fakemail.exe" "%1"'
# $default: desk | store | none (nothing opens mailto) | ask (two apps, no choice made: Windows would ask) | edge
function Set-Default([string]$default) {
    foreach ($n in 'FakeDesk', 'FakeDesk2') { Remove-ItemProperty -Path "$hkcu\Software\RegisteredApplications" -Name $n -ErrorAction SilentlyContinue; Remove-Item "$hkcu\Software\Classes\$n" -Recurse -Force -ErrorAction SilentlyContinue }
    Get-AppxPackage Probe544.FakeMail | Remove-AppxPackage -ErrorAction SilentlyContinue
    if ($default -in 'edge', 'ask') { if ($edgeReg) { SetVal $regapps 'Microsoft Edge' $edgeReg } } else { Remove-ItemProperty -Path $regapps -Name 'Microsoft Edge' -ErrorAction SilentlyContinue }
    foreach ($n in $(if ($default -eq 'desk') { , 'FakeDesk' } else { @() })) {
        SetDef "$hkcu\Software\Classes\$n\shell\open\command" $desk
        SetVal "$hkcu\Software\$n\Capabilities" 'ApplicationName' $n; SetVal "$hkcu\Software\$n\Capabilities" 'ApplicationDescription' $n
        SetVal "$hkcu\Software\$n\Capabilities\URLAssociations" 'mailto' $n; SetVal "$hkcu\Software\$n\Capabilities\FileAssociations" '.eml' $n
        SetVal "$hkcu\Software\Classes\.eml\OpenWithProgids" $n ''
        SetVal "$hkcu\Software\RegisteredApplications" $n "Software\$n\Capabilities"
    }
    if ($default -in 'store', 'ask') { Add-AppxPackage -Register C:\fake\pkg\AppxManifest.xml }
    [P544.Sh]::SHChangeNotify(0x08000000, 0, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 1500
    $want = @{ desk = 'fakemail.exe'; store = 'Probe544.FakeMail'; none = 'mailto EXECUTABLE: hr=80070483*'; ask = 'Undecided'; edge = 'msedge.exe' }[$default]
    for ($i = 0; $i -lt 8; $i++) { # Windows may need some seconds to notice the change
        $m = @(& C:\fake\measure_mail_app.exe 2>&1 | ForEach-Object { "$_" })
        $script:setup = [bool](@($m | Where-Object { $_ -like 'mailto*' -and $_ -like "*$want*" }).Count)
        if ($script:setup) { break }; Start-Sleep -Milliseconds 1500
    }
    [IO.File]::AppendAllText("$StateOut\mailapp.log", "== $default`r`n" + ($m -join "`r`n") + "`r`n")
    if (-not $script:setup) { Log "SETUP $default failed: $($m -join ' / ')" }
}
# $client: none, or the DLL of the client 'Fake Mail' that belongs to fakemail.exe; 'stub' = reached through mapi32.dll. $selected: the selected client
function Set-Client([string]$client, [string]$selected) {
    Get-ChildItem $mail -ErrorAction SilentlyContinue | Where-Object { $_.PSChildName -like 'Fake*' } | ForEach-Object { Remove-Item $_.PSPath -Recurse -Force }
    SetDef "$mail\Fake Other" 'Fake Other'; SetVal "$mail\Fake Other" 'DLLPath' 'C:\fake\fakemapi_other.dll'; SetDef "$mail\Fake Other\shell\open\command" 'C:\Windows\System32\notepad.exe'
    if ($client -ne 'none') {
        SetDef "$mail\Fake Mail" 'Fake Mail'; SetDef "$mail\Fake Mail\Protocols\mailto\shell\open\command" '"C:\fake\fakemail.exe" -m "%1"'
        if ($client -eq 'stub') { SetVal "$mail\Fake Mail" 'DLLPath' 'C:\fake\fakemapi_w.dll'; SetVal "$mail\Fake Mail" 'DLLPathEx' 'C:\fake\fakemapi_w.dll' } else { SetVal "$mail\Fake Mail" 'DLLPath' "C:\fake\$client" }
    }
    Set-Item -Path $mail -Value $selected
    if (-not (Test-Path "$hkcu\Software\Clients\Mail")) { [void](New-Item "$hkcu\Software\Clients\Mail" -Force) }; Set-Item -Path "$hkcu\Software\Clients\Mail" -Value $selected
}
function Uh([string]$h) { $b = New-Object byte[] ($h.Length / 2); for ($i = 0; $i -lt $b.Length; $i++) { $b[$i] = [Convert]::ToByte($h.Substring(2 * $i, 2), 16) }; return , $b }
# what the stand-ins got: MapiCalls (letter of the function, DLL), MapiNames, MapiOpens (all files were found), Eml (the copies)
function Read-Got {
    $script:MapiCalls = @(); $script:MapiNames = @(); $script:MapiOpens = $true; $script:Subject = ''
    if (Test-Path C:\fake\mapi.log) {
        foreach ($l in Get-Content C:\fake\mapi.log) {
            if ($l -match '^call=(.)') { $c = $Matches[1] } elseif ($l -match '^module=.*\\(.*)$') { $script:MapiCalls += "$c $($Matches[1])" }
            elseif ($l -match '^name(.)=(.*)$') { $b = Uh $Matches[2]; $script:MapiNames += $(if ($c -eq 'W') { [Text.Encoding]::Unicode.GetString($b) } else { [Text.Encoding]::Default.GetString($b) }) }
            elseif ($l -match '^subject.=(.*)$') { $b = Uh $Matches[1]; $script:Subject = $(if ($c -eq 'W') { [Text.Encoding]::Unicode.GetString($b) } else { [Text.Encoding]::Default.GetString($b) }) }
            elseif ($l -match '^opens.=0') { $script:MapiOpens = $false }
        }
    }
    $script:Eml = @(Get-ChildItem C:\fake\eml_*.eml -ErrorAction SilentlyContinue)
}
function Clear-Got { Remove-Item C:\fake\mapi.log, C:\fake\app.log, C:\fake\eml_*.eml, C:\fake\mapi_ret.txt -Force -ErrorAction SilentlyContinue }

function App([string]$src) {
    if ($script:app -and (Alive $script:app)) { [void](Set-Loc $script:app $script:r1 $src) }
    else { $script:r1 = New-Row 'app' '' ''; $script:app = Start-Tc $script:r1 $src 'C:\P\right' }
    return $script:app
}
function End-Life { if (-not $script:app) { return }; End-Row $script:app $script:r1 $null; $script:app = $null; $c = @($script:r1.Reasons + $script:r1.Crash); Out-Row $(if ($c.Count) { 'FAIL' } else { 'PASS' }) 'LIFE' "the program ended with $($script:r1.Exit) $($c -join '; ')" }
# answers the question of the command with Yes; every other window is a message of the program: its text is kept, OK
function Serve-Mail($app, [string]$id, [double]$quietSec = 2) {
    $script:boxes = @(); $quiet = [Diagnostics.Stopwatch]::StartNew(); $t = [Diagnostics.Stopwatch]::StartNew()
    while ($quiet.Elapsed.TotalSeconds -lt $quietSec -and $t.Elapsed.TotalSeconds -lt 60) {
        Start-Sleep -Milliseconds 150
        if (-not (Alive $app)) { return }
        $w = @(Get-Others $app | Where-Object { [Tc523.Win]::IsWindowEnabled($_) -and @(Button-Texts $_).Count -gt 0 })
        if ($w.Count -eq 0) { continue }
        Start-Sleep -Milliseconds 200; $txt = Describe $w[0]; Log "WIN $id $txt"
        if ($txt -match 'want to email') { [void](Click-Rx $w[0] '^Yes$') } else { $script:boxes += $txt; [void](Shot "$Label`_$id`_$($script:boxes.Count)" $w[0]); if (-not (Click-Rx $w[0] '^(OK|Close|No|Cancel)$')) { [void][Tc523.Win]::Post($w[0], 0x0010, 0, 0) } }
        Start-Sleep -Milliseconds 250; $quiet.Restart()
    }
}
$S = 'C:\P\s'
$cz = "$([char]0x17e)lu$([char]0x165)ou$([char]0x10d)k$([char]0xfd).txt"; $fr = "voil$([char]0xe0).txt"; $jp = "$([char]0x65e5)$([char]0x3b1).txt"
$draftDir = "$env:TEMP\TandemCommanderMail"
function Drafts { return @(Get-ChildItem $draftDir -File -ErrorAction SilentlyContinue | ForEach-Object { $_.Name }) }
function Make([string[]]$names) {
    [Tc523.LP]::RemoveTree($S); [Tc523.LP]::MkDirs($S)
    foreach ($n in $names) { [Tc523.LP]::WriteText("$S\$n", "content of $n " + ('0123456789' * 20)) }
}
# one use of the command for all files of $S; keeps the message files in the output folder for check_eml.py
function Mail([string]$id, [string]$dir = $S) {
    Clear-Got; if ($script:ret) { Set-Content C:\fake\mapi_ret.txt $script:ret }
    $app = App $dir; Cmd $app $CM.UNSELECTALL; Cmd $app $CM.SELECTALL; [void](Sync $app); Cmd $app 733
    Serve-Mail $app $id; $alive = Alive $app
    [void](Wait-Until { Read-Got; $script:MapiCalls.Count + $script:Eml.Count -gt 0 -or $script:boxes.Count -gt 0 } 6 200); Start-Sleep -Milliseconds 300; Read-Got
    foreach ($e in $script:Eml) { Copy-Item $e.FullName "$StateOut\$id.eml" -Force }
    $script:ret = $null
    if (-not $alive) { End-Life }
    return $alive
}
function Got { return "setup $($script:setup) mapi [$($script:MapiCalls -join ',')] names [$($script:MapiNames -join '|')] found $($script:MapiOpens) message files $($script:Eml.Count) boxes [$($script:boxes -join ' || ')]" }
function Judge([string]$id, [bool]$ok, [string]$text) { Out-Row $(if ($ok -and $script:setup) { 'PASS' } else { 'FAIL' }) $id $text }
function IsDraft([bool]$alive) { return $alive -and $script:Eml.Count -eq 1 -and $script:MapiCalls.Count -eq 0 -and $script:boxes.Count -eq 0 }
function IsMapi([bool]$alive, [string]$call, [string[]]$names) { return $alive -and $script:Eml.Count -eq 0 -and $script:boxes.Count -eq 0 -and ($script:MapiCalls -join ',') -eq $call -and $script:MapiOpens -and (@($script:MapiNames | Sort-Object) -join '|') -ceq (@($names | Sort-Object) -join '|') }
function IsBox([bool]$alive, [string]$rx) { return $alive -and $script:Eml.Count -eq 0 -and $script:boxes.Count -eq 1 -and $script:boxes[0] -match $rx }
[Tc523.LP]::MkDirs('C:\P\right'); [Tc523.LP]::MkDirs($S)
$long = ('x' * 196) + '.txt'

# ---- default: an ordinary program
Set-Default 'desk'
Set-Client 'none' 'Fake Other'
if (Want 'M-DRAFT') { Make @('a.txt', $cz, $fr, $jp); $a = Mail 'M-DRAFT'; Judge 'M-DRAFT' (IsDraft $a) (Got) }
if (Want 'M-LONG') {
    Make @($long, 'y.txt'); $n = 0
    for ($i = 1; $i -le 10; $i++) { $a = Mail 'M-LONG'; if (IsDraft $a) { $n++ } }
    Judge 'M-LONG' ($n -eq 10) "$n of 10 good; last: $(Got)"
}
if (Want 'M-DEEP') {
    Make @(); $deep = "$S\" + ('d' * 120) + '\' + ('e' * 120); [Tc523.LP]::MkDirs($deep); [Tc523.LP]::WriteText("$deep\deep file name.txt", 'deep'); [Tc523.LP]::WriteText("$S\flat.txt", 'flat')
    $a = Mail 'M-DEEP'; Judge 'M-DEEP' (IsDraft $a) (Got)
}
if (Want 'M-READ') {
    Make @('a.txt', 'locked.txt'); $fs = [IO.File]::Open("$S\locked.txt", 'Open', 'Read', 'None'); $before = Drafts
    $a = Mail 'M-READ'; $fs.Close(); Judge 'M-READ' ((IsBox $a 'locked\.txt') -and (Drafts).Count -eq $before.Count) (Got)
}
if (Want 'M-BIG') {
    Make @('a.txt'); & fsutil.exe file createnew "$S\big.bin" 167772160 | Out-Null
    $a = Mail 'M-BIG'; Judge 'M-BIG' (IsBox $a 'too large') (Got)
}
if (Want 'M-WAIT') {
    Make @('a.txt'); & fsutil.exe file createnew "$S\big.bin" 146800640 | Out-Null
    Clear-Got; $a = App $S; Cmd $a $CM.UNSELECTALL; Cmd $a $CM.SELECTALL; [void](Sync $a); $before = Drafts; $main = Get-Main $a
    # an unassigned key first: only the process of the last input may put a window in front
    foreach ($f in 0, 2) { [P544.Sh]::keybd_event(0xE8, 0, $f, [UIntPtr]::Zero) }; Start-Sleep -Milliseconds 100; [void][P544.Sh]::SetForegroundWindow($main); Start-Sleep -Milliseconds 300; Cmd $a 733
    $q = $null; [void](Wait-Until { $script:q = @(Get-Others $a | Where-Object { (Describe $_) -match 'want to email' })[0]; $null -ne $script:q } 10 100); [void](Click-Rx $script:q '^Yes$')
    $new = $null; [void](Wait-Until { $script:new = @(Drafts | Where-Object { $before -notcontains $_ })[0]; $null -ne $script:new } 5 5)
    $tid = [P544.Sh]::GetWindowThreadProcessId($main, [IntPtr]::Zero); $th = [P544.Sh]::OpenThread(2, $false, $tid); $sw = [Diagnostics.Stopwatch]::StartNew(); $seen = ''; $esc = $false; $front = 0; $other = 0
    while ($sw.Elapsed.TotalSeconds -lt 4) {
        [void][P544.Sh]::SuspendThread($th); Start-Sleep -Milliseconds 60
        if ([P544.Sh]::GetForegroundWindow() -eq $main) { $front++ } else { $other++ }
        if (-not $seen) { $w = @([Tc523.Win]::Top([uint32]$a.P.Id) | Where-Object { $_ -ne $main -and [Tc523.Win]::IsWindowVisible($_) }); if ($w.Count) { $seen = '{0} after {1:0.0} s' -f [Tc523.Win]::Cls($w[0]), $sw.Elapsed.TotalSeconds } }
        if ($sw.Elapsed.TotalSeconds -gt 2.5 -and -not $esc) { [P544.Sh]::keybd_event(0x1B, 1, 0, [UIntPtr]::Zero); $esc = $true }
        [void][P544.Sh]::ResumeThread($th)
    }
    [P544.Sh]::keybd_event(0x1B, 1, 2, [UIntPtr]::Zero); [void][P544.Sh]::CloseHandle($th); Serve-Mail $a 'M-WAIT'; Read-Got
    $left = @(Drafts | Where-Object { $before -notcontains $_ }).Count
    Judge 'M-WAIT' ((Alive $a) -and $other -eq 0 -and $seen -and $esc -and $left -eq 0 -and $script:Eml.Count -eq 0 -and $script:boxes.Count -eq 0) "message file started: $([bool]$script:new); in front $front of $($front + $other); wait window: $seen; after Esc: left $left, $(Got)"
}
Set-Client 'fakemapi_w.dll' 'Fake Other'
if (Want 'M-OWNW') { Make @('a.txt', $cz, $fr, $jp); $a = Mail 'M-OWNW'; Judge 'M-OWNW' (IsMapi $a 'W fakemapi_w.dll' @('a.txt', $cz, $fr, $jp)) (Got) }
if (Want 'M-LONGM') {
    Make @($long, 'y.txt'); $n = 0
    for ($i = 1; $i -le 10; $i++) { $a = Mail 'M-LONGM'; if ((IsMapi $a 'W fakemapi_w.dll' @($long, 'y.txt')) -and $script:Subject -ceq "Emailing: $long, y.txt") { $n++ } }
    Judge 'M-LONGM' ($n -eq 10) "$n of 10 good; last: $(Got)"
}
if (Want 'M-FAIL') { Make @('a.txt'); $script:ret = '2'; $a = Mail 'M-FAIL'; Judge 'M-FAIL' (IsBox $a 'did not create the message') (Got) }
if (Want 'M-ABORT') { Make @('a.txt'); $script:ret = '1'; $a = Mail 'M-ABORT'; Judge 'M-ABORT' (IsMapi $a 'W fakemapi_w.dll' @('a.txt')) (Got) }
Set-Client 'fakemapi_a.dll' 'Fake Other'
if (Want 'M-OWNA') { Make @('a.txt', $cz); $a = Mail 'M-OWNA'; Judge 'M-OWNA' (IsMapi $a 'A fakemapi_a.dll' @('a.txt', $cz)) (Got) }
if (Want 'M-OWNAJ') { Make @($fr, $jp, 'voila.txt'); $a = Mail 'M-OWNAJ'; Judge 'M-OWNAJ' (IsDraft $a) (Got) }
Set-Client 'stub' 'Fake Mail'
if (Want 'M-STUB') { Make @('a.txt', $cz); $a = Mail 'M-STUB'; Judge 'M-STUB' (IsMapi $a 'W fakemapi_w.dll' @('a.txt', $cz)) (Got) }
Set-Client 'stub' 'Fake Other'
if (Want 'M-STUBNS') { Make @('a.txt', $cz); $a = Mail 'M-STUBNS'; Judge 'M-STUBNS' (IsDraft $a) (Got) }
Set-Client 'none' 'Fake Other'
if (Want 'M-EXIT') { Make @('a.txt'); $a = Mail 'M-EXIT'; $n = (Drafts).Count; End-Life; $m = (Drafts).Count; Judge 'M-EXIT' ($n -gt 0 -and $m -eq $n) "$n message files, $m after the end" }
if (Want 'M-CLEAN') {
    End-Life; Make @('a.txt'); [void](New-Item -ItemType Directory -Force $draftDir); Get-ChildItem $draftDir | Remove-Item -Force
    $old = ('0a' * 16) + '.eml'; $new = ('0b' * 16) + '.eml'
    foreach ($n in $old, $new, 'letter.eml', 'other.txt') { Set-Content "$draftDir\$n" 'x' }
    foreach ($n in $old, 'letter.eml', 'other.txt') { (Get-Item "$draftDir\$n").LastWriteTime = (Get-Date).AddHours(-2) }
    [void](App $S); Start-Sleep -Milliseconds 1500; $d = (Drafts | Sort-Object) -join '|'
    Judge 'M-CLEAN' ($d -ceq (@($new, 'letter.eml', 'other.txt' | Sort-Object) -join '|')) "after the start: $d"; End-Life
}
if (Want 'M-LINK') {
    End-Life; Remove-Item $draftDir -Recurse -Force -ErrorAction SilentlyContinue; [void](New-Item -ItemType Directory -Force 'C:\P\elsewhere'); $old = ('0a' * 16) + '.eml'
    Set-Content "C:\P\elsewhere\$old" 'x'; (Get-Item "C:\P\elsewhere\$old").LastWriteTime = (Get-Date).AddHours(-2); & cmd.exe /c "mklink /J `"$draftDir`" C:\P\elsewhere" | Out-Null
    Make @('a.txt'); $a = Mail 'M-LINK'; $c = @(Get-ChildItem C:\P\elsewhere).Count; Judge 'M-LINK' ((IsBox $a 'cannot be prepared') -and $c -eq 1) "$(Got); files behind the link: $c"; End-Life; & cmd.exe /c "rmdir `"$draftDir`"" | Out-Null
}
# ---- the other default apps
if (Want 'M-STORE') { Set-Default 'store'; Make @('a.txt', $cz, $fr, $jp); $a = Mail 'M-STORE'; Judge 'M-STORE' (IsDraft $a) (Got) }
if (Want 'M-NOAPP') { Set-Default 'none'; Make @('a.txt'); $a = Mail 'M-NOAPP'; Judge 'M-NOAPP' (IsBox $a 'No default mail app') (Got) }
if (Want 'M-ASK') { Set-Default 'ask'; Make @('a.txt'); $a = Mail 'M-ASK'; Judge 'M-ASK' (IsBox $a 'No default mail app') (Got) }
if (Want 'M-BROWSER') { Set-Default 'edge'; Make @('a.txt'); $a = Mail 'M-BROWSER'; Judge 'M-BROWSER' (IsBox $a 'Microsoft Edge, does not accept') (Got) }
End-Life
[IO.File]::WriteAllText("C:\map\out\DONE_$Label", 'x')
