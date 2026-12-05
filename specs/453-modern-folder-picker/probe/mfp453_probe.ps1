<#
.SYNOPSIS
    Feature 453 probe: Browse for a folder opens the modern Windows folder picker (the common item
    dialog in pick-folders mode) with a correct title, in the folder the caller gives, and hands the
    picked folder back whole; the Change Directory dialog has no "path hints" hyperlink.

.DESCRIPTION
    Route A (Change Directory, Shift+F7 = command 862): the path field (210), its menu button (362),
    the first menu item (Browse) by posted Down + Enter. Route B (Configuration > Drives, field 488,
    browse button 360). The probe tells the picker apart by its children: the modern dialog holds a
    'DUIViewWndClassName' window, the old SHBrowseForFolder tree does not. A child folder is picked
    by typing its name into the picker's folder field (the Edit under control 1148) and pressing
    Select Folder (id 1); nothing typed = the folder shown is picked.
    Rows:
      cd-title-cs  Czech UI; the field holds an accented folder. PASS = the picker's title equals the
                   Change Directory caption (read wide), the picker is modern, Select Folder with
                   nothing typed puts that same folder back into the field
      cd-hint      the Change Directory dialog has no control 457 (IDC_CHANGEDIR_HINT)
      cd-child     English; the field holds a folder; its child (20 CJK letters) typed in the picker:
                   PASS = the field holds the child path whole
      cd-missing   the field holds a folder that does not exist under an existing one: PASS = the
                   picker opens at the nearest existing parent (picked as it is)
      cd-cancel    Cancel in the picker: PASS = the field unchanged, nothing asked
      cd-long      a child of 90 CJK letters (> 259 bytes UTF-8) typed in the picker: PASS = refused
                   with "too long" (feature 286), the field unchanged
      drv-browse   Configuration > Drives browse: PASS = modern picker titled as the core asks,
                   Select Folder puts the initial folder back
    Driver of 098's library. MUST run through tools\run_on_hidden_desktop.ps1.
    Registry exported, restored and verified.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Lib,
    # the old tree hid hidden folders (%TEMP% lies under the hidden AppData): a visible, disposable folder
    [string]$FixtureBase
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (-not $Lib) { $Lib = Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object { $_.Path -ine $Exe })
if ($others.Count) { Write-Output ('NOT RUN: another tandemcommander.exe is running: ' + (($others | ForEach-Object { $_.Path }) -join '; ')); exit 3 }

