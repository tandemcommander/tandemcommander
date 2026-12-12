<#
.SYNOPSIS
    Feature 467 probe: a new Master Password with a letter the system code page cannot keep is
    refused; letters the code page keeps, and a Master Password an earlier version stored, still work.

.DESCRIPTION
    Runs the given tandemcommander.exe, or (-Acp UTF-8) a copy of it whose manifest sets the
    process ANSI code page (activeCodePage, the same as Windows' "Beta: Use Unicode UTF-8").
    Every row (Configuration > Security, no Master Password at the start): the box "Use master
    password" ticked, the new password and its confirmation typed (wide WM_SETTEXT), OK, every
    question answered Yes / OK, Configuration OK. Then by the row's expectation:
      set      the password was set ("successfully changed"); the box cleared, $RemoveWith (default
               the same text) typed into the removal's "current password" field, OK - PASS when the
               removal was accepted (or, -RemoveRefused, refused as a wrong password).
      notkept  PASS when the dialog stayed open with the message "cannot be kept" and nothing was set.
      okoff    (a confirmation that differs) PASS when OK stayed disabled.
    Rows under the plain program run when the probe's ACP is not UTF-8 (1250 on the maintainer's
    machine); rows -Acp only under the UTF-8 copy.
    Review 1 rows (plain program):
      mp-change-cyr     a Master Password set; Change Master Password with the current one correct and
                        a Cyrillic new one: refused with "cannot be kept"; the old one still removes it.
      mp-enter-old-*    the Master Password '??????1' (what an earlier version stored for a Cyrillic
                        one) set in a first run; an FTP bookmark with a scrambled password (registry
                        fixture); the FTP plug-in loaded (Ctrl+Shift+F, the Connect dialog closed), the
                        program closed: the plug-in asks for the Master Password while saving. Typed
                        Cyrillic: accepted and warned once; typed '??????1': accepted, no warning.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Acp,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Lib,
    [string]$Mt = 'C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\mt.exe'
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (-not $Lib) { $Lib = Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$others = @(Get-Process tandemcommander, tcmp467_* -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('REFUSED: the program already runs: ' + (($others | ForEach-Object { $_.Path }) -join '; ')); exit 99 }

. $Lib
$Root = $TempRoot + '\tcmp467'
$StartDir = $Root + '\start'
$Key01 = 'HKCU:\Software\Tandem Commander\Settings'
$WmUserConfiguration = 0x8000 + 115
$PageSecurity = 18

# --- the code-page copy ----------------------------------------------------------------------
$Copy = $null
function Make-Copy([string]$Plain, [string]$Code) {
    $dir = Split-Path -Parent $Plain
    $dst = Join-Path $dir ('tcmp467_' + ($Code -replace '[^A-Za-z0-9]', '') + '.exe')
    $orig = Join-Path $Root 'manifest_orig.xml'
    $man = Join-Path $Root 'manifest_acp.xml'
    & $Mt -nologo ('-inputresource:' + $Plain + ';#1') ('-out:' + $orig) | Out-Null
    if (-not (Test-Path -LiteralPath $orig)) { throw 'mt could not read the manifest' }
    $x = [IO.File]::ReadAllText($orig)
    $block = '<asmv3:windowsSettings xmlns="http://schemas.microsoft.com/SMI/2019/WindowsSettings"><activeCodePage>' + $Code + '</activeCodePage></asmv3:windowsSettings>'
    if ($x -match '</asmv3:application>') { $x = $x -replace '</asmv3:application>', ($block + '</asmv3:application>') }
    else { $x = $x -replace '</assembly>', ('<asmv3:application xmlns:asmv3="urn:schemas-microsoft-com:asm.v3">' + $block + '</asmv3:application></assembly>') }
    [IO.File]::WriteAllText($man, $x, (New-Object Text.UTF8Encoding $false))
    Copy-Item -LiteralPath $Plain -Destination $dst -Force
    for ($t = 0; $t -lt 3; $t++) {
        & $Mt -nologo -manifest $man ('-outputresource:' + $dst + ';#1') | Out-Null
        if ($LASTEXITCODE -eq 0) { break }
        Start-Sleep -Milliseconds 800
    }
    if ($LASTEXITCODE -ne 0) { throw "mt could not write the manifest of $dst" }
    $chk = Join-Path $Root 'manifest_check.xml'
    & $Mt -nologo ('-inputresource:' + $dst + ';#1') ('-out:' + $chk) | Out-Null
    if (-not (([IO.File]::ReadAllText($chk)) -match ('<activeCodePage>' + [regex]::Escape($Code) + '</activeCodePage>'))) { throw "the manifest of $dst lacks activeCodePage" }
    return $dst
}

function Reg-Set([string]$sub, [string]$name, $value, [string]$type) {
    $k = $Key01 + $(if ($sub) { '\' + $sub } else { '' })
    if (-not (Test-Path $k)) { [void](New-Item -Path $k -Force) }
    Set-ItemProperty -Path $k -Name $name -Value $value -Type $type
}
function Reg-Get([string]$sub, [string]$name) {
    $k = $Key01 + '\' + $sub
    if (-not (Test-Path $k)) { return $null }
    $p = Get-ItemProperty -Path $k -Name $name -ErrorAction SilentlyContinue
    if ($null -eq $p) { return $null }
    return $p.$name
}
function No-MasterPassword {
    $k = $Key01 + '\Password Manager'
    if (Test-Path $k) { Remove-Item -Path $k -Recurse -Force }
}
function Open-Config([int]$Id) {
    $known = Get-Tops $Id
    [void][Drv098f]::PostMessageW((Get-Main $Id), $WmUserConfiguration, [IntPtr]0, [IntPtr]0)
    return (Wait-NewWin $Id $known 15)
}
function Find-Any([IntPtr]$Dlg, [int]$CtlId, [string]$Cls) {
    return (@([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId -and [Drv098f]::Cls($_) -eq $Cls -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1)
}
# a password field (ES_PASSWORD) answers no WM_GETTEXT of another process: -NoCheck
function Set-Field([IntPtr]$Dlg, [int]$CtlId, [string]$Text, [switch]$NoCheck) {
    $f = Find-Any $Dlg $CtlId 'Edit'
    if (-not $f) { throw ("field $CtlId not found in [{0}] kids: {1}" -f [Drv098f]::Txt($Dlg), ((@([Drv098f]::Kids($Dlg)) | ForEach-Object { '{0}#{1}{2}' -f [Drv098f]::Cls($_), [Drv098f]::GetDlgCtrlID($_), $(if ([Drv098f]::IsWindowVisible($_)) { '' } else { '(h)' }) }) -join ' ')) }
    [void][Drv098f]::SetText($f, $Text, 5000)
    if ($NoCheck) { return }
    $held = [Drv098f]::GetText($f, 5000)
    if ($held -cne $Text) { throw ("field $CtlId did not take the text ({0} of {1} units)" -f $held.Length, $Text.Length) }
}
function Short([string]$s) {
    $s = $s -replace '\[Button id=\d+\] [^|]*(\||$)', ''
    $s = $s -replace '\[Static id=-?\d+\] ', ''
    if ($s.Length -gt 160) { $s = $s.Substring(0, 160) + '...' }
    return $s.Trim()
}
# answers every window except $Keep with Yes / OK; until idle
function Serve-Keep([int]$Id, $Keep = @(), [double]$Seconds = 30) {
    $r = [pscustomobject]@{ Messages = New-Object System.Collections.ArrayList; Fatal = $null; TimedOut = $false }
    $seen = @{}; $idleSince = $null
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        if ($sw.Elapsed.TotalSeconds -gt $Seconds) { $r.TimedOut = $true; break }
        if (-not (Test-Alive $Id)) { break }
        $wins = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and $Keep -notcontains $_ })
        if (-not $wins.Count) {
            if ($null -eq $idleSince) { $idleSince = $sw.Elapsed.TotalSeconds }
            if ($sw.Elapsed.TotalSeconds - $idleSince -gt 2.0) { break }
            Start-Sleep -Milliseconds 100; continue
        }
        $idleSince = $null
        foreach ($h in $wins) {
            if (-not [Drv098f]::IsWindow($h)) { continue }
            $d = WinDesc $h
            if ($d -match $FatalRx) { $r.Fatal = $d; return $r }
            if (-not [Drv098f]::IsWindowEnabled($h)) { continue }
            $key = $h.ToInt64()
            if (-not $seen.ContainsKey($key)) { $seen[$key] = $sw.Elapsed.TotalSeconds; continue }
            if ($sw.Elapsed.TotalSeconds - [double]$seen[$key] -lt 0.6) { continue }
            $seen.Remove($key)
            [void]$r.Messages.Add((Short $d))
            $btn = Buttons $h; $pick = $null
            foreach ($want in @(6, 1)) { if (-not $pick) { $pick = $btn | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $want } | Select-Object -First 1 } }
            if ($pick) { Click $pick } else { Close-Win $h }
            Start-Sleep -Milliseconds 500
        }
        Start-Sleep -Milliseconds 150
    }
    return $r
}
function Shown($r) { if ($r.Messages.Count) { return ($r.Messages -join ' || ') } else { return 'nothing' } }
function Cfg-Ok([IntPtr]$Cfg) {
    $ok = Buttons $Cfg | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 5 -and [Drv098f]::GetParent($_) -eq $Cfg } | Select-Object -First 1
    if ($ok) { Click $ok } else { Click-Ok $Cfg }
}
# the Security page: opens Configuration and clicks "Use master password"; returns @{ Cfg; Dlg }
function Click-UseMaster([int]$Id) {
    $cfg = Open-Config $Id
    if ($cfg -eq [IntPtr]::Zero) { throw 'Configuration opened no window' }
    $box = Find-Any $cfg 1066 'Button'
    if (-not $box) { Close-Win $cfg; throw 'the Security page (check box 1066) is not the page shown' }
    $known = Get-Tops $Id
    Click $box
    $dlg = Wait-NewWin $Id $known 10
    if ($dlg -eq [IntPtr]::Zero) { throw 'clicking "Use master password" opened no dialog' }
    return [pscustomobject]@{ Cfg = $cfg; Dlg = $dlg }
}
function Run-Row([string]$Case, [scriptblock]$Body) {
    if (-not (Want $Case)) { return }
    $before = Reports; $script:RowId = 0; $script:RowFatal = $null
    try { & $Body }
    catch { Row $Case 'ERROR' 'FAIL' $_.Exception.Message }
    finally { if ($script:RowId) { End-Row $Case $script:RowId $script:RowFatal $before } }
}

