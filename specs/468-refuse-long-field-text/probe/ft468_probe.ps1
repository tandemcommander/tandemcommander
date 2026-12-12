<#
.SYNOPSIS
    Feature 468 probe: a text whose UTF-8 form does not fit the program's buffer, typed into a core
    edit list box's in-place edit or a configuration field, is refused with a message and kept as
    typed - never stored cut.

.DESCRIPTION
    Rows elb-* (Elb468-Row): Configuration > User Menu, the seeded item renamed in the list's in-place
    edit (F2, wide WM_SETTEXT), then Enter / Tab / WM_KILLFOCUS (the focus leaving the edit).
      too long (100 CJK letters, 300 bytes > 259): PASS = a "too long" message, the in-place edit still
      open and holding the typed text; Esc discards it; after Configuration OK and the exit the registry
      holds the seeded name.
      fits (86 CJK letters, 258 bytes): PASS = nothing asked, the edit closed, the registry holds the
      typed name whole after the exit.
      retry: refused, then the text shortened to 86 letters and Enter - stored whole.
      killfocus: WM_KILLFOCUS naming Configuration's OK button (a click on OK); away: WM_KILLFOCUS with
      no window (another program took the focus) - no message, the edit open with the text.
      cancel: WM_KILLFOCUS naming Configuration's Cancel button - the edit given up, nothing asked,
      the seeded name kept.
    Rows prefix-* (Field-Row): Configuration > Main Window, the title bar prefix (buffer 100 bytes):
      34 CJK letters (102 bytes) refused with "too long", Configuration stays, the field as typed;
      33 CJK letters (99 bytes) accepted and kept whole.
    Rows wrong-* (review 1): a refused edit left open, keys sent to the list box do not move the
      selection, the edit's text is saved into the item it was opened on (also after its page was
      hidden and shown again).
    Rows cmd-* : Configuration > Command Shell, the custom arguments / program refused when too long.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows. Derived from specs\465-window-text-reads\probe\wt_probe.ps1.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Lib
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (-not $Lib) { $Lib = Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('REFUSED: the program already runs: ' + (($others | ForEach-Object { $_.Path }) -join '; ')); exit 99 }

