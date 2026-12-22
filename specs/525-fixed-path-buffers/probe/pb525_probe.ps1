<#
.SYNOPSIS
    Feature 525 probe: places of the core that held a user's path in a fixed buffer work with a folder
    of any length Windows opens, and nested folders do not use up the stack.

.DESCRIPTION
    Folders are built to an exact length in UTF-16 units (components of at most 200 letters) with
    ASCII ('a') or CJK (U+4E2D) names, under %TEMP%\tc525. The panel is opened by -l.
      REFRESH-<kind><units>  a file zz.txt is made outside the program while the panel shows the folder;
                          then End (the last item) and Change Attributes (748) Hidden. PASS = zz.txt is
                          hidden (the panel saw it by itself), the older b.txt is not. A700 is the
                          control: the watch worked there before
      CONVERT-C300        Files > Convert (814) of a.txt to CRLF in a folder of 300 CJK units (over 900
                          bytes): PASS = the file has CRLF
      MFL-A<units>        Make File List (811) with the line "$(Drive)$(Path)$(FileName)" into a short file; PASS = the
                          list holds the full name whole
      CHDIR-WRONG<units>  Change Directory to a folder of that length which is not there: PASS = a
                          message, the program lives and shows a folder
      TREE-<depth>        F5 of a tree of that many nested folders with a file in the last one: PASS =
                          the file is copied, the program lives (stack use of the recursion)
      DRIVE-<kind><units> the panel leaves a folder of that length on its drive; Change Directory to
                          "<drive>:sub" (relative to the folder the program remembers for the drive) goes
                          into its "sub"; the configuration keeps the folder; a second start with both
                          panels on another drive goes there again. NOT DRIVEN without a second drive
      LISTNAME-<kind><units>  Make File List into a file in a folder of that length: PASS = the list is
                          written there and a second start offers the same file name
      APPEND-FAIL         Make File List with Append into a file of the user whose next bytes another program
                          has locked (the write fails): PASS = a message, the file is as it was. APPEND-PART: the first line of
                          three is written before, it is cut off again
      PLUGLONG            the stored list of plug-ins gets one more whose path has over 260 bytes; the program
                          saves its configuration: PASS = the path whole in 'DLL Long', a short name in 'DLL', no
                          plug-in lost. With -OldExe also an older version saves it: no plug-in lost
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string]$OldExe,
    [string[]]$Only
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
if (-not ('Res525' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Res525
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
$Root = $TempRoot + '\tc525'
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
    [void][Res525]::SendR($b, 0x00F1, $State, 0, 5000)
    return ([Res525]::SendR($b, 0x00F0, 0, 0, 5000) -eq $State)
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
    return (Start-Args @('-t', 'T525', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $Right), '-p', '1') $Env)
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
# ---- the rows -----------------------------------------------------------------------------------
function Hide-Focused([int]$Id) {   # Change Attributes > Hidden on the focused item
    $known = Get-Tops $Id
    Post-Cmd (Get-Main $Id) 748
    $dlg = Wait-NewWin $Id $known 8
    if ($dlg -eq [IntPtr]::Zero) { return 'no dialog' }
    if ((Btn-Of $dlg 243) -eq [IntPtr]::Zero) { $d = WinDesc $dlg; Close-Win $dlg; return 'another window: ' + $d }
    $hb = Set-Box $dlg 243 1; Click-Ok $dlg
    return "Hidden set $hb; after: " + (Tail (Msgs (Serve $Id 20)) 120)
}
function Refresh-Row([string]$kind, [int]$units) {
    $Case = 'REFRESH-' + $kind + $units
    Run-Row $Case {
        $f = Deep ($Root + '\R' + $kind + $units) $kind $units
        WriteFile "$f\a.txt" 'a'; WriteFile "$f\b.txt" 'b'
        $id = Start-LR $f $StartDir; $script:RowId = $id
        [void](Serve $id 10)
        $loc = Get-Loc $id
        WriteFile "$f\zz.txt" 'new'
        Start-Sleep -Seconds 5
        Key $id 0x23
        $h = Hide-Focused $id
        $z = Hidden "$f\zz.txt"; $b = Hidden "$f\b.txt"
        Row $Case 'RUN' (V ($z -and -not $b)) ("zz.txt hidden {0}, b.txt hidden {1}; panel {2}; {3}" -f $z, $b, (Desc-Loc $loc $f), $h)
    }
}
function Convert-Row([string]$kind, [int]$units) {
    $Case = 'CONVERT-' + $kind + $units
    Run-Row $Case {
        $f = Deep ($Root + '\V' + $kind + $units) $kind $units
        WriteFile "$f\a.txt" "one`ntwo`n"
        $id = Start-LR $f $StartDir; $script:RowId = $id
        [void](Serve $id 10)
        Key $id 0x23
        $dlg = Open-ByCmd $id 814 10
        if ($dlg -eq [IntPtr]::Zero) { Row $Case 'RUN' 'NOT DRIVEN' 'Convert opened no dialog'; return }
        $d = WinDesc $dlg
        Click (Btn-Of $dlg 2494); Start-Sleep -Milliseconds 400   # a real click: the other radio button goes off
        $set = [Res525]::SendR((Btn-Of $dlg 2494), 0x00F0, 0, 0, 5000) -eq 1
        Click-Ok $dlg
        $r = Serve $id 30
        $t = [IO.File]::ReadAllText($LP + "$f\a.txt")
        Row $Case 'RUN' (V ($t -ceq "one`r`ntwo`r`n")) ("content {0} chars '{1}'; CRLF set {2}; {3}; dialog: {4}" -f $t.Length, ($t -replace "`r", '\r' -replace "`n", '\n'), $set, (Tail (Msgs $r) 200), (Tail $d 120))
    }
}
function Mfl-Row([string]$kind, [int]$units) {
    $Case = 'MFL-' + $kind + $units
    Run-Row $Case {
        $f = Deep ($Root + '\M' + $kind + $units) $kind $units
        WriteFile "$f\a.txt" 'a'
        $list = "$OutDir\$Case.txt"
        $id = Start-LR $f $StartDir; $script:RowId = $id
        [void](Serve $id 10)
        Key $id 0x23
        $dlg = Open-ByCmd $id 811 10
        if ($dlg -eq [IntPtr]::Zero) { Row $Case 'RUN' 'NOT DRIVEN' 'Make File List opened no dialog'; return }
        [void][Drv098f]::SetText((Find-Ctl $dlg 2382), '$(Drive)$(Path)$(FileName)$(CRLF)', 5000)
        $b = Btn-Of $dlg 2390; if ($b -ne [IntPtr]::Zero) { Click $b; Start-Sleep -Milliseconds 400 }
        [void][Drv098f]::SetText((Find-Ctl $dlg 2384), $list, 5000)
        Click-Ok $dlg
        $r = Serve $id 20
        $t = '<no file>'; if ([IO.File]::Exists($list)) { $t = [IO.File]::ReadAllText($list) }
        $want = "$f\a.txt"
        Row $Case 'RUN' (V ($t.TrimEnd() -ceq $want)) ("line {0} units of {1}, tail '{2}'; {3}" -f $t.TrimEnd().Length, $want.Length, (Tail $t.TrimEnd() 12), (Tail (Msgs $r) 200))
    }
}
function Wrong-Row([int]$units) {
    $Case = 'CHDIR-WRONG' + $units
    Run-Row $Case {
        $id = Start-LR $StartDir $StartDir; $script:RowId = $id
        [void](Serve $id 10)
        $p = $Root + '\nothere'; while ($p.Length -lt $units) { $p += '\' + ('b' * [Math]::Min(200, $units - $p.Length)) }
        $held = Do-ChangeDir $id $p
        $r = Serve $id 30
        $loc = Get-Loc $id
        Row $Case 'RUN' (V ($r.Messages.Count -gt 0 -and -not $r.Fatal -and -not $r.Died -and $loc -like '?:\*')) ("field held it {0}; message: {1}; panel '{2}'" -f $held, (Tail (Msgs $r) 200), (Tail $loc 40))
    }
}
function Tree-Row([int]$depth) {
    $Case = 'TREE-' + $depth
    Run-Row $Case {
        $s = $Root + '\T' + $depth; $g = $Root + '\G' + $depth
        $rel = 't' + ('\d' * $depth)
        NewDir "$s\$rel"; NewDir $g; WriteFile "$s\$rel\f.txt" 'deep'
        $id = Start-LR $s $g; $script:RowId = $id
        [void](Serve $id 10)
        Key $id 0x23
        $dlg = Open-ByCmd $id 727 10
        if ($dlg -eq [IntPtr]::Zero) { Row $Case 'RUN' 'NOT DRIVEN' 'Copy opened no dialog'; return }
        Click-Ok $dlg
        $r = Serve $id 60
        $ok = [IO.File]::Exists($LP + "$g\$rel\f.txt")
        Row $Case 'RUN' (V ($ok -and -not $r.Died)) ("the deepest file copied {0}; died {1}; {2}" -f $ok, $r.Died, (Tail (Msgs $r) 200))
    }
}

function Drive-Row([string]$kind, [int]$units) {
    $Case = 'DRIVE-' + $kind + $units
    Run-Row $Case {
        $d = $Root.Substring(0, 2)
        $other = @([IO.DriveInfo]::GetDrives() | Where-Object { $_.DriveType -eq 'Fixed' -and $_.IsReady -and $_.Name -notlike ($d + '*') })
        if (-not $other.Count) { Row $Case 'RUN' 'NOT DRIVEN' 'the machine has one drive'; return }
        $o = $other[0].Name
        $f = Deep ($Root + '\D' + $kind + $units) $kind $units
        NewDir "$f\sub"
        $id = Start-LR $f $o; $script:RowId = $id
        [void](Serve $id 10)
        [void](Do-ChangeDir $id $o); [void](Serve $id 10)
        $away = Get-Loc $id
        [void](Do-ChangeDir $id ($d + 'sub')); $r = Serve $id 10
        $loc = Get-Loc $id
        Row $Case 'RUN' (V ($away -like ($o + '*') -and (Same-Loc $loc "$f\sub"))) ("away '{0}'; back: {1}; {2}" -f $away, (Desc-Loc $loc "$f\sub"), (Tail (Msgs $r) 160))
        [void](Do-ChangeDir $id $f); [void](Serve $id 10); [void](Do-ChangeDir $id $o); [void](Serve $id 10)
        Post-Cmd (Get-Main $id) 687; Start-Sleep -Seconds 2; [void](Serve $id 10)
        End-Row $Case $id $null (Reports); $script:RowId = 0
        $short = Reg-Get 'Default Directories' $d.Substring(0, 1); $long = Reg-Get 'Default Directories Long' $d.Substring(0, 1)
        $id = Start-LR $o $o; $script:RowId = $id
        $m = $script:StartMsgs -join ' || '
        [void](Serve $id 10)
        [void](Do-ChangeDir $id ($d + 'sub')); $r = Serve $id 10
        $loc = Get-Loc $id
        Row $Case 'AGAIN' (V ((Same-Loc $loc "$f\sub") -and -not $m)) ("stored: short '{0}', long whole {1}; second start: {2}; {3}; at start: {4}" -f (Tail ([string]$short) 20), ([string]$long -ceq $f), (Desc-Loc $loc "$f\sub"), (Tail (Msgs $r) 160), $m)
    }
}
function ListName-Row([string]$kind, [int]$units) {
    $Case = 'LISTNAME-' + $kind + $units
    Run-Row $Case {
        $f = Deep ($Root + '\L' + $kind + $units) $kind $units
        $list = "$f\list.txt"
        WriteFile "$StartDir\a.txt" 'a'
        $id = Start-LR $StartDir $StartDir; $script:RowId = $id
        [void](Serve $id 10)
        Key $id 0x23
        $dlg = Open-ByCmd $id 811 10
        if ($dlg -eq [IntPtr]::Zero) { Row $Case 'RUN' 'NOT DRIVEN' 'Make File List opened no dialog'; return }
        [void][Drv098f]::SetText((Find-Ctl $dlg 2382), '$(FileName)$(CRLF)', 5000)
        $b = Btn-Of $dlg 2390; if ($b -ne [IntPtr]::Zero) { Click $b; Start-Sleep -Milliseconds 400 }
        [void][Drv098f]::SetText((Find-Ctl $dlg 2384), $list, 5000)
        Click-Ok $dlg
        $r = Serve $id 20
        $t = '<no file>'; if ([IO.File]::Exists($LP + $list)) { $t = [IO.File]::ReadAllText($LP + $list).TrimEnd() }
        Row $Case 'RUN' (V ($t -ceq 'a.txt')) ("list '{0}'; {1}" -f $t, (Tail (Msgs $r) 200))
        if ($t -cne 'a.txt') { return }
        Post-Cmd (Get-Main $id) 687; Start-Sleep -Seconds 2; [void](Serve $id 10)
        End-Row $Case $id $null (Reports); $script:RowId = 0
        $id = Start-LR $StartDir $StartDir; $script:RowId = $id
        [void](Serve $id 10)
        Key $id 0x23
        $dlg = Open-ByCmd $id 811 10
        if ($dlg -eq [IntPtr]::Zero) { Row $Case 'AGAIN' 'NOT DRIVEN' 'Make File List opened no dialog'; return }
        $n = [Drv098f]::GetText((Find-Ctl $dlg 2384), 5000)
        Close-Win $dlg
        Row $Case 'AGAIN' (V ($n -ceq $list)) ("offered {0} units, whole {1}" -f $n.Length, ($n -ceq $list))
    }
}

function Append-Row([string]$Case, [int]$Offset) {
    Run-Row $Case {
        $list = "$OutDir\mine.txt"
        WriteFile "$StartDir\a.txt" 'a'; WriteFile "$StartDir\b.txt" 'b'; WriteFile "$StartDir\c.txt" 'c'; WriteFile $list "my own data`r`n"
        $was = [IO.File]::ReadAllText($list)
        $id = Start-LR $StartDir $StartDir; $script:RowId = $id
        [void](Serve $id 10)
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 500   # all three files
        $dlg = Open-ByCmd $id 811 10
        if ($dlg -eq [IntPtr]::Zero) { Row $Case 'RUN' 'NOT DRIVEN' 'Make File List opened no dialog'; return }
        [void][Drv098f]::SetText((Find-Ctl $dlg 2382), '$(FileName)$(CRLF)', 5000)
        $b = Btn-Of $dlg 2390; if ($b -ne [IntPtr]::Zero) { Click $b; Start-Sleep -Milliseconds 400 }
        [void][Drv098f]::SetText((Find-Ctl $dlg 2384), $list, 5000)
        $set = Set-Box $dlg 2386 1
        $fs = New-Object IO.FileStream($list, [IO.FileMode]::Open, [IO.FileAccess]::Read, ([IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete))
        try {
            $fs.Lock($fs.Length + $Offset, 1000)
            Click-Ok $dlg
            $r = Serve $id 20
        }
        finally { $fs.Dispose() }
        $t = '<no file>'; if ([IO.File]::Exists($list)) { $t = [IO.File]::ReadAllText($list) }
        Row $Case 'RUN' (V ($t -ceq $was -and $r.Messages.Count -gt 0)) ("append set {0}; file {1}; {2}" -f $set, $(if ($t -ceq $was) { 'as it was' } else { $t.TrimEnd() }), (Tail (Msgs $r) 160))
    }
}
function PlugLong-Row {
    $Case = 'PLUGLONG'
    Run-Row $Case {
        $pk = $Key + '\Plugins'
        $n = 0; while (Test-Path ($pk + '\' + ($n + 1))) { $n++ }
        if ($n -eq 0) { Row $Case 'RUN' 'NOT DRIVEN' 'no stored list of plug-ins'; return }
        $new = $pk + '\' + ($n + 1)
        Copy-Item -Path ($pk + '\1') -Destination $new -Recurse
        $long = $Root + '\' + ($Cjk * 100) + '\probe525.spl'
        Set-ItemProperty -Path $new -Name 'DLL' -Value $long -Type String
        Set-ItemProperty -Path $new -Name 'Name' -Value 'Probe 525' -Type String
        Set-ItemProperty -Path $new -Name 'Configuration Key' -Value 'PROBE525' -Type String
        foreach ($e in @(@('RUN', $Exe), @('OLD', $OldExe))) {
            if (-not $e[1]) { continue }
            $id = Start-Args @('-t', 'T525', '-l', ('"{0}"' -f $StartDir), '-r', ('"{0}"' -f $StartDir)) $null $e[1]; $script:RowId = $id
            $m = $script:StartMsgs -join ' || '
            [void](Serve $id 10)
            Post-Cmd (Get-Main $id) 687; Start-Sleep -Seconds 2; [void](Serve $id 10)
            $k = 0; $sh = ''; $lg = ''
            while (Test-Path ($pk + '\' + ($k + 1))) {
                $k++; $q = Get-ItemProperty -Path ($pk + '\' + $k)
                if ($q.Name -eq 'Probe 525') { $sh = $q.DLL; $lg = $q.'DLL Long' }
            }
            $ok = $k -ge ($n + 1) -and $sh -ceq 'probe525.spl' -and ($e[0] -eq 'OLD' -or $lg -ceq $long)
            Row $Case $e[0] (V ($ok -and -not $m)) ("plug-ins {0} of {1}; DLL '{2}'; DLL Long whole {3}; at start: {4}" -f $k, ($n + 1), (Tail ([string]$sh) 30), ($lg -ceq $long), $m)
            End-Row $Case $id $null (Reports); $script:RowId = 0
        }
    }
}

# ---- main -----------------------------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc525_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir $OutDir
    Set-Config
    Out ("pb525_probe (feature 525) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; ACP {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, [Drv098f]::GetACP())
    Out ''
    Refresh-Row 'A' 700
    Refresh-Row 'C' 900
    Refresh-Row 'A' 1200
    Convert-Row 'C' 300
    Mfl-Row 'A' 200
    Mfl-Row 'A' 1200
    Wrong-Row 1200
    Tree-Row 200
    Drive-Row 'C' 120
    Drive-Row 'A' 600
    ListName-Row 'C' 120
    ListName-Row 'A' 600
    Append-Row 'APPEND-FAIL' 0
    Append-Row 'APPEND-PART' 7
    PlugLong-Row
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
