<#
.SYNOPSIS
    Probe of the Change Filter dialog with a panel filter longer than 259 bytes: it must be
    switchable off, keepable unchanged and editable up to the panel's capacity (1000 bytes),
    refused only above it, and survive a restart.

.DESCRIPTION
    The left panel gets two tabs from the registry (Left Panel\Tabs\0 and \1, both on the fixture's
    start folder); tab 1 carries the filter F = 300 bytes of valid masks (*.x001;...;*.last). The
    fixture holds a.zzz and b.last: the panel lists b.last first while F filters it, a.zzz first
    without a filter (or with a filter that lets *.zzz through). Rows:
      dontuse     field unchanged, "Don't use filter", OK: accepted without a question, the panel
                  lists a.zzz, the next Change Filter shows F whole with "Don't use filter" checked
      unchanged   field unchanged, "Use filter", OK: accepted, lists b.last, next dialog F whole
      edited      field := F + ';*.zzz' (306 bytes), OK: accepted, lists a.zzz, next dialog whole
      type-at-end the field holds F; the caret is put at its end and one character ';' is sent as
                  WM_CHAR to the combo's edit: the field must take it (301 units); old code: the
                  259-unit limit of the edit refuses it
      max-1000    field := a valid 1000-byte group, OK: accepted, next dialog shows it whole
      over-1001   field := a valid 1001-byte group, OK: refused ("too long"), the dialog stays;
                  after Cancel the next Change Filter shows F (the panel's filter untouched)
      utf8-1000   field := 333 CJK letters + '*' (1000 bytes, 334 units), OK: accepted, the panel
                  lists no file, the next dialog shows it whole
      utf8-1003   field := 334 CJK letters + '*' (1003 bytes, 335 units), OK: refused like
                  over-1001 (the limit counts UTF-8 bytes, not units)
                  ('edited' also checks the filter combo's first history entry: the text whole)
      restart     tab 1 (F) active, the program closed normally (configuration saved) and started
                  again: no message at the start, Change Filter shows F whole, the panel lists
                  b.last
      restart-utf8 the same with the tab filter 333 CJK letters + '*' (1000 bytes, the panel's
                  capacity): nothing at the start, the filter whole, the panel lists no file
    Driver of 098's library. MUST run through tools\run_on_hidden_desktop.ps1. Registry exported,
    restored and verified.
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
$Root = $TempRoot + '\tcflt_long'
$StartDir = $Root + '\start'
$Key01 = 'HKCU:\Software\Tandem Commander\Settings'
$CM_CHANGEFILTER = 779; $CM_LEFT_NEXTTAB = 2867; $CM_LEFTREFRESH = 724
$IDE_FILTER = 409; $IDC_USEFILTER = 407; $IDC_DONTUSEFILTER = 406
$TooLong = 'too long'

# F: 42 masks *.x001..*.x042 (293 bytes) + ';*.last' = 300 bytes, a valid group
$F = ((1..42 | ForEach-Object { '*.x{0:D3}' -f $_ }) -join ';') + ';*.last'
$Fedit = $F + ';*.zzz'
# a valid group of exactly $n bytes: '*.zzz;*.' followed by a filler extension (lets a.zzz through)
function Make-Group([int]$n) { $head = '*.zzz;*.'; return $head + ('q' * ($n - $head.Length)) }
$G1000 = Make-Group 1000
$G1001 = Make-Group 1001
# UTF-8: 333 CJK letters + '*' = 1000 bytes in 334 units (accepted); 334 + '*' = 1003 bytes in 335
# units (refused although far below the 1000-unit typing limit: the check counts bytes)
$U1000 = ([string][char]0x4E2D * 333) + '*'
$U1003 = ([string][char]0x4E2D * 334) + '*'

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class FltLong
{
    [DllImport("user32.dll", SetLastError = true)] public static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("user32.dll", SetLastError = true, CharSet = CharSet.Unicode, EntryPoint = "SendMessageTimeoutW")] public static extern IntPtr SendGetText(IntPtr h, uint msg, IntPtr w, [Out] char[] l, uint flags, uint timeout, out IntPtr result);
    [DllImport("user32.dll")] public static extern IntPtr FindWindowExW(IntPtr parent, IntPtr after, [MarshalAs(UnmanagedType.LPWStr)] string cls, IntPtr title);
    public static long Send(IntPtr h, uint msg, long w, long l)
    {
        IntPtr r;
        if (SendMessageTimeoutW(h, msg, (IntPtr)w, (IntPtr)l, 2, 5000, out r) == IntPtr.Zero) return -999;
        return (long)r;
    }
    public static string LbText(IntPtr combo, int i)
    {
        long n = Send(combo, 0x0149, i, 0); // CB_GETLBTEXTLEN
        if (n < 0) return null;
        char[] buf = new char[n + 1];
        IntPtr r;
        SendGetText(combo, 0x0148, (IntPtr)i, buf, 2, 5000, out r); // CB_GETLBTEXT
        return new string(buf, 0, (int)n);
    }
}
'@

function Reg-Set([string]$sub, [string]$name, $value, [string]$type) {
    $k = $Key01 + $(if ($sub) { '\' + $sub } else { '' })
    if (-not (Test-Path $k)) { [void](New-Item -Path $k -Force) }
    Set-ItemProperty -Path $k -Name $name -Value $value -Type $type
}
function Seed-Tabs([string]$Filter) {
    Reg-Set 'Configuration' 'Panel Tabs' 1 DWord
    & cmd.exe /c "reg delete `"$RegKey\Settings\Left Panel\Tabs`" /f >nul 2>&1"
    Reg-Set 'Left Panel\Tabs\0' 'Path' $StartDir String
    Reg-Set 'Left Panel\Tabs\1' 'Path' $StartDir String
    Reg-Set 'Left Panel\Tabs\1' 'Enable Filter' 1 DWord
    Reg-Set 'Left Panel\Tabs\1' 'Filter' $Filter String
    Reg-Set 'Left Panel' 'Active Tab' 0 DWord
}
function Get-Field([IntPtr]$Dlg, [int]$CtlId) {
    $f = Find-Ctl $Dlg $CtlId
    if ($f -eq [IntPtr]::Zero) { return '<no field>' }
    return [Drv098f]::GetText($f, 5000)
}
function Set-Field([IntPtr]$Dlg, [int]$CtlId, [string]$Text) {
    $f = Find-Ctl $Dlg $CtlId
    if ($f -eq [IntPtr]::Zero) { throw "field $CtlId not found" }
    [void][Drv098f]::SetText($f, $Text, 5000)
    $held = [Drv098f]::GetText($f, 5000)
    if ($held -cne $Text) { throw ("field $CtlId did not take the text ({0} of {1} units)" -f $held.Length, $Text.Length) }
}
function Checked([IntPtr]$Dlg, [int]$CtlId) {
    $b = @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::GetDlgCtrlID($_) -eq $CtlId }) | Select-Object -First 1
    if (-not $b) { return $false }
    return ([FltLong]::Send($b, 0x00F0, 0, 0) -eq 1) # BM_GETCHECK
}
function Click-Id([IntPtr]$Dlg, [int]$CtlId) {
    $b = @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::GetDlgCtrlID($_) -eq $CtlId }) | Select-Object -First 1
    if (-not $b) { throw "button $CtlId not found" }
    Click $b; Start-Sleep -Milliseconds 400
}
# answers every window except $Keep (OK / Yes, else Cancel) until idle; returns the texts it saw
function Serve-Flt([int]$Id, $Keep = @(), [double]$Seconds = 30) {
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
            $btn = Buttons $h; $pick = $null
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
    if ($s.Length -gt 160) { $s = $s.Substring(0, 160) + '...' }
    return $s.Trim()
}
function Shown($r) { $m = (@($r.Messages | ForEach-Object { Short $_ }) -join ' || '); if ($m) { return $m } else { return 'nothing' } }
function U8([string]$s) { return $Utf8.GetByteCount($s) }
function Run-Row([string]$Case, [scriptblock]$Body) {
    $before = Reports; $script:RowId = 0; $script:RowFatal = $null
    try { & $Body }
    catch { Row $Case 'ERROR' 'FAIL' $_.Exception.Message }
    finally { if ($script:RowId) { End-Row $Case $script:RowId $script:RowFatal $before } }
}
# the first file the left panel lists after a refresh (Home, Down, F3 - the viewer's title)
function Listed([int]$id) {
    Post-Cmd (Get-Main $id) $CM_LEFTREFRESH
    Start-Sleep -Milliseconds 1500
    [void][Drv098f]::Send((Get-Main $id), 0, 0, 0, 20000)
    Key $id 0x24; Key $id 0x28
    Start-Sleep -Milliseconds 300
    $t = Which-Viewer $id
    if ($t -match '\\([^\\]+?)( \[[^\]]*\])? - [^\\]*Viewer$') { return $Matches[1] }
    if ($t -eq '<no viewer window>') { return '' }
    return $t
}
function Start-OnTab1([string]$TabFilter) {
    Seed-Tabs $TabFilter
    $id = Start-Tc $StartDir; $script:RowId = $id
    Post-Cmd (Get-Main $id) $CM_LEFT_NEXTTAB
    Start-Sleep -Milliseconds 1500
    [void][Drv098f]::Send((Get-Main $id), 0, 0, 0, 20000)
    return $id
}
# opens Change Filter, reads it, closes it with Cancel; returns field, radio state and history 0
function Peek([int]$id) {
    $dlg = Open-ByCmd $id $CM_CHANGEFILTER 15
    if ($dlg -eq [IntPtr]::Zero) { throw 'Change Filter did not open again' }
    $o = [pscustomobject]@{ Text = (Get-Field $dlg $IDE_FILTER); Use = (Checked $dlg $IDC_USEFILTER); DontUse = (Checked $dlg $IDC_DONTUSEFILTER); Hist0 = $null }
    $combo = Find-Ctl $dlg $IDE_FILTER
    if ($combo -ne [IntPtr]::Zero) { $o.Hist0 = [FltLong]::LbText($combo, 0) }
    Close-Win $dlg; Start-Sleep -Milliseconds 400
    [void](Serve-Flt $id @() 10)
    return $o
}
# Change Filter: optional $Text into the field, optional radio, OK; serves the answers; Cancel if
# it stayed; returns the facts
function Confirm([int]$id, $Text, [int]$Radio, [string]$Expect) {
    $dlg = Open-ByCmd $id $CM_CHANGEFILTER 15
    if ($dlg -eq [IntPtr]::Zero) { throw 'Change Filter opened no window' }
    $first = Get-Field $dlg $IDE_FILTER
    if ($null -ne $Text) { Set-Field $dlg $IDE_FILTER $Text }
    if ($Radio) { Click-Id $dlg $Radio }
    Click-Ok $dlg
    Start-Sleep -Milliseconds 700
    $r = Serve-Flt $id @($dlg)
    $script:RowFatal = $r.Fatal
    $stayed = [Drv098f]::IsWindow($dlg) -and [Drv098f]::IsWindowVisible($dlg)
    if ($stayed -and -not $r.Fatal) { Close-Win $dlg; Start-Sleep -Milliseconds 500; $r2 = Serve-Flt $id @() 15; foreach ($m in $r2.Messages) { [void]$r.Messages.Add('after cancel: ' + $m) }; if ($r2.Fatal) { $script:RowFatal = $r2.Fatal } }
    if (-not $script:RowFatal) { $script:RowFatal = Fatal-Win $id }
    return [pscustomobject]@{ First = $first; Stayed = $stayed; Shown = (Shown $r); TimedOut = $r.TimedOut }
}
function Accept-Row([string]$Case, $Text, [int]$Radio, [string]$Expect, [string]$ListAfter, [bool]$ExpectUse, [switch]$CheckHistory) {
    Run-Row $Case {
        $id = Start-OnTab1 $F
        $c = Confirm $id $Text $Radio $Expect
        $listed = '<not read>'; $p = $null
        if (-not $script:RowFatal) { $listed = Listed $id; $p = Peek $id }
        $firstWhole = ($c.First -ceq $F)
        $kept = ($null -ne $p) -and ($p.Text -ceq $Expect)
        $radioOk = ($null -ne $p) -and ($p.Use -eq $ExpectUse) -and ($p.DontUse -eq (-not $ExpectUse))
        $histOk = $true; $histFacts = ''
        if ($CheckHistory) { $histOk = ($null -ne $p) -and ($p.Hist0 -ceq $Expect); $histFacts = ("; history entry 1: {0} bytes, whole: {1}" -f $(if ($p) { U8 $p.Hist0 } else { 0 }), $histOk) }
        $ok = (-not $script:RowFatal) -and (-not $c.TimedOut) -and $firstWhole -and (-not $c.Stayed) -and ($c.Shown -eq 'nothing') -and $kept -and $radioOk -and ($listed -ceq $ListAfter) -and $histOk
        Row $Case 'RUN' (V $ok) ("first dialog showed {0} bytes (whole: {1}); typed: {2}; dialog stayed: {3}; asked: {4}; the panel lists first '{5}' (expected '{6}'); the next dialog shows {7} bytes (expected {8}): {9}, tail '{10}', Use filter {11} (expected {12}){13}" -f (U8 $c.First), $firstWhole, $(if ($null -ne $Text) { '' + (U8 $Text) + ' bytes' } else { 'nothing (field unchanged)' }), $c.Stayed, $c.Shown, $listed, $ListAfter, $(if ($p) { U8 $p.Text } else { 0 }), (U8 $Expect), $kept, $(if ($p) { Tail $p.Text 12 } else { '' }), $(if ($p) { $p.Use } else { '?' }), $ExpectUse, $histFacts)
    }
}

$Cases = [ordered]@{}
$Cases['dontuse'] = { Accept-Row 'dontuse' $null $IDC_DONTUSEFILTER $F 'a.zzz' $false }
$Cases['unchanged'] = { Accept-Row 'unchanged' $null $IDC_USEFILTER $F 'b.last' $true }
$Cases['edited'] = { Accept-Row 'edited' $Fedit 0 $Fedit 'a.zzz' $true -CheckHistory }
$Cases['max-1000'] = { Accept-Row 'max-1000' $G1000 0 $G1000 'a.zzz' $true }
function Over-Row([string]$Case, [string]$Text) {
    Run-Row $Case {
        $id = Start-OnTab1 $F
        $c = Confirm $id $Text 0 $F
        $listed = '<not read>'; $p = $null
        if (-not $script:RowFatal) { $listed = Listed $id; $p = Peek $id }
        $kept = ($null -ne $p) -and ($p.Text -ceq $F)
        $ok = (-not $script:RowFatal) -and (-not $c.TimedOut) -and $c.Stayed -and ($c.Shown -match $TooLong) -and $kept -and ($listed -ceq 'b.last')
        Row $Case 'RUN' (V $ok) ("typed {0} bytes in {1} units; dialog stayed: {2}; asked: {3}; the panel lists first '{4}' (expected 'b.last'); the next dialog shows {5} bytes (F {6}): {7}" -f (U8 $Text), $Text.Length, $c.Stayed, $c.Shown, $listed, $(if ($p) { U8 $p.Text } else { 0 }), (U8 $F), $kept)
    }
}
$Cases['over-1001'] = { Over-Row 'over-1001' $G1001 }
$Cases['utf8-1000'] = { Accept-Row 'utf8-1000' $U1000 0 $U1000 '' $true }
$Cases['utf8-1003'] = { Over-Row 'utf8-1003' $U1003 }
$Cases['type-at-end'] = {
    Run-Row 'type-at-end' {
        $id = Start-OnTab1 $F
        $dlg = Open-ByCmd $id $CM_CHANGEFILTER 15
        if ($dlg -eq [IntPtr]::Zero) { throw 'Change Filter opened no window' }
        $combo = Find-Ctl $dlg $IDE_FILTER
        $edit = [FltLong]::FindWindowExW($combo, [IntPtr]::Zero, 'Edit', [IntPtr]::Zero)
        if ($edit -eq [IntPtr]::Zero) { throw 'the combo has no edit' }
        $before = [Drv098f]::GetText($combo, 5000)
        [void][FltLong]::Send($edit, 0x00B1, $before.Length, $before.Length) # EM_SETSEL at the end
        [void][FltLong]::Send($edit, 0x0102, [int][char]';', 1)           # WM_CHAR ';'
        Start-Sleep -Milliseconds 300
        $after = [Drv098f]::GetText($combo, 5000)
        Close-Win $dlg; Start-Sleep -Milliseconds 400
        $r = Serve-Flt $id @() 10; $script:RowFatal = $r.Fatal
        $ok = (-not $script:RowFatal) -and ($before -ceq $F) -and ($after -ceq ($F + ';'))
        Row 'type-at-end' 'RUN' (V $ok) ("the field held {0} units (F whole: {1}); after one typed ';' at its end it holds {2} units (expected {3})" -f $before.Length, ($before -ceq $F), $after.Length, ($F.Length + 1))
    }
}
function Restart-Row([string]$Case, [string]$TabF, [string]$List) {
    Run-Row $Case {
        $id = Start-OnTab1 $TabF
        $listed1 = Listed $id
        # a normal close saves the configuration (End-Row's way)
        [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 30 -and (Test-Alive $id)) { Start-Sleep -Milliseconds 200 }
        if (Test-Alive $id) { throw 'the first instance did not exit in 30 s' }
        $script:RowId = 0
        $saved = (Get-ItemProperty -Path ($Key01 + '\Left Panel') -Name 'Filter' -ErrorAction SilentlyContinue).Filter
        $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'T098') -PassThru
        [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
        $id = $p.Id; $script:RowId = $id
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $atStart = New-Object System.Collections.ArrayList
        while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $id) -and (Get-Main $id) -eq [IntPtr]::Zero) {
            # a message box has buttons; the splash screen (an untitled #32770 without any) is left alone
            foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and @(Buttons $_).Count -gt 0 })) { [void]$atStart.Add((Short (WinDesc $h))); $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1; if ($b) { Click $b } else { Close-Win $h }; Start-Sleep -Milliseconds 400 }
            Start-Sleep -Milliseconds 100
        }
        if ((Get-Main $id) -eq [IntPtr]::Zero) { throw 'the second instance showed no main window' }
        try { [void]$p.WaitForInputIdle(30000) } catch { }
        Start-Sleep -Milliseconds 2000
        $r = Serve-Flt $id @() 10
        foreach ($m in $r.Messages) { [void]$atStart.Add((Short $m)) }
        $script:RowFatal = $r.Fatal
        $listed2 = '<not read>'; $q = $null
        if (-not $script:RowFatal) { $listed2 = Listed $id; $q = Peek $id }
        $shownAt = $(if ($atStart.Count) { $atStart -join ' || ' } else { 'nothing' })
        $kept = ($null -ne $q) -and ($q.Text -ceq $TabF) -and $q.Use
        $ok = (-not $script:RowFatal) -and ($listed1 -ceq $List) -and ($shownAt -eq 'nothing') -and $kept -and ($listed2 -ceq $List)
        Row $Case 'RUN' (V $ok) ("before the close the panel listed '{0}'; saved panel Filter {1} bytes; at the start shown: {2}; then the panel lists '{3}' (expected '{7}'); Change Filter shows {4} bytes (the tab's filter whole: {5}), Use filter {6}" -f $listed1, $(if ($saved) { U8 $saved } else { 0 }), $shownAt, $listed2, $(if ($q) { U8 $q.Text } else { 0 }), $kept, $(if ($q) { $q.Use } else { '?' }), $List)
    }
}
$Cases['restart'] = { Restart-Row 'restart' $F 'b.last' }
$Cases['restart-utf8'] = { Restart-Row 'restart-utf8' $U1000 '' }

# ---- main --------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tcfltlong_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    WriteFile "$StartDir\a.zzz" 'A'
    WriteFile "$StartDir\b.last" 'B'
    Set-Config
    Out ("long filter probe {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; ACP {1}; registry key existed {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), [Drv098f]::GetACP(), $existed)
    Out ("F = {0} bytes, tail '{1}'; edited {2} bytes; groups {3} / {4} bytes" -f (U8 $F), (Tail $F 12), (U8 $Fedit), (U8 $G1000), (U8 $G1001))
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
