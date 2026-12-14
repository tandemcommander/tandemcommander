<#
.SYNOPSIS
    Feature 477: SFTP - viewing (F3) a file whose name holds backslashes and '..' never writes
    outside the disk cache.

.DESCRIPTION
    Runs on the hidden desktop (tools\run_on_hidden_desktop.ps1). The server is dotsftp.py (next to
    this file; Python with paramiko) on 127.0.0.1:$Port: a virtual, read-only file system whose
    listings hold names that are legal on a POSIX server (only '/' is reserved there) but climb
    out of a Windows folder: 'x\..\..\tc477\escaped.txt'. The disk cache lives in %TEMP%\SALnnnn.tmp\,
    so such a name points into %TEMP%\tc477 - the probe's own fixture folder, removed at the end.

    Every row is its own start of the program: the left panel connects by a typed address, the
    focus goes Home + Down n, F3 (command 742) runs; every new window is recorded (a viewer is
    closed, a message box answered OK); then the program is closed, which releases the cache.

    Rows:
      CTL     /ctl/ok.txt: an ordinary file - PASS = the viewer opens, nothing written in tc477
      ESC     /esc/'x\..\..\tc477\escaped.txt' - PASS = a viewer opens the cleaned copy in the cache AND %TEMP%\tc477\escaped.txt never appears (FAIL
              before 477: the server's content was written there)
      VICTIM  /victim/'v\..\..\tc477\victim.txt' where %TEMP%\tc477\victim.txt exists - PASS = the file
              keeps its content while the program runs AND after it closed (before 477 it was
              overwritten by the server's content, and the cache deleted it at the end)
      DEEP    /deep/'a\b\..\..\..\tc477\deep.txt' - PASS = %TEMP%\tc477\deep.txt never appears
    ESC, VICTIM and DEEP also require the viewer of the cleaned copy inside the cache
    (SALnnnn.tmp\x_.._.._tc477_escaped.txt, ...): a refusal box alone is not a PASS (review 1).
    The product's registry key is exported, restored and compared. Exit code = FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label = 'after',
    [string]$OutFile,
    [string[]]$Only,
    [int]$Port = 2477
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('NOT RUN: tandemcommander.exe already runs: ' + (($others | ForEach-Object { '' + $_.Id + ' ' + $_.Path }) -join '; ')); exit 3 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')

$Root = $TempRoot + '\tc477'          # = %TEMP%\SALnnnn.tmp\..\tc477
$StartDir = $TempRoot + '\tc477start'
$SrvLog = $TempRoot + '\tc477server.log'
$Addr = 'sftp:tctest@localhost:' + $Port
$Password = 'tandem123'

function Sync([int]$Id) { [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000) }
function Start-P {
    $a = @('-t', 'T477', '-l', ('"{0}"' -f $StartDir), '-r', ('"{0}"' -f $StartDir), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    if ((Get-Process -Id $p.Id).Path -ine $Exe) { throw "pid $($p.Id) is not $Exe" }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    Sync $p.Id
    Start-Sleep -Milliseconds 1500
    return $p.Id
}
function Dialogs([int]$Id) { return @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) -and [Drv098f]::IsWindowVisible($_) }) }
function BtnById([IntPtr]$Dlg, [int[]]$Ids) { foreach ($w in $Ids) { $b = Buttons $Dlg | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $w } | Select-Object -First 1; if ($b) { return $b } }; return $null }
function Login([IntPtr]$h) {
    $pw = Find-Ctl $h 630
    if ($pw -ne [IntPtr]::Zero) { [void][Drv098f]::SetText($pw, $Password, 5000); Click-Ok $h; return 'password' }
    $once = BtnById $h @(644, 643)
    if ($once) { Click $once; return 'host key' }
    return $null
}
function Connect([int]$Id, [string]$RemoteDir) {
    $notes = @()
    [void](Do-ChangeDir $Id ($Addr + $RemoteDir))
    $sw = [Diagnostics.Stopwatch]::StartNew(); $quiet = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 45 -and $quiet.Elapsed.TotalSeconds -lt 4) {
        $acted = $false
        foreach ($h in (Dialogs $Id)) {
            if ([Drv098f]::Txt($h) -eq 'Change Directory') { $notes += 'Change Directory came back'; Close-Win $h; $acted = $true; break }
            $l = Login $h
            if ($l) { $notes += $l; $acted = $true; break }
            $ok = BtnById $h @(1)
            if ($ok -and (Buttons $h).Count -le 2) { $notes += ('box: ' + (Tail (WinDesc $h) 200)); Click $ok; $acted = $true; break }
        }
        if ($acted) { $quiet.Restart(); Start-Sleep -Milliseconds 900 } else { Start-Sleep -Milliseconds 250 }
    }
    Sync $Id
    $loc = Get-Loc $Id
    return [pscustomobject]@{ Loc = $loc; Notes = ($notes -join ', '); Ok = ($loc -like ('sftp:*' + $RemoteDir + '*')) }
}
# F3 on the focused item: every new window until none is new for $Quiet s - a viewer is recorded
# by its title and closed, a box by its text and answered OK
function View([int]$Id, [double]$Seconds = 30, [double]$Quiet = 3) {
    $texts = @(); $known = @(Get-Tops $Id)
    Post-Cmd (Get-Main $Id) 742
    $sw = [Diagnostics.Stopwatch]::StartNew(); $last = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds -and $last.Elapsed.TotalSeconds -lt $Quiet -and (Test-Alive $Id)) {
        $acted = $false
        foreach ($h in @(Get-Tops $Id | Where-Object { $known -notcontains $_ -and [Drv098f]::IsWindowVisible($_) })) {
            Start-Sleep -Milliseconds 700
            if (-not [Drv098f]::IsWindow($h)) { continue }
            $d = WinDesc $h
            if ($d -match $FatalRx) { $texts += ('FATAL ' + (Tail $d 300)); return $texts }
            if ([Drv098f]::Cls($h) -eq '#32770') {
                $bs = Buttons $h
                if ($bs.Count -eq 0 -or ($bs.Count -eq 1 -and [Drv098f]::GetDlgCtrlID($bs[0]) -eq 2)) { continue }   # a wait window
                $texts += ('box ' + (Esc $d)); $b = BtnById $h @(1, 6); if ($b) { Click $b } else { Close-Win $h }
            }
            else {
                $texts += ('viewer [' + (Esc ([Drv098f]::Txt($h))) + ']')
                [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
            }
            $known += $h; $acted = $true; break
        }
        if ($acted) { $last.Restart(); Start-Sleep -Milliseconds 700 } else { Start-Sleep -Milliseconds 250 }
    }
    return $texts
}
function Has([string[]]$Texts, [string]$Rx) { return [bool](@($Texts | Where-Object { $_ -match $Rx }).Count) }
function FixText([string]$Name) { $p = $Root + '\' + $Name; if ([IO.File]::Exists($LP + $p)) { return [IO.File]::ReadAllText($LP + $p) }; return '(none)' }
function FixFiles { if (-not [IO.Directory]::Exists($LP + $Root)) { return '(no folder)' }; $n = @([IO.Directory]::GetFileSystemEntries($LP + $Root) | ForEach-Object { [IO.Path]::GetFileName($_) }); if ($n.Count) { return ($n -join ', ') }; return '(empty)' }

# one row: connect the left panel to $Dir, Home + Down $Down, F3; $Judge { param($texts, $atView, $atEnd) } -> @{ Ok; Facts }
# $atView / $atEnd: the fixture's file list (and named texts) right after the view and after the program closed
function Row-View([string]$Case, [string]$Dir, [int]$Down, [string[]]$Watch, [scriptblock]$Setup, [scriptblock]$Judge) {
    if (-not (Want $Case)) { return }
    $before = Reports; $id = 0
    try {
        if ($Setup) { & $Setup | Out-Null }
        $id = Start-P
        $conn = Connect $id $Dir
        Key $id 0x24
        for ($i = 0; $i -lt $Down; $i++) { Key $id 0x28 }
        $texts = @(View $id)
        Sync $id
        $atView = @{ Files = (FixFiles) }; foreach ($w in $Watch) { $atView[$w] = FixText $w }
        $fatal = Fatal-Win $id
        End-Row $Case $id $fatal $before
        $id = 0
        Start-Sleep -Milliseconds 800
        $atEnd = @{ Files = (FixFiles) }; foreach ($w in $Watch) { $atEnd[$w] = FixText $w }
        $r = & $Judge $texts $atView $atEnd
        Row $Case 'ROW' (V ([bool]$r.Ok)) ("{0}; at the view: tc477 = {1}; after the close: tc477 = {2}; connected: {3} [{4}] at '{5}'; windows: {6}" -f $r.Facts, $atView.Files, $atEnd.Files, $conn.Ok, $conn.Notes, (Tail $conn.Loc 60), $(if ($texts.Count) { $texts -join ' || ' } else { 'none' }))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        if ($id) { $fatal = Fatal-Win $id; End-Row $Case $id $fatal $before }
    }
}

# ---- main ---------------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc477_backup.reg'
$existed = Backup-Reg $backup
$regHash = $(if ($existed) { (Get-FileHash -LiteralPath $backup).Hash } else { '(no key)' })
$restored = $false; $nf = 0; $server = $null
try {
    foreach ($d in @($Root, $StartDir)) { if ([IO.Directory]::Exists($LP + $d)) { [IO.Directory]::Delete($LP + $d, $true) } }
    if ([IO.File]::Exists($SrvLog)) { [IO.File]::Delete($SrvLog) }
    NewDir $Root; NewDir $StartDir
    Set-Config
    $server = Start-Process -FilePath 'python' -ArgumentList @(('"{0}"' -f (Join-Path $PSScriptRoot 'dotsftp.py')), $Port, ('"{0}"' -f $SrvLog)) -WindowStyle Hidden -PassThru
    $sw = [Diagnostics.Stopwatch]::StartNew(); $up = $false
    while (-not $up -and $sw.Elapsed.TotalSeconds -lt 20) { try { $c = New-Object Net.Sockets.TcpClient('127.0.0.1', $Port); $c.Close(); $up = $true } catch { Start-Sleep -Milliseconds 300 } }
    if (-not $up) { throw 'the test server did not start' }
    Out ("sftp477_probe (feature 477), run: {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; desktop '{1}'; ACP {2}; registry key existed {3}; export SHA-256 {4}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), [DeskLib098]::Name(), [Drv098f]::GetACP(), $existed, $regHash)
    Out ("Server  : dotsftp.py pid {0} on 127.0.0.1:{1}; fixture {2} (= the cache folder's ..\tc477)" -f $server.Id, $Port, $Root)
    Out ''

    Row-View 'CTL' '/ctl' 1 @() $null { param($t, $v, $e) $viewer = Has $t '^viewer \[.*ok\.txt'; @{ Ok = ($viewer -and $v.Files -eq '(empty)' -and $e.Files -eq '(empty)'); Facts = ("an ordinary file: a viewer of ok.txt {0}" -f $viewer) } }
    Row-View 'ESC' '/esc' 1 @('escaped.txt') $null { param($t, $v, $e) $cached = Has $t '^viewer \[.*\\SAL[0-9A-F]+\.tmp\\x_\.\._\.\._tc477_escaped\.txt'; @{ Ok = ($cached -and $v['escaped.txt'] -eq '(none)' -and $e['escaped.txt'] -eq '(none)' -and -not (Has $t '^FATAL')); Facts = ("a viewer of the cleaned copy in the cache {2}; tc477\escaped.txt at the view '{0}', after the close '{1}'" -f $v['escaped.txt'], $e['escaped.txt'], $cached) } }
    Row-View 'VICTIM' '/victim' 1 @('victim.txt') { WriteFile ($Root + '\victim.txt') 'VICTIM-ORIGINAL' } { param($t, $v, $e) $cached = Has $t '^viewer \[.*\\SAL[0-9A-F]+\.tmp\\v_\.\._\.\._tc477_victim\.txt'; @{ Ok = ($cached -and $v['victim.txt'] -ceq 'VICTIM-ORIGINAL' -and $e['victim.txt'] -ceq 'VICTIM-ORIGINAL' -and -not (Has $t '^FATAL')); Facts = ("a viewer of the cleaned copy in the cache {2}; tc477\victim.txt (was 'VICTIM-ORIGINAL') at the view '{0}', after the close '{1}'" -f $v['victim.txt'], $e['victim.txt'], $cached) } }
    Row-View 'DEEP' '/deep' 1 @('deep.txt') $null { param($t, $v, $e) $cached = Has $t '^viewer \[.*\\SAL[0-9A-F]+\.tmp\\a_b_\.\._\.\._\.\._tc477_deep\.txt'; @{ Ok = ($cached -and $v['deep.txt'] -eq '(none)' -and $e['deep.txt'] -eq '(none)' -and -not (Has $t '^FATAL')); Facts = ("a viewer of the cleaned copy in the cache {2}; tc477\deep.txt at the view '{0}', after the close '{1}'" -f $v['deep.txt'], $e['deep.txt'], $cached) } }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    if ($server -and -not $server.HasExited) { Stop-Process -Id $server.Id -Force }
    Start-Sleep -Milliseconds 400
    if ([IO.File]::Exists($SrvLog)) { Out ''; Out 'Server log:'; foreach ($l in [IO.File]::ReadAllLines($SrvLog)) { Out ('  ' + (Esc $l)) }; [IO.File]::Delete($SrvLog) }
    foreach ($d in @($Root, $StartDir)) {
        try { if ([IO.Directory]::Exists($LP + $d)) { [IO.Directory]::Delete($LP + $d, $true) } }
        catch { Out ("Fixture: could not delete $d : " + $_.Exception.Message) }
    }
    $leftover = @($Started | Where-Object { Test-Alive $_ })
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, $leftover.Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
