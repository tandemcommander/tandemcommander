<#
.SYNOPSIS
    Feature 573: the SFTP plug-in over libssh, measured in the program - cancel, time-out, replacing, names, speed.
.DESCRIPTION
    Portable edition (settings of its own, lib550.ps1) on the hidden desktop (tools\run_on_hidden_desktop.ps1). Needs Docker with the images
    tandem-sftp-test (OpenSSH 9.6) and tandem-sftp-test-10 (Dockerfile here); own containers tc573-gui-* on 127.0.0.1, removed at the end.
    relay573.py is the line in between: it delays, slows down or stops while the program works.
      CANCEL-*   the Close button of the wait window once; time until the main window can be used again (SC-003: 1.5 s), no message, and what
                 is left on both sides: no file under its name that is not whole, an old file untouched
      TIMEOUT-*  nobody presses anything: with "Operation Timeout" 10 s the first message comes within 12 s (SC-004) and nothing waits again
      KEEP-*     a cancel at a server that answers keeps the connection; a silent line of one panel leaves the other one usable
      REPLACE-*, RENAME-*   an existing file, with and without posix-rename on the server, refused and allowed
      NAMES      names that are not UTF-8, 255 bytes long, with a backslash or a line end
      AGREED     mlkem768x25519-sha256 in the server's own log
      SPEED      (-Speed <another program>) 200 MB both ways on a fast line and with 60 ms, the two programs in turn
    A Debug build shows the box "Detected memory leaks!"; any such box fails the row END.
.EXAMPLE
    powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc573\gui.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\573-sftp-libssh\probe\sftp573_probe.ps1 -Exe <...>_portable\tandemcommander.exe -OutDir %TEMP%\tc573\gui_out -Data %TEMP%\tc573\gui_data"
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir, [Parameter(Mandatory = $true)][string]$Data,
      [string]$Only = '', [string]$Speed = '', [int]$Rounds = 2, [int]$LineMs = 60, [int]$RelayPort = 22573, [string]$LineNames = 'fast,slow')
. (Join-Path $PSScriptRoot '..\..\550-dark-calmer-panel\probe\lib550.ps1')
$Data = [IO.Path]::GetFullPath($Data)
if (Test-Path -LiteralPath $Data) { Write-Output 'NOT RUN: -Data must be a new folder'; exit 3 }
$StartDir = $Data + '\start'; $InDir = $Data + '\in'; $OutFiles = $Data + '\out'
$K = 'HKEY_CURRENT_USER\Software\Tandem Commander\Settings'
$WaitClass = 'SalamanderSaveBits'
$Box = 'tc573-gui-' + $PID; $Home573 = '/home/tctest/p'
$fails = 0; $script:Leaks = 0; $script:Relay = $null
$Control = $Data + '\control.txt'; $RelayLog = $Data + '\relay.log'

# the press of the Close button of the wait window: the helper of feature 563
$t563 = [IO.File]::ReadAllText((Join-Path $PSScriptRoot '..\..\563-phone-close-next-picture\probe\rows563.ps1'))
$m563 = [regex]::Match($t563, "(?s)TypeDefinition @'\r?\n(using System;.{0,120}?using System\.Windows\.Forms;\r?\npublic static class W563.*?)\r?\n'@")
if (-not $m563.Success) { Write-Output 'NOT RUN: W563 not found'; exit 3 }
Add-Type -ReferencedAssemblies System.Windows.Forms -TypeDefinition $m563.Groups[1].Value
Add-Type -TypeDefinition @'
using System; using System.Diagnostics; using System.Runtime.InteropServices; using System.Threading;
// how long the main window did not answer, longest, asked all the time by a thread of its own
public static class Lag573
{
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint ms, out IntPtr r);
    static volatile bool stop; static Thread t; public static long Max;
    public static void Start(IntPtr h) { stop = false; Max = 0; t = new Thread(() => { while (!stop) { var s = Stopwatch.StartNew(); IntPtr r; SendMessageTimeoutW(h, 0, IntPtr.Zero, IntPtr.Zero, 0, 60000, out r); if (s.ElapsedMilliseconds > Max) Max = s.ElapsedMilliseconds; Thread.Sleep(20); } }); t.IsBackground = true; t.Start(); }
    public static long Stop() { stop = true; t.Join(); return Max; }
}
'@

