<#
.SYNOPSIS
    Feature 574: the window with the progress of an SFTP transfer, measured in the program.
.DESCRIPTION
    Portable edition on the hidden desktop (tools\run_on_hidden_desktop.ps1); Docker with the image tandem-sftp-test. The line
    (relay573.py), the boxes and the settings are those of the probe of feature 573, whose functions this script takes over.
    A Debug build writes the numbers of the window into the file TC_SFTP_PROBE_NUMBERS names (ten lines a second); the rows read them
    there, and the texts from the window. A Release build or an older program: the rows of numbers fail (negative control: WINDOW-*).
      WINDOW-*   one window from the first file to the last, for 20 files of several folders; names, "File 3 of 20", a whole at the end
      TRUE-*     the line stops in the middle: what the window says has arrived is what the other side has
      RATE-*     a line of a known speed: the speed shown and the time left are right and do not jump
      SKIP, RESUME, QUESTION-*, MOVE-*   the numbers stay right; a question is above the window and its time is not speed
      LINKS, HOLD   links, an empty file, a folder that cannot be read; the menu of the window is open meanwhile
      SHORT      a short copy shows no window
      STOP-*     Esc and the close button at a silent server; the window answers meanwhile; free within 1.5 s, no half file
      LOOK       pictures, light and dark
    -Speed <another program>   200 MB and 500 files, both ways, fast and with 60 ms, the two programs in turn (SC: at most 10 % slower)
.EXAMPLE
    powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc574\gui.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\574-sftp-progress-window\probe\sftp574_probe.ps1 -Exe <...>_portable\tandemcommander.exe -OutDir %TEMP%\tc574\gui_out -Data %TEMP%\tc574\gui_data"
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir, [Parameter(Mandatory = $true)][string]$Data,
      [string]$Only = '', [string]$Speed = '', [int]$Rounds = 2, [int]$LineMs = 60, [int]$RelayPort = 22574, [string]$Cases = '', [string]$Language = 'english')
$dir573 = Join-Path $PSScriptRoot '..\..\573-sftp-libssh\probe'
. (Join-Path $PSScriptRoot '..\..\550-dark-calmer-panel\probe\lib550.ps1')
$Data = [IO.Path]::GetFullPath($Data)
$text573 = [IO.File]::ReadAllText((Join-Path $dir573 'sftp573_probe.ps1'))
$from = $text573.IndexOf('if (Test-Path -LiteralPath $Data)'); $to = $text573.IndexOf('$names = @()')
if ($from -lt 0 -or $to -lt $from) { Write-Output 'NOT RUN: the probe of 573 has another shape'; exit 3 }
. ([scriptblock]::Create($text573.Substring($from, $to - $from).Replace('$PSScriptRoot', "'" + $dir573 + "'").Replace('tc573-gui-', 'tc574-gui-')))
$Home573 = '/home/tctest/p'
$Numbers = $Data + '\numbers.txt'; $env:TC_SFTP_PROBE_NUMBERS = $Numbers
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
public static class W574
{
    [DllImport("user32.dll")] public static extern IntPtr GetWindow(IntPtr h, uint c);
    [DllImport("user32.dll")] public static extern IntPtr GetFocus();
}
'@

