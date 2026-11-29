<#
.SYNOPSIS
    Feature 432 probe: the Code Viewer's search takes the Find window's text and the term searched
    last (one viewer find state shared with the built-in viewer, saved across a restart), opens its
    Find dialog with the term selected, and never cuts a term.

.DESCRIPTION
    Fixture under %TEMP%\tc432: files\b.txt (L1 one, L2 "two needle", L3 "three haystack", L4 "four
    other", L5 255 x 'k' + 'Q', L6 C67 = 67 CJK letters, 201 UTF-8 bytes) and find\f.txt (haystack
    on L4 only). Observables (the find highlight lives in the WebView2 page; the status bar's caret
    does not move on a search - measured before): a search with a term not in the file shows the "not
    found" box, a found one shows nothing; F3 with an empty term opens the Find dialog; the dialog's
    edit (IDC_FIND_TEXT 301) is read with WM_GETTEXT and EM_GETSEL; the built-in viewer's Find dialog
    (CM_FINDSET 6063, combo box 6125) with WM_GETTEXT and CB_GETEDITSEL. Typing is not driven: the
    field's text is set by WM_SETTEXT, OK by BM_CLICK, Ctrl+F is the posted command (CM_EDIT_FIND
    105), not the page's accelerator. Rows (one program session, then a restart):
      SELECT      F3 (742) on b.txt, Find, "needle", OK: nothing shown (found); Find again: PASS = the
                  edit holds "needle" and EM_GETSEL is 0..6
      FROMFIND    Find Files (741) in find\, *.txt, Containing "haystack", Case sensitive and Whole
                  words on, Find; F3 in the results (CM_FIND_VIEW 2221) opens f.txt in the Code
                  Viewer; F3 there (CM_EDIT_FINDNEXT 106): PASS = nothing shown (searched and found at
                  once), Find holds "haystack" with Match case and Whole words checked
      PANEL       F3 on b.txt from the panel, F3 there: PASS = nothing shown and Find holds
                  "haystack" with both check boxes (the term searched last); then a plain search for
                  "other" (every search of the probe after this one unchecks both)
      TOBUILTIN   Alt+F3 (753) on b.txt, Find (CM_FINDSET): PASS = the field holds "other" (the Code
                  Viewer's search wrote it) and it is the first history entry
      BSELECT     the same dialog: PASS = CB_GETEDITSEL covers the whole text (point 3 in the
                  built-in viewer); then "two", OK
      BOPEN       the built-in viewer still open, F3 on b.txt (Code Viewer), Find: PASS = the edit
                  holds "two" (the built-in viewer's search reached the shared state at once); the
                  built-in viewer then closed
      FROMBUILTIN F3 on b.txt, Find: PASS = the edit holds "two"
      LONGCV      there a search for 300 x 'k' (more than the old 255-unit read): PASS = "not found"
                  (a term cut to 255 units finds L5)
      LONGCJK     a search for C67 (201 UTF-8 bytes, one more than the shared state holds): PASS =
                  nothing shown (searched whole in the window and found)
      LONGKEEP    a new window from the panel, Find: PASS = the edit holds "two" (the over-long terms
                  were not stored, also not cut)
      STALE       Alt+F3 on b.txt (the built-in viewer starts with "two"), no search there; a Code
                  Viewer search for "other"; the built-in viewer closed: PASS = a new Code Viewer's
                  Find holds "other" (review 2: a closing built-in viewer wrote its copy back)
      REGEX       Find Files with Containing "f.urth" as a regular expression, the result viewed:
                  PASS = the Code Viewer's Find is empty (a pattern is not taken as a plain term)
      SAVED       a new window, a search for "four"; the program closed: PASS = Viewer\Find Text =
                  "four" (the Code Viewer's write switched Regular expression off again)
      RESTART     started again, F3 on b.txt, Find: PASS = the edit holds "four", EM_GETSEL 0..4
    MUST run through tools\run_on_hidden_desktop.ps1. Exit code = number of FAIL rows.

    -Portable (the Exe of a portable build, build.cmd portable): the build folder is copied to
    %TEMP%\tc432\TC and run there; its settings file is seeded from the current configuration
    (Language english.slg, no exit question, the viewer's find text, flags and history removed), so
    the program never reads or writes the registry and the probe can run while the maintainer's
    Tandem Commander is open; the registry key is only compared before / after (unchanged). Without
    -Portable (no other tandemcommander.exe may run): the key is exported, the viewer's find values
    and history removed, the key restored from the export at the end and verified.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string]$Lib,
    [switch]$Portable
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (-not $Lib) { $Lib = Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
if (-not $Portable) {
    $others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
    if ($others.Count) { Write-Output ('NOT RUN: another tandemcommander.exe is running: ' + (($others | ForEach-Object { $_.Path }) -join '; ')); exit 3 }
}

. $Lib
$Root = $TempRoot + '\tc432'
$CopyDir = $Root + '\TC'
$SettingsFile = $CopyDir + '\settings\tandemcommander.reg'
$SetKey = 'HKEY_CURRENT_USER\Software\Tandem Commander\Settings'
# the settings file of the portable copy: the current configuration exported, then for the probe
# english.slg, no exit question, and nothing of the viewer's find state
function Seed-Portable {
    $tmp = $Root + '\seed.reg'
    & cmd.exe /c "reg export `"$RegKey\Settings`" `"$tmp`" /y >nul 2>&1"
    if ($LASTEXITCODE -ne 0) { throw 'reg export of the configuration failed' }
    $lines = [IO.File]::ReadAllText($tmp, [Text.Encoding]::Unicode) -split "`r`n"
    $out = New-Object System.Collections.ArrayList
    $sec = ''
    foreach ($l in $lines) {
        if ($l.StartsWith('[')) { $sec = $l }
        if ($sec -ieq "[$SetKey\Configuration\Viewer History]") { continue }
        if ($sec -ieq "[$SetKey\Viewer]" -and $l -match '^"(Find Text|Whole Words|Case Sensitive|Regular Expression|HEX-mode|Forward Direction)"=') { continue }
        if ($sec -ieq "[$SetKey\Configuration]" -and $l -match '^"Language"=') { continue }
        if ($sec -ieq "[$SetKey\Configuration\Confirmation]" -and $l -match '^"Close Salamander"=') { continue }
        [void]$out.Add($l)
        if ($l -ieq "[$SetKey\Configuration]") { [void]$out.Add('"Language"="english.slg"') }
        if ($l -ieq "[$SetKey\Configuration\Confirmation]") { [void]$out.Add('"Close Salamander"=dword:00000000') }
    }
    NewDir ($CopyDir + '\settings')
    [IO.File]::WriteAllText($LP + $SettingsFile, ($out -join "`r`n"), [Text.Encoding]::Unicode)
    Remove-Item -LiteralPath $tmp -Force
}
function Saved-FindText {
    if ($Portable) {
        $sec = ''
        foreach ($l in ([IO.File]::ReadAllText($LP + $SettingsFile, [Text.Encoding]::Unicode) -split "`r`n")) {
            if ($l.StartsWith('[')) { $sec = $l; continue }
            if ($sec -ieq "[$SetKey\Viewer]" -and $l -match '^"Find Text"="(.*)"$') { return $Matches[1] }
        }
        return '<no value>'
    }
    $k = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey('Software\Tandem Commander\Settings\Viewer')
    $v = '<no key>'; if ($k) { $v = [string]$k.GetValue('Find Text', '<no value>'); $k.Close() }
    return $v
}
$StartDir = $Root + '\start'
$Files = $Root + '\files'
$FindDir = $Root + '\find'
$CvClassLike = '*Code Viewer*'
$BuiltinClass = "Salamander's Viewer Window"

function Cjk([int]$n, [int]$base = 0x4E00) { return (-join (1..$n | ForEach-Object { [char]($base + $_) })) }
$C67 = Cjk 67
$K255 = 'k' * 255
$K300 = 'k' * 300

function Put-Text([string]$Path, [string]$Text) {
    if (-not $Path.StartsWith($Root + '\')) { throw "outside the fixture: $Path" }
    [IO.File]::WriteAllText($LP + $Path, $Text, $Utf8)
}
function Msg([IntPtr]$H, [int]$M, [long]$W = 0, [long]$L = 0) {
    $res = [IntPtr]::Zero
    [void][Drv098f]::SendMessageTimeoutW($H, [uint32]$M, [IntPtr]$W, [IntPtr]$L, 0, 5000, [ref]$res)
    return $res.ToInt64()
}
function Sel-Of([IntPtr]$Ctl, [int]$M) {   # EM_GETSEL (0xB0) / CB_GETEDITSEL (0x140): "start..end"
    $r = Msg $Ctl $M
    return ('{0}..{1}' -f ($r -band 0xFFFF), (($r -shr 16) -band 0xFFFF))
}
function Status-Of([IntPtr]$W) {
    $s = @([Drv098f]::Kids($W) | Where-Object { [Drv098f]::Cls($_) -eq 'Static' })
    if (-not $s.Count) { return '<no status bar>' }
    return [Drv098f]::GetText($s[0], 5000)
}
function Wait-Status([IntPtr]$W, [string]$Like, [double]$Seconds = 8) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        $t = Status-Of $W
        if ($t -like $Like) { return $t }
        Start-Sleep -Milliseconds 150
    }
    return (Status-Of $W)
}
function Ln-Of([string]$St) { if ($St -match 'Ln (\d+),') { return [int]$Matches[1] }; return -1 }
# F3 on the first file of the panel (b.txt) - the Code Viewer window, ready (its page answered)
function Open-Cv([int]$Id) {
    Key $Id 0x24; Key $Id 0x28
    Start-Sleep -Milliseconds 300
    $w = Open-ByCmd $Id 742 20
    if ($w -eq [IntPtr]::Zero) { throw 'F3 (742) opened no window' }
    if ([Drv098f]::Txt($w) -notlike $CvClassLike) { throw ('F3 did not open the Code Viewer: ' + (WinDesc $w)) }
    $st = Wait-Status $w '*Ln 1, Col 1*' 20
    if ($st -notlike '*Ln 1, Col 1*') { throw ("the Code Viewer did not get ready: status '{0}'" -f (Esc $st)) }
    Start-Sleep -Milliseconds 800
    return $w
}
function Close-View([IntPtr]$W) {
    if (-not [Drv098f]::IsWindow($W)) { return }
    [void][Drv098f]::PostMessageW($W, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 8 -and [Drv098f]::IsWindow($W)) { Start-Sleep -Milliseconds 150 }
}
function Cv-Edit([IntPtr]$Dlg) { return (@([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 301 }) | Select-Object -First 1) }
# the first new top-level window of the process within $Seconds that is not in $Keep: the Code
# Viewer's Find dialog ('dialog', it holds the edit 301) or another box ('box', e.g. "not found"),
# closed after it was read; '' when none appeared
function Next-Win([int]$Id, $Keep, [double]$Seconds = 3) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        foreach ($h in @(Get-Tops $Id)) {
            if ($Keep -contains $h -or -not [Drv098f]::IsWindowVisible($h)) { continue }
            Start-Sleep -Milliseconds 400
            $e = Cv-Edit $h
            if ($e) { $d = ("dialog, edit '{0}'" -f (Esc ([Drv098f]::GetText($e, 5000)))) } else { $d = ('box ' + (WinDesc $h)) }
            Close-Win $h
            Start-Sleep -Milliseconds 300
            return $d
        }
        Start-Sleep -Milliseconds 100
    }
    return ''
}
# the Code Viewer's Find dialog (CM_EDIT_FIND 105): the window or zero
function Open-CvFind([int]$Id, [IntPtr]$W, [double]$Seconds = 6) {
    $known = Get-Tops $Id
    Post-Cmd $W 105
    return (Wait-NewWin $Id $known $Seconds)
}
function Btn-Of([IntPtr]$Dlg, [int]$CtlId) { return (@([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::GetDlgCtrlID($_) -eq $CtlId }) | Select-Object -First 1) }
function Set-Chk([IntPtr]$Dlg, [int]$CtlId, [bool]$On) {
    $b = Btn-Of $Dlg $CtlId
    if (-not $b) { throw "check box $CtlId not found" }
    if (((Msg $b 0x00F0) -eq 1) -ne $On) { Click $b; Start-Sleep -Milliseconds 400 }
    if (((Msg $b 0x00F0) -eq 1) -ne $On) { throw "check box $CtlId did not change" }
}
# Find: the edit's text and selection, Match case (302) and Whole words (303) as 0 / 1; the dialog
# closed with Cancel
function Cv-FindField([int]$Id, [IntPtr]$W) {
    $d = Open-CvFind $Id $W
    if ($d -eq [IntPtr]::Zero) { return @('<no dialog>', '', -1, -1) }
    $e = Cv-Edit $d
    $r = @([Drv098f]::GetText($e, 5000), (Sel-Of $e 0xB0), (Msg (Btn-Of $d 302) 0x00F0), (Msg (Btn-Of $d 303) 0x00F0))
    Close-Win $d; Start-Sleep -Milliseconds 300
    return $r
}
# Find Files (741) in find\, *.txt, Containing $Text (Case + Whole words / Regular expression as
# asked), Find; the first result viewed with F3 (CM_FIND_VIEW 2221): @(the Find window, the viewer
# window or zero, the number found)
function Find-View([int]$Id, [string]$Text, [bool]$CaseWhole, [bool]$Regex) {
    $fd = Open-ByCmd $Id 741 15
    if ($fd -eq [IntPtr]::Zero) { throw 'Find (741) opened no window' }
    Start-Sleep -Milliseconds 600
    [void][Drv098f]::SetText((Find-Ctl $fd 2501), $FindDir, 5000)
    [void][Drv098f]::SetText((Find-Ctl $fd 2505), '*.txt', 5000)
    Set-Chk $fd 2508 $true                       # Search file content
    Set-Chk $fd 2515 $CaseWhole                  # Case sensitive
    Set-Chk $fd 2514 $CaseWhole                  # Whole words
    Set-Chk $fd 2513 $Regex                      # Regular expression
    [void][Drv098f]::SetText((Find-Ctl $fd 2504), $Text, 5000)
    Click (Btn-Of $fd 1)
    $lv = @([Drv098f]::Kids($fd) | Where-Object { [Drv098f]::Cls($_) -eq 'SysListView32' }) | Select-Object -First 1
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 20 -and (Msg $lv 0x1004) -lt 1) { Start-Sleep -Milliseconds 200 }
    Start-Sleep -Milliseconds 1500
    $count = Msg $lv 0x1004
    [void][Drv098f]::Send($fd, 0x0028, $lv.ToInt64(), 1, 5000)   # WM_NEXTDLGCTL: the result list
    [void][Drv098f]::Send($lv, 0x0100, 0x24, 0x01470001, 5000)    # VK_HOME
    Start-Sleep -Milliseconds 300
    $known = Get-Tops $Id
    [void][Drv098f]::PostMessageW($fd, 0x0111, [IntPtr]2221, [IntPtr]::Zero)   # CM_FIND_VIEW (F3)
    $w = Wait-NewWin $Id $known 20
    if ($w -ne [IntPtr]::Zero -and [Drv098f]::Txt($w) -like $CvClassLike) { [void](Wait-Status $w '*Ln 1, Col 1*' 20); Start-Sleep -Milliseconds 800 }
    return @($fd, $w, $count)
}
function Close-Find([int]$Id, [IntPtr]$Fd) { Close-Win $Fd; Start-Sleep -Milliseconds 600; [void](Serve $Id 3) }
# a search through the dialog: the term set, OK; returns what appeared after it ('' = nothing, a
# found term; 'box ...' = e.g. "not found")
function Cv-Search([int]$Id, [IntPtr]$W, [string]$Term) {
    $dlg = Open-CvFind $Id $W
    if ($dlg -eq [IntPtr]::Zero) { throw 'Find (105) opened no dialog' }
    $e = Cv-Edit $dlg
    [void][Drv098f]::SetText($e, $Term, 5000)
    $held = [Drv098f]::GetText($e, 5000)
    if ($held -cne $Term) { throw ("the edit did not take the term ({0} of {1} units)" -f $held.Length, $Term.Length) }
    Set-Chk $dlg 302 $false; Set-Chk $dlg 303 $false   # plain searches (C67 has no word boundaries)
    $known = @(Get-Tops $Id)
    Click-Ok $dlg
    Start-Sleep -Milliseconds 300
    return (Next-Win $Id $known 3)
}
# F3 (CM_EDIT_FINDNEXT 106): what appeared ('' = searched and found at once)
function Cv-F3([int]$Id, [IntPtr]$W) {
    $known = @(Get-Tops $Id)
    Post-Cmd $W 106
    return (Next-Win $Id $known 4)
}
function Show([string]$s) { if ($s) { return $s } else { return 'nothing' } }
function Answer-Boxes([int]$Id, $Keep) {   # dismisses a "not found" box and other strays; their texts
    $seen = @()
    foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and $Keep -notcontains $_ -and [Drv098f]::IsWindowVisible($_) })) { $seen += (WinDesc $h); Close-Win $h }
    return ($seen -join ' || ')
}

