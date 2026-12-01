<#
.SYNOPSIS
    Viewer Find in content shown in a code page (feature 446): a non-ASCII word the viewer shows
    is found (pre-filled, typed, other case, whole words, regular expression); a text holding a
    character the code page cannot hold is refused with its own message; UTF-8 and hex unchanged.

.DESCRIPTION
    Each row has its own folder holding one file; the panel's first file is opened by Alt+F3
    (CM_ALTVIEW 753, the internal viewer), Find (CM_FINDSET 6063) is posted, the field and check
    boxes are set, OK is clicked, the message boxes are answered and recorded; Find is opened again
    - it pre-fills the selection the search left, which proves what was found. The file is written
    in the ANSI code page (byte E9 then a space: not UTF-8, so the viewer shows it in the code page)
    unless the row says UTF-8. Rows:
      seed          "café au lait"; Select All, Find, OK. PASS = nothing asked, found "café au lait"
      typed         "café au lait"; typed "café". PASS = nothing asked, found "café"
      upper         typed "CAFÉ", Case sensitive off. PASS = nothing asked, found "café"
      whole         typed "café", Whole words on. PASS = nothing asked, found "café"
      regexp        Regular expression "caf[éí] au". PASS = nothing asked, found "café au"
      notcp-plain   typed "caf ж" (not in 1250). PASS = "Cannot find '...'. It holds characters that
                    the code page ..." (not the plain "Cannot find the string")
      notcp-regexp  Regular expression "ж|café". PASS = the same message
      bestfit       file "cafa au lait"; typed "cafā" (U+0101: in 1250 only as the look-alike "a").
                    PASS = the same message, "cafa" never selected
      u8-word       UTF-8 file "café au lait"; typed "café". PASS = nothing asked, found "café"
      u8late        UTF-8 file (no BOM): 200 lines of 60 "x", then "café au lait" - the viewer's
                    detection reads only the start, so it shows the file as code page content
                    (review 1, MUST 1); typed "café". PASS = nothing asked, found "café" (as before 446)
      u8late-zhe    the same with "zhe жж"; typed "ж". PASS = nothing asked, found "ж"
      hex           "café au lait"; Hex "63 61 66 E9". PASS = nothing asked, Find again pre-fills
                    "63 61 66 E9"
      mixed         "x " + UTF-8 "café" + " y " + code page "café" + " z" (review 2, SHOULD 1): Find
                    selects the UTF-8 hit (the nearer one), F3 the code page one, F3 "Cannot find",
                    Shift+F3 the code page one, Shift+F3 the UTF-8 one
      cz-class      (1250) "chuť a čaj", regular expression "[čć]", Case off (review 3, SHOULD 1): the
                    UTF-8 class bytes C4 8D 87 hold 8D (Ť, lowered ť); PASS = "č" selected, not "ť"
      ro-class      (1250) "Ana Ă are ă", regular expression "[ăâ]", Case on: C3 (Ă) is a class byte;
                    PASS = "ă" selected
      pair          (1250) "xäť čaj", typed "č", Case off: UTF-8 C4 8D lowers to E4 9D = "äť";
                    PASS = "č" selected
      u8late-dot    (1250) UTF-8 file with the ASCII start, "x žár y", regular expression "ž." (Case on):
                    the match C5 BE C3 ends inside "á" (review 4, SHOULD 1). PASS = found (as 0.4.0)
      u8late-class  the same with "x čaj y" and "[čć]": the match is C4 alone. PASS = found
    The code-page rows assume ANSI code page 1250 or 1252 (both hold é and í, neither ж nor ā
    exactly); another ANSI code page makes them NOT DRIVEN.
    Driver of 398's probe (098's library). MUST run through tools\run_on_hidden_desktop.ps1.
    Registry exported, restored and verified.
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
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -eq $_ }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object { $_.Path -ine $Exe })
if ($others.Count) { Write-Output ('NOT RUN: another tandemcommander.exe is running: ' + (($others | ForEach-Object { $_.Path }) -join '; ')); exit 3 }

. $Lib
$Root = $TempRoot + '\tcfind446'
$StartDir = $Root + '\start'   # the right panel (Start-Tc of 098's library)

