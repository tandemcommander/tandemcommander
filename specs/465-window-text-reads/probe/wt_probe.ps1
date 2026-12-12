<#
.SYNOPSIS
    Window-text reads probe: text whose code-page form is longer than the program's buffer, read
    through the ANSI (A) window-text API - whole and terminated, or refused; never unterminated.

.DESCRIPTION
    Runs the given tandemcommander.exe, or (-Acp UTF-8) a copy of it whose manifest sets the
    process ANSI code page (activeCodePage, the same as Windows' "Beta: Use Unicode UTF-8").
    Rows info-* / arch-* (Field-Row): a configuration field typed whole - accepted and kept whole when
    it fits the configuration's buffer, else refused with a "too long" message and kept as typed.
    Rows limit-* run only when named (-Only limit) and are INFO: known limits left to Inbox items
    (a 100-letter CJK name in the in-place edit; a Cyrillic master password under ACP 1250 removed
    with question marks).
    Rows elb-* (Elb-Row): a User Menu item renamed in the list's in-place edit - the registry holds
    the typed name after the exit.
    Rows (master password, Configuration > Security):
      mp-<tag>  the box "Use master password" ticked, the new password typed twice (wide
                WM_SETTEXT), OK, every question answered Yes / OK, Configuration OK; then the box
                cleared, the same password typed into the "current password" field of the removal,
                OK. PASS = the password was set and the removal accepted it, or setting it was
                refused with a "too long" message and nothing was stored. FAIL = set but not
                accepted back (the typed text is not the password), a crash or a run-time check.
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
$others = @(Get-Process tandemcommander, tcwt_* -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('REFUSED: the program already runs: ' + (($others | ForEach-Object { $_.Path }) -join '; ')); exit 99 }

. $Lib
$Root = $TempRoot + '\tcwt'
$StartDir = $Root + '\start'
$Key01 = 'HKCU:\Software\Tandem Commander\Settings'
$WmUserConfiguration = 0x8000 + 115
$PageSecurity = 18

# --- the code-page copy ----------------------------------------------------------------------
$Copy = $null
function Make-Copy([string]$Plain, [string]$Code) {
    $dir = Split-Path -Parent $Plain
    $dst = Join-Path $dir ('tcwt_' + ($Code -replace '[^A-Za-z0-9]', '') + '.exe')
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
function Mp-Row([string]$Case, [string]$Pwd, [string]$RemoveWith, [switch]$Limit, [string]$Retype) {
    Run-Row $Case {
        No-MasterPassword
        Reg-Set 'Configuration' 'Last Focused Page' $PageSecurity DWord
        $id = Start-Tc $StartDir; $script:RowId = $id
        # 1. set it
        $s = Click-UseMaster $id
        Set-Field $s.Dlg 1075 $Pwd -NoCheck
        Set-Field $s.Dlg 1076 $(if ($Retype) { $Retype } else { $Pwd }) -NoCheck
        $okBtn = Buttons $s.Dlg | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 1 } | Select-Object -First 1
        $okEnabled = [bool]($okBtn -and [Drv098f]::IsWindowEnabled($okBtn))
        if ($Retype) {
            # the confirmation differs (only in case): OK stays disabled; the dialog is cancelled (a
            # posted IDOK would bypass the disabled button)
            Row $Case 'RUN' (V (-not $okEnabled)) ("new '{0}', retyped as '{1}': OK enabled {2}" -f $Pwd, $Retype, $okEnabled)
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
        $use = Reg-Get 'Password Manager' 'Use Master Password'
        $set = ((Shown $r1) -match 'successfully changed')   # the registry is written at the exit
        $refused = $stayed -and ((Shown $r1) -match 'too long') -and -not $set
        Row $Case 'SET' 'INFO' ("typed {0} units / {1} UTF-8 bytes; OK enabled {2}; dialog stayed {3}; asked: {4} | then: {5}; in the registry before the exit {6}" -f $Pwd.Length, (U8Len $Pwd), $okEnabled, $stayed, (Shown $r1), (Shown $r1b), $use)
        if (-not $set) {
            Row $Case 'RUN' (V $refused) ("not set; refused with 'too long': {0}" -f $refused)
            return
        }
        # 2. remove it with the same password
        $s2 = Click-UseMaster $id
        Set-Field $s2.Dlg 1083 $(if ($RemoveWith) { $RemoveWith } else { $Pwd }) -NoCheck
        Click-Ok $s2.Dlg; Start-Sleep -Milliseconds 700
        $r2 = Serve-Keep $id @($s2.Cfg, $s2.Dlg)
        if ($r2.Fatal) { $script:RowFatal = $r2.Fatal; Row $Case 'RUN' 'FAIL' ('fatal: ' + $r2.Fatal); return }
        $stayed2 = [Drv098f]::IsWindow($s2.Dlg) -and [Drv098f]::IsWindowVisible($s2.Dlg)
        if ($stayed2) { Close-Win $s2.Dlg; Start-Sleep -Milliseconds 400; [void](Serve-Keep $id @($s2.Cfg) 10) }
        Cfg-Ok $s2.Cfg; Start-Sleep -Milliseconds 700
        $r2b = Serve-Keep $id @()
        $script:RowFatal = $r2b.Fatal
        $wrong = (Shown $r2) -match 'did not enter the correct'
        $accepted = (-not $stayed2) -and (-not $wrong)
        if ($Limit) { Row $Case 'RUN' 'INFO' ("removal with '{0}': accepted {1}; asked: {2} | then: {3}" -f $RemoveWith, $accepted, (Shown $r2), (Shown $r2b)); return }
        Row $Case 'RUN' (V ($accepted -and -not $r2b.Fatal)) ("removal with the same text: accepted {0}; asked: {1} | then: {2}" -f $accepted, (Shown $r2), (Shown $r2b))
    }
}

# --- configuration field rows --------------------------------------------------------------------
# Configuration opened on page $Page, item 0 of list $ListId selected (0 = no list), $Text typed into
# field $Field (wide WM_SETTEXT), Configuration OK, every message answered OK. PASS (-Fits) = accepted,
# nothing asked, and the field holds the typed text whole when Configuration opens again; PASS (too
# long) = refused with a "too long" message, Configuration stayed open, the field still as typed.
function Select-First([IntPtr]$Dlg, [int]$ListId) {
    $lb = @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $ListId -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
    if (-not $lb) { throw "list $ListId not found" }
    $res = [IntPtr]::Zero
    [void][Drv098f]::SendMessageTimeoutW($lb, 0x018B, [IntPtr]::Zero, [IntPtr]::Zero, 0, 5000, [ref]$res)   # LB_GETCOUNT
    if ($res.ToInt64() -lt 1) { throw "list $ListId holds no item" }
    [void][Drv098f]::Send($lb, 0x0186, 0, 0, 5000)   # LB_SETCURSEL 0
    $page = [Drv098f]::GetParent($lb)
    [void][Drv098f]::Send($page, 0x0111, ((1 -shl 16) -bor $ListId), $lb.ToInt64(), 5000)   # WM_COMMAND LBN_SELCHANGE
    Start-Sleep -Milliseconds 300
}
function Get-Field([IntPtr]$Dlg, [int]$CtlId) {
    $f = Find-Any $Dlg $CtlId 'Edit'
    if (-not $f) { throw "field $CtlId not found" }
    return [Drv098f]::GetText($f, 5000)
}
function Field-Row([string]$Case, [int]$Page, [int]$ListId, [int]$Field, [string]$Text, [switch]$Fits) {
    Run-Row $Case {
        Reg-Set 'Configuration' 'Last Focused Page' $Page DWord
        $id = Start-Tc $StartDir; $script:RowId = $id
        $cfg = Open-Config $id
        if ($cfg -eq [IntPtr]::Zero) { throw 'Configuration opened no window' }
        if ($ListId) { Select-First $cfg $ListId }
        $was = Get-Field $cfg $Field
        Set-Field $cfg $Field $Text
        Cfg-Ok $cfg; Start-Sleep -Milliseconds 700
        $r = Serve-Keep $id @($cfg)
        if ($r.Fatal) { $script:RowFatal = $r.Fatal; Row $Case 'RUN' 'FAIL' ('fatal: ' + $r.Fatal); return }
        $stayed = [Drv098f]::IsWindow($cfg) -and [Drv098f]::IsWindowVisible($cfg)
        $after = '(not read)'; $kept = $false
        if ($stayed) {
            $now = Get-Field $cfg $Field
            $kept = ($now -ceq $Text)
            $after = ("(refused) the field: {0} units / {1} bytes, same as typed: {2}" -f $now.Length, (U8Len $now), $kept)
            Close-Win $cfg; Start-Sleep -Milliseconds 400; [void](Serve-Keep $id @() 10)
        }
        else {
            [void](Serve-Keep $id @() 5)
            $cfg2 = Open-Config $id
            if ($cfg2 -eq [IntPtr]::Zero) { throw 'Configuration did not open again' }
            if ($ListId) { Select-First $cfg2 $ListId }
            $now = Get-Field $cfg2 $Field
            $kept = ($now -ceq $Text)
            $after = ("(accepted) reopened: {0} units / {1} bytes, same as typed: {2}, tail '{3}'" -f $now.Length, (U8Len $now), $kept, (Tail $now 8))
            Close-Win $cfg2; Start-Sleep -Milliseconds 400; [void](Serve-Keep $id @() 10)
        }
        $shown = Shown $r
        if ($Fits) { $ok = (-not $stayed) -and $kept -and ($shown -eq 'nothing') }
        else { $ok = $stayed -and $kept -and ($shown -match 'too long') }
        $script:RowFatal = Fatal-Win $id
        Row $Case 'RUN' (V ($ok -and -not $r.TimedOut -and -not $script:RowFatal)) ("typed {0} units / {1} bytes (field was {2} units); stayed {3}; asked: {4}; {5}{6}" -f $Text.Length, (U8Len $Text), $was.Length, $stayed, $shown, $after, $(if ($r.TimedOut) { '; TIMED OUT' } else { '' }))
    }
}
# --- edit list box rows (Configuration > User Menu) ------------------------------------------------
# one seeded item; F2 on it, the new name typed into the in-place edit (wide WM_SETTEXT), Enter,
# Configuration OK; the program closed by End-Row (the configuration is written at the exit). PASS =
# the registry holds the typed name. (The A read of "is the edit empty?" read a name starting with a
# CJK letter or an emoji as empty under the UTF-8 code page and dropped the rename.)
function Seed-UserMenu {
    $k = $Key01 + '\User Menu'
    if (Test-Path $k) { Remove-Item -Path $k -Recurse -Force }
    Reg-Set 'User Menu\1' 'Item Name' 'probe465' String
    Reg-Set 'User Menu\1' 'Command' 'notepad.exe' String
    Reg-Set 'User Menu\1' 'Arguments' '' String
    Reg-Set 'User Menu\1' 'Initial Directory' '$(FullPath)' String
    Reg-Set 'User Menu\1' 'Execute Through Shell' 0 DWord
    Reg-Set 'User Menu\1' 'Close Shell Window' 0 DWord
    Reg-Set 'User Menu\1' 'Open Shell Window' 0 DWord
    Reg-Set 'User Menu\1' 'Type' 0 DWord
}
function Elb-Row([string]$Case, [string]$Text, [switch]$Limit) {
    if (-not (Want $Case)) { return }
    $script:ElbDrove = $false
    Run-Row $Case {
        Seed-UserMenu
        Reg-Set 'Configuration' 'Last Focused Page' $PageUserMenu DWord
        $id = Start-Tc $StartDir; $script:RowId = $id
        $cfg = Open-Config $id
        if ($cfg -eq [IntPtr]::Zero) { throw 'Configuration opened no window' }
        Select-First $cfg $IdMenuItems
        $lb = @([Drv098f]::Kids($cfg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $IdMenuItems -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
        [void][Drv098f]::Send($lb, 0x0100, 0x71, 0, 5000)   # WM_KEYDOWN VK_F2: begin the in-place edit
        Start-Sleep -Milliseconds 400
        $ed = @([Drv098f]::Kids($cfg) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) -and [Drv098f]::GetParent($_) -eq $lb }) | Select-Object -First 1
        if (-not $ed) { throw 'F2 opened no in-place edit' }
        [void][Drv098f]::SetText($ed, $Text, 5000)
        $held = [Drv098f]::GetText($ed, 5000)
        if ($held -cne $Text) { throw 'the in-place edit did not take the text' }
        [void][Drv098f]::Send($ed, 0x0100, 0x0D, 0, 5000)   # WM_KEYDOWN VK_RETURN: save the edit
        Start-Sleep -Milliseconds 400
        Cfg-Ok $cfg; Start-Sleep -Milliseconds 700
        $r = Serve-Keep $id @()
        $script:RowFatal = $r.Fatal
        Row $Case 'RUN' 'INFO' ("typed {0} units / {1} bytes into the in-place edit, Enter, Configuration OK; asked: {2}" -f $Text.Length, (U8Len $Text), (Shown $r))
        $script:ElbDrove = $true
    }
    if ($script:ElbDrove) {
        $name = Reg-Get 'User Menu\1' 'Item Name'
        Row $Case 'SAVED' $(if ($Limit) { 'INFO' } else { V ($name -ceq $Text) }) ("the item's name in the registry after the exit: '{0}' ({1} units), the typed name: {2}" -f (Tail $name 20), $(if ($null -eq $name) { 0 } else { $name.Length }), ($name -ceq $Text))
    }
}
$PageUserMenu = 15; $IdMenuItems = 351

# --- the info line's error selection ----------------------------------------------------------------
# a template with an unknown variable after 3 x U+0159 and a space: refused, and the edit selects the
# unknown variable `$(NoSuchVariable465)` (units 4..24), as on HEAD0 under ACP 1250 (the positions
# were UTF-8 bytes, 7..27, once the text was read as UTF-8: the selection was shifted)
function Sel-Row([string]$Case) {
    Run-Row $Case {
        $text = ([string][char]0x0159) * 3 + ' $(NoSuchVariable465)'
        Reg-Set 'Configuration' 'Last Focused Page' $PageAppearance DWord
        $id = Start-Tc $StartDir; $script:RowId = $id
        $cfg = Open-Config $id
        if ($cfg -eq [IntPtr]::Zero) { throw 'Configuration opened no window' }
        Set-Field $cfg $IdInfoLine $text
        Cfg-Ok $cfg; Start-Sleep -Milliseconds 700
        $r = Serve-Keep $id @($cfg)
        if ($r.Fatal) { $script:RowFatal = $r.Fatal; Row $Case 'RUN' 'FAIL' ('fatal: ' + $r.Fatal); return }
        Start-Sleep -Milliseconds 500
        $stayed = [Drv098f]::IsWindow($cfg) -and [Drv098f]::IsWindowVisible($cfg)
        $f = Find-Any $cfg $IdInfoLine 'Edit'
        $res = [IntPtr]::Zero
        [void][Drv098f]::SendMessageTimeoutW($f, 0x00B0, [IntPtr]::Zero, [IntPtr]::Zero, 0, 5000, [ref]$res)   # EM_GETSEL
        $v = $res.ToInt64(); $s = $v -band 0xFFFF; $e = ($v -shr 16) -band 0xFFFF
        $sel = $(if ($e -le $text.Length -and $s -le $e) { $text.Substring($s, $e - $s) } else { '' })
        if ($stayed) { Close-Win $cfg; Start-Sleep -Milliseconds 400; [void](Serve-Keep $id @() 10) }
        $script:RowFatal = Fatal-Win $id
        Row $Case 'RUN' (V ($stayed -and $sel -ceq '$(NoSuchVariable465)')) ("refused {0}; asked: {1}; selection {2}..{3} = '{4}'" -f $stayed, (Shown $r), $s, $e, (Esc $sel))
    }
}

$PageAppearance = 6; $PageArchivers = 27
$IdInfoLine = 606; $IdArchList = 2342; $IdArchView = 2344
function Cjk([int]$n) { return (-join (1..$n | ForEach-Object { [char](0x4E00 + $_) })) }
$Emoji = [char]::ConvertFromUtf32(0x1F600)

$Rz100 = ([string][char]0x0159) * 100
$Rz60 = ([string][char]0x0159) * 60
$Rz128 = ([string][char]0x0159) * 128
$Cjk50 = -join (1..50 | ForEach-Object { [char](0x4E00 + $_) })

$backup = Join-Path $env:TEMP 'tcwt_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    if ($Acp) { $Exe = Make-Copy $Exe $Acp; $Copy = $Exe }
    Out ("wt_probe (window-text reads) {0}" -f $Label)
    Out ("Program : {0}{1}" -f $Exe, $(if ($Acp) { ' (activeCodePage ' + $Acp + ')' } else { '' }))
    Out ("Date    : {0}; registry key existed {1}; probe ACP {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, [Drv098f]::GetACP())
    Out ''
    Mp-Row 'mp-ascii' 'Probe!Pass1234'
    Mp-Row 'mp-case' 'Probe!Pass1234' -Retype 'probe!pass1234'
    Mp-Row 'mp-cz60' $Rz60
    Mp-Row 'mp-cz100' $Rz100
    Mp-Row 'mp-cz128' $Rz128
    if ($Acp) { Mp-Row 'mp-cjk50' $Cjk50 }
    # the info line template (Configuration > Appearance; the configuration keeps 199 bytes)
    Field-Row 'info-ascii' $PageAppearance 0 $IdInfoLine 'Probe: $(FileName)' -Fits
    Field-Row 'info-cjk60' $PageAppearance 0 $IdInfoLine (Cjk 60) -Fits
    Field-Row 'info-emoji49' $PageAppearance 0 $IdInfoLine ($Emoji * 49) -Fits
    Field-Row 'info-emoji50' $PageAppearance 0 $IdInfoLine ($Emoji * 50)
    Field-Row 'info-cjk199' $PageAppearance 0 $IdInfoLine (Cjk 199)
    Sel-Row 'info-sel'
    # an external archiver's program (Configuration > Packers and Unpackers > External Archivers;
    # the loader reads MAX_PATH + 1 bytes)
    Field-Row 'arch-cjk80' $PageArchivers $IdArchList $IdArchView ('C:\' + (Cjk 80) + '.exe') -Fits
    Field-Row 'arch-cjk90' $PageArchivers $IdArchList $IdArchView ('C:\' + (Cjk 90) + '.exe')
    # an edit list box's in-place edit (Configuration > User Menu, an item renamed)
    Elb-Row 'elb-ascii' 'Probe item'
    Elb-Row 'elb-cz' ([string][char]0x0158 + 'ada')
    Elb-Row 'elb-cjk' (Cjk 6)
    Elb-Row 'elb-emoji' ($Emoji + ' probe')
    # known limits, measured for Inbox items (run only when named: -Only limit); verdict INFO
    if ($Only -and (Want 'limit-elb-cjk100')) { Elb-Row 'limit-elb-cjk100' (Cjk 100) -Limit }
    if ($Only -and (Want 'limit-mp-cyr') -and -not $Acp) { Mp-Row 'limit-mp-cyr' ((-join ([char[]](0x041F, 0x0430, 0x0440, 0x043E, 0x043B, 0x044C))) + '1') '??????1' -Limit }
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
