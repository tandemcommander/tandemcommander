<#
.SYNOPSIS
    SFTP logins with a one-time code and the protection of saved passwords (GUI probe).

.DESCRIPTION
    Runs on the hidden desktop (tools\run_on_hidden_desktop.ps1). The server is otpsftp.py (next to this
    file; Python with paramiko) on 127.0.0.1; its log names every answer the client gave and the prompt
    it answers - the rows are judged by that log. vault531.py makes blobs as 0.6.1 stored them and reads
    the stored ones independently of the program (DPAPI through crypt32, the rest in Python).

    Login rows (bookmark in the registry with a saved password, or a key file):
      PW        one hidden "Password:" - PASS = answered with the saved one, no question, connected
      OTP       "Password:", then "Verification code:" - PASS = the code asked, connected
      CODEFIRST the code first, then the password - PASS = the saved password never answers the code prompt
      BOTH      one round, password + visible code - PASS = connected, the visible field is not hidden
      OATH      "One-time password (OATH)" alone - PASS = asked, the saved password not sent
      KEY       publickey, then the code - PASS = asked, connected
      KEYPW     publickey, then the password - PASS = connected
      PWOTP     password, then the code (partial success) - PASS = connected
      CANCEL    OTP, the question cancelled - PASS = nothing sent for the code, not connected
      SLOW      OTP with the operation timeout 5 s, answered after 12 s - PASS = connected
      LONG      a hostile, over-long server text - PASS = shown without control characters, connected
      PLAIN     password method only (control) - PASS = connected
      LOST      the server closes the connection while its question is open - PASS = reported as a lost
                connection, not as a refused login
    Vault rows:
      V-SCR     a scrambled password of 0.6.1 - PASS = still logs in; after the exit it is DPAPI (signature 3)
                and a second start logs in with it
      V-MP      0.6.1 Master Password (verifier + AES blob) - PASS = accepted, logs in; after the exit
                signature 4 and the new verifier, the old one gone; a second start logs in
      V-MPNEW   a scrambled password, a Master Password set - PASS = signature 4, opened by it
      V-MPOFF   ... and removed again - PASS = signature 3, no verifier
      V-BAD     a DPAPI blob of "another account" (damaged) - PASS = the password is asked, the blob stays
      V-NOVER   Master Password in use but its verifier missing - PASS = the program starts and asks nothing
      V-FTP     the FTP plug-in: a scrambled bookmark password - PASS = signature 3 after the exit
      V-ALLMP   an SFTP bookmark, an FTP bookmark and an FTP proxy server: a Master Password set, changed,
                removed - PASS = all three signature 4, 4 under the new one, 3; none lost
      V-NODPAPI (Debug build: the seam TC_DEBUG_NO_DPAPI) Windows cannot protect data - PASS = a change of
                the Master Password works for all three, its removal is refused and changes nothing
      V-TWO     both check records, the new one of another password (a 0.6.1 that still ran changed the
                Master Password) - PASS = the current password is accepted, one record of it stays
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
    [string]$Repo = 'D:\Projects\tandemcommander',
    [string]$Shot,
    [int]$BasePort = 2531
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or ($Only -contains $n) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('NOT RUN: tandemcommander.exe already runs: ' + (($others | ForEach-Object { '' + $_.Id + ' ' + $_.Path }) -join '; ')); exit 3 }
$env:TC_ROOT = $Repo
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')

$WorkDir = $TempRoot + '\tc531'
$StartDir = $WorkDir + '\start'
$KeyFile = $WorkDir + '\id_rsa'
$Password = 'tandem123'; $Code = '246810'; $Master = 'Probe!Pass531'
$Set = 'HKCU:\Software\Tandem Commander\Settings'
$SftpKey = $Set + '\Plugins Configuration\SFTP'
$FtpKey = $Set + '\Plugins Configuration\FTP'
$PwdKey = $Set + '\Password Manager'
$WmUserConfiguration = 0x8000 + 115
$script:NextPort = $BasePort