$EAcute = [string][char]0x00E9
$EAcuteUp = [string][char]0x00C9
$IAcute = [string][char]0x00ED
$Zhe = [string][char]0x0436
$AMacron = [string][char]0x0101
$TCaron = [string][char]0x0165    # 1250 9D
$CCaron = [string][char]0x010D    # 1250 E8; UTF-8 C4 8D
$CAcute = [string][char]0x0107    # 1250 E6; UTF-8 C4 87
$ABreve = [string][char]0x0103    # 1250 E3; UTF-8 C4 83
$ABreveUp = [string][char]0x0102  # 1250 C3
$ACirc = [string][char]0x00E2     # 1250 E2; UTF-8 C3 A2
$ZCaron = [string][char]0x017E    # UTF-8 C5 BE
$AAcute = [string][char]0x00E1    # UTF-8 C3 A1
$AUml = [string][char]0x00E4      # 1250 E4 - with t-caron (9D) the bytes c-caron's UTF-8 (C4 8D) lowers to
$Word = 'caf' + $EAcute
$Text = $Word + ' au lait'
$Refused = 'It holds characters that the code page this file is shown in cannot show'
$Ascii = (('x' * 60) + "`r`n") * 200   # 12,400 bytes: past the viewer's 10,000-byte detection sample

