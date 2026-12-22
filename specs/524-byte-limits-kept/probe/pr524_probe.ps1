<#
.SYNOPSIS
    Feature 524 probe: the places that limited a path in UTF-8 bytes (097, 101) take what Windows
    takes, counted in UTF-16 units - and refuse, never cut, what does not fit.

.DESCRIPTION
    Folders are built to an exact length in UTF-16 units (components of at most 200 letters) with
    ASCII ('a'), CJK (U+4E2D) or emoji (U+1F600, 2 units each) names, under %TEMP%\tc524.
      CMP-<kind><units>   Compare Directories (737) by content, with subfolders: L and R each hold D
                          (a file <units> deep that differs) and E (a file as deep, the same); then
                          Change Attributes (748) Hidden on the selection. PASS = L\D hidden, L\E not,
                          no "too long" (before: "too long", nothing marked)
      CMDL-<kind><units>  started with -l <folder of units>: PASS = the panel shows the folder
      HAND-SHORT          a running copy, a second start "-o -l <short folder>": the first copy's panel
                          shows it and the second start ends (control)
      HAND-<kind><units>  the same with a long folder: PASS = the first copy shows it whole
      HOT-<kind><units>   hot path 1 = the folder (registry), Go to hot path 1 (2400): PASS = the panel
      ARC-LIST / ARC-EXTRACT  a 7z archive named x.arj (the 7-Zip console program, an external
                          archiver) in a 300-unit CJK folder: entered by -l (PASS = the panel is in the
                          archive), F5 of all to a 300-unit target (PASS = the files are there)
      ARC-EXTRACT-A250    the same F5 into a target of 250 ASCII units (the temporary folder's name
                          passes MAX_PATH bytes): PASS = the files are there
      UNPACK-DLG-C300     Files > Unpack of x.arj with the 7-Zip unpacker into a typed target of 300 CJK
                          units: PASS = the files are there
      UNPACK-DLG-ZIP300   control: Unpack of a .zip with the ZIP plug-in into the same kind of target:
                          PASS = "too long" in the dialog, nothing unpacked (the plug-in interface)
      PACK-DLG-C300       Files > Pack with a 7-Zip packer (the configuration's RAR packer turned into
                          "7-Zip probe") into p.7z in a folder of 300 CJK units: PASS = the archive holds
                          both files
      PACK-DLG-ZIP150     Files > Pack with the ZIP plug-in into p.zip in a folder of 150 units (over 259
                          bytes): PASS = the archive holds both files (review 3)
      CFGC-A300           -c with a 300-unit configuration file that is not there: PASS = the import's
                          message names it (not "too long")
      CFGC-APPDATA-R110   a relative -c whose file is only in %APPDATA%\Tandem Commander (110 x U+0159
                          + .reg: under 259 units, over 259 bytes; a key outside the program's root so
                          the import refuses it before the registry): PASS = the import read that file
                          (its refusal names it; no open error) - review 2
      UM-LISTFIRST        User Menu $(ListOfSelectedFullNames) with the first selected item's full
                          name 300 units: PASS = the command ran with both names whole
      UM-INITDIR          a User Menu item whose initial folder is 200 CJK letters (206+ units, 600+
                          bytes): PASS = "cmd /c cd" reports that folder
      UM-INITDIR-SHORT0/1 an initial folder of 300 CJK units, direct (0) / through the batch file (1):
                          PASS = the command runs in its short (8.3) form (a marker file is seen there)
      UM-INITDIR-NOFIT    an initial folder of 300 units whose short form is as long: PASS = "too long
                          name" and nothing runs
      UM-ARGS-CJK         arguments of 12,000 CJK letters (over the old 32,772 bytes): PASS = run whole
      UM-KEEP-SAVE        long arguments, initial folder and icon file: PASS = Save configuration
                          stores them unchanged, no message
      RESCUE-SHORT / RESCUE-LONG  the rescue path "Documents" (Debug seam TC_PROBE_MYDOCS_FILE) with a
                          Documents folder of 200 CJK letters: PASS = the whole folder (before: a root)
      RESCUE-CFG300 (-SAVE)  a configured rescue path of 300 CJK units: PASS = the panel goes there, and
                          Save configuration stores it unchanged
      RESCUE-PAGE-SHOWN / -TYPED  Configuration > Drives: the field shows the 300-unit path whole; a typed
                          path of 400 CJK units is stored whole after OK and the exit
      ARC-COPYSELTO-SHORT / -A250 / -C300 / -EXIST / -KEEP  Archive Update > Copy Selected To (Debug seam
                          TC_PROBE_PICKFOLDER_FILE answers the folder picker): F4 of a.zip\sub\e.txt, the copy
                          edited, the archive left; target folder short / 250 ASCII / 300 CJK units (+ \sub\e.txt
                          over 259 units): PASS = the edited file there (before: "too long name" / "path too
                          long", nothing copied); EXIST: an existing file replaced after Yes; KEEP: No keeps it
      ELB-ARC-259B        Archivers autoconfiguration (685): a folder of 259 UTF-8 bytes typed into the
                          list (F2), Enter, F2 again: PASS = the edit holds it whole, unchanged
      ELB-ARC-CJK259      the same with 259 CJK letters (777 bytes): PASS = stored and shown whole
      ELB-UM-CJK259       Configuration > User Menu: an item renamed to 259 CJK letters: PASS = the
                          registry holds the name whole after the exit
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [string]$SevenZip = 'C:\Program Files\7-Zip\7z.exe',
    [string]$OldExe   # a build before 524 (main): the HAND-OLD* rows run a mixed pair when given
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
if (-not ('Res524' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Res524
{
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    public static long SendR(IntPtr h, uint msg, long w, long l, uint timeout) { IntPtr r; SendMessageTimeoutW(h, msg, (IntPtr)w, (IntPtr)l, 2, timeout, out r); return r.ToInt64(); }
}
'@
}
# the registry check needs Get-FileHash; a Windows PowerShell started from PowerShell 7 can miss it
# (PSModulePath of the parent) - then the same SHA-256 through .NET
if (-not (Get-Command Get-FileHash -ErrorAction SilentlyContinue)) {
    function Get-FileHash([string]$LiteralPath) {
        $s = [IO.File]::OpenRead($LiteralPath)
        try { $h = [Security.Cryptography.SHA256]::Create().ComputeHash($s) } finally { $s.Dispose() }
        return [pscustomobject]@{ Hash = (-join ($h | ForEach-Object { $_.ToString('X2') })) }
    }
}
$Root = $TempRoot + '\tc524'
$ProbeStart = Get-Date
$StartDir = $Root + '\start'
$OutDir = $Root + '\out'
$Key = 'HKCU:\Software\Tandem Commander\Settings'
$UmKey = 'Software\Tandem Commander\Settings\User Menu'
$WmUserConfiguration = 0x8000 + 115
$Unicode = New-Object Text.UnicodeEncoding($false, $false)
$Cjk = [string][char]0x4E2D
$Emoji = [char]::ConvertFromUtf32(0x1F600)
function Letters([string]$kind, [int]$units) {
    switch ($kind) { 'A' { return ('a' * $units) } 'C' { return ($Cjk * $units) } 'E' { return ($Emoji * [int]($units / 2)) } }
}
# a folder of exactly $units UTF-16 units: $Base + components of at most 200 units of $kind
function Deep([string]$Base, [string]$kind, [int]$units) {
    $p = $Base
    while ($p.Length -lt $units) {
        $left = $units - $p.Length - 1
        $n = [Math]::Min(200, $left)
        if (($left - $n) -gt 0 -and ($left - $n) -lt 4) { $n -= 4 }
        if ($kind -eq 'E' -and ($n % 2) -eq 1) { if ($n -gt 1) { $n-- } }
        if ($n -lt 1) { $n = 1 }
        $comp = Letters $kind $n
        if ($comp.Length -eq 0) { $comp = 'x' }
        $p += '\' + $comp
    }
    NewDir $p
    return $p
}
function Reg-Set([string]$sub, [string]$name, $value, [string]$type) {
    $k = $Key + $(if ($sub) { '\' + $sub } else { '' })
    if (-not (Test-Path $k)) { [void](New-Item -Path $k -Force) }
    Set-ItemProperty -Path $k -Name $name -Value $value -Type $type
}
function Reg-Get([string]$sub, [string]$name) {
    $k = $Key + '\' + $sub
    if (-not (Test-Path $k)) { return $null }
    $p = Get-ItemProperty -Path $k -Name $name -ErrorAction SilentlyContinue
    if ($null -eq $p) { return $null }
    return $p.$name
}
function Btn-Of([IntPtr]$Dlg, [int]$CtlId) { $b = @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::GetDlgCtrlID($_) -eq $CtlId }); if ($b.Count) { return $b[0] }; return [IntPtr]::Zero }
function Set-Box([IntPtr]$Dlg, [int]$CtlId, [int]$State) {
    $b = Btn-Of $Dlg $CtlId
    if ($b -eq [IntPtr]::Zero) { return $false }
    [void][Res524]::SendR($b, 0x00F1, $State, 0, 5000)
    return ([Res524]::SendR($b, 0x00F0, 0, 0, 5000) -eq $State)
}
function Hidden([string]$Path) { return (([IO.File]::GetAttributes($LP + $Path) -band [IO.FileAttributes]::Hidden) -ne 0) }
function Start-Args([string[]]$a, [hashtable]$Env, [string]$Program) {
    if (-not $Program) { $Program = $Exe }
    $saved = @{}
    if ($Env) { foreach ($k in $Env.Keys) { $saved[$k] = [Environment]::GetEnvironmentVariable($k); [Environment]::SetEnvironmentVariable($k, $Env[$k]) } }
    try { $p = Start-Process -FilePath $Program -ArgumentList $a -PassThru }
    finally { if ($Env) { foreach ($k in $Env.Keys) { [Environment]::SetEnvironmentVariable($k, $saved[$k]) } } }
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $script:RowId = $p.Id
    $script:StartMsgs = New-Object System.Collections.ArrayList
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) {
        # a message before the main window (a refused command line): record it and answer OK
        foreach ($h in @(Get-Tops $p.Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) })) {
            Start-Sleep -Milliseconds 600
            if (-not [Drv098f]::IsWindow($h)) { continue }
            [void]$script:StartMsgs.Add((WinDesc $h)); Click-Ok $h; Start-Sleep -Milliseconds 400
        }
        Start-Sleep -Milliseconds 100
    }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw ('the program did not show its main window; alive ' + (Test-Alive $p.Id) + '; before it: ' + ($script:StartMsgs -join ' || ')) }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    [void][Drv098f]::Send((Get-Main $p.Id), 0, 0, 0, 20000)
    Start-Sleep -Milliseconds 1500
    return $p.Id
}
function Start-LR([string]$Left, [string]$Right, [hashtable]$Env) {
    return (Start-Args @('-t', 'T524', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $Right), '-p', '1') $Env)
}
function Same-Loc([string]$loc, [string]$want) { return ($loc -ceq $want) -or ($loc -ceq ($want + '\')) }
function Desc-Loc([string]$loc, [string]$want) { return ("{0} units, whole {1}, tail '{2}'" -f $loc.Length, (Same-Loc $loc $want), (Tail $loc 12)) }
function Run-Row([string]$Case, [scriptblock]$Body) {
    if (-not (Want $Case)) { return }
    $before = Reports; $script:RowId = 0
    try { & $Body }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($script:RowId) { End-Row $Case $script:RowId $null $before }; $script:RowId = 0 }
}

# ---- Compare Directories -----------------------------------------------------------------------
function Cmp-Row([string]$kind, [int]$units) {
    $Case = 'CMP-' + $kind + $units
    Run-Row $Case {
        $d = $Root + '\' + $Case
        $t = Get-Date '2024-01-02 03:04:05'
        foreach ($side in @('L', 'R')) {
            $fd = Deep ("$d\$side\D") $kind ($units - 6)
            $fe = Deep ("$d\$side\E") $kind ($units - 6)
            [IO.File]::WriteAllText($LP + "$fd\f.txt", $(if ($side -eq 'L') { 'AAAA' } else { 'BBBB' }))   # same size and time, other content
            [IO.File]::WriteAllText($LP + "$fe\f.txt", 'same')
            [IO.File]::SetLastWriteTime($LP + "$fd\f.txt", $t); [IO.File]::SetLastWriteTime($LP + "$fe\f.txt", $t)
        }
        $deepest = (Deep ("$d\L\D") $kind ($units - 6)) + '\f.txt'
        $id = Start-LR "$d\L" "$d\R"; $script:RowId = $id
        [void](Serve $id 10)
        Key $id 0x24
        $dlg = Open-ByCmd $id 737 10
        if ($dlg -eq [IntPtr]::Zero) { Row $Case 'RUN' 'NOT DRIVEN' 'Compare Directories opened no dialog'; return }
        # by size, time and content, with subdirectories
        $set = @(@(@(197, 1), @(192, 1), @(193, 1), @(194, 0), @(231, 0), @(234, 0), @(195, 1), @(196, 0)) | Where-Object { Set-Box $dlg $_[0] $_[1] }).Count
        Click-Ok $dlg
        $r1 = Serve $id 60 @(1, 6)
        Key $id 0x24
        Start-Sleep -Milliseconds 500
        $known = Get-Tops $id
        Post-Cmd (Get-Main $id) 748
        $dlg2 = Wait-NewWin $id $known 5
        $hid = 'no dialog (nothing selected)'
        if ($dlg2 -ne [IntPtr]::Zero) {
            if ([Drv098f]::Cls($dlg2) -eq '#32770' -and (Btn-Of $dlg2 243) -ne [IntPtr]::Zero) { $hb = Set-Box $dlg2 243 1; Click-Ok $dlg2; $hid = "Hidden set $hb" }
            else { $hid = 'another window: ' + (WinDesc $dlg2); Close-Win $dlg2 }
        }
        $r2 = Serve $id 20 @(1, 6)
        $dH = Hidden "$d\L\D"; $eH = Hidden "$d\L\E"
        $told = (@($r1.Messages) -join ' ') -match 'too long'
        $ok = $dH -and -not $eH -and -not $told
        Row $Case 'RUN' (V $ok) ("D hidden {0}, E hidden {1}; deepest file {2} units / {3} bytes; boxes {4} of 8; {5}; compare: {6}; attributes: {7}" -f $dH, $eH, $deepest.Length, (U8Len $deepest), $set, $hid, (Tail (Msgs $r1) 160), (Tail (Msgs $r2) 80))
    }
}

# an unreadable folder in the compared tree: L\A is denied listing; L\B and R\B differ by content. The
# question offers Skip (OK, answered by Serve) and the rest is compared: B is marked
function Cmp-Skip-Row {
    $Case = 'CMP-SKIP'
    Run-Row $Case {
        $d = $Root + '\' + $Case
        $t = Get-Date '2024-01-02 03:04:05'
        foreach ($side in @('L', 'R')) {
            foreach ($sub in @('A', 'B')) { NewDir "$d\$side\$sub" }
            [IO.File]::WriteAllText($LP + "$d\$side\A\f.txt", 'same'); [IO.File]::SetLastWriteTime($LP + "$d\$side\A\f.txt", $t)
            [IO.File]::WriteAllText($LP + "$d\$side\B\f.txt", $(if ($side -eq 'L') { 'AAAA' } else { 'BBBB' })); [IO.File]::SetLastWriteTime($LP + "$d\$side\B\f.txt", $t)
        }
        $me = [Security.Principal.WindowsIdentity]::GetCurrent().Name
        & icacls.exe "$d\L\A" /deny ($me + ':(RD)') | Out-Null
        try {
            $id = Start-LR "$d\L" "$d\R"; $script:RowId = $id
            [void](Serve $id 10)
            Key $id 0x24
            $dlg = Open-ByCmd $id 737 10
            if ($dlg -eq [IntPtr]::Zero) { Row $Case 'RUN' 'NOT DRIVEN' 'Compare Directories opened no dialog'; return }
            $set = @(@(@(197, 1), @(192, 1), @(193, 1), @(194, 0), @(231, 0), @(234, 0), @(195, 1), @(196, 0)) | Where-Object { Set-Box $dlg $_[0] $_[1] }).Count
            Click-Ok $dlg
            $r1 = Serve $id 60 @(1, 6)
            Key $id 0x24
            Start-Sleep -Milliseconds 500
            $known = Get-Tops $id
            Post-Cmd (Get-Main $id) 748
            $dlg2 = Wait-NewWin $id $known 5
            if ($dlg2 -ne [IntPtr]::Zero) {
                if ([Drv098f]::Cls($dlg2) -eq '#32770' -and (Btn-Of $dlg2 243) -ne [IntPtr]::Zero) { [void](Set-Box $dlg2 243 1); Click-Ok $dlg2 }
                else { Close-Win $dlg2 }
            }
            [void](Serve $id 20 @(1, 6))
            & icacls.exe "$d\L\A" /remove:d $me | Out-Null
            $bH = Hidden "$d\L\B"; $aH = Hidden "$d\L\A"
            $m = (@($r1.Messages) -join ' || ')
            $asked = $m -match 'Skip'
            Row $Case 'RUN' (V ($bH -and $asked)) ("B (differs) hidden {0}; A (unreadable) hidden {1}; boxes {2} of 8; asked with Skip {3}; compare: {4}" -f $bH, $aH, $set, $asked, (Tail $m 220))
        }
        finally { & icacls.exe "$d\L\A" /remove:d $me | Out-Null }
    }
}

# ---- -L and the hand-over ------------------------------------------------------------------------
function Cmdl-Row([string]$kind, [int]$units) {
    $Case = 'CMDL-' + $kind + $units
    Run-Row $Case {
        $f = Deep ($Root + '\' + $Case) $kind $units
        $id = Start-LR $f $StartDir; $script:RowId = $id
        $r = Serve $id 10
        $loc = Get-Loc $id
        $pre = $(if ($script:StartMsgs.Count) { $script:StartMsgs -join ' || ' } else { 'none' })
        Row $Case 'RUN' (V ((Same-Loc $loc $f) -and -not $script:StartMsgs.Count)) ("-l folder {0} units / {1} bytes; panel: {2}; at the start: {3}; windows: {4}" -f $f.Length, (U8Len $f), (Desc-Loc $loc $f), (Tail $pre 120), (Msgs $r))
    }
}
# a running copy ($Receiver) and a second start "-o -l <f>" ($Requester). 'opened': the first copy shows
# $f whole and the second start ends without a window; 'refused': the second start says "too long",
# ends after OK, and the first copy keeps its folder (an older receiver must never get a cut path)
function Hand-Row([string]$Case, [string]$f, [string]$Receiver, [string]$Requester, [string]$Expect = 'opened') {
    if (-not $Receiver) { $Receiver = $Exe }
    if (-not $Requester) { $Requester = $Exe }
    Run-Row $Case {
        $id = Start-Args @('-t', 'T524', '-l', ('"{0}"' -f $StartDir), '-r', ('"{0}"' -f $StartDir), '-p', '1') $null $Receiver; $script:RowId = $id
        [void](Serve $id 5)
        $p2 = Start-Process -FilePath $Requester -ArgumentList @('-o', '-l', ('"{0}"' -f $f)) -PassThru
        [void]$Started.Add($p2.Id); [void]$p2.Handle; $script:Procs[$p2.Id] = $p2
        $msgs2 = New-Object System.Collections.ArrayList
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 20 -and -not $p2.HasExited) {
            foreach ($h in @(Get-Tops $p2.Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) })) {
                Start-Sleep -Milliseconds 600
                if (-not [Drv098f]::IsWindow($h)) { continue }
                [void]$msgs2.Add((WinDesc $h)); Click-Ok $h; Start-Sleep -Milliseconds 400
            }
            Start-Sleep -Milliseconds 150
        }
        $ended = $p2.HasExited
        if (-not $ended) {
            $w = @(Get-Tops $p2.Id | ForEach-Object { WinDesc $_ }); [void]$msgs2.Add('still running: ' + ($w -join ' || '))
            Kill-Mine $p2.Id
        }
        Start-Sleep -Milliseconds 1500
        $r = Serve $id 10
        $loc = Get-Loc $id
        $m2 = $(if ($msgs2.Count) { $msgs2 -join ' || ' } else { 'none' })
        if ($Expect -eq 'refused') { $ok = $ended -and ($m2 -match 'too long') -and (Same-Loc $loc $StartDir) }
        else { $ok = $ended -and $msgs2.Count -eq 0 -and (Same-Loc $loc $f) }
        Row $Case 'RUN' (V $ok) ("expect {0}; handed {1} units / {2} bytes; second start ended {3}, its windows: {4}; first copy's panel: {5}; its windows: {6}" -f $Expect, $f.Length, (U8Len $f), $ended, (Tail $m2 140), (Desc-Loc $loc $f), (Msgs $r))
    }
}

