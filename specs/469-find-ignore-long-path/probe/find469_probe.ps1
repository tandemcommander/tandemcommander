<#
.SYNOPSIS
    Feature 469 probe: a path of more than 259 UTF-8 bytes in Find's ignore list (Find > Options >
    Ignore) - added from the Find log, or loaded from the configuration - never overflows the list's
    display buffer, is never stored cut and is used whole by the search.

.DESCRIPTION
    Long paths are made of CJK letters (3 bytes each, 1 UTF-16 unit): far over 259 bytes, under
    260 UTF-16 units. Rows:
      log        the route of the backlog item: Find (741) in a fixture folder holding a folder of
                 150 CJK letters whose listing is denied (an ACL deny of ListDirectory for the
                 current user): the Find log (CM_FIND_MESSAGES) holds the folder's error, Ignore,
                 OK; then Options > Ignore (CM_FIND_IGNORE) shows the list (it was strcpy'd into the
                 list's 260-byte buffer), OK. PASS = no fatal window, no report, exit 0, the list
                 holds 3 items (4 rows with the new-item row), and after the exit the registry holds the folder's path whole.
      load       the configuration holds an ignore path of 150 CJK letters (seeded); the program
                 starts, Find > Ignore shows the list, OK. PASS = nothing asked at the start (the
                 loader read the value into MAX_PATH bytes: "Error Loading Configuration" and an
                 empty item), 2 items (3 rows), the registry holds the seeded path whole after the exit.
      edit-empty as load, then F2 on the long item, Enter (review 1 of 469: a changed text of the cut
                 edit was stored cut; review 2: refusing the edit lost the rename). PASS = the edit
                 opens empty (the long path is never put into it), nothing asked, the registry holds
                 the seeded path whole after the exit.
      edit-char  as edit-empty, the edit started by typing 'x' (WM_CHAR): it holds 'x'; Esc - the
                 seeded path whole.
      edit-replace F2 on the long item, 'probe469', Enter: item 1 is 'probe469' (a new text replaces
                 a long one whole).
      edit-new   as load, F2 on the short item 2 (it opens with its text), 'probe469', Enter: item 2
                 is 'probe469', item 1 whole.
      search     the configuration holds a long ignore path (200 CJK letters, 600+ bytes, not an
                 existing folder) and the relative item 'ign469'; Find '*469.txt' in a folder with
                 sub\a469.txt and ign469\b469.txt. PASS = nothing asked, found 1 (a469.txt): the
                 long item is loaded (an empty item ignored every subfolder) and does not switch the
                 whole list off (Prepare refused a path of 520+ bytes and searched without it).
    Typing is not driven: texts are set by WM_SETTEXT, keys sent as WM_KEYDOWN, buttons clicked
    by BM_CLICK. Driver of 311's probe (098's library). MUST run through
    tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified; the fixture's ACL
    deny is removed before the fixture is deleted.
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
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -eq $_ }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('NOT RUN: tandemcommander.exe is running: ' + (($others | ForEach-Object { $_.Path }) -join '; ')); exit 3 }

. $Lib
$Root = $TempRoot + '\tc469'
$StartDir = $Root + '\start'
$FindDir = $Root + '\find'
$SearchDir = $Root + '\search'
$Key01 = 'HKCU:\Software\Tandem Commander\Settings'
$IgnSub = 'Configuration\Find Ignore'

function Cjk([int]$n, [int]$base = 0x4E00) { return (-join (1..$n | ForEach-Object { [char]($base + $_) })) }
$Denied = $FindDir + '\' + (Cjk 150)                  # listing denied: the Find log's error
$LongIgn = $FindDir + '\' + (Cjk 150 0x5000) + '\'     # seeded ignore path (need not exist)
$HugeIgn = $SearchDir + '\' + (Cjk 200 0x5200) + '\'   # seeded ignore path of 600+ bytes
function U8([string]$s) { if ($null -eq $s) { return 0 }; return $Utf8.GetByteCount($s) }