function Find-Btn([IntPtr]$Dlg, [int]$CtlId) {
    return (@([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::GetDlgCtrlID($_) -eq $CtlId }) | Select-Object -First 1)
}
function Get-Check([IntPtr]$Btn) {
    $res = [IntPtr]::Zero
    [void][Drv098f]::SendMessageTimeoutW($Btn, 0x00F0, [IntPtr]::Zero, [IntPtr]::Zero, 0, 5000, [ref]$res)   # BM_GETCHECK
    return ($res.ToInt64() -eq 1)
}
function Set-Check([IntPtr]$Dlg, [int]$CtlId, [bool]$On) {
    $b = Find-Btn $Dlg $CtlId
    if (-not $b) { throw "check box $CtlId not found" }
    if (-not [Drv098f]::IsWindowEnabled($b)) { if ((Get-Check $b) -ne $On) { throw "check box $CtlId disabled and not $On" }; return }
    if ((Get-Check $b) -ne $On) { Click $b; Start-Sleep -Milliseconds 400 }
    if ((Get-Check $b) -ne $On) { throw "check box $CtlId did not change" }
}
function Set-Field([IntPtr]$Dlg, [int]$CtlId, [string]$T) {
    $f = Find-Ctl $Dlg $CtlId
    if ($f -eq [IntPtr]::Zero) { throw "field $CtlId not found" }
    [void][Drv098f]::SetText($f, $T, 5000)
}
function Get-Field([IntPtr]$Dlg, [int]$CtlId) {
    $f = Find-Ctl $Dlg $CtlId
    if ($f -eq [IntPtr]::Zero) { return '<no field>' }
    return [Drv098f]::GetText($f, 5000)
}
function Serve-Box([int]$Id, $Keep = @(), [double]$Seconds = 15) {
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
            $key = $h.ToInt64()
            if (-not $seen.ContainsKey($key)) { $seen[$key] = $sw.Elapsed.TotalSeconds; continue }
            if ($sw.Elapsed.TotalSeconds - [double]$seen[$key] -lt 0.6) { continue }
            $seen.Remove($key)
            [void]$r.Messages.Add($d)
            $btn = Buttons $h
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
    $before = Reports; $script:RowId = 0; $script:RowFatal = $null
    try { & $Body }
    catch {
        Row $Case 'ERROR' 'FAIL' $_.Exception.Message
        if ($script:RowId -and (Test-Alive $script:RowId)) { foreach ($h in @(Get-Tops $script:RowId | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { Close-Win $h } }
    }
    finally { if ($script:RowId) { End-Row $Case $script:RowId $script:RowFatal $before } }
}
function Open-View([int]$Id, [string]$FileName) {
    Key $Id 0x24                                       # VK_HOME: ".."
    Key $Id 0x28                                       # VK_DOWN: the folder's only file
    Start-Sleep -Milliseconds 300
    $view = Open-ByCmd $Id 753 15                      # CM_ALTVIEW (Alt+F3): F3 on .txt is the Code Viewer plug-in
    if ($view -eq [IntPtr]::Zero) { throw 'Alt+F3 (753) opened no window' }
    Start-Sleep -Milliseconds 1000
    $vt = [Drv098f]::Txt($view)
    if ($vt -notmatch [regex]::Escape($FileName) -or [Drv098f]::Cls($view) -ne "Salamander's Viewer Window") { throw ("not the internal viewer on {0}: [{1}] '{2}'" -f $FileName, [Drv098f]::Cls($view), (Esc $vt)) }
    return $view
}
function Open-Find([int]$Id, [IntPtr]$View) {
    $known = Get-Tops $Id
    [void][Drv098f]::PostMessageW($View, 0x0111, [IntPtr]6063, [IntPtr]::Zero)   # CM_FINDSET
    $dlg = Wait-NewWin $Id $known 10
    if ($dlg -eq [IntPtr]::Zero) { throw 'CM_FINDSET opened no window' }
    Start-Sleep -Milliseconds 500
    return $dlg
}
function Select-All([IntPtr]$View) { [void][Drv098f]::PostMessageW($View, 0x0111, [IntPtr]6066, [IntPtr]::Zero); Start-Sleep -Milliseconds 600 }   # CM_SELECTALLTEXT
function Close-View([int]$Id, [IntPtr]$View) {
    if ([Drv098f]::IsWindow($View)) { [void][Drv098f]::PostMessageW($View, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 700 }
    [void](Serve-Box $Id @() 10)
}

# one search: $Cfg = the row's settings (not $R: PowerShell names ignore case and $r is the boxes). Expect 'found' (no message, Find again pre-fills $Again) or
# 'refused' (the refusal message, no "Cannot find", the selection not $Never)
function Find-Row([string]$Case, [hashtable]$Cfg) {
    Run-Row $Case {
        $id = Start-Tc ($Root + '\' + $Case); $script:RowId = $id
        $view = Open-View $id ($Case + '.txt')
        if ($Cfg.SelectAll) { Select-All $view }
        $dlg = Open-Find $id $view
        Set-Check $dlg 6124 $false                         # Regular expression off first (it disables Hex)
        Set-Check $dlg 6127 ([bool]$Cfg.Hex)                 # HEX-mode
        Set-Check $dlg 6124 ([bool]$Cfg.Regexp)              # Regular expression
        Set-Check $dlg 6122 ([bool]$Cfg.Whole)               # Whole words
        Set-Check $dlg 6123 ([bool]$Cfg.Case)              # Case sensitive (off unless the row says)
        if ($null -ne $Cfg.Field) { Set-Field $dlg 6125 $Cfg.Field }
        $field = Get-Field $dlg 6125
        Click-Ok $dlg
        Start-Sleep -Milliseconds 1000
        $r = Serve-Box $id @($dlg, $view) 15
        $shown = Shown $r
        if ([Drv098f]::IsWindow($dlg) -and [Drv098f]::IsWindowVisible($dlg)) { Close-Win $dlg; Start-Sleep -Milliseconds 400; [void](Serve-Box $id @($view) 5) }
        $again = '<no window>'
        $dlg2 = Open-Find $id $view
        if ($dlg2 -ne [IntPtr]::Zero) { $again = Get-Field $dlg2 6125; Close-Win $dlg2; Start-Sleep -Milliseconds 400 }
        $script:RowFatal = Fatal-Win $id
        if ($Cfg.Expect -eq 'found') {
            $ok = ($shown -eq 'nothing') -and ($again -ceq $Cfg.Again)
            $want = "nothing asked, Find again pre-fills '{0}'" -f (Esc $Cfg.Again)
        }
        else {
            $ok = ($shown -match [regex]::Escape($Refused)) -and ($shown -notmatch 'Cannot find the string|Cannot find a match') -and (-not $Cfg.Never -or $again -cne $Cfg.Never)
            $want = "'... $Refused ...', not the plain 'Cannot find the string / a match'"
        }
        # review 2: then F3 (6064) / Shift+F3 (6065) steps - each 'found' (Find again pre-fills Again) or 'notfound'
        $steps = @()
        foreach ($st in @($Cfg.Next)) {
            if ($null -eq $st) { continue }
            [void][Drv098f]::PostMessageW($view, 0x0111, [IntPtr]$st.Cmd, [IntPtr]::Zero)
            Start-Sleep -Milliseconds 1000
            $rs = Serve-Box $id @($view) 15
            $sh = Shown $rs
            $ag = '<no window>'
            $d3 = Open-Find $id $view
            if ($d3 -ne [IntPtr]::Zero) { $ag = Get-Field $d3 6125; Close-Win $d3; Start-Sleep -Milliseconds 400 }
            if ($st.Expect -eq 'found') { $sok = ($sh -eq 'nothing') -and ($ag -ceq $st.Again) }
            else { $sok = ($sh -match 'Cannot find the string') }
            $ok = $ok -and $sok
            $steps += ("{0}: asked {1}, pre-filled '{2}' (expected {3} '{4}')" -f $(if ($st.Cmd -eq 6064) { 'F3' } else { 'Shift+F3' }), $sh, (Esc $ag), $st.Expect, (Esc $st.Again))
        }
        $ok = $ok -and (-not $script:RowFatal)
        $tail = if ($steps.Count) { '; then ' + ($steps -join '; ') } else { '' }
        Row $Case 'RUN' (V $ok) ("searched '{0}'; asked after OK: {1}; Find again pre-filled '{2}' (expected: {3}){4}" -f (Esc $field), $shown, (Esc $again), $want, $tail)
        Close-View $id $view
    }
}

function Shown-AsAcp([string]$s) { return [Text.Encoding]::GetEncoding([int][Drv098f]::GetACP()).GetString([Text.Encoding]::UTF8.GetBytes($s)) }

$Cases = [ordered]@{
    'seed'         = @{ File = $Text; Enc = 'acp'; SelectAll = $true; Expect = 'found'; Again = $Text }
    'typed'        = @{ File = $Text; Enc = 'acp'; Field = $Word; Expect = 'found'; Again = $Word }
    'upper'        = @{ File = $Text; Enc = 'acp'; Field = ('CAF' + $EAcuteUp); Expect = 'found'; Again = $Word }
    'whole'        = @{ File = $Text; Enc = 'acp'; Field = $Word; Whole = $true; Expect = 'found'; Again = $Word }
    'regexp'       = @{ File = $Text; Enc = 'acp'; Field = ('caf[' + $EAcute + $IAcute + '] au'); Regexp = $true; Expect = 'found'; Again = ($Word + ' au') }
    'notcp-plain'  = @{ File = $Text; Enc = 'acp'; Field = ('caf ' + $Zhe); Expect = 'refused' }
    'notcp-regexp' = @{ File = $Text; Enc = 'acp'; Field = ($Zhe + '|' + $Word); Regexp = $true; Expect = 'refused'; Never = $Word }
    'bestfit'      = @{ File = 'cafa au lait'; Enc = 'acp'; Field = ('caf' + $AMacron); Expect = 'refused'; Never = 'cafa' }
    'u8-word'      = @{ File = $Text; Enc = 'utf8'; Field = $Word; Expect = 'found'; Again = $Word }
    # Find again pre-fills the selection as the viewer draws it: the UTF-8 bytes read in the code page
    'u8late'       = @{ File = ($Ascii + $Text); Enc = 'utf8'; Field = $Word; Expect = 'found'; Again = (Shown-AsAcp $Word) }
    'u8late-zhe'   = @{ File = ($Ascii + 'zhe ' + $Zhe + $Zhe); Enc = 'utf8'; Field = $Zhe; Expect = 'found'; Again = (Shown-AsAcp $Zhe) }
    'hex'        = @{ File = $Text; Enc = 'acp'; Field = '63 61 66 E9'; Hex = $true; Expect = 'found'; Again = '63 61 66 E9' }
    # review 2, SHOULD 1: "x " + UTF-8 café + " y " + code page café + " z" (E9 + space: shown in the code
    # page). The nearer hit wins in both directions: Find -> the UTF-8 one, F3 -> the code page one,
    # F3 -> not found; Shift+F3 -> the code page one, Shift+F3 -> the UTF-8 one
    'mixed'        = @{ Bytes = 'mixed'; Enc = 'bytes'; Field = $Word; Expect = 'found'; Again = (Shown-AsAcp $Word)
                        Next = @(@{ Cmd = 6064; Expect = 'found'; Again = $Word }, @{ Cmd = 6064; Expect = 'notfound' },
                                 @{ Cmd = 6065; Expect = 'found'; Again = $Word }, @{ Cmd = 6065; Expect = 'found'; Again = (Shown-AsAcp $Word) }) }
    # review 3, SHOULD 1: the second pass takes only a UTF-8 hit - a class of the UTF-8 pattern holds
    # single bytes that are code page letters, a case-insensitive search lowers bytes (1250 only)
    'cz-class'     = @{ File = ('chu' + $TCaron + ' a ' + $CCaron + 'aj'); Enc = 'acp'; Need1250 = $true; Field = ('[' + $CCaron + $CAcute + ']'); Regexp = $true; Expect = 'found'; Again = $CCaron }
    'ro-class'     = @{ File = ('Ana ' + $ABreveUp + ' are ' + $ABreve); Enc = 'acp'; Need1250 = $true; Field = ('[' + $ABreve + $ACirc + ']'); Regexp = $true; Case = $true; Expect = 'found'; Again = $ABreve }
    # review 4, SHOULD 1: in a UTF-8 file shown as code page content a regexp match can end inside a
    # character ("ž." = C5 BE C3 of "žá"; "[čć]" = C4 of "č") - found as by 0.4.0 (the selection drawn
    # in the code page: the matched bytes)
    'u8late-dot'   = @{ File = ($Ascii + 'x ' + $ZCaron + $AAcute + 'r y'); Enc = 'utf8'; Need1250 = $true; Field = ($ZCaron + '.'); Regexp = $true; Case = $true; Expect = 'found'; Again = (Shown-AsAcp ($ZCaron + $AAcute)).Substring(0, 3) }
    'u8late-class' = @{ File = ($Ascii + 'x ' + $CCaron + 'aj y'); Enc = 'utf8'; Need1250 = $true; Field = ('[' + $CCaron + $CAcute + ']'); Regexp = $true; Case = $true; Expect = 'found'; Again = (Shown-AsAcp $CCaron).Substring(0, 1) }
    'pair'         = @{ File = ('x' + $AUml + $TCaron + ' ' + $CCaron + 'aj'); Enc = 'acp'; Need1250 = $true; Field = $CCaron; Expect = 'found'; Again = $CCaron }
}

# ---- main --------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tcfind446_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    WriteFile "$StartDir\a.txt" 'A'
    $acpNum = [int][Drv098f]::GetACP()
    $acp = [Text.Encoding]::GetEncoding($acpNum)
    foreach ($k in @($Cases.Keys)) {
        $d = $Root + '\' + $k; NewDir $d
        if ($Cases[$k].Enc -eq 'bytes') {   # the mixed row: UTF-8 and code page bytes in one file
            $b = [Text.Encoding]::UTF8.GetBytes('x ' + $Word + ' y ') + $acp.GetBytes($Word + ' z')
            [IO.File]::WriteAllBytes($LP + "$d\$k.txt", [byte[]]$b)
            continue
        }
        $enc = if ($Cases[$k].Enc -eq 'acp') { $acp } else { New-Object Text.UTF8Encoding($false) }
        [IO.File]::WriteAllText($LP + "$d\$k.txt", $Cases[$k].File, $enc)
    }
    Set-Config
    Out ("find446_probe (viewer Find in code-page content) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; ACP {1}; registry key existed {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $acpNum, $existed)
    Out ''
    foreach ($k in @($Cases.Keys)) {
        if (Want $k) {
            if ($Cases[$k].Need1250 -and $acpNum -ne 1250) { Row $k 'RUN' 'NOT DRIVEN' "ANSI code page $acpNum (the row's letters assume 1250)"; continue }
            if ($Cases[$k].Enc -ne 'utf8' -and $acpNum -ne 1250 -and $acpNum -ne 1252) { Row $k 'RUN' 'NOT DRIVEN' "ANSI code page $acpNum (the row's letters assume 1250 or 1252)"; continue }
            & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
            if ($existed) { & cmd.exe /c "reg import `"$backup`" >nul 2>&1" }
            Set-Config
            & reg.exe add "$RegKey\Settings\Viewer" /v 'Auto-Copy Selection' /t REG_DWORD /d 0 /f | Out-Null   # never touch the clipboard
            Find-Row $k $Cases[$k]
        }
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ("Fixture: could not delete $Root : " + $_.Exception.Message) }
    $leftover = @($Started | Where-Object { Test-Alive $_ })
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, $leftover.Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.UTF8Encoding($true))) }
}
exit $nf
