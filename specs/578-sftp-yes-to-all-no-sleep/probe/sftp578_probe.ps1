<#
.SYNOPSIS
    Feature 578: "All" in the question about existing files, and no automatic sleep during a transfer (server575.py, in memory, no Docker).
.DESCRIPTION
    Portable edition on the hidden desktop (tools\run_on_hidden_desktop.ps1). Functions and server are those of the probe of feature 575.
    ALL-*, SKIP-*, STOP-*, KEY-*, LOOK: the question; every row counts the boxes and compares both sides afterwards.
    AWAKE-*: what the program asks of Windows; a Debug build writes it to the file TC_SFTP_PROBE_AWAKE names.
    The program before the change fails on every row but KEEP-* (nothing of it may change).
.PARAMETER Picture
    LOOK also takes a picture of both windows into -OutDir (tools\probe_capture.ps1).
.EXAMPLE
    powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc578\gui.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\578-sftp-yes-to-all-no-sleep\probe\sftp578_probe.ps1 -Exe <...>_portable\tandemcommander.exe -OutDir %TEMP%\tc578\gui_out -Data %TEMP%\tc578\gui_data"
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir, [Parameter(Mandatory = $true)][string]$Data,
      [string]$Only = '', [int]$Port = 22585, [switch]$Picture)