if (-not ('Drv531' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Drawing;
using System.Runtime.InteropServices;
using System.Threading;
public static class Drv531
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool attach);
    [DllImport("user32.dll")] static extern bool GetKeyboardState(byte[] k);
    [DllImport("user32.dll")] static extern bool SetKeyboardState(byte[] k);
    public static int PwChar(IntPtr h) { IntPtr r; SendMessageTimeoutW(h, 0x00D2, IntPtr.Zero, IntPtr.Zero, 0, 3000, out r); return (int)r.ToInt64(); }
    public static void Shot(IntPtr h, string file)
    {
        RECT r; GetWindowRect(h, out r);
        using (var b = new Bitmap(r.Right - r.Left, r.Bottom - r.Top)) { using (var g = Graphics.FromImage(b)) { var dc = g.GetHdc(); PrintWindow(h, dc, 0); g.ReleaseHdc(dc); } b.Save(file); }
    }
    public static string WithMods(IntPtr target, uint msg, long w, long l)
    {
        uint pid; uint tid = GetWindowThreadProcessId(target, out pid); uint me = GetCurrentThreadId();
        if (!AttachThreadInput(me, tid, true)) return "AttachThreadInput failed";
        var saved = new byte[256]; GetKeyboardState(saved);
        try { var k = (byte[])saved.Clone(); k[0x10] = k[0xA0] = k[0x11] = k[0xA2] = 0x80; SetKeyboardState(k);
            PostMessageW(target, msg, (IntPtr)w, (IntPtr)l); IntPtr r; SendMessageTimeoutW(target, 0, IntPtr.Zero, IntPtr.Zero, 0, 3000, out r); Thread.Sleep(400); return "ok"; }
        finally { SetKeyboardState(saved); AttachThreadInput(me, tid, false); }
    }
}
'@ -ReferencedAssemblies System.Drawing
}

function Sync([int]$Id) { [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000) }
function Dialogs([int]$Id) { return @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) -and [Drv098f]::IsWindowVisible($_) }) }
function BtnById([IntPtr]$Dlg, [int[]]$Ids) { foreach ($w in $Ids) { $b = Buttons $Dlg | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $w } | Select-Object -First 1; if ($b) { return $b } }; return $null }
function Ctl([IntPtr]$Dlg, [int]$CtlId) { $c = @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId }); if ($c.Count) { return $c[0] }; return [IntPtr]::Zero }
function Server-Lines([string]$Log) { if ([IO.File]::Exists($Log)) { return @([IO.File]::ReadAllLines($Log) | ForEach-Object { ($_ -split ' ', 2)[1] }) }; return @() }
function Start-Server([string]$Mode, [int]$Port, [string]$Log) {
    if ([IO.File]::Exists($Log)) { [IO.File]::Delete($Log) }
    $a = @(('"{0}"' -f (Join-Path $PSScriptRoot 'otpsftp.py')), $Port, ('"{0}"' -f $Log), $Mode, ('"{0}.pub"' -f $KeyFile))
    $s = Start-Process -FilePath 'python' -ArgumentList $a -WindowStyle Hidden -PassThru
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 20 -and -not @(Server-Lines $Log | Where-Object { $_ -like 'start *' }).Count) { Start-Sleep -Milliseconds 300 }
    if (-not @(Server-Lines $Log).Count) { throw 'the test server did not start' }
    return $s
}
function Hex([byte[]]$b) { return (($b | ForEach-Object { $_.ToString('x2') }) -join '') }
function UnHex([string]$h) { $o = New-Object byte[] ($h.Length / 2); for ($i = 0; $i -lt $o.Length; $i++) { $o[$i] = [Convert]::ToByte($h.Substring(2 * $i, 2), 16) }; return , $o }
function Vault([string[]]$a) { return @(& python (Join-Path $PSScriptRoot 'vault531.py') @a) }
function Read-Blob($b, [string]$m) { if ($null -eq $b) { return '-' }; return (Vault @('read', (Hex $b), $m)) }
function Reg-Val([string]$k, [string]$n) { if (-not (Test-Path $k)) { return $null }; $p = Get-ItemProperty -Path $k -Name $n -ErrorAction SilentlyContinue; if ($null -eq $p) { return $null }; return , $p.$n }
function Reset-Config { foreach ($k in @($SftpKey, $FtpKey, $PwdKey)) { if (Test-Path $k) { Remove-Item -Path $k -Recurse -Force } } }
function Set-Bookmark([int]$Port, [int]$Auth, $Blob, [string]$Value = 'PasswordS', [int]$OpTimeout = 30) {
    [void](New-Item -Path ($SftpKey + '\Bookmarks\1') -Force)
    Set-ItemProperty -Path $SftpKey -Name 'Version' -Value 2 -Type DWord
    Set-ItemProperty -Path $SftpKey -Name $script:OpName -Value $OpTimeout -Type DWord
    $b = $SftpKey + '\Bookmarks\1'
    Set-ItemProperty -Path $b -Name 'Name' -Value 'B531' -Type String
    Set-ItemProperty -Path $b -Name 'Address' -Value 'localhost' -Type String
    Set-ItemProperty -Path $b -Name 'Port' -Value $Port -Type DWord
    Set-ItemProperty -Path $b -Name 'User' -Value 'tctest' -Type String
    Set-ItemProperty -Path $b -Name 'Auth Method' -Value $Auth -Type DWord
    Set-ItemProperty -Path $b -Name 'Save Password' -Value ([int]($null -ne $Blob)) -Type DWord
    if ($null -ne $Blob) { Set-ItemProperty -Path $b -Name $Value -Value $Blob -Type Binary }
    if ($Auth -eq 1) { Set-ItemProperty -Path $b -Name 'Key File' -Value $KeyFile -Type String }
}
# the plug-in's own names of its values, read from the source (never guessed)
$src = [IO.File]::ReadAllText((Join-Path $Repo 'src\plugins\sftp\sftp.cpp'))
if ($src -notmatch 'CFG_OPTIMEOUT\s*=\s*"([^"]+)"') { throw 'CFG_OPTIMEOUT not found' }
$script:OpName = $Matches[1]

