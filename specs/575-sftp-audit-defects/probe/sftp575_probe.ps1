<#
.SYNOPSIS
    Feature 575: SFTP with a server that misbehaves (server575.py, in memory, no Docker), measured in the program.
.DESCRIPTION
    Portable edition on the hidden desktop (tools\run_on_hidden_desktop.ps1). The boxes and the settings are those of the probe of feature
    573, whose functions this script takes over. Every row compares what both sides hold afterwards; the numbers are points of the item.
    An older program: most rows fail (negative control: specs\575-...\fix-log.md names them).
.EXAMPLE
    powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc575\gui.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\575-sftp-audit-defects\probe\sftp575_probe.ps1 -Exe <...>_portable\tandemcommander.exe -OutDir %TEMP%\tc575\gui_out -Data %TEMP%\tc575\gui_data"
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir, [Parameter(Mandatory = $true)][string]$Data,
      [string]$Only = '', [int]$Port = 22575)
$dir573 = Join-Path $PSScriptRoot '..\..\573-sftp-libssh\probe'
. (Join-Path $PSScriptRoot '..\..\550-dark-calmer-panel\probe\lib550.ps1')
$Data = [IO.Path]::GetFullPath($Data); $RelayPort = $Port
$text573 = [IO.File]::ReadAllText((Join-Path $dir573 'sftp573_probe.ps1'))
$from = $text573.IndexOf('if (Test-Path -LiteralPath $Data)'); $to = $text573.IndexOf('$names = @()')
if ($from -lt 0 -or $to -lt $from) { Write-Output 'NOT RUN: the probe of 573 has another shape'; exit 3 }
. ([scriptblock]::Create($text573.Substring($from, $to - $from).Replace('$PSScriptRoot', "'" + $dir573 + "'")))
$Root = "sftp://tester@127.0.0.1:$Port"
$Numbers = $Data + '\numbers.txt'; $env:TC_SFTP_PROBE_NUMBERS = $Numbers
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
public static class W575
{
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] public static extern bool CreateSymbolicLinkW(string link, string target, uint flags);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint ms, out IntPtr r);
    public static long Ask(IntPtr h, uint m, long w, long l) { IntPtr r; return SendMessageTimeoutW(h, m, (IntPtr)w, (IntPtr)l, 0, 15000, out r) == IntPtr.Zero ? -1 : (long)r; }
}
'@