# -c with a configuration file of 300 units (not there): the start takes the name whole as Windows
# opens it (review 1 of 524: no 259-unit limit there) - PASS = one message that names the file and is
# not "too long" (the import cannot open it), never a cut name (main: "too long"; before 524: cut)
function Cfgc-Row {
    $Case = 'CFGC-A300'
    Run-Row $Case {
        $f = (Deep ($Root + '\CFGC') 'A' 290) + '\config.reg'
        $p = Start-Process -FilePath $Exe -ArgumentList @('-c', ('"{0}"' -f $f)) -PassThru
        [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
        $msgs = New-Object System.Collections.ArrayList
        $main = $false
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 20 -and -not $p.HasExited) {
            if ((Get-Main $p.Id) -ne [IntPtr]::Zero) { $main = $true; break }
            foreach ($h in @(Get-Tops $p.Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) })) {
                Start-Sleep -Milliseconds 600
                if (-not [Drv098f]::IsWindow($h)) { continue }
                [void]$msgs.Add((WinDesc $h)); Click-Ok $h; Start-Sleep -Milliseconds 400
            }
            Start-Sleep -Milliseconds 150
        }
        $ended = $p.HasExited
        if (-not $ended) { Kill-Mine $p.Id }
        $m = $(if ($msgs.Count) { $msgs -join ' || ' } else { 'none' })
        $ok = $msgs.Count -ge 1 -and ($m -notmatch 'too long') -and ($m -match 'config\.reg')
        Row $Case 'RUN' (V $ok) ("-c file {0} units; main window {1}; ended {2}; messages {3}: {4}" -f $f.Length, $main, $ended, $msgs.Count, (Tail $m 200))
    }
}