function Reg-Set([string]$sub, [string]$name, $value, [string]$type) {
    $k = $Key01 + '\' + $sub
    if (-not (Test-Path -LiteralPath $k)) { [void](New-Item -Path $k -Force) }
    Set-ItemProperty -LiteralPath $k -Name $name -Value $value -Type $type
}
function Seed-Ignore([string[]]$Paths) {
    & cmd.exe /c "reg delete `"$RegKey\Settings\$IgnSub`" /f >nul 2>&1"
    for ($i = 0; $i -lt $Paths.Count; $i++) { Reg-Set ($IgnSub + '\' + ($i + 1)) 'Path' $Paths[$i] String }
}
function Ignore-Paths {
    $k = $Key01 + '\' + $IgnSub
    if (-not (Test-Path -LiteralPath $k)) { return @() }
    $out = @()
    for ($i = 1; $i -lt 100; $i++) {
        $s = $k + '\' + $i
        if (-not (Test-Path -LiteralPath $s)) { break }
        $p = Get-ItemProperty -LiteralPath $s -Name 'Path' -ErrorAction SilentlyContinue
        $out += $(if ($null -eq $p) { '<no value>' } else { [string]$p.Path })
    }
    return $out
}
function Find-Btn([IntPtr]$Dlg, [int]$CtlId) {
    return (@([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::GetDlgCtrlID($_) -eq $CtlId -and [Drv098f]::GetParent($_) -eq $Dlg }) | Select-Object -First 1)
}
function Get-Check([IntPtr]$Btn) {
    $res = [IntPtr]::Zero
    [void][Drv098f]::SendMessageTimeoutW($Btn, 0x00F0, [IntPtr]::Zero, [IntPtr]::Zero, 0, 5000, [ref]$res)   # BM_GETCHECK
    return ($res.ToInt64() -eq 1)
}
function Set-Check([IntPtr]$Dlg, [int]$CtlId, [bool]$On) {
    $b = Find-Btn $Dlg $CtlId
    if (-not $b) { throw "check box $CtlId not found" }
    if ((Get-Check $b) -ne $On) { Click $b; Start-Sleep -Milliseconds 400 }
    if ((Get-Check $b) -ne $On) { throw "check box $CtlId did not change" }
}
function Set-Field([IntPtr]$Dlg, [int]$CtlId, [string]$Text) {
    $f = Find-Ctl $Dlg $CtlId
    if ($f -eq [IntPtr]::Zero) { throw "field $CtlId not found" }
    [void][Drv098f]::SetText($f, $Text, 5000)
    $held = [Drv098f]::GetText($f, 5000)
    if ($held -cne $Text) { throw ("field $CtlId did not take the text ({0} of {1} units)" -f $held.Length, $Text.Length) }
}
# answers every visible window except $Keep with OK / Yes; until idle
function Serve-Keep([int]$Id, $Keep = @(), [double]$Seconds = 40) {
    $r = [pscustomobject]@{ Messages = New-Object System.Collections.ArrayList; Fatal = $null; TimedOut = $false }
    $seen = @{}; $idleSince = $null
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        if ($sw.Elapsed.TotalSeconds -gt $Seconds) { $r.TimedOut = $true; break }
        if (-not (Test-Alive $Id)) { break }
        $wins = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and $Keep -notcontains $_ -and [Drv098f]::IsWindowVisible($_) })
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
            $btn = Buttons $h
            $ids = @($btn | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) })
            if (($ids.Count -eq 1 -and $ids[0] -eq 2) -or ($ids.Count -eq 0)) { continue }   # progress
            $key = $h.ToInt64()
            if (-not $seen.ContainsKey($key)) { $seen[$key] = $sw.Elapsed.TotalSeconds; continue }
            if ($sw.Elapsed.TotalSeconds - [double]$seen[$key] -lt 0.6) { continue }
            $seen.Remove($key)
            [void]$r.Messages.Add($d)
            $pick = $null
            foreach ($want in @(6, 1)) { if (-not $pick) { $pick = $btn | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $want } | Select-Object -First 1 } }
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
    if (-not (Want $Case)) { return }
    $before = Reports; $script:RowId = 0; $script:RowFatal = $null; $script:RowDrove = $false
    try { & $Body }
    catch {
        Row $Case 'ERROR' 'FAIL' $_.Exception.Message
        if ($script:RowId -and (Test-Alive $script:RowId)) { foreach ($h in @(Get-Tops $script:RowId | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { Close-Win $h } }
    }
    finally { if ($script:RowId) { End-Row $Case $script:RowId $script:RowFatal $before } }
}
# Start-Tc that answers (and records) the boxes shown before the main window
function Start-Tc469([string]$Left) {
    $a = @('-t', 'T469', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $StartDir), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $script:StartMsgs = New-Object System.Collections.ArrayList
    $seen = @{}
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) {
        foreach ($h in @(Get-Tops $p.Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowVisible($_) })) {
            $key = $h.ToInt64()
            if ($seen.ContainsKey($key)) { continue }
            if (-not (Buttons $h).Count) { continue }   # not a message box (no buttons): never closed
            $seen[$key] = $true
            Start-Sleep -Milliseconds 400
            [void]$script:StartMsgs.Add((WinDesc $h))
            $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
            if ($b) { Click $b } else { Close-Win $h }
        }
        Start-Sleep -Milliseconds 100
    }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    if ((Get-Process -Id $p.Id).Path -ine $Exe) { throw "pid $($p.Id) is not $Exe" }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    [void][Drv098f]::Send((Get-Main $p.Id), 0, 0, 0, 20000)
    Start-Sleep -Milliseconds 2000
    $r = Serve-Keep $p.Id @() 10
    foreach ($m in $r.Messages) { [void]$script:StartMsgs.Add($m) }
    if ($r.Fatal) { $script:RowFatal = $r.Fatal }
    return $p.Id
}
function Start-Msgs { $m = (@($script:StartMsgs | ForEach-Object { Short $_ }) -join ' || '); if ($m) { return $m } else { return 'nothing' } }
function Open-Find([int]$Id) {
    $dlg = Open-ByCmd $Id 741 15
    if ($dlg -eq [IntPtr]::Zero) { throw 'Find (741) opened no window' }
    Start-Sleep -Milliseconds 600
    return $dlg
}
function Open-Ignore([int]$Id, [IntPtr]$Find) {
    $known = Get-Tops $Id
    [void][Drv098f]::PostMessageW($Find, 0x0111, [IntPtr]2293, [IntPtr]::Zero)   # CM_FIND_IGNORE
    $ign = Wait-NewWin $Id $known 10
    if ($ign -eq [IntPtr]::Zero) { throw 'Options > Ignore opened no window' }
    Start-Sleep -Milliseconds 1200
    return $ign
}
function Ign-List([IntPtr]$Ign) {
    $lb = @([Drv098f]::Kids($Ign) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2531 -and [Drv098f]::Cls($_) -eq 'ListBox' }) | Select-Object -First 1
    if (-not $lb) { throw 'the ignore list (2531) not found' }
    return $lb
}
function Lb-Count([IntPtr]$Lb) {
    $res = [IntPtr]::Zero
    [void][Drv098f]::SendMessageTimeoutW($Lb, 0x018B, [IntPtr]::Zero, [IntPtr]::Zero, 0, 5000, [ref]$res)   # LB_GETCOUNT
    return [int]$res.ToInt64()
}
function Lb-Paint([IntPtr]$Lb) {   # a full redraw: every item drawn (EDTLBN_GETDISPINFO for each)
    [void][Drv098f]::Send($Lb, 0x000B, 1, 0, 5000)    # WM_SETREDRAW TRUE
    [void][Drv098f]::Send($Lb, 0x000F, 0, 0, 5000)    # WM_PAINT
}
function Find-Count([IntPtr]$Dlg) {
    $lv = @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'SysListView32' }) | Select-Object -First 1
    if (-not $lv) { return -1 }
    $res = [IntPtr]::Zero
    [void][Drv098f]::SendMessageTimeoutW($lv, 0x1004, [IntPtr]::Zero, [IntPtr]::Zero, 0, 5000, [ref]$res)   # LVM_GETITEMCOUNT
    return [int]$res.ToInt64()
}
function Close-Find([int]$Id, [IntPtr]$Find) {
    if ([Drv098f]::IsWindow($Find)) { Close-Win $Find; Start-Sleep -Milliseconds 600 }
    $r = Serve-Keep $Id @() 15
    if ($r.Fatal -and -not $script:RowFatal) { $script:RowFatal = $r.Fatal }
}
function Elb-Edit([IntPtr]$Dlg, [IntPtr]$Lb) {
    return (@([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) -and [Drv098f]::GetParent($_) -eq $Lb }) | Select-Object -First 1)
}
function Whole-Letters([string]$s) {   # no lone surrogate, no U+FFFD (a cut letter read back)
    for ($i = 0; $i -lt $s.Length; $i++) {
        $c = [int]$s[$i]
        if ($c -eq 0xFFFD) { return $false }
        if ($c -ge 0xD800 -and $c -le 0xDBFF) { if ($i + 1 -ge $s.Length -or [int]$s[$i + 1] -lt 0xDC00 -or [int]$s[$i + 1] -gt 0xDFFF) { return $false }; $i++; continue }
        if ($c -ge 0xDC00 -and $c -le 0xDFFF) { return $false }
    }
    return $true
}

# ---- deny / allow the listing of the fixture folder -----------------------------------------
$Me = [Security.Principal.WindowsIdentity]::GetCurrent().User
function Deny-List([string]$p) {
    $di = New-Object IO.DirectoryInfo ($LP + $p)
    $acl = $di.GetAccessControl()
    $rule = New-Object Security.AccessControl.FileSystemAccessRule($Me, [Security.AccessControl.FileSystemRights]::ListDirectory, [Security.AccessControl.AccessControlType]::Deny)
    $acl.AddAccessRule($rule)
    $di.SetAccessControl($acl)
}
function Allow-List([string]$p) {
    $di = New-Object IO.DirectoryInfo ($LP + $p)
    if (-not $di.Exists) { return }
    $acl = $di.GetAccessControl()
    $rule = New-Object Security.AccessControl.FileSystemAccessRule($Me, [Security.AccessControl.FileSystemRights]::ListDirectory, [Security.AccessControl.AccessControlType]::Deny)
    [void]$acl.RemoveAccessRuleAll($rule)
    $di.SetAccessControl($acl)
}

# ---- rows -----------------------------------------------------------------------------------
function Log-Row {
    Run-Row 'log' {
        Seed-Ignore @('\System Volume Information', 'Local Settings\Temporary Internet Files')
        $id = Start-Tc469 $StartDir; $script:RowId = $id
        $find = Open-Find $id
        Set-Field $find 2501 $FindDir
        Set-Field $find 2505 '*'
        Set-Check $find 2503 $true
        Click (Find-Btn $find 1)
        Start-Sleep -Milliseconds 2500
        $r0 = Serve-Keep $id @($find) 20
        if ($r0.Fatal) { $script:RowFatal = $r0.Fatal; throw ('fatal during the search: ' + $r0.Fatal) }
        $known = Get-Tops $id
        [void][Drv098f]::PostMessageW($find, 0x0111, [IntPtr]2233, [IntPtr]::Zero)   # CM_FIND_MESSAGES
        $log = Wait-NewWin $id $known 10
        if ($log -eq [IntPtr]::Zero) { throw ('the Find log opened no window (the search asked: ' + (Shown $r0) + ')') }
        Start-Sleep -Milliseconds 800
        $logText = FullText $log
        $ignBtn = Find-Btn $log 2758
        if (-not $ignBtn) { throw 'the Ignore button (2758) of the Find log not found' }
        if (-not [Drv098f]::IsWindowEnabled($ignBtn)) { throw ('the Ignore button is disabled; log: ' + (Short $logText)) }
        Click $ignBtn
        Start-Sleep -Milliseconds 800
        $r1 = Serve-Keep $id @($find, $log) 15
        if ($r1.Fatal) { $script:RowFatal = $r1.Fatal; throw ('fatal after Ignore: ' + $r1.Fatal) }
        Click (Find-Btn $log 1); Start-Sleep -Milliseconds 600   # Close
        $ign = Open-Ignore $id $find
        $lb = Ign-List $ign
        Lb-Paint $lb; Start-Sleep -Milliseconds 500
        $fatal = Fatal-Win $id
        $count = Lb-Count $lb
        Click (Find-Btn $ign 1); Start-Sleep -Milliseconds 800   # OK
        $r2 = Serve-Keep $id @($find) 15
        if ($r2.Fatal) { $fatal = $r2.Fatal }
        $script:RowFatal = $fatal
        $ok = (-not $fatal) -and ($count -eq 4)
        Row 'log' 'RUN' (V $ok) ("Ignore asked: {0}; the ignore list holds {1} rows (4 expected: 3 items + the new-item row); after OK asked: {2}{3}" -f (Shown $r1), $count, (Shown $r2), $(if ($fatal) { '; FATAL: ' + $fatal } else { '' }))
        Close-Find $id $find
        $script:RowDrove = $true
    }
    if ($script:RowDrove) {
        $paths = @(Ignore-Paths)
        $want = $Denied   # the log names the folder without a trailing backslash; either form is whole
        $hit = @($paths | Where-Object { $_ -ceq $want -or $_ -ceq ($want + '\') }).Count -eq 1
        Row 'log' 'SAVED' (V $hit) ("registry after the exit: {0} items; the denied folder's path ({1} bytes) stored whole: {2}; stored: {3}" -f $paths.Count, (U8 $want), $hit, ((@($paths | ForEach-Object { '' + (U8 $_) + ' bytes ' + (Tail $_ 12) })) -join ' | '))
    }
}

# $Mode: view (open the list, OK) | keep (F2 + Enter, no change) | new (F2, 'probe469', Enter)
function Load-Row([string]$Case, [string]$Mode) {
    Run-Row $Case {
        Seed-Ignore @($LongIgn, '\System Volume Information')
        $id = Start-Tc469 $StartDir; $script:RowId = $id
        $startAsked = Start-Msgs
        $find = Open-Find $id
        $ign = Open-Ignore $id $find
        $lb = Ign-List $ign
        Lb-Paint $lb; Start-Sleep -Milliseconds 500
        $fatal = Fatal-Win $id
        $count = Lb-Count $lb
        $editFacts = ''
        $editOk = $true
        if (-not $fatal -and $Mode -ne 'view') {
            $sel = $(if ($Mode -eq 'new') { 1 } else { 0 })   # 'new' edits the short item 2
            [void][Drv098f]::Send($lb, 0x0186, $sel, 0, 5000)   # LB_SETCURSEL
            [void][Drv098f]::Send($ign, 0x0111, ((1 -shl 16) -bor 2531), $lb.ToInt64(), 5000)   # LBN_SELCHANGE
            Start-Sleep -Milliseconds 300
            if ($Mode -eq 'char') { [void][Drv098f]::PostMessageW($lb, 0x0102, [IntPtr]0x78, [IntPtr]1) }   # WM_CHAR 'x': typing starts the edit
            else { [void][Drv098f]::PostMessageW($lb, 0x0100, [IntPtr]0x71, [IntPtr]1) }                    # WM_KEYDOWN VK_F2
            Start-Sleep -Milliseconds 900
            $ed = Elb-Edit $ign $lb
            if (-not $ed) { throw 'no in-place edit opened' }
            $held = [Drv098f]::GetText($ed, 5000)
            switch ($Mode) {
                'empty' { $heldOk = ($held -ceq ''); $how = 'F2, Enter' }
                'char' { $heldOk = ($held -ceq 'x'); $how = "typed 'x', Esc" }
                'replace' { $heldOk = ($held -ceq ''); $how = "F2, 'probe469', Enter" }
                'new' { $heldOk = ($held -ceq '\System Volume Information'); $how = "F2, 'probe469', Enter" }
            }
            if ($Mode -eq 'replace' -or $Mode -eq 'new') { [void][Drv098f]::SetText($ed, 'probe469', 5000) }
            if ($Mode -eq 'char') { [void][Drv098f]::Send($ed, 0x0100, 0x1B, 0, 5000) }   # WM_KEYDOWN VK_ESCAPE
            else { [void][Drv098f]::Send($ed, 0x0100, 0x0D, 0, 5000) }                     # WM_KEYDOWN VK_RETURN
            Start-Sleep -Milliseconds 600
            $re = Serve-Keep $id @($find, $ign) 10
            if ($re.Fatal) { $fatal = $re.Fatal }
            $stillOpen = [bool](Elb-Edit $ign $lb)
            $editOk = $heldOk -and ((Shown $re) -eq 'nothing') -and (-not $stillOpen)
            $editFacts = ("; item {0}: the edit opened holding {1} units ({2}: {3}); {4}; asked: {5}; edit open after {6}" -f ($sel + 1), $held.Length, $(if ($Mode -eq 'char') { "'x' expected" } elseif ($Mode -eq 'new') { 'the short path expected' } else { 'empty expected - the long path is never put into the edit' }), $heldOk, $how, (Shown $re), $stillOpen)
        }
        if (-not $fatal) {
            Click (Find-Btn $ign 1); Start-Sleep -Milliseconds 800   # OK
            $r2 = Serve-Keep $id @($find) 15
            if ($r2.Fatal) { $fatal = $r2.Fatal }
        }
        $script:RowFatal = $fatal
        $ok = (-not $fatal) -and ($count -eq 3) -and ($startAsked -eq 'nothing') -and $editOk
        Row $Case 'RUN' (V $ok) ("asked at the start: {0}; the ignore list holds {1} rows (3 expected: 2 items + the new-item row){2}{3}" -f $startAsked, $count, $editFacts, $(if ($fatal) { '; FATAL: ' + $fatal } else { '' }))
        Close-Find $id $find
        $script:RowDrove = $true
    }
    if ($script:RowDrove) {
        $paths = @(Ignore-Paths)
        $first = $(if ($paths.Count) { $paths[0] } else { $null })
        $second = $(if ($paths.Count -gt 1) { $paths[1] } else { $null })
        $want1 = $(if ($Mode -eq 'replace') { 'probe469' } else { $LongIgn })
        $want2 = $(if ($Mode -eq 'new') { 'probe469' } else { '\System Volume Information' })
        $hit = ($first -ceq $want1) -and ($second -ceq $want2)
        Row $Case 'SAVED' (V $hit) ("registry after the exit: {0} items; item 1: {1} bytes '{2}' (expected {3}: {4}); item 2: '{5}' (expected '{6}')" -f $paths.Count, (U8 $first), (Tail $first 12), $(if ($Mode -eq 'replace') { "'probe469'" } else { 'the seeded path whole' }), ($first -ceq $want1), $second, $want2)
    }
}

function Search-Row {
    Run-Row 'search' {
        Seed-Ignore @($HugeIgn, 'ign469')
        $id = Start-Tc469 $StartDir; $script:RowId = $id
        $startAsked = Start-Msgs
        $find = Open-Find $id
        Set-Field $find 2501 $SearchDir
        Set-Field $find 2505 '*469.txt'
        Set-Check $find 2503 $true
        Click (Find-Btn $find 1)
        Start-Sleep -Milliseconds 2500
        $r = Serve-Keep $id @($find) 20
        $script:RowFatal = $r.Fatal
        $count = Find-Count $find
        $ok = (-not $r.Fatal) -and ($count -eq 1) -and ($startAsked -eq 'nothing') -and ((Shown $r) -eq 'nothing')
        Row 'search' 'RUN' (V $ok) ("ignore items: {0} bytes (not a folder) + 'ign469'; asked at the start: {1}; the search asked: {2}; found {3} (1 expected: sub\a469.txt; 0 = every subfolder ignored, 2 = the ignore list switched off)" -f (U8 $HugeIgn), $startAsked, (Shown $r), $count)
        Close-Find $id $find
    }
}

# Find > Options > Manage (CM_FIND_MANAGE): a stored option named with 100 CJK letters (300 bytes; the name
# holds up to 529 bytes) - F2 on it: before 469 the edit showed 258 bytes and a changed text was stored
# cut (review 1). PASS = the edit opens empty, 'renamed469' + Enter is stored whole, nothing asked.
function Options-Row {
    Run-Row 'options-rename' {
        & cmd.exe /c "reg delete `"$RegKey\Settings\Configuration\Find Options`" /f >nul 2>&1"
        $optName = Cjk 100 0x5400
        Reg-Set 'Configuration\Find Options\1' 'ItemName' $optName String
        $id = Start-Tc469 $StartDir; $script:RowId = $id
        $find = Open-Find $id
        $known = Get-Tops $id
        [void][Drv098f]::PostMessageW($find, 0x0111, [IntPtr]2248, [IntPtr]::Zero)   # CM_FIND_MANAGE
        $man = Wait-NewWin $id $known 10
        if ($man -eq [IntPtr]::Zero) { throw 'Options > Manage opened no window' }
        Start-Sleep -Milliseconds 1000
        $lb = @([Drv098f]::Kids($man) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2546 -and [Drv098f]::Cls($_) -eq 'ListBox' }) | Select-Object -First 1
        if (-not $lb) { throw 'the options list (2546) not found' }
        [void][Drv098f]::Send($lb, 0x0186, 0, 0, 5000)   # LB_SETCURSEL 0
        [void][Drv098f]::Send($man, 0x0111, ((1 -shl 16) -bor 2546), $lb.ToInt64(), 5000)   # LBN_SELCHANGE
        Start-Sleep -Milliseconds 300
        [void][Drv098f]::PostMessageW($lb, 0x0100, [IntPtr]0x71, [IntPtr]1)   # WM_KEYDOWN VK_F2
        Start-Sleep -Milliseconds 900
        $ed = Elb-Edit $man $lb
        if (-not $ed) { throw 'F2 opened no in-place edit' }
        $held = [Drv098f]::GetText($ed, 5000)
        [void][Drv098f]::SetText($ed, 'renamed469', 5000)
        [void][Drv098f]::Send($ed, 0x0100, 0x0D, 0, 5000)   # WM_KEYDOWN VK_RETURN
        Start-Sleep -Milliseconds 600
        $re = Serve-Keep $id @($find, $man) 10
        $fatal = $re.Fatal
        $ok = (-not $fatal) -and ($held -ceq '') -and ((Shown $re) -eq 'nothing') -and (-not (Elb-Edit $man $lb))
        if (-not $fatal) { Click (Find-Btn $man 1); Start-Sleep -Milliseconds 800; $r2 = Serve-Keep $id @($find) 15; if ($r2.Fatal) { $fatal = $r2.Fatal } }
        $script:RowFatal = $fatal
        Row 'options-rename' 'RUN' (V ($ok -and -not $fatal)) ("option name {0} bytes; F2: the edit opened holding {1} units (empty expected); 'renamed469', Enter; asked: {2}" -f (U8 $optName), $held.Length, (Shown $re))
        Close-Find $id $find
        $script:RowDrove = $true
        $script:OptName = $optName
    }
    if ($script:RowDrove) {
        $k = $Key01 + '\Configuration\Find Options\1'
        $now = $(if (Test-Path -LiteralPath $k) { [string](Get-ItemProperty -LiteralPath $k -Name 'ItemName' -ErrorAction SilentlyContinue).ItemName } else { $null })
        Row 'options-rename' 'SAVED' (V ($now -ceq 'renamed469')) ("the option's name after the exit: {0} bytes '{1}'; 'renamed469' expected: {2}" -f (U8 $now), (Tail $now 12), ($now -ceq 'renamed469'))
    }
}