. $Lib
if (-not $FixtureBase) { $FixtureBase = $TempRoot }
$FixtureBase = [IO.Path]::GetFullPath($FixtureBase).TrimEnd('\')
$Root = $FixtureBase + '\tc453_mfp'
$StartDir = $Root + '\start'
$OutDir = $Root + '\out'
$Key01 = 'HKCU\Software\Tandem Commander\Settings\Configuration'
$WmUserConfiguration = 0x8000 + 115
$TooLong = 'too long|p' + [char]0x0159 + 'li' + [char]0x0161 + ' dlouh'
$Acc = $Root + '\' + [char]0x017D + 'lu' + [char]0x0165 + 'ou' + [char]0x010D + 'k' + [char]0x00FD + ' k' + [char]0x016F + [char]0x0148
function Cjk([int]$n, [int]$base = 0x4E00) { return (-join (1..$n | ForEach-Object { [char]($base + $_) })) }
function U8([string]$s) { return $Utf8.GetByteCount($s) }
$Kid20 = Cjk 20
$Kid90 = Cjk 90

function Find-Btn([IntPtr]$Dlg, [int]$CtlId) {
    return (@([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::GetDlgCtrlID($_) -eq $CtlId -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1)
}
function Has-Ctl([IntPtr]$Dlg, [int]$CtlId) {
    return (@([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId -and [Drv098f]::GetParent($_) -eq $Dlg }).Count -gt 0)
}
function Set-Field([IntPtr]$Dlg, [int]$CtlId, [string]$Text) {
    $f = Find-Ctl $Dlg $CtlId
    if ($f -eq [IntPtr]::Zero) { throw "field $CtlId not found" }
    [void][Drv098f]::SetText($f, $Text, 5000)
    $held = [Drv098f]::GetText($f, 5000)
    if ($held -cne $Text) { throw ("field $CtlId did not take the text ({0} of {1} units)" -f $held.Length, $Text.Length) }
}
function Get-Field([IntPtr]$Dlg, [int]$CtlId) {
    $f = Find-Ctl $Dlg $CtlId
    if ($f -eq [IntPtr]::Zero) { return '<no field>' }
    return [Drv098f]::GetText($f, 5000)
}
# answers every window except $Keep: OK / Yes ('ok') or Cancel ('cancel'); until idle
function Serve453([int]$Id, $Keep = @(), [string]$Policy = 'ok', [double]$Seconds = 30) {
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
            [void]$r.Messages.Add($d)
            $pick = $null
            if ($Policy -eq 'ok') { $btn = Buttons $h; foreach ($want in @(6, 1)) { if (-not $pick) { $pick = $btn | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $want } | Select-Object -First 1 } } }
            if ($pick) { Click $pick } else { Close-Win $h }
            Start-Sleep -Milliseconds 500
        }
        Start-Sleep -Milliseconds 150
    }
    return $r
}
function Short([string]$s) {
    $s = $s -replace '\[Button id=\d+\] [^|]*(\||$)', ''
    $s = $s -replace '\[Static id=-?\d+\] ', ''
    if ($s.Length -gt 200) { $s = $s.Substring(0, 200) + '...' }
    return $s.Trim()
}
function Shown($r) { $m = (@($r.Messages | ForEach-Object { Short $_ }) -join ' || '); if ($m) { return $m } else { return 'nothing' } }
function Run-Row([string]$Case, [scriptblock]$Body) {
    $before = Reports; $script:RowId = 0; $script:RowFatal = $null
    try { & $Body }
    catch { Row $Case 'ERROR' 'FAIL' $_.Exception.Message }
    finally { if ($script:RowId) { End-Row $Case $script:RowId $script:RowFatal $before } }
}
function Kinds([IntPtr]$W) { return @([Drv098f]::Kids($W) | ForEach-Object { [Drv098f]::Cls($_) } | Sort-Object -Unique) }
function Is-Modern([IntPtr]$W) { return (@(Kinds $W) -contains 'DUIViewWndClassName') }
# the picker's folder field: in the pick-folders form an Edit with id 1152 (edt1) right in the
# dialog (measured on Windows 11); the file form's name box (the Edit inside control 1148) as a fallback
function Folder-Edit([IntPtr]$W) {
    $direct = @([Drv098f]::Kids($W) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::GetDlgCtrlID($_) -eq 1152 -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
    if ($direct) { return $direct }
    foreach ($k in [Drv098f]::Kids($W)) {
        if ([Drv098f]::Cls($k) -ne 'Edit' -or -not [Drv098f]::IsWindowVisible($k)) { continue }
        $p = [Drv098f]::GetParent($k)
        for ($i = 0; $i -lt 3 -and $p -ne [IntPtr]::Zero -and $p -ne $W; $i++) {
            if ([Drv098f]::GetDlgCtrlID($p) -eq 1148) { return $k }
            $p = [Drv098f]::GetParent($p)
        }
    }
    return [IntPtr]::Zero
}
# opens the picker from the Change Directory menu button: Down + Enter on the menu (first item = Browse)
function Open-PickerFromMenu([int]$Id, [IntPtr]$Dlg) {
    $b = Find-Btn $Dlg 362
    if (-not $b) { throw 'the menu button (362) was not found' }
    $known = Get-Tops $Id
    # WM_USER_BUTTON (WM_APP + 244): the menu as from the keyboard, its first item (Browse) selected
    [void][Drv098f]::PostMessageW($Dlg, 0x8000 + 244, [IntPtr]362, [IntPtr]1)
    $menu = [IntPtr]::Zero
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 5 -and $menu -eq [IntPtr]::Zero) {
        $menu = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq 'PopupMenuClass' -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
        if (-not $menu) { $menu = [IntPtr]::Zero; Start-Sleep -Milliseconds 100 }
    }
    if ($menu -eq [IntPtr]::Zero) { $script:MenuWhy = 'no menu window (PopupMenuClass) appeared'; return [IntPtr]::Zero }
    $known = Get-Tops $Id
    Start-Sleep -Milliseconds 500
    [void][Drv098f]::PostMessageW($menu, 0x0100, [IntPtr]0x0D, [IntPtr]1)
    [void][Drv098f]::PostMessageW($menu, 0x0101, [IntPtr]0x0D, [IntPtr]::new(0xC0000001L))
    $w = Wait-NewWin $Id $known 20
    if ($w -eq [IntPtr]::Zero) { $script:MenuWhy = 'the menu opened, Enter opened no window' }
    if ($w -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 2500 }
    return $w
}
# in the picker: optionally type a name into the folder field, then press Select Folder / OK (1) or Cancel (2)
function Finish-Picker([IntPtr]$W, [string]$Type, [int]$Button = 1) {
    $typed = 'no'
    if ($Type) {
        $e = Folder-Edit $W
        if ($e -eq [IntPtr]::Zero) {
            $edits = @([Drv098f]::Kids($W) | Where-Object { @('Edit', 'ComboBox', 'ComboBoxEx32') -contains [Drv098f]::Cls($_) } | ForEach-Object { $p = [Drv098f]::GetParent($_); '{0}#{1} vis={2} parent {3}#{4}' -f [Drv098f]::Cls($_), [Drv098f]::GetDlgCtrlID($_), [Drv098f]::IsWindowVisible($_), [Drv098f]::Cls($p), [Drv098f]::GetDlgCtrlID($p) })
            return ('no folder field; edits: ' + ($edits -join '; '))
        }
        [void][Drv098f]::SetText($e, $Type, 5000)
        $typed = if ([Drv098f]::GetText($e, 5000) -ceq $Type) { 'yes' } else { 'not taken' }
        Start-Sleep -Milliseconds 300
    }
    $btn = Buttons $W | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $Button } | Select-Object -First 1
    if ($btn) { Click $btn } else { Post-Cmd $W $Button }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 8 -and [Drv098f]::IsWindow($W) -and [Drv098f]::IsWindowVisible($W)) { Start-Sleep -Milliseconds 100 }
    return ('typed ' + $typed)
}
function Lang([string]$Slg) { & reg.exe add $Key01 /v 'Language' /t REG_SZ /d $Slg /f | Out-Null }

