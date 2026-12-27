<#
.SYNOPSIS
    Feature 558 probe: only files unpacked into the target folder get the Mark of the Web, and Cancel never stops the main window.

.DESCRIPTION
    Runs on a hidden desktop (tools\run_on_hidden_desktop.ps1) in one running copy of the program; its helpers (a thread that asks the
    main window all the time, the held file, the unpackers) come from specs\557-mark-without-freeze\probe\mark557_probe.ps1, whose rows
    and those of 554 cover the rest. "gap" is the longest time the window did not answer; every row wants 500 ms at most.
    <L> = L a local target, N the same folder over \\localhost.
      C-<r>-<L>-<w>   Cancel. <r>: cwd = a command without $(TargetPath), tp = with it, 7z = the predefined 7-Zip. <w>: start = at once, part = a third
                      of the files is there, late = nearly all, mark = the unpacker has ended, twice = that and Cancel three times.
                      PASS = no temporary folder or unpacker stays, the user's own file is untouched, files without a mark only with a
                      message, and another unpack started at once works
      HELD-<r>-<w>    N; three files do not open (another program holds an oplock and never answers, as a server that stopped answering). <w>:
                      run = Cancel while the unpacker still runs (cwd: what it wrote stays and gets the mark, Cancel is pressed again), mark = after it ended, end = no Cancel, the files are let go after 4 s: all marked.
                      PASS = Cancel ends the wait within 5 s (the program gives a call that cannot be ended 3 s), another unpack works meanwhile, and when the files are let go the temporary folder goes
      QUIT-<r>        N; Cancel while the unpacker runs and the program closed at once: it ends, no temporary folder stays
      QUITHELD        the same with a file held for good: the program ends in 2 minutes at most
      TGT-<k>-<L>     the script changes the target folder itself. <k>: ren = unpacks, then gives it another name; swap = gives it another name, makes
                      a new one and unpacks there; both = unpacks, gives it another name, makes a new one and unpacks there too; away = unpacks,
                      then moves it into another folder under another name. PASS = every unpacked file is marked, or a message says that files are not
      TWO             N; two copies of the program unpack into two folders of one share at once: all files of both marked
      NEW-<w>-<L>     (tp) the target folder is not there (two levels), the program makes it. <w>: part, mark = Cancel as above, error = the archive ends
                      too early, again = Cancel and at once the same unpack to the same place. PASS = the new folders go, with again all files are there and marked.
                      twice = Cancel, the same again and Cancel: they may stay, empty (559); held = Cancel while another program holds a file of the temporary folder,
                      then the user makes the folder Mine in the new one and the file is let go: Mine stays, the temporary folder goes
      MOVES           N; the same small unpack (tp) 5 times, a file in one of its folders is held open until 150 ms after the move out of the temporary
                      folder began (the network client does that by itself now and then): no folder is refused ("Access is denied")
      ELSE            a script unpacks into the target and copies a file beside the archive, into a folder its command names, and through a junction in the
                      target: only the target has marks, nothing is said
      LIFE            the program ends by itself, no crash report
#>
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label = '',
    [string]$OutFile,
    [string[]]$Only,
    [int]$Files = 8000,
    [string]$SevenZip = 'C:\Program Files\7-Zip\7z.exe'
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path; $ExFat = ''
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
$t557 = [IO.File]::ReadAllText((Join-Path $PSScriptRoot '..\..\557-mark-without-freeze\probe\mark557_probe.ps1'))
Add-Type -TypeDefinition ([regex]::Match($t557, "(?s)Add-Type -TypeDefinition @'\r?\n(.*?)\r?\n'@").Groups[1].Value)
$from = $t557.IndexOf('$Root = $TempRoot'); $to = $t557.IndexOf('$backup = Join-Path')
. ([scriptblock]::Create($t557.Substring($from, $to - $from).Replace("'\tc557p'", "'\tc558p'")))
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$O = "$Root\o"; $NO = "$NetRoot\o"

