<#
.SYNOPSIS
    Feature 528: a folder of an SFTP or FTP server deeper than 259 bytes is opened, walked, downloaded from and uploaded to.

.DESCRIPTION
    Servers on 127.0.0.1 only (rootsftp528.py; ftpmini385.py of feature 385) over %TEMP%\tc528s\srv, the fixture <deep>/one.txt 'ONE',
    <deep>/two.txt 'TWO', <deep>/sub/three.txt 'THREE'; <deep> is <n> characters long (C = Chinese letters).
      <SFTP|FTP>-<n>[C]
        PATH    the address of <deep> typed into Change Directory: the panel is there, whole
        WALK    Enter on "sub" goes one folder deeper, Backspace comes back to <deep>
        DOWN    Select All, Copy: one.txt, two.txt, sub\three.txt with the right content
        UP      new.txt 'NEW' copied from the other panel into <deep>: it is there, the rest unchanged
        MKDIR   a folder made there is there (a new one for every row)
        DEL     the last file (two.txt) is deleted: exactly it is gone
      BOOK      a bookmark with an initial path of 700 characters survives Save Configuration whole, under its new name only; one of 200
                characters keeps the old name
      TARGET    a file of the SFTP server copied (F5) to a typed disk folder of about 400 characters: it is there. With -Old (the folder of a
                112 build's program, whose sftp.spl and ftp.spl then go into a copy of the program; run with -Only TARGET) by the FTP client:
                as in 112 not copied and no file made at another place
      ENDLESS   an FTP server whose welcome never ends (endless528.py): given up, the program stays usable
        LISTEN  the program never had a listening socket (FTP in passive mode, set in the probe's settings)
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored, verified. Exit code = FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII. Python with paramiko.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Python = 'python',
    [int]$Port = 2528,
    [string]$Old
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like $_ }).Count -gt 0) }
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
. (Join-Path $Here '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
$Root = $TempRoot + '\tc528s'
$Srv = $Root + '\srv'
$script:Listens = 0
function Watch([int]$Id) { $script:Listens += @(Get-NetTCPConnection -State Listen -OwningProcess $Id -ErrorAction SilentlyContinue).Count }

function Start-Srvp([string]$Left, [string]$Right) {
    $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'T528', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $Right), '-p', '1') -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    Start-Sleep -Milliseconds 1200
    $script:OpenMsgs = Msgs (Serve $p.Id 15)
    return $p.Id
}
function Check-Tgt([string]$Tgt, $Want) {
    if (-not [IO.Directory]::Exists($LP + $Tgt)) { return @($false, 'nothing copied') }
    $base = $LP + $Tgt + '\'
    $files = @([IO.Directory]::GetFiles($LP + $Tgt, '*', [IO.SearchOption]::AllDirectories) | ForEach-Object { $_.Substring($base.Length).Replace('\', '/') })
    $bad = @($Want.Keys | Where-Object { $files -notcontains $_ -or [IO.File]::ReadAllText($base + $_.Replace('/', '\')) -cne $Want[$_] })
    return @((($files.Count -eq $Want.Count) -and ($bad.Count -eq 0)), ('{0} of {1} files right' -f ($Want.Count - $bad.Count), $Want.Count))
}
function Dialogs([int]$Id) { return @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) -and [Drv098f]::IsWindowVisible($_) }) }
function BtnById([IntPtr]$Dlg, [int[]]$Ids) { foreach ($w in $Ids) { $b = Buttons $Dlg | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $w } | Select-Object -First 1; if ($b) { return $b } }; return $null }
function Login([IntPtr]$h) {
    $pw = Find-Ctl $h 630
    if ($pw -ne [IntPtr]::Zero) { [void][Drv098f]::SetText($pw, 'tandem123', 5000); Click-Ok $h; return 'password' }
    $once = BtnById $h @(644, 643)
    if ($once) { Click $once; return 'host key' }
    return $null
}
function ThreadOf([IntPtr]$H) { [uint32]$procId = 0; return [Drv098f]::GetWindowThreadProcessId($H, [ref]$procId) }
function OpWindows([int]$Id) {
    $t = ThreadOf (Get-Main $Id)
    return @(Get-Tops $Id | Where-Object { (ThreadOf $_) -ne $t -and [Drv098f]::IsWindowVisible($_) })
}
function Lists([int]$Id) {
    $l = @([Drv098f]::Kids((Get-Main $Id)) | Where-Object { [Drv098f]::Cls($_) -eq 'SalamanderItemsBox' -and [Drv098f]::IsWindowVisible($_) })
    if ($l.Count -lt 2) { throw 'two panel list windows not found' }
    return @($l | Sort-Object { $r = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($_, [ref]$r); $r.Left })
}
function KeyIn([int]$Id, [int]$Side, [int]$Vk) {
    $l = (Lists $Id)[$Side]
    [void][Drv098f]::Send($l, 0x0100, $Vk, 1, 30000)
    [void][Drv098f]::Send($l, 0x0101, $Vk, 0xC0000001, 30000)
}
function Close-Ops([int]$Id) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); $n = 0
    while ($sw.Elapsed.TotalSeconds -lt 30 -and (Test-Alive $Id)) {
        $w = @(OpWindows $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) })
        if (-not $w.Count) { if (-not @(OpWindows $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' }).Count) { break }; Start-Sleep -Milliseconds 300; continue }
        $h = $w[0]
        $yes = BtnById $h @(6)
        if ($yes) { Click $yes } else { Close-Win $h }
        $n++; Start-Sleep -Milliseconds 800
    }
        Out ("{0,-10} (closed {1} operation window(s); left: {2})" -f '', $n, @(OpWindows $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' }).Count)
}
# waits until & $Done says yes (at most $Seconds), answering the boxes of the main thread with OK / Yes
function Wait-Done([int]$Id, [scriptblock]$Done, [double]$Seconds = 25) {
    $texts = @(); $sw = [Diagnostics.Stopwatch]::StartNew(); $ok = $false; $t = ThreadOf (Get-Main $Id)
    while ($sw.Elapsed.TotalSeconds -lt $Seconds -and (Test-Alive $Id)) {
        Watch $Id
        if (& $Done) { $ok = $true; break }
        foreach ($h in @(Dialogs $Id | Where-Object { (ThreadOf $_) -eq $t })) {
            $b = BtnById $h @(6, 1); if (-not $b) { continue }
            Start-Sleep -Milliseconds 400
            $texts += (Tail (WinDesc $h) 200); Click $b; Start-Sleep -Milliseconds 700; break
        }
        Start-Sleep -Milliseconds 200
    }
    Start-Sleep -Milliseconds 700
    return @{ Ok = $ok; Texts = $(if ($texts.Count) { $texts -join ' || ' } else { 'no box' }) }
}
function Connect([int]$Id, [string]$Addr) {
    [void](Do-ChangeDir $Id $Addr); $notes = @()
    $sw = [Diagnostics.Stopwatch]::StartNew(); $quiet = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 45 -and $quiet.Elapsed.TotalSeconds -lt 4) {
        Watch $Id; $acted = $false
        foreach ($h in (Dialogs $Id)) {
            if ([Drv098f]::Txt($h) -eq 'Change Directory') { $notes += 'Change Directory came back'; Close-Win $h; $acted = $true; break }
            $l = Login $h; if ($l) { $notes += $l; $acted = $true; break }
            $ok = BtnById $h @(6, 1)
            if ($ok) { $notes += ('box: ' + (Tail (WinDesc $h) 250)); Click $ok; $acted = $true; break }
        }
        if ($acted) { $quiet.Restart(); Start-Sleep -Milliseconds 900 } else { Start-Sleep -Milliseconds 250 }
    }
    return ($notes -join ', ')
}
function Ends([int]$Id, [string]$Tail_) { $script:Loc = (Get-Loc $Id).TrimEnd('/'); return $script:Loc.EndsWith($Tail_, [StringComparison]::Ordinal) }

function Run-Row([string]$Kind, [int]$Len, [bool]$Cjk) {
    $name = '{0}-{1}{2}' -f $Kind, $Len, $(if ($Cjk) { 'C' } else { '' })
    if (-not (Want $name)) { return }
    $parts = @(); $left = $Len; $i = 0
    while ($left -gt 0) { $n = [Math]::Min(50, $left); if ($left - $n -eq 1) { $n-- }; $parts += ([string][char]$(if ($Cjk) { 0x4E00 + $i % 100 } else { 97 + $i % 26 })) * $n; $left -= $n + 1; $i++ }
    $deep = '/' + $name + '/' + ($parts -join '/'); $sd = $Srv + $deep.Replace('/', '\')
    $dl = $Root + '\dl-' + $name; $ul = $Root + '\ul-' + $name; $id = 0; $before = Reports; $script:Listens = 0
    try {
        foreach ($x in $dl, $ul, ($sd + '\sub')) { NewDir $x }
        WriteFile ($sd + '\one.txt') 'ONE'; WriteFile ($sd + '\two.txt') 'TWO'; WriteFile ($sd + '\sub\three.txt') 'THREE'; WriteFile ($ul + '\new.txt') 'NEW'
        $id = Start-Srvp $ul $dl
        $addr = $(if ($Kind -eq 'SFTP') { 'sftp:tctest@localhost:' + $Port } else { 'ftp://u:p@127.0.0.1:' + ($Port + 1) }) + $deep
        $m = Connect $id $addr
        $there = Ends $id $deep
        Row $name 'PATH' (V $there) (('panel path {0} characters: ' -f $script:Loc.Length) + (Tail $script:Loc 40) + '; ' + $m)
        if (-not $there) { return }
        KeyIn $id 0 0x24; KeyIn $id 0 0x28; KeyIn $id 0 0x0D; Start-Sleep -Milliseconds 1800
        $down = Ends $id ($deep + '/sub'); KeyIn $id 0 0x08; Start-Sleep -Milliseconds 1800; $up = Ends $id $deep
        Row $name 'WALK' (V ($down -and $up)) ("in sub {0}, back {1}" -f $down, $up)

        $want = @{ 'one.txt' = 'ONE'; 'two.txt' = 'TWO'; 'sub/three.txt' = 'THREE' }
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 400; Post-Cmd (Get-Main $id) 727
        $w = Wait-Done $id { (Check-Tgt $dl $want)[0] }; $c = Check-Tgt $dl $want
        Row $name 'DOWN' (V ($c[0])) ($c[1] + '; ' + $w.Texts)
        Close-Ops $id
        Post-Cmd (Get-Main $id) 844; Start-Sleep -Milliseconds 300

        $nd = $sd + '\made528'
        $dlg = Open-ByCmd $id 730
        $ed = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
        $w = @{ Ok = $false; Texts = 'no edit' }
        if ($ed) { [void][Drv098f]::SetText($ed, 'made528', 5000); Click-Ok $dlg; $w = Wait-Done $id { [IO.Directory]::Exists($LP + $nd) } }
        Row $name 'MKDIR' (V $w.Ok) $w.Texts

        KeyIn $id 0 0x23; Start-Sleep -Milliseconds 300
        Post-Cmd (Get-Main $id) 729
        $w = Wait-Done $id { -not [IO.File]::Exists($LP + $sd + '\two.txt') }
        $rest = @([IO.Directory]::GetFileSystemEntries($LP + $sd) | ForEach-Object { [IO.Path]::GetFileName($_) } | Sort-Object) -join ','
        Row $name 'DEL' (V ($rest -ceq 'made528,one.txt,sub')) ('left: ' + $rest + '; ' + $w.Texts)
        Close-Ops $id

        [void](Do-ChangeDir $id $ul)
        $m = Msgs (Serve $id 10)
        KeyIn $id 0 0x09; $m2 = Connect $id $addr; $there = Ends $id $deep
        KeyIn $id 1 0x09; Start-Sleep -Milliseconds 600
        KeyIn $id 0 0x23
        Post-Cmd (Get-Main $id) 727
        $w = Wait-Done $id { try { [IO.File]::Exists($LP + $sd + '\new.txt') -and [IO.File]::ReadAllText($LP + $sd + '\new.txt') -ceq 'NEW' } catch { $false } }
        $rest = @([IO.Directory]::GetFileSystemEntries($LP + $sd) | ForEach-Object { [IO.Path]::GetFileName($_) } | Sort-Object) -join ','
        Row $name 'UP' (V ($there -and $w.Ok -and $rest -ceq 'made528,new.txt,one.txt,sub')) ('there: ' + $rest + '; ' + $w.Texts + '; ' + $m2)
        Close-Ops $id
        Row $name 'LISTEN' (V ($script:Listens -eq 0)) ('listening sockets seen: ' + $script:Listens)
    }
    catch { Row $name 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { Close-Ops $id; $f = Fatal-Win $id; End-Row $name $id $f $before } }
}

function Run-Book {
    if (-not (Want 'BOOK')) { return }
    $bk = "$RegKey\Settings\Plugins Configuration\FTP\Bookmarks"; $id = 0; $before = Reports; $ps = $bk.Replace('HKCU\', 'HKCU:\')
    try {
        $n = 1; while (Test-Path -LiteralPath "$ps\$n") { $n++ }
        $long = '/' + ('p' * 200) + '/' + ('q' * 200) + '/' + ('r' * 297); $short = '/' + ('s' * 199)
        foreach ($x in @($n, 'tc528 long', 'Initial Path Long', $long), @(($n + 1), 'tc528 short', 'Initial Path', $short)) {
            foreach ($v in @('Name', $x[1]), @('Address', '127.0.0.1'), @($x[2], $x[3])) { & reg.exe add "$bk\$($x[0])" /v $v[0] /t REG_SZ /d $v[1] /f | Out-Null }
        }
        NewDir ($Srv + '\book'); $id = Start-Srvp $Root $Root
        $m = Connect $id ('ftp://u:p@127.0.0.1:' + ($Port + 1) + '/book')   # loads the plug-in
        foreach ($k in $n, ($n + 1)) { Set-ItemProperty -LiteralPath "$ps\$k" -Name 'Name' -Value 'overwritten' }   # a save that did not run is seen
        Post-Cmd (Get-Main $id) 687; $m += '; ' + (Msgs (Serve $id 20)); Start-Sleep -Milliseconds 1500
        $found = @(Get-ChildItem -LiteralPath $ps | ForEach-Object { Get-ItemProperty -LiteralPath $_.PSPath } | Where-Object { $_.Name -like 'tc528*' })
        $l = $found | Where-Object { $_.Name -eq 'tc528 long' }; $sh = $found | Where-Object { $_.Name -eq 'tc528 short' }
        $ok = $l.'Initial Path Long' -ceq $long -and $null -eq $l.'Initial Path' -and $sh.'Initial Path' -ceq $short -and $null -eq $sh.'Initial Path Long'
        Row 'BOOK' 'SAVE' (V $ok) ("saved {0} bookmark(s) of the probe; long: {1} characters, old name {2}; short: {3}, new name {4}; {5}" -f $found.Count, ([string]$l.'Initial Path Long').Length, ([string]$l.'Initial Path').Length, ([string]$sh.'Initial Path').Length, ([string]$sh.'Initial Path Long').Length, (Tail $m 160))
    }
    catch { Row 'BOOK' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'BOOK' $id (Fatal-Win $id) $before } }
}
function Run-Target {
    if (-not (Want 'TARGET')) { return }
    $id = 0; $before = Reports; $t = $Root + '\tgt\' + ('t' * 170) + '\' + ('u' * 170); $texts = @(); $typed = $false
    try {
        NewDir $t; NewDir ($Srv + '\one'); WriteFile ($Srv + '\one\a.txt') 'A'
        $id = Start-Srvp $Root $Root
        # the SFTP client of 112 takes the text of the dialog itself; the program judges the target of the FTP client
        $m = Connect $id $(if ($Old) { 'ftp://u:p@127.0.0.1:' + ($Port + 1) + '/one' } else { 'sftp:tctest@localhost:' + $Port + '/one' })
        KeyIn $id 0 0x23
        Post-Cmd (Get-Main $id) 727
        $sw = [Diagnostics.Stopwatch]::StartNew(); $last = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 40 -and $last.Elapsed.TotalSeconds -lt 4) {
            foreach ($h in (Dialogs $id)) {
                $ids = @(Buttons $h | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) }); if (-not $ids.Count -or ($ids.Count -eq 1 -and $ids[0] -eq 2)) { continue }
                Start-Sleep -Milliseconds 400; $last.Restart()
                $ed = @([Drv098f]::Kids($h) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
                if ($ed -and -not $typed) { $typed = $true; [void][Drv098f]::SetText($ed, $t, 5000); Click-Ok $h; break }
                if ($ed) { $texts += 'the dialog came back'; Close-Win $h; break }
                $texts += (Tail (WinDesc $h) 200); $b = BtnById $h @(1, 6); if ($b) { Click $b } else { Close-Win $h }; break
            }
            Start-Sleep -Milliseconds 300
        }
        $there = [IO.File]::Exists($LP + $t + '\a.txt'); $told = [bool](@($texts | Where-Object { $_ -match 'too long' }).Count)
        # -Old: measured with the whole 112 program - its FTP client starts the operation and the file ends as an error; no file at
        # another (cut) place is what matters
        $else = @([IO.Directory]::GetFiles($LP + $Root + '\tgt', '*', [IO.SearchOption]::AllDirectories) | Where-Object { $_ -ne ($LP + $t + '\a.txt') }).Count
        $ok = $typed -and -not $else -and $(if ($Old) { -not $there } else { $there -and -not $texts.Count })
        Row 'TARGET' 'RUN' (V $ok) ("target {0} characters; typed {1}; copied {2}; files elsewhere {6}; told too long {3}; {4}; {5}" -f $t.Length, $typed, $there, $told, ($texts -join ' || '), $m, $else)
        if ($Old) { Stop-Process -Id $id -Force; $id = 0 }   # its operation window would ask at the exit
    }
    catch { Row 'TARGET' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'TARGET' $id (Fatal-Win $id) $before } }
}
function Run-Endless {
    if (-not (Want 'ENDLESS')) { return }
    $id = 0; $before = Reports
    try {
        $id = Start-Srvp $Root $Root; $p = Get-Process -Id $id; $m0 = $p.PrivateMemorySize64
        $sw = [Diagnostics.Stopwatch]::StartNew(); $peak = 0; $texts = @()
        [void](Do-ChangeDir $id ('ftp://u:p@127.0.0.1:' + ($Port + 2) + '/x'))
        while ($sw.Elapsed.TotalSeconds -lt 90) {
            $p.Refresh(); $peak = [Math]::Max($peak, $p.PrivateMemorySize64 - $m0)
            $b = $null
            foreach ($h in (Dialogs $id)) {
                if ([Drv098f]::Txt($h) -eq 'Change Directory') { $texts += ('back in Change Directory after {0:0} s' -f $sw.Elapsed.TotalSeconds); Close-Win $h; $b = $h; break }
                $b = BtnById $h @(1, 2); if ($b -and @(Buttons $h).Count) { $texts += ('{0:0} s: ' -f $sw.Elapsed.TotalSeconds) + (Tail (WinDesc $h) 160); Click $b; break }
            }
            if ($texts.Count -and -not $b) { break }
            Start-Sleep -Milliseconds 500
        }
        $alive = [Drv098f]::Send((Get-Main $id), 0, 0, 0, 10000)
        Row 'ENDLESS' 'RUN' (V ($alive -and $texts.Count -and $sw.Elapsed.TotalSeconds -lt 90 -and $peak -lt 8MB -and ($texts -match 'timed out'))) ("memory +{0} MB at most, answered {1}; {2}" -f [int]($peak / 1MB), $alive, ($texts -join ' || '))
    }
    catch { Row 'ENDLESS' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'ENDLESS' $id (Fatal-Win $id) $before } }
}