# ---- what the window said
function Numbers {
    if (-not [IO.File]::Exists($Numbers)) { return @() }
    $f = $null; for ($i = 0; -not $f -and $i -lt 50; $i++) { try { $f = New-Object IO.FileStream($Numbers, 'Open', 'Read', 'ReadWrite') } catch { Start-Sleep -Milliseconds 10 } }; $r = New-Object IO.StreamReader($f, $Utf8); $t = $r.ReadToEnd(); $r.Close()
    return @($t -split "`n" | Where-Object { $_ -match "`t" } | ForEach-Object { $v = $_.Trim("`r") -split "`t"; [pscustomobject]@{ T = [long]$v[0]; Shown = [int]$v[1]; File = [int]$v[2]; Files = [int]$v[3]; FP = [int]$v[4]; TP = [int]$v[5]; Done = [long]$v[6]; Total = [long]$v[7]; Speed = [long]$v[8]; Left = [long]$v[9]; Texts = $v[10..13] } })
}
# what must hold for every transfer: never back, never over, the file's percent back only with a new file
function Broken($N) {
    $bad = @(); $p = $null
    foreach ($x in $N) {
        if ($x.TP -gt 100 -or $x.FP -gt 100) { $bad += "over 100 % at $($x.T)" }
        if ($x.Total -ge 0 -and $x.Done -gt $x.Total) { $bad += "more than all at $($x.T)" }
        if ($x.Files -ge 0 -and $x.File -gt $x.Files) { $bad += "file $($x.File) of $($x.Files)" }
        if ($p) {
            if ($x.TP -ge 0 -and $x.TP -lt $p.TP) { $bad += "the whole goes back $($p.TP) -> $($x.TP)" }
            if ($x.File -lt $p.File) { $bad += 'the number of the file goes back' }
            if ($x.File -eq $p.File -and $x.FP -ge 0 -and $x.FP -lt $p.FP) { $bad += "file $($x.File) goes back $($p.FP) -> $($x.FP)" }
        }
        $p = $x
    }
    return @($bad | Select-Object -First 4)
}
# the longest time in which the window did not look at the numbers: it is held up
function Gap($N) { $g = 0; for ($i = 1; $i -lt $N.Count; $i++) { $g = [Math]::Max($g, $N[$i].T - $N[$i - 1].T) }; return $g }
function Brief($N) { if (-not $N.Count) { return 'no numbers' }; $l = $N[-1]; return ('{0} looks, longest gap {6} ms; at the end file {1} of {2}, {3} %, {4} of {5} bytes' -f $N.Count, $l.File, $l.Files, $l.TP, $l.Done, $l.Total, (Gap $N)) }
function Whole($N, [int]$Files, [long]$Bytes) { return ($N.Count -gt 0 -and $N[-1].File -eq $Files -and $N[-1].Files -eq $Files -and $N[-1].TP -eq 100 -and $N[-1].Done -eq $Bytes -and $N[-1].Total -eq $Bytes) }
function The-Window([int]$Id) { return @(Others $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and (Child $_ 724) -ne [IntPtr]::Zero }) }
function Wait-Window([int]$Id, [double]$Seconds = 6) { $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt $Seconds) { $w = @(The-Window $Id); if ($w.Count) { return $w[0] }; Start-Sleep -Milliseconds 20 }; return [IntPtr]::Zero }
# the texts of the last look: number, name (only when it changed), amount, speed and time (the controls do not tell their text)
function Texts { $n = @(Numbers); if ($n.Count) { return ($n[-1].Texts -join ' / ') } else { return '' } }
function Boxes([int]$Id) { return @(Others $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and (Child $_ 724) -eq [IntPtr]::Zero -and [Drv098f]::IsWindowVisible($_) }) }