# --- master password rows ----------------------------------------------------------------------
function Mp-Row([string]$Case, [string]$Pwd, [string]$Expect, [string]$RemoveWith, [string]$Retype, [switch]$RemoveRefused) {
    Run-Row $Case {
        No-MasterPassword
        Reg-Set 'Configuration' 'Last Focused Page' $PageSecurity DWord
        $id = Start-Tc $StartDir; $script:RowId = $id
        # 1. set it
        $s = Click-UseMaster $id
        Set-Field $s.Dlg 1075 $Pwd -NoCheck
        Set-Field $s.Dlg 1076 $(if ($Retype) { $Retype } else { $Pwd }) -NoCheck
        Start-Sleep -Milliseconds 300
        $okBtn = Buttons $s.Dlg | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 1 } | Select-Object -First 1
        $okEnabled = [bool]($okBtn -and [Drv098f]::IsWindowEnabled($okBtn))
        if ($Expect -eq 'okoff') {
            # a posted IDOK would bypass the disabled button: the dialog is cancelled
            Row $Case 'RUN' (V (-not $okEnabled)) ("new '{0}', retyped as '{1}': OK enabled {2}" -f (Esc $Pwd), (Esc $Retype), $okEnabled)
            Close-Win $s.Dlg; Start-Sleep -Milliseconds 400; [void](Serve-Keep $id @($s.Cfg) 10)
            Close-Win $s.Cfg; Start-Sleep -Milliseconds 400; [void](Serve-Keep $id @() 10)
            return
        }
        Click-Ok $s.Dlg; Start-Sleep -Milliseconds 700
        $r1 = Serve-Keep $id @($s.Cfg, $s.Dlg)
        if ($r1.Fatal) { $script:RowFatal = $r1.Fatal; Row $Case 'SET' 'FAIL' ('fatal: ' + $r1.Fatal); return }
        $stayed = [Drv098f]::IsWindow($s.Dlg) -and [Drv098f]::IsWindowVisible($s.Dlg)
        if ($stayed) { Close-Win $s.Dlg; Start-Sleep -Milliseconds 400; [void](Serve-Keep $id @($s.Cfg) 10) }
        Cfg-Ok $s.Cfg; Start-Sleep -Milliseconds 700
        $r1b = Serve-Keep $id @()
        if ($r1b.Fatal) { $script:RowFatal = $r1b.Fatal; Row $Case 'SET' 'FAIL' ('fatal: ' + $r1b.Fatal); return }
        $set = ((Shown $r1) -match 'successfully changed') -or ((Shown $r1b) -match 'successfully changed')
        $notKept = $stayed -and ((Shown $r1) -match 'cannot be kept') -and -not $set
        Row $Case 'SET' 'INFO' ("typed {0} units / {1} UTF-8 bytes; OK enabled {2}; dialog stayed {3}; asked: {4} | then: {5}" -f $Pwd.Length, (U8Len $Pwd), $okEnabled, $stayed, (Shown $r1), (Shown $r1b))
        if ($Expect -eq 'notkept') {
            Row $Case 'RUN' (V $notKept) ("refused with 'cannot be kept' and nothing set: {0} (set {1})" -f $notKept, $set)
            return
        }
        if (-not $set) { Row $Case 'RUN' 'FAIL' 'expected to be set, but it was not'; return }
        # 2. remove it
        $with = $(if ($RemoveWith) { $RemoveWith } else { $Pwd })
        $s2 = Click-UseMaster $id
        Set-Field $s2.Dlg 1083 $with -NoCheck
        Click-Ok $s2.Dlg; Start-Sleep -Milliseconds 700
        $r2 = Serve-Keep $id @($s2.Cfg, $s2.Dlg)
        if ($r2.Fatal) { $script:RowFatal = $r2.Fatal; Row $Case 'RUN' 'FAIL' ('fatal: ' + $r2.Fatal); return }
        $stayed2 = [Drv098f]::IsWindow($s2.Dlg) -and [Drv098f]::IsWindowVisible($s2.Dlg)
        if ($stayed2) { Close-Win $s2.Dlg; Start-Sleep -Milliseconds 400; [void](Serve-Keep $id @($s2.Cfg) 10) }
        Cfg-Ok $s2.Cfg; Start-Sleep -Milliseconds 700
        $r2b = Serve-Keep $id @()
        $script:RowFatal = $r2b.Fatal
        $wrong = (Shown $r2) -match 'did not enter the correct'
        $accepted = (-not $stayed2) -and (-not $wrong) -and ((Shown $r2) -match 'deleted your Master Password')
        $ok = $(if ($RemoveRefused) { $wrong -and -not $accepted } else { $accepted })
        Row $Case 'RUN' (V ($ok -and -not $r2b.Fatal)) ("removal with '{0}': accepted {1}, wrong-password message {2} (expected {3}); asked: {4} | then: {5}" -f (Esc $with), $accepted, $wrong, $(if ($RemoveRefused) { 'refused' } else { 'accepted' }), (Shown $r2), (Shown $r2b))
    }
}
$Cyr = (-join ([char[]](0x041F, 0x0430, 0x0440, 0x043E, 0x043B, 0x044C))) + '1'      # "Parol" in Cyrillic + 1
$Cyr2 = (-join ([char[]](0x041F, 0x0430, 0x0440, 0x0435, 0x043B, 0x044C))) + '1'     # one letter differs
$BestFit = 'Heslo-' + [char]0x0101 + '1'                                              # a-macron: 'a' by best fit in 1250
$Cz = 'P' + [char]0x0159 + [char]0x00ED + 'li' + [char]0x0161 + '-' + [char]0x017E + 'lu' + [char]0x0165 + 'ou' + [char]0x010D + 'k' + [char]0x00FD + '1'