# Change Directory row: $Init in the field, the picker opened from the menu, $Type typed (or not),
# $Button pressed; checks by $Check (a scriptblock over $facts)
# review 2 of 453: the caller's comment line is shown in the picker (IFileDialogCustomize::AddText) -
# a child window with that text, or else an element of that name in the UI Automation tree
function Picker-Shows([IntPtr]$W, [string]$Text) {
    foreach ($k in [Drv098f]::Kids($W)) { if ([Drv098f]::Txt($k) -ceq $Text) { return 'window' } }
    try {
        Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes -ErrorAction Stop
        $el = [System.Windows.Automation.AutomationElement]::FromHandle($W)
        $cond = New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::NameProperty, $Text)
        if ($el.FindFirst([System.Windows.Automation.TreeScope]::Descendants, $cond)) { return 'automation' }
    } catch { return ('automation error: ' + $_.Exception.Message) }
    return 'no'
}

function Cd-Row([string]$Case, [string]$Init, [string]$Type, [int]$Button, [string]$Expect, [switch]$Refuse, [switch]$TitleCheck, [switch]$Czech, [string]$Comment = '') {
    Run-Row $Case {
        if ($Czech) { Lang 'czech.slg' }
        $id = Start-Tc $StartDir; $script:RowId = $id
        $dlg = Open-ByCmd $id 862 15
        if ($dlg -eq [IntPtr]::Zero) { throw 'Change Directory (862) opened no window' }
        $caption = [Drv098f]::Txt($dlg)
        Set-Field $dlg 210 $Init
        $w = Open-PickerFromMenu $id $dlg
        if ($w -eq [IntPtr]::Zero) { Close-Win $dlg; Row $Case 'RUN' 'NOT DRIVEN' ('no picker window opened from the menu: ' + $script:MenuWhy); return }
        $title = [Drv098f]::Txt($w)
        $modern = Is-Modern $w
        if ($Type -and -not $modern) { Close-Win $w; Start-Sleep -Milliseconds 400; Close-Win $dlg; [void](Serve453 $id @() 'cancel' 10); Row $Case 'RUN' 'FAIL' ("the old picker (no folder field to type into); title '{0}'; children: {1}" -f (Esc $title), ((Kinds $w) -join ',')); return }
        $shows = if ($Comment) { Picker-Shows $w $Comment } else { '' }
        $how = Finish-Picker $w $Type $Button
        $r = Serve453 $id @($dlg) 'ok'
        $script:RowFatal = $r.Fatal; if (-not $script:RowFatal) { $script:RowFatal = Fatal-Win $id }
        $s = Shown $r
        $now = Get-Field $dlg 210
        Close-Win $dlg; Start-Sleep -Milliseconds 400; [void](Serve453 $id @() 'cancel' 10)
        $titleOk = (-not $TitleCheck) -or ($title -ceq $caption)
        if ($Refuse) { $verdict = ($s -match $TooLong) -and (@($r.Messages).Count -eq 1) -and ($now -ceq $Init) }
        else { $verdict = ($s -eq 'nothing') -and ($now -ceq $Expect) }
        $commentOk = (-not $Comment) -or ($shows -eq 'window') -or ($shows -eq 'automation')
        $ok = (-not $script:RowFatal) -and (-not $r.TimedOut) -and $modern -and $titleOk -and $verdict -and $commentOk
        Row $Case 'RUN' (V $ok) ("caption '{0}'; picker title '{1}' (same: {2}); modern {3}; {4}; asked: {5}; field after: {6} units / {7} bytes, tail '{8}', as expected: {9}{10}{11}" -f (Esc $caption), (Esc $title), ($title -ceq $caption), $modern, $how, $s, $now.Length, (U8 $now), (Tail $now 30), ($(if ($Refuse) { $now -ceq $Init } else { $now -ceq $Expect })), $(if ($Comment) { "; comment '" + $Comment + "' shown: " + $shows } else { '' }), $(if ($r.TimedOut) { '; TIMED OUT' } else { '' }))
    }
}