# ---- the server: one line of JSON each way
$script:Ctl = $null
function Srv([hashtable]$What) {
    if (-not $script:Ctl) { $c = New-Object Net.Sockets.TcpClient('127.0.0.1', ($Port + 1)); $s = $c.GetStream(); $script:Ctl = @((New-Object IO.StreamReader($s)), (New-Object IO.StreamWriter($s))) }
    $script:Ctl[1].WriteLine((ConvertTo-Json $What -Compress -Depth 6)); $script:Ctl[1].Flush()
    return (ConvertFrom-Json $script:Ctl[0].ReadLine())
}
function Put([string]$Path, [string]$Text, [long]$Time = 1000000000) { [void](Srv @{ do = 'put'; path = $Path; text = $Text; time = $Time }) }
function Fault([hashtable]$F) { $F['do'] = 'fault'; [void](Srv $F) }
function Tree { return (Srv @{ do = 'tree' }) }
function Node([string]$Path) { return (Tree).$Path }
function Sha([byte[]]$B) { $h = [Security.Cryptography.SHA256]::Create(); return (([BitConverter]::ToString($h.ComputeHash($B)) -replace '-', '').ToLower().Substring(0, 16)) }
function Sha-Text([string]$T) { return (Sha ([Text.Encoding]::ASCII.GetBytes($T))) }
function Sha-File([string]$F) { if ([IO.File]::Exists($F)) { return (Sha ([IO.File]::ReadAllBytes($F))) } else { return 'none' } }
function Text-Of([string]$F) { if ([IO.File]::Exists($F)) { return [IO.File]::ReadAllText($F) } else { return '<none>' } }
function Here { return (@([IO.Directory]::GetFiles($InDir, '*', 'AllDirectories') | ForEach-Object { $_.Substring($InDir.Length + 1) } | Sort-Object) -join ', ') }
function There([string]$Under = '/') { return (@((Tree).PSObject.Properties | Where-Object { $_.Name.StartsWith($Under) -and $_.Value.kind -ne 'd' } | ForEach-Object { $_.Name }) -join ', ') }
# these three take the places of those of 573, which work with its container
function Line([string]$Mode) { }
function Fresh {
    [void](Srv @{ do = 'reset' })
    foreach ($d in $InDir, $OutFiles) { foreach ($x in [IO.Directory]::GetDirectories($d)) { [IO.Directory]::Delete($x, $true) }; foreach ($f in [IO.Directory]::GetFiles($d)) { [IO.File]::Delete($f) } }
    if ([IO.File]::Exists($Numbers)) { [IO.File]::Delete($Numbers) }
}
${function:Answer-573} = ${function:Answer-One}
function Answer-One([IntPtr]$H, $R) { # the Copy dialog comes again after a wrong target
    if (@([Drv098f]::Kids($H) | Where-Object { [Drv098f]::Cls($_) -eq 'ComboBox' -and [Drv098f]::IsWindowVisible($_) }).Count) { Close-Win $H; return $true }
    if ($script:LookAt) { $d = Buttons $H | Where-Object { ([P550]::GetWindowLongW($_, -16) -band 0xF) -eq 1 } | Select-Object -First 1; if ($d) { $script:Default = [Drv098f]::GetDlgCtrlID($d) } }
    return (Answer-573 $H $R)
}
function All([int]$Id) { Post-Cmd (Get-Main $Id) 842; Start-Sleep -Milliseconds 300 }
function Start-Op([int]$Id, [int]$Cmd, [string]$Target = '') {
    $d = Open-ByCmd $Id $Cmd; if ($d -eq [IntPtr]::Zero) { throw 'the dialog did not open' }
    if ($Target) { $c = Find-Ctl $d 210; if ($c -eq [IntPtr]::Zero) { $c = [Drv098f]::Kids($d) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' } | Select-Object -First 1 }; [void][Drv098f]::SetText($c, $Target, 5000) }
    Click-Ok $d
}
# everything in the folder 'remote' down or up: 727 = copy, 728 = move; the button of 'pick' answers every question
function Do-All([int]$Id, [string]$Remote, [string]$Way, [int]$Cmd = 727, [int[]]$Pick = @(6, 1), [double]$Seconds = 40) {
    [void](Panels $Id ($Root + $Remote) $Way); All $Id; [void](Srv @{ do = 'log' }); $script:Pick = $Pick; Start-Op $Id $Cmd
    return (Settle $Id $Seconds)
}
function Window([int]$Id, [double]$Seconds = 6) { $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt $Seconds) { $w = @(Others $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and (Child $_ 724) -ne [IntPtr]::Zero }); if ($w.Count) { return $w[0] }; Start-Sleep -Milliseconds 20 }; return [IntPtr]::Zero }

