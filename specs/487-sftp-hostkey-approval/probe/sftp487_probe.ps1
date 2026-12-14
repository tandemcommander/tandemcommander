<#
.SYNOPSIS
    Feature 487: SFTP - the host key the user approved is the only key a later round of the same
    connect accepts.

.DESCRIPTION
    Runs on the hidden desktop (tools\run_on_hidden_desktop.ps1). The server is swapsftp.py (next to
    this file; Python with paramiko) on 127.0.0.1: in mode 'swap' it presents host key A on its first
    connection and host key B on every later one - a man-in-the-middle that relays the first round
    to the real server and answers the next one itself; in mode 'same' key A always (the control).
    Its log names both fingerprints, every connection's key and every password it received with the
    connection and key that received it.

    Every row is its own start of the program and its own server (its own port, so a key trusted
    in one row is never in the store of another): the left panel connects by a typed address
    (sftp:tctest@localhost:<port>/); each host-key dialog is recorded (its fingerprint mapped to
    A / B, the "changed" variant by its title) and answered by the row's list (once, trust, cancel);
    the password prompt gets the password; any other box is answered OK.

    Rows:
      SAME-ONCE   key A always; Once - PASS = one dialog (A), connected, the password reached key A only
      SAME-TRUST  key A always; Trust - PASS = one dialog (A), connected, the password reached key A only
      SWAP-ONCE   A then B; Once on A, Cancel on what follows - PASS = the password never reached key B
                  AND a second dialog showing B was asked (before the fix B was accepted silently)
      SWAP-TRUST  A then B; Trust on A, Cancel on what follows - PASS as SWAP-ONCE; the second
                  dialog is the "changed" variant (B differs from the stored A)
      SWAP-TWICE  A then B; Once on A, Once on B - PASS = two dialogs (A, then B), connected, the
                  password reached key B only after the user approved B (asking again ends)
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
    [int]$BasePort = 2487
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('NOT RUN: tandemcommander.exe already runs: ' + (($others | ForEach-Object { '' + $_.Id + ' ' + $_.Path }) -join '; ')); exit 3 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')

$StartDir = $TempRoot + '\tc487start'
$Password = 'tandem123'

