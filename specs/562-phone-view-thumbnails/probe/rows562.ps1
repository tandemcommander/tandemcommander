# the rows of wpd562_probe.ps1 (dot-sourced by it)
$Slow = 'delay.enum=20;delay.props=20;delay.bulk=20'

# ---- listing
# '$made' files by Many and '$added' by $More: a folder with another number of files is a FAIL, the row would prove nothing.
# (the number wanted is kept in the script's scope, where no function between can hide it)
function List-Row([string]$c, [int]$made, [string]$control, [int]$limit, [scriptblock]$Check, [int]$added = 0, [scriptblock]$More = { }) {
    $script:FilesWanted = $made + $added
    Run562 $c { param($d) Many "$d\F" $made; & $More "$d\F" } {
        param($id) $all = @(Get-ChildItem -LiteralPath "$Dev\F" -Force | ForEach-Object { $_.Name }); Down $id 1; Control $control; [W562]::Start((Get-Main $id)); PostKey $id 0x0D
        $s = Settle $id $limit; $g = [W562]::Stop(); $i = Items $id; $missing = @($all | Where-Object { $i -cnotcontains $_ }).Count
        @{ Ok = ($all.Count -eq $script:FilesWanted -and $s.Ms -ge 0 -and $g -le 1000 -and [W562]::Hung() -eq 0 -and $i.Count -eq $all.Count + 1 -and -not $missing -and -not $s.Boxes.Count -and (& $Check))
            Facts = "$($all.Count) files of $($script:FilesWanted): shown after $($s.Ms) ms, gap $g ms, hung $([W562]::Hung()); items $($i.Count), missing $missing; wait window after $($s.FirstWait) ms '$(Txt $s)'; requests enum $((Requests 'enum').Count), props $((Requests 'props').Count), bulk $((Requests 'bulk').Count); boxes: $(Bx $s)" }
    }
}
List-Row 'LIST-SLOW' $Files $Slow $Limit { (Requests 'bulk').Count -ge 1 }
List-Row 'LIST-NOBULK' 300 "bulk=0;$Slow" 60 { (Requests 'props').Count -ge 300 }
List-Row 'LIST-GAP' 120 '' 30 { (Requests 'props').Count -ge 7 -and (Requests 'bulk').Count -ge 1 } 7 { param($f) foreach ($k in 1..7) { PutText "$f\~bulkgap$k.txt" 'x' } }
List-Row 'LIST-BULKHANG' 120 'hang=bulk' 60 { (Requests 'bulk').Count -ge 1 -and (Requests 'props').Count -ge 120 }
Run562 'LIST-NAMES' { param($d) foreach ($n in 0x00CA, 0x00DA, 0x00EA) { NewDir "$d\$([char]$n)"; PutText "$d\$([char]$n)\in-$('{0:X}' -f $n).txt" 'x' } } {
    param($id) $bad = @(); foreach ($n in 0x00CA, 0x00DA) {
        [void](Do-ChangeDir $id "$Storage\$([char]$n)"); $s = Settle $id 20; $i = Items $id; if ($i -notcontains ('in-{0:X}.txt' -f $n)) { $bad += ('{0:X}: {1}; boxes {2}' -f $n, ($i -join ','), (Bx $s)) }
    }
    @{ Ok = (-not $bad.Count); Facts = "folders that differ only by an accented letter are told apart: $(-not $bad.Count) $($bad -join ' | ')" }
}