. $Lib
$Root = $TempRoot + '\tc468'
$StartDir = $Root + '\start'
$Key01 = 'HKCU:\Software\Tandem Commander\Settings'
$WmUserConfiguration = 0x8000 + 115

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
function Run-Row([string]$Case, [scriptblock]$Body) {
    if (-not (Want $Case)) { return }
    $before = Reports; $script:RowId = 0; $script:RowFatal = $null
    try { & $Body }
    catch { Row $Case 'ERROR' 'FAIL' $_.Exception.Message }
    finally { if ($script:RowId) { End-Row $Case $script:RowId $script:RowFatal $before } }
}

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
$PageUserMenu = 15; $IdMenuItems = 351
$PageMainWindow = 5; $IdTitlePrefix = 2686
function Cjk([int]$n) { return (-join (1..$n | ForEach-Object { [char](0x4E00 + $_) })) }
function Elb-Edit([IntPtr]$Cfg, [IntPtr]$Lb) {
    return (@([Drv098f]::Kids($Cfg) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) -and [Drv098f]::GetParent($_) -eq $Lb }) | Select-Object -First 1)
}
# $How: enter | tab | killfocus | cancel (the focus going to the dialog's Cancel: the edit given up,
# nothing asked - -GivenUp); -Retry <text>: after the refusal the edit's text replaced by <text> and
# Enter - stored whole
function Elb468-Row([string]$Case, [string]$Text, [string]$How, [switch]$Fits, [switch]$GivenUp, [string]$Retry) {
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
        $ed = Elb-Edit $cfg $lb
        if (-not $ed) { throw 'F2 opened no in-place edit' }
        [void][Drv098f]::SetText($ed, $Text, 5000)
        $held = [Drv098f]::GetText($ed, 5000)
        if ($held -cne $Text) { throw 'the in-place edit did not take the text' }
        switch ($How) {
            'enter' { [void][Drv098f]::Send($ed, 0x0100, 0x0D, 0, 5000) }       # WM_KEYDOWN VK_RETURN
            'tab' { [void][Drv098f]::Send($ed, 0x0100, 0x09, 0, 5000) }         # WM_KEYDOWN VK_TAB
            'killfocus' {
                # WM_KILLFOCUS naming Configuration's OK button as the window taking the focus (a click on OK)
                $okb = Buttons $cfg | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 5 -and [Drv098f]::GetParent($_) -eq $cfg } | Select-Object -First 1
                if (-not $okb) { throw 'the OK button of Configuration not found' }
                [void][Drv098f]::Send($ed, 0x0008, $okb.ToInt64(), 0, 5000)
            }
            'away' { [void][Drv098f]::Send($ed, 0x0008, 0, 0, 5000) }           # WM_KILLFOCUS to no window of this thread (another program)
            'cancel' {
                # WM_KILLFOCUS naming the Configuration's Cancel button as the window taking the focus
                $cancel = Buttons $cfg | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2 -and [Drv098f]::GetParent($_) -eq $cfg } | Select-Object -First 1
                if (-not $cancel) { throw 'the Cancel button of Configuration not found' }
                [void][Drv098f]::Send($ed, 0x0008, $cancel.ToInt64(), 0, 5000)
            }
        }
        Start-Sleep -Milliseconds 600
        $r = Serve-Keep $id @($cfg) 15
        if ($r.Fatal) { $script:RowFatal = $r.Fatal; Row $Case 'RUN' 'FAIL' ('fatal: ' + $r.Fatal); return }
        $ed2 = Elb-Edit $cfg $lb
        $open = [bool]$ed2
        $now = $(if ($open) { [Drv098f]::GetText($ed2, 5000) } else { '' })
        $kept = $open -and ($now -ceq $Text)
        $shown = Shown $r
        if ($Fits -or $GivenUp) { $ok = (-not $open) -and ($shown -eq 'nothing') }
        elseif ($How -eq 'away') { $ok = $kept -and ($shown -eq 'nothing') }   # kept open, no message from a background window
        else { $ok = $kept -and ($shown -match 'too long') }
        Row $Case 'RUN' (V ($ok -and -not $r.TimedOut)) ("typed {0} units / {1} bytes, {2}; asked: {3}; edit open {4}, holds the typed text {5}" -f $Text.Length, (U8Len $Text), $How, $shown, $open, $kept)
        if ($open -and $Retry) {
            [void][Drv098f]::SetText($ed2, $Retry, 5000)
            [void][Drv098f]::Send($ed2, 0x0100, 0x0D, 0, 5000)   # WM_KEYDOWN VK_RETURN
            Start-Sleep -Milliseconds 600
            $r3 = Serve-Keep $id @($cfg) 10
            $open = [bool](Elb-Edit $cfg $lb)
            Row $Case 'RETRY' (V ((-not $open) -and (Shown $r3) -eq 'nothing')) ("shortened to {0} units / {1} bytes, Enter; asked: {2}; edit open {3}" -f $Retry.Length, (U8Len $Retry), (Shown $r3), $open)
        }
        if ($open) {
            [void][Drv098f]::Send($ed2, 0x0100, 0x1B, 0, 5000)   # WM_KEYDOWN VK_ESCAPE: discard
            Start-Sleep -Milliseconds 400
        }
        Cfg-Ok $cfg; Start-Sleep -Milliseconds 700
        $r2 = Serve-Keep $id @()
        $script:RowFatal = $r2.Fatal
        $script:ElbDrove = $true
    }
    if ($script:ElbDrove) {
        $name = Reg-Get 'User Menu\1' 'Item Name'
        $want = $(if ($Fits) { $Text } elseif ($Retry) { $Retry } else { 'probe465' })
        Row $Case 'SAVED' (V ($name -ceq $want)) ("the item's name in the registry after the exit: '{0}' ({1} units); expected the {2} name: {3}" -f (Tail $name 12), $(if ($null -eq $name) { 0 } else { $name.Length }), $(if ($Fits) { 'typed' } elseif ($Retry) { 'shortened' } else { 'seeded' }), ($name -ceq $want))
    }
}