function Check([string]$Name, [bool]$Ok, [string]$Facts) { if (-not $Ok) { $script:fails++ }; Out ('{0}  {1}: {2}' -f $(if ($Ok) { 'PASS' } else { 'FAIL' }), $Name, $Facts) }
function Want([string]$Name) { return -not $Only -or @($Only -split ',' | Where-Object { $Name -like ($_ + '*') }).Count }
function Docker-Run { $p = $ErrorActionPreference; $ErrorActionPreference = 'Continue'; try { return @(& docker.exe @args 2>&1 | ForEach-Object { "$_" }) } finally { $ErrorActionPreference = $p } }
function In-Box([string]$Name, [string]$Script) { # coded: PowerShell 5.1 loses the quotes of an argument
    $code = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($Script.Replace("`r", '')))
    return ((Docker-Run exec $Name sh -c "echo $code | base64 -d | bash") -join "`n")
}
function Start-Sshd([string]$Name, [string]$Image, [string]$Sftp = '') {
    $script:names += $Name
    $c = $(if ($Sftp) { "sed -i 's#^Subsystem.*#Subsystem sftp $Sftp#' /etc/ssh/sshd_config; " } else { '' }) + 'mkdir -p /run/sshd; exec /usr/sbin/sshd -D -e -o LogLevel=DEBUG1 -o MaxStartups=100'
    [void](Docker-Run run -d --rm --name $Name -p '127.0.0.1::22' $Image sh -c $c)
    return [int](@(Docker-Run port $Name 22/tcp)[0] -split ':')[-1]
}
function Line([string]$Mode) { # another program may just read the file
    for ($i = 0; $i -lt 50; $i++) { try { [IO.File]::WriteAllText($Control, $Mode); break } catch { Start-Sleep -Milliseconds 10 } }
    Start-Sleep -Milliseconds 60
}
function Start-Relay([int]$Port) {
    Line 'pass'; [IO.File]::WriteAllText($RelayLog, '')
    $script:Relay = Start-Process -FilePath 'python' -ArgumentList @('-I', ('"{0}"' -f (Join-Path $PSScriptRoot 'relay573.py')), $RelayPort, $Port, ('"{0}"' -f $Control), ('"{0}"' -f $RelayLog)) -PassThru -WindowStyle Hidden
    $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt 20 -and (Relay-Log) -notmatch 'ready') { Start-Sleep -Milliseconds 100 }
}
function Relay-Log { $f = New-Object IO.FileStream($RelayLog, 'Open', 'Read', 'ReadWrite'); $r = New-Object IO.StreamReader($f); $t = $r.ReadToEnd(); $r.Close(); return $t }
function Relay-Count([string]$What) { return @((Relay-Log) -split "`n" | Where-Object { $_ -match $What }).Count }

function Others([int]$Id) { return @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass }) }
# answers one box: a question about the key = trust, the password, else the button with $script:Pick or OK
function Answer-One([IntPtr]$H, $R) {
    $ids = @(Buttons $H | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) })
    if ($ids.Count -eq 0) { return $false }
    $d = WinDesc $H
    if ($d -match 'Detected memory leaks') { $script:Leaks++; $R.Texts += $d; Click (@(Buttons $H)[0]); return $true }
    if ($ids.Count -eq 1 -and $ids[0] -eq 2) { return $false }
    if ([Drv098f]::Txt($H) -eq 'Change Directory') { Close-Win $H; return $true } # shown again after a failure
    $pw = Find-Ctl $H 630
    if ($pw -ne [IntPtr]::Zero) { $R.Secrets++; if ($R.Secrets -gt 2) { Close-Win $H } else { [void][Drv098f]::SetText($pw, 'tandem123', 5000); Click-Ok $H }; return $true }
    $trust = Buttons $H | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 643 } | Select-Object -First 1
    if ($trust) { Click $trust; return $true }
    $R.Texts += ('{0:n1} s: {1}' -f ($R.Watch.ElapsedMilliseconds / 1000), $d); if ($R.First -lt 0) { $R.First = $R.Watch.ElapsedMilliseconds }
    $b = Buttons $H | Where-Object { $script:Pick -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
    if ($b) { Click $b } else { Click-Ok $H }
    return $true
}
$script:Pick = @(6, 1)
# waits until the program has had no window of its own and answered for 1.2 s; Ms = the time that began; boxes are answered
function Settle([int]$Id, [double]$Seconds = 60, $Watch = $null) {
    $r = @{ Ms = -1; First = -1; Secrets = 0; Texts = @(); Watch = $(if ($Watch) { $Watch } else { [Diagnostics.Stopwatch]::StartNew() }) }
    $from = -1; $end = $r.Watch.Elapsed.TotalSeconds + $Seconds
    while ($r.Watch.Elapsed.TotalSeconds -lt $end) {
        if (-not (Test-Alive $Id)) { $r.Texts += 'THE PROGRAM ENDED'; return $r }
        $w = Others $Id; $main = Get-Main $Id
        if (-not $w.Count -and [Drv098f]::IsWindowEnabled($main) -and [Drv098f]::Send($main, 0, 0, 0, 100)) {
            if ($from -lt 0) { $from = $r.Watch.ElapsedMilliseconds } elseif ($r.Watch.ElapsedMilliseconds - $from -gt 1200) { $r.Ms = $from; return $r }
        }
        else {
            $from = -1
            foreach ($h in @($w | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) })) { Start-Sleep -Milliseconds 120; if (Answer-One $h $r) { Start-Sleep -Milliseconds 250; break } }
        }
        Start-Sleep -Milliseconds 15
    }
    return $r
}
function Child([IntPtr]$H, [int]$CtlId) { $c = [Drv098f]::Kids($H) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId } | Select-Object -First 1; if ($c) { return $c } else { return [IntPtr]::Zero } }
# one press of Close of the wait window; the watch starts with it
function Press([int]$Id, [double]$Seconds = 15) {
    $script:PressInfo = ''; $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        $w = @(Others $Id | Where-Object { [Drv098f]::Cls($_) -eq $WaitClass })
        if ($w.Count) { Start-Sleep -Milliseconds 300; $ok = [W563]::Close($w[0], [IntPtr]::Zero, 0, 0); $script:PressInfo += ' {0} ms: {1} windows, {2}, {3}, {4}' -f $sw.ElapsedMilliseconds, $w.Count, $ok, [W563]::Moved, [W563]::Info; if ($ok -and -not [W563]::Moved) { return [Diagnostics.Stopwatch]::StartNew() } }
        # since feature 574 a copy has a window of its own: its Cancel
        $x = @(Others $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) -and (Child $_ 724) -ne [IntPtr]::Zero })
        if ($x.Count) { Start-Sleep -Milliseconds 300; $script:PressInfo += ' {0} ms: Cancel of the transfer window' -f $sw.ElapsedMilliseconds; $c = Child $x[0] 2; if ($c -ne [IntPtr]::Zero) { Click $c; return [Diagnostics.Stopwatch]::StartNew() } }
        Start-Sleep -Milliseconds 30
    }
    return $null
}
# the one message a cancelled upload may show: a silent server keeps the temporary file, and the user is told its name
function Cancelled($W, $S, [int]$Most = 1500) {
    if ($null -eq $W -or $S.Ms -lt 0) { return $false }
    if ($S.Texts.Count -eq 1 -and $S.Texts[0] -match 'a temporary file of the upload of') { return ($S.First -le $Most) }
    return ($S.Ms -le $Most -and -not $S.Texts.Count)
}
function Say($S) { return ("free after {0} ms; boxes: {1}" -f $S.Ms, $(if ($S.Texts.Count) { $S.Texts -join ' || ' } else { 'none' })) }