# ---- a listing that is cancelled
function Cancel-Row([string]$c, [string]$control, [int]$press = 1500) {
    Run562 $c { param($d) Many "$d\F" 400; NewDir "$d\G"; PutText "$d\G\a.txt" 'a'; PutText "$d\root.txt" 'r' } {
        param($id) $before = (Items $id) -join '|'; Down $id 1; Control $control; [W562]::Start((Get-Main $id)); PostKey $id 0x0D
        $s = Settle $id 40 $press; $g = [W562]::Stop(); $after = (Items $id) -join '|'
        Down $id 2; PostKey $id 0x0D; $sg = Settle $id 25 4000; $inG = (Items $id) -join '|' # (another folder while the device is still slow or dead: opens or is cancelled)
        Control ''; [void](Do-ChangeDir $id "$Storage\F"); $s2 = Settle $id 40; $f = (Items $id).Count
        [void](Do-ChangeDir $id $Disk); $s3 = Settle $id 20; $loc = Get-Loc $id
        @{ Ok = ($s.Pressed -ge 1 -and $s.Ms -ge 0 -and $s.Ms -le 5000 -and $after -eq $before -and $g -le 1000 -and [W562]::Hung() -eq 0 -and -not $s.Boxes.Count -and ($inG -eq '..|a.txt' -or $inG -eq $before) -and $f -eq 401 -and $loc -like "$Disk*")
            Facts = "free $($s.Ms) ms after Cancel (pressed $($s.Pressed) times), gap $g ms, hung $([W562]::Hung()); the panel as before $($after -eq $before); wait window '$(Txt $s)'; then G: $inG ($($sg.Ms) ms, boxes $(Bx $sg)); answering again: F $f items; disk '$(Tail $loc 20)'; boxes: $(Bx $s), $(Bx $s2), $(Bx $s3)" }
    }
}
Cancel-Row 'CANCEL-SLOW' 'delay.enum=400;delay.props=400;delay.bulk=400'
Cancel-Row 'CANCEL-ENUM' 'hang=enum'
Cancel-Row 'CANCEL-ENUM-C' 'hang=enum;cancel=1'
Cancel-Row 'CANCEL-PROPS' 'hang=props;bulk=0'
Cancel-Row 'CANCEL-BULK' 'hang=bulk'
Cancel-Row 'CANCEL-BULK-C' 'hang=bulk;cancel=1'
Run562 'CANCEL-OPEN' { param($d) PutText "$d\root.txt" 'r' } {
    param($id) $before = (Items $id) -join '|'; Start-Sleep -Seconds 13; Control 'hang=open'; Down $id 1; [W562]::Start((Get-Main $id)); PostKey $id 0x0D
    $s = Settle $id 40 1500; $g = [W562]::Stop(); $after = (Items $id) -join '|'; Control ''; Down $id 1; PostKey $id 0x0D; $s2 = Settle $id 30; $in = (Items $id) -join '|'
    @{ Ok = ($s.Pressed -ge 1 -and $s.Ms -ge 0 -and $s.Ms -le 5000 -and $after -eq $before -and $g -le 1000 -and $in -like '*Internal storage*' -and -not $s.Boxes.Count)
        Facts = "free $($s.Ms) ms after Cancel, gap $g ms; the panel as before $($after -eq $before) ($after); answering again: '$in'; boxes: $(Bx $s), $(Bx $s2)" }
} 'pd:\'
Run562 'REFRESH-CANCEL' { param($d) Many "$d\F" 300 } {
    param($id) $n0 = (Items $id).Count; Control 'hang=enum'; [W562]::Start((Get-Main $id)); Post-Cmd (Get-Main $id) 724; $s = Settle $id 40 1500; $g = [W562]::Stop(); $n1 = (Items $id).Count
    Control ''; PutText "$Dev\F\new.txt" 'n'; Post-Cmd (Get-Main $id) 724; $s2 = Settle $id 30; $n2 = (Items $id).Count
    @{ Ok = ($n0 -eq 301 -and $n1 -eq 301 -and $n2 -eq 302 -and $s.Pressed -ge 1 -and $s.Ms -ge 0 -and $s.Ms -le 5000 -and $g -le 1000 -and -not $s.Boxes.Count); Facts = "items before $n0, after the cancelled refresh $n1, after the next one $n2; free $($s.Ms) ms after Cancel, gap $g ms; boxes: $(Bx $s), $(Bx $s2)" }
} "$Storage\F"
Run562 'PATH-CANCEL' { param($d) Many "$d\F" 50; NewDir "$d\A\B\C"; PutText "$d\A\B\C\deep.txt" 'd' } {
    param($id) $before = (Items $id) -join '|'; $dlg = Open-ByCmd $id 862; [void][Drv098f]::SetText((Find-Ctl $dlg 210), "$Storage\A\B\C", 5000); Control 'hang=enum'; Click-Ok $dlg
    $s = Settle $id 40 1500; $after = (Items $id) -join '|'; Control ''; [void](Do-ChangeDir $id "$Storage\A\B\C"); $s2 = Settle $id 20; $in = (Items $id) -join '|'
    @{ Ok = ($s.Pressed -ge 1 -and $s.Ms -ge 0 -and $s.Ms -le 5000 -and $after -eq $before -and $in -eq '..|deep.txt' -and -not $s.Boxes.Count); Facts = "free $($s.Ms) ms after Cancel; the panel as before $($after -eq $before); then the path opens: $in; boxes: $(Bx $s), $(Bx $s2)" }
}
Run562 'GONE-LIST' { param($d) Many "$d\F" 400 } {
    param($id) Down $id 1; Control 'delay.bulk=300;delay.enum=300'; [W562]::Start((Get-Main $id)); PostKey $id 0x0D; Start-Sleep -Milliseconds 1500; Control 'gone=1'
    $s = Settle $id 60; $g = [W562]::Stop(); $i = Items $id; $loc = Get-Loc $id; Control ''; [void](Do-ChangeDir $id "$Storage\F"); $s2 = Settle $id 30; $n = (Items $id).Count
    @{ Ok = ($s.Ms -ge 0 -and $s.Boxes.Count -ge 1 -and $g -le 1000 -and ($i.Count -le 3) -and $n -eq 401); Facts = "gap $g ms; settled after $($s.Ms) ms at '$(Tail $loc 40)' with $($i.Count) items; connected again: $n items; boxes: $(Bx $s); $(Bx $s2)" }
}
Run562 'ROOT-HANG' { param($d) PutText "$d\root.txt" 'r' } {
    param($id) Control 'hang=open'; $dlg = Open-ByCmd $id 862; [void][Drv098f]::SetText((Find-Ctl $dlg 210), 'pd:\', 5000); [W562]::Start((Get-Main $id)); Click-Ok $dlg
    $s = Settle $id 40; $g = [W562]::Stop(); $i = (Items $id) -join '|'; Control ''; Post-Cmd (Get-Main $id) 724; $s2 = Settle $id 30; $i2 = (Items $id) -join '|'
    @{ Ok = ($s.Ms -ge 0 -and $g -le 1000 -and -not $s.Boxes.Count -and $i2 -like '*TC Fake Device*'); Facts = "the list of devices after $($s.Ms) ms, gap $g ms: '$i'; wait window '$(Txt $s)'; answering again: '$i2'; boxes: $(Bx $s), $(Bx $s2)" }
} "$Root\first"

# ---- F3
function Copies([string]$name = '*') { return @(Get-ChildItem -LiteralPath $Tmp -Recurse -File -Force -ErrorAction SilentlyContinue | Where-Object { $_.Directory.Name -like 'SAL*' -and $_.Name -like $name }) }
# F3 on the focused file: the viewer's title once it names the file, the copy, then the viewer is closed
function View([int]$id, [string]$name, [double]$sec = 10) {
    $r = @{ Title = '<no viewer>'; Hash = '<none>'; ReadOnly = $false }; $known = Get-Tops $id; Post-Cmd (Get-Main $id) 742; $sw = [Diagnostics.Stopwatch]::StartNew(); $w = [IntPtr]::Zero
    while ($sw.Elapsed.TotalSeconds -lt $sec) {
        foreach ($h in (Get-Tops $id)) { if ($known -notcontains $h -and [Drv098f]::Cls($h) -ne $WaitClass -and [Drv098f]::Txt($h).Contains($name)) { $w = $h } }
        if ($w -ne [IntPtr]::Zero) { break }; Start-Sleep -Milliseconds 100
    }
    if ($w -eq [IntPtr]::Zero) { $o = @(Get-Tops $id | Where-Object { $known -notcontains $_ } | ForEach-Object { WinDesc $_ }); if ($o.Count) { $r.Title = '<no viewer> ' + ($o -join ' || ') }; return $r }
    Start-Sleep -Milliseconds 500; $r.Title = [Drv098f]::Txt($w); $f = @(Copies | Sort-Object LastAccessTime, CreationTime | Where-Object { $_.Name -eq $name }); $r.Count = $f.Count; $r.Hashes = @($f | ForEach-Object { Hash $_.FullName })
    [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); for ($k = 0; $k -lt 50 -and [Drv098f]::IsWindow($w); $k++) { Start-Sleep -Milliseconds 100 }; Start-Sleep -Milliseconds 500
    return $r
}
Run562 'VIEW-TEXT' { param($d) PutText "$d\note.txt" ("text of the phone`r`n" * 5000) } {
    param($id) $h = Tree-Hash $Dev; Down $id 1; $r = View $id 'note.txt'; $same = $r.Count -eq 1 -and $r.Hashes[0] -eq (Hash "$Dev\note.txt"); $n = (Requests 'stream').Count
    Start-Sleep -Milliseconds 300; $r2 = View $id 'note.txt'
    @{ Ok = ($r.Title -like '*note.txt*' -and $same -and $r2.Title -like '*note.txt*' -and (Tree-Hash $Dev) -eq $h); Facts = "viewer '$($r.Title)'; the temporary copy is the same $same; again '$($r2.Title)'; read from the device $((Requests 'stream').Count) times; the device unchanged $((Tree-Hash $Dev) -eq $h)" }
}
Run562 'VIEW-PICTURE' { param($d) Picture "$d\photo.png" 'OrangeRed' 1600 1200 } {
    param($id) Down $id 1; $r = View $id 'photo.png' 15; @{ Ok = ($r.Title -like '*photo.png*' -and $r.Hashes -contains (Hash "$Dev\photo.png")); Facts = "viewer '$($r.Title)'; the temporary copy is the same $($r.Hashes -contains (Hash "$Dev\photo.png"))" }
}
Run562 'VIEW-NAMES' { param($d) PutText "$d\aux.txt" 'reserved name'; PutText ("$d\" + [char]0x65E5 + [char]0x672C + ' ' + [char]0x17E + 'lu' + [char]0x165 + '.txt') 'unicode' } {
    param($id) $names = @(Items $id | Where-Object { $_ -like '*.txt' }); $bad = @(); $k = 1
    foreach ($n in $names) { Down $id $k; $k++; $want = if ($n -eq 'aux.txt') { 'aux' } else { $n }; $r = View $id $want; $src = Hash "$Dev\$n"; $c = @(Copies | Where-Object { (Hash $_.FullName) -eq $src }); if ($r.Title -notlike "*$want*" -or -not $c.Count) { $bad += "$n -> $($r.Title), copies $($c.Count)" } }
    @{ Ok = ($names.Count -eq 2 -and -not $bad.Count); Facts = "viewed $($names.Count) odd names; wrong: $($bad.Count) $(Esc ($bad -join ' | '))" }
}
Run562 'VIEW-CHANGED' { param($d) PutText "$d\note.txt" 'the first text' } {
    param($id) Down $id 1; $r = View $id 'note.txt'; Start-Sleep -Milliseconds 1100; PutText "$Dev\note.txt" 'the second text, longer'; Post-Cmd (Get-Main $id) 724; [void](Settle $id 20); Down $id 1; $r2 = View $id 'note.txt'
    @{ Ok = ($r.Hashes.Count -eq 1 -and $r2.Hashes -contains (Hash "$Dev\note.txt")); Facts = "first '$($r.Title)'; after the change of the file its new content is copied $($r2.Hashes -contains (Hash "$Dev\note.txt"))" }
}
function ViewStop-Row([string]$c, [string]$name, [string]$control, [int]$press, [string]$box) {
    Run562 $c { param($d) PutBytes "$d\$name" (RandBytes 3000000) } {
        param($id) $h = Tree-Hash $Dev; Down $id 1; Control $control; $known = Get-Tops $id; [W562]::Start((Get-Main $id)); Post-Cmd (Get-Main $id) 742; $s = Settle $id 60 $press; $g = [W562]::Stop()
        $v = @(Get-Tops $id | Where-Object { $known -notcontains $_ } | ForEach-Object { WinDesc $_ }); $left = @(Copies); Control ''; Post-Cmd (Get-Main $id) 724; $s2 = Settle $id 20; $n = (Items $id).Count
        @{ Ok = ($s.Ms -ge 0 -and $s.Ms -le 5000 -and $g -le 1000 -and -not $v.Count -and -not $left.Count -and $n -eq 2 -and $(if ($box) { $s.Boxes.Count -eq 1 -and $s.Boxes[0] -like $box } else { -not $s.Boxes.Count -and $s.Pressed -ge 1 }) -and (Tree-Hash $Dev) -eq $h)
            Facts = "free after $($s.Ms) ms, gap $g ms; viewers $($v.Count), parts left in the temporary folder $($left.Count); wait window '$(Txt $s)'; the panel $n items; boxes: $(Bx $s), $(Bx $s2)" }
    }
}
ViewStop-Row 'VIEW-CANCEL' 'big.txt' 'delay.read=700' 2500 ''
ViewStop-Row 'VIEW-HANG' 'big.txt' 'hang=read' 1500 ''
ViewStop-Row 'VIEW-HANG-C' 'big.txt' 'hang=stream;cancel=1' 1500 ''
ViewStop-Row 'VIEW-FAIL' '~failread.txt' '' -1 '*cannot be read from the device*'
ViewStop-Row 'VIEW-SHORT' '~shortread.txt' '' -1 '*not transferred whole*'
ViewStop-Row 'VIEW-GONE' 'big.txt' 'gone=1' -1 '*cannot be read from the device*'

# ---- Enter, double-click
Run562 'OPEN-ENTER' { param($d) PutBytes "$d\file.tc562" (RandBytes 300000); Reg-Type } {
    param($id) $h = Tree-Hash $Dev; Down $id 1; PostKey $id 0x0D; $o = Opened 12; $s = Settle $id 20; Start-Sleep -Seconds 2; $stays = [IO.File]::Exists($o.Path)
    # the program ends: its copy goes with it
    [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); $w = [Diagnostics.Stopwatch]::StartNew(); while ($w.Elapsed.TotalSeconds -lt 30 -and (Test-Alive $id)) { Start-Sleep -Milliseconds 200 }
    $ended = -not (Test-Alive $id); if (-not $ended) { Kill-Mine $id }; $gone = -not [IO.File]::Exists($o.Path)
    @{ Id0 = $true; Ok = ($o.Name -eq 'file.tc562' -and $o.Hash -eq (Hash "$Dev\file.tc562") -and $o.ReadOnly -eq 'True' -and $stays -and $ended -and $gone -and (Tree-Hash $Dev) -eq $h); Facts = "started with '$($o.Name)', same content $($o.Hash -eq (Hash "$Dev\file.tc562")), read-only $($o.ReadOnly); the copy stays while the program runs $stays, the program ended $ended, the copy removed then $gone; the device unchanged $((Tree-Hash $Dev) -eq $h); boxes: $(Bx $s)" }
}
Run562 'OPEN-DOUBLE' { param($d) PutBytes "$d\file.tc562" (RandBytes 3000); Reg-Type } {
    param($id) $h = Tree-Hash $Dev; $l = Get-LeftList $id; $o = @{ Name = '' } # the second row of the list: below the header and ".."
    foreach ($y in 52, 60, 44, 68) {
        $at = [IntPtr](($y -shl 16) -bor 40); Post-Click $l 40 $y; [void][Drv098f]::PostMessageW($l, 0x0203, [IntPtr]1, $at); [void][Drv098f]::PostMessageW($l, 0x0202, [IntPtr]::Zero, $at)
        $o = Opened 6; if ($o.Hash) { break }; if ((Items $id) -notcontains 'file.tc562') { [void](Do-ChangeDir $id $Storage); [void](Settle $id 20) }
    }
    $s = Settle $id 20; @{ Ok = ($o.Name -eq 'file.tc562' -and $o.Hash -eq (Hash "$Dev\file.tc562") -and $o.ReadOnly -eq 'True' -and (Tree-Hash $Dev) -eq $h); Facts = "started with '$($o.Name)', read-only $($o.ReadOnly); the device unchanged $((Tree-Hash $Dev) -eq $h); boxes: $(Bx $s)" }
}
Run562 'OPEN-HANG' { param($d) PutBytes "$d\file.tc562" (RandBytes 3000000); Reg-Type } {
    param($id) Down $id 1; Control 'hang=read'; [W562]::Start((Get-Main $id)); PostKey $id 0x0D; $s = Settle $id 40 1500; $g = [W562]::Stop(); $o = Opened 3; $left = @(Copies).Count; Control ''
    @{ Ok = ($s.Ms -ge 0 -and $s.Ms -le 5000 -and $g -le 1000 -and -not $o.Hash -and -not $left -and -not $s.Boxes.Count); Facts = "free $($s.Ms) ms after Cancel, gap $g ms; '$($o.Name)'; parts left $left; boxes: $(Bx $s)" }
}

# ---- thumbnails
function Thumbs([string]$d, [int]$n, [string]$color = 'OrangeRed') { NewDir "$d\.~fakethumb"; foreach ($k in 1..$n) { PutBytes "$d\p$k.jpg" ([byte[]](1..200)); Picture "$d\.~fakethumb\p$k.jpg" $color } }
function Wait-Colored([int]$id, [string]$color, [int]$n, [double]$sec = 10) { $w = [Diagnostics.Stopwatch]::StartNew(); do { Start-Sleep -Milliseconds 400; $c = Colored $id $color } while ($c -ne $n -and $w.Elapsed.TotalSeconds -lt $sec); return $c }
Run562 'THUMB' { param($d) Thumbs $d 3; PutBytes "$d\p4.jpg" ([byte[]](1..200)); PutText "$d\t.txt" 't' } {
    param($id) Post-Cmd (Get-Main $id) 2974; $s = Settle $id 20; Start-Sleep -Milliseconds 1200; $n = Colored $id 'OrangeRed' 'THUMB'; $asked = (Requests 'thumb').Count
    Post-Cmd (Get-Main $id) 724; [void](Settle $id 20); Start-Sleep -Milliseconds 800; $n2 = Colored $id 'OrangeRed'; $again = (Requests 'thumb').Count - $asked
    Picture "$Dev\.~fakethumb\p1.jpg" 'DodgerBlue'; PutBytes "$Dev\p1.jpg" ([byte[]](1..250)); [IO.File]::Delete("$Dev\.~fakethumb\p2.jpg"); PutBytes "$Dev\p2.jpg" ([byte[]](1..240)); Post-Cmd (Get-Main $id) 724; [void](Settle $id 20)
    $b = Wait-Colored $id 'DodgerBlue' 1; $n3 = Colored $id 'OrangeRed' 'THUMB-CHANGED'
    @{ Ok = ($n -eq 3 -and $n2 -eq 3 -and $again -le 1 -and $b -eq 1 -and $n3 -eq 1 -and (Requests 'stream').Count -eq 0); Facts = "previews drawn $n of 3; asked for previews $asked (the text file is not asked), after a refresh $n2 drawn, asked again $again; two files changed on the device: the new preview $b, the file that has none any more shows its icon $($n3 -eq 1); requests for content $((Requests 'stream').Count); boxes: $(Bx $s)" }
}
Run562 'THUMB-SLOW' { param($d) Thumbs "$d\P" 40; NewDir "$d\G"; PutText "$d\G\a.txt" 'a' } {
    param($id) Control 'delay.thumb=400'; Post-Cmd (Get-Main $id) 2974; [W562]::Start((Get-Main $id)); Start-Sleep -Milliseconds 2500; [void](Do-ChangeDir $id "$Storage\G"); $s = Settle $id 20; $g = [W562]::Stop(); $i = (Items $id) -join '|'; $a = (Requests 'thumb').Count; Start-Sleep -Seconds 2; $b = (Requests 'thumb').Count
    @{ Ok = ($s.Ms -ge 0 -and $s.Ms -le 1500 -and $g -le 1000 -and $i -eq '..|a.txt' -and $b -eq $a -and $a -gt 1 -and $a -lt 40); Facts = "another folder after $($s.Ms) ms while previews were read, gap $g ms; requests for previews $a, two seconds later $b" }
} "$Storage\P"
Run562 'THUMB-HANG' { param($d) Thumbs "$d\P" 5; NewDir "$d\G"; PutText "$d\G\note.txt" 'text of a note' } {
    param($id) Control 'hang=thumb'; Post-Cmd (Get-Main $id) 2974; Start-Sleep -Milliseconds 1500; [W562]::Start((Get-Main $id)); [void](Do-ChangeDir $id "$Storage\G"); $s = Settle $id 20; $i = (Items $id) -join '|'; Down $id 1; $r = View $id 'note.txt'
    [void](Do-ChangeDir $id "$Storage\P"); [void](Settle $id 20); Start-Sleep -Seconds 12; $s2 = Settle $id 5; $g = [W562]::Stop(); $a = (Requests 'thumb').Count; Control ''; [void](Do-ChangeDir $id "$Storage\G"); [void](Settle $id 20); [void](Do-ChangeDir $id "$Storage\P"); [void](Settle $id 20); $n = Wait-Colored $id 'OrangeRed' 5
    @{ Ok = ($s.Ms -ge 0 -and $s.Ms -le 1500 -and $g -le 1000 -and $i -eq '..|note.txt' -and $r.Title -like '*note.txt*' -and $s2.Ms -ge 0 -and $a -le 3 -and $n -eq 5); Facts = "another folder after $($s.Ms) ms, F3 there '$($r.Title)'; gap $g ms; requests for previews while they hang $a; answering again: $n of 5 drawn" }
} "$Storage\P"
Run562 'THUMB-BROKEN' { param($d) Thumbs $d 2; foreach ($k in 3..9) { PutBytes "$d\b$k.jpg" ([byte[]](1..200)) }
    PutBytes "$d\.~fakethumb\b3.jpg" (RandBytes 5000); PutBytes "$d\.~fakethumb\b4.jpg" (New-Object byte[] 0); $g = [IO.File]::ReadAllBytes("$d\.~fakethumb\p1.jpg"); PutBytes "$d\.~fakethumb\b5.jpg" ([byte[]]($g[0..([int]($g.Length / 2))]))
    $x = [byte[]]$g.Clone(); $x[16] = 0x7F; $x[20] = 0x7F; PutBytes "$d\.~fakethumb\b6.jpg" $x; PutBytes "$d\.~fakethumb\b7.jpg" (RandBytes 5000000); PutText "$d\.~fakethumb\b8.jpg" '<svg xmlns="http://www.w3.org/2000/svg"/>'; Picture "$d\.~fakethumb\b9.jpg" 'OrangeRed' 3000 1 } {
    param($id) Post-Cmd (Get-Main $id) 2974; $s = Settle $id 30; Start-Sleep -Milliseconds 2500; $n = Colored $id 'OrangeRed' 'THUMB-BROKEN'
    @{ Ok = ($n -ge 2 -and $n -le 3 -and -not $s.Boxes.Count -and (Requests 'thumb').Count -ge 9); Facts = "2 good previews drawn beside 7 broken or odd ones (areas $n); asked $((Requests 'thumb').Count); boxes: $(Bx $s)" }
}
Run562 'TILES' { param($d) Thumbs $d 3 } { param($id) $bad = @(); foreach ($m in 2975, 2973, 2972) { Post-Cmd (Get-Main $id) $m; [void](Settle $id 20); Start-Sleep -Milliseconds 700; if ((Requests 'thumb').Count) { $bad += $m } }; @{ Ok = (-not $bad.Count); Facts = "requests for previews in Tiles and two other views: $((Requests 'thumb').Count)" } }
Run562 'THUMB-DISK' { param($d) NewDir "$Root\pics"; foreach ($k in 1..3) { Picture "$Root\pics\d$k.png" 'OrangeRed' 900 700 } } {
    param($id) [void](Do-ChangeDir $id "$Root\pics"); Post-Cmd (Get-Main $id) 2974; $s = Settle $id 20; $n = Wait-Colored $id 'OrangeRed' 3 20; @{ Ok = ($n -eq 3); Facts = "thumbnails of a disk folder as before: $n of 3; boxes: $(Bx $s)" }
}

# ---- together, copying, the end
Run562 'BOTH' { param($d) Thumbs "$d\P" 30; Many "$d\F" 300 } {
    param($id) Control 'delay.thumb=300;delay.enum=20;delay.bulk=20;delay.props=20'; Post-Cmd (Get-Main $id) 2974; Start-Sleep -Milliseconds 1000; Key $id 0x09; Start-Sleep -Milliseconds 300
    [W562]::Start((Get-Main $id)); $a = (Requests 'thumb').Count; [void](Do-ChangeDir $id "$Storage\F"); $s = Settle $id 40; $g = [W562]::Stop(); $r = (Items $id 1).Count; $l = (Items $id 0).Count; $b = (Requests 'thumb').Count
    Control ''; Start-Sleep -Milliseconds 2500; $c = (Requests 'thumb').Count
    @{ Ok = ($s.Ms -ge 0 -and $g -le 1000 -and $r -eq 301 -and $l -eq 31 -and $c -ge 30 -and -not $s.Boxes.Count); Facts = "the right panel lists 300 files in $($s.Ms) ms while the left one reads previews ($a, then $b, at last $c requests), gap $g ms; items left $l, right $r; boxes: $(Bx $s)" }
} "$Storage\P"
# the command is not taken right after Tab: it is enabled when the program is idle again
function Open-Again([int]$id, [int]$cmd) { foreach ($k in 1..3) { Start-Sleep -Milliseconds 400; $d = Open-ByCmd $id $cmd 4; if ($d -ne [IntPtr]::Zero) { return $d } }; return [IntPtr]::Zero }
function CopyHang-Row([string]$c, [bool]$down, [string]$control) {
    Run562 $c { param($d) PutBytes "$d\file.bin" (RandBytes 3000000); PutBytes "$Root\first\up.bin" (RandBytes 3000000); PutBytes "$Disk\up.bin" (RandBytes 3000000) } {
        param($id) $h = Tree-Hash $Dev; if (-not $down) { Key $id 0x09; $l = @([Drv098f]::Kids((Get-Main $id)) | Where-Object { [Drv098f]::Cls($_) -eq 'SalamanderItemsBox' -and [Drv098f]::IsWindowVisible($_) })[1]; foreach ($k in 0x24, 0x28) { [void][Drv098f]::Send($l, 0x0100, $k, 1, 30000) } } else { Down $id 1 }
        $dlg = Open-Again $id 727; Control $control; [W562]::Start((Get-Main $id)); Click-Ok $dlg; $s = Settle $id 60 2500; $g = [W562]::Stop(); Control ''
        $part = if ($down) { @(Get-ChildItem -LiteralPath $Disk -File | Where-Object { $_.Name -ne 'up.bin' }).Count } else { @(Get-ChildItem -LiteralPath $Dev -File | Where-Object { $_.Name -ne 'file.bin' }).Count }
        Post-Cmd (Get-Main $id) 724; $s2 = Settle $id 30; $n = (Items $id).Count
        @{ Ok = ($s.Pressed -ge 1 -and $s.Ms -ge 0 -and $s.Ms -le 17000 -and $g -le 1000 -and ($part -eq 0 -or -not $down)); Facts = "free $($s.Ms) ms after Cancel (pressed $($s.Pressed) times), gap $g ms; unfinished files left $part; the panel $n items; boxes: $(Bx $s), $(Bx $s2)" }
    }
}
CopyHang-Row 'COPY-HANG-DOWN' $true 'hang=read'
CopyHang-Row 'COPY-HANG-UP' $false 'hang=write'
# a request that changes the device and never returns: Cancel, 15 s, and the user must be told that nobody knows what
# became of it. 'Olds' = the files on the device that still hold the old content
function ChangeHang-Row([string]$c, [scriptblock]$start, [string]$control, [string]$box, [bool]$mayGo = $false) {
    Run562 $c { param($d) PutBytes "$d\file.bin" (RandBytes 300000); PutBytes "$Disk\file.bin" (RandBytes 310000) } {
        param($id) $old = Hash "$Dev\file.bin"; Control $control; & $start $id; [W562]::Start((Get-Main $id)); $s = Settle $id 70 4000; $g = [W562]::Stop(); Control ''
        $olds = @(Get-ChildItem -LiteralPath $Dev -File | Where-Object { $_.Name -notlike '.~fake*' } | Where-Object { (Hash $_.FullName) -eq $old }).Count; $src = [IO.File]::Exists("$Disk\file.bin"); $told = @($s.Boxes | Where-Object { $_ -like $box }).Count
        $i0 = (Items $id) -join '|'; [void](Do-ChangeDir $id $Storage); $s2 = Settle $id 30; $i1 = (Items $id) -join '|'; $n = (Items $id).Count
        @{ Ok = ($s.Pressed -ge 1 -and $s.Ms -ge 0 -and $s.Ms -le 25000 -and $g -le 1000 -and $told -eq 1 -and ($olds -eq 1 -or $mayGo) -and $src -and $i0 -like '..*' -and $i1 -like '..*'); Facts = "free $($s.Ms) ms after Cancel, gap $g ms; told $told; the old file is on the device $($olds -eq 1), the file of the disk stays $src; the panel right after '$i0', opened again '$i1'; boxes: $(Bx $s), $(Bx $s2)" }
    }
}
function Copy-Up([int]$id, [int]$cmd) { Key $id 0x09; $l = @([Drv098f]::Kids((Get-Main $id)) | Where-Object { [Drv098f]::Cls($_) -eq 'SalamanderItemsBox' -and [Drv098f]::IsWindowVisible($_) })[1]; foreach ($k in 0x24, 0x28) { [void][Drv098f]::Send($l, 0x0100, $k, 1, 30000) }; Click-Ok (Open-Again $id $cmd) }
ChangeHang-Row 'CHANGE-HANG-ASIDE' { param($id) Copy-Up $id 727 } 'hang=change' '*not known how the original file is named*'
ChangeHang-Row 'CHANGE-HANG-WRITE' { param($id) Copy-Up $id 727 } 'hang=write' '*it is kept on the device as*'
ChangeHang-Row 'CHANGE-HANG-DELETE' { param($id) Down $id 1; Post-Cmd (Get-Main $id) 729 } 'hang=change' '*not known whether this was done*' $true # (the simulated device does it when it answers again)
# review 3: a request after the last block never returns: one true message, the old content stays under one of its names,
# the file of the disk stays
# ('$later' = what the device does once the first block is being written)
function LateHang-Row([string]$c, [string]$control, [string]$box, [string]$later = '') {
    Run562 $c { param($d) PutText "$d\up.bin" 'the old content'; PutBytes "$Disk\up.bin" (RandBytes 1500000) } {
        param($id) $h = Hash "$Dev\up.bin"; Control $control; Copy-Up $id 727
        if ($later) { $k = [Diagnostics.Stopwatch]::StartNew(); while ($k.Elapsed.TotalSeconds -lt 10 -and -not (Requests 'write').Count) { Start-Sleep -Milliseconds 30 }; Control $later }
        $s = Settle $id 70 4000; $files = @(Get-ChildItem -LiteralPath $Dev -File -Force | Where-Object { $_.Name -notlike '.~fake*' }); $olds = @($files | Where-Object { (Hash $_.FullName) -eq $h }).Count; Control ''
        $errs = @($s.Boxes | Where-Object { $_ -like '*Error:*' }); $told = @($errs | Where-Object { $_ -like $box }).Count
        @{ Ok = ($s.Pressed -ge 1 -and $s.Ms -ge 0 -and $s.Ms -le 25000 -and $told -eq 1 -and $errs.Count -eq 1 -and $olds -eq 1 -and [IO.File]::Exists("$Disk\up.bin")); Facts = "free $($s.Ms) ms after Cancel; told $told of $($errs.Count) messages; the old content on the device $olds; files: $(@($files | ForEach-Object { $_.Name -replace '~tcold-[0-9a-fA-F]+', '~tcold-N' }) -join '|'); boxes: $(Bx $s)" }
    }
}
LateHang-Row 'LATE-HANG-COMMIT' 'hang=commit' '*not known whether the new file was written*'
LateHang-Row 'LATE-HANG-ASK' 'delay.write=900' '*The new file is in place, but*' 'hang=props'
LateHang-Row 'LATE-HANG-DELETE' 'hang=delete' '*not known whether this was done*'
LateHang-Row 'LATE-HANG-BACK' 'delay.write=2500;hang=back' '*not known how the original file is named*'
# "Skip all" is kept for files that the device has with another size
Run562 'SIZE-SKIP-ALL' { param($d) PutText "$d\a.txt" 'a'; foreach ($k in 1..3) { PutBytes "$Disk\~badsize$k.bin" (RandBytes 2000) } } {
    param($id) Key $id 0x09; $l = @([Drv098f]::Kids((Get-Main $id)) | Where-Object { [Drv098f]::Cls($_) -eq 'SalamanderItemsBox' -and [Drv098f]::IsWindowVisible($_) })[1]; Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 500
    $known = Get-Tops $id; Click-Ok (Open-Again $id 727); $n = 0; $k = [Diagnostics.Stopwatch]::StartNew()
    while ($k.Elapsed.TotalSeconds -lt 12) { foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' })) { $b = Buttons $h | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 174 } | Select-Object -First 1; if ($b) { $n++; Click $b; Start-Sleep -Milliseconds 500 } }; Start-Sleep -Milliseconds 100 }
    $up = @(Get-ChildItem -LiteralPath $Dev -File | Where-Object { $_.Name -like '~badsize*' }).Count
    @{ Ok = ($n -eq 1 -and $up -eq 3); Facts = "asked $n times, $up of 3 files on the device" }
}
# review 1: Cancel while the device creates the new file, and the request then succeeds: nothing unfinished stays
Run562 'CANCEL-LATE-CREATE' { param($d) PutText "$d\a.txt" 'a'; PutBytes "$Disk\up.bin" (RandBytes 3000000) } {
    param($id) Control 'delay.change=3300'; Copy-Up $id 727; $s = Settle $id 40 1800; Control ''; Start-Sleep -Seconds 2; $left = @(Get-ChildItem -LiteralPath $Dev -File -Force | ForEach-Object { $_.Name }) -join '|'
    @{ Ok = ($s.Pressed -ge 1 -and $s.Ms -ge 0 -and $s.Ms -le 6000 -and $left -eq 'a.txt'); Facts = "free $($s.Ms) ms after Cancel; on the device: $left; writes $((Requests 'write').Count); boxes: $(Bx $s)" }
}
# review 1: Cancel while a slow device takes a block of the file that replaces another one: the old one gets its name back
foreach ($slow in 700, 6000) {
    Run562 "CANCEL-REPLACE-$slow" { param($d) PutText "$d\up.bin" 'the old content'; PutBytes "$Disk\up.bin" (RandBytes 3000000) } {
        param($id) $h = Hash "$Dev\up.bin"; Control "delay.write=$slow"; Copy-Up $id 727; $s = Settle $id 60 2500; Control ''; Start-Sleep -Seconds 2; $left = @(Get-ChildItem -LiteralPath $Dev -File -Force | ForEach-Object { $_.Name }) -join '|'
        @{ Ok = ($s.Pressed -ge 1 -and $s.Ms -ge 0 -and $s.Ms -le 17000 -and $left -eq 'up.bin' -and (Hash "$Dev\up.bin") -eq $h); Facts = "free $($s.Ms) ms after Cancel; on the device: $left, the old content $((Hash "$Dev\up.bin") -eq $h); boxes: $(Bx $s)" }
    }
}
# review 1: a copy changed on the disk is never shown again as the file of the phone, and it is not overwritten
Run562 'OPEN-ALTERED' { param($d) PutBytes "$d\file.tc562" (RandBytes 3000); Reg-Type } {
    param($id) $h = Hash "$Dev\file.tc562"; Down $id 1; PostKey $id 0x0D; $o = Opened 12; $s = Settle $id 20
    [IO.File]::SetAttributes($o.Path, 'Normal'); PutText $o.Path 'changed by the user'; $mine = Hash $o.Path
    Down $id 1; PostKey $id 0x0D; $o2 = Opened 12; $s2 = Settle $id 20; Down $id 1; $v = View $id 'file.tc562'
    @{ Ok = ($o.Hash -eq $h -and $o2.Hash -eq $h -and $o2.Path -ne $o.Path -and (Hash $o.Path) -eq $mine -and $v.Hashes -contains $h -and (Hash "$Dev\file.tc562") -eq $h); Facts = "opened again: the content of the phone $($o2.Hash -eq $h), another copy $($o2.Path -ne $o.Path); the changed copy untouched $((Hash $o.Path) -eq $mine); the viewer has the content of the phone $($v.Hashes -contains $h); boxes: $(Bx $s2)" }
}
# previews of one panel hang while the other one shows the list of devices (its icon uses the same thread) and leaves it
Run562 'ICON-BESIDE' { param($d) Thumbs "$d\P" 5 } {
    param($id) Control 'hang=thumb,resource'; Post-Cmd (Get-Main $id) 2974; Start-Sleep -Milliseconds 800; Key $id 0x09; [W562]::Start((Get-Main $id)); [void](Do-ChangeDir $id 'pd:\'); $s = Settle $id 30; $i = (Items $id 1) -join '|'
    [void](Do-ChangeDir $id $Disk); $s2 = Settle $id 30; Start-Sleep -Seconds 12; $s3 = Settle $id 10; $g = [W562]::Stop(); Control ''; Key $id 0x09; Post-Cmd (Get-Main $id) 724; [void](Settle $id 20); $n = Wait-Colored $id 'OrangeRed' 5
    @{ Ok = ($s.Ms -ge 0 -and $s2.Ms -ge 0 -and $s3.Ms -ge 0 -and $g -le 5000 -and $i -like '*TC Fake Device*' -and $n -eq 5); Facts = "the list of devices '$i', left again; longest gap $g ms; answering again: $n of 5 previews; boxes: $(Bx $s), $(Bx $s2)" }
} "$Storage\P"
# the list of devices is left while the icon of the device is asked for: the main thread waits for the reader of icons, but not long.
# ASKED: the driver has the request and does not return; QUEUED: it waits behind a preview that does not return (then the driver never gets it).
# (each time in a new program: a device without an icon is not asked again)
foreach ($wait in 0, 700, 1500) { foreach ($kind in 'ASKED', 'QUEUED') {
    Run562 "ICON-$kind-$wait" { param($d) Thumbs "$d\P" 5 } {
        param($id) if ($kind -eq 'QUEUED') { Control 'hang=thumb,resource'; Post-Cmd (Get-Main $id) 2974; Start-Sleep -Milliseconds 800 } else { Control 'hang=resource' }
        Key $id 0x09; [W562]::Start((Get-Main $id)); [void](Do-ChangeDir $id 'pd:\')
        $w = [Diagnostics.Stopwatch]::StartNew(); while ($kind -eq 'ASKED' -and -not (Requests 'resource').Count -and $w.Elapsed.TotalSeconds -lt 10) { Start-Sleep -Milliseconds 20 }
        $asked = (Requests 'resource').Count; $hung = (Requests 'thumb').Count; Start-Sleep -Milliseconds $wait
        [void](Do-ChangeDir $id $Disk); $s = Settle $id 30; $g = [W562]::Stop(); $loc = Get-Loc $id
        $real = if ($kind -eq 'ASKED') { $asked -eq 1 } else { $asked -eq 0 -and $hung -ge 1 }
        @{ Ok = ($real -and $s.Ms -ge 0 -and $g -le 5000 -and $loc -like "$Disk*" -and -not $s.Boxes.Count); Facts = "the driver has $asked requests for the icon, $hung for a preview; left $wait ms later; longest gap $g ms; now on the disk $($loc -like "$Disk*"); boxes: $(Bx $s)" }
    } "$Storage\P"
} }
# a picture renamed on the device while the previews are read: only that one has none
Run562 'THUMB-RENAMED' { param($d) Thumbs "$d\P" 9 } {
    param($id) Control 'delay.thumb=500'; $f = @(Get-ChildItem -LiteralPath "$Dev\P" -File | Sort-Object Name); Post-Cmd (Get-Main $id) 2974; Start-Sleep -Milliseconds 300; [IO.File]::Move($f[4].FullName, "$($f[4].DirectoryName)\zz-renamed.jpg")
    $n = Wait-Colored $id 'OrangeRed' 8; Start-Sleep -Seconds 3; $n = Wait-Colored $id 'OrangeRed' 8
    @{ Ok = ($n -ge 8); Facts = "$n of 9 previews drawn, asked for $((Requests 'thumb').Count)" }
} "$Storage\P"
# the driver returns from Cancel late, when the next folder is being read already: that one must not be ended by it
Run562 'CANCEL-LATE-DRIVER' { param($d) NewDir "$d\F"; PutText "$d\F\a.txt" 'a'; NewDir "$d\G"; PutText "$d\G\b.txt" 'b' } {
    param($id) Down $id 1; Control "delay.enum=1500`r`ncancel=1`r`ndelay.cancel=2800"; PostKey $id 0x0D; $s = Settle $id 30 600; [void](Do-ChangeDir $id "$Storage\G"); $s2 = Settle $id 40; $i = (Items $id) -join '|'
    @{ Ok = ($s.Pressed -ge 1 -and $i -eq '..|b.txt' -and -not $s2.Boxes.Count -and (Requests 'cancel').Count -ge 1); Facts = "cancelled after $($s.Ms) ms, the driver asked $((Requests 'cancel').Count) times; the next folder: '$i'; boxes: $(Bx $s2)" }
}
# more hanging requests than the device may have, then it answers again
Run562 'HANG-MANY' { param($d) NewDir "$d\F"; PutText "$d\F\a.txt" 'a' } {
    param($id) Control 'hang=enum'; $free = @(); Down $id 1; [W562]::Start((Get-Main $id))
    foreach ($k in 1..8) { PostKey $id 0x0D; $s = Settle $id 30 700; $free += $s.Ms }
    $g = [W562]::Stop(); Control ''; Start-Sleep -Milliseconds 1500; [void](Do-ChangeDir $id "$Storage\F"); $s = Settle $id 30; $i = (Items $id) -join '|'
    @{ Ok = (@($free | Where-Object { $_ -lt 0 -or $_ -gt 6000 }).Count -eq 0 -and $g -le 1000 -and $i -eq '..|a.txt'); Facts = "eight cancelled openings, free after $($free -join ', ') ms, gap $g ms; answering again: '$i'; boxes: $(Bx $s)" }
}
# the program is closed soon after the viewer: it ends, at the latest when it is asked again (the main window refuses to
# close while it is busy)
foreach ($ms in 0, 60, 200, 450) {
    Run562 "EXIT-VIEW-$ms" { param($d) PutText "$d\note.txt" 'text of the phone' } {
        param($id) Down $id 1; $known = Get-Tops $id; $m = Get-Main $id; Post-Cmd $m 742; $w = Wait-NewWin $id $known 15; Start-Sleep -Milliseconds 800
        $v = @(Get-Tops $id | Where-Object { $known -notcontains $_ -and [Drv098f]::Txt($_) -like '*note.txt*' })[0]
        [void][Drv098f]::PostMessageW($v, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds $ms; $asked = 0
        while ($asked -lt 3 -and (Test-Alive $id)) { $asked++; [void][Drv098f]::PostMessageW($m, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); $k = [Diagnostics.Stopwatch]::StartNew(); while ($k.Elapsed.TotalSeconds -lt 12 -and (Test-Alive $id)) {
                # (the Debug program tells about handles left open at its end and waits for OK)
                foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' })) { $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1; if ($b) { Click $b } }
                Start-Sleep -Milliseconds 100
            }
        }
        $ended = -not (Test-Alive $id); $what = ''
        if (-not $ended) { $what = '; windows: ' + (@(Get-Tops $id | ForEach-Object { WinDesc $_ }) -join ' || '); Stacks $id; Kill-Mine $id }
        @{ Id0 = $true; Ok = $ended; Facts = "ended $ended, asked $asked times$what" }
    }
}
Run562 'EXIT-HUNG' { param($d) Many "$d\F" 50; Thumbs "$d\P" 3 } {
    param($id) Control 'hang=enum,thumb'; Post-Cmd (Get-Main $id) 2974; [void](Settle $id 10); Down $id 1; PostKey $id 0x0D; $s = Settle $id 30 1500; $known = Get-Tops $id
    [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); $w = [Diagnostics.Stopwatch]::StartNew(); $box = @()
    while ($w.Elapsed.TotalSeconds -lt 40 -and (Test-Alive $id)) { foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' })) { $box += (WinDesc $h); $b = @(Buttons $h)[0]; if ($b) { Click $b } }; Start-Sleep -Milliseconds 200 }
    $ms = $w.ElapsedMilliseconds; $ended = -not (Test-Alive $id); $ec = if ($ended) { ExitCodeOf $id } else { 'still runs' }; if (-not $ended) { Kill-Mine $id }; $bad = @($box | Where-Object { $_ -notmatch 'monitored handles remained opened|Detected memory leaks' })
    @{ Id0 = $true; Ok = ($ended -and $ec -eq '0x00000000' -and $ms -lt 15000 -and -not $bad.Count); Facts = "the program ended $ms ms after it was closed while a request did not return, exit $ec; boxes: $(if ($bad.Count) { $bad -join ' || ' } else { 'none' }); Debug note about handles $($box.Count - $bad.Count)" }
}