# --- review 1 rows: a Master Password already set ----------------------------------------------------
# sets $Pwd through "Use master password" (no Master Password before); TRUE when it was set
function Set-Master([int]$Id, [string]$Pwd) {
    $s = Click-UseMaster $Id
    Set-Field $s.Dlg 1075 $Pwd -NoCheck
    Set-Field $s.Dlg 1076 $Pwd -NoCheck
    Start-Sleep -Milliseconds 300
    Click-Ok $s.Dlg; Start-Sleep -Milliseconds 700
    $r1 = Serve-Keep $Id @($s.Cfg, $s.Dlg)
    if ([Drv098f]::IsWindow($s.Dlg) -and [Drv098f]::IsWindowVisible($s.Dlg)) { Close-Win $s.Dlg; Start-Sleep -Milliseconds 400; [void](Serve-Keep $Id @($s.Cfg) 10) }
    Cfg-Ok $s.Cfg; Start-Sleep -Milliseconds 700
    $r1b = Serve-Keep $Id @()
    return ((Shown $r1) -match 'successfully changed') -or ((Shown $r1b) -match 'successfully changed')
}

# mp-change-*: a Master Password 'Probe!Pass1234' is set; Configuration > Security > Change Master
# Password: the current password typed correctly, the new one $New twice, OK. PASS = refused with
# "cannot be kept", and the old password still removes the Master Password afterwards.
function Change-Row([string]$Case, [string]$New) {
    Run-Row $Case {
        No-MasterPassword
        Reg-Set 'Configuration' 'Last Focused Page' $PageSecurity DWord
        $id = Start-Tc $StartDir; $script:RowId = $id
        $old = 'Probe!Pass1234'
        if (-not (Set-Master $id $old)) { Row $Case 'SET' 'FAIL' 'the first Master Password was not set'; return }
        $cfg = Open-Config $id
        if ($cfg -eq [IntPtr]::Zero) { throw 'Configuration opened no window' }
        $btn = Find-Any $cfg 1067 'Button'
        if (-not $btn) { Close-Win $cfg; throw 'the Change Master Password button (1067) is not shown' }
        $known = Get-Tops $id
        Click $btn
        $dlg = Wait-NewWin $id $known 10
        if ($dlg -eq [IntPtr]::Zero) { throw 'Change Master Password opened no dialog' }
        Set-Field $dlg 1074 $old -NoCheck
        Set-Field $dlg 1075 $New -NoCheck
        Set-Field $dlg 1076 $New -NoCheck
        Start-Sleep -Milliseconds 300
        Click-Ok $dlg; Start-Sleep -Milliseconds 700
        $r = Serve-Keep $id @($cfg, $dlg)
        if ($r.Fatal) { $script:RowFatal = $r.Fatal; Row $Case 'RUN' 'FAIL' ('fatal: ' + $r.Fatal); return }
        $stayed = [Drv098f]::IsWindow($dlg) -and [Drv098f]::IsWindowVisible($dlg)
        if ($stayed) { Close-Win $dlg; Start-Sleep -Milliseconds 400; [void](Serve-Keep $id @($cfg) 10) }
        Cfg-Ok $cfg; Start-Sleep -Milliseconds 700
        $rb = Serve-Keep $id @()
        $refused = $stayed -and ((Shown $r) -match 'cannot be kept') -and -not ((Shown $r) -match 'successfully changed')
        Row $Case 'CHANGE' (V $refused) ("current correct, new '{0}': refused with 'cannot be kept' {1}; asked: {2} | then: {3}" -f (Esc $New), $refused, (Shown $r), (Shown $rb))
        # the old password is still the Master Password
        $s2 = Click-UseMaster $id
        Set-Field $s2.Dlg 1083 $old -NoCheck
        Click-Ok $s2.Dlg; Start-Sleep -Milliseconds 700
        $r2 = Serve-Keep $id @($s2.Cfg, $s2.Dlg)
        $stayed2 = [Drv098f]::IsWindow($s2.Dlg) -and [Drv098f]::IsWindowVisible($s2.Dlg)
        if ($stayed2) { Close-Win $s2.Dlg; Start-Sleep -Milliseconds 400; [void](Serve-Keep $id @($s2.Cfg) 10) }
        Cfg-Ok $s2.Cfg; Start-Sleep -Milliseconds 700
        $r2b = Serve-Keep $id @()
        $script:RowFatal = $r2b.Fatal
        $accepted = (-not $stayed2) -and ((Shown $r2) -match 'deleted your Master Password')
        Row $Case 'OLD' (V $accepted) ("the old password still removes it: {0}; asked: {1}" -f $accepted, (Shown $r2))
    }
}