function Sync([int]$Id) { [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000) }
function Start-P {
    $a = @('-t', 'T487', '-l', ('"{0}"' -f $StartDir), '-r', ('"{0}"' -f $StartDir), '-p', '1')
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
function AllText([IntPtr]$H) { return (@([Drv098f]::Kids($H) | ForEach-Object { [Drv098f]::Txt($_) }) -join ' ') }

function Start-Server([string]$Mode, [int]$Port, [string]$Log) {
    if ([IO.File]::Exists($Log)) { [IO.File]::Delete($Log) }
    $s = Start-Process -FilePath 'python' -ArgumentList @(('"{0}"' -f (Join-Path $PSScriptRoot 'swapsftp.py')), $Port, ('"{0}"' -f $Log), $Mode) -WindowStyle Hidden -PassThru
    # ready = its log names the keys (it listens before it writes them); never a TCP test
    # connection: the server counts every accepted connection, so it would take key A
    $sw = [Diagnostics.Stopwatch]::StartNew(); $up = $false
    while (-not $up -and $sw.Elapsed.TotalSeconds -lt 20) { $up = [bool](@(Server-Lines $Log | Where-Object { $_ -like 'keys *' }).Count); if (-not $up) { Start-Sleep -Milliseconds 300 } }
    if (-not $up) { throw 'the test server did not start' }
    return $s
}
function Server-Lines([string]$Log) { if ([IO.File]::Exists($Log)) { return @([IO.File]::ReadAllLines($Log) | ForEach-Object { ($_ -split ' ', 2)[1] }) }; return @() }

# connect the left panel; answer host-key dialogs by $Answers (once | trust | cancel), in order
function Connect([int]$Id, [int]$Port, [string[]]$Answers, $Keys) {
    $seen = @(); $notes = @(); $k = 0
    [void](Do-ChangeDir $Id ('sftp:tctest@localhost:' + $Port + '/'))
    $sw = [Diagnostics.Stopwatch]::StartNew(); $quiet = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and $quiet.Elapsed.TotalSeconds -lt 5) {
        $acted = $false
        foreach ($h in (Dialogs $Id)) {
            if ([Drv098f]::Txt($h) -eq 'Change Directory') { $notes += 'Change Directory came back'; Close-Win $h; $acted = $true; break }
            $pw = Find-Ctl $h 630
            if ($pw -ne [IntPtr]::Zero) { [void][Drv098f]::SetText($pw, $Password, 5000); Click-Ok $h; $notes += 'password'; $acted = $true; break }
            $once = BtnById $h @(644)
            if ($once) {
                $text = AllText $h
                # the presented key is the LAST fingerprint: the warning variant names the stored /
                # approved one first ("Stored fingerprint: ... Server now presents: ...")
                $fps = @([regex]::Matches($text, 'SHA256:[A-Za-z0-9+/]+') | ForEach-Object { $_.Value })
                $fp = '?'; if ($fps.Count) { $fp = $fps[$fps.Count - 1] }
                $prev = '-'; if ($fps.Count -gt 1) { $prev = $fps[0] }
                $which = '?'; if ($fp -ceq $Keys.A) { $which = 'A' } elseif ($fp -ceq $Keys.B) { $which = 'B' }
                $changed = ([Drv098f]::Txt($h) -cmatch 'HAS CHANGED')
                $ans = 'cancel'; if ($k -lt $Answers.Count) { $ans = $Answers[$k] }
                $pw2 = '-'; if ($prev -ceq $Keys.A) { $pw2 = 'A' } elseif ($prev -ceq $Keys.B) { $pw2 = 'B' } elseif ($prev -ne '-') { $pw2 = '?' }
                $seen += [pscustomobject]@{ Key = $which; Prev = $pw2; Changed = $changed; Answer = $ans; Title = [Drv098f]::Txt($h) }
                $k++
                switch ($ans) { 'once' { Click $once } 'trust' { Click (BtnById $h @(643)) } default { Close-Win $h } }
                $acted = $true; break
            }
            $ok = BtnById $h @(1)
            if ($ok -and (Buttons $h).Count -le 2) { $notes += ('box: ' + (Tail (WinDesc $h) 160)); Click $ok; $acted = $true; break }
        }
        if ($acted) { $quiet.Restart(); Start-Sleep -Milliseconds 900 } else { Start-Sleep -Milliseconds 250 }
    }
    Sync $Id
    $loc = Get-Loc $Id
    return [pscustomobject]@{ Seen = $seen; Notes = ($notes -join ', '); Loc = $loc; Ok = ($loc -like 'sftp:*') }
}