$backup = Join-Path $env:TEMP 'tc528s_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0; $servers = @()
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $Srv
    Set-Config
    if ($Old) {
        $tree = $TempRoot + '\tc528old'
        & robocopy.exe (Split-Path -Parent $Exe) $tree /MIR /XD Intermediate saltests /XF *.pdb *.ilk *.lib *.exp /NFL /NDL /NJH /NJS /NP | Out-Null
        foreach ($n in 'sftp', 'ftp') { Copy-Item -LiteralPath ($Old + "\plugins\$n\$n.spl") -Destination ($tree + "\plugins\$n\$n.spl") -Force }
        $script:Exe = $tree + '\tandemcommander.exe'
    }
    & reg.exe add "$RegKey\Settings\Plugins Configuration\FTP" /v 'Passive Mode' /t REG_DWORD /d 1 /f | Out-Null
    # ENDLESS: one attempt of 10 s (as delivered 61 attempts of 30 s, a window with their count)
    & reg.exe add "$RegKey\Settings\Plugins Configuration\FTP" /v 'Server Replies Timeout' /t REG_DWORD /d 10 /f | Out-Null
    & reg.exe add "$RegKey\Settings\Plugins Configuration\FTP" /v 'Connect Attempts' /t REG_DWORD /d 0 /f | Out-Null
    $q = '"{0}"'
    $servers += Start-Process $Python -PassThru -WindowStyle Hidden -ArgumentList @(($q -f (Join-Path $Here 'rootsftp528.py')), $Port, ($q -f ($LP + $Srv)), ($q -f ($Root + '\sftp.log')))
    $servers += Start-Process $Python -PassThru -WindowStyle Hidden -ArgumentList @(($q -f (Join-Path $Here '..\..\385-ftp-path-name-rule\probe\ftpmini385.py')), ($q -f ($LP + $Srv)), ($Port + 1), ($q -f ($Root + '\ftp.log')), 'utf-8')
    $servers += Start-Process $Python -PassThru -WindowStyle Hidden -ArgumentList @(($q -f (Join-Path $Here 'endless528.py')), ($Port + 2))
    foreach ($n in 0, 1, 2) {
        $sw = [Diagnostics.Stopwatch]::StartNew(); $up = $false
        while (-not $up -and $sw.Elapsed.TotalSeconds -lt 20) { try { $c = New-Object Net.Sockets.TcpClient('127.0.0.1', ($Port + $n)); $c.Close(); $up = $true } catch { Start-Sleep -Milliseconds 300 } }
        if (-not $up) { throw "test server $n did not start" }
    }
    Out ("srv528_probe; {0}; {1}" -f $Exe, (Get-Date -Format 'yyyy-MM-dd HH:mm'))
    foreach ($k in 'SFTP', 'FTP') { foreach ($n in 600, 3000) { Run-Row $k $n $false }; Run-Row $k 200 $true }
    Run-Book; Run-Target; Run-Endless
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    foreach ($s in $servers) { if ($s -and -not $s.HasExited) { Stop-Process -Id $s.Id -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    if ($Old) { Remove-Item -LiteralPath ($TempRoot + '\tc528old') -Recurse -Force -ErrorAction SilentlyContinue }
    $c = @{}; foreach ($v in 'PASS', 'FAIL', 'NOT DRIVEN') { $c[$v] = @($script:Rows | Where-Object { $_.Verdict -eq $v }).Count }
    $nf = $c['FAIL']
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}; registry restored+identical: {3}" -f $c['PASS'], $nf, $c['NOT DRIVEN'], $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