# a relative -c found only in %APPDATA%\Tandem Commander, 110 letters U+0159 (review 2 of 524: the
# APPDATA candidate was MAX_PATH bytes, so the start used the candidate beside the program and could
# not open it). The file names a key outside the program's root: the import refuses it before anything
# reaches the registry. The file (and the folder, when the row made it) is removed afterwards.
function Cfgc-AppData-Row {
    $Case = 'CFGC-APPDATA-R110'
    Run-Row $Case {
        $dir = [Environment]::GetFolderPath('ApplicationData') + '\Tandem Commander'
        $made = -not [IO.Directory]::Exists($dir)
        if ($made) { [void][IO.Directory]::CreateDirectory($dir) }
        $name = ([string][char]0x0159 * 110) + '.reg'
        $f = $dir + '\' + $name
        $bytes = [Text.Encoding]::UTF8.GetByteCount($f)
        try {
            [IO.File]::WriteAllText($LP + $f, "REGEDIT4`r`n`r`n[HKEY_CURRENT_USER\Software\Probe524NotOurs]`r`n`"a`"=`"b`"`r`n", [Text.Encoding]::ASCII)
            $p = Start-Process -FilePath $Exe -ArgumentList @('-c', ('"{0}"' -f $name)) -PassThru
            [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
            $msgs = New-Object System.Collections.ArrayList
            $main = $false
            $sw = [Diagnostics.Stopwatch]::StartNew()
            while ($sw.Elapsed.TotalSeconds -lt 20 -and -not $p.HasExited) {
                if ((Get-Main $p.Id) -ne [IntPtr]::Zero) { $main = $true; break }
                foreach ($h in @(Get-Tops $p.Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) })) {
                    Start-Sleep -Milliseconds 600
                    if (-not [Drv098f]::IsWindow($h)) { continue }
                    [void]$msgs.Add((WinDesc $h)); Click-Ok $h; Start-Sleep -Milliseconds 400
                }
                Start-Sleep -Milliseconds 150
            }
            $ended = $p.HasExited
            if (-not $ended) { Kill-Mine $p.Id }
            $m = $(if ($msgs.Count) { $msgs -join ' || ' } else { 'none' })
            $exeDir = [IO.Path]::GetFileName([IO.Path]::GetDirectoryName($Exe))
            $besideExe = $m.Contains($exeDir)
            # the import's own refusal names the file; an open error (main: an empty name and
            # "Error: (123)", or the candidate beside the program and "(2)") never passes
            $namesIt = $m.Contains($name) -or ($m -match '0159\.reg')
            $openErr = $m -match 'Error: \(\d+\)'
            $ok = $msgs.Count -ge 1 -and -not $besideExe -and $namesIt -and -not $openErr
            Row $Case 'RUN' (V $ok) ("-c relative, file {0} units / {1} bytes in APPDATA; main window {2}; ended {3}; message names the program's folder {4}, names the file {5}, an open error {6}; messages {7}: {8}" -f $f.Length, $bytes, $main, $ended, $besideExe, $namesIt, $openErr, $msgs.Count, (Tail $m 200))
        } finally {
            if ([IO.File]::Exists($LP + $f)) { [IO.File]::Delete($LP + $f) }
            if ($made -and [IO.Directory]::Exists($dir) -and @([IO.Directory]::GetFileSystemEntries($dir)).Count -eq 0) { [IO.Directory]::Delete($dir) }
        }
    }
}

