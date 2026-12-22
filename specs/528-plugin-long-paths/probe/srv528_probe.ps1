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
    [int]$Port = 2528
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

$backup = Join-Path $env:TEMP 'tc528s_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0; $servers = @()
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $Srv
    Set-Config
    & reg.exe add "$RegKey\Settings\Plugins Configuration\FTP" /v 'Passive Mode' /t REG_DWORD /d 1 /f | Out-Null
    $q = '"{0}"'
    $servers += Start-Process $Python -PassThru -WindowStyle Hidden -ArgumentList @(($q -f (Join-Path $Here 'rootsftp528.py')), $Port, ($q -f ($LP + $Srv)), ($q -f ($Root + '\sftp.log')))
    $servers += Start-Process $Python -PassThru -WindowStyle Hidden -ArgumentList @(($q -f (Join-Path $Here '..\..\385-ftp-path-name-rule\probe\ftpmini385.py')), ($q -f ($LP + $Srv)), ($Port + 1), ($q -f ($Root + '\ftp.log')), 'utf-8')
    foreach ($n in 0, 1) {
        $sw = [Diagnostics.Stopwatch]::StartNew(); $up = $false
        while (-not $up -and $sw.Elapsed.TotalSeconds -lt 20) { try { $c = New-Object Net.Sockets.TcpClient('127.0.0.1', ($Port + $n)); $c.Close(); $up = $true } catch { Start-Sleep -Milliseconds 300 } }
        if (-not $up) { throw "test server $n did not start" }
    }
    Out ("srv528_probe; {0}; {1}" -f $Exe, (Get-Date -Format 'yyyy-MM-dd HH:mm'))
    foreach ($k in 'SFTP', 'FTP') { foreach ($n in 600, 3000) { Run-Row $k $n $false }; Run-Row $k 200 $true }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    foreach ($s in $servers) { if ($s -and -not $s.HasExited) { Stop-Process -Id $s.Id -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $c = @{}; foreach ($v in 'PASS', 'FAIL', 'NOT DRIVEN') { $c[$v] = @($script:Rows | Where-Object { $_.Verdict -eq $v }).Count }
    $nf = $c['FAIL']
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}; registry restored+identical: {3}" -f $c['PASS'], $nf, $c['NOT DRIVEN'], $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