$Direct = ''; $Via = "sftp://tctest@127.0.0.1:$RelayPort$Home573"
function Start-Row([int]$TimeOut = 30, [string]$More = '') {
    $b = "$K\Plugins Configuration\SFTP"
    $keep = $script:Master
    $script:Master = $keep.TrimEnd() + ("`r`n`r`n[$b]`r`n`"Version`"=dword:00000002`r`n`"Operation Timeout`"=dword:{0:x8}`r`n{1}`r`n" -f $TimeOut, $More) + $script:Trusted
    # where the program goes when a refresh fails; the settings of the probe have no such folder, and the program would ask for one
    try { $id = Start-With @{ 'If Path Is Inaccessible Go To My Docs' = 'dword:00000000'; 'If Path Is Inaccessible Go To' = ('"{0}"' -f $StartDir.Replace('\', '\\')) } $StartDir } finally { $script:Master = $keep }
    return $id
}
$script:Trusted = ''
function Go([int]$Id, [string]$Path) { [void](Do-ChangeDir $Id $Path); $s = Settle $Id 60; Sync $Id; return $s }
# the left panel on the server, the right one on a local folder ('down'), or the other way round ('up'); the left one is active
function Panels([int]$Id, [string]$Remote, [string]$Way) {
    if ($Way -eq 'down') { Key $Id 0x09; [void](Go $Id $InDir); Key $Id 0x09; $s = Go $Id $Remote }
    else { [void](Go $Id $OutFiles); Key $Id 0x09; $s = Go $Id $Remote; Key $Id 0x09 }
    return $s
}
function Item([int]$Id, [int]$Down) { Key $Id 0x24; for ($i = 0; $i -lt $Down; $i++) { Key $Id 0x28 } }
# F5 and OK; the operation runs when this returns
function Copy-Item573([int]$Id) { $d = Open-ByCmd $Id 727; if ($d -eq [IntPtr]::Zero) { throw 'the Copy dialog did not open' }; Click-Ok $d }
function In-Files { return (@([IO.Directory]::GetFiles($LP + $InDir) | ForEach-Object { '{0} {1}' -f [IO.Path]::GetFileName($_), (New-Object IO.FileInfo($_)).Length }) -join ', ') }
function Fresh { # nothing of an earlier row on either side
    foreach ($f in @([IO.Directory]::GetFiles($LP + $InDir))) { [IO.File]::Delete($f) }
    [void](In-Box $Box "rm -rf $Home573/up; mkdir $Home573/up; echo OLD-CONTENT > $Home573/up/old.bin; chown -R tctest: $Home573/up")
}
function Up-Files([string]$Name = $Box) { return ((In-Box $Name "cd $Home573/up; stat -c '%n %s' * .[!.]* 2>/dev/null") -replace "`n", ', ') }
function Row([string]$Name, [scriptblock]$Body, [int]$TimeOut = 30, [string]$More = '') {
    if (-not (Want $Name)) { return }
    Fresh; Line 'pass'; $script:Pick = @(6, 1); $leaks = $script:Leaks; $id = 0
    try { $id = Start-Row $TimeOut $More; & $Body $id }
    catch { Check $Name $false ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        if ($id) {
            $sw = [Diagnostics.Stopwatch]::StartNew(); $f = Fatal-Win $id; $shown = Others $id | ForEach-Object { WinDesc $_ }
            [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); $r = @{ Secrets = 9; Texts = @(); First = -1; Watch = $sw }
            while ($sw.Elapsed.TotalSeconds -lt 40 -and (Test-Alive $id)) { foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) })) { if (Answer-One $h $r) { break } }; Start-Sleep -Milliseconds 60 }
            $script:EndSeconds = $sw.Elapsed.TotalSeconds; $alive = Test-Alive $id; if ($alive) { Kill-Mine $id }
            $bad = $alive -or $f -or $script:Leaks -ne $leaks -or $sw.Elapsed.TotalSeconds -gt 6
            if ($bad) { Check ($Name + ' END') $false ("ended by itself {0} after {1:n1} s; fatal: {2}; leak boxes {3}; boxes at the end: {4}" -f (-not $alive), $sw.Elapsed.TotalSeconds, $f, ($script:Leaks - $leaks), ($r.Texts -join ' || ')) }
        }
        Line 'pass'
    }
}

$names = @()
try {
    foreach ($d in $StartDir, $InDir, $OutFiles) { [void][IO.Directory]::CreateDirectory($d) }
    $bytes = New-Object byte[] (1 -shl 20); (New-Object Random 573).NextBytes($bytes)
    foreach ($n in 'big.bin', 'old.bin') { $f = [IO.File]::Create("$OutFiles\$n"); for ($i = 0; $i -lt 200; $i++) { $f.Write($bytes, 0, $bytes.Length) }; $f.Close() }
    $port = Start-Sshd $Box 'tandem-sftp-test'; $Direct = "sftp://tctest@127.0.0.1:$port$Home573"
    [void](In-Box $Box "mkdir -p $Home573/one $Home573/many $Home573/ren $Home573/other $Home573/up; cd $Home573; head -c 209715200 /dev/urandom > one/big.bin; head -c 30000000 /dev/urandom > other/view.txt; cd many; seq -f 'file-with-a-longer-name-%06g.txt' 1 40000 | xargs touch; cd ..; chown -R tctest: $Home573")
    Start-Relay $port
    Make-Master
    # the key of the server is stored once, so that no row is asked about it
    $id = Start-With @{} $StartDir
    try { [void](Go $id ($Direct + '/other')); [void](Go $id $StartDir); [void](Go $id ($Via + '/other')) } finally { Stop-P $id }
    $script:Trusted = "`r`n" + (([regex]::Split([IO.File]::ReadAllText($Reg), '(?m)^(?=\[)') | Where-Object { $_ -match '^\[[^\]]*\\Plugins Configuration\\SFTP\\Known Hosts' }) -join '') + "`r`n"
    if ($script:Trusted.Length -lt 50) { throw 'the key of the server was not stored' }

    if ($Speed) {
        $programs = @(@('this', $Exe), @('other', [IO.Path]::GetFullPath($Speed)))
        $regs = @{}; $masters = @{}
        foreach ($p in $programs) { $Exe = $p[1]; $Reg = Join-Path (Split-Path -Parent $Exe) 'settings\tandemcommander.reg'; Make-Master; $regs[$p[0]] = $Reg; $masters[$p[0]] = $script:Master }
        $sum = @{}
        foreach ($line in $LineNames -split ',') { foreach ($round in 1..$Rounds) { foreach ($p in $programs) { foreach ($way in 'down', 'up') {
            $Exe = $p[1]; $Reg = $regs[$p[0]]; $script:Master = $masters[$p[0]]; Fresh; Line 'pass'
            $id = Start-Row 60
            try {
                [void](Panels $id ($(if ($line -eq 'fast') { $Direct } else { $Via }) + $(if ($way -eq 'down') { '/one' } else { '/up' })) $way)
                if ($line -eq 'slow') { Line ('delay ' + [int]($LineMs / 2)) }
                Item $id 1; $d = Open-ByCmd $id 727; $w = [Diagnostics.Stopwatch]::StartNew(); Click-Ok $d; $s = Settle $id 400 $w
                $size = $(if ($way -eq 'down') { In-Files } else { Up-Files })
                $key = "$line $way $($p[0])"; $mb = 200 / ($s.Ms / 1000); if (-not $sum[$key]) { $sum[$key] = @() }; $sum[$key] += $mb
                Out ('      {0} round {1}: {2:n1} MB/s; {3}; {4}' -f $key, $round, $mb, $size, (Say $s))
                if ($size -notmatch 'big.bin 209715200') { Check "SPEED $key" $false 'the file is not whole' }
            }
            finally { Stop-P $id }
        } } } }
        foreach ($line in $LineNames -split ',') { foreach ($way in 'down', 'up') {
            $a = ($sum["$line $way this"] | Measure-Object -Maximum).Maximum; $b = ($sum["$line $way other"] | Measure-Object -Maximum).Maximum
            Check "SPEED $line $way" ($a -ge 0.9 * $b) ('this {0:n1} MB/s, the other program {1:n1} MB/s (best of {2}; SC-006: at least 90 %)' -f $a, $b, $Rounds)
        } }
        return
    }

    # ---- the user stops it: connecting
    foreach ($c in @(@('CANCEL-CONNECT-SILENT', 'stall', "$Via/other"), @('CANCEL-CONNECT-KEX', 'after 60', "$Via/other"), @('CANCEL-CONNECT-LOGIN', 'after 2500', "$Via/other"),
                     @('CANCEL-CONNECT-NOBODY', 'pass', 'sftp://tctest@192.0.2.1/x'), @('CANCEL-CONNECT-NAME', 'pass', 'sftp://tctest@tc573nobody/x'))) {
        Row $c[0] { param($id)
            Line $c[1]; $before = Relay-Count 'closed by'
            [void](Do-ChangeDir $id $c[2]); $w = $null; $sw = [Diagnostics.Stopwatch]::StartNew(); $q = @{ Secrets = 0; Texts = @(); First = -1; Watch = $sw }
            # a login that is asked for the password first
            while ($sw.Elapsed.TotalSeconds -lt 4 -and ($c[0] -notlike '*-NAME' -or -not $q.Secrets)) { foreach ($h in @(Others $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) })) { [void](Answer-One $h $q) }; Start-Sleep -Milliseconds 50 }
            $w = Press $id 6; $s = $(if ($w) { Settle $id 40 $w } else { Settle $id 40 })
            Check $c[0] (Cancelled $w $s) ("pressed {0}; {1}; before the press: {2}; connections closed {3}" -f ($null -ne $w), (Say $s), ($q.Texts -join ' || '), ((Relay-Count 'closed by') - $before) + $script:PressInfo)
        }
    }
    # ---- the user stops it: listing, a single request, transfers
    Row 'CANCEL-LIST' { param($id)
        [void](Go $id "$Via/one"); Line 'stall'; [void](Do-ChangeDir $id "$Via/other"); $w = Press $id; $s = Settle $id 40 $w
        Line 'pass'; $again = Go $id "$Via/other"
        Check 'CANCEL-LIST' ((Cancelled $w $s) -and (Get-Loc $id) -like '*/other') ("{0}; then the line works again and the folder opens: {1}, asked for the password {2}x" -f (Say $s), ((Get-Loc $id) -like '*/other'), $again.Secrets)
    }
    Row 'KEEP-LONG-LIST' { param($id)
        [void](Go $id "$Via/one"); $n = Relay-Count 'connect'; Line 'delay 60'; [void](Do-ChangeDir $id "$Via/many"); $w = Press $id; $s = Settle $id 40 $w; $loc = Get-Loc $id
        Line 'pass'; $again = Go $id "$Via/other"; $more = (Relay-Count 'connect') - $n
        Check 'KEEP-LONG-LIST' ((Cancelled $w $s) -and $again.Secrets -eq 0 -and $more -eq 0 -and (Get-Loc $id) -like '*/other') ("40,000 names, 120 ms: {0}; then another folder: new connections {1}, passwords {2}" -f (Say $s), $more, $again.Secrets)
    }
    Row 'CANCEL-VIEW' { param($id)
        [void](Go $id "$Via/other"); Item $id 1; Line 'rate 400'; Post-Cmd (Get-Main $id) 742; $w = Press $id; $s = Settle $id 40 $w
        Check 'CANCEL-VIEW' (Cancelled $w $s) (Say $s)
    }
    Row 'CANCEL-RENAME' { param($id)
        [void](In-Box $Box "cd $Home573/ren; echo AAA > a.txt; rm -f b.txt c.txt; chown tctest: *"); [void](Go $id "$Via/ren"); Item $id 1
        $d = Open-ByCmd $id 754; $e = [Drv098f]::Kids($d) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) } | Select-Object -First 1
        [void][Drv098f]::SetText($e, 'c.txt', 5000); Line 'stall'; Click-Ok $d; $w = Press $id; $s = Settle $id 40 $w
        Check 'CANCEL-RENAME' (Cancelled $w $s) ("{0}; on the server: {1}" -f (Say $s), (In-Box $Box "ls $Home573/ren | tr '\n' ' '"))
    }
    # a line that only is slow loses nothing: no message, the same connection afterwards, no temporary file left
    function Kept([string]$Line, $S, [int]$New, [string]$Left) { return ($Line -eq 'stall' -or (-not $S.Texts.Count -and $New -eq 0 -and $Left -notmatch 'tcpart')) }
    foreach ($line in 'rate 3000', 'rate 200', 'rate 120', 'rate 60', 'stall') {
        $n = ($line -replace ' ', '-').ToUpper()
        Row "CANCEL-DOWN-$n" { param($id)
            [void](Panels $id "$Via/one" 'down'); Item $id 1; if ($line -ne 'stall') { Line $line } else { Line 'rate 3000' }; Copy-Item573 $id; Start-Sleep -Milliseconds 1500; if ($line -eq 'stall') { Line 'stall' }
            $c0 = Relay-Count 'connect'; $w = Press $id; $s = Settle $id 40 $w; $f = In-Files; Line 'pass'; [void](Go $id "$Via/other"); $new = (Relay-Count 'connect') - $c0
            Check "CANCEL-DOWN-$n" ((Cancelled $w $s) -and $f -notmatch 'big\.bin \d' -and (Kept $line $s $new $f)) ("{0}; local files: {1}; connections made afterwards {2}" -f (Say $s), $f, $new)
        }
        Row "CANCEL-UP-$n" { param($id)
            [void](Panels $id "$Via/up" 'up'); Item $id 1; if ($line -ne 'stall') { Line $line } else { Line 'rate 3000' }; Copy-Item573 $id; Start-Sleep -Milliseconds 1500; if ($line -eq 'stall') { Line 'stall' }
            $c0 = Relay-Count 'connect'; $w = Press $id; $s = Settle $id 40 $w; Line 'pass'; $f = Up-Files; if ($line -ne 'stall') { Key $id 0x09; [void](Go $id "$Via/other") }; $new = (Relay-Count 'connect') - $c0
            Check "CANCEL-UP-$n" ((Cancelled $w $s) -and $f -notmatch '(^|, )big\.bin' -and (Kept $line $s $new $f)) ("{0}; on the server: {1}; connections made afterwards {2}" -f (Say $s), $f, $new)
        }
        Row "CANCEL-REPLACE-$n" { param($id)
            [void](Panels $id "$Via/up" 'up'); Item $id 2; if ($line -ne 'stall') { Line $line } else { Line 'rate 3000' }; Copy-Item573 $id; Start-Sleep -Milliseconds 600
            $q = @{ Secrets = 0; Texts = @(); First = -1; Watch = [Diagnostics.Stopwatch]::StartNew() }
            while ($q.Watch.Elapsed.TotalSeconds -lt 3) { foreach ($h in @(Others $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) })) { [void](Answer-One $h $q) }; Start-Sleep -Milliseconds 50 }
            if ($line -eq 'stall') { Line 'stall' }
            $c0 = Relay-Count 'connect'; $w = Press $id; $s = Settle $id 40 $w; Line 'pass'; $f = Up-Files; $new = (Relay-Count 'connect') - $c0; $old = In-Box $Box "head -c 20 $Home573/up/old.bin | head -1"
            Check "CANCEL-REPLACE-$n" ((Cancelled $w $s) -and $old -eq 'OLD-CONTENT' -and $q.Texts.Count -eq 1 -and (Kept $line $s $new $f)) ("asked {0}x; {1}; on the server: {2}; the old file is untouched: {3}" -f $q.Texts.Count, (Say $s), $f, ($old -eq 'OLD-CONTENT'))
        }
    }
    # ---- nobody stops it: 10 s
    function Silent([string]$Name, $S, [string]$More) { $last = $S.Ms; Check $Name ($S.First -ge 0 -and $S.First -le 12000 -and $last -ge 0 -and $last -le $S.First + 4000) ("first message after {0} ms, usable after {1} ms; boxes: {2}; {3}" -f $S.First, $last, ($S.Texts -join ' || '), $More) }
    Row 'TIMEOUT-LIST' { param($id)
        [void](Go $id "$Via/one"); $n = Relay-Count 'connect'; Line 'stall'; $w = [Diagnostics.Stopwatch]::StartNew(); [void](Do-ChangeDir $id "$Via/other"); $s = Settle $id 90 $w
        $new = (Relay-Count 'connect') - $n; Line 'pass'; $loc = Get-Loc $id; $again = Go $id "$Via/other"
        Check 'TIMEOUT-LIST' ($s.First -ge 0 -and $s.First -le 12000 -and $s.Ms -ge 0 -and $s.Ms -le $s.First + 4000 -and $s.Texts.Count -eq 1 -and $new -eq 0 -and $loc -like '*/one' -and (Get-Loc $id) -like '*/other') ("first message after {0} ms, usable after {1} ms; new connections tried {2}; the panel stays in {3}; boxes: {4}" -f $s.First, $s.Ms, $new, $loc, ($s.Texts -join ' || '))
    } 10
    Row 'TIMEOUT-REFRESH' { param($id) # the panel cannot keep its listing: it connects again, but the silent server has 1.5 s for that
        [void](Go $id "$Via/other"); $n = Relay-Count 'connect'; Line 'stall'; $w = [Diagnostics.Stopwatch]::StartNew(); Post-Cmd (Get-Main $id) 740; $s = Settle $id 90 $w; $new = (Relay-Count 'connect') - $n
        Check 'TIMEOUT-REFRESH' ($s.First -ge 9000 -and $s.First -le 12000 -and $s.Ms -ge 0 -and $s.Ms -le $s.First + 4000 -and $s.Texts.Count -eq 1) ("first message after {0} ms, usable after {1} ms; new connections tried {2}; the panel is in {3}; boxes: {4}" -f $s.First, $s.Ms, $new, (Get-Loc $id), ($s.Texts -join ' || '))
    } 10
    Row 'TIMEOUT-VIEW' { param($id)
        [void](Go $id "$Via/other"); Item $id 1; Line 'rate 400'; Post-Cmd (Get-Main $id) 742; Start-Sleep -Milliseconds 2000; Line 'stall'; $w = [Diagnostics.Stopwatch]::StartNew(); $s = Settle $id 90 $w; Silent 'TIMEOUT-VIEW' $s ''
    } 10
    Row 'TIMEOUT-DOWN' { param($id)
        [void](Panels $id "$Via/one" 'down'); Item $id 1; Line 'rate 3000'; Copy-Item573 $id; Start-Sleep -Milliseconds 1500; Line 'stall'; $w = [Diagnostics.Stopwatch]::StartNew(); $s = Settle $id 90 $w; $f = In-Files
        Silent 'TIMEOUT-DOWN' $s ("local files: $f")
    } 10
    Row 'TIMEOUT-UP' { param($id)
        [void](Panels $id "$Via/up" 'up'); Item $id 1; Line 'rate 3000'; Copy-Item573 $id; Start-Sleep -Milliseconds 1500; Line 'stall'; $w = [Diagnostics.Stopwatch]::StartNew(); $s = Settle $id 90 $w
        Silent 'TIMEOUT-UP' $s ("on the server: " + (Up-Files))
    } 10
    # ---- two panels, one line silent; the keep-alive of a silent line never blocks the program
    Row 'KEEP-OTHER-PANEL' { param($id)
        [void](Go $id "$Via/one"); Key $id 0x09; [void](Go $id "$Direct/other"); Line 'stall'; [Lag573]::Start((Get-Main $id))
        Start-Sleep -Seconds 22; $lag = [Lag573]::Stop(); $s = Go $id "$Direct/ren"; $loc = Get-Loc $id
        Check 'KEEP-OTHER-PANEL' ($lag -lt 1000 -and $s.Ms -ge 0 -and $s.Ms -lt 3000 -and $loc -like '*/ren' -and -not $s.Texts.Count) ("longest time without an answer in 22 s {0} ms; the other panel opens a folder: {1}" -f $lag, (Say $s))
    } 30 "`"Keep Alive Send Every`"=dword:00000005`r`n`"Keep Alive Stop After`"=dword:00000001"
    # ---- existing files
    foreach ($c in @(@('POSIX', $Box), @('PLAIN', 'plain'))) {
        $name = $c[0]; $srv = $c[1]; $addr = $Direct
        if ($name -eq 'PLAIN' -and ((Want 'REPLACE') -or (Want 'RENAME'))) {
            $srv = $Box + '-plain'; $p2 = Start-Sshd $srv 'tandem-sftp-test' '/usr/lib/openssh/sftp-server -P posix-rename'; $addr = "sftp://tctest@127.0.0.1:$p2$Home573"
            [void](In-Box $srv "mkdir -p $Home573/up $Home573/ren; echo OLD-CONTENT > $Home573/up/old.bin; chown -R tctest: $Home573")
        }
        foreach ($yes in $false, $true) {
            $n = "REPLACE-$name-" + $(if ($yes) { 'YES' } else { 'NO' })
            Row $n { param($id)
                [void](Panels $id "$addr/up" 'up'); Item $id 2; $script:Pick = $(if ($yes) { @(6) } else { @(7) }); Copy-Item573 $id; $s = Settle $id 90; $f = Up-Files $srv; $old = In-Box $srv "head -c 12 $Home573/up/old.bin | head -1 | tr -cd 'A-Z-'"
                $good = $(if ($yes) { $f -match 'old\.bin 209715200' } else { $old -eq 'OLD-CONTENT' })
                Check $n ($good -and $f -notmatch 'tcpart' -and $s.Texts.Count -ge 1) ("{0}; on the server: {1}" -f (Say $s), $f)
            }
        }
        # a real server that ends a file early: a file of /sys says 4096 bytes and has 6. 'small' is a link longer than its file: that is no early end
        foreach ($old in $(if ($name -eq 'POSIX') { $false, $true })) {
            $n = 'SHORT-' + $(if ($old) { 'REPLACE' } else { 'NEW' })
            Row $n { param($id)
                [void](In-Box $srv "rm -rf $Home573/short; mkdir $Home573/short; cd $Home573/short; echo abc > ../small.txt; ln -s ../small.txt small; ln -s /sys/class/net/lo/mtu mtu; chown -h tctest: . *")
                if ($old) { [IO.File]::WriteAllText("$InDir\mtu", 'LOCAL-WHOLE-FILE') }
                [void](Panels $id "$addr/short" 'down'); Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 300; Copy-Item573 $id; $s = Settle $id 90
                $has = @('mtu', 'small' | ForEach-Object { $f = "$InDir\$_"; if ([IO.File]::Exists($f)) { [IO.File]::ReadAllText($f).Trim() } else { 'NOTHING' } }) -join ' / '
                $told = @($s.Texts | Where-Object { $_ -match 'confirmed complete' })
                Check $n ($has -eq $(if ($old) { 'LOCAL-WHOLE-FILE / abc' } else { '65536 / abc' }) -and $told.Count -eq 1 -and $told[0] -match 'mtu') ("the local files hold: {0}; {1}; local files: {2}" -f $has, (Say $s), (In-Files))
            }
        }
        $n = "RENAME-$name"
        Row $n { param($id)
            [void](In-Box $srv "cd $Home573/ren; rm -f *; echo AAA > a.txt; echo BBB > b.txt; chown tctest: *"); [void](Go $id "$addr/ren"); Item $id 1
            $d = Open-ByCmd $id 754; $e = [Drv098f]::Kids($d) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) } | Select-Object -First 1
            [void][Drv098f]::SetText($e, 'b.txt', 5000); Click-Ok $d; $sw = [Diagnostics.Stopwatch]::StartNew(); $q = @{ Secrets = 0; Texts = @(); First = -1; Watch = $sw }
            while ($sw.Elapsed.TotalSeconds -lt 4) { foreach ($h in @(Others $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) })) { if (@([Drv098f]::Kids($h) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) }).Count) { Close-Win $h } else { [void](Answer-One $h $q) } }; Start-Sleep -Milliseconds 50 }
            $now = In-Box $srv "cd $Home573/ren; cat a.txt b.txt | tr '\n' ' '"
            Check $n ($now.Trim() -eq 'AAA BBB' -and ($q.Texts -join ' ') -match 'already exists') ("the files hold: {0}; boxes: {1}" -f $now, ($q.Texts -join ' || '))
        }
    }
    # ---- names
    Row 'NAMES' { param($id)
        [void](In-Box $Box ("mkdir -p $Home573/names; cd $Home573/names; rm -f ./*; " + @'
p() { printf x > "$1"; }; p "$(printf 'bad\377\376.txt')"; p "$(printf 'line\nend.txt')"; p 'back\slash.txt'; p con; p dot.; p ' x'
p "$(head -c 255 /dev/zero | tr '\0' a)"; p "$(for i in $(seq 1 127); do printf '\305\276'; done)"
'@ + "`nchown -R tctest: ."))
        $on = In-Box $Box "ls $Home573/names | wc -l"; $s = Panels $id "$Direct/names" 'down'; Shoot (Get-Main $id) 'names'
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 400; Copy-Item573 $id; $c = Settle $id 60; $n = @([IO.Directory]::GetFiles($LP + $InDir)).Count
        Check 'NAMES' ($s.Ms -ge 0 -and -not $s.Texts.Count -and $c.Ms -ge 0) ("{0} names (lines) on the server; listing: {1}; copied {2} files; {3}" -f $on, (Say $s), $n, (Say $c))
    }
    # ---- the post-quantum exchange
    Row 'AGREED' { param($id)
        $srv = $Box + '-new'; $p3 = Start-Sshd $srv 'tandem-sftp-test-10'; Start-Sleep -Milliseconds 800; $s = Go $id "sftp://tctest@127.0.0.1:$p3/home/tctest"
        $log = (Docker-Run logs $srv) -join "`n"; $kex = [regex]::Match($log, 'kex: algorithm: (\S+)').Groups[1].Value; $ver = [regex]::Match($log, 'remote software version (\S+)').Groups[1].Value
        Check 'AGREED' ($kex -eq 'mlkem768x25519-sha256' -and $ver -eq 'libssh_0.12.2' -and (Get-Loc $id) -like 'sftp:*') ("the server's log: {0}; the client is {1}; {2}" -f $kex, $ver, (Say $s))
    }
}
catch { $fails++; Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    if ($script:Relay -and -not $script:Relay.HasExited) { Stop-Process -Id $script:Relay.Id -Force }
    foreach ($n in $names) { [void](Docker-Run rm -f $n) }
    Start-Sleep -Milliseconds 500
    try { [IO.Directory]::Delete($LP + $Data, $true) } catch { Out ('not removed: ' + $Data) }
    Out ("TOTAL: {0} failed" -f $fails)
}
exit $fails