# mp-enter-*: the Enter Master Password dialog, opened the way a user meets it - the FTP plug-in loads
# (Ctrl+Shift+F) with a Master Password in use and a bookmark whose password is only scrambled, says
# so and asks for the Master Password (src/plugins/ftp/ftp.cpp, LoadConfiguration). The Master Password
# $Stored is set in a first run (written at its exit), the bookmark is a registry fixture, then $Typed
# is entered in a second run. PASS = accepted (the Connect dialog opens) and the warning "weaker than
# it looks" ("Your Master Password contains a letter ...") shown exactly when $WantWarn.
if (-not ('Drv467' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Threading;
public static class Drv467
{
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool attach);
    [DllImport("user32.dll")] static extern bool GetKeyboardState(byte[] k);
    [DllImport("user32.dll")] static extern bool SetKeyboardState(byte[] k);
    // posts 'msg' to 'target' while the target thread sees Ctrl (bit 1) / Shift (bit 2) down - no real
    // key press (the method of the 116 probe)
    public static string WithMods(IntPtr target, uint msg, long w, long l, int mods)
    {
        uint pid; uint tid = GetWindowThreadProcessId(target, out pid);
        uint me = GetCurrentThreadId();
        if (!AttachThreadInput(me, tid, true)) return "AttachThreadInput failed " + Marshal.GetLastWin32Error();
        var saved = new byte[256]; GetKeyboardState(saved);
        try
        {
            var k = (byte[])saved.Clone();
            if ((mods & 2) != 0) { k[0x10] = k[0xA0] = 0x80; }
            if ((mods & 1) != 0) { k[0x11] = k[0xA2] = 0x80; }
            if (!SetKeyboardState(k)) return "SetKeyboardState failed";
            PostMessageW(target, msg, (IntPtr)w, (IntPtr)l);
            IntPtr r; SendMessageTimeoutW(target, 0, IntPtr.Zero, IntPtr.Zero, 0, 3000, out r);
            Thread.Sleep(400);
            return "ok";
        }
        finally
        {
            SetKeyboardState(saved);
            AttachThreadInput(me, tid, false);
        }
    }
}
'@
}
# the password manager's scrambled form (src/pwdmngr.cpp ScramblePassword), padding 'A'
$ScrambleTable = @(0, 223, 235, 233, 240, 185, 88, 102, 22, 130, 27, 53, 79, 125, 66, 201, 90, 71, 51, 60, 134, 104, 172, 244, 139, 84, 91, 12, 123, 155, 237, 151,
    192, 6, 87, 32, 211, 38, 149, 75, 164, 145, 52, 200, 224, 226, 156, 50, 136, 190, 232, 63, 129, 209, 181, 120, 28, 99, 168, 94, 198, 40, 238, 112,
    55, 217, 124, 62, 227, 30, 36, 242, 208, 138, 174, 231, 26, 54, 214, 148, 37, 157, 19, 137, 187, 111, 228, 39, 110, 17, 197, 229, 118, 246, 153, 80,
    21, 128, 69, 117, 234, 35, 58, 67, 92, 7, 132, 189, 5, 103, 10, 15, 252, 195, 70, 147, 241, 202, 107, 49, 20, 251, 133, 76, 204, 73, 203, 135,
    184, 78, 194, 183, 1, 121, 109, 11, 143, 144, 171, 161, 48, 205, 245, 46, 31, 72, 169, 131, 239, 160, 25, 207, 218, 146, 43, 140, 127, 255, 81, 98,
    42, 115, 173, 142, 114, 13, 2, 219, 57, 56, 24, 126, 3, 230, 47, 215, 9, 44, 159, 33, 249, 18, 93, 95, 29, 113, 220, 89, 97, 182, 248, 64,
    68, 34, 4, 82, 74, 196, 213, 165, 179, 250, 108, 254, 59, 14, 236, 175, 85, 199, 83, 106, 77, 178, 167, 225, 45, 247, 163, 158, 8, 221, 61, 191,
    119, 16, 253, 105, 186, 23, 170, 100, 216, 65, 162, 122, 150, 176, 154, 193, 206, 222, 188, 152, 210, 243, 96, 41, 86, 180, 101, 177, 166, 141, 212, 116)