$dir575 = Join-Path $PSScriptRoot '..\..\575-sftp-audit-defects\probe'
$text575 = [IO.File]::ReadAllText((Join-Path $dir575 'sftp575_probe.ps1'))
$from = $text575.IndexOf('$dir573 = '); $to = $text575.IndexOf('    # ---- 1: a resume only behind'); $end = $text575.LastIndexOf("`ncatch {")
if ($from -lt 0 -or $to -lt $from -or $end -lt $to) { Write-Output 'NOT RUN: the probe of 575 has another shape'; exit 3 }
$rows = @'
    $Awake = $Data + '\awake.txt'; $env:TC_SFTP_PROBE_AWAKE = $Awake
    $ask = 'Overwrite file|already exists'
    # the first number of Pick that the window has decides (that of 573 takes the first button of the window)
    ${function:Answer-575} = ${function:Answer-One}
    function Answer-One([IntPtr]$H, $R) {
        $all = $script:Pick; $has = @(Buttons $H | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) }); $one = @($all | Where-Object { $has -contains $_ })
        if ($one.Count) { $script:Pick = @($one[0]) }; try { return (Answer-575 $H $R) } finally { $script:Pick = $all }
    }
    function Asked($S) { return @($S.Texts | Where-Object { $_ -match $ask }).Count }
    function Old([string]$Name) { [void][IO.Directory]::CreateDirectory((Split-Path -Parent "$InDir\$Name")); [IO.File]::WriteAllText("$InDir\$Name", 'old') }
    function Mine([string]$Name, [string]$Text) { [void][IO.Directory]::CreateDirectory((Split-Path -Parent "$OutFiles\$Name")); [IO.File]::WriteAllText("$OutFiles\$Name", $Text) }
    function Wrong-Here($Names) { return (@($Names | Where-Object { (Text-Of ("$InDir\" + $_.Replace('/', '\'))) -ne ('NEW ' + $_) }) -join ', ') }
    function Wrong-There($Names) { $t = Tree; return (@($Names | Where-Object { $t."/up/$_".sha -ne (Sha-Text ('NEW ' + $_)) }) -join ', ') }
    $names = 'a.txt', 'b.txt', 's1/a.txt', 's1/deep/a.txt', 's1/deep/b.txt', 's2/c.txt'

    # ---- all: one answer for every folder; a partly downloaded file is overwritten whole
    foreach ($cmd in 727, 728) {
        $n = $(if ($cmd -eq 728) { 'ALL-DOWN-MOVE' } else { 'ALL-DOWN' })
        Row $n { param($id)
            foreach ($x in $names) { Put "/d/$x" "NEW $x"; Old $x.Replace('/', '\') }
            [void](Srv @{ do = 'put'; path = '/d/s2/big.bin'; size = 300000; seed = 1 }); [void](Srv @{ do = 'save'; file = "$InDir\s2\big.bin"; size = 300000; seed = 1; first = 100000 }); $sha = (Node '/d/s2/big.bin').sha
            $s = Do-All $id '/d' 'down' $cmd @(735, 6); $w = Wrong-Here $names; $left = There '/d'; $big = (Sha-File "$InDir\s2\big.bin") -eq $sha
            Check $n ((Asked $s) -eq 1 -and $s.Texts.Count -eq 1 -and -not $w -and $big -and ($left -eq '') -eq ($cmd -eq 728)) ("{0} questions for 7 files; not new: '{1}'; the large one is whole: {2}; still there: '{3}'" -f $s.Texts.Count, $w, $big, $left)
        }
        $n = $(if ($cmd -eq 728) { 'ALL-UP-MOVE' } else { 'ALL-UP' })
        Row $n { param($id)
            foreach ($x in $names) { Put "/up/$x" 'old'; Mine $x.Replace('/', '\') "NEW $x" }
            $s = Do-All $id '/up' 'up' $cmd @(735, 6); $w = Wrong-There $names; $left = @([IO.Directory]::GetFiles($OutFiles, '*', 'AllDirectories')).Count
            Check $n ((Asked $s) -eq 1 -and $s.Texts.Count -eq 1 -and -not $w -and $left -eq $(if ($cmd -eq 728) { 0 } else { 6 })) ("{0} questions for 6 files; not new: '{1}'; left here: {2}" -f $s.Texts.Count, $w, $left)
        }
    }
    Row 'ALL-NEXT' { param($id) # the next operation asks again
        foreach ($x in 'a.txt', 'b.txt') { Put "/d/$x" "NEW $x"; Old $x }; $s = Do-All $id '/d' 'down' 727 @(735, 6); $n = $s.Texts.Count
        Key $id 0x24; All $id; Start-Op $id 727; $s = Settle $id 40
        Check 'ALL-NEXT' ($n -eq 1 -and (Asked $s) -eq 1 -and $s.Texts.Count -eq 1) ("questions of the first and of the second copy: {0}, {1}" -f $n, $s.Texts.Count)
    }
    # ---- what "all" does not cover
    Row 'ALL-READONLY-THERE' { param($id)
        foreach ($x in 'a.txt', 'b.txt', 'c.txt', 'd.txt') { [void](Srv @{ do = 'put'; path = "/up/$x"; text = 'old'; mode = $(if ($x -match '[bd]') { 0x124 } else { 0x1A4 }) }); Mine $x "NEW $x" }
        $s = Do-All $id '/up' 'up' 727 @(735, 6); $w = Wrong-There @('a.txt', 'b.txt', 'c.txt', 'd.txt')
        Check 'ALL-READONLY-THERE' ((Asked $s) -eq 2 -and $s.Texts.Count -eq 2 -and $s.Texts[0] -notmatch 'read-only' -and $s.Texts[1] -match 'read-only' -and -not $w) ("{0} questions for 2 ordinary and 2 read-only files; not new: '{1}'; {2}" -f $s.Texts.Count, $w, (Say $s))
    }
    Row 'ALL-LINK-THERE' { param($id) # a link is written through: the file behind it counts
        foreach ($x in 'a.txt', 'z.txt') { Mine $x "NEW $x" }; Put '/up/a.txt' 'old'; [void](Srv @{ do = 'put'; path = '/far/kept.txt'; text = 'kept'; mode = 0x124 }); [void](Srv @{ do = 'link'; path = '/up/z.txt'; to = '/far/kept.txt' })
        $s = Do-All $id '/up' 'up' 727 @(735, 7)
        Check 'ALL-LINK-THERE' ((Asked $s) -eq 2 -and $s.Texts.Count -eq 2 -and $s.Texts[0] -notmatch 'read-only' -and $s.Texts[1] -match 'id=731\] 4, .*read-only') (Say $s)
    }
    Row 'ALL-LINK-NOWHERE' { param($id) # nothing is known about such a target: "all" there says nothing about the read-only ones
        foreach ($x in 'a.txt', 'y.txt', 'z.txt') { Mine $x "NEW $x" }; [void](Srv @{ do = 'put'; path = '/up/z.txt'; text = 'kept'; mode = 0x124 }); Put '/up/y.txt' 'old'; [void](Srv @{ do = 'dir'; path = '/far' }); [void](Srv @{ do = 'link'; path = '/up/a.txt'; to = '/far/none.txt' })
        $s = Do-All $id '/up' 'up' 727 @(735, 7)
        Check 'ALL-LINK-NOWHERE' ((Asked $s) -eq 2 -and $s.Texts.Count -eq 2 -and $s.Texts[0] -notmatch 'id=731\] \d' -and $s.Texts[1] -match 'id=731\] 4, .*read-only' -and -not (Wrong-There @('y.txt'))) (Say $s)
    }
    foreach ($how in 'STOPPED', 'LOST') { # the server does not answer about the file behind the link: nothing is asked of the user
        Row "LINK-$how" { param($id)
            Mine 'a.txt' 'NEW a.txt'; Put '/far/x.txt' 'kept'; [void](Srv @{ do = 'link'; path = '/up/a.txt'; to = '/far/x.txt' })
            [void](Panels $id ($Root + '/up') 'up'); All $id; Fault @{ stall = 'stat' }; [void](Srv @{ do = 'log' }); Start-Op $id 727; $w = $(if ($how -eq 'STOPPED') { Press $id }); $s = Settle $id 20 $w; Fault @{ stall = '' }; $asked = @((Srv @{ do = 'log' }) | Where-Object { $_ -eq 'stat /up/a.txt' }).Count
            Check "LINK-$how" ($asked -eq 1 -and (Asked $s) -eq 0 -and $s.Texts.Count -eq $(if ($how -eq 'LOST') { 1 } else { 0 }) -and (Node '/far/x.txt').size -eq 4) ("the server was asked about the file behind the link {0}x; {1}" -f $asked, (Say $s))
        } 4
    }
    Row 'ALL-TWO-FORMS' { param($id) # one letter with an accent, and the letter and the accent: one name for the server
        $one = [string][char]0xE9 + '.txt'; $two = 'e' + [char]0x301 + '.txt'; Mine $one 'one'; Mine $two 'two'; Put "/up/$one" 'old'; Fault @{ fold = $true }
        $s = Do-All $id '/up' 'up' 728 @(735, 6, 1); $left = @([IO.Directory]::GetFiles($OutFiles)).Count; $size = @((Tree).PSObject.Properties | Where-Object { $_.Name -like '/up/*' -and $_.Value.kind -eq 'f' }).Count
        Check 'ALL-TWO-FORMS' ($s.Texts.Count -eq 2 -and (Asked $s) -eq 1 -and $left -eq 1 -and $size -eq 1) ("files there: {0}, still here: {1} of 2; {3}; {2}" -f $size, $left, (Say $s), ((Srv @{ do = 'log' }) -join ' | '))
    }
    Row 'ALL-READONLY-HERE' { param($id)
        foreach ($x in 'a.txt', 'b.txt', 'c.txt') { Put "/d/$x" "NEW $x"; Old $x }; [IO.File]::SetAttributes("$InDir\b.txt", 'ReadOnly')
        $s = Do-All $id '/d' 'down' 728 @(735, 6, 1); [IO.File]::SetAttributes("$InDir\b.txt", 'Normal')
        Check 'ALL-READONLY-HERE' ((Asked $s) -eq 1 -and $s.Texts.Count -eq 2 -and $s.Texts[1] -match 'is read-only' -and (Text-Of "$InDir\b.txt") -eq 'old' -and (There '/d') -eq '/d/b.txt') ("the read-only file holds '{0}', still there: {1}; {2}" -f (Text-Of "$InDir\b.txt"), (There '/d'), (Say $s))
    }
    Row 'ALL-SAME-TARGET' { param($id) # two files of the server that are one name here
        Put '/d/File.txt' 'one'; Put '/d/file.txt' 'two'; Put '/d/a.txt' 'NEW a.txt'; Old 'a.txt'; Old 'file.txt'
        $s = Do-All $id '/d' 'down' 728 @(735, 6, 1); $here = Text-Of "$InDir\file.txt"; $left = There '/d'
        Check 'ALL-SAME-TARGET' ((Asked $s) -eq 1 -and $s.Texts.Count -eq 2 -and ($here -eq 'one' -and $left -eq '/d/file.txt' -or $here -eq 'two' -and $left -eq '/d/File.txt')) ("here: {0}; still there: {1}; {2}" -f $here, $left, (Say $s))
    }
    Row 'ALL-STREAMS' { param($id)
        foreach ($x in 'a.txt', 'b.txt') { Put "/up/$x" 'old'; Mine $x "NEW $x" }; Set-Content -LiteralPath "$OutFiles\b.txt" -Stream 'note' -Value 'mine'
        $s = Do-All $id '/up' 'up' 728 @(735, 7); $left = @([IO.Directory]::GetFiles($OutFiles) | ForEach-Object { [IO.Path]::GetFileName($_) }) -join ', '
        Check 'ALL-STREAMS' ((Asked $s) -eq 1 -and $s.Texts.Count -eq 2 -and $s.Texts[1] -match 'note' -and $left -eq 'b.txt') ("left here: {0}; {1}" -f $left, (Say $s))
    }
    Row 'ALL-APPEARED' { param($id) # a file that appears while the server is asked
        Put '/d/a.txt' 'NEW a.txt'; Put '/d/b.txt' 'NEW b.txt'; Old 'a.txt'; Fault @{ on_open = @{ '/d/b.txt' = @("$InDir\b.txt", 'MINE') } }
        $s = Do-All $id '/d' 'down' 727 @(735, 6)
        Check 'ALL-APPEARED' ($s.Texts.Count -eq 1 -and -not (Wrong-Here @('a.txt', 'b.txt'))) (Say $s)
    }
    # ---- the other answers
    Row 'SKIP-ALL' { param($id)
        foreach ($x in $names) { Put "/d/$x" "NEW $x"; if ($x -ne 's2/c.txt') { Old $x.Replace('/', '\') } }
        $s = Do-All $id '/d' 'down' 728 @(736); $w = Wrong-Here $names; $n = @((There '/d') -split ', ').Count
        Check 'SKIP-ALL' ($s.Texts.Count -eq 1 -and $w -eq 'a.txt, b.txt, s1/a.txt, s1/deep/a.txt, s1/deep/b.txt' -and $n -eq 5) ("not new: {0}; still there: {1} files; {2}" -f $w, $n, (Say $s))
    }
    foreach ($how in 'STOP', 'KEY-ESC', 'KEY-ENTER') {
        foreach ($way in 'down', 'up') {
            $n = "$how-$($way.ToUpper())"
            Row $n { param($id)
                foreach ($x in 'a.txt', 'b.txt') { if ($way -eq 'down') { Put "/d/$x" "NEW $x"; Old $x } else { Put "/d/$x" 'old'; Mine $x "NEW $x" } }
                [void](Panels $id ($Root + '/d') $way); All $id; Start-Op $id 728; $w = [IntPtr]::Zero; $first = ''
                $sw = [Diagnostics.Stopwatch]::StartNew()
                while ($sw.Elapsed.TotalSeconds -lt 10 -and $w -eq [IntPtr]::Zero) { $w = Others $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) -and (Child $_ 735) -ne [IntPtr]::Zero } | Select-Object -First 1; if (-not $w) { $w = [IntPtr]::Zero }; Start-Sleep -Milliseconds 30 }
                if ($w -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 300; $first = WinDesc $w; if ($how -eq 'STOP') { Click (Child $w 2) } else { [void][Drv098f]::PostMessageW((Child $w 7), 0x0100, [IntPtr]$(if ($how -eq 'KEY-ESC') { 0x1B } else { 0x0D }), [IntPtr]1) }; Start-Sleep -Milliseconds 400 }
                $script:Pick = @(7); $s = Settle $id 20; $t = Tree
                $same = $(if ($way -eq 'down') { (Text-Of "$InDir\a.txt") + (Text-Of "$InDir\b.txt") -eq 'oldold' -and $t.'/d/a.txt' -and $t.'/d/b.txt' } else { $t.'/d/a.txt'.size -eq 3 -and $t.'/d/b.txt'.size -eq 3 -and [IO.File]::Exists("$OutFiles\a.txt") -and [IO.File]::Exists("$OutFiles\b.txt") })
                Check $n ($w -ne [IntPtr]::Zero -and $same -and $s.Texts.Count -eq $(if ($how -eq 'KEY-ENTER') { 1 } else { 0 })) ("nothing changed on both sides: {0}; questions after the first: {1}" -f $same, $s.Texts.Count)
            }
        }
    }
    # ---- what the windows say
    foreach ($way in 'down', 'up') {
        Row "LOOK-$($way.ToUpper())" { param($id)
            Put '/d/a file.txt' 'NEW text' 1111111111; Mine 'a file.txt' 'NEW text'; Old 'a file.txt'; [void](Panels $id ($Root + '/d') $way); All $id; Start-Op $id 727; Start-Sleep -Milliseconds 900
            $w = Others $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) } | Select-Object -First 1; $d = WinDesc $w; $b = @(Buttons $w | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) }) -join ' '
            $def = @(Buttons $w | Where-Object { ([P550]::GetWindowLongW($_, -16) -band 0xF) -eq 1 } | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) }) -join ' '
            if ($Picture) { . '%TOOLS%\probe_capture.ps1'; [void](Save-ProbeCapture -Hwnd $w -Path "$OutDir\question_$way.png") }
            $tip = @(730, 732 | Where-Object { [W575]::Ask((Child $w $_), 0x0084, 0, 0) -eq 1 }).Count -eq 2
            $script:Pick = @(7); [void](Settle $id 20)
            $links = ($d -match 'hard links' -and $d -match 'ACL' -and $d -match 'extended attributes') -eq ($way -eq 'up')
            Check "LOOK-$($way.ToUpper())" ($tip -and $b -eq '6 735 7 736 2' -and $def -eq '7' -and $links -and $d -match '\b8, .*2005' -and $d -match '\b3, .*20' -or ($tip -and $way -eq 'up' -and $b -eq '6 735 7 736 2' -and $def -eq '7' -and $links -and $d -match '8, .*2005')) ("buttons {0}, default {1}, the paths take the mouse: {3}; {2}" -f $b, $def, $d, $tip)
        }
    }
    # ---- the sleep: the lines of the seam are "time, on or off, what Windows answered"
    function Requests { $l = @(); if ([IO.File]::Exists($Awake)) { $l = @([IO.File]::ReadAllLines($Awake)) }; return $l }
    function Kinds { return (@(Requests | ForEach-Object { ($_ -split "`t")[1] }) -join ' ') }
    function Refused { return @(Requests | Where-Object { ($_ -split "`t")[2] -eq '00000000' }).Count }
    function Clean { if ([IO.File]::Exists($Awake)) { [IO.File]::Delete($Awake) } }
    foreach ($way in 'down', 'up') {
        Row "AWAKE-$($way.ToUpper())" { param($id)
            Clean; if ($way -eq 'down') { [void](Srv @{ do = 'put'; path = '/d/big.bin'; size = 3000000; seed = 1 }); Fault @{ delay = @{ read = 30 } } } else { [void](Srv @{ do = 'dir'; path = '/d' }); [void](Srv @{ do = 'save'; file = "$OutFiles\big.bin"; size = 3000000; seed = 1; first = 3000000 }); Fault @{ delay = @{ write = 30 } } }
            [void](Panels $id ($Root + '/d') $way); All $id; Start-Op $id 727; $w = Window $id; $during = Kinds; $s = Settle $id 40; $after = Kinds
            Check "AWAKE-$($way.ToUpper())" ($w -ne [IntPtr]::Zero -and $during -eq 'on' -and $after -eq 'on off' -and -not (Refused) -and -not $s.Texts.Count) ("while data move: '{0}', after the end: '{1}'; refused: {2}" -f $during, $after, (Refused))
        }
    }
    Row 'AWAKE-QUESTION' { param($id) # the question stands for two seconds, then the copy goes on
        Clean; Put '/d/a.txt' 'NEW a.txt'; Old 'a.txt'; [void](Srv @{ do = 'put'; path = '/d/big.bin'; size = 3000000; seed = 1 }); Fault @{ delay = @{ read = 30 } }; [void](Panels $id ($Root + '/d') 'down'); All $id; Start-Op $id 727
        Start-Sleep -Milliseconds 2500; $q = @(Others $id | Where-Object { (WinDesc $_) -match $ask }).Count; $during = Kinds; $script:Pick = @(735, 6); $r = @{ Secrets = 0; Texts = @(); First = -1; Watch = [Diagnostics.Stopwatch]::StartNew() }
        foreach ($h in @(Others $id | Where-Object { (WinDesc $_) -match $ask })) { [void](Answer-One $h $r) }; $w = Window $id; $on = Kinds; $s = Settle $id 40; $after = Kinds
        Check 'AWAKE-QUESTION' ($q -eq 1 -and $during -eq 'on off' -and $on -eq 'on off on' -and $after -eq 'on off on off') ("while the question stands: '{0}', after the answer: '{1}', at the end: '{2}'" -f $during, $on, $after)
    }
    Row 'AWAKE-CANCEL' { param($id)
        Clean; [void](Srv @{ do = 'put'; path = '/d/big.bin'; size = 9000000; seed = 1 }); Fault @{ delay = @{ read = 60 } }; [void](Panels $id ($Root + '/d') 'down'); All $id; Start-Op $id 727; $w = Press $id; $s = Settle $id 30 $w; $after = Kinds
        Check 'AWAKE-CANCEL' ($w -and $after -eq 'on off') ("after the cancel: '{0}'; {1}" -f $after, (Say $s))
    }
    Row 'AWAKE-STOP' { param($id) # Cancel of the question: no new request
        Clean; Put '/d/a.txt' 'x'; Old 'a.txt'; $s = Do-All $id '/d' 'down' 727 @(2); $after = Kinds
        Check 'AWAKE-STOP' ($s.Texts.Count -eq 1 -and $after -eq 'on off off') ("after the cancel: '{0}'" -f $after)
    }
    Row 'AWAKE-ERROR' { param($id)
        Clean; Put '/d/a.txt' 'x'; Fault @{ deny_open = @('/d/') }; $s = Do-All $id '/d' 'down' 727 @(1); $after = Kinds
        Check 'AWAKE-ERROR' ($s.Texts.Count -eq 1 -and $after -eq 'on off on off') ("at the end: '{0}'; {1}" -f $after, (Say $s))
    }
    Row 'AWAKE-LOST' { param($id) # the server is silent: the time-out of 4 s ends the connection
        Clean; Put '/d/a.txt' 'x'; Put '/d/b.txt' 'x'; Fault @{ stall = 'read' }; $s = Do-All $id '/d' 'down' 727 @(1); Fault @{ stall = '' }; $after = Kinds
        Check 'AWAKE-LOST' ($s.Texts.Count -ge 1 -and $after -match '^on off on off$') ("at the end: '{0}'; {1}" -f $after, (Say $s))
    } 4
    # ---- as before
    Row 'KEEP-YES' { param($id)
        foreach ($x in 'a.txt', 'b.txt') { Put "/d/$x" "NEW $x"; Old $x }; $s = Do-All $id '/d' 'down' 727 @(6)
        Check 'KEEP-YES' ((Asked $s) -eq 2 -and $s.Texts.Count -eq 2 -and -not (Wrong-Here @('a.txt', 'b.txt'))) ("{0} questions for two files answered Yes" -f $s.Texts.Count)
    }
    Row 'KEEP-SKIP' { param($id)
        foreach ($x in 'a.txt', 'b.txt') { Put "/up/$x" 'old'; Mine $x "NEW $x" }; $s = Do-All $id '/up' 'up' 728 @(7); $t = Tree
        Check 'KEEP-SKIP' ((Asked $s) -eq 2 -and $s.Texts.Count -eq 2 -and $t.'/up/a.txt'.size -eq 3 -and $t.'/up/b.txt'.size -eq 3 -and @([IO.Directory]::GetFiles($OutFiles)).Count -eq 2) ("{0} questions for two files answered with no" -f $s.Texts.Count)
    }
    Row 'KEEP-RESUME' { param($id)
        [void](Srv @{ do = 'put'; path = '/d/big.bin'; size = 300000; seed = 1 }); [void](Srv @{ do = 'save'; file = "$InDir\big.bin"; size = 300000; seed = 1; first = 100000 }); $s = Do-All $id '/d' 'down' 727 @(6)
        Check 'KEEP-RESUME' ($s.Texts.Count -eq 1 -and $s.Texts[0] -match 'looks like the beginning' -and (Sha-File "$InDir\big.bin") -eq (Node '/d/big.bin').sha) (Say $s)
    }
}
'@
$text = $text575.Substring($from, $to - $from) + $rows + $text575.Substring($end)
. ([scriptblock]::Create($text.Replace('%TOOLS%', (Join-Path $PSScriptRoot '..\..\..\tools')).Replace('Join-Path $PSScriptRoot ', "Join-Path '" + $dir575 + "' ")))