function Add-Unpackers558 {
    $k = $RKey + '\Packers & Unpackers\Custom Unpackers'; if (-not (Test-Path $k)) { throw 'no list of unpackers in the registry' }
    # %1 the archive, %2 the target folder (for a command without $(TargetPath): its working folder), %3 a folder beside it
    $w = "@echo off`r`n"; $x = "$Tar -xf %1 -C `"%T%`"`r`nif errorlevel 1 exit /b 5`r`n"; $set = "set T=%~2`r`nset N=%~nx2`r`ncd /d `"$Root`"`r`n"
    [IO.File]::WriteAllText("$Root\slow.cmd", $w + "$Tar -xf %1 -C %2`r`nping -n 40 127.0.0.1 >nul`r`n")
    [IO.File]::WriteAllText("$Root\t_ren.cmd", $w + $set + $x + "ren `"%T%`" `"%N%_new`"`r`nif errorlevel 1 exit /b 6`r`n")
    [IO.File]::WriteAllText("$Root\t_swap.cmd", $w + $set + "ren `"%T%`" `"%N%_old`"`r`nif errorlevel 1 exit /b 6`r`nmd `"%T%`"`r`n" + $x)
    [IO.File]::WriteAllText("$Root\t_both.cmd", $w + $set + $x + "ren `"%T%`" `"%N%_old`"`r`nif errorlevel 1 exit /b 6`r`nmd `"%T%`"`r`n" + $x)
    [IO.File]::WriteAllText("$Root\t_away.cmd", $w + $set + $x + "move `"%T%`" `"%~3\taken`" >nul`r`nif errorlevel 1 exit /b 6`r`n")
    [IO.File]::WriteAllText("$Root\else.cmd", $w + "$Tar -xf %1`r`ncopy /y `"$Root\src\few\one.txt`" `"%~dp1beside.txt`" >nul`r`ncopy /y `"$Root\src\few\one.txt`" `"%~2\named.txt`" >nul`r`ncopy /y `"$Root\src\few\one.txt`" J\through.txt >nul`r`n")
    $list = @(@('cwd', $Tar, '-xf "$(ArchiveFullName)"'), @('tp', $Tar, '-xf "$(ArchiveFullName)" -C "$(TargetPath)"'),
        @('slowcwd', $Cmd, ('/c ' + $Root + '\slow.cmd "$(ArchiveFullName)" "' + $NO.Replace('$', '$$') + '\slowcwd"')), @('slowtp', $Cmd, ('/c ' + $Root + '\slow.cmd "$(ArchiveFullName)" "$(TargetPath)"')), @('else', $Cmd, ('/c ' + $Root + '\else.cmd "$(ArchiveFullName)" "' + $Root + '\named"')))
    foreach ($q in 'ren', 'swap', 'both', 'away') { foreach ($l in 'L', 'N') { $b = $(if ($l -eq 'N') { $NO.Replace('$', '$$') } else { $O }); $list += , @("$q$l", $Cmd, ('/c ' + $Root + "\t_$q.cmd `"`$(ArchiveFullName)`" `"$b\tgt_$q$l\t`" `"$b\tgt_$q$l\dest`"")) } }
    foreach ($c in $list) {
        $i = 1; while (Test-Path "$k\$i") { $i++ }; [void](New-Item "$k\$i"); $v = "$k\$i"
        foreach ($p in @(@('Type', 0), @('Support Long Names', 1), @('Need ANSI List', 0))) { Set-ItemProperty -LiteralPath $v -Name $p[0] -Value $p[1] -Type DWord }
        foreach ($p in @(@('Title', ('T557 ' + $c[0] + ' .')), @('Ext', '*.cwd'), @('Extract Command', $c[1]), @('Extract Arguments', $c[2]))) { Set-ItemProperty -LiteralPath $v -Name $p[0] -Value $p[1] -Type String }
    }
    foreach ($b in @('\Configuration\Packers & Unpackers\Predefined Packers', '\Packers & Unpackers\Predefined Packers')) {
        foreach ($q in (Get-ChildItem ($RKey + $b) -ErrorAction SilentlyContinue)) { if ((Get-ItemProperty -LiteralPath $q.PSPath -Name 'Packer UID' -ErrorAction SilentlyContinue).'Packer UID' -eq 13) { Set-ItemProperty -LiteralPath $q.PSPath -Name 'Packer Executable' -Value $SevenZip } }
    }
}
function Unpackers { return @(Get-Process tar, 7z -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $Tar -or $_.Path -eq $SevenZip }).Count }
function Wait-Unpacker([int]$ms = 120000) { $w = [Diagnostics.Stopwatch]::StartNew(); while ((Unpackers) -and $w.ElapsedMilliseconds -lt $ms) { Start-Sleep -Milliseconds 5 } }
function Temps([string]$d) { return @([IO.Directory]::GetDirectories($d, 'PACK*')).Count }
function Wait-Temps([string]$d, [int]$s) { $w = [Diagnostics.Stopwatch]::StartNew(); while ((Temps $d) -and $w.Elapsed.TotalSeconds -lt $s) { Start-Sleep -Milliseconds 100 }; return $w.ElapsedMilliseconds }
function Try-Cancel { $w = [Diagnostics.Stopwatch]::StartNew(); while ($w.ElapsedMilliseconds -lt 1500) { if (Cancel-Wait $id) { return $true }; Start-Sleep -Milliseconds 5 }; return $false }
# another small unpack: 1 = its file is there and marked
function Second([string]$n, [string]$loc) {
    $d = Case-Dir "$n-2" "$Root\few1.tar" 'cwd' $Mark; $p = "$O\$n-2"; NewDir $p; Begin-Unpack $id $d $(if ($loc -eq 'N') { "$NO\$n-2" } else { $p }) 'T557 tp .*'; $script:SecondMsg = End-Unpack $id 60; $c = [P557]::Count($p, $Mark); Drop $p
    return ($c[0] -eq 1) -and ($c[1] -eq 1) -and -not $script:SecondMsg -and ($script:Gap -le 500)
}
# holds the mark's stream of the first files below $d
function Hold-Files([string]$d, [int]$n) {
    [void][P557]::WaitFiles($d, 60, 60000); $script:Holds = @(); $ok = 0
    foreach ($f in @([IO.Directory]::GetFiles($d, 'f*.txt', [IO.SearchOption]::AllDirectories) | Select-Object -First $n)) {
        if ([P557]::Hold("\\?\$f" + ':Zone.Identifier')) { $ok++ }; $script:Holds += [P557].GetField('held', 'NonPublic,Static').GetValue($null)
    }
    return $ok -eq $n
}
function Free-Files { foreach ($h in $script:Holds) { if ($h) { $h.Dispose() } }; $script:Holds = @() }
function Try-Row2([string]$c, [scriptblock]$b) { try { Try-Row $c $b } finally { Free-Files } }
$script:Holds = @()

$backup = Join-Path $env:TEMP 'tc558_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $id = 0; $before = Reports; $t = [Diagnostics.Stopwatch]::StartNew()
try {
    Drop $Root; NewDir $StartDir; NewDir $O; Set-Config
    Out ('mark558_probe {0}: {1}, {2} files' -f $Label, $Exe, $Files)
    $src = "$Root\src"; for ($d = 0; $d -lt 8; $d++) { NewDir "$src\many\d$d" }; $x = [byte[]](1..200)
    for ($i = 0; $i -lt $Files; $i++) { [IO.File]::WriteAllBytes("$src\many\d$($i % 8)\f$i.txt", $x) }
    NewDir "$src\few\Pkg\in"; foreach ($f in 'one.txt', 'Pkg\two.txt', 'Pkg\in\three.txt') { WriteFile "$src\few\$f" 'FEW' }; NewDir "$src\few1"; WriteFile "$src\few1\f1.txt" 'x'
    foreach ($s in 'many', 'few', 'few1') { & $Tar -cf "$Root\$s.tar" -C "$src\$s" . }
    Push-Location "$src\many"; & $SevenZip a -t7z -mx0 "$Root\many.7z" '*' | Out-Null; Pop-Location
    Out ('fixture {0:N0} s' -f $t.Elapsed.TotalSeconds)
    if (-not (Test-Path ($RKey + '\Packers & Unpackers'))) { $id = Start-Tc $StartDir; Stop-Tc $id; $id = 0 }
    Add-Unpackers558
    $id = Start-Tc $StartDir

    foreach ($r in 'cwd', 'tp', '7z') {
        foreach ($loc in 'L', 'N') {
            foreach ($w in 'start', 'part', 'late', 'mark', 'twice') {
                $c = "C-$r-$loc-$w"
                Try-Row $c {
                    $a = $(if ($r -eq '7z') { @("$Root\many.7z", 'arj', '*7-Zip*', '*Plugin*') } else { @("$Root\many.tar", 'cwd', "T557 $r .*", '') })
                    $d = Case-Dir $c $a[0] $a[1] $Mark; $p = "$O\$c"; NewDir $p; WriteFile "$p\mine.txt" 'MINE'; [IO.File]::SetLastWriteTimeUtc("$p\mine.txt", [DateTime]'2019-01-02T03:04:06Z')
                    Begin-Unpack $id $d $(if ($loc -eq 'N') { "$NO\$c" } else { $p }) $a[2] $a[3]
                    switch ($w) { 'start' { } 'part' { [void][P557]::WaitFiles($p, [int]($Files / 3), 60000) } 'late' { [void][P557]::WaitFiles($p, [int]($Files * 0.97), 60000) } default { [void][P557]::WaitFiles($p, $Files, 60000); Wait-Unpacker; if ($loc -eq 'N') { Start-Sleep -Milliseconds 400 } } }
                    $hit = Try-Cancel; if ($w -eq 'twice') { foreach ($i in 1, 2) { Start-Sleep -Milliseconds 60; [void](Cancel-Wait $id) } }
                    $sw = [Diagnostics.Stopwatch]::StartNew(); $m = End-Unpack $id 120; $g = $script:Gap; $e = $sw.ElapsedMilliseconds - 600; $u = Unpackers; $s2 = Second $c $loc
                    [void](Wait-Temps $p 60); $k = Temps $p; $n = [P557]::Count($p, $Mark); $un = $n[0] - 1 - $n[1]
                    $mine = ([IO.File]::ReadAllText("$p\mine.txt") -eq 'MINE') -and ($null -eq [P557]::Mark("$p\mine.txt")) -and ([IO.File]::GetLastWriteTimeUtc("$p\mine.txt").Year -eq 2019)
                    Row $c 'RUN' (V ($mine -and -not $k -and -not $u -and $s2 -and ($g -le 500) -and ($m -or ($un -eq 0)))) "Cancel pressed $hit; ended $e ms after it; gap $g ms; files $($n[0] - 1), without the mark $un; temporary folders $k, unpackers $u; own file untouched $mine; another unpack $s2; messages: $(Say $m)"; Drop $p
                }
            }
        }
    }
    foreach ($r in 'cwd', 'tp') {
        foreach ($w in 'run', 'mark', 'end') {
            $c = "HELD-$r-$w"
            Try-Row2 $c {
                $d = Case-Dir $c "$Root\many.tar" 'cwd' $Mark; $q = $(if ($r -eq 'cwd' -and $w -eq 'run') { 'slowcwd' } else { $c }); $p = "$O\$q"; NewDir $p; Begin-Unpack $id $d "$NO\$q" "T557 $(if ($w -eq 'run') { "slow$r" } else { $r }) .*"
                $h = Hold-Files $p 3; [void][P557]::WaitFiles($p, $Files, 90000); Wait-Unpacker; $hit = '-'
                if ($w -eq 'end') { Start-Sleep -Milliseconds 4000; Free-Files; $m = End-Unpack $id 120; $g = $script:Gap; $n = [P557]::Count($p, $Mark); $k = Temps $p; Row $c 'RUN' (V ($h -and ($n[0] -eq $Files) -and ($n[1] -eq $Files) -and -not $k -and -not $m -and ($g -le 500))) "held $h; files $($n[0]), marked $($n[1]); gap $g ms; whole $($script:Ms) ms; messages: $(Say $m)"; Drop $p; return }
                Start-Sleep -Milliseconds 6000; $hit = Try-Cancel; if ($q -eq 'slowcwd') { Start-Sleep -Milliseconds 2500; $hit = $hit -and (Try-Cancel) }; $sw = [Diagnostics.Stopwatch]::StartNew(); $m = End-Unpack $id 90; $e = $sw.ElapsedMilliseconds - 600; $g = $script:Gap; $s2 = Second $c 'N'
                Free-Files; $gone = Wait-Temps $p 90; $k = Temps $p; $n = [P557]::Count($p, $Mark); $un = $n[0] - $n[1]
                Row $c 'RUN' (V ($h -and $hit -and ($e -lt 5000) -and ($g -le 500) -and $s2 -and -not $k -and ($m -or ($un -eq 0)))) "held $h; Cancel pressed $hit; ended $e ms after it; gap $g ms; another unpack $s2; let go: temporary folders $k after $gone ms; files $($n[0]), without the mark $un; messages: $(Say $m)"; Drop $p
            }
        }
    }
    foreach ($q in @(@('QUIT-cwd', 'slowcwd', 0), @('QUIT-tp', 'slowtp', 0), @('QUITHELD', 'slowtp', 1))) {
        $c = $q[0]
        Try-Row2 $c {
            $d = Case-Dir $c "$Root\many.tar" 'cwd' $Mark; $f = $(if ($q[1] -eq 'slowcwd') { 'slowcwd' } else { $c }); $p = "$O\$f"; NewDir $p; Begin-Unpack $id $d "$NO\$f" "T557 $($q[1]) .*"; $h = '-'; if ($q[2]) { $h = Hold-Files $p 1 }
            [void][P557]::WaitFiles($p, $Files, 90000); Wait-Unpacker; $hit = Try-Cancel; $sw = [Diagnostics.Stopwatch]::StartNew(); $m = End-Unpack $id 60; $main = Get-Main $id; $told = ''
            [void][Drv098f]::PostMessageW($main, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
            while ((Test-Alive $id) -and $sw.Elapsed.TotalSeconds -lt 150) { foreach ($h2 in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' })) { $told += (FullText $h2); $b = Buttons $h2 | Select-Object -First 1; if ($b) { Click $b } }; Start-Sleep -Milliseconds 50 }
            $ended = $sw.ElapsedMilliseconds; $alive = Test-Alive $id; $k = Temps $p; Free-Files; Start-Sleep -Milliseconds 500; $n = [P557]::Count($p, $Mark)
            Row $c 'RUN' (V ($hit -and -not $alive -and ($q[2] -or -not $k) -and ($ended -lt 120000) -and ($q[2] -or ($n[0] -eq $n[1]) -or $m))) "held $h; Cancel pressed $hit; the program ended $(-not $alive) after $ended ms, exit $(ExitCodeOf $id); temporary folders $k; files $($n[0]), marked $($n[1]); messages: $(Say ($m + $told))"
            Drop $p; if (-not (Test-Alive $id)) { $script:id = Start-Tc $StartDir }
        }
    }
    foreach ($q in 'ren', 'swap', 'both', 'away') {
        foreach ($loc in 'L', 'N') {
            $c = "TGT-$q-$loc"
            Try-Row $c {
                $p = "$O\tgt_$q$loc"; Drop $p; NewDir "$p\t"; NewDir "$p\dest"; WriteFile "$p\t\0mine.txt" 'MINE'; $d = Case-Dir $c "$Root\few.tar" 'cwd' $Mark
                Begin-Unpack $id $d $(if ($loc -eq 'N') { "$NO\tgt_$q$loc\t" } else { "$p\t" }) "T557 $q$loc .*"; $m = End-Unpack $id 60
                $n = [P557]::Count($p, $Mark); $mf = @([IO.Directory]::GetFiles($p, '0mine.txt', [IO.SearchOption]::AllDirectories)); $mine = ($mf.Count -eq 1) -and ($null -eq [P557]::Mark($mf[0])); $all = $(if ($q -eq 'both') { 6 } else { 3 })
                Row $c 'RUN' (V (($n[0] -eq $all + 1) -and (($n[1] -eq $all) -or ($m -match 'could not be marked')) -and ($m -notmatch 'returned an error') -and $mine -and ($script:Gap -le 500))) "unpacked $($n[0] - 1) of $all, marked $($n[1]); own file without a mark $mine; gap $($script:Gap) ms; messages: $(Say $m)"; Drop $p
            }
        }
    }
    $b = [IO.File]::ReadAllBytes("$Root\many.tar"); [IO.File]::WriteAllBytes("$Root\cut.tar", $b[0..([int]($b.Length * 0.6) + 100)])
    foreach ($w in 'part', 'mark', 'error', 'again', 'twice', 'held') {
        foreach ($loc in 'L', 'N') {
            $c = "NEW-$w-$loc"
            Try-Row $c {
                $d = Case-Dir $c $(if ($w -eq 'error') { "$Root\cut.tar" } else { "$Root\many.tar" }) 'cwd' $Mark; $p = "$O\$c"; Drop $p; $to = $(if ($loc -eq 'N') { "$NO\$c\new\" } else { "$p\new\" }); $hit = '-'; $m2 = '-'; $g2 = 0; $all = 0
                Begin-Unpack $id $d $to 'T557 tp .*'; $made = $false
                while (-not $made -and $script:Op.Elapsed.TotalSeconds -lt 20) { foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' })) { $y = @(Buttons $h | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 6 })[0]; if ($y) { Click $y } }; $made = [IO.Directory]::Exists("$p\new"); Start-Sleep -Milliseconds 20 }
                if ($w -ne 'error') { if ($w -eq 'mark') { [void][P557]::WaitFiles($p, $Files, 60000); Wait-Unpacker; if ($loc -eq 'N') { Start-Sleep -Milliseconds 100 } } else { [void][P557]::WaitFiles($p, [int]($Files / 3), 60000) }; $h = $null; if ($w -eq 'held') { $f = @([IO.Directory]::GetFiles($p, 'f*.txt', [IO.SearchOption]::AllDirectories))[0]; $h = [IO.File]::Open($f, 'Open', 'Read', 'ReadWrite') }; $hit = Try-Cancel }
                if ($w -eq 'again') {
                    $n = 0; while (@(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass }).Count -and $n++ -lt 200) { Start-Sleep -Milliseconds 10 }; [void][P557]::MonStop(); Begin-Unpack $id $d $to 'T557 tp .*'; $all = $Files
                }
                if ($w -eq 'twice') {
                    $n = 0; while (@(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass }).Count -and $n++ -lt 200) { Start-Sleep -Milliseconds 10 }; [void][P557]::MonStop(); $busy = $(if ([IO.Directory]::Exists("$p\new")) { Temps "$p\new" } else { 0 }); Begin-Unpack $id $d $to 'T557 tp .*'; [void][P557]::WaitFiles($p, [int]($Files / 3), 60000); $hit = "$hit, $(Try-Cancel), the first one still removed $busy"
                }
                $m = End-Unpack $id 120; $g = $script:Gap; if ($w -eq 'held') { Start-Sleep -Milliseconds 1000; NewDir "$p\new\Mine\Sub"; $h.Dispose() }; $sw = [Diagnostics.Stopwatch]::StartNew()
                while ($(if ('again', 'held' -contains $w) { [IO.Directory]::GetDirectories("$p\new", 'PACK*').Count } else { [IO.Directory]::Exists($p) }) -and $sw.Elapsed.TotalSeconds -lt 20) { Start-Sleep -Milliseconds 50 }
                if ($w -eq 'held') { Row $c 'RUN' (V ($hit -and [IO.Directory]::Exists("$p\new\Mine\Sub") -and -not (Temps "$p\new") -and ($g -le 500))) "Cancel pressed $hit; the user's folder stayed $([IO.Directory]::Exists("$p\new\Mine\Sub")); temporary folders $(Temps "$p\new") $($sw.ElapsedMilliseconds) ms after the file was let go; gap $g ms; messages: $(Say $m)"; Drop $p; return }
                $gone = -not [IO.Directory]::Exists($p); $n = $(if ($gone) { @(0, 0) } else { [P557]::Count($p, $Mark) })
                Row $c 'RUN' (V ($made -and ($hit -ne $false) -and ($w -eq 'twice' -or $gone -eq ($w -ne 'again')) -and ($n[0] -eq $all) -and ($n[1] -eq $all) -and ($g -le 500))) "made $made; Cancel pressed $hit; the new folder gone $gone after $($sw.ElapsedMilliseconds) ms; files $($n[0]), marked $($n[1]) of $all; gap $g ms; messages: $(Say $m)"; Drop $p
            }
        }
    }
    Try-Row 'MOVES' {
        $a = "$Root\src\mid"; for ($q = 0; $q -lt 8; $q++) { NewDir "$a\d$q"; for ($i = 0; $i -lt 60; $i++) { [IO.File]::WriteAllBytes("$a\d$q\f$i.txt", $x) } }; & $Tar -cf "$Root\mid.tar" -C $a .
        $d = Case-Dir 'MOVES' "$Root\mid.tar" 'cwd' $Mark; $ok = 0; $told = @(); $g = 0; $hold = 0
        for ($i = 0; $i -lt 5; $i++) {
            $p = "$O\moves$i"; NewDir $p; Begin-Unpack $id $d "$NO\moves$i" 'T557 tp .*'; $h = $null; $sw = [Diagnostics.Stopwatch]::StartNew()
            while (-not $h -and $sw.ElapsedMilliseconds -lt 15000) { foreach ($q in [IO.Directory]::GetDirectories($p, 'PACK*')) { try { $h = [IO.File]::Open("$q\d4\f4.txt", 'Open', 'Read', 'ReadWrite, Delete') } catch { } } }
            while (-not [IO.Directory]::Exists("$p\d0") -and $sw.ElapsedMilliseconds -lt 15000) { [Threading.Thread]::Sleep(1) }
            $hold += [int]($h -and -not [IO.Directory]::Exists("$p\d4")); [Threading.Thread]::Sleep(150); if ($h) { $h.Dispose() }
            $m = End-Unpack $id 25; $n = [P557]::Count($p, $Mark); $ok += [int]($n[1] -eq 480 -and -not $m); if ($m) { $told += $m; [void](Serve $id 5 @(2, 1)) }; $g = [Math]::Max($g, $script:Gap); try { Drop $p } catch { }
        }
        Row 'MOVES' 'RUN' (V (($ok -eq 5) -and ($hold -eq 5) -and ($g -le 500))) "held in time $hold of 5; whole, marked and without a message $ok of 5; gap $g ms; messages: $(Say ($told -join ' / '))"
    }
    Try-Row 'TWO' {
        $d1 = Case-Dir 'TWO1' "$Root\many.tar" 'cwd' $Mark; $d2 = Case-Dir 'TWO2' "$Root\many.tar" 'cwd' $Mark; NewDir "$O\two1"; NewDir "$O\two2"; $id2 = Start-Tc $StartDir
        Begin-Unpack $id2 $d2 "$NO\two2" 'T557 tp .*'; [void][P557]::MonStop(); Begin-Unpack $id $d1 "$NO\two1" 'T557 cwd .*'; $m = End-Unpack $id 120; $g = $script:Gap; $busy = [P557]::Count("$O\two2", $Mark)[1]
        [P557]::MonStart((Get-Main $id2)); $m2 = End-Unpack $id2 120; $g2 = $script:Gap; $n1 = [P557]::Count("$O\two1", $Mark); $n2 = [P557]::Count("$O\two2", $Mark); Stop-Tc $id2
        Row 'TWO' 'RUN' (V (($n1[1] -eq $Files) -and ($n2[1] -eq $Files) -and -not $m -and -not $m2 -and ($g -le 500) -and ($g2 -le 500))) "marked $($n1[1]) and $($n2[1]) of $Files (the second had $busy when the first ended); gaps $g and $g2 ms; messages: $(Say ($m + $m2))"; Drop "$O\two1"; Drop "$O\two2"
    }
    Try-Row 'ELSE' {
        $d = Case-Dir 'ELSE' "$Root\few.tar" 'cwd' $Mark; $p = "$O\else"; NewDir $p; NewDir "$Root\named"; NewDir "$Root\real"; & cmd.exe /c "mklink /J `"$p\J`" `"$Root\real`"" | Out-Null; Begin-Unpack $id $d $p 'T557 else .*'; $m = End-Unpack $id 60
        $in = @('one.txt', 'Pkg\two.txt', 'Pkg\in\three.txt' | Where-Object { [P557]::Mark("$p\$_") -ceq $Mark }).Count; $f = @("$d\beside.txt", "$Root\named\named.txt", "$Root\real\through.txt"); $k = @($f | Where-Object { [IO.File]::Exists($_) }).Count; $z = @($f | Where-Object { $null -ne [P557]::Mark($_) }).Count
        Row 'ELSE' 'RUN' (V (($in -eq 3) -and ($k -eq 3) -and ($z -eq 0) -and -not $m)) "in the target marked $in of 3; elsewhere files $k of 3, marked $z; messages: $(Say $m)"; & cmd.exe /c "rd `"$p\J`"" | Out-Null; Drop $p
    }
    [void](Do-ChangeDir $id $StartDir)
}
catch { Row 'PROBE' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    Free-Files
    if ($id) { End-Row 'LIFE' $id (Fatal-Win $id) $before }
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 300
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    Drop $Root
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count; $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ('Rows: PASS {0}, FAIL {1}; {2:N0} s; fixture removed: {3}; registry restored+identical: {4}' -f $np, $nf, $t.Elapsed.TotalSeconds, (-not [IO.Directory]::Exists($Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