function Scramble([byte[]]$plain) {
    $len = $plain.Length
    $padding = ([math]::Floor(($len + 3) / 17) * 17 + 17) - 3 - $len
    $buf = New-Object System.Collections.Generic.List[byte]
    for ($i = 0; $i -lt $padding; $i++) { $buf.Add(65) }
    $buf.Add([byte](48 + $len % 10)); $buf.Add([byte](48 + [math]::Floor($len / 10) % 10)); $buf.Add([byte](48 + [math]::Floor($len / 100) % 10))
    foreach ($b in $plain) { $buf.Add($b) }
    $out = New-Object System.Collections.Generic.List[byte]
    $out.Add(1)
    $last = 31
    foreach ($b in $buf) { $last = ($last + [int]$b) % 255 + 1; $out.Add([byte]$ScrambleTable[$last]) }
    return , $out.ToArray()
}
$FtpKey = $Key01 + '\Plugins Configuration\FTP'
$FtpBm = $FtpKey + '\Bookmarks\1'
function Ftp-Fixture {
    if (Test-Path $FtpBm) { Remove-Item -Path $FtpBm -Recurse -Force }
    [void](New-Item -Path $FtpBm -Force)
    Set-ItemProperty -Path $FtpBm -Name 'Name' -Value 'B467' -Type String
    Set-ItemProperty -Path $FtpBm -Name 'Address' -Value '127.0.0.1' -Type String
    Set-ItemProperty -Path $FtpBm -Name 'User' -Value 'probe467' -Type String
    Set-ItemProperty -Path $FtpBm -Name 'Anonymous' -Value 0 -Type DWord
    Set-ItemProperty -Path $FtpBm -Name 'Port' -Value 18467 -Type DWord
    Set-ItemProperty -Path $FtpBm -Name 'Save Password' -Value 1 -Type DWord
    Set-ItemProperty -Path $FtpBm -Name 'PasswordS' -Value (Scramble ([Text.Encoding]::ASCII.GetBytes('secret467'))) -Type Binary
}
function Enter-Row([string]$Case, [string]$Stored, [string]$Typed, [bool]$WantWarn) {
    Run-Row $Case {
        No-MasterPassword
        if (Test-Path $FtpKey) { Remove-Item -Path $FtpKey -Recurse -Force }
        Reg-Set 'Configuration' 'Last Focused Page' $PageSecurity DWord
        $id = Start-Tc $StartDir; $script:RowId = $id
        if (-not (Set-Master $id $Stored)) { Row $Case 'SET' 'FAIL' 'the Master Password was not set'; return }
        $script:RowId = 0
        End-Row ($Case + '-set') $id $null $before   # the configuration (verifier) is written at the exit
        $use = Reg-Get 'Password Manager' 'Use Master Password'
        if ($use -ne 1) { Row $Case 'SET' 'FAIL' ("Use Master Password after the exit: {0}" -f $use); return }
        Ftp-Fixture
        $id2 = Start-Tc $StartDir; $script:RowId = $id2
        $list = Get-LeftList $id2
        $k = [Drv467]::WithMods($list, 0x0100, 0x46, 1, 3)   # Ctrl+Shift+F (WM_KEYDOWN)
        [void][Drv467]::PostMessageW($list, 0x0101, [IntPtr]0x46, [IntPtr]0xC0000001)
        # the Connect dialog opens (the plug-in loaded); it is closed, then the program: the plug-in saves
        # its configuration at the exit, finds the scrambled password and asks for the Master Password
        $connect = $false
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 20 -and -not $connect) {
            $c = @(Get-Tops $id2 | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and @([Drv098f]::Kids($_) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 561 }).Count }) | Select-Object -First 1
            if ($c) { Start-Sleep -Milliseconds 800; Close-Win $c; $connect = $true }
            Start-Sleep -Milliseconds 200
        }
        if (-not $connect) { Row $Case 'RUN' 'FAIL' ("the FTP Connect dialog did not open ({0})" -f $k); return }
        Start-Sleep -Milliseconds 800
        [void][Drv098f]::PostMessageW((Get-Main $id2), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)   # WM_CLOSE
        $msgs = New-Object System.Collections.ArrayList
        $done = @{}; $first = @{}
        $enterSeen = $false; $enterTries = 0; $trace = New-Object System.Collections.ArrayList; $lastTops = ''
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 40 -and (Test-Alive $id2)) {
            $tops = @(Get-Tops $id2 | ForEach-Object { '{0}/{1}/{2}' -f [Drv098f]::Cls($_), [Drv098f]::IsWindowEnabled($_), [Drv098f]::Txt($_) }) -join ', '
            if ($tops -ne $lastTops) { [void]$trace.Add(('{0:N1}s {1}' -f $sw.Elapsed.TotalSeconds, $tops)); $lastTops = $tops }
            foreach ($w in @(Get-Tops $id2 | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) })) {
                $key = $w.ToInt64()
                if ($done.ContainsKey($key)) { continue }
                if (-not $first.ContainsKey($key)) { $first[$key] = $sw.Elapsed.TotalSeconds; continue }
                if ($sw.Elapsed.TotalSeconds - $first[$key] -lt 0.7) { continue }
                $d = WinDesc $w
                if ($d -match $FatalRx) { $script:RowFatal = $d; Row $Case 'RUN' 'FAIL' ('fatal: ' + $d); return }
                $done[$key] = $true
                if (Find-Any $w 1056 'Edit') {
                    # the Enter Master Password dialog: typed once; asked again = the text was not accepted
                    $enterTries++
                    if ($enterTries -gt 1) { [void]$msgs.Add('Enter dialog shown again'); Close-Win $w }
                    else { $enterSeen = $true; Set-Field $w 1056 $Typed -NoCheck; Click-Ok $w }
                }
                else {
                    [void]$msgs.Add((Short $d))
                    $b = Buttons $w | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
                    if ($b) { Click $b } else { Close-Win $w }
                }
                Start-Sleep -Milliseconds 500
            }
            Start-Sleep -Milliseconds 150
        }
        $exited = -not (Test-Alive $id2)
        $ec = $(if ($exited) { ExitCodeOf $id2 } else { 'running' })
        if (-not $exited) { $script:RowFatal = 'did not exit in 40 s'; foreach ($w in @(Get-Tops $id2 | Where-Object { [Drv098f]::Cls($_) -eq '#32770' })) { Close-Win $w } }
        else { $script:RowId = 0 }   # exited by the probe's close: End-Row would judge a closed program
        $shown = $(if ($msgs.Count) { $msgs -join ' || ' } else { 'nothing' })
        $accepted = $enterSeen -and -not ($shown -match 'did not enter the correct|shown again')
        $warned = $shown -match 'Your Master Password contains a letter'
        $pass = $accepted -and ($warned -eq $WantWarn) -and $exited -and ($ec -eq '0x00000000')
        Row $Case 'RUN' (V $pass) ("stored '{0}', typed '{1}' at the exit's Master Password question: Enter dialog {2}; accepted {3}; warning {4} (expected {5}); exit {6}; boxes: {7}" -f (Esc $Stored), (Esc $Typed), $enterSeen, $accepted, $warned, $WantWarn, $ec, $shown)
        if (-not $pass) { foreach ($t in $trace) { Out ('    trace ' + $t) } }
    }
}