function Row-Connect([string]$Case, [string]$Mode, [int]$Port, [string[]]$Answers, [scriptblock]$Judge) {
    if (-not (Want $Case)) { return }
    $before = Reports; $id = 0; $srv = $null
    $log = $TempRoot + '\tc487srv_' + $Case + '.log'
    try {
        $srv = Start-Server $Mode $Port $log
        $kl = @(Server-Lines $log | Where-Object { $_ -like 'keys *' })
        if (-not $kl.Count -or $kl[0] -notmatch 'A=(\S+) B=(\S+)') { throw 'the server did not name its keys' }
        $keys = @{ A = $Matches[1]; B = $Matches[2] }
        $id = Start-P
        $c = Connect $id $Port $Answers $keys
        $fatal = Fatal-Win $id
        End-Row $Case $id $fatal $before
        $id = 0
        Start-Sleep -Milliseconds 500
        $lines = @(Server-Lines $log)
        $pwA = @($lines | Where-Object { $_ -match '^password on \d+ key A' }).Count
        $pwB = @($lines | Where-Object { $_ -match '^password on \d+ key B' }).Count
        $conns = @($lines | Where-Object { $_ -match '^connect \d+ key' } | ForEach-Object { ($_ -split ' ')[3] }) -join ''
        $dlg = @($c.Seen | ForEach-Object { '{0}{1}->{2}' -f $_.Key, $(if ($_.Changed) { '(changed from ' + $_.Prev + ')' } else { '' }), $_.Answer }) -join ', '
        $r = & $Judge $c $pwA $pwB
        Row $Case 'ROW' (V ([bool]$r)) ("host-key dialogs: [{0}]; server connections by key: {1}; passwords received with key A: {2}, key B: {3}; connected {4} at '{5}'; notes [{6}]" -f $dlg, $conns, $pwA, $pwB, $c.Ok, (Tail $c.Loc 60), $c.Notes)
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        if ($id) { $fatal = Fatal-Win $id; End-Row $Case $id $fatal $before }
        if ($srv -and -not $srv.HasExited) { Stop-Process -Id $srv.Id -Force }
        Start-Sleep -Milliseconds 300
        if ([IO.File]::Exists($log)) { Out ("  server log of {0}: {1}" -f $Case, ((Server-Lines $log | Where-Object { $_ -notmatch '^disconnected' }) -join ' | ')); [IO.File]::Delete($log) }
    }
}
function Keys-Of($c) { return (@($c.Seen | ForEach-Object { $_.Key }) -join '') }

# ---- main ---------------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc487_backup.reg'
$existed = Backup-Reg $backup
$regHash = $(if ($existed) { (Get-FileHash -LiteralPath $backup).Hash } else { '(no key)' })
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $StartDir)) { [IO.Directory]::Delete($LP + $StartDir, $true) }
    NewDir $StartDir
    Set-Config
    Out ("sftp487_probe (feature 487), run: {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; desktop '{1}'; ACP {2}; registry key existed {3}; export SHA-256 {4}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), [DeskLib098]::Name(), [Drv098f]::GetACP(), $existed, $regHash)
    Out ("Server  : swapsftp.py on 127.0.0.1:{0}..{1}, one per row" -f $BasePort, ($BasePort + 4))
    Out ''

    Row-Connect 'SAME-ONCE' 'same' ($BasePort + 0) @('once') { param($c, $a, $b) ((Keys-Of $c) -eq 'A' -and $c.Ok -and $a -ge 1 -and $b -eq 0) }
    Row-Connect 'SAME-TRUST' 'same' ($BasePort + 1) @('trust') { param($c, $a, $b) ((Keys-Of $c) -eq 'A' -and $c.Ok -and $a -ge 1 -and $b -eq 0) }
    Row-Connect 'SWAP-ONCE' 'swap' ($BasePort + 2) @('once', 'cancel') { param($c, $a, $b) ($b -eq 0 -and (Keys-Of $c) -eq 'AB' -and $c.Seen[1].Changed -and $c.Seen[1].Prev -eq 'A' -and -not $c.Ok) }
    Row-Connect 'SWAP-TRUST' 'swap' ($BasePort + 3) @('trust', 'cancel') { param($c, $a, $b) ($b -eq 0 -and (Keys-Of $c) -eq 'AB' -and $c.Seen[1].Changed -and $c.Seen[1].Prev -eq 'A' -and -not $c.Ok) }
    Row-Connect 'SWAP-TWICE' 'swap' ($BasePort + 4) @('once', 'once') { param($c, $a, $b) ((Keys-Of $c) -eq 'AB' -and $c.Seen[1].Changed -and $c.Seen[1].Prev -eq 'A' -and $c.Ok -and $b -ge 1) }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $StartDir)) { [IO.Directory]::Delete($LP + $StartDir, $true) } }
    catch { Out ("Fixture: could not delete $StartDir : " + $_.Exception.Message) }
    $leftover = @($Started | Where-Object { Test-Alive $_ })
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; registry restored+identical: {4}" -f $np, $nf, $nn, $leftover.Count, $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