# ---- fixtures
function Size-Of([int]$I) { return ($I % 5) * 700000 + $I * 1000 } # 1,000 bytes to 2.8 MB, 20 files: 28,210,000
$TreeBytes = 0L; foreach ($i in 1..20) { $TreeBytes += (Size-Of $i) }
function Tree-Name([int]$I) { return ('d{0}/e{1}/file{2:d2}.bin' -f ($I % 2), ($I % 4), $I) }
function Start-574([string]$More = '') { if ([IO.File]::Exists($Numbers)) { [IO.File]::Delete($Numbers) } }
function Up-Total { return [long](In-Box $Box "find $Home573/up -type f -printf '%s\n' | awk '{s+=`$1} END {print s+0}'") }
function In-Total { $s = 0L; foreach ($f in [IO.Directory]::GetFiles($InDir, '*', 'AllDirectories')) { $s += (New-Object IO.FileInfo($f)).Length }; return $s }
function Clear-In { foreach ($d in [IO.Directory]::GetDirectories($InDir)) { [IO.Directory]::Delete($d, $true) }; foreach ($f in [IO.Directory]::GetFiles($InDir)) { [IO.File]::Delete($f) } }
# F6 and OK
function Move-Item574([int]$Id) { $d = Open-ByCmd $Id 728; if ($d -eq [IntPtr]::Zero) { throw 'the Move dialog did not open' }; Click-Ok $d }
function All-Selected([int]$Id) { Post-Cmd (Get-Main $Id) 842; Start-Sleep -Milliseconds 300 }
function Folder([string]$Name) { [void][IO.Directory]::CreateDirectory("$OutFiles\$Name") }
function Local([string]$Name, [long]$Size) { $f = [IO.File]::Create("$OutFiles\$Name"); $left = $Size; while ($left -gt 0) { $n = [int][Math]::Min($left, $bytes.Length); $f.Write($bytes, 0, $n); $left -= $n }; $f.Close() }
function Row574([string]$Name, [scriptblock]$Body) { if ((Want $Name)) { Clear-In; Start-574; Row $Name $Body; Out ('      {0}: the program closed in {1:n1} s' -f $Name, $script:EndSeconds) } }