function Connect([int]$Id, [int]$Port, [string]$How = 'answer', [int]$Delay = 0) {
    $q = @(); $notes = @()
    [void](Do-ChangeDir $Id ('sftp:tctest@localhost:' + $Port + '/'))
    $sw = [Diagnostics.Stopwatch]::StartNew(); $quiet = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 75 -and $quiet.Elapsed.TotalSeconds -lt 3) {
        $acted = $false
        foreach ($h in (Dialogs $Id)) {
            if ([Drv098f]::Txt($h) -eq 'Change Directory') { $notes += 'not connected'; Close-Win $h; $acted = $true; break }
            $f = Ctl $h 632
            if ($f -ne [IntPtr]::Zero) {
                $t = [Drv098f]::GetText((Ctl $h 633), 5000); $who = [Drv098f]::GetText((Ctl $h 634), 5000)
                $q += [pscustomobject]@{ Text = $t; Who = $who; Hidden = ([Drv531]::PwChar($f) -ne 0); Title = [Drv098f]::Txt($h) }
                if ($Shot) { [Drv531]::Shot($h, ($Shot + '_' + $script:CaseName + '_' + $q.Count + '.png')) }
                if ($Delay) { Start-Sleep -Seconds $Delay }
                if ($How -eq 'cancel') { Close-Win $h }
                else { [void][Drv098f]::SetText($f, $(if ($t -match 'Password:|Enter password for') { $Password } else { $Code }), 5000); Click-Ok $h }
                $acted = $true; break
            }
            $pw = Find-Ctl $h 630
            if ($pw -ne [IntPtr]::Zero) { [void][Drv098f]::SetText($pw, $Password, 5000); Click-Ok $h; $notes += 'password prompt'; $acted = $true; break }
            $mp = Find-Ctl $h 1056
            if ($mp -ne [IntPtr]::Zero) { [void][Drv098f]::SetText($mp, $Master, 5000); Click-Ok $h; $notes += 'master password'; $acted = $true; break }
            $trust = BtnById $h @(643)
            if ($trust) { Click $trust; $acted = $true; break }
            $ok = BtnById $h @(1)
            if ($ok -and (Buttons $h).Count -le 2) { $notes += ('box: ' + (Tail (WinDesc $h) 160)); Click $ok; $acted = $true; break }
        }
        if ($acted) { $quiet.Restart(); Start-Sleep -Milliseconds 900 } else { Start-Sleep -Milliseconds 250 }
    }
    Sync $Id
    $loc = Get-Loc $Id
    return [pscustomobject]@{ Q = $q; Notes = ($notes -join ', '); Ok = ($loc -like 'sftp:*') }
}
function Facts($c, $lines) {
    $qs = @($c.Q | ForEach-Object { '[' + (Tail (($_.Text -replace '\s+', ' ')) 40) + $(if ($_.Hidden) { ' hidden]' } else { ' visible]' }) }) -join ' '
    return ("connected {0}; questions {1} {2}; notes [{3}]; server: {4}" -f $c.Ok, $c.Q.Count, $qs, $c.Notes, ((@($lines | Where-Object { $_ -match '^(answer|password|publickey)' })) -join ' | '))
}
function Run-Case([string]$Case, [string]$Mode, [scriptblock]$Body) {
    if (-not (Want $Case)) { return }
    $script:CaseName = $Case
    $before = Reports; $script:RowId = 0; $srv = $null
    $script:Port = $script:NextPort; $script:NextPort++
    $script:Log = $WorkDir + '\srv_' + $Case + '.log'
    try { Reset-Config; if ($Mode) { $srv = Start-Server $Mode $script:Port $script:Log }; & $Body }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        if ($script:RowId) { $f = Fatal-Win $script:RowId; End-Row $Case $script:RowId $f $before }
        if ($srv -and -not $srv.HasExited) { Stop-Process -Id $srv.Id -Force }
    }
}
# closes the program (its configuration is written at the exit); a Master Password it asks for is entered
function Exit-Tc([string]$Case) {
    $id = $script:RowId; $script:RowId = 0; $asked = $false
    [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 40 -and (Test-Alive $id)) {
        foreach ($h in (Dialogs $id)) {
            $mp = Find-Ctl $h 1056
            if ($mp -ne [IntPtr]::Zero) { [void][Drv098f]::SetText($mp, $Master, 5000); Click-Ok $h; $asked = $true }
            else { $b = BtnById $h @(1, 6); if ($b) { Click $b } }
        }
        Start-Sleep -Milliseconds 300
    }
    if (Test-Alive $id) { Kill-Mine $id; Row $Case 'EXIT' 'FAIL' 'did not exit' }
    return $asked
}
function Login-Row([string]$Case, [string]$Mode, [scriptblock]$Judge, [string]$How = 'answer', [int]$Delay = 0, [int]$Auth = 0, [int]$OpTimeout = 30) {
    Run-Case $Case $Mode {
        $blob = UnHex (Vault @('scrambled', $Password))
        Set-Bookmark $script:Port $Auth $(if ($Auth) { $null } else { $blob }) 'PasswordS' $OpTimeout
        $script:RowId = Start-Tc $StartDir
        $c = Connect $script:RowId $script:Port $How $Delay
        Start-Sleep -Milliseconds 400
        $l = @(Server-Lines $script:Log)
        $wrong = @($l | Where-Object { $_ -match '^(answer|password|publickey).* wrong$' }).Count
        Row $Case 'LOGIN' (V ([bool](& $Judge $c $l $wrong))) (Facts $c $l)
    }
}
function Login-Ok([int]$Id, [int]$Port, [ref]$Facts) {
    $c = Connect $Id $Port
    $l = @(Server-Lines $script:Log); $Facts.Value = Facts $c $l
    return ($c.Ok -and $c.Notes -notmatch 'password prompt')
}
# Configuration > Security: ticks / clears "Use Master Password" and enters $Master; with $New the
# Change button: $Master is replaced by it. Returns the texts of the boxes that followed.
function Toggle-Master([int]$Id, [string]$New = '') {
    $boxes = @()
    $known = Get-Tops $Id
    [void][Drv098f]::PostMessageW((Get-Main $Id), $WmUserConfiguration, [IntPtr]0, [IntPtr]0)
    $cfg = Wait-NewWin $Id $known 15
    $box = BtnById $cfg @(1066); if (-not $box) { throw 'the Security page is not shown' }
    $known = Get-Tops $Id; if ($New) { Click (BtnById $cfg @(1067)) } else { Click $box }
    $dlg = Wait-NewWin $Id $known 10
    foreach ($w in @(1074, 1075, 1076, 1083)) {
        $f = Find-Ctl $dlg $w
        if ($f -ne [IntPtr]::Zero) { [void][Drv098f]::SetText($f, $(if ($New -and $w -ne 1074) { $New } else { $Master }), 5000) }
    }
    Start-Sleep -Milliseconds 300; Click-Ok $dlg; Start-Sleep -Milliseconds 1500
    foreach ($h in (Dialogs $Id)) { if ($h -ne $cfg) { $boxes += (Tail (WinDesc $h) 120); $b = BtnById $h @(1, 6); if ($b) { Click $b; Start-Sleep -Milliseconds 600 } } }
    $ok = Buttons $cfg | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 5 -and [Drv098f]::GetParent($_) -eq $cfg } | Select-Object -First 1
    if ($ok) { Click $ok } else { Click-Ok $cfg }
    [void](Serve $Id 10)
    if ($New) { $script:Master = $New }
    return ($boxes -join ' / ')
}
# opens the FTP Connect dialog (the plug-in gets loaded) and closes it
function Open-Ftp([int]$Id) {
    $list = Get-LeftList $Id
    [void][Drv531]::WithMods($list, 0x0100, 0x46, 1); [void][Drv098f]::PostMessageW($list, 0x0101, [IntPtr]0x46, [IntPtr]0xC0000001)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 20) {
        foreach ($h in (Dialogs $Id)) { if ((Ctl $h 561) -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 800; Close-Win $h; Start-Sleep -Milliseconds 400; return $true } }
        Start-Sleep -Milliseconds 200
    }
    return $false
}
$FtpBm = $FtpKey + '\Bookmarks\1'; $FtpPrx = $FtpKey + '\Proxy Servers\1'
function Set-Ftp($Blob, $ProxyBlob, [string]$Value = 'PasswordS') {
    [void](New-Item -Path $FtpBm -Force)
    foreach ($p in @(@('Name', 'B531'), @('Address', '127.0.0.1'), @('User', 'probe'))) { Set-ItemProperty -Path $FtpBm -Name $p[0] -Value $p[1] -Type String }
    Set-ItemProperty -Path $FtpBm -Name 'Anonymous' -Value 0 -Type DWord
    Set-ItemProperty -Path $FtpBm -Name 'Save Password' -Value 1 -Type DWord
    Set-ItemProperty -Path $FtpBm -Name $Value -Value $Blob -Type Binary
    if ($null -eq $ProxyBlob) { return }
    [void](New-Item -Path $FtpPrx -Force)
    foreach ($p in @(@('Name', 'P531'), @('Host', 'proxy.invalid'), @('User', 'probe'))) { Set-ItemProperty -Path $FtpPrx -Name $p[0] -Value $p[1] -Type String }
    foreach ($p in @(@('Unique ID', 1), @('Type', 3), @('Port', 1080))) { Set-ItemProperty -Path $FtpPrx -Name $p[0] -Value $p[1] -Type DWord }
    Set-ItemProperty -Path $FtpPrx -Name $Value -Value $ProxyBlob -Type Binary
}
# the three stored passwords, opened independently: '<value name> <signature> <text>' each
function Stored-All {
    $o = @()
    foreach ($k in @(($SftpKey + '\Bookmarks\1'), $FtpBm, $FtpPrx)) {
        $t = @(); foreach ($n in @('PasswordE', 'PasswordS')) { $b = Reg-Val $k $n; if ($null -ne $b) { $t += ($n.Substring(8) + ' ' + (Read-Blob $b $Master)) } }
        $o += ($t -join '+')
    }
    return ($o -join '; ')
}
function All([string]$form) { return ((@($Password, 'ftp-secret', 'proxy-secret') | ForEach-Object { $form + ' ' + $_ }) -join '; ') }
function Bm([string]$n) { return , (Reg-Val ($SftpKey + '\Bookmarks\1') $n) }