$Cases = [ordered]@{
    'log'       = { Log-Row }
    'load'      = { Load-Row 'load' 'view' }
    'edit-empty'   = { Load-Row 'edit-empty' 'empty' }
    'edit-char'    = { Load-Row 'edit-char' 'char' }
    'edit-replace' = { Load-Row 'edit-replace' 'replace' }
    'edit-new'     = { Load-Row 'edit-new' 'new' }
    'search'    = { Search-Row }
    'options-rename' = { Options-Row }
}

# ---- main --------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc469_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Denied)) { Allow-List $Denied }
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir $FindDir; NewDir $Denied; NewDir "$SearchDir\sub"; NewDir "$SearchDir\ign469"
    WriteFile "$StartDir\a.txt" 'A'
    WriteFile "$FindDir\f.txt" 'F'
    WriteFile "$Denied\inner.txt" 'I'
    WriteFile "$SearchDir\sub\a469.txt" 'A'
    WriteFile "$SearchDir\ign469\b469.txt" 'B'
    Deny-List $Denied
    Set-Config
    Out ("find469_probe (feature 469) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; ACP {1}; registry key existed {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), [Drv098f]::GetACP(), $existed)
    Out ("Denied folder: {0} bytes / {1} units; seeded long path {2} bytes / {3} units; huge path {4} bytes / {5} units" -f (U8 $Denied), $Denied.Length, (U8 $LongIgn), $LongIgn.Length, (U8 $HugeIgn), $HugeIgn.Length)
    Out ''
    foreach ($k in @($Cases.Keys)) {
        if (Want $k) {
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
    try { Allow-List $Denied } catch { Out ("Fixture: could not remove the deny of $Denied : " + $_.Exception.Message) }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ("Fixture: could not delete $Root : " + $_.Exception.Message) }
    $leftover = @($Started | Where-Object { Test-Alive $_ })
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, $leftover.Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