$names = @()
try {
    foreach ($d in $StartDir, $InDir, $OutFiles) { [void][IO.Directory]::CreateDirectory($d) }
    $bytes = New-Object byte[] (1 -shl 20); (New-Object Random 574).NextBytes($bytes)
    $tree = "mkdir -p $Home573/tree $Home573/few $Home573/one $Home573/up $Home573/mv $Home573/small $Home573/many; cd $Home573;"
    foreach ($i in 1..20) { $n = Tree-Name $i; $tree += " mkdir -p tree/`$(dirname $n); head -c $(Size-Of $i) /dev/urandom > tree/$n;"; Folder ('tree/' + [IO.Path]::GetDirectoryName($n)); Local ('tree/' + $n) (Size-Of $i) }
    Folder 'few'; foreach ($i in 1..5) { $tree += " head -c 3000000 /dev/urandom > few/f$i.bin;"; Local "few/f$i.bin" 3000000 }
    $tree += ' head -c 40000000 /dev/urandom > one/big.bin; echo hi > small/a.txt;'; Folder 'one'; Local 'one/big.bin' 40000000
    Folder 'small'; Local 'small/a.txt' 100
    if ($Speed) {
        Folder 'huge'; Folder 'many'; Local 'huge/huge.bin' 209715200; $tree += ' mkdir -p huge; head -c 209715200 /dev/urandom > huge/huge.bin; for i in $(seq 1 500); do head -c 20000 /dev/urandom > many/f$i.bin; done;'
        foreach ($i in 1..500) { Local "many/f$i.bin" 20000 }
        foreach ($i in 1..200) { Folder "deep/d$i"; Local "deep/d$i/a.bin" 1000 }; $tree += ' for i in $(seq 1 200); do mkdir -p deep/d$i; head -c 1000 /dev/urandom > deep/d$i/a.bin; done;'
    }
    $port = Start-Sshd $Box 'tandem-sftp-test'; $Direct = "sftp://tctest@127.0.0.1:$port$Home573"
    [void](In-Box $Box ($tree + " chown -R tctest: $Home573"))
    Start-Relay $port
    Make-Master
    $id = Start-With @{} $StartDir
    try { [void](Go $id ($Direct + '/few')); [void](Go $id $StartDir); [void](Go $id ($Via + '/few')) } finally { Stop-P $id }
    $script:Trusted = "`r`n" + (([regex]::Split([IO.File]::ReadAllText($Reg), '(?m)^(?=\[)') | Where-Object { $_ -match '^\[[^\]]*\\Plugins Configuration\\SFTP\\Known Hosts' }) -join '') + "`r`n"
    if ($script:Trusted.Length -lt 50) { throw 'the key of the server was not stored' }
    $plain = $script:Master

    if ($Speed) {
        $programs = @(@('this', $Exe), @('other', [IO.Path]::GetFullPath($Speed)))
        $regs = @{}; $masters = @{}
        foreach ($p in $programs) { $Exe = $p[1]; $Reg = Join-Path (Split-Path -Parent $Exe) 'settings\tandemcommander.reg'; Make-Master; $regs[$p[0]] = $Reg; $masters[$p[0]] = $script:Master }
        $list = $(if ($Cases) { $Cases -split ',' } else { foreach ($l in 'fast', 'slow') { foreach ($s in 'huge', 'many') { foreach ($w in 'down', 'up') { "$l-$s-$w" } } } })
        $sum = @{}
        foreach ($case in $list) { $line, $set, $way = $case -split '-'; foreach ($round in 1..$Rounds) { foreach ($p in $(if ($round % 2) { $programs } else { $programs[1], $programs[0] })) {
            $Exe = $p[1]; $Reg = $regs[$p[0]]; $script:Master = $masters[$p[0]]; Clear-In; Fresh; Line 'pass'
            [void](In-Box $Box "rm -rf $Home573/up/*")
            $id = Start-Row 60
            try {
                if ($way -eq 'up') { [void](Go $id "$OutFiles\$set"); Key $id 0x09; [void](Go $id ($(if ($line -eq 'fast') { $Direct } else { $Via }) + '/up')); Key $id 0x09 }
                else { [void](Panels $id ($(if ($line -eq 'fast') { $Direct } else { $Via }) + "/$set") 'down') }
                if ($line -eq 'slow') { Line ('delay ' + [int]($LineMs / 2)) }
                All-Selected $id; $d = Open-ByCmd $id 727; $w = [Diagnostics.Stopwatch]::StartNew(); Click-Ok $d; $s = Settle $id 300 $w
                $size = $(if ($way -eq 'down') { In-Total } else { Up-Total }); $want = @{ huge = 209715200; many = 10000000; deep = 200000 }[$set]
                $key = "$case $($p[0])"; if (-not $sum[$key]) { $sum[$key] = @() }; $sum[$key] += $s.Ms
                Out ('      {0} round {1}: {2} ms; {3}' -f $key, $round, $s.Ms, (Say $s))
                if ($size -ne $want -or $s.Ms -lt 0) { Check "SPEED $key" $false "$size bytes instead of $want" }
            }
            finally { Stop-P $id }
        } }
            $a = ($sum["$case this"] | Measure-Object -Minimum).Minimum; $b = ($sum["$case other"] | Measure-Object -Minimum).Minimum
            Check "SPEED $case" ($a -le 1.1 * $b) ('this {0} ms, the other program {1} ms (best of {2}; at most 10 % more)' -f $a, $b, $Rounds)
        }
        return
    }

    # ---- one window for everything
    foreach ($way in 'down', 'up') {
        Row574 "WINDOW-$way" { param($id)
            if ($way -eq 'down') { [void](Panels $id "$Via/tree" 'down') } else { [void](Go $id "$OutFiles\tree"); Key $id 0x09; [void](Go $id "$Via/up"); [void](In-Box $Box "rm -f $Home573/up/*"); Key $id 0x09 }
            All-Selected $id; Line 'rate 7000'; Copy-Item573 $id; $w = Wait-Window $id; $seen = @{}; $named = @{}; $texts = @(); $handles = @{}
            $title = [Drv098f]::Txt($w); $sw = [Diagnostics.Stopwatch]::StartNew()
            while ($sw.Elapsed.TotalSeconds -lt 40) { $x = @(The-Window $id); if (-not $x.Count) { break }; $handles["$($x[0])"] = 1; Start-Sleep -Milliseconds 40 }
            $s = Settle $id 40; $n = @(Numbers); foreach ($x in $n) { $seen[$x.Texts[0]] = 1; if ($x.Texts[1]) { $named[$x.Texts[1]] = 1 }; $texts += ($x.Texts -join ' / ') }; $bad = @(Broken $n); $have = $(if ($way -eq 'down') { In-Total } else { Up-Total })
            Check "WINDOW-$way" ($w -ne [IntPtr]::Zero -and $handles.Count -eq 1 -and $title -match '\S' -and $seen.Count -ge 12 -and $named.Count -ge 12 -and (Whole $n 20 $TreeBytes) -and -not $bad.Count -and $have -eq $TreeBytes -and -not $s.Texts.Count) `
                ("'{0}', {1} window(s), {2} texts of the number, {9} names; e.g. {3}; {4}; wrong: {5}; {6} of {7} bytes on the other side; {8}" -f $title, $handles.Count, $seen.Count, $texts[[int]($texts.Count / 2)], (Brief $n), ($bad -join ', '), $have, $TreeBytes, (Say $s), $named.Count)
        }
        # ---- the line stops: what has arrived is true
        Row574 "TRUE-$way" { param($id)
            if ($way -eq 'down') { [void](Panels $id "$Via/one" 'down') } else { [void](Go $id "$OutFiles\one"); Key $id 0x09; [void](Go $id "$Via/up"); [void](In-Box $Box "rm -f $Home573/up/*"); Key $id 0x09 }
            Item $id 1; Line 'rate 5000'; Copy-Item573 $id; Start-Sleep -Milliseconds 3500; Line 'stall'; Start-Sleep -Milliseconds 1000
            $a = @(Numbers)[-1]; $have = $(if ($way -eq 'down') { In-Total } else { Up-Total }); Start-Sleep -Milliseconds 1500; $b = @(Numbers)[-1]
            # the server may hold writes it could not confirm any more: at most what was on the way (64 requests of 32 kB)
            $ok = $a.Done -eq $b.Done -and $a.Done -gt 2000000 -and $(if ($way -eq 'down') { $a.Done -eq $have } else { $a.Done -le $have -and $have - $a.Done -le 2200000 })
            Line 'pass'; $s = Settle $id 40; $n = @(Numbers)
            Check "TRUE-$way" ($ok -and (Whole $n 1 40000000) -and -not @(Broken $n).Count) ("while the line is silent: shown {0}, a second later {1}, the other side has {2}; then {3}; {4}" -f $a.Done, $b.Done, $have, (Brief $n), (Say $s))
        }
        # ---- a line of a known speed
        Row574 "RATE-$way" { param($id)
            if ($way -eq 'down') { [void](Panels $id "$Via/one" 'down') } else { [void](Go $id "$OutFiles\one"); Key $id 0x09; [void](Go $id "$Via/up"); [void](In-Box $Box "rm -f $Home573/up/*"); Key $id 0x09 }
            Item $id 1; Line 'rate 5000'; Copy-Item573 $id; $s = Settle $id 60; $n = @(Numbers); $end = $n[-1].T; $start = $n[0].T
            $mid = @($n | Where-Object { $_.T -gt $start + 3000 -and $_.T -lt $end - 500 -and $_.Speed -ge 0 }); $real = 40000000 / (($end - $start) / 1000)
            $off = @($mid | ForEach-Object { [Math]::Abs($_.Speed - $real) / $real } | Measure-Object -Maximum).Maximum
            $left = @($n | Where-Object { $_.Left -ge 0 }); $miss = @($left | Where-Object { [Math]::Abs($_.Left - ($end - $_.T) / 1000) -gt 2 + 0.25 * ($end - $_.T) / 1000 }).Count
            $jump = 0; for ($i = 1; $i -lt $left.Count; $i++) { $j = [Math]::Abs($left[$i].Left - $left[$i - 1].Left); if ($j -gt $jump) { $jump = $j } }
            Check "RATE-$way" ($mid.Count -gt 10 -and $off -lt 0.25 -and $left.Count -gt 10 -and $miss -eq 0 -and $jump -le 2 -and $left[0].T - $start -ge 300) ("the line gives {0:n0} bytes/s; shown speed off by at most {1:p0}; the time left was wrong {2}x of {3}, longest jump {4} s, first shown after {5} ms; {6}" -f $real, $off, $miss, $left.Count, $jump, ($left[0].T - $start), ((Say $s) + '; ' + (Brief $n)))
        }
        # ---- moving
        Row574 "MOVE-$way" { param($id)
            [void](In-Box $Box "rm -rf $Home573/mv; cp -r $Home573/few $Home573/mv; chown -R tctest: $Home573/mv"); Folder 'mv'; foreach ($i in 1..5) { Local "mv/f$i.bin" 3000000 }
            if ($way -eq 'down') { [void](Panels $id "$Via/mv" 'down') } else { [void](Go $id "$OutFiles\mv"); Key $id 0x09; [void](Go $id "$Via/up"); [void](In-Box $Box "rm -f $Home573/up/*"); Key $id 0x09 }
            All-Selected $id; Line 'rate 7000'; Move-Item574 $id; $w = Wait-Window $id; Start-Sleep -Milliseconds 700; $t = Texts; $s = Settle $id 60; $n = @(Numbers)
            $left = $(if ($way -eq 'down') { [int](In-Box $Box "ls $Home573/mv | wc -l") } else { @([IO.Directory]::GetFiles("$OutFiles\mv")).Count }); $have = $(if ($way -eq 'down') { In-Total } else { Up-Total })
            Check "MOVE-$way" ($t -match 'moved' -and (Whole $n 5 15000000) -and -not @(Broken $n).Count -and $left -eq 0 -and $have -eq 15000000) ("{0}; {1}; sources left {2}, arrived {3}; {4}" -f $t, (Brief $n), $left, $have, (Say $s))
        }
        # ---- a question: above the window, its time is no speed; No = skipped
        Row574 "QUESTION-$way" { param($id)
            if ($way -eq 'down') { [IO.File]::WriteAllBytes("$InDir\f3.bin", (New-Object byte[] 3000000)); [void](Panels $id "$Via/few" 'down') }
            else { [void](In-Box $Box "rm -f $Home573/up/*; echo OLD > $Home573/up/f3.bin; chown tctest: $Home573/up/*"); [void](Go $id "$OutFiles\few"); Key $id 0x09; [void](Go $id "$Via/up"); Key $id 0x09 }
            All-Selected $id; Line 'rate 2500'; Copy-Item573 $id; $w = Wait-Window $id; $sw = [Diagnostics.Stopwatch]::StartNew(); while (-not @(Boxes $id).Count -and $sw.Elapsed.TotalSeconds -lt 20) { Start-Sleep -Milliseconds 30 }
            $q = @(Boxes $id)[0]; Start-Sleep -Milliseconds 300; $before = @(Numbers)[-1]; $owner = [W574]::GetWindow($q, 4); $off = -not [Drv098f]::IsWindowEnabled($w); Start-Sleep -Milliseconds 4000; $mid = @(Numbers)[-1]
            Click (Child $q 7); Start-Sleep -Milliseconds 600; $after = @(Numbers)[-1]; $s = Settle $id 60; $n = @(Numbers); $have = $(if ($way -eq 'down') { In-Total } else { Up-Total }); $want = $(if ($way -eq 'down') { 15000000 } else { 12000004 })
            $slow = @($n | Where-Object { $_.T -gt $before.T -and $_.Speed -ge 0 -and $_.Speed -lt 0.6 * $before.Speed }).Count
            Check "QUESTION-$way" ($owner -eq $w -and $off -and $mid.Done -eq $before.Done -and $before.Speed -gt 1500000 -and $slow -eq 0 -and $n[-1].File -eq 5 -and $n[-1].Files -eq 5 -and $n[-1].TP -eq 100 -and $n[-1].Done -eq 12000000 -and -not @(Broken $n).Count -and $have -eq $want) `
                ("the box belongs to the window: {0}, the window is off: {1}; speed before the 4 s {2}, after {3}, too low {4}x; {5}; wrong: {6}; {7} bytes there; {8}" -f ($owner -eq $w), $off, $before.Speed, $after.Speed, $slow, (Brief $n), (@(Broken $n) -join ', '), $have, (Say $s))
        }
        # ---- the user stops it at a silent server: Esc, the close button
        foreach ($how in 'ESC', 'CLOSE') {
            Row574 "STOP-$how-$way" { param($id)
                if ($way -eq 'down') { [void](Panels $id "$Via/one" 'down') } else { [void](Go $id "$OutFiles\one"); Key $id 0x09; [void](Go $id "$Via/up"); [void](In-Box $Box "rm -f $Home573/up/*"); Key $id 0x09 }
                Item $id 1; Line 'rate 3000'; Copy-Item573 $id; $w = Wait-Window $id; Start-Sleep -Milliseconds 1200; Line 'stall'; [Lag573]::Start($w); Start-Sleep -Milliseconds 2500; $lag = [Lag573]::Stop()
                $sw = [Diagnostics.Stopwatch]::StartNew()
                if ($how -eq 'ESC') { [void][Drv098f]::PostMessageW((Child $w 2), 0x0100, [IntPtr]0x1B, [IntPtr]1) } else { [void][Drv098f]::PostMessageW($w, 0x0112, [IntPtr]0xF060, [IntPtr]::Zero) }
                $s = Settle $id 40 $sw; Line 'pass'; $f = $(if ($way -eq 'down') { In-Files } else { Up-Files })
                Check "STOP-$how-$way" ((Cancelled $sw $s) -and $lag -lt 250 -and $f -notmatch '(^|, )big\.bin') ("the window answered within {0} ms at the silent server; {1}; on the other side: {2}" -f $lag, (Say $s), $f)
            }
        }
    }
    # ---- resumed: the file starts where it was left
    Row574 'RESUME' { param($id)
        # (since feature 575 only what is the beginning of the server's file is continued)
        [void](In-Box $Box "head -c 24000000 $Home573/one/big.bin > /tmp/part574"); [void](Docker-Run cp ($Box + ':/tmp/part574') "$InDir\big.bin")
        [void](Panels $id "$Via/one" 'down'); Item $id 1; Line 'rate 5000'; Copy-Item573 $id; $s = Settle $id 60; $n = @(Numbers); $first = @($n | Where-Object { $_.FP -ge 0 -and $_.Done -gt 0 })[0]
        Check 'RESUME' ($s.Texts.Count -eq 1 -and $n[-1].TP -eq 100 -and $n[-1].Done -eq $n[-1].Total -and -not @(Broken $n).Count -and (In-Total) -eq 40000000 -and $first.FP -ge 60 -and @($n | Where-Object { $_.Speed -gt 12000000 }).Count -eq 0) ("first numbers of the file: {0} %, {1} bytes; highest speed {2}; {3}; {4}" -f $first.FP, $first.Done, ($n | Measure-Object -Property Speed -Maximum).Maximum, (Brief $n), (Say $s))
    }
    # ---- links, an empty file, a link that leads nowhere, a folder that cannot be read: the whole is the truth
    Row574 'LINKS' { param($id)
        [void](In-Box $Box "rm -rf $Home573/ln; mkdir -p $Home573/ln/shut; cd $Home573/ln; ln -s ../few/f1.bin a.bin; ln -s ../few folder; ln -s nowhere broken; touch empty; cp ../few/f2.bin z.bin; echo x > shut/x; chown -hR tctest: .; chown root: shut; chmod 700 shut")
        [void](Panels $id "$Via/ln" 'down'); All-Selected $id; Line 'rate 5000'; Copy-Item573 $id; $s = Settle $id 60; $n = @(Numbers)
        Check 'LINKS' ((In-Total) -eq 6000000 -and $n[-1].TP -eq 100 -and $n[-1].Done -eq 6000000 -and $n[-1].Total -eq 6000000 -and $n[-1].File -eq $n[-1].Files -and -not @(Broken $n).Count -and $s.Texts.Count -eq 2) ("{0}; wrong: {1}; {2} bytes here; {3}" -f (Brief $n), (@(Broken $n) -join ', '), (In-Total), (Say $s))
    }
    # ---- the user holds the window (its menu is open): the transfer goes on, and so do the numbers
    Row574 'HOLD' { param($id)
        [void](Panels $id "$Via/one" 'down'); Item $id 1; Line 'rate 5000'; Copy-Item573 $id; $w = Wait-Window $id; [void][Drv098f]::PostMessageW($w, 0x0112, [IntPtr]0xF100, [IntPtr]0x20); Start-Sleep -Milliseconds 800
        $menu = @([Drv098f]::Top([uint32]$id) | Where-Object { [Drv098f]::Cls($_) -eq '#32768' }).Count; $a = @(Numbers)[-1]; Start-Sleep -Milliseconds 2000; $b = @(Numbers)[-1]; $have = In-Total
        $s = Settle $id 60; $n = @(Numbers) # nobody closes the menu: the end of the transfer does
        Check 'HOLD' ($menu -eq 1 -and $s.Ms -ge 0 -and $b.Done - $a.Done -gt 3000000 -and $have -gt $a.Done -and (Whole $n 1 40000000) -and -not $s.Texts.Count) ("menu open: {0}; shown {1}, two seconds later {2}; {3}; {4}" -f $menu, $a.Done, $b.Done, (Brief $n), (Say $s))
    }
    # ---- a short copy shows nothing
    Row574 'SHORT' { param($id)
        [void](Panels $id "$Direct/small" 'down'); Item $id 1; $d = Open-ByCmd $id 727; Click-Ok $d; $sw = [Diagnostics.Stopwatch]::StartNew(); $saw = 0
        while ($sw.Elapsed.TotalSeconds -lt 2) { if (@(The-Window $id).Count -or @(Others $id | Where-Object { [Drv098f]::Cls($_) -eq $WaitClass }).Count) { $saw++ }; Start-Sleep -Milliseconds 10 }
        $s = Settle $id 20; $n = @(Numbers)
        Check 'SHORT' ($saw -eq 0 -and (In-Files) -match 'a\.txt 3' -and $n.Count -and @($n | Where-Object { $_.Shown }).Count -eq 0) ("the window was seen {0}x; {1}; {2}" -f $saw, (Brief $n), (In-Files))
    }
    # ---- pictures
    foreach ($theme in @(@('light', 0), @('dark', 1))) {
        if (-not (Want "LOOK-$($theme[0])")) { continue }
        $script:Master = Edit-Key $plain '\\Settings\\Configuration' @{ 'Theme Mode' = ('dword:{0:x8}' -f $theme[1]); 'Language' = ('"{0}.slg"' -f $Language) }
        try {
            Row574 "LOOK-$($theme[0])" { param($id)
                [void](Panels $id "$Via/tree" 'down'); All-Selected $id; Line 'rate 2500'; Copy-Item573 $id; $w = Wait-Window $id; [TcProbeCapture]::Neutralize($w); Start-Sleep -Milliseconds 4500
                Shoot $w "window_$($theme[0])_$Language" 'Window'; $t = Texts; $x = Press $id; $s = Settle $id 40 $x
                Check "LOOK-$($theme[0])" (Cancelled $x $s) ("{0}; {1}" -f $t, (Say $s))
            }
        } finally { $script:Master = $plain }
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