$backup = Join-Path $env:TEMP 'tc432_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir $Files; NewDir $FindDir
    Put-Text "$Files\b.txt" ("one`r`ntwo needle`r`nthree haystack`r`nfour other`r`n" + $K255 + "Q`r`n" + $C67 + "`r`nend`r`n")
    Put-Text "$FindDir\f.txt" "first`r`nsecond`r`nthird`r`nfourth haystack`r`nfifth`r`n"
    if ($Portable) {
        $src = Split-Path -Parent $Exe
        & robocopy.exe $src $CopyDir /E /NFL /NDL /NJH /NJS /NP /XD Intermediate saltests settings /XF *.pdb *.ilk *.lib *.exp | Out-Null
        if ($LASTEXITCODE -ge 8) { throw "robocopy of the portable build failed ($LASTEXITCODE)" }
        $Exe = $CopyDir + '\tandemcommander.exe'
        Seed-Portable
    }
    else {
        # nothing of the viewer's find state remembered - the backup is restored at the end
        foreach ($v in @('Find Text', 'Whole Words', 'Case Sensitive', 'Regular Expression', 'HEX-mode', 'Forward Direction')) { & cmd.exe /c "reg delete `"$RegKey\Settings\Viewer`" /v `"$v`" /f >nul 2>&1" }
        & cmd.exe /c "reg delete `"$RegKey\Settings\Configuration\Viewer History`" /f >nul 2>&1"
        Set-Config
    }
    Out ("cvfind432_probe (feature 432) {0}{1}" -f $Label, $(if ($Portable) { ' - portable copy' } else { '' }))
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; ACP {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, [Drv098f]::GetACP())
    Out 'b.txt: L2 needle, L3 haystack, L4 other, L5 255 k + Q, L6 C67 (201 bytes); f.txt: L4 haystack'
    Out ''

    $id = 0; $before = Reports
    try {
        $id = Start-Tc $Files
        [void](Serve $id 10)

        # ---- SELECT ----
        $w = Open-Cv $id
        $after = Cv-Search $id $w 'needle'
        $f = Cv-FindField $id $w
        Row 'SELECT' 'RUN' (V ($after -eq '' -and $f[0] -ceq 'needle' -and $f[1] -eq '0..6')) ("search 'needle' -> {0}; Find again: edit '{1}', EM_GETSEL {2}" -f (Show $after), (Esc $f[0]), $f[1])
        Close-View $w

        # ---- FROMFIND (Case sensitive + Whole words) ----
        $r = Find-View $id 'haystack' $true $false
        $fd = $r[0]; $w = $r[1]
        if ($w -eq [IntPtr]::Zero -or [Drv098f]::Txt($w) -notlike $CvClassLike) { Row 'FROMFIND' 'RUN' 'NOT DRIVEN' ("found {0}; F3 in the results opened no Code Viewer: {1}" -f $r[2], $(if ($w -ne [IntPtr]::Zero) { WinDesc $w } else { 'nothing' })) }
        else {
            $after = Cv-F3 $id $w
            $f = Cv-FindField $id $w
            Row 'FROMFIND' 'RUN' (V ($after -eq '' -and $f[0] -ceq 'haystack' -and $f[2] -eq 1 -and $f[3] -eq 1)) ("found {0}; viewer '{1}'; F3 -> {2}; Find: edit '{3}', Match case {4}, Whole words {5}" -f $r[2], (Esc ([Drv098f]::Txt($w))), (Show $after), (Esc $f[0]), $f[2], $f[3])
            Close-View $w
        }
        Close-Find $id $fd

        # ---- PANEL ----
        $w = Open-Cv $id
        $after = Cv-F3 $id $w
        $f = Cv-FindField $id $w
        Row 'PANEL' 'RUN' (V ($after -eq '' -and $f[0] -ceq 'haystack' -and $f[2] -eq 1 -and $f[3] -eq 1)) ("F3 -> {0}; Find: edit '{1}', Match case {2}, Whole words {3}" -f (Show $after), (Esc $f[0]), $f[2], $f[3])
        $after = Cv-Search $id $w 'other'
        Out ("        PANEL: search 'other' -> {0}" -f (Show $after))
        Close-View $w

        # ---- TOBUILTIN / BSELECT ----
        Key $id 0x24; Key $id 0x28; Start-Sleep -Milliseconds 300
        $v = Open-ByCmd $id 753 15
        if ($v -eq [IntPtr]::Zero -or [Drv098f]::Cls($v) -ne $BuiltinClass) { Row 'TOBUILTIN' 'RUN' 'NOT DRIVEN' ('Alt+F3 opened no built-in viewer: ' + $(if ($v -ne [IntPtr]::Zero) { WinDesc $v } else { 'nothing' })) }
        else {
            Start-Sleep -Milliseconds 1000
            $known = Get-Tops $id
            [void][Drv098f]::PostMessageW($v, 0x0111, [IntPtr]6063, [IntPtr]::Zero)   # CM_FINDSET
            $bd = Wait-NewWin $id $known 10
            if ($bd -eq [IntPtr]::Zero) { Row 'TOBUILTIN' 'RUN' 'FAIL' 'CM_FINDSET opened no dialog' }
            else {
                Start-Sleep -Milliseconds 500
                $combo = Find-Ctl $bd 6125
                $t = [Drv098f]::GetText($combo, 5000)
                $n = Msg $combo 0x0146   # CB_GETCOUNT
                $first = ''
                if ($n -gt 0) { $len = Msg $combo 0x0149 0; $buf = New-Object char[] ($len + 1); $res = [IntPtr]::Zero; [void][Drv098f]::SendGetText($combo, 0x0148, [IntPtr]0, $buf, 0, 5000, [ref]$res); $first = (New-Object string($buf, 0, [int]$res.ToInt64())) }
                Row 'TOBUILTIN' 'RUN' (V ($t -ceq 'other' -and $first -ceq 'other')) ("built-in Find: field '{0}', history {1} entries, first '{2}'" -f (Esc $t), $n, (Esc $first))
                $sel = Sel-Of $combo 0x0140
                Row 'BSELECT' 'RUN' (V ($sel -eq ('0..{0}' -f $t.Length))) ("CB_GETEDITSEL {0} of '{1}'" -f $sel, (Esc $t))
                [void][Drv098f]::SetText($combo, 'two', 5000)
                Click-Ok $bd
                Start-Sleep -Milliseconds 1000
                [void](Answer-Boxes $id @($v))
                # review 1 (S2): the built-in viewer stays open - a Code Viewer opened now starts with
                # its new term (it used to reach the shared state only when its window closed)
                $w2 = Open-Cv $id
                $f = Cv-FindField $id $w2
                Row 'BOPEN' 'RUN' (V ($f[0] -ceq 'two')) ("built-in viewer still open after its search for 'two'; a new Code Viewer's Find: edit '{0}'" -f (Esc $f[0]))
                Close-View $w2
            }
            Close-View $v
        }
        [void](Serve $id 3)

        # ---- FROMBUILTIN / LONGCV / LONGCJK ----
        $w = Open-Cv $id
        $f = Cv-FindField $id $w
        Row 'FROMBUILTIN' 'RUN' (V ($f[0] -ceq 'two')) ("Find: edit '{0}'" -f (Esc $f[0]))
        $after = Cv-Search $id $w $K300
        Row 'LONGCV' 'RUN' (V ($after -like '*box*')) ("300 x k (the file holds only 255 x k + Q) -> {0}" -f (Show $after))
        $after = Cv-Search $id $w $C67
        Row 'LONGCJK' 'RUN' (V ($after -eq '')) ("C67 ({0} bytes, in the file) -> {1}" -f (U8Len $C67), (Show $after))
        Close-View $w

        # ---- LONGKEEP / SAVED ----
        $w = Open-Cv $id
        $f = Cv-FindField $id $w
        Row 'LONGKEEP' 'RUN' (V ($f[0] -ceq 'two')) ("Find: edit {0} units '{1}'" -f $f[0].Length, (Tail $f[0] 20))
        Close-View $w

        # ---- STALE (review 2): a built-in viewer that never searched does not put its term back ----
        Key $id 0x24; Key $id 0x28; Start-Sleep -Milliseconds 300
        $v = Open-ByCmd $id 753 15
        if ($v -eq [IntPtr]::Zero -or [Drv098f]::Cls($v) -ne $BuiltinClass) { Row 'STALE' 'RUN' 'NOT DRIVEN' 'Alt+F3 opened no built-in viewer' }
        else {
            Start-Sleep -Milliseconds 1000
            $w = Open-Cv $id
            $after = Cv-Search $id $w 'other'
            Close-View $w
            Close-View $v
            Start-Sleep -Milliseconds 500
            $w = Open-Cv $id
            $f = Cv-FindField $id $w
            Row 'STALE' 'RUN' (V ($f[0] -ceq 'other')) ("built-in viewer opened (it read 'two'), never searched; Code Viewer search 'other' -> {0}; the built-in viewer closed; a new Code Viewer's Find: edit '{1}'" -f (Show $after), (Esc $f[0]))
            Close-View $w
        }
        [void](Serve $id 3)

        # ---- REGEX: a Regular expression state is not taken ----
        $r = Find-View $id 'f.urth' $false $true
        $fd = $r[0]; $w = $r[1]
        if ($w -eq [IntPtr]::Zero -or [Drv098f]::Txt($w) -notlike $CvClassLike) { Row 'REGEX' 'RUN' 'NOT DRIVEN' ("found {0}; F3 in the results opened no Code Viewer" -f $r[2]) }
        else {
            $f = Cv-FindField $id $w
            Row 'REGEX' 'RUN' (V ($r[2] -ge 1 -and $f[0] -ceq '')) ("Containing 'f.urth' as a regular expression, found {0}; Find: edit '{1}'" -f $r[2], (Esc $f[0]))
            Close-View $w
        }
        Close-Find $id $fd

        # ---- SAVED: the last search of the session ----
        $w = Open-Cv $id
        $after = Cv-Search $id $w 'four'
        Out ("        SAVED: search 'four' -> {0}" -f (Show $after))
        Close-View $w
    }
    catch { Row 'FIRST' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'FIRST' $id $null $before } }

    $saved = Saved-FindText
    Row 'SAVED' 'RUN' (V ($saved -ceq 'four')) ("Viewer\Find Text = '{0}'" -f (Esc $saved))

    $id = 0; $before = Reports
    try {
        $id = Start-Tc $Files
        [void](Serve $id 10)
        $w = Open-Cv $id
        $f = Cv-FindField $id $w
        Row 'RESTART' 'RUN' (V ($f[0] -ceq 'four' -and $f[1] -eq '0..4')) ("Find: edit '{0}', EM_GETSEL {1}" -f (Esc $f[0]), $f[1])
        Close-View $w
    }
    catch { Row 'SECOND' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'SECOND' $id $null $before } }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    if ($Portable) {
        # the portable copy never touches the registry: compared, never restored (the maintainer's
        # program may be running - a restore would delete its key for a moment)
        $check = "$backup.check"
        & cmd.exe /c "reg export `"$RegKey`" `"$check`" /y >nul 2>&1"
        $ha = (Get-FileHash -LiteralPath $backup).Hash; $hb = (Get-FileHash -LiteralPath $check).Hash
        $restored = ($ha -eq $hb)
        Out ("Registry: not written by the portable copy - unchanged={0}; SHA-256 before {1} / after {2}{3}" -f $restored, $ha, $hb, $(if (-not $restored) { " - the backup stays at $backup (the maintainer's running program may have saved meanwhile)" } else { '' }))
        Remove-Item -LiteralPath $check -Force
    }
    else { $restored = Restore-Reg $backup $existed }
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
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