$Cases = [ordered]@{}
$Cases['cd-title-cs'] = { Cd-Row 'cd-title-cs' $Acc '' 1 $Acc -TitleCheck -Czech }
$Cases['cd-hint'] = {
    Run-Row 'cd-hint' {
        $id = Start-Tc $StartDir; $script:RowId = $id
        $dlg = Open-ByCmd $id 862 15
        if ($dlg -eq [IntPtr]::Zero) { throw 'Change Directory (862) opened no window' }
        $has = Has-Ctl $dlg 457
        $texts = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 457 } | ForEach-Object { [Drv098f]::Txt($_) }) -join '|'
        Close-Win $dlg; Start-Sleep -Milliseconds 400
        Row 'cd-hint' 'RUN' (V (-not $has)) ("control 457 present: {0} ('{1}')" -f $has, (Esc $texts))
    }
}
$Cases['cd-child'] = { Cd-Row 'cd-child' ($Root + '\pc') $Kid20 1 ($Root + '\pc\' + $Kid20) -Comment 'Select the target directory.' }
$Cases['cd-missing'] = { Cd-Row 'cd-missing' ($Root + '\pc\gone\deeper') '' 1 ($Root + '\pc') }
$Cases['cd-cancel'] = { Cd-Row 'cd-cancel' ($Root + '\pc') '' 2 ($Root + '\pc') }
$Cases['cd-long'] = { Cd-Row 'cd-long' ($Root + '\pl') $Kid90 1 '' -Refuse }
# find-browse (review 453): the Find dialog runs on its own thread; Browse there opens the modern picker
$Cases['find-browse'] = {
    Run-Row 'find-browse' {
        $id = Start-Tc $StartDir; $script:RowId = $id
        $find = Open-ByCmd $id 741 15
        if ($find -eq [IntPtr]::Zero) { throw 'Find (741) opened no window' }
        Start-Sleep -Milliseconds 4000
        $lookBefore = Get-Field $find 2501
        $lookCombo = @([Drv098f]::Kids($find) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2501 }) | Select-Object -First 1
        # review 4: Find reads the selection it stored when the field lost the focus - so the field
        # gets the focus first (WM_NEXTDLGCTL), then the whole text is selected (CB_SETEDITSEL 0..-1);
        # the Browse button's menu then takes the focus and the selection is stored, as with a click
        [void][Drv098f]::Send($find, 0x0028, $lookCombo.ToInt64(), 1, 3000)
        Start-Sleep -Milliseconds 300
        [void][Drv098f]::Send($lookCombo, 0x0142, 0, 0xFFFF0000, 3000) # the whole text is the start folder
        Out ('find-browse: look-in before: ' + (Esc $lookBefore))
        $menu = [IntPtr]::Zero
        for ($try = 1; $try -le 4 -and $menu -eq [IntPtr]::Zero; $try++) {
            Post-Cmd $find 2502
            $sw = [Diagnostics.Stopwatch]::StartNew()
            while ($sw.Elapsed.TotalSeconds -lt 4 -and $menu -eq [IntPtr]::Zero) {
                $menu = @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq 'PopupMenuClass' -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
                if (-not $menu) { $menu = [IntPtr]::Zero; Start-Sleep -Milliseconds 50 }
            }
            Out ("find-browse: try $try menu " + $menu)
        }
        if ($menu -eq [IntPtr]::Zero) { Close-Win $find; Row 'find-browse' 'RUN' 'NOT DRIVEN' 'no menu'; return }
        $known = Get-Tops $id
        [void][Drv098f]::PostMessageW($menu, 0x0100, [IntPtr]0x24, [IntPtr]1)
        [void][Drv098f]::PostMessageW($menu, 0x0101, [IntPtr]0x24, [IntPtr]::new(0xC0000001L))
        Out ("find-browse: menu still visible after Home: " + ([Drv098f]::IsWindow($menu) -and [Drv098f]::IsWindowVisible($menu)))
        [void][Drv098f]::PostMessageW($menu, 0x0100, [IntPtr]0x0D, [IntPtr]1)
        [void][Drv098f]::PostMessageW($menu, 0x0101, [IntPtr]0x0D, [IntPtr]::new(0xC0000001L))
        $w = Wait-NewWin $id $known 20
        $tops = @(Get-Tops $id | ForEach-Object { '{0}:{1}' -f [Drv098f]::Cls($_), (Esc ([Drv098f]::Txt($_))) }) -join '; '
        $look = Get-Field $find 2501
        if ($w -eq [IntPtr]::Zero) { Close-Win $find; Row 'find-browse' 'RUN' 'FAIL' ('Browse opened no window; look-in after: ' + (Esc $look) + '; tops: ' + $tops); return }
        Start-Sleep -Milliseconds 2500
        $title = [Drv098f]::Txt($w)
        $cls = [Drv098f]::Cls($w)
        $modern = Is-Modern $w
        $q = [uint32]0
        $tidFind = [Drv098f]::GetWindowThreadProcessId($find, [ref]$q)
        $tidPick = [Drv098f]::GetWindowThreadProcessId($w, [ref]$q)
        $tidMain = [Drv098f]::GetWindowThreadProcessId((Get-Main $id), [ref]$q)
        $findResponds = [Drv098f]::Send($find, 0, 0, 0, 3000)
        $how = Finish-Picker $w '' 1
        Start-Sleep -Milliseconds 1500
        $lookAfter = Get-Field $find 2501
        Close-Win $find; Start-Sleep -Milliseconds 400; [void](Serve453 $id @() 'cancel' 10)
        $kept = ($lookAfter -ceq $lookBefore)
        Row 'find-browse' 'RUN' (V ($modern -and $kept -and $findResponds)) ("window class {0} title '{1}'; modern {2}; thread find {3} picker {4} main {5}; find answers WM_NULL while picker open: {6}; {7}; look-in after: {8}; start folder kept: {9}" -f $cls, (Esc $title), $modern, $tidFind, $tidPick, $tidMain, $findResponds, $how, (Esc $lookAfter), $kept)
    }
}
$Cases['drv-browse'] = {
    Run-Row 'drv-browse' {
        $id = Start-Tc $StartDir; $script:RowId = $id
        $known = Get-Tops $id
        [void][Drv098f]::PostMessageW((Get-Main $id), $WmUserConfiguration, [IntPtr]6, [IntPtr]0)
        $dlg = Wait-NewWin $id $known 15
        if ($dlg -eq [IntPtr]::Zero) { throw 'Configuration (mode 6) opened no window' }
        $init = $Root + '\pc'
        Set-Field $dlg 488 $init
        $b = Find-Btn $dlg 360
        if (-not $b) { throw 'the browse button (360) was not found' }
        $known = Get-Tops $id
        Click $b
        $w = Wait-NewWin $id $known 20
        if ($w -eq [IntPtr]::Zero) { Close-Win $dlg; Row 'drv-browse' 'RUN' 'NOT DRIVEN' 'the browse button opened no window'; return }
        Start-Sleep -Milliseconds 2500
        $title = [Drv098f]::Txt($w)
        $modern = Is-Modern $w
        $how = Finish-Picker $w '' 1
        $r = Serve453 $id @($dlg) 'ok'
        $script:RowFatal = $r.Fatal; if (-not $script:RowFatal) { $script:RowFatal = Fatal-Win $id }
        $s = Shown $r
        $now = Get-Field $dlg 488
        Close-Win $dlg; Start-Sleep -Milliseconds 400; [void](Serve453 $id @() 'cancel' 10)
        $ok = (-not $script:RowFatal) -and $modern -and ($title.Length -gt 0) -and ($s -eq 'nothing') -and ($now -ceq $init)
        Row 'drv-browse' 'RUN' (V $ok) ("picker title '{0}'; modern {1}; {2}; asked: {3}; field after '{4}', as expected: {5}" -f (Esc $title), $modern, $how, $s, (Tail $now 30), ($now -ceq $init))
    }
}

# ---- main --------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc453_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir $OutDir
    NewDir $Acc
    NewDir ($Root + '\pc\' + $Kid20)
    NewDir ($Root + '\pl\' + $Kid90)
    Set-Config
    Out ("mfp453_probe (feature 453) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; ACP {1}; registry key existed {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), [Drv098f]::GetACP(), $existed)
    Out ("Fixture : {0}; accented folder {1} units; long child {2} bytes" -f $Root, $Acc.Length, (U8 ($Root + '\pl\' + $Kid90)))
    Out ''
    foreach ($k in @($Cases.Keys)) {
        if (Want $k) {
            # every row starts from the user's configuration (a row's exit writes it back)
            & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
            if ($existed) { & cmd.exe /c "reg import `"$backup`" >nul 2>&1" }
            Set-Config
            & $Cases[$k]
        }
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } }
    catch { Out ("Fixture: could not delete $Root : " + $_.Exception.Message) }
    $leftover = @($Started | Where-Object { Test-Alive $_ })
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, $leftover.Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