# ---- hot path -------------------------------------------------------------------------------------
function Hot-Row([string]$kind, [int]$units) {
    $Case = 'HOT-' + $kind + $units
    Run-Row $Case {
        $f = Deep ($Root + '\' + $Case) $kind $units
        Reg-Set 'Hot Paths\1' 'Name' 'hot524' String
        Reg-Set 'Hot Paths\1' 'Path' $f String
        Reg-Set 'Hot Paths\1' 'Visible' 1 DWord
        $id = Start-LR $StartDir $StartDir; $script:RowId = $id
        [void](Serve $id 5)
        Post-Cmd (Get-Main $id) 2400   # CM_ACTIVEHOTPATH_MIN + 0
        $r = Serve $id 10
        $loc = Get-Loc $id
        Row $Case 'RUN' (V (Same-Loc $loc $f)) ("hot path {0} units / {1} bytes; panel: {2}; windows: {3}" -f $f.Length, (U8Len $f), (Desc-Loc $loc $f), (Msgs $r))
    }
}

# a long hot path without a name is saved (Save configuration, 687) and read back by a second start:
# PASS = the stored path is the folder whole, the stored name is the path or empty, and the second
# instance goes to the folder
function Hot-Save-Row([string]$kind, [int]$units) {
    $Case = 'HOT-SAVE-' + $kind + $units
    Run-Row $Case {
        $f = Deep ($Root + '\' + $Case) $kind $units
        Reg-Set 'Hot Paths\1' 'Name' '' String
        Reg-Set 'Hot Paths\1' 'Path' $f String
        Reg-Set 'Hot Paths\1' 'Visible' 1 DWord
        $id = Start-LR $StartDir $StartDir; $script:RowId = $id
        [void](Serve $id 5)
        Post-Cmd (Get-Main $id) 687   # CM_SAVECONFIG
        $r1 = Serve $id 10
        $p = Reg-Get 'Hot Paths\1' 'Path'; $n = Reg-Get 'Hot Paths\1' 'Name'
        $okSave = ($p -ceq $f) -and (($null -eq $n) -or ($n -eq '') -or ($n -ceq $f))
        Row $Case 'SAVE' (V $okSave) ("stored path {0} units, whole {1}; stored name {2} units; windows: {3}" -f $(if ($p) { $p.Length } else { 0 }), ($p -ceq $f), $(if ($n) { $n.Length } else { 0 }), (Msgs $r1))
        End-Row $Case $id $null $before; $script:RowId = 0
        $before = Reports
        $id2 = Start-LR $StartDir $StartDir; $script:RowId = $id2
        [void](Serve $id2 5)
        Post-Cmd (Get-Main $id2) 2400   # CM_ACTIVEHOTPATH_MIN + 0
        $r = Serve $id2 10
        $loc = Get-Loc $id2
        Row $Case 'RUN' (V (Same-Loc $loc $f)) ("second start, hot path 1: panel {0}; windows: {1}" -f (Desc-Loc $loc $f), (Msgs $r))
    }
}

# ---- external archiver (7-Zip console program, .arj) ----------------------------------------------
function Set-7zPath([string]$path) {
    foreach ($k in (Get-ChildItem ($Key + '\Configuration\Packers & Unpackers\Predefined Packers') -ErrorAction SilentlyContinue)) {
        if ((Get-ItemProperty -LiteralPath $k.PSPath -Name 'Packer UID' -ErrorAction SilentlyContinue).'Packer UID' -eq 13) {
            Set-ItemProperty -LiteralPath $k.PSPath -Name 'Packer Executable' -Value $path
            return $true
        }
    }
    foreach ($k in (Get-ChildItem ($Key + '\Packers & Unpackers\Predefined Packers') -ErrorAction SilentlyContinue)) {
        if ((Get-ItemProperty -LiteralPath $k.PSPath -Name 'Packer UID' -ErrorAction SilentlyContinue).'Packer UID' -eq 13) {
            Set-ItemProperty -LiteralPath $k.PSPath -Name 'Packer Executable' -Value $path
            return $true
        }
    }
    return $false
}
# a combo box item whose text is like $Like (and not like $NotLike) selected, its dialog told (CBN_SELCHANGE)
function Pick-Combo([IntPtr]$Dlg, [int]$CtlId, [string]$Like, [string]$NotLike = '') {
    $cb = @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId -and [Drv098f]::Cls($_) -eq 'ComboBox' }) | Select-Object -First 1
    if (-not $cb) { return '' }
    $n = [Res524]::SendR($cb, 0x0146, 0, 0, 5000)   # CB_GETCOUNT
    for ($i = 0; $i -lt $n; $i++) {
        $buf = New-Object char[] 1024; $r = [IntPtr]::Zero
        [void][Drv098f]::SendGetText($cb, 0x0148, [IntPtr]$i, $buf, 2, 5000, [ref]$r)   # CB_GETLBTEXT
        $t = (New-Object string($buf, 0, [Math]::Max(0, [int]$r.ToInt64())))
        if ($t -like $Like -and -not ($NotLike -and $t -like $NotLike)) {
            [void][Res524]::SendR($cb, 0x014E, $i, 0, 5000)   # CB_SETCURSEL
            [void][Res524]::SendR($Dlg, 0x0111, ((1 -shl 16) -bor $CtlId), $cb.ToInt64(), 5000)   # WM_COMMAND CBN_SELCHANGE
            return $t
        }
    }
    return ''
}
# the text of a dialog's combo box (with an edit) set as typed
function Set-ComboText([IntPtr]$Dlg, [int]$CtlId, [string]$Text) {
    $cb = Find-Ctl $Dlg $CtlId
    if ($cb -eq [IntPtr]::Zero) { return $false }
    [void][Res524]::SendR($cb, 0x014E, -1, 0, 5000)   # CB_SETCURSEL -1: the typed text counts
    return [Drv098f]::SetText($cb, $Text, 5000)
}
# the RAR packer of the configuration (not installed here) turned into a 7-Zip packer named "7-Zip probe"
function Seed-7zPacker {
    foreach ($base in @(($Key + '\Configuration\Packers & Unpackers\Custom Packers'), ($Key + '\Packers & Unpackers\Custom Packers'))) {
        foreach ($k in (Get-ChildItem $base -ErrorAction SilentlyContinue)) {
            $c = (Get-ItemProperty -LiteralPath $k.PSPath -Name 'Copy Command' -ErrorAction SilentlyContinue).'Copy Command'
            if ($c -eq '$(Rar32bitExecutable)') {
                Set-ItemProperty -LiteralPath $k.PSPath -Name 'Copy Command' -Value '$(SevenZipExecutable)'
                Set-ItemProperty -LiteralPath $k.PSPath -Name 'Copy Arguments' -Value 'a -sccUTF-8 -scsUTF-16LE "$(ArchiveFullName)" @"$(ListUnicodeFullName)"'
                Set-ItemProperty -LiteralPath $k.PSPath -Name 'Title' -Value '7-Zip probe'
                Set-ItemProperty -LiteralPath $k.PSPath -Name 'Ext' -Value '7z'
                Set-ItemProperty -LiteralPath $k.PSPath -Name 'Support Move' -Value 0 -Type DWord
                return $true
            }
        }
    }
    return $false
}
function Arc-Rows {
    if (-not ((Want 'ARC-LIST') -or (Want 'ARC-EXTRACT') -or (Want 'UNPACK-DLG') -or (Want 'PACK-DLG'))) { return }
    if (-not (Test-Path -LiteralPath $SevenZip)) { Row 'ARC' 'SETUP' 'NOT DRIVEN' ('no ' + $SevenZip); return }
    # the configuration must hold the archivers: one start writes the defaults, then the path is set
    $id0 = Start-LR $StartDir $StartDir; Stop-Tc $id0
    $set7 = Set-7zPath $SevenZip
    $src = $Root + '\arcsrc'; NewDir "$src\in"
    [IO.File]::WriteAllText($LP + "$src\in\a.txt", 'A524'); [IO.File]::WriteAllText($LP + "$src\b.txt", 'B524')
    $folder = Deep ($Root + '\ARC') 'C' 300
    $arc = $folder + '\x.arj'
    $tmp7 = $Root + '\x.7z'
    & $SevenZip a $tmp7 "$src\in" "$src\b.txt" | Out-Null
    [IO.File]::Copy($tmp7, $LP + $arc, $true)
    $target = Deep ($Root + '\ARCT') 'C' 300
    if ((Want 'ARC-LIST') -or (Want 'ARC-EXTRACT')) { Run-Row 'ARC-LIST' {
        $id = Start-LR $arc $target; $script:RowId = $id
        $r = Serve $id 30
        $loc = Get-Loc $id
        $inside = $loc.StartsWith($arc)
        Row 'ARC-LIST' 'RUN' (V $inside) ("7-Zip path set {0}; archive {1} units / {2} bytes; panel {3} units, in the archive {4}; windows: {5}" -f $set7, $arc.Length, (U8Len $arc), $loc.Length, $inside, (Tail (Msgs $r) 160))
        if (Want 'ARC-EXTRACT') {
            Post-Cmd (Get-Main $id) 842   # select all
            Start-Sleep -Milliseconds 500
            Post-Cmd (Get-Main $id) 727   # F5
            $r2 = Serve $id 60 @(1, 6)
            $okA = [IO.File]::Exists($LP + "$target\in\a.txt"); $okB = [IO.File]::Exists($LP + "$target\b.txt")
            Row 'ARC-EXTRACT' 'RUN' (V ($okA -and $okB)) ("target {0} units / {1} bytes; in\a.txt {2}, b.txt {3}; windows: {4}" -f $target.Length, (U8Len $target), $okA, $okB, (Tail (Msgs $r2) 200))
        }
    } }
    # review 1 of 524: a target of about 250 bytes - the temporary folder's name passes MAX_PATH bytes
    # (SalGetTempFileName refused it while a 260-byte target worked)
    if (Want 'ARC-EXTRACT-A250') {
        $targetA = Deep ($Root + '\ARTA') 'A' 250
        Run-Row 'ARC-EXTRACT-A250' {
            $id = Start-LR $arc $targetA; $script:RowId = $id
            [void](Serve $id 30)
            Post-Cmd (Get-Main $id) 842   # select all
            Start-Sleep -Milliseconds 500
            Post-Cmd (Get-Main $id) 727   # F5
            $r2 = Serve $id 60 @(1, 6)
            $okA = [IO.File]::Exists($LP + "$targetA\in\a.txt"); $okB = [IO.File]::Exists($LP + "$targetA\b.txt")
            Row 'ARC-EXTRACT-A250' 'RUN' (V ($okA -and $okB)) ("target {0} units / {1} bytes; in\a.txt {2}, b.txt {3}; windows: {4}" -f $targetA.Length, (U8Len $targetA), $okA, $okB, (Tail (Msgs $r2) 200))
        }
    }
    # review 1 of 524: Files > Unpack (851) of x.arj with the 7-Zip unpacker (external) into a target of
    # 300 CJK units typed into the dialog - PASS = the files there (main: "too long", the dialog's
    # MAX_PATH bytes)
    if (Want 'UNPACK-DLG-C300') {
        $targetU = Deep ($Root + '\UNPT') 'C' 300
        Run-Row 'UNPACK-DLG-C300' {
            $id = Start-LR $folder $StartDir; $script:RowId = $id
            [void](Serve $id 5)
            Key $id 0x24; Key $id 0x23; Start-Sleep -Milliseconds 400   # Home, End: x.arj focused
            $dlg = Open-ByCmd $id 851 10
            if ($dlg -eq [IntPtr]::Zero) { throw 'Unpack opened no dialog' }
            $picked = Pick-Combo $dlg 511 '*7-Zip*' '*Plugin*'
            $set = Set-ComboText $dlg 210 $targetU
            Start-Sleep -Milliseconds 300
            Click-Ok $dlg
            $r = Serve $id 60 @(1, 6)
            $okA = [IO.File]::Exists($LP + "$targetU\in\a.txt"); $okB = [IO.File]::Exists($LP + "$targetU\b.txt")
            Row 'UNPACK-DLG-C300' 'RUN' (V ($picked -and $set -and $okA -and $okB)) ("unpacker '{0}'; target {1} units / {2} bytes set {3}; in\a.txt {4}, b.txt {5}; windows: {6}" -f $picked, $targetU.Length, (U8Len $targetU), $set, $okA, $okB, (Tail (Msgs $r) 200))
        }
    }
    # control: a .zip (the ZIP plug-in) keeps the target limit of the plug-in interface - a target of 300
    # CJK units is refused with "too long" in the dialog and nothing is unpacked (both builds)
    if (Want 'UNPACK-DLG-ZIP300') {
        $targetZ = Deep ($Root + '\UNPZ') 'C' 300
        $zdir = $Root + '\unpzip'; NewDir $zdir
        Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
        $zf = $zdir + '\z.zip'
        if (-not [IO.File]::Exists($LP + $zf)) {
            $z = [IO.Compression.ZipFile]::Open($LP + $zf, [IO.Compression.ZipArchiveMode]::Create)
            try { $e = $z.CreateEntry('z.txt'); $w = New-Object IO.StreamWriter($e.Open()); $w.Write('Z524'); $w.Dispose() } finally { $z.Dispose() }
        }
        Run-Row 'UNPACK-DLG-ZIP300' {
            $id = Start-LR $zdir $StartDir; $script:RowId = $id
            [void](Serve $id 5)
            Key $id 0x24; Key $id 0x23; Start-Sleep -Milliseconds 400
            $dlg = Open-ByCmd $id 851 10
            if ($dlg -eq [IntPtr]::Zero) { throw 'Unpack opened no dialog' }
            $picked = Pick-Combo $dlg 511 'ZIP (Plugin)*'
            $set = Set-ComboText $dlg 210 $targetZ
            Start-Sleep -Milliseconds 300
            Click-Ok $dlg
            $r = Serve-Keep $id @($dlg) 8 @(1, 2)
            if ([Drv098f]::IsWindow($dlg)) { Close-Win $dlg }
            [void](Serve $id 5)
            $none = -not [IO.File]::Exists($LP + "$targetZ\z.txt")
            $m = Msgs $r
            Row 'UNPACK-DLG-ZIP300' 'RUN' (V ($picked -and $set -and $none -and ($m -match 'too long'))) ("unpacker '{0}'; target {1} units set {2}; nothing unpacked {3}; windows: {4}" -f $picked, $targetZ.Length, $set, $none, (Tail $m 200))
        }
    }
    # review 1 of 524: Files > Pack (850) of in + b.txt with a 7-Zip packer (external; the RAR packer of
    # the configuration turned into "7-Zip probe") into an archive named in a folder of 300 CJK units -
    # PASS = the archive there and 7-Zip lists both (main: "too long", the dialog's MAX_PATH bytes)
    if (Want 'PACK-DLG-C300') {
        $pfold = Deep ($Root + '\PCKT') 'C' 300
        $parc = $pfold + '\p.7z'
        Run-Row 'PACK-DLG-C300' {
            $id0 = Start-LR $StartDir $StartDir; Stop-Tc $id0
            $seeded = Seed-7zPacker
            $id = Start-LR $src $StartDir; $script:RowId = $id
            [void](Serve $id 5)
            Post-Cmd (Get-Main $id) 842   # select all
            Start-Sleep -Milliseconds 500
            $dlg = Open-ByCmd $id 850 10
            if ($dlg -eq [IntPtr]::Zero) { throw 'Pack opened no dialog' }
            $picked = Pick-Combo $dlg 511 '7-Zip probe*'
            Start-Sleep -Milliseconds 300
            $set = Set-ComboText $dlg 210 $parc
            Start-Sleep -Milliseconds 300
            Click-Ok $dlg
            $r = Serve $id 60 @(1, 6)
            $made = [IO.File]::Exists($LP + $parc)
            $list = ''
            if ($made) { $list = (& $SevenZip l -sccUTF-8 ($parc) 2>&1 | Out-String) }
            $both = ($list -match 'a\.txt') -and ($list -match 'b\.txt')
            Row 'PACK-DLG-C300' 'RUN' (V ($seeded -and $picked -and $set -and $made -and $both)) ("packer seeded {0}, '{1}'; archive {2} units / {3} bytes set {4}; made {5}, holds a.txt and b.txt {6}; windows: {7}" -f $seeded, $picked, $parc.Length, (U8Len $parc), $set, $made, $both, (Tail (Msgs $r) 200))
        }
    }
    # review 3 of 524: Files > Pack with the ZIP plug-in (built for interface 111; since 097 the interface
    # hands an archiver plug-in long archive names) into p.zip in a folder of 150 units (over 259 bytes)
    # - PASS = the archive there and it holds both (main: "too long", the dialog's MAX_PATH bytes)
    if (Want 'PACK-DLG-ZIP150') {
        $zfold = Deep ($Root + '\PCKZ') 'C' 150
        $zarc = $zfold + '\p.zip'
        Run-Row 'PACK-DLG-ZIP150' {
            $id = Start-LR $src $StartDir; $script:RowId = $id
            [void](Serve $id 5)
            Post-Cmd (Get-Main $id) 842   # select all
            Start-Sleep -Milliseconds 500
            $dlg = Open-ByCmd $id 850 10
            if ($dlg -eq [IntPtr]::Zero) { throw 'Pack opened no dialog' }
            $picked = Pick-Combo $dlg 511 'ZIP (Plugin)*'
            Start-Sleep -Milliseconds 300
            $set = Set-ComboText $dlg 210 $zarc
            Start-Sleep -Milliseconds 300
            Click-Ok $dlg
            $r = Serve $id 60 @(1, 6)
            $made = [IO.File]::Exists($LP + $zarc)
            $list = ''
            if ($made) { $list = (& $SevenZip l -sccUTF-8 ($zarc) 2>&1 | Out-String) }
            $both = ($list -match 'a\.txt') -and ($list -match 'b\.txt')
            Row 'PACK-DLG-ZIP150' 'RUN' (V ($picked -and $set -and $made -and $both)) ("packer '{0}'; archive {1} units / {2} bytes set {3}; made {4}, holds a.txt and b.txt {5}; windows: {6}" -f $picked, $zarc.Length, (U8Len $zarc), $set, $made, $both, (Tail (Msgs $r) 200))
        }
    }
}