$backup = Join-Path $env:TEMP 'tc531_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($WorkDir)) { [IO.Directory]::Delete($WorkDir, $true) }
    NewDir $StartDir
    & ssh-keygen.exe -q -t rsa -b 2048 -N '""' -f $KeyFile | Out-Null
    if (-not [IO.File]::Exists($KeyFile)) { throw 'ssh-keygen made no key' }
    Set-Config
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Last Focused Page' /t REG_DWORD /d 18 /f | Out-Null
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Save Configuration On Exit' /t REG_DWORD /d 1 /f | Out-Null
    Out ("otp531_probe, run: {0}; {1}; {2}; desktop '{3}'; registry key existed {4}" -f $Label, $Exe, (Get-Date -Format 'yyyy-MM-dd HH:mm'), [DeskLib098]::Name(), $existed)

    Login-Row 'PLAIN' 'plain' { param($c, $l, $w) $c.Ok -and $c.Q.Count -eq 0 -and $w -eq 0 }
    Login-Row 'PW' 'pw' { param($c, $l, $w) $c.Ok -and $c.Q.Count -eq 0 -and $w -eq 0 }
    Login-Row 'OTP' 'otp' { param($c, $l, $w) $c.Ok -and $c.Q.Count -eq 1 -and $c.Q[0].Hidden -and $c.Q[0].Text -match 'authenticator' -and $c.Q[0].Who -match 'localhost' -and $w -eq 0 }
    Login-Row 'CODEFIRST' 'codefirst' { param($c, $l, $w) $c.Ok -and $c.Q.Count -eq 1 -and $w -eq 0 }
    Login-Row 'BOTH' 'both' { param($c, $l, $w) $c.Ok -and $w -eq 0 -and @($c.Q | Where-Object { -not $_.Hidden -and $_.Text -match 'Code:' }).Count -eq 1 }
    Login-Row 'OATH' 'oath' { param($c, $l, $w) $c.Ok -and $c.Q.Count -eq 1 -and $w -eq 0 }
    Login-Row 'KEY' 'key' { param($c, $l, $w) $c.Ok -and $c.Q.Count -eq 1 -and $w -eq 0 } -Auth 1
    Login-Row 'KEYPW' 'keypw' { param($c, $l, $w) $c.Ok -and $w -eq 0 } -Auth 1
    Login-Row 'PWOTP' 'pwotp' { param($c, $l, $w) $c.Ok -and $c.Q.Count -eq 1 -and $w -eq 0 }
    Login-Row 'CANCEL' 'otp' { param($c, $l, $w) -not $c.Ok -and $c.Q.Count -eq 1 -and @($l | Where-Object { $_ -match '^answer.*Verification' }).Count -eq 0 -and $c.Notes -notmatch 'box:' } -How 'cancel'
    Login-Row 'SLOW' 'otp' { param($c, $l, $w) $c.Ok -and $c.Q.Count -eq 1 -and $w -eq 0 } -Delay 12 -OpTimeout 5
    Login-Row 'LOST' 'lost' { param($c, $l, $w) -not $c.Ok -and $c.Q.Count -ge 1 -and $c.Notes -match 'was lost' -and $c.Notes -notmatch 'rejected|refused' } -Delay 6
    Login-Row 'LONG' 'long' { param($c, $l, $w) $c.Ok -and $c.Q.Count -eq 1 -and $w -eq 0 -and $c.Q[0].Text.Length -lt 6000 -and $c.Q[0].Text -notmatch '[\x00-\x08\x0b\x0c\x0e-\x1f\u202a-\u202e]' -and $c.Q[0].Text -match '& %s%n' }

    Run-Case 'V-SCR' 'pw' {
        Set-Bookmark $script:Port 0 (UnHex (Vault @('scrambled', $Password)))
        $script:RowId = Start-Tc $StartDir; $f = ''
        $ok1 = Login-Ok $script:RowId $script:Port ([ref]$f); [void](Exit-Tc 'V-SCR')
        $st = Read-Blob (Bm 'PasswordS') ''
        $script:RowId = Start-Tc $StartDir; $g = ''
        $ok2 = Login-Ok $script:RowId $script:Port ([ref]$g)
        Row 'V-SCR' 'VAULT' (V ($ok1 -and $ok2 -and $st -eq ('3 ' + $Password))) ("first login {0}; stored '{1}'; second login {2}; {3}" -f $ok1, $st, $ok2, $g)
    }
    Run-Case 'V-STALE' 'pw' {
        # what an older version left: both forms (the Master Password was set and removed again) and
        # a second bookmark that says its password is not to be saved
        $o = Vault @('old', $Master, 'stale-value')
        Set-Bookmark $script:Port 0 (UnHex (Vault @('scrambled', $Password)))
        Set-ItemProperty -Path ($SftpKey + '\Bookmarks\1') -Name 'PasswordE' -Value (UnHex $o[0]) -Type Binary
        $b2 = $SftpKey + '\Bookmarks\2'; [void](New-Item -Path $b2 -Force)
        Set-ItemProperty -Path $b2 -Name 'Name' -Value 'B531x' -Type String
        Set-ItemProperty -Path $b2 -Name 'Address' -Value 'other.invalid' -Type String
        Set-ItemProperty -Path $b2 -Name 'Save Password' -Value 0 -Type DWord
        Set-ItemProperty -Path $b2 -Name 'PasswordS' -Value (UnHex (Vault @('scrambled', $Password))) -Type Binary
        $script:RowId = Start-Tc $StartDir; $f = ''
        $ok1 = Login-Ok $script:RowId $script:Port ([ref]$f); [void](Exit-Tc 'V-STALE')
        $st = Read-Blob (Bm 'PasswordS') ''; $e = $null -ne (Bm 'PasswordE'); $s2 = $null -ne (Reg-Val $b2 'PasswordS'); $n2 = Reg-Val $b2 'Name'
        Row 'V-STALE' 'VAULT' (V ($ok1 -and $st -eq ('3 ' + $Password) -and -not $e -and -not $s2 -and $n2 -eq 'B531x')) ("login {0}; stored '{1}'; old PasswordE left {2}; password not to be saved left {3}; second bookmark '{4}'; {5}" -f $ok1, $st, $e, $s2, $n2, $f)
    }
    Run-Case 'V-MP' 'pw' {
        $o = Vault @('old', $Master, $Password)
        Set-Bookmark $script:Port 0 (UnHex $o[0]) 'PasswordE'
        [void](New-Item -Path $PwdKey -Force)
        Set-ItemProperty -Path $PwdKey -Name 'Use Master Password' -Value 1 -Type DWord
        Set-ItemProperty -Path $PwdKey -Name 'Master Password Verifier' -Value (UnHex $o[1]) -Type Binary
        $script:RowId = Start-Tc $StartDir; $f = ''
        $ok1 = Login-Ok $script:RowId $script:Port ([ref]$f); [void](Exit-Tc 'V-MP')
        $st = Read-Blob (Bm 'PasswordE') $Master
        $oldV = $null -ne (Reg-Val $PwdKey 'Master Password Verifier'); $new = Reg-Val $PwdKey 'Master Password Check'
        $nv = $(if ($null -ne $new) { '' + $new[0] } else { '-' })
        $script:RowId = Start-Tc $StartDir; $g = ''
        $ok2 = Login-Ok $script:RowId $script:Port ([ref]$g)
        Row 'V-MP' 'VAULT' (V ($ok1 -and $ok2 -and $st -eq ('4 ' + $Password) -and -not $oldV -and $nv -eq '4')) ("first login {0}; stored '{1}'; old verifier kept {2}, new one's signature {3}; second login {4}; {5}" -f $ok1, $st, $oldV, $nv, $ok2, $g)
    }
    Run-Case 'V-MPNEW' 'pw' {
        Set-Bookmark $script:Port 0 (UnHex (Vault @('scrambled', $Password)))
        $script:RowId = Start-Tc $StartDir; $f = ''
        $ok1 = Login-Ok $script:RowId $script:Port ([ref]$f)
        [void](Toggle-Master $script:RowId); [void](Exit-Tc 'V-MPNEW')
        $st = Read-Blob (Bm 'PasswordE') $Master; $s = $null -ne (Bm 'PasswordS')
        $script:RowId = Start-Tc $StartDir; $g = ''
        $ok2 = Login-Ok $script:RowId $script:Port ([ref]$g)
        Row 'V-MPNEW' 'VAULT' (V ($ok1 -and $ok2 -and $st -eq ('4 ' + $Password) -and -not $s)) ("stored '{0}', PasswordS left {1}; login with it {2}; {3}" -f $st, $s, $ok2, $g)
        if (Want 'V-MPOFF') {
            [void](Toggle-Master $script:RowId); [void](Exit-Tc 'V-MPOFF')
            $st = Read-Blob (Bm 'PasswordS') ''; $use = Reg-Val $PwdKey 'Use Master Password'; $v = $null -ne (Reg-Val $PwdKey 'Master Password Check')
            Row 'V-MPOFF' 'VAULT' (V ($st -eq ('3 ' + $Password) -and $use -eq 0 -and -not $v)) ("stored '{0}'; in use {1}; verifier left {2}" -f $st, $use, $v)
        }
    }
    Run-Case 'V-BAD' 'pw' {
        $bad = New-Object byte[] 230; $bad[0] = 3; for ($i = 1; $i -lt 230; $i++) { $bad[$i] = ($i * 7) % 256 }
        Set-Bookmark $script:Port 0 $bad
        $script:RowId = Start-Tc $StartDir
        $c = Connect $script:RowId $script:Port; $l = @(Server-Lines $script:Log); [void](Exit-Tc 'V-BAD')
        $same = (Hex (Bm 'PasswordS')) -eq (Hex $bad)
        Row 'V-BAD' 'VAULT' (V ($c.Ok -and $c.Notes -match 'password prompt' -and $same)) ("blob kept {0}; {1}" -f $same, (Facts $c $l))
    }
    Run-Case 'V-NOVER' '' {
        [void](New-Item -Path $PwdKey -Force)
        Set-ItemProperty -Path $PwdKey -Name 'Use Master Password' -Value 1 -Type DWord
        $script:RowId = Start-Tc $StartDir; [void](Exit-Tc 'V-NOVER')
        $use = Reg-Val $PwdKey 'Use Master Password'
        Row 'V-NOVER' 'VAULT' (V ($use -eq 0)) ("in use after the exit: {0}" -f $use)
    }
    Run-Case 'V-FTP' '' {
        Set-Ftp (UnHex (Vault @('scrambled', $Password))) $null
        $script:RowId = Start-Tc $StartDir
        $seen = Open-Ftp $script:RowId
        [void](Exit-Tc 'V-FTP')
        $st = Read-Blob (Reg-Val $FtpBm 'PasswordS') ''
        Row 'V-FTP' 'VAULT' (V ($seen -and $st -eq ('3 ' + $Password))) ("FTP Connect dialog {0}; stored '{1}'" -f $seen, $st)
    }
    $first = $Master; $second = 'Other!Pass531'
    Run-Case 'V-ALLMP' 'pw' {
        Set-Bookmark $script:Port 0 (UnHex (Vault @('scrambled', $Password)))
        Set-Ftp (UnHex (Vault @('scrambled', 'ftp-secret'))) (UnHex (Vault @('scrambled', 'proxy-secret')))
        $script:RowId = Start-Tc $StartDir; $f = ''
        $ok = (Login-Ok $script:RowId $script:Port ([ref]$f)) -and (Open-Ftp $script:RowId)
        [void](Toggle-Master $script:RowId); [void](Exit-Tc 'V-ALLMP'); $a = Stored-All
        $script:RowId = Start-Tc $StartDir
        $ok = $ok -and (Login-Ok $script:RowId $script:Port ([ref]$f)) -and (Open-Ftp $script:RowId)
        [void](Toggle-Master $script:RowId $second); [void](Exit-Tc 'V-ALLMP'); $b = Stored-All
        $script:RowId = Start-Tc $StartDir
        $ok = $ok -and (Login-Ok $script:RowId $script:Port ([ref]$f)) -and (Open-Ftp $script:RowId)
        [void](Toggle-Master $script:RowId); [void](Exit-Tc 'V-ALLMP'); $c = Stored-All
        Row 'V-ALLMP' 'VAULT' (V ($ok -and $a -eq (All 'E 4') -and $b -eq (All 'E 4') -and $c -eq (All 'S 3'))) ("logins {0}; set [{1}]; changed [{2}]; removed [{3}]" -f $ok, $a, $b, $c)
    }
    $script:Master = $first
    Run-Case 'V-NODPAPI' 'pw' {
        $env:TC_DEBUG_NO_DPAPI = '1'
        try {
            Set-Bookmark $script:Port 0 (UnHex (Vault @('new', $Master, $Password))) 'PasswordE'
            Set-Ftp (UnHex (Vault @('new', $Master, 'ftp-secret'))) (UnHex (Vault @('new', $Master, 'proxy-secret'))) 'PasswordE'
            [void](New-Item -Path $PwdKey -Force)
            Set-ItemProperty -Path $PwdKey -Name 'Use Master Password' -Value 1 -Type DWord
            Set-ItemProperty -Path $PwdKey -Name 'Master Password Check' -Value (UnHex (Vault @('new', $Master, 'check'))) -Type Binary
            $script:RowId = Start-Tc $StartDir; $f = ''
            $ok = (Login-Ok $script:RowId $script:Port ([ref]$f)) -and (Open-Ftp $script:RowId)
            [void](Toggle-Master $script:RowId $second); [void](Exit-Tc 'V-NODPAPI'); $a = Stored-All
            $script:RowId = Start-Tc $StartDir
            $ok = $ok -and (Login-Ok $script:RowId $script:Port ([ref]$f)) -and (Open-Ftp $script:RowId)
            $box = Toggle-Master $script:RowId; [void](Exit-Tc 'V-NODPAPI'); $b = Stored-All
            $use = Reg-Val $PwdKey 'Use Master Password'
            Row 'V-NODPAPI' 'VAULT' (V ($ok -and $a -eq (All 'E 4') -and $b -eq (All 'E 4') -and $use -eq 1)) ("logins {0}; changed [{1}]; after the refused removal [{2}], in use {3}, box '{4}'" -f $ok, $a, $b, $use, $box)
        }
        finally { Remove-Item Env:TC_DEBUG_NO_DPAPI -ErrorAction SilentlyContinue }
    }
    $script:Master = $first
    Run-Case 'V-TWO' 'pw' {
        $o = Vault @('old', $Master, $Password)
        Set-Bookmark $script:Port 0 (UnHex $o[0]) 'PasswordE'
        [void](New-Item -Path $PwdKey -Force)
        Set-ItemProperty -Path $PwdKey -Name 'Use Master Password' -Value 1 -Type DWord
        Set-ItemProperty -Path $PwdKey -Name 'Master Password Verifier' -Value (UnHex $o[1]) -Type Binary
        Set-ItemProperty -Path $PwdKey -Name 'Master Password Check' -Value (UnHex (Vault @('new', 'an-older-one', 'check'))) -Type Binary
        $script:RowId = Start-Tc $StartDir; $f = ''
        $ok = Login-Ok $script:RowId $script:Port ([ref]$f); [void](Exit-Tc 'V-TWO')
        $st = Read-Blob (Bm 'PasswordE') $Master; $old = $null -ne (Reg-Val $PwdKey 'Master Password Verifier')
        $chk = Read-Blob (Reg-Val $PwdKey 'Master Password Check') $Master
        Row 'V-TWO' 'VAULT' (V ($ok -and $st -eq ('4 ' + $Password) -and -not $old -and $chk -match '^4 [^!]')) ("login {0}; stored '{1}'; old record left {2}; the new record opens with the current password: {3}; {4}" -f $ok, $st, $old, ($chk -match '^4 [^!]'), $f)
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace); $nf++ }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($WorkDir)) { [IO.Directory]::Delete($WorkDir, $true) } } catch { Out ('Fixture not deleted: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf += @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ("Rows: PASS {0}, FAIL {1}; registry restored+identical: {2}" -f $np, $nf, $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