# --- review 1: a refused in-place edit left open (its page hidden and shown again, or not); keys sent
# to the list box (Down) must not move the selection under the open edit, and the edit's text is saved
# into the item it was opened on. PASS = item 1 renamed, item 2 never edited keeps 'second468'.
function TvSend([IntPtr]$tv, [int]$msg, [long]$w, [long]$l) {
    $res = [IntPtr]::Zero
    [void][Drv098f]::SendMessageTimeoutW($tv, [uint32]$msg, [IntPtr]$w, [IntPtr]$l, 0, 5000, [ref]$res)
    return $res.ToInt64()
}
function Seed-Two {
    Seed-UserMenu
    Reg-Set 'User Menu\2' 'Item Name' 'second468' String
    Reg-Set 'User Menu\2' 'Command' 'notepad.exe' String
    Reg-Set 'User Menu\2' 'Arguments' '' String
    Reg-Set 'User Menu\2' 'Initial Directory' '$(FullPath)' String
    Reg-Set 'User Menu\2' 'Execute Through Shell' 0 DWord
    Reg-Set 'User Menu\2' 'Close Shell Window' 0 DWord
    Reg-Set 'User Menu\2' 'Open Shell Window' 0 DWord
    Reg-Set 'User Menu\2' 'Type' 0 DWord
}
# -Submenu (review 2): after the refusal the page's Submenu check box is clicked - the owner inserts the
# submenu's closing item after the edited one while the refused edit is open; the edit stays on item 1
# and the text is saved there (item 2 = the closing item, item 3 = 'second468')
function Wrong-Row([string]$Case, [switch]$PageSwitch, [switch]$Submenu) {
    if (-not (Want $Case)) { return }
    $script:ElbDrove = $false
    Run-Row $Case {
        Seed-Two
        Reg-Set 'Configuration' 'Last Focused Page' $PageUserMenu DWord
        $id = Start-Tc $StartDir; $script:RowId = $id
        $cfg = Open-Config $id
        if ($cfg -eq [IntPtr]::Zero) { throw 'Configuration opened no window' }
        Select-First $cfg $IdMenuItems
        $lb = @([Drv098f]::Kids($cfg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $IdMenuItems -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
        [void][Drv098f]::Send($lb, 0x0100, 0x71, 0, 5000)   # F2
        Start-Sleep -Milliseconds 400
        $ed = Elb-Edit $cfg $lb
        if (-not $ed) { throw 'F2 opened no in-place edit' }
        [void][Drv098f]::SetText($ed, (Cjk 100), 5000)
        [void][Drv098f]::Send($ed, 0x0100, 0x0D, 0, 5000)   # Enter -> refused
        Start-Sleep -Milliseconds 600
        $r = Serve-Keep $id @($cfg) 15
        Row $Case 'REFUSED' (V (((Shown $r) -match 'too long') -and [bool](Elb-Edit $cfg $lb))) ("asked: {0}; edit open {1}" -f (Shown $r), [bool](Elb-Edit $cfg $lb))
        if ($PageSwitch) {
            $tv = @([Drv098f]::Kids($cfg) | Where-Object { [Drv098f]::Cls($_) -eq 'SysTreeView32' -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
            if (-not $tv) { throw 'no tree' }
            $cur = TvSend $tv 0x110A 9 0           # TVM_GETNEXTITEM TVGN_CARET
            $other = TvSend $tv 0x110A 7 $cur      # TVGN_PREVIOUSVISIBLE
            if (-not $other) { $other = TvSend $tv 0x110A 6 $cur }
            [void](TvSend $tv 0x110B 9 $other)     # TVM_SELECTITEM TVGN_CARET: another page
            Start-Sleep -Milliseconds 600
            $r1 = Serve-Keep $id @($cfg) 10
            [void](TvSend $tv 0x110B 9 $cur)       # back to User Menu
            Start-Sleep -Milliseconds 600
            $r2 = Serve-Keep $id @($cfg) 10
            Row $Case 'BACK' 'INFO' ("another page and back; asked: {0} / {1}; edit open {2}" -f (Shown $r1), (Shown $r2), [bool](Elb-Edit $cfg $lb))
        }
        if ($Submenu) {
            $chk = Find-Any $cfg 366 'Button'
            if (-not $chk) { throw 'the Submenu check box (366) not found' }
            [void][Drv098f]::Send($chk, 0x00F5, 0, 0, 5000)   # BM_CLICK
            Start-Sleep -Milliseconds 600
            $r1 = Serve-Keep $id @($cfg) 10
            $cnt = [IntPtr]::Zero
            [void][Drv098f]::SendMessageTimeoutW($lb, 0x018B, [IntPtr]::Zero, [IntPtr]::Zero, 0, 5000, [ref]$cnt)  # LB_GETCOUNT
            Row $Case 'SUBMENU' 'INFO' ("Submenu clicked; asked: {0}; edit open {1}; rows in the list {2}" -f (Shown $r1), [bool](Elb-Edit $cfg $lb), $cnt.ToInt64())
        }
        $ed2 = Elb-Edit $cfg $lb
        if (-not $ed2) { Row $Case 'STATE' 'FAIL' 'the refused edit is not open'; Cfg-Ok $cfg; Start-Sleep -Milliseconds 700; [void](Serve-Keep $id @()); return }
        [void][Drv098f]::Send($lb, 0x0100, 0x28, 0, 5000)   # WM_KEYDOWN VK_DOWN to the list box
        Start-Sleep -Milliseconds 300
        $res = [IntPtr]::Zero
        [void][Drv098f]::SendMessageTimeoutW($lb, 0x0188, [IntPtr]::Zero, [IntPtr]::Zero, 0, 5000, [ref]$res)  # LB_GETCURSEL
        $ed3 = Elb-Edit $cfg $lb
        Row $Case 'KEY' (V (($res.ToInt64() -eq 0) -and [bool]$ed3)) ("Down to the list box: selection {0} (0 = unchanged); edit still open {1}" -f $res.ToInt64(), [bool]$ed3)
        if ($ed3) {
            [void][Drv098f]::SetText($ed3, 'renamed468', 5000)
            [void][Drv098f]::Send($ed3, 0x0100, 0x0D, 0, 5000)   # Enter
            Start-Sleep -Milliseconds 600
            [void](Serve-Keep $id @($cfg) 10)
        }
        Cfg-Ok $cfg; Start-Sleep -Milliseconds 700
        $rr = Serve-Keep $id @()
        $script:RowFatal = $rr.Fatal
        $script:ElbDrove = $true
    }
    if ($script:ElbDrove) {
        $n1 = Reg-Get 'User Menu\1' 'Item Name'; $n2 = Reg-Get 'User Menu\2' 'Item Name'; $n3 = Reg-Get 'User Menu\3' 'Item Name'
        if ($Submenu) { $ok = ($n1 -ceq 'renamed468') -and ($n3 -ceq 'second468') -and ($n2 -cne 'renamed468') }
        else { $ok = ($n1 -ceq 'renamed468') -and ($n2 -ceq 'second468') }
        Row $Case 'SAVED' (V $ok) ("item 1 '{0}', item 2 '{1}', item 3 '{2}' (PASS = 'renamed468' / {3})" -f (Tail $n1 20), (Tail $n2 20), (Tail $n3 20), $(if ($Submenu) { "the closing item / 'second468'" } else { "'second468' / none" }))
    }
}
$PageCmdShell = 17; $IdCmdProg = 6230; $IdCmdArgs = 6233

$backup = Join-Path $env:TEMP 'tc468_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    Out ("ft468_probe (too long texts refused) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; probe ACP {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, [Drv098f]::GetACP())
    Out ''
    Elb468-Row 'elb-cjk100-enter' (Cjk 100) 'enter'
    Elb468-Row 'elb-cjk100-tab' (Cjk 100) 'tab'
    Elb468-Row 'elb-cjk100-killfocus' (Cjk 100) 'killfocus'
    Elb468-Row 'elb-cjk100-away' (Cjk 100) 'away'
    Elb468-Row 'elb-cjk100-retry' (Cjk 100) 'enter' -Retry (Cjk 86)
    Elb468-Row 'elb-cjk100-cancel' (Cjk 100) 'cancel' -GivenUp
    Elb468-Row 'elb-cjk86-enter' (Cjk 86) 'enter' -Fits
    Elb468-Row 'elb-ascii-enter' 'Probe item 468' 'enter' -Fits
    Field-Row 'prefix-cjk34' $PageMainWindow 0 $IdTitlePrefix (Cjk 34)
    Field-Row 'prefix-cjk33' $PageMainWindow 0 $IdTitlePrefix (Cjk 33) -Fits
    Wrong-Row 'wrong-direct'
    Wrong-Row 'wrong-pageswitch' -PageSwitch
    Wrong-Row 'wrong-submenu' -Submenu
    # Command Shell page (feature 071): the custom program (SAL_MAX_PATH_UTF8 = 98302 bytes) and arguments
    # (SAL_SHELL_ARGS_MAX = 32772 bytes), stored whatever the preset
    Field-Row 'cmd-args-cjk11000' $PageCmdShell 0 $IdCmdArgs (Cjk 11000)
    Field-Row 'cmd-args-cjk10000' $PageCmdShell 0 $IdCmdArgs (Cjk 10000) -Fits
    Field-Row 'cmd-prog-cjk33000' $PageCmdShell 0 $IdCmdProg ('C:\' + (Cjk 33000) + '.exe')
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.UTF8Encoding $false)) }
}
exit $nf