# ---- User Menu ------------------------------------------------------------------------------------
function Seed-UserMenu([string]$Args1, [string]$InitDir, [int]$Shell = 0, [string]$Icon = '', [string]$Command = 'cmd.exe') {
    [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKeyTree($UmKey, $false)
    $k = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($UmKey + '\1')
    $k.SetValue('Item Name', 'tc524 item', 'String'); $k.SetValue('Command', $Command, 'String')
    $k.SetValue('Arguments', $Args1, 'String'); $k.SetValue('Initial Directory', $InitDir, 'String')
    $k.SetValue('Execute Through Shell', $Shell, 'DWord'); $k.SetValue('Close Shell Window', 1, 'DWord'); $k.SetValue('Open Shell Window', 0, 'DWord')
    $k.SetValue('Icon', $Icon, 'String'); $k.SetValue('Type', 0, 'DWord'); $k.SetValue('Show In Toolbar', 0, 'DWord')
    $k.Close()
}
function Um-Get([string]$name) {
    $k = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($UmKey + '\1')
    if ($null -eq $k) { return $null }
    try { return $k.GetValue($name, $null, 'DoNotExpandEnvironmentNames') } finally { $k.Close() }
}
# a folder longer than 259 units whose short form is as long (8-letter components): Windows cannot
# make it a current folder in any form
function Deep83([string]$Base, [int]$units) {
    $p = $Base
    while ($p.Length -lt $units) { $p += '\aaaaaaaa' }
    [void][IO.Directory]::CreateDirectory($LP + $p)
    return $p
}
function Read-Out([string]$f) {
    if (-not [IO.File]::Exists($LP + $f)) { return $null }
    $b = [IO.File]::ReadAllBytes($LP + $f)
    if ($b.Length -ge 2 -and $b[1] -eq 0) { return $Unicode.GetString($b).TrimEnd("`r", "`n", ' ') }
    return $Utf8.GetString($b).TrimEnd("`r", "`n", ' ')
}
function Wait-Out([string]$f, [double]$Seconds) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds -and -not [IO.File]::Exists($LP + $f)) { Start-Sleep -Milliseconds 250 }
    Start-Sleep -Milliseconds 700
    return (Read-Out $f)
}
function KeyTo([IntPtr]$List, [int]$Vk) { [void][Drv098f]::Send($List, 0x0100, $Vk, 1, 30000); [void][Drv098f]::Send($List, 0x0101, $Vk, 0xC0000001, 30000) }
function Um-Rows {
    $out = $OutDir + '\um.txt'
    Run-Row 'UM-LISTFIRST' {
        $d = Deep ($Root + '\UMS') 'C' 150
        $longName = ($Cjk * 150) + '.txt'
        [IO.File]::WriteAllText($LP + "$d\$longName", 'x'); [IO.File]::WriteAllText($LP + "$d\zz.txt", 'y')
        Seed-UserMenu ('/u /c echo [$(ListOfSelectedFullNames)]>"' + $out + '"') ''
        $id = Start-LR $d $StartDir; $script:RowId = $id
        [void](Serve $id 5)
        $l = Get-LeftList $id
        KeyTo $l 0x24; KeyTo $l 0x28; KeyTo $l 0x2D; KeyTo $l 0x2D   # Home, Down (the long name sorts first), Insert x2
        Start-Sleep -Milliseconds 500
        Post-Cmd (Get-Main $id) 3000
        $r = Serve $id 25
        $got = Wait-Out $out 6
        $want1 = "$d\$longName"; $want2 = "$d\zz.txt"
        $ok = ($null -ne $got) -and $got.Contains($want1) -and $got.Contains($want2) -and -not ((Msgs $r) -match 'too long')
        Row 'UM-LISTFIRST' 'RUN' (V $ok) ("first item {0} units / {1} bytes; out {2}; windows: {3}" -f $want1.Length, (U8Len $want1), $(if ($null -eq $got) { 'missing' } else { '' + $got.Length + ' units' }), (Tail (Msgs $r) 160))
        if ([IO.File]::Exists($LP + $out)) { [IO.File]::Delete($LP + $out) }
    }
    Run-Row 'UM-INITDIR' {
        $init = Deep ($Root + '\UMI') 'C' 230
        Seed-UserMenu ('/u /c cd>"' + $out + '"') $init
        $id = Start-LR $StartDir $StartDir; $script:RowId = $id
        [void](Serve $id 5)
        Post-Cmd (Get-Main $id) 3000
        $r = Serve $id 25
        $got = Wait-Out $out 6
        $ok = ($null -ne $got) -and (Same-Loc $got $init)
        Row 'UM-INITDIR' 'RUN' (V $ok) ("initial folder {0} units / {1} bytes; cmd reports {2}; windows: {3}" -f $init.Length, (U8Len $init), $(if ($null -eq $got) { 'nothing' } else { Desc-Loc $got $init }), (Tail (Msgs $r) 160))
        if ([IO.File]::Exists($LP + $out)) { [IO.File]::Delete($LP + $out) }
    }
    # an initial folder longer than a current folder can be (300 units): the command runs in its short
    # (8.3) form - the same folder (a marker file in it is seen from the reported folder); direct (0) and
    # through the batch file (1)
    foreach ($shell in @(0, 1)) {
        $case = 'UM-INITDIR-SHORT' + $shell
        Run-Row $case {
            $init = Deep ($Root + '\UMS' + $shell) 'C' 300
            [IO.File]::WriteAllText($LP + "$init\m524.mark", 'm')
            Seed-UserMenu ('/u /c cd>"' + $out + '"') $init $shell
            $id = Start-LR $StartDir $StartDir; $script:RowId = $id
            [void](Serve $id 5)
            Post-Cmd (Get-Main $id) 3000
            $r = Serve $id 25
            $got = Wait-Out $out 8
            $ok = ($null -ne $got) -and $got.Length -le 259 -and [IO.File]::Exists($LP + $got.TrimEnd('\') + '\m524.mark')
            Row $case 'RUN' (V $ok) ("initial folder {0} units; cmd reports {1}; marker seen there {2}; windows: {3}" -f $init.Length, $(if ($null -eq $got) { 'nothing' } else { '' + $got.Length + " units '" + (Tail $got 30) + "'" }), $(if ($null -eq $got) { $false } else { [IO.File]::Exists($LP + $got.TrimEnd('\') + '\m524.mark') }), (Tail (Msgs $r) 160))
            if ([IO.File]::Exists($LP + $out)) { [IO.File]::Delete($LP + $out) }
        }
    }
    # an initial folder of 300 units whose short form is as long: "too long name", nothing runs
    Run-Row 'UM-INITDIR-NOFIT' {
        $init = Deep83 ($Root + '\UMN') 300
        Seed-UserMenu ('/u /c cd>"' + $out + '"') $init
        $id = Start-LR $StartDir $StartDir; $script:RowId = $id
        [void](Serve $id 5)
        Post-Cmd (Get-Main $id) 3000
        $r = Serve $id 15
        $got = Wait-Out $out 4
        $ok = ($null -eq $got) -and ((Msgs $r) -match 'too long')
        Row 'UM-INITDIR-NOFIT' 'RUN' (V $ok) ("initial folder {0} units (8.3 components); output {1}; windows: {2}" -f $init.Length, $(if ($null -eq $got) { 'none' } else { $got }), (Tail (Msgs $r) 160))
        if ([IO.File]::Exists($LP + $out)) { [IO.File]::Delete($LP + $out) }
    }
    # arguments of 12,000 CJK letters (36,000+ bytes - over the old 32,772-byte buffer, under the
    # command line's 32,767 units; cmd.exe takes only 8,191, so Windows PowerShell writes them out):
    # loaded and run whole
    Run-Row 'UM-ARGS-CJK' {
        $text = $Cjk * 12000
        $a = "-NoProfile -NonInteractive -Command Set-Content -LiteralPath '" + $out + "' -Encoding UTF8 -Value '" + $text + "'"
        Seed-UserMenu $a '' 0 '' 'powershell.exe'
        $id = Start-LR $StartDir $StartDir; $script:RowId = $id
        [void](Serve $id 5)
        Post-Cmd (Get-Main $id) 3000
        $r = Serve $id 25
        $got = Wait-Out $out 20
        if ($null -ne $got) { $got = $got.TrimStart([char]0xFEFF) }
        # a build that lost the arguments started an interactive PowerShell on the hidden desktop: end it
        foreach ($c in @(Get-CimInstance Win32_Process -Filter ("ParentProcessId=" + $id))) { Stop-Process -Id $c.ProcessId -Force -ErrorAction SilentlyContinue }
        $ok = ($null -ne $got) -and ($got -ceq $text)
        Row 'UM-ARGS-CJK' 'RUN' (V $ok) ("arguments {0} units / {1} bytes; output {2}; windows: {3}" -f $a.Length, (U8Len $a), $(if ($null -eq $got) { 'missing' } else { '' + $got.Length + ' units, equal ' + ($got -ceq $text) }), (Tail (Msgs $r) 160))
        if ([IO.File]::Exists($LP + $out)) { [IO.File]::Delete($LP + $out) }
    }
    # long arguments, initial folder and icon file survive Save configuration (687) unchanged
    Run-Row 'UM-KEEP-SAVE' {
        $dir = Deep ($Root + '\UMK') 'C' 300
        $a = '/c echo ' + ($Cjk * 12000); $icon = "$dir\x.ico,0"
        Seed-UserMenu $a $dir 0 $icon
        # a value the save writes back: proves the menu was saved (an unsaved menu also "keeps" its texts)
        $k1 = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($UmKey + '\1', $true); $k1.DeleteValue('Show In Toolbar'); $k1.Close()
        $id = Start-LR $StartDir $StartDir; $script:RowId = $id
        [void](Serve $id 5)
        Post-Cmd (Get-Main $id) 687   # CM_SAVECONFIG
        $r = Serve $id 10
        $ga = Um-Get 'Arguments'; $gi = Um-Get 'Initial Directory'; $gc = Um-Get 'Icon'; $saved = $null -ne (Um-Get 'Show In Toolbar')
        $ok = $saved -and ($ga -ceq $a) -and ($gi -ceq $dir) -and ($gc -ceq $icon) -and ((Msgs $r) -eq 'no window')
        Row 'UM-KEEP-SAVE' 'SAVE' (V $ok) ("saved {0}; arguments kept {1}, initial folder kept {2} ({3} units), icon kept {4}; windows: {5}" -f $saved, ($ga -ceq $a), ($gi -ceq $dir), $dir.Length, ($gc -ceq $icon), (Tail (Msgs $r) 160))
    }
}

# ---- rescue path ------------------------------------------------------------------------------------
function Rescue-Rows {
    if (-not (Want 'RESCUE')) { return }
    $usedLetters = @([IO.DriveInfo]::GetDrives() | ForEach-Object { $_.Name.Substring(0, 1).ToUpper() })
    $remembered = @(Get-ChildItem 'HKCU:\Network' -ErrorAction SilentlyContinue | ForEach-Object { $_.PSChildName.ToUpper() })
    $letter = @([char[]]'YXWVUTSRQPONMLKJ' | ForEach-Object { [string]$_ } | Where-Object { $usedLetters -notcontains $_ -and $remembered -notcontains $_ } | Select-Object -First 1)
    if (-not $letter.Count) { Row 'RESCUE' 'SUBST' 'FAIL' 'no free drive letter'; return }
    $letter = $letter[0]
    $short = $Root + '\docs_short'; NewDir $short
    $long = $Root + '\' + ($Cjk * 200); NewDir $long
    Reg-Set 'Configuration' 'If Path Is Inaccessible Go To My Docs' 1 DWord
    $subT = $Root + '\substroot'; NewDir $subT
    $me = [Security.Principal.WindowsIdentity]::GetCurrent().Name
    & subst.exe ($letter + ':') $subT | Out-Null
    if ($LASTEXITCODE -ne 0) { Row 'RESCUE' 'SUBST' 'FAIL' 'subst failed'; return }
    $deny = $null
    try {
        $cfgLong = Deep ($Root + '\RCF') 'C' 300
        foreach ($row in @(@{ Case = 'RESCUE-SHORT'; Docs = $short }, @{ Case = 'RESCUE-LONG'; Docs = $long }, @{ Case = 'RESCUE-CFG300'; Docs = $cfgLong; Cfg = $true })) {
            Run-Row $row.Case {
                $docsFile = $Root + '\docs.txt'
                [IO.File]::WriteAllText($docsFile, $(if ($row.Cfg) { $short } else { $row.Docs }), $Utf8)
                # RESCUE-CFG300: a configured rescue path of 300 CJK units (900 bytes), not Documents
                if ($row.Cfg) { Reg-Set 'Configuration' 'If Path Is Inaccessible Go To My Docs' 0 DWord; Reg-Set 'Configuration' 'If Path Is Inaccessible Go To' $row.Docs String }
                $id = Start-LR ($letter + ':\') $StartDir @{ TC_PROBE_MYDOCS_FILE = $docsFile }; $script:RowId = $id
                [void](Serve $id 5)
                & icacls.exe $subT /deny ($me + ':(RD)') | Out-Null; $deny = $subT
                Post-Cmd (Get-Main $id) 724   # CM_LEFTREFRESH
                Start-Sleep -Milliseconds 1500
                $r = Serve $id 10
                & icacls.exe $subT /remove:d $me | Out-Null; $deny = $null
                $loc = Get-Loc $id
                Row $row.Case 'RUN' (V (Same-Loc $loc $row.Docs)) ("rescue path {0} units / {1} bytes; panel: {2}; windows: {3}" -f $row.Docs.Length, (U8Len $row.Docs), (Desc-Loc $loc $row.Docs), (Msgs $r))
                if ($row.Cfg) {
                    Post-Cmd (Get-Main $id) 687   # CM_SAVECONFIG: the configured path is stored back unchanged
                    $r2 = Serve $id 10
                    $kept = Reg-Get 'Configuration' 'If Path Is Inaccessible Go To'
                    $isDocs = Reg-Get 'Configuration' 'If Path Is Inaccessible Go To My Docs'
                    Row ($row.Case + '-SAVE') 'SAVE' (V (($kept -ceq $row.Docs) -and $isDocs -eq 0)) ("stored after Save: {0} units, unchanged {1}; 'My Docs' {2}; windows: {3}" -f "$kept".Length, ($kept -ceq $row.Docs), $isDocs, (Tail (Msgs $r2) 120))
                    Reg-Set 'Configuration' 'If Path Is Inaccessible Go To My Docs' 1 DWord
                }
            }
        }
    }
    finally {
        if ($deny) { & icacls.exe $deny /remove:d $me | Out-Null }
        & subst.exe ($letter + ':') /d | Out-Null
    }
}

# Configuration > Drives: the field shows a configured rescue path of 300 CJK units whole; a typed one
# of 400 units is stored whole (the registry after the exit)
function Rescue-Page-Row {
    $Case = 'RESCUE-PAGE'
    if (-not (Want $Case)) { return }
    $p1 = Deep ($Root + '\RP1') 'C' 300
    $p2 = Deep ($Root + '\RP2') 'C' 400
    $script:RpDrove = $false
    Run-Row $Case {
        Reg-Set 'Configuration' 'If Path Is Inaccessible Go To My Docs' 0 DWord
        Reg-Set 'Configuration' 'If Path Is Inaccessible Go To' $p1 String
        Reg-Set 'Configuration' 'Last Focused Page' 12 DWord
        $id = Start-LR $StartDir $StartDir; $script:RowId = $id
        [void](Serve $id 5)
        $known = Get-Tops $id
        [void][Drv098f]::PostMessageW((Get-Main $id), $WmUserConfiguration, [IntPtr]0, [IntPtr]0)
        $cfg = Wait-NewWin $id $known 15
        if ($cfg -eq [IntPtr]::Zero) { throw 'Configuration opened no window' }
        Start-Sleep -Milliseconds 800
        $ed = @([Drv098f]::Kids($cfg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 488 -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
        if (-not $ed) { Row $Case 'RUN' 'NOT DRIVEN' 'the rescue path field (488) not found'; return }
        $shown = [Drv098f]::GetText($ed, 5000)
        Row ($Case + '-SHOWN') 'RUN' (V ($shown -ceq $p1)) ("configured {0} units / {1} bytes; the field shows {2} units, whole {3}" -f $p1.Length, (U8Len $p1), $shown.Length, ($shown -ceq $p1))
        [void][Drv098f]::SetText($ed, $p2, 5000)   # WM_SETTEXT sends EN_CHANGE: the page takes it as edited
        Start-Sleep -Milliseconds 300
        $okb = Buttons $cfg | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 5 -and [Drv098f]::GetParent($_) -eq $cfg } | Select-Object -First 1
        if ($okb) { Click $okb } else { Click-Ok $cfg }
        Start-Sleep -Milliseconds 700
        $script:RpMsgs = (Msgs (Serve-Keep $id @() 8))
        $script:RpDrove = $true
    }
    if ($script:RpDrove) {
        $kept = Reg-Get 'Configuration' 'If Path Is Inaccessible Go To'
        $isDocs = Reg-Get 'Configuration' 'If Path Is Inaccessible Go To My Docs'
        Row ($Case + '-TYPED') 'SAVED' (V (($kept -ceq $p2) -and $isDocs -eq 0)) ("typed {0} units / {1} bytes; the registry after the exit: {2} units, whole {3}; 'My Docs' {4}; windows: {5}" -f $p2.Length, (U8Len $p2), "$kept".Length, ($kept -ceq $p2), $isDocs, (Tail $script:RpMsgs 160))
    }
}

# ---- the shared in-place list edit ---------------------------------------------------------------------
function Serve-Keep([int]$Id, $Keep = @(), [double]$Seconds = 20, [int[]]$Pick = @(6, 1)) {
    $r = [pscustomobject]@{ Messages = New-Object System.Collections.ArrayList }
    $seen = @{}; $idleSince = $null
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        if (-not (Test-Alive $Id)) { break }
        $wins = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and $Keep -notcontains $_ })
        if (-not $wins.Count) {
            if ($null -eq $idleSince) { $idleSince = $sw.Elapsed.TotalSeconds }
            if ($sw.Elapsed.TotalSeconds - $idleSince -gt 1.5) { break }
            Start-Sleep -Milliseconds 100; continue
        }
        $idleSince = $null
        foreach ($h in $wins) {
            if (-not [Drv098f]::IsWindow($h) -or -not [Drv098f]::IsWindowEnabled($h)) { continue }
            $k = $h.ToInt64()
            if (-not $seen.ContainsKey($k)) { $seen[$k] = $sw.Elapsed.TotalSeconds; continue }
            if ($sw.Elapsed.TotalSeconds - [double]$seen[$k] -lt 0.6) { continue }
            $seen.Remove($k)
            [void]$r.Messages.Add((WinDesc $h))
            $b = $null
            foreach ($want in $Pick) { if (-not $b) { $b = Buttons $h | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $want } | Select-Object -First 1 } }
            if ($b) { Click $b } else { Close-Win $h }
            Start-Sleep -Milliseconds 400
        }
        Start-Sleep -Milliseconds 150
    }
    return $r
}
# ---- Archive Update > Copy Selected To (US6) -----------------------------------------------------
# F4 of a.zip\sub\e.txt, the temporary copy written, the archive left (862); in the Archive Update
# dialog (every item selected) Copy Selected To (2733) with the folder picker answered by the Debug
# seam TC_PROBE_PICKFOLDER_FILE (the picker cannot be driven here). $Old = text of an existing target
# file ('' = none): the replace question is answered Yes, or No with -Keep (the old file must stay)
function Arc-CopySel-Row([string]$Case, [string]$Target, [string]$Old = '', [switch]$Keep) {
    Run-Row $Case {
        Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
        $d = $Root + '\' + $Case; NewDir $d
        $zip = $d + '\a.zip'
        $z = [IO.Compression.ZipFile]::Open($LP + $zip, [IO.Compression.ZipArchiveMode]::Create)
        try { $e = $z.CreateEntry('sub/e.txt'); $w = New-Object IO.StreamWriter($e.Open()); $w.Write('CONTENT'); $w.Dispose() } finally { $z.Dispose() }
        NewDir $Target
        $dest = $Target + '\sub\e.txt'
        if ($Old) { NewDir ($Target + '\sub'); [IO.File]::WriteAllText($LP + $dest, $Old) }
        $seam = $d + '\pick.txt'
        [IO.File]::WriteAllText($LP + $seam, $Target, (New-Object Text.UTF8Encoding($false)))
        $t0 = Get-Date
        $id = Start-LR ($zip + '\sub') $StartDir @{ TC_PROBE_PICKFOLDER_FILE = $seam }; $script:RowId = $id
        Key $id 0x24; Key $id 0x23; Start-Sleep -Milliseconds 500
        # 'delete the temporary folder of a previous instance?' is answered No (4): never the probe's call
        [void](Serve $id 4 @(1, 4))
        Post-Cmd (Get-Main $id) 743   # F4
        $r = Serve $id 15 @(1, 4)
        Start-Sleep -Milliseconds 1500
        $eds = @(Get-Process -ErrorAction SilentlyContinue | Where-Object { @('notepad', 'notepad++', 'wordpad', 'write') -contains $_.ProcessName -and $_.StartTime -ge $t0 })
        foreach ($p in $eds) { try { Stop-Process -Id $p.Id -Force } catch { } }
        Start-Sleep -Milliseconds 800
        $copy = $null
        foreach ($t in @([IO.Directory]::GetDirectories($LP + $TempRoot, 'SAL*.tmp'))) { if ([IO.File]::Exists($t + '\e.txt') -and [IO.File]::GetLastWriteTime($t + '\e.txt') -ge $t0.AddSeconds(-2)) { $copy = $t + '\e.txt' } }
        if (-not $copy) { Row $Case 'RUN' 'NOT DRIVEN' ('F4 left no temporary copy; editors {0}; F4: {1}' -f $eds.Count, (Tail (Msgs $r) 160)); return }
        [IO.File]::WriteAllText($copy, 'EDITED-524', (New-Object Text.ASCIIEncoding))
        [void](Serve $id 4 @(1, 6))
        $cd = Open-ByCmd $id 862
        if ($cd -eq [IntPtr]::Zero) { Row $Case 'RUN' 'NOT DRIVEN' 'Change Directory (862) opened no window'; return }
        [void][Drv098f]::SetText((Find-Ctl $cd 210), $StartDir, 5000)
        Click-Ok $cd
        $upd = [IntPtr]::Zero; $pre = ''
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 20 -and $upd -eq [IntPtr]::Zero) {
            foreach ($h in (Get-Tops $id)) {
                if ([Drv098f]::Cls($h) -eq $MainClass) { continue }
                if (@([Drv098f]::Kids($h) | Where-Object { [Drv098f]::Cls($_) -match 'ListBox' }).Count) { $upd = $h; break }
                # "the archive is about to close" before the update dialog: OK, noted
                if ([Drv098f]::IsWindowEnabled($h) -and @(Buttons $h | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 1 }).Count) {
                    $pre += (WinDesc $h) + ' || '; Start-Sleep -Milliseconds 700; Click-Ok $h; Start-Sleep -Milliseconds 500
                }
            }
            Start-Sleep -Milliseconds 150
        }
        if ($upd -eq [IntPtr]::Zero) { Row $Case 'RUN' 'NOT DRIVEN' ('the Archive Update dialog did not open; before: ' + (Tail $pre 200)); return }
        Start-Sleep -Milliseconds 800
        Post-Cmd $upd 2733   # Copy Selected To (every item is selected)
        $r2 = Serve-Keep $id @($upd) 20 $(if ($Keep) { @(7, 1) } else { @(6, 1) })
        $got = $(if ([IO.File]::Exists($LP + $dest)) { [IO.File]::ReadAllText($LP + $dest) } else { '<none>' })
        $asked = (Msgs $r2) -match 'already exists|overwrite|replace'
        Post-Cmd $upd 2   # Ignore All (the archive is left as it was), its question answered Yes
        $r3 = Serve $id 30 @(6, 1)
        # review 1 of 524: a replace goes through a temporary file beside the target - none is left
        $left = 0
        if ([IO.Directory]::Exists($LP + $Target + '\sub')) { $left = @([IO.Directory]::GetFiles($LP + $Target + '\sub') | Where-Object { [IO.Path]::GetFileName($_) -notlike 'e.txt' }).Count }
        $ok = ($got -ceq $(if ($Keep) { $Old } else { 'EDITED-524' })) -and ((Msgs $r2) -notmatch 'too long') -and ($(if ($Old) { $asked } else { (Msgs $r2) -eq 'no window' })) -and $left -eq 0
        Row $Case 'RUN' (V $ok) ("target folder {0} units / {1} bytes, file {2} units; existing before '{3}'; after: '{4}'; asked {5}; other files beside it {6}; windows: {7}; leaving: {8}" -f $Target.Length, (U8Len $Target), $dest.Length, $Old, (Tail $got 30), $asked, $left, (Tail (Msgs $r2) 220), (Tail (Msgs $r3) 120))
    }
}

function Elb-Edit([IntPtr]$Dlg, [IntPtr]$Lb) {
    return (@([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) -and [Drv098f]::GetParent($_) -eq $Lb }) | Select-Object -First 1)
}
function Elb-Arc-Row([string]$Case, [string]$Text) {
    Run-Row $Case {
        $id = Start-LR $StartDir $StartDir; $script:RowId = $id
        [void](Serve $id 5)
        $ac = Open-ByCmd $id 685 15
        if ($ac -eq [IntPtr]::Zero) { Row $Case 'RUN' 'NOT DRIVEN' 'Archivers autoconfiguration opened no window'; return }
        Start-Sleep -Milliseconds 800
        $known = Get-Tops $id
        $drv = Btn-Of $ac 1020   # Drives...
        if ($drv -eq [IntPtr]::Zero) { Row $Case 'RUN' 'NOT DRIVEN' 'the Drives button (1020) not found'; Close-Win $ac; return }
        Click $drv
        $dlg = Wait-NewWin $id $known 10
        if ($dlg -eq [IntPtr]::Zero) { Row $Case 'RUN' 'NOT DRIVEN' 'Drives... opened no window'; Close-Win $ac; return }
        $lb = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 1023 -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
        if (-not $lb) { Row $Case 'RUN' 'NOT DRIVEN' ('the folder list (1023) not found in ' + (WinDesc $dlg)); Close-Win $dlg; Close-Win $ac; return }
        [void][Drv098f]::Send($lb, 0x0186, 0, 0, 5000)   # LB_SETCURSEL 0
        [void][Drv098f]::Send($lb, 0x0100, 0x71, 0, 5000)  # F2
        Start-Sleep -Milliseconds 400
        $ed = Elb-Edit $dlg $lb
        if (-not $ed) { Row $Case 'RUN' 'NOT DRIVEN' 'F2 opened no in-place edit'; Close-Win $dlg; Close-Win $ac; return }
        [void][Drv098f]::SetText($ed, $Text, 5000)
        [void][Drv098f]::Send($ed, 0x0100, 0x0D, 0, 5000)  # Enter
        Start-Sleep -Milliseconds 500
        $r1 = Serve-Keep $id @($dlg, $ac) 8
        $ed1 = Elb-Edit $dlg $lb
        if ($ed1) { $held = [Drv098f]::GetText($ed1, 5000); [void][Drv098f]::Send($ed1, 0x0100, 0x1B, 0, 5000); Row $Case 'RUN' 'FAIL' ("the first Enter was refused ({0}); the edit held {1} units" -f (Tail (Msgs $r1) 100), $held.Length); Close-Win $dlg; Close-Win $ac; return }
        [void][Drv098f]::Send($lb, 0x0100, 0x71, 0, 5000)  # F2 again
        Start-Sleep -Milliseconds 400
        $ed2 = Elb-Edit $dlg $lb
        $shown = $(if ($ed2) { [Drv098f]::GetText($ed2, 5000) } else { '<no edit>' })
        if ($ed2) { [void][Drv098f]::Send($ed2, 0x0100, 0x0D, 0, 5000); Start-Sleep -Milliseconds 400 }
        $r2 = Serve-Keep $id @($dlg, $ac) 8
        [void][Drv098f]::Send($lb, 0x0100, 0x71, 0, 5000)  # F2 a third time: what Enter stored
        Start-Sleep -Milliseconds 400
        $ed3 = Elb-Edit $dlg $lb
        $stored = $(if ($ed3) { [Drv098f]::GetText($ed3, 5000) } else { '<no edit>' })
        if ($ed3) { [void][Drv098f]::Send($ed3, 0x0100, 0x1B, 0, 5000) }
        Close-Win $dlg; Start-Sleep -Milliseconds 500; Close-Win $ac
        [void](Serve-Keep $id @() 5)
        $ok = ($shown -ceq $Text) -and ($stored -ceq $Text)
        Row $Case 'RUN' (V $ok) ("typed {0} units / {1} bytes; F2 shows {2} units ({3}); after Enter stored {4} units ({5}); windows: {6}" -f $Text.Length, (U8Len $Text), $shown.Length, ($shown -ceq $Text), $stored.Length, ($stored -ceq $Text), (Tail (Msgs $r2) 100))
    }
}
function Elb-Um-Row([string]$Case, [string]$Text) {
    $script:ElbDrove = $false
    Run-Row $Case {
        Seed-UserMenu '' $StartDir   # an empty initial folder is refused at OK ("Empty string is not allowed here.")
        Reg-Set 'Configuration' 'Last Focused Page' 15 DWord
        $id = Start-LR $StartDir $StartDir; $script:RowId = $id
        $known = Get-Tops $id
        [void][Drv098f]::PostMessageW((Get-Main $id), $WmUserConfiguration, [IntPtr]0, [IntPtr]0)
        $cfg = Wait-NewWin $id $known 15
        if ($cfg -eq [IntPtr]::Zero) { throw 'Configuration opened no window' }
        $lb = @([Drv098f]::Kids($cfg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 351 -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
        if (-not $lb) { throw 'the User Menu list (351) not found' }
        [void][Drv098f]::Send($lb, 0x0186, 0, 0, 5000)
        [void][Drv098f]::Send([Drv098f]::GetParent($lb), 0x0111, ((1 -shl 16) -bor 351), $lb.ToInt64(), 5000)
        Start-Sleep -Milliseconds 300
        [void][Drv098f]::Send($lb, 0x0100, 0x71, 0, 5000)
        Start-Sleep -Milliseconds 400
        $ed = Elb-Edit $cfg $lb
        if (-not $ed) { throw 'F2 opened no in-place edit' }
        [void][Drv098f]::SetText($ed, $Text, 5000)
        [void][Drv098f]::Send($ed, 0x0100, 0x0D, 0, 5000)
        Start-Sleep -Milliseconds 600
        $r = Serve-Keep $id @($cfg) 10
        $ed2 = Elb-Edit $cfg $lb
        $script:ElbOpen = [bool]$ed2
        if ($ed2) { [void][Drv098f]::Send($ed2, 0x0100, 0x1B, 0, 5000); Start-Sleep -Milliseconds 300 }
        # F2 again: what the list holds now (Esc closes it unchanged)
        [void][Drv098f]::Send($lb, 0x0100, 0x71, 0, 5000)
        Start-Sleep -Milliseconds 400
        $ed3 = Elb-Edit $cfg $lb
        $script:ElbHeld = $(if ($ed3) { [Drv098f]::GetText($ed3, 5000) } else { '<no edit>' })
        if ($ed3) { [void][Drv098f]::Send($ed3, 0x0100, 0x1B, 0, 5000); Start-Sleep -Milliseconds 300 }
        $okb = Buttons $cfg | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 5 -and [Drv098f]::GetParent($_) -eq $cfg } | Select-Object -First 1
        if ($okb) { Click $okb } else { Click-Ok $cfg }
        Start-Sleep -Milliseconds 700
        $r9 = Serve-Keep $id @() 8
        $script:ElbMsgs = (Msgs $r) + ' / after OK: ' + (Msgs $r9) + '; dialog still open ' + [Drv098f]::IsWindow($cfg) + '; registry before the exit ' + "$(Reg-Get 'User Menu\1' 'Item Name')".Length
        $script:ElbDrove = $true
    }
    if ($script:ElbDrove) {
        $name = Reg-Get 'User Menu\1' 'Item Name'
        Row $Case 'SAVED' (V ($name -ceq $Text)) ("typed {0} units / {1} bytes; edit still open after Enter {2}; the list then held {3} units (whole {4}); the registry after the exit: {5} units, whole {6}; windows: {7}" -f $Text.Length, (U8Len $Text), $script:ElbOpen, $script:ElbHeld.Length, ($script:ElbHeld -ceq $Text), $(if ($null -eq $name) { 0 } else { $name.Length }), ($name -ceq $Text), (Tail $script:ElbMsgs 900))
    }
}

# ---- main -----------------------------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc524_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir $OutDir
    Set-Config
    Out ("pr524_probe (feature 524) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; ACP {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, [Drv098f]::GetACP())
    Out ''
    Cmp-Row 'A' 300
    Cmp-Row 'C' 300
    Cmp-Row 'E' 600
    Cmp-Skip-Row
    Cmdl-Row 'C' 600
    Cmdl-Row 'E' 600
    if (Want 'HAND-SHORT') { Hand-Row 'HAND-SHORT' (Deep ($Root + '\HS') 'A' 40) }
    if (Want 'HAND-C600') { Hand-Row 'HAND-C600' (Deep ($Root + '\HC') 'C' 600) }
    if ($OldExe) {
        $OldExe = (Resolve-Path -LiteralPath $OldExe).Path
        # mixed versions: an older receiver never gets a path it cannot hold; short paths keep working both ways
        if (Want 'HAND-OLDRECV-C600') { Hand-Row 'HAND-OLDRECV-C600' (Deep ($Root + '\HO') 'C' 600) $OldExe $Exe 'refused' }
        if (Want 'HAND-OLDRECV-SHORT') { Hand-Row 'HAND-OLDRECV-SHORT' (Deep ($Root + '\HOS') 'C' 100) $OldExe $Exe }
        if (Want 'HAND-OLDREQ-SHORT') { Hand-Row 'HAND-OLDREQ-SHORT' (Deep ($Root + '\HQS') 'C' 100) $Exe $OldExe }
    }
    if (Want 'CFGC') { Cfgc-Row; Cfgc-AppData-Row }
    Hot-Row 'C' 600
    Hot-Save-Row 'C' 600
    Arc-Rows
    if (Want 'ARC-COPYSELTO-SHORT') { Arc-CopySel-Row 'ARC-COPYSELTO-SHORT' ($Root + '\ACSS') }
    if (Want 'ARC-COPYSELTO-A250') { Arc-CopySel-Row 'ARC-COPYSELTO-A250' (Deep ($Root + '\ACA') 'A' 250) }
    if (Want 'ARC-COPYSELTO-C300') { Arc-CopySel-Row 'ARC-COPYSELTO-C300' (Deep ($Root + '\ACC') 'C' 300) }
    if (Want 'ARC-COPYSELTO-EXIST') { Arc-CopySel-Row 'ARC-COPYSELTO-EXIST' (Deep ($Root + '\ACE') 'C' 300) 'OLD-524' }
    if (Want 'ARC-COPYSELTO-KEEP') { Arc-CopySel-Row 'ARC-COPYSELTO-KEEP' (Deep ($Root + '\ACK') 'C' 300) 'OLD-524' -Keep }
    Um-Rows
    Rescue-Rows
    Rescue-Page-Row
    $b259 = $Root + '\' + ($Cjk * [int][Math]::Floor((250 - (U8Len $Root)) / 3)); $b259 = $b259 + ('a' * (259 - (U8Len $b259)))
    if (Want 'ELB-ARC-259B') { Elb-Arc-Row 'ELB-ARC-259B' $b259 }
    if (Want 'ELB-ARC-CJK259') { Elb-Arc-Row 'ELB-ARC-CJK259' ('C:\' + ($Cjk * 256)) }
    if (Want 'ELB-UM-SHORT') { Elb-Um-Row 'ELB-UM-SHORT' 'tc524 renamed' }   # control: the route itself
    if (Want 'ELB-UM-CJK259') { Elb-Um-Row 'ELB-UM-CJK259' ($Cjk * 259) }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    # a program the probe ended leaves its disk-cache folder; only those made during this probe go
    foreach ($t in @(Get-ChildItem -LiteralPath $TempRoot -Directory -Filter 'SAL*.tmp' -ErrorAction SilentlyContinue | Where-Object { $_.CreationTime -ge $ProbeStart })) {
        try { [IO.Directory]::Delete($LP + $t.FullName, $true) } catch { Out ('Cache folder: ' + $_.Exception.Message) }
    }
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