try {
    foreach ($d in $StartDir, $InDir, $OutFiles) { [void][IO.Directory]::CreateDirectory($d) }
    $script:Relay = Start-Process -FilePath 'python' -ArgumentList @('-P', ('"{0}"' -f (Join-Path $PSScriptRoot 'server575.py')), $Port, ($Port + 1)) -PassThru -WindowStyle Hidden -RedirectStandardOutput ($Data + '\server.log') -RedirectStandardError ($Data + '\server.err')
    $sw = [Diagnostics.Stopwatch]::StartNew(); while (-not $script:Ctl) { try { [void](Srv @{ do = 'reset' }) } catch { if ($sw.Elapsed.TotalSeconds -gt 20) { throw 'the server did not start' }; Start-Sleep -Milliseconds 200 } }
    Put '/d/a.txt' 'x'
    Make-Master
    $id = Start-With @{} $StartDir
    try { [void](Go $id ($Root + '/d')) } finally { Stop-P $id }
    $script:Trusted = "`r`n" + (([regex]::Split([IO.File]::ReadAllText($Reg), '(?m)^(?=\[)') | Where-Object { $_ -match '^\[[^\]]*\\Plugins Configuration\\SFTP\\Known Hosts' }) -join '') + "`r`n"
    if ($script:Trusted.Length -lt 50) { throw 'the key of the server was not stored' }

    # ---- 1: a resume only behind the same beginning
    Row 'RESUME-SAME' { param($id)
        [void](Srv @{ do = 'put'; path = '/d/big.bin'; size = 300000; seed = 1 }); [void](Srv @{ do = 'save'; file = "$InDir\big.bin"; size = 300000; seed = 1; first = 100000 })
        $script:LookAt = $true; $script:Default = 0; $s = Do-All $id '/d' 'down'; $script:LookAt = $false
        Check 'RESUME-SAME' ($s.Texts.Count -eq 1 -and $s.Texts[0] -match 'looks like the beginning' -and $script:Default -eq 2 -and (Sha-File "$InDir\big.bin") -eq (Node '/d/big.bin').sha) ("default button {0} (2 = Cancel); whole: {1}; {2}" -f $script:Default, ((Sha-File "$InDir\big.bin") -eq (Node '/d/big.bin').sha), (Say $s))
    }
    Row 'RESUME-OTHER' { param($id)
        [void](Srv @{ do = 'put'; path = '/d/big.bin'; size = 300000; seed = 1 }); [void](Srv @{ do = 'save'; file = "$InDir\big.bin"; size = 300000; seed = 2; first = 100000 })
        $s = Do-All $id '/d' 'down'
        Check 'RESUME-OTHER' ($s.Texts.Count -eq 1 -and $s.Texts[0] -match 'already exists|Overwrite file' -and (Sha-File "$InDir\big.bin") -eq (Node '/d/big.bin').sha) ("the local part is of another file; whole afterwards: {0}; {1}" -f ((Sha-File "$InDir\big.bin") -eq (Node '/d/big.bin').sha), (Say $s))
    }
    Row 'RESUME-CUT' { param($id) # the file there becomes shorter than the local part after the first comparison (since 576 there is no second close before the reading)
        [void](Srv @{ do = 'put'; path = '/d/big.bin'; size = 300000; seed = 1 }); [void](Srv @{ do = 'save'; file = "$InDir\big.bin"; size = 300000; seed = 1; first = 100000 }); Fault @{ cut = @{ '/d/big.bin' = @(1, 50000) } }
        $s = Do-All $id '/d' 'down'; $l = (New-Object IO.FileInfo("$InDir\big.bin")).Length
        Check 'RESUME-CUT' ($s.Texts.Count -eq 2 -and $s.Texts[1] -match 'confirmed complete' -and $l -eq 100000 -and (Node '/d/big.bin').size -eq 50000) ("here {0} bytes, there {1}; {2}" -f $l, (Node '/d/big.bin').size, (Say $s))
    }
    # ---- 20: "skip the rest" holds for the question of resuming too
    Row 'SKIP-REST' { param($id)
        Put '/d/a.txt' 'AAA'; Put '/d/b.txt' 'BBB'; [void](Srv @{ do = 'put'; path = '/d/c.bin'; size = 300000; seed = 1 })
        [IO.File]::WriteAllText("$InDir\a.txt", 'a'); [IO.File]::WriteAllText("$InDir\b.txt", 'b'); [void](Srv @{ do = 'save'; file = "$InDir\c.bin"; size = 300000; seed = 1; first = 100000 })
        $s = Do-All $id '/d' 'down' 727 @(2)
        Check 'SKIP-REST' ($s.Texts.Count -eq 1 -and (Text-Of "$InDir\a.txt") -eq 'a' -and (New-Object IO.FileInfo("$InDir\c.bin")).Length -eq 100000) (Say $s)
    }
    # ---- 2: names with a slash
    Row 'SLASH' { param($id)
        Put '/d/good.txt' 'GOOD'; Put '/evil.txt' 'EVIL'; Fault @{ extra = @{ '/d' = @('x/../../evil.txt', '/evil.txt', 'sub/evil.txt') } }
        $s = Do-All $id '/d' 'down'; $log = Srv @{ do = 'log' }; $out = @([IO.Directory]::GetFiles($Data, 'evil*', 'AllDirectories')).Count
        Check 'SLASH' ((Here) -eq 'good.txt' -and $out -eq 0 -and -not @($log | Where-Object { $_ -match 'evil' }).Count -and -not $s.Texts.Count) ("here: {0}; asked about evil.txt {1}x; {2}" -f (Here), @($log | Where-Object { $_ -match 'evil' }).Count, (Say $s))
    }
    # ---- 3: a folder that becomes a link while it is moved
    Row 'MOVE-SWAPPED' { param($id)
        Put '/mv/d/a.txt' 'AAA'; Put '/other/keep1.txt' 'K1'; Put '/other/keep2.txt' 'K2'; Fault @{ swap = @{ '/mv/d' = @(1, '/other') }; deny_list = @{ '/mv/d' = 1 } }
        $s = Do-All $id '/mv' 'down' 728
        Check 'MOVE-SWAPPED' ((There '/other') -eq '/other/keep1.txt, /other/keep2.txt' -and (Here) -notmatch 'keep') ("in the other folder: {0}; here: {1}; asked: {3}; {2}" -f (There '/other'), (Here), (Say $s), ((Srv @{ do = 'log' }) -join ', '))
    }
    # ---- 4: a local file that appears while the server is asked
    Row 'APPEARED' { param($id)
        Put '/d/a.txt' 'SERVER'; Fault @{ on_open = @{ '/d/a.txt' = @("$InDir\a.txt", 'MINE') } }
        $s = Do-All $id '/d' 'down' 727 @(7)
        Check 'APPEARED' ((Text-Of "$InDir\a.txt") -eq 'MINE' -and $s.Texts.Count -eq 1 -and $s.Texts[0] -match 'already exists|Overwrite file') ("the file holds {0}; {1}" -f (Text-Of "$InDir\a.txt"), (Say $s))
    }
    # ---- 5: the replacing rename is refused
    Row 'RENAME-REFUSED' { param($id)
        Put '/up/f.txt' 'OLD'; [IO.File]::WriteAllText("$OutFiles\f.txt", 'NEW'); Fault @{ deny_posix = $true }
        $s = Do-All $id '/up' 'up'; $log = Srv @{ do = 'log' }
        Check 'RENAME-REFUSED' ((Node '/up/f.txt').sha -eq (Sha-Text 'OLD') -and -not @($log | Where-Object { $_ -eq 'remove /up/f.txt' }).Count -and $s.Texts.Count -ge 2) ("the old file is whole: {0}; on the server: {1}; {2}" -f ((Node '/up/f.txt').sha -eq (Sha-Text 'OLD')), (There '/up'), (Say $s))
    }
    # ---- 6: two local files, one file of the server
    Row 'UP-SAME' { param($id)
        Put '/up/a.txt' 'old'; [void](Srv @{ do = 'link'; path = '/up/b.txt'; to = 'a.txt' }); [IO.File]::WriteAllText("$OutFiles\a.txt", 'AAA'); [IO.File]::WriteAllText("$OutFiles\b.txt", 'BBB')
        $s = Do-All $id '/up' 'up' 728; $left = @([IO.Directory]::GetFiles($OutFiles) | ForEach-Object { [IO.Path]::GetFileName($_) }) -join ', '; $b = Node '/up/b.txt'
        $kept = (Node '/up/a.txt').sha -eq (Sha-Text 'AAA') -and ($left -eq 'b.txt' -or ($b.kind -eq 'f' -and $b.sha -eq (Sha-Text 'BBB')))
        Check 'UP-SAME' $kept ("a.txt there is ours: {0}; b.txt there is a {1}; left here: {2}; {3}" -f ((Node '/up/a.txt').sha -eq (Sha-Text 'AAA')), $b.kind, $left, (Say $s))
    }
    Row 'UP-FOLD' { param($id) # the folder there is a link to the other one
        [void](Srv @{ do = 'dir'; path = '/up/one' }); [void](Srv @{ do = 'link'; path = '/up/two'; to = 'one' }); foreach ($n in 'one', 'two') { [void][IO.Directory]::CreateDirectory("$OutFiles\$n"); [IO.File]::WriteAllText("$OutFiles\$n\f.txt", $n) }
        $s = Do-All $id '/up' 'up' 728; $left = Text-Of "$OutFiles\two\f.txt"
        Check 'UP-FOLD' ((Node '/up/one/f.txt').sha -eq (Sha-Text 'one') -and $left -eq 'two' -and $s.Texts.Count -ge 1) ("the first file is there: {0}; the second stays here: {1}; {2}" -f ((Node '/up/one/f.txt').sha -eq (Sha-Text 'one')), $left, (Say $s))
    }
    # the source of a move is another file when it is to be removed: a program here, another user there
    Row 'UP-CHANGED' { param($id)
        Put '/up/c.txt' 'old'; [void](Srv @{ do = 'link'; path = '/up/b.txt'; to = 'c.txt' }); [IO.File]::WriteAllText("$OutFiles\b.txt", 'BBB'); Fault @{ here_at = @{ 'realpath /up/b.txt' = @("$OutFiles\b.txt", 'NEW') } }
        $s = Do-All $id '/up' 'up' 728
        Check 'UP-CHANGED' ((Node '/up/c.txt').sha -eq (Sha-Text 'BBB') -and (Text-Of "$OutFiles\b.txt") -eq 'NEW' -and $s.Texts.Count -eq 2) ("there: {0}; here: {1}; {2}" -f ((Node '/up/c.txt').sha -eq (Sha-Text 'BBB')), (Text-Of "$OutFiles\b.txt"), (Say $s))
    }
    Row 'DOWN-CHANGED' { param($id)
        Put '/d/a.txt' 'AAA'; Fault @{ renew = @{ '/d/a.txt' = 'NEW' } }
        $s = Do-All $id '/d' 'down' 728
        Check 'DOWN-CHANGED' ((Text-Of "$InDir\a.txt") -eq 'AAA' -and (There '/d') -eq '/d/a.txt' -and $s.Texts.Count -eq 1) ("here: {0}; still there: {1}; {2}" -f (Text-Of "$InDir\a.txt"), (There '/d'), (Say $s))
    }
    # ---- 7: two folders that are one on this computer
    Row 'TWO-DIRS' { param($id)
        Put '/d/Dir/x.txt' 'X'; Put '/d/dir/y.txt' 'Y'
        $s = Do-All $id '/d' 'down' 728
        Check 'TWO-DIRS' (((Here) -eq 'Dir\x.txt' -and (There '/d') -eq '/d/dir/y.txt' -or (Here) -eq 'dir\y.txt' -and (There '/d') -eq '/d/Dir/x.txt') -and $s.Texts.Count -eq 1) ("here: {0}; still there: {1}; {2}" -f (Here), (There '/d'), (Say $s))
    }
    # ---- 8: dates
    Row 'DATE-DOWN' { param($id)
        Put '/d/a.txt' 'AAA' 1111111111; Put '/d/b.txt' 'BBB' 4000000000; [IO.File]::WriteAllText("$InDir\b.txt", 'old')
        $s = Do-All $id '/d' 'down'; $e = New-Object DateTime(1970, 1, 1, 0, 0, 0, ([DateTimeKind]::Utc)); $t = @('a', 'b' | ForEach-Object { [long]([IO.File]::GetLastWriteTimeUtc("$InDir\$_.txt") - $e).TotalSeconds }) -join ' '
        Check 'DATE-DOWN' ($t -eq '1111111111 4000000000') ("a new and a replaced file have the dates {0}; {1}" -f $t, (Say $s))
    }
    Row 'DATE-UP' { param($id)
        foreach ($n in 'a', 'b', 'c') { [IO.File]::WriteAllText("$OutFiles\$n.txt", $n) }; $e = New-Object DateTime(1970, 1, 1, 0, 0, 0, ([DateTimeKind]::Utc)); [IO.File]::SetLastWriteTimeUtc("$OutFiles\a.txt", $e.AddSeconds(1111111111)); [IO.File]::SetLastWriteTimeUtc("$OutFiles\b.txt", $e.AddSeconds(1222222222)); [IO.File]::SetLastWriteTimeUtc("$OutFiles\c.txt", $e.AddSeconds(-100000)); Put '/up/b.txt' 'old'
        $s = Do-All $id '/up' 'up'; $t = '{0} {1}' -f (Node '/up/a.txt').time, (Node '/up/b.txt').time; $log = @(Srv @{ do = 'log' } | Where-Object { $_ -match '^time' -and $_ -match 'c\.txt' }).Count
        Check 'DATE-UP' ($t -eq '1111111111 1222222222' -and $log -eq 0 -and (Node '/up/c.txt').size -eq 1 -and $s.Texts.Count -eq 1) ("a new and a replaced file have the dates {0}; a date before 1970 was sent {1}x; {2}" -f $t, $log, (Say $s))
    }
    Row 'DATE-REFUSED' { param($id)
        [IO.File]::WriteAllText("$OutFiles\a.txt", 'AAA'); [void](Srv @{ do = 'dir'; path = '/up' }); Fault @{ deny_time = $true }; $s = Do-All $id '/up' 'up' 728
        Check 'DATE-REFUSED' ((Node '/up/a.txt').size -eq 3 -and -not $s.Texts.Count -and -not [IO.File]::Exists("$OutFiles\a.txt")) (Say $s)
    }
    # ---- 9: streams
    foreach ($yes in $false, $true) {
        $n = 'STREAMS-' + $(if ($yes) { 'YES' } else { 'NO' })
        Row $n { param($id)
            [void](Srv @{ do = 'dir'; path = '/up' }); [IO.File]::WriteAllText("$OutFiles\a.txt", 'AAA'); Set-Content -LiteralPath "$OutFiles\a.txt" -Stream 'note' -Value 'mine'; [IO.File]::WriteAllText("$OutFiles\b.txt", 'BBB'); Set-Content -LiteralPath "$OutFiles\b.txt" -Stream 'Zone.Identifier' -Value "[ZoneTransfer]`r`nZoneId=3"
            $s = Do-All $id '/up' 'up' 728 $(if ($yes) { @(6) } else { @(7) })
            Check $n ($s.Texts.Count -eq 1 -and $s.Texts[0] -match 'note' -and (There '/up') -eq '/up/a.txt, /up/b.txt' -and [IO.File]::Exists("$OutFiles\a.txt") -ne $yes -and -not [IO.File]::Exists("$OutFiles\b.txt")) ("a.txt is still here: {0}; on the server: {1}; {2}" -f [IO.File]::Exists("$OutFiles\a.txt"), (There '/up'), (Say $s))
        }
    }
    # ---- 17: F3 shows what the file holds now
    Row 'VIEW' { param($id)
        function See { $w = Open-ByCmd $id 742 15; Start-Sleep -Milliseconds 500; $c = [Drv098f]::Cls($w); [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 500; return ('{0} {1}' -f $c, @(Srv @{ do = 'log' } | Where-Object { $_ -eq 'open /d/a.dat' }).Count) }
        Put '/d/a.dat' 'one!'; [void](Go $id ($Root + '/d')); Item $id 1; [void](Srv @{ do = 'log' }); $r = @(See); $r += See
        Put '/d/a.dat' 'two!'; Post-Cmd (Get-Main $id) 740; $s = Settle $id 20; Item $id 1; [void](Srv @{ do = 'log' }); $r += See
        Put '/d/a.dat' 'three!'; $r += See; $n = ($r | ForEach-Object { ($_ -split ' ')[-1] }) -join ' '
        Check 'VIEW' ($n -eq '1 0 1 1' -and ($r -join ' ') -notmatch '32770') ("the file was read: first view, again, after a refresh, after a change: {0} (1 0 1 1); windows: {1}" -f $n, ($r -join ', '))
    }
    Row 'VIEW-EARLY' { param($id)
        Put '/d/a.dat' 'a text that is longer'; Fault @{ early = @{ '/d/a.dat' = 5 } }; [void](Go $id ($Root + '/d')); Item $id 1; Post-Cmd (Get-Main $id) 742; Start-Sleep -Milliseconds 800; $s = Settle $id 8
        Check 'VIEW-EARLY' ($s.Texts.Count -eq 1 -and $s.Texts[0] -match 'confirmed complete') (Say $s)
    }
    Row 'VIEW-BYTES' { param($id) # a name that is no UTF-8
        Put '/d/caf<E9>.dat' 'text'; [void](Go $id ($Root + '/d')); Item $id 1; [void](Srv @{ do = 'log' }); $w = Open-ByCmd $id 742 15; Start-Sleep -Milliseconds 500; $c = [Drv098f]::Cls($w)
        $n = @(Srv @{ do = 'log' } | Where-Object { $_ -match '^open /d/caf' }).Count; [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        Check 'VIEW-BYTES' ($n -eq 1 -and $w -ne [IntPtr]::Zero -and $c -ne '#32770') ("the file was read {0}x; window: {1} {2}" -f $n, $c, (WinDesc $w))
    }
    Row 'NAME-BYTES' { param($id)
        Put '/d/<E9>x/in<E9>.dat' 'text'; $s = Do-All $id '/d' 'down' 728; $e = [string][char]0xE9
        Check 'NAME-BYTES' ((Here) -eq ("{0}x\in{0}.dat" -f $e) -and (There '/d') -eq '' -and -not $s.Texts.Count) ("here: {0}; still there: '{1}'; {2}" -f (Here), (There '/d'), (Say $s))
    }
    # ---- the review of 575: what the panel shows can be old
    Row 'OLD-LISTING' { param($id)
        Put '/d/a.txt' 'AAA' 1111111111; [void](Panels $id ($Root + '/d') 'down'); Put '/d/a.txt' 'LONGER' 1222222222; All $id; Start-Op $id 728; $s = Settle $id 40
        $e = New-Object DateTime(1970, 1, 1, 0, 0, 0, ([DateTimeKind]::Utc)); $t = [long]([IO.File]::GetLastWriteTimeUtc("$InDir\a.txt") - $e).TotalSeconds
        Check 'OLD-LISTING' ((Text-Of "$InDir\a.txt") -eq 'LONGER' -and $t -eq 1222222222 -and (There '/d') -eq '' -and -not $s.Texts.Count) ("the file holds {0} of {1}; still on the server: '{2}'; {3}" -f (Text-Of "$InDir\a.txt"), $t, (There '/d'), (Say $s))
    }
    foreach ($way in 'DELETE', 'CHMOD') {
        Row "$way-SWAPPED" { param($id)
            Put '/x/d/a.txt' 'AAA'; Put '/other/keep.txt' 'K'; [void](Panels $id ($Root + '/x') 'down'); [void](Srv @{ do = 'link'; path = '/x/d'; to = '/other' }); All $id; [void](Srv @{ do = 'log' })
            if ($way -eq 'DELETE') { Post-Cmd (Get-Main $id) 729 }
            else { $d = Open-ByCmd $id 748; foreach ($c in @([Drv098f]::Kids($d) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 663 })) { [void][Drv098f]::Send($c, 0x00F5, 0, 0, 3000) }; Click-Ok $d }
            $s = Settle $id 40; $log = @(Srv @{ do = 'log' } | Where-Object { $_ -match '^(remove|rmdir|setstat|list) ' -and $_ -notmatch '^list /x$' })
            Check "$way-SWAPPED" ((There '/other') -eq '/other/keep.txt' -and -not $log.Count -and $s.Texts.Count -eq $(if ($way -eq 'DELETE') { 2 } else { 1 })) ("in the other folder: {0}; asked for: {1}; {2}" -f (There '/other'), ($log -join ', '), (Say $s))
        }
    }
    Row 'PROMPT' { param($id) # the password typed in our box answers the server's question, also one with an end of line in it
        Put '/d/a.txt' 'x'; $r = @(); $texts = @()
        foreach ($q in "Password:`n", "`r`nPassword: ", "tester's password:`t") { Fault @{ ask = $q }; $s = Go $id ($Root + '/d'); $r += '{0} {1}' -f $s.Secrets, $s.Texts.Count; $texts += $s.Texts; [void](Go $id $InDir) }
        Check 'PROMPT' (($r -join ', ') -eq '1 0, 1 0, 1 0') ("password boxes and other boxes at the three logins: {0}; {1}" -f ($r -join ', '), ($texts -join ' || '))
    }
    # ---- 18: one error is enough
    Row 'STOP-ERRORS' { param($id)
        foreach ($i in 1..8) { Put "/d/f$i.txt" 'x' }; Fault @{ deny_open = @('/d/') }; $s = Do-All $id '/d' 'down' 727 @(2)
        Check 'STOP-ERRORS' ($s.Texts.Count -eq 1) ("8 files that cannot be read, the boxes answered with Cancel: {0} box(es); {1}" -f $s.Texts.Count, $s.Texts[0])
    }
    # ---- 19: the typed target
    Row 'TARGET-MISSING' { param($id)
        Put '/d/a.txt' 'AAA'; [void](Panels $id ($Root + '/d') 'down'); All $id; Start-Op $id 727 "$InDir\new\deep"; $s = Settle $id 20
        Check 'TARGET-MISSING' ((Text-Of "$InDir\new\deep\a.txt") -eq 'AAA' -and $s.Texts.Count -eq 1 -and $s.Texts[0] -match 'create') (Say $s)
    }
    Row 'TARGET-RELATIVE' { param($id)
        Put '/d/a.txt' 'AAA'; $n = 0
        foreach ($t in 'abc575', ($Root + '/up')) { [void](Panels $id ($Root + '/d') 'down'); All $id; [void](Srv @{ do = 'log' }); Start-Op $id 727 $t; $s = Settle $id 20; $n += @(Srv @{ do = 'log' } | Where-Object { $_ -match '^open' }).Count; if ($s.Texts.Count -ne 1) { $n += 100 } }
        $made = @([IO.Directory]::GetDirectories((Split-Path -Parent $Exe), 'abc575', 'AllDirectories')).Count + @([IO.Directory]::GetDirectories($Data, 'abc575', 'AllDirectories')).Count
        Check 'TARGET-RELATIVE' ($n -eq 0 -and $made -eq 0) ("read from the server {0}x, folders made {1}; the last box: {2}" -f $n, $made, (Say $s))
    }
    # ---- 24: a link as the local file
    Row 'LINK' { param($id)
        $real = "$Data\real.txt"; [IO.File]::WriteAllText($real, 'OLD'); [void][W575]::CreateSymbolicLinkW("$InDir\a.txt", $real, 2); [void][W575]::CreateSymbolicLinkW("$InDir\b.txt", "$Data\nowhere.txt", 2); Put '/d/a.txt' 'SERVER'; Put '/d/b.txt' 'SERVER'
        $s = Do-All $id '/d' 'down'; $l = ([IO.File]::GetAttributes("$InDir\a.txt") -band 0x400) -ne 0 -and ([IO.File]::GetAttributes("$InDir\b.txt") -band 0x400) -ne 0
        Check 'LINK' ($l -and (Text-Of $real) -eq 'SERVER' -and -not [IO.File]::Exists("$Data\nowhere.txt") -and $s.Texts.Count -eq 2) ("both are links: {0}; the file behind holds {1}; {2}" -f $l, (Text-Of $real), (Say $s))
    }
    Row 'LINK-FAILED' { param($id)
        $real = "$Data\real.txt"; [IO.File]::WriteAllText($real, 'OLD'); [void][W575]::CreateSymbolicLinkW("$InDir\a.txt", $real, 2); Put '/d/a.txt' 'SERVER'; Fault @{ early = @{ '/d/a.txt' = 3 } }
        $s = Do-All $id '/d' 'down'; $l = [IO.File]::Exists("$InDir\a.txt") -and ([IO.File]::GetAttributes("$InDir\a.txt") -band 0x400) -ne 0
        Check 'LINK-FAILED' ($l -and (Text-Of $real) -eq 'OLD' -and $s.Texts.Count -eq 2) ("the link is there: {0}; the file behind holds {1}; {2}" -f $l, (Text-Of $real), (Say $s))
    }
    # ---- 21: a move is stopped while the server does not answer the removal
    Row 'STOP-MOVE' { param($id)
        foreach ($i in 10..39) { Put "/d/f$i.txt" 'x' }; Fault @{ stall = 'remove' }; [void](Panels $id ($Root + '/d') 'down'); All $id; Start-Op $id 728; $w = Press $id; $s = Settle $id 30 $w; Fault @{ stall = '' }; $there = @((There '/d') -split ', ').Count
        Check 'STOP-MOVE' ((Cancelled $w $s) -and $there -ge 28) ("{0}; of 30 files {1} are still there, here {2}" -f (Say $s), $there, @((Here) -split ', ').Count)
    }
    Row 'READING' { param($id)
        foreach ($i in 1..40) { Put "/d/s$i/f.txt" 'x' }; Fault @{ delay = @{ list = 60 } }; $s = Do-All $id '/d' 'down'; $t = [IO.File]::ReadAllText($Numbers); $n = @([regex]::Matches($t, 'Reading folders[^\t]*?\((\d+)\)') | ForEach-Object { [int]$_.Groups[1].Value } | Select-Object -Unique)
        Check 'READING' ($n.Count -ge 5 -and @((Here) -split ', ').Count -eq 40) ("the window told {0} different numbers of folders, the last {1}; {2}" -f $n.Count, $(if ($n.Count) { $n[-1] } else { '-' }), (Say $s))
    }
    # ---- 25: Windows ends during a transfer ("critical": nobody is asked); what happens to the program if it is not killed at once
    Row 'END-OF-WINDOWS' { param($id)
        [void](Srv @{ do = 'put'; path = '/d/big.bin'; size = 3000000; seed = 1 }); Fault @{ delay = @{ read = 40 } }; [void](Panels $id ($Root + '/d') 'down'); All $id; Start-Op $id 727; $w = Window $id; $m = Get-Main $id
        $a = [W575]::Ask($m, 0x11, 0, 0x40000000); $b = [W575]::Ask($m, 0x16, 1, 0x40000000); $s = Settle $id 30
        Check 'END-OF-WINDOWS' ($w -ne [IntPtr]::Zero -and $a -ge 0 -and $b -ge 0 -and (Test-Alive $id) -and (Sha-File "$InDir\big.bin") -eq (Node '/d/big.bin').sha) ("the answers {0} and {1}; the program lives and the transfer ended whole: {2}; {3}" -f $a, $b, ((Sha-File "$InDir\big.bin") -eq (Node '/d/big.bin').sha), (Say $s))
    }
    # ---- 26: a click made before the window of the transfer is there
    Row 'CLICK' { param($id)
        [void](Srv @{ do = 'put'; path = '/d/big.bin'; size = 3000000; seed = 1 }); Fault @{ delay = @{ open = 300; read = 30 } }; [void](Panels $id ($Root + '/d') 'down'); $before = Get-Loc $id; All $id
        $lists = @([Drv098f]::Kids((Get-Main $id)) | Where-Object { [Drv098f]::Cls($_) -eq 'SalamanderItemsBox' -and [Drv098f]::IsWindowVisible($_) }); Start-Op $id 727
        foreach ($l in $lists) { [void][Drv098f]::PostMessageW($l, 0x0201, [IntPtr]1, [IntPtr]0x00300030); [void][Drv098f]::PostMessageW($l, 0x0202, [IntPtr]0, [IntPtr]0x00300030) }
        $w = Window $id; $s = Settle $id 30; $after = Get-Loc $id
        Check 'CLICK' ($w -ne [IntPtr]::Zero -and $after -eq $before -and $lists.Count -ge 2) ("{0} panels clicked; the active panel before: {1}, after: {2}" -f $lists.Count, $before, $after)
    }
}
catch { $fails++; Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    if ($script:Relay -and -not $script:Relay.HasExited) { Stop-Process -Id $script:Relay.Id -Force }
    Start-Sleep -Milliseconds 500
    try { [IO.Directory]::Delete($LP + $Data, $true) } catch { Out ('not removed: ' + $Data) }
    Out ("TOTAL: {0} failed" -f $fails)
}
exit $fails
