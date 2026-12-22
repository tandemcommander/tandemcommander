<#
.SYNOPSIS
    Feature 529: the FTP client downloads into and uploads from local folders longer than 259 bytes, and files of long
    names - a path Windows cannot hold is still refused, never cut.

.DESCRIPTION
    One FTP server on 127.0.0.1 only (ftpmini385.py of feature 385, utf-8) over %TEMP%\tc529\srv. The FTP plug-in runs in
    PASSIVE mode (set in the probe's settings): the program never opens a listening socket, so no firewall prompt
    (rule of this batch). Every row is its own start of the program; <deep> is a local folder of <n> characters
    (C = Chinese letters: 3 bytes each); LONG = 170 Chinese letters + '.txt' (174 UTF-16 units, 514 bytes).
      <A|C><n>
        DOWN    server /dn-<row> holds one.txt, sub/three.txt and LONG; the left panel connects there, Select All,
                Copy into <deep> (the right panel): all three there with their content
        UP      <deep>\up holds new.txt, sub2/four.txt and LONG; Copy to the server's /up-<row>: all three there
        MOVEUP  <deep>\mv holds five.txt and sub3/six.txt; Move to the server's /mv-<row>: there, and gone locally
        LISTEN  the program never had a listening socket
      VIEW      F3 on LONG of the server: the viewer opens (its cache file name is longer than 259 bytes) - out of
                the scope of 529: the core's disk cache refuses it for every plug-in (feature 260); stays FAIL, an Inbox item
      EDGE-FIT  a typed target folder of 32,550 units; a file of a 150-letter name: copied (32,701 units fit)
      EDGE-OVER a typed target folder of 32,700 units; the same file: refused with an error, no file anywhere (its END
                row expects the queue question at exit - the refused item stays in the queue as failed)
      AUTOREN   review 1 of 529: the server's LONG + '.' (a trailing dot: not a valid Windows name), "If Cannot Create
                File" = automatic rename (set in the probe's settings), Copy into a short local folder: the file is there
                as LONG (only the dot dropped) with its content - the core's rule cut it to 256 bytes (85 letters, no
                extension)
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored, verified. Exit code = FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Python = 'python',
    [int]$Port = 2529,
    [int]$CannotCreateFile = 1   # "If Cannot Create File": 1 = automatic rename (AUTOREN), 0 = ask (the default)
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like $_ }).Count -gt 0) }
# a copy of the program that is not this probe's and not a portable edition (which never touches HKCU, feature 428) shares the
# registry key: the probe refuses to start, and a row stops when one appears (checked at every start of the program)
function Foreign {
    return @(Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object {
            $script:Started -notcontains $_.Id -and -not ($_.Path -and [IO.File]::Exists((Join-Path (Split-Path -Parent $_.Path) 'settings\tandemcommander.reg')))
        } | ForEach-Object { '' + $_.Id + ' ' + $_.Path })
}
if ((Foreign).Count) { Write-Output ('REFUSED: tandemcommander.exe already runs: ' + ((Foreign) -join '; ')); exit 99 }
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
. (Join-Path $Here '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
$Root = $TempRoot + '\tc529'
$Srv = $Root + '\srv'
$Long = (-join (1..170 | ForEach-Object { [char](0x4E00 + $_) })) + '.txt'
$script:Listens = 0
function Watch([int]$Id) { $script:Listens += @(Get-NetTCPConnection -State Listen -OwningProcess $Id -ErrorAction SilentlyContinue).Count }

function Start-P([string]$Left, [string]$Right) {
    if ((Foreign).Count) { throw ('another copy of the program started: ' + ((Foreign) -join '; ') + ' - stopped, the key is not restored while it runs') }
    $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'T529', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $Right), '-p', '1') -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    Start-Sleep -Milliseconds 1200
    [void](Serve $p.Id 10)
    return $p.Id
}
function Deep([string]$Base, [int]$Len, [bool]$Cjk) {
    $parts = @(); $left = $Len - $Base.Length - 1; $i = 0
    while ($left -gt 0) { $n = [Math]::Min(200, $left); if ($left - $n -eq 1) { $n-- }; $parts += ([string][char]$(if ($Cjk) { 0x4E00 + $i % 100 } else { 97 + $i % 26 })) * $n; $left -= $n + 1; $i++ }
    return $Base + '\' + ($parts -join '\')
}
function Check-Tgt([string]$Tgt, $Want) {
    if (-not [IO.Directory]::Exists($LP + $Tgt)) { return @($false, 'no folder') }
    $base = $LP + $Tgt + '\'
    $files = @([IO.Directory]::GetFiles($LP + $Tgt, '*', [IO.SearchOption]::AllDirectories) | ForEach-Object { $_.Substring($base.Length).Replace('\', '/') })
    $bad = @($Want.Keys | Where-Object { $files -notcontains $_ -or [IO.File]::ReadAllText($base + $_.Replace('/', '\')) -cne $Want[$_] })
    return @((($files.Count -eq $Want.Count) -and ($bad.Count -eq 0)), ('{0} of {1} files right, {2} there' -f ($Want.Count - $bad.Count), $Want.Count, $files.Count))
}
function Dialogs([int]$Id) { return @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) -and [Drv098f]::IsWindowVisible($_) }) }
function BtnById([IntPtr]$Dlg, [int[]]$Ids) { foreach ($w in $Ids) { $b = Buttons $Dlg | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $w } | Select-Object -First 1; if ($b) { return $b } }; return $null }
function ThreadOf([IntPtr]$H) { [uint32]$procId = 0; return [Drv098f]::GetWindowThreadProcessId($H, [ref]$procId) }
function OpWindows([int]$Id) { $t = ThreadOf (Get-Main $Id); return @(Get-Tops $Id | Where-Object { (ThreadOf $_) -ne $t -and [Drv098f]::IsWindowVisible($_) }) }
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
# the texts of the operation windows (errors of items), then closes them
function Close-Ops([int]$Id) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); $texts = @()
    while ($sw.Elapsed.TotalSeconds -lt 30 -and (Test-Alive $Id)) {
        $w = @(OpWindows $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) })
        if (-not $w.Count) { if (-not @(OpWindows $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' }).Count) { break }; Start-Sleep -Milliseconds 300; continue }
        $h = $w[0]
        $eds = @([Drv098f]::Kids($h) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' } | ForEach-Object { Tail ([Drv098f]::GetText($_, 5000)) 90 } | Where-Object { $_ })
        if ($eds.Count) { $texts += ('[' + [Drv098f]::Txt($h) + '] ' + ($eds -join ' | ')) }
        $yes = BtnById $h @(6)
        if ($yes) { Click $yes } else { Close-Win $h }
        Start-Sleep -Milliseconds 800
    }
    return $(if ($texts.Count) { 'operation: ' + ($texts -join ' || ') } else { 'operation: no error text' })
}
# waits until & $Done says yes, answering the boxes of the main thread with OK / Yes; $Type goes into the first edit
function Wait-Done([int]$Id, [scriptblock]$Done, [double]$Seconds = 30, [string]$Type = $null) {
    $texts = @(); $sw = [Diagnostics.Stopwatch]::StartNew(); $ok = $false; $t = ThreadOf (Get-Main $Id); $typed = $false
    while ($sw.Elapsed.TotalSeconds -lt $Seconds -and (Test-Alive $Id)) {
        Watch $Id
        if (& $Done) { $ok = $true; break }
        foreach ($h in @(Dialogs $Id | Where-Object { (ThreadOf $_) -eq $t })) {
            $b = BtnById $h @(6, 1); if (-not $b) { continue }
            Start-Sleep -Milliseconds 400
            if ($Type -and -not $typed) {
                $ed = @([Drv098f]::Kids($h) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
                if ($ed) { [void][Drv098f]::SetText($ed, $Type, 5000); $typed = $true; $texts += ('typed ' + ([Drv098f]::GetText($ed, 5000)).Length + ' characters') }
            }
            $texts += (Tail (WinDesc $h) 200); Click $b; Start-Sleep -Milliseconds 700; break
        }
        Start-Sleep -Milliseconds 250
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
            $ok = BtnById $h @(6, 1)
            if ($ok) { $notes += ('box: ' + (Tail (WinDesc $h) 250)); Click $ok; $acted = $true; break }
        }
        if ($acted) { $quiet.Restart(); Start-Sleep -Milliseconds 900 } else { Start-Sleep -Milliseconds 250 }
    }
    $loc = (Get-Loc $Id).TrimEnd('/')
    return @{ Ok = $loc.EndsWith(($Addr -replace '^ftp://[^/]*', ''), [StringComparison]::Ordinal); Notes = ($notes -join ', '); Loc = $loc }
}
function Names([string]$Dir) { if (-not [IO.Directory]::Exists($LP + $Dir)) { return 'none' }; return (@([IO.Directory]::GetFileSystemEntries($LP + $Dir) | ForEach-Object { $n = [IO.Path]::GetFileName($_); if ($n -ceq $Long) { 'LONG' } else { $n } } | Sort-Object) -join ',') }

function Run-Row([string]$Kind, [int]$Len) {
    $name = '{0}{1}' -f $Kind, $Len
    if (-not (Want $name)) { return }
    $deep = Deep ($Root + '\' + $name) $Len ($Kind -eq 'C')
    $addr = 'ftp://u:p@127.0.0.1:' + $Port
    $id = 0; $before = Reports; $script:Listens = 0
    try {
        NewDir $deep
        # DOWN
        $sd = $Srv + '\dn-' + $name; NewDir ($sd + '\sub')
        WriteFile ($sd + '\one.txt') 'ONE'; WriteFile ($sd + '\sub\three.txt') 'THREE'; [IO.File]::WriteAllText($LP + $sd + '\' + $Long, 'LONG')
        $id = Start-P $Root $deep
        $c = Connect $id ($addr + '/dn-' + $name)
        if (-not $c.Ok) { Row $name 'DOWN' 'FAIL' ('not connected: ' + $c.Loc + '; ' + $c.Notes); return }
        $want = @{ 'one.txt' = 'ONE'; 'sub/three.txt' = 'THREE'; ($Long) = 'LONG' }
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 400; Post-Cmd (Get-Main $id) 727
        $w = Wait-Done $id { (Check-Tgt $deep $want)[0] }; $r = Check-Tgt $deep $want; $o = Close-Ops $id
        Row $name 'DOWN' (V ($r[0])) ('local folder {0} characters; {1}; {2}; {3}' -f $deep.Length, $r[1], $w.Texts, $o)
        Post-Cmd (Get-Main $id) 844; Start-Sleep -Milliseconds 300

        # UP: the right panel goes to <deep>\up; the left panel to the empty server folder
        $lu = $deep + '\up'; NewDir ($lu + '\sub2'); WriteFile ($lu + '\new.txt') 'NEW'; WriteFile ($lu + '\sub2\four.txt') 'FOUR'; [IO.File]::WriteAllText($LP + $lu + '\' + $Long, 'LLONG')
        $su = $Srv + '\up-' + $name; NewDir $su
        $c = Connect $id ($addr + '/up-' + $name)
        KeyIn $id 0 0x09; [void](Do-ChangeDir $id $lu); [void](Serve $id 8)
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 400; Post-Cmd (Get-Main $id) 727
        $wantU = @{ 'new.txt' = 'NEW'; 'sub2/four.txt' = 'FOUR'; ($Long) = 'LLONG' }
        $w = Wait-Done $id { (Check-Tgt $su $wantU)[0] }; $r = Check-Tgt $su $wantU; $o = Close-Ops $id
        Row $name 'UP' (V ($c.Ok -and $r[0])) ('{0}; {1}; {2}' -f $r[1], $w.Texts, $o)
        Post-Cmd (Get-Main $id) 844; Start-Sleep -Milliseconds 300

        # MOVEUP: <deep>\mv to the server's /mv-<row>
        $lm = $deep + '\mv'; NewDir ($lm + '\sub3'); WriteFile ($lm + '\five.txt') 'FIVE'; WriteFile ($lm + '\sub3\six.txt') 'SIX'
        $sm = $Srv + '\mv-' + $name; NewDir $sm
        KeyIn $id 0 0x09; $c = Connect $id ($addr + '/mv-' + $name)
        KeyIn $id 0 0x09; [void](Do-ChangeDir $id $lm); [void](Serve $id 8)
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 400; Post-Cmd (Get-Main $id) 728
        $wantM = @{ 'five.txt' = 'FIVE'; 'sub3/six.txt' = 'SIX' }
        $w = Wait-Done $id { (Check-Tgt $sm $wantM)[0] -and (Names $lm) -ceq '' }; $r = Check-Tgt $sm $wantM; $o = Close-Ops $id
        $leftL = Names $lm
        Row $name 'MOVEUP' (V ($c.Ok -and $r[0] -and $leftL -ceq '')) ('{0}; left locally: [{1}]; {2}; {3}' -f $r[1], $leftL, $w.Texts, $o)
        Row $name 'LISTEN' (V ($script:Listens -eq 0)) ('listening sockets seen: ' + $script:Listens)
    }
    catch { Row $name 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { [void](Close-Ops $id); $f = Fatal-Win $id; End-Row $name $id $f $before } }
}
function Run-View {
    if (-not (Want 'VIEW')) { return }
    $id = 0; $before = Reports
    try {
        $sv = $Srv + '\view'; NewDir $sv; [IO.File]::WriteAllText($LP + $sv + '\' + $Long, 'VIEWLONG')
        $id = Start-P $Root $Root
        $c = Connect $id ('ftp://u:p@127.0.0.1:' + $Port + '/view')
        KeyIn $id 0 0x23; Start-Sleep -Milliseconds 400
        $v = Which-Viewer $id
        $m = Msgs (Serve $id 8)
        Row 'VIEW' 'RUN' (V ($c.Ok -and $v -notmatch '^<')) ('viewer: ' + (Tail $v 80) + '; then: ' + (Tail $m 300))
    }
    catch { Row 'VIEW' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { [void](Close-Ops $id); End-Row 'VIEW' $id (Fatal-Win $id) $before } }
}
function Run-Autoren {
    if (-not (Want 'AUTOREN')) { return }
    $id = 0; $before = Reports
    try {
        $sa = $Srv + '\autoren'; NewDir $sa; [IO.File]::WriteAllText($LP + $sa + '\' + $Long + '.', 'AUTOREN')
        $tgt = $Root + '\autoren-local'; NewDir $tgt
        $id = Start-P $Root $tgt
        $c = Connect $id ('ftp://u:p@127.0.0.1:' + $Port + '/autoren')
        KeyIn $id 0 0x23; Start-Sleep -Milliseconds 300
        Post-Cmd (Get-Main $id) 727
        $w = Wait-Done $id { @([IO.Directory]::GetFiles($LP + $tgt)).Count -gt 0 } 30
        $o = Close-Ops $id
        $got = @([IO.Directory]::GetFiles($LP + $tgt) | ForEach-Object { [IO.Path]::GetFileName($_) })
        $whole = [IO.File]::Exists($LP + $tgt + '\' + $Long)
        $content = $(if ($whole) { [IO.File]::ReadAllText($LP + $tgt + '\' + $Long) } else { '' })
        $shown = @($got | ForEach-Object { if ($_ -ceq $Long) { 'LONG' } else { '<' + $_.Length + ' characters>' } }) -join ','
        Row 'AUTOREN' 'RUN' (V ($c.Ok -and $whole -and $content -ceq 'AUTOREN' -and $got.Count -eq 1)) ('local files: [{0}]; LONG there with its content: {1}; {2}; {3}' -f $shown, ($whole -and $content -ceq 'AUTOREN'), (Tail $w.Texts 300), (Tail $o 300))
    }
    catch { Row 'AUTOREN' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { [void](Close-Ops $id); End-Row 'AUTOREN' $id (Fatal-Win $id) $before } }
}
# a typed target folder of $Units UTF-16 units (ASCII), a file of a 150-letter name copied there
function Run-Edge([string]$Name, [int]$Units, [bool]$Fits) {
    if (-not (Want $Name)) { return }
    $id = 0; $before = Reports
    try {
        $fn = ('e' * 146) + '.txt'
        $se = $Srv + '\' + $Name; NewDir $se; WriteFile ($se + '\' + $fn) 'EDGE'
        $tgt = Deep ($Root + '\' + $Name) $Units $false; NewDir $tgt
        $id = Start-P $Root $Root
        $c = Connect $id ('ftp://u:p@127.0.0.1:' + $Port + '/' + $Name)
        KeyIn $id 0 0x23; Start-Sleep -Milliseconds 300
        Post-Cmd (Get-Main $id) 727
        $w = Wait-Done $id { [IO.File]::Exists($LP + $tgt + '\' + $fn) } 30 $tgt
        $o = Close-Ops $id
        $there = [IO.File]::Exists($LP + $tgt + '\' + $fn)
        $all = @([IO.Directory]::GetFiles($LP + $Root + '\' + $Name, '*', [IO.SearchOption]::AllDirectories))
        $ok = $(if ($Fits) { $there -and $all.Count -eq 1 -and [IO.File]::ReadAllText($LP + $tgt + '\' + $fn) -ceq 'EDGE' } else { $all.Count -eq 0 -and ($w.Texts + $o) -match 'too long|Error|error' })
        Row $Name 'RUN' (V ($c.Ok -and $ok)) ('target {0} units + 1 + {1} = {2}; copied {3}; files under the fixture {4}; {5}; {6}' -f $tgt.Length, $fn.Length, ($tgt.Length + 1 + $fn.Length), $there, $all.Count, (Tail $w.Texts 300), (Tail $o 300))
    }
    catch { Row $Name 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { [void](Close-Ops $id); if ($Fits) { End-Row $Name $id (Fatal-Win $id) $before } else { End-RowRefused $Name $id (Fatal-Win $id) $before } } }
}

# END row of a refusal row: the refused item stays in the FTP queue as failed (the user can solve it),
# so the plug-in's question "Queue still contains some unfinished FTP operations" at exit is expected
# there; it is answered Yes and named in the row, every other window still fails the row
function End-RowRefused([string]$Case, [int]$Id, [string]$Fatal, $Before) {
    $alive = Test-Alive $Id
    $resp = $false; if ($alive -and -not $Fatal) { $resp = [Drv098f]::Send((Get-Main $Id), 0, 0, 0, 10000) }
    $extra = @(); if ($alive -and -not $Fatal) { $extra = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass } | ForEach-Object { WinDesc $_ }) }
    $ec = '-'
    if ($Fatal -or -not $resp) { if ($alive) { Kill-Mine $Id; $ec = 'ended by the probe' } else { $ec = ExitCodeOf $Id } }
    else {
        [void][Drv098f]::PostMessageW((Get-Main $Id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 30 -and (Test-Alive $Id)) {
            foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' })) { $extra += ('at exit: ' + (WinDesc $h)); $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1; if ($b) { Click $b } }
            Start-Sleep -Milliseconds 200
        }
        if (Test-Alive $Id) {
            # what the program does instead of ending: its windows and whether it uses the processor
            $cpu0 = (Get-Process -Id $Id).TotalProcessorTime.TotalMilliseconds; Start-Sleep -Seconds 2; $cpu1 = (Get-Process -Id $Id).TotalProcessorTime.TotalMilliseconds
            $wins = @(Get-Tops $Id | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { Tail (WinDesc $_) 160 }) -join ' || '
            $cdb = 'C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\cdb.exe'
            if ($env:TC529_HANGSTACKS -and (Test-Path -LiteralPath $cdb)) {   # diagnostics only: the threads' stacks, non-invasive
                & $cdb -pv -p $Id -y ((Split-Path -Parent $Exe) + ';' + (Join-Path (Split-Path -Parent $Exe) 'plugins\ftp')) -c '.reload; ~*kn 40; qd' *> $env:TC529_HANGSTACKS
            }
            $script:HangInfo = ('processor {0} ms in 2 s; threads {1}; visible windows: {2}' -f [Math]::Round($cpu1 - $cpu0), (Get-Process -Id $Id).Threads.Count, $wins)
            Kill-Mine $Id; $ec = 'did not exit in 30 s - ended by the probe (' + $script:HangInfo + ')'
        } else { $ec = ExitCodeOf $Id }
    }
    Start-Sleep -Milliseconds 400
    $rep = Take-Reports $Before
    $queueQ = @($extra | Where-Object { $_ -match 'Queue still contains some unfinished FTP operations' })
    $extra = @($extra | Where-Object { $_ -notmatch 'monitored handles remained opened' -and $_ -notmatch 'Queue still contains some unfinished FTP operations' })
    $ok = (-not $Fatal) -and $resp -and ($extra.Count -eq 0) -and ($rep.Count -eq 0) -and ($ec -eq '0x00000000')
    Row $Case 'END' (V $ok) ("exit {0}; alive {1}; WM_NULL {2}; stray {3}; the refused item's queue question at exit: {4}; new reports {5}{6}" -f $ec, $alive, $resp, $(if ($extra.Count) { '' + $extra.Count + ' (' + ($extra -join ' || ') + ')' } else { '0' }), $queueQ.Count, $rep.Count, $(if ($rep.Count) { ' [' + ($rep -join ' ;; ') + ']' } else { '' }))
}

$backup = Join-Path $env:TEMP 'tc529_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0; $server = $null
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $Srv
    Set-Config
    & reg.exe add "$RegKey\Settings\Plugins Configuration\FTP" /v 'Passive Mode' /t REG_DWORD /d 1 /f | Out-Null
    & reg.exe add "$RegKey\Settings\Plugins Configuration\FTP" /v 'If Cannot Create File' /t REG_DWORD /d $CannotCreateFile /f | Out-Null   # automatic rename (AUTOREN)
    $q = '"{0}"'
    $server = Start-Process $Python -PassThru -WindowStyle Hidden -ArgumentList @('-I', ($q -f (Join-Path $Here '..\..\385-ftp-path-name-rule\probe\ftpmini385.py')), ($q -f ($LP + $Srv)), $Port, ($q -f ($Root + '\ftp.log')), 'utf-8')
    $sw = [Diagnostics.Stopwatch]::StartNew(); $up = $false
    while (-not $up -and $sw.Elapsed.TotalSeconds -lt 20) { try { $cl = New-Object Net.Sockets.TcpClient('127.0.0.1', $Port); $cl.Close(); $up = $true } catch { Start-Sleep -Milliseconds 300 } }
    if (-not $up) { throw 'the test server did not start' }
    Out ("ftp529_probe; {0}; {1}; desktop '{2}'" -f $Exe, (Get-Date -Format 'yyyy-MM-dd HH:mm'), [DeskLib098]::Name())
    Run-Row 'A' 300; Run-Row 'C' 900; Run-Row 'A' 3000
    Run-View
    Run-Autoren
    Run-Edge 'EDGE-FIT' 32550 $true
    Run-Edge 'EDGE-OVER' 32700 $false
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    if ($server -and -not $server.HasExited) { Stop-Process -Id $server.Id -Force; Start-Sleep -Milliseconds 500 }
    if ((Foreign).Count) { Out ('Registry: NOT restored - another copy of the program runs: ' + ((Foreign) -join '; ') + '; the backup stays in ' + $backup) }
    else { $restored = Restore-Reg $backup $existed }
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ("Fixture: could not delete $Root : " + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Fixture removed: {3}; registry restored+identical: {4}" -f $np, $nf, $nn, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