$backup = Join-Path $env:TEMP 'tcmp467_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    if ($Acp) { $Exe = Make-Copy $Exe $Acp; $Copy = $Exe }
    Out ("mp467_probe (new Master Password letters) {0}" -f $Label)
    Out ("Program : {0}{1}" -f $Exe, $(if ($Acp) { ' (activeCodePage ' + $Acp + ')' } else { '' }))
    $acpNow = [Drv098f]::GetACP()
    Out ("Date    : {0}; registry key existed {1}; probe ACP {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, $acpNow)
    Out ''
    Mp-Row 'mp-ascii' 'Probe!Pass1234' 'set'
    Mp-Row 'mp-case' 'Probe!Pass1234' 'okoff' -Retype 'probe!pass1234'
    if ($Acp) {
        # UTF-8: every letter is kept; question marks are not the Cyrillic password
        Mp-Row 'mp-cyr-utf8' $Cyr 'set'
        Mp-Row 'mp-cyr-q-utf8' $Cyr 'set' -RemoveWith '??????1' -RemoveRefused
        Mp-Row 'mp-retype-cyr-utf8' $Cyr 'okoff' -Retype $Cyr2
    }
    elseif ($acpNow -ne 65001) {
        Mp-Row 'mp-cz' $Cz 'set'
        Mp-Row 'mp-cyr' $Cyr 'notkept'
        Mp-Row 'mp-bestfit' $BestFit 'notkept'
        Mp-Row 'mp-retype-cyr' $Cyr 'okoff' -Retype $Cyr2
        # the bytes an earlier version stored for the Cyrillic password are '??????1': such a Master
        # Password still opens with the Cyrillic text typed
        Mp-Row 'mp-old-cyr' '??????1' 'set' -RemoveWith $Cyr
        # review 1: changing a set Master Password to a Cyrillic one is refused, the old one stays
        Change-Row 'mp-change-cyr' $Cyr
        # review 1: an earlier version's Cyrillic Master Password opens and the user is warned once;
        # the same Master Password typed as its question marks (all kept letters) gets no warning
        Enter-Row 'mp-enter-old-cyr' '??????1' $Cyr $true
        Enter-Row 'mp-enter-old-q' '??????1' '??????1' $false
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    if ($Copy -and (Test-Path -LiteralPath $Copy)) { try { Remove-Item -LiteralPath $Copy -Force } catch { Out ('Copy: ' + $_.Exception.Message) } }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.UTF8Encoding $false)) }
}
exit $nf
