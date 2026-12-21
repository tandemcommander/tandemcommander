<#
.SYNOPSIS
    The tests of the long-path / Unicode regression suite (feature 523). Runs INSIDE Windows Sandbox, started by
    sbx-state.ps1; never on the maintainer's machine (lib.ps1 refuses outside the sandbox).
.DESCRIPTION
    browse, copy, move, delete, rename, find, view, compare, pack and unpack over the data of make_testdata.ps1
    (root C:\T). Work folders C:\A, C:\B, C:\X (same length as C:\T, so the manifest's path lengths hold).
    One JSON line per row in <StateOut>\results.jsonl; verdicts by specs/523-regression-suite/contracts/results.md.
#>
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$StateOut,
    [Parameter(Mandatory = $true)][string]$StateName,
    [string[]]$Tests = @('all'),
    [string]$Manifest = 'C:\T\_manifest.csv'
)
. (Join-Path $PSScriptRoot 'lib.ps1')
$Tests = @($Tests | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ })
$TD = 'C:\T'
function U([string]$s) { return [regex]::Unescape($s) }
function Fresh([string]$p) { [Tc523.LP]::RemoveTree($p); [Tc523.LP]::MkDirs($p) }
function Clone([string]$rel, [string]$dstRoot) { [Tc523.LP]::CopyTree("$TD\$rel", "$dstRoot\$rel") }
function Deepest([string]$base) { $cur = $base; while ($true) { $sub = @([Tc523.LP]::Names($cur) | Where-Object { [Tc523.LP]::IsDir("$cur\$_") }); if ($sub.Count -ne 1) { break }; $cur = "$cur\$($sub[0])" }; return $cur }
function Shown-Name([string]$s) { return [regex]::Replace($s, '[\uD800-\uDBFF](?![\uDC00-\uDFFF])|(?<![\uD800-\uDBFF])[\uDC00-\uDFFF]', [string][char]0xFFFD) }
function Files-In([string]$dir) { return @([Tc523.LP]::Names($dir) | Where-Object { -not [Tc523.LP]::IsDir("$dir\$_") }) }
$Rows = 0
function Done($app, $r) { End-Row $app $r $null; Save-Row $r; $script:Rows++ }

$T = [ordered]@{}

# ---------------- browse: the names the program holds (select all + Copy -> CF_HDROP) against the disk;
# walking down long chains; a start path with Unicode names
$T['browse'] = {
    foreach ($cat in 'u', 'x', 'n', 'w', 's', 'p', 'c', 'b', 't', 'lf') {
        $r = New-Row "browse_$cat" 'browse: names in the panel vs the disk' "$TD\$cat"
        $app = Start-Tc $r "$TD\$cat"
        if (Alive $app) {
            $real = @([Tc523.LP]::Names("$TD\$cat"))
            $script:ClipFormats = ''; $drop = @(Panel-Files $app)
            if ($drop.Count -eq 0) { $r.Notes += ('no CF_HDROP on the clipboard; formats: ' + $script:ClipFormats) }
            $names = @($drop | ForEach-Object { $_.Substring($_.LastIndexOf('\') + 1) })
            $missing = @($real | Where-Object { $names -cnotcontains $_ }); $extra = @($names | Where-Object { $real -cnotcontains $_ })
            $badPath = @($drop | Where-Object { -not [Tc523.LP]::Exists($_) })
            $r.Disk = "disk=$($real.Count) panel=$($names.Count) missing=$($missing.Count) extra=$($extra.Count) not-existing=$($badPath.Count)"
            if ($missing.Count -or $extra.Count -or $badPath.Count -or $names.Count -eq 0) { Fail $r ('names: ' + $r.Disk) }
            # a path Win32 would read as another item ('twin.' -> 'twin', a bare 'NUL' -> the device) must come in its
            # \\?\ form; a device name with an extension ('NUL.txt') and 'COM0' / 'LPT0' are ordinary files on Windows 11
            # and stay plain - a \\?\ path the receiver (Explorer) cannot parse is a failure too (review 3 of 523)
            $alters = { param([string]$full) @($full.Substring(3) -split '\\' | Where-Object { $_ -match '[. ]$' -or $_ -match '^(CON|PRN|AUX|NUL|COM[1-9\u00B9\u00B2\u00B3]|LPT[1-9\u00B9\u00B2\u00B3])$' }).Count -gt 0 }
            $inexact = @($drop | Where-Object { -not $_.StartsWith('\\?\') -and (& $alters $_) })
            if ($inexact.Count) { Fail $r ("clipboard: $($inexact.Count) path(s) a receiver would read as another item"); $r.Notes += @($inexact | Select-Object -First 6 | ForEach-Object { 'INEXACT ' + (Esc $_) }) }
            $needless = @($drop | Where-Object { $_.StartsWith('\\?\') -and -not (& $alters ($(if ($_.StartsWith('\\?\UNC\')) { '\\' + $_.Substring(8) } else { $_.Substring(4) }))) })
            if ($needless.Count) { Fail $r ("clipboard: $($needless.Count) plain path(s) given as \\?\"); $r.Notes += @($needless | Select-Object -First 6 | ForEach-Object { 'NEEDLESS ' + (Esc $_) }) }
            $r.Notes += @($missing | Select-Object -First 20 | ForEach-Object { 'MISSING ' + (Esc $_) })
            $r.Notes += @($extra | Select-Object -First 20 | ForEach-Object { 'PANEL ' + (Esc $_) })
        }
        Done $app $r
    }
    foreach ($c in @(@('ld\L300', 'walk_ld300'), @('ld\L1000', 'walk_ld1000'), @('lp\L1000', 'walk_lp1000'), @('lp\L32000', 'walk_lp32000'), @('lu\L300', 'walk_lu300'), @('dp', 'walk_dp150'))) {
        $r = New-Row $c[1] 'browse: Enter down a long chain, location checked' "$TD\$($c[0])"
        $start = "$TD\$($c[0])"; $deep = Deepest $start
        $app = Start-Tc $r $start
        if (Alive $app) {
            $end = Dive $app $r $start
            $r.Disk = "expected length $($deep.Length), reached $(if ($end -eq '<lost>') { 'lost' } else { $end.Length })"
            if ($end -cne $deep) { Fail $r ('walk: ' + $r.Disk) }
        }
        Done $app $r
    }
    foreach ($rel in (U 'u\\\u65e5\u672c\u8a9e\u30d5\u30a9\u30eb\u30c0'), (U 'u\\\uD83D\uDCC1\uD83D\uDE00'), (U 'n\\z\u030clut\u030cou\u030cc\u030cky\u0301'), ('x\dir_' + [char]0xD83D)) {
        $r = New-Row ('cmdline_' + (([Tc523.LP]::Hex($rel)).Substring(8, 8))) 'browse: start path with Unicode names (-l)' (Esc "$TD\$rel")
        $app = Start-Tc $r "$TD\$rel"
        if (Alive $app) { $loc = Get-Loc $app; $r.Disk = "location '$(Esc $loc)'"; if ($loc.TrimEnd('\') -cne "$TD\$rel") { Fail $r 'location differs from the start path' } }
        Done $app $r
    }
}

# ---------------- copy / move (F5 / F6 to the other panel), verified against the manifest
$G1 = @('u', 'x', 'n', 'w', 's', 'c', 'b', 't', 'z')
$G2 = @('lf', 'ld', 'lp', 'lu', 'dp')
function CopyMove([string]$op, [string]$grp, [string[]]$cats) {
    $r = New-Row "${op}_$grp" "$op (F5/F6) to the other panel" ($cats -join ',')
    Fresh 'C:\A'; Fresh 'C:\B'
    foreach ($c in $cats) { Clone $c 'C:\A' }
    $app = Start-Tc $r 'C:\A' 'C:\B'
    if (Alive $app) {
        Cmd $app $CM.SELECTALL; [void](Sync $app)
        [void](Do-Op $app $r $(if ($op -eq 'copy') { $CM.COPY } else { $CM.MOVE }) $null 600)
        [void](Verify-Disk $r 'C:\B' ($cats -join ',') $Manifest)
        if ($op -eq 'copy') {
            # a copy leaves its source whole (review of 523): its reasons say 'source', so no KNOWN entry takes them
            $n0 = @($r.Reasons).Count; $d0 = $r.Disk
            [void](Verify-Disk $r 'C:\A' ($cats -join ',') $Manifest)
            $rs = @($r.Reasons); $r.Reasons = @($rs | Select-Object -First $n0) + @($rs | Select-Object -Skip $n0 | ForEach-Object { 'source ' + $_ }); $r.Disk = $d0
        }
        if ($op -eq 'move') { $left = [Tc523.LP]::CountItems('C:\A'); $r.Notes += "source after the move: $left items"; if ($left -ne 0) { Fail $r "disk: $left items left in the source" } }
    }
    Done $app $r
}
$T['copy'] = { CopyMove 'copy' 'unicode' $G1; CopyMove 'copy' 'long' $G2 }
$T['move'] = { CopyMove 'move' 'unicode' $G1; CopyMove 'move' 'long' $G2 }

# ---------------- delete (F8, default mode), nothing may stay
$T['delete'] = {
    # the default (Recycle Bin, feature 518: the shell's IFileOperation in its surrogate) and the program's own
    # permanent delete (Configuration 'Use Recycle Bin' = 0, the worker)
    foreach ($g in @(@('delete_unicode', $G1, 1), @('delete_long', $G2, 1), @('delete_perm_unicode', $G1, 0), @('delete_perm_long', $G2, 0))) {
        $script:ConfigDword = @{}; if ($g[2] -eq 0) { $script:ConfigDword['Use Recycle Bin'] = 0 }
        $mode = $(if ($g[2] -eq 0) { 'permanently (Use Recycle Bin = 0)' } else { 'to the Recycle Bin (default)' })
        $r = New-Row $g[0] "delete (F8) $mode, questions answered Yes" ($g[1] -join ',')
        Fresh 'C:\A'; foreach ($c in $g[1]) { Clone $c 'C:\A' }
        $app = Start-Tc $r 'C:\A'
        if (Alive $app) {
            Cmd $app $CM.SELECTALL; [void](Sync $app)
            $known = @(Get-Tops $app); Cmd $app $CM.DELETE
            $d = Wait-NewWin $app $known 15
            # the program's own confirmation (asked when Windows' recycle confirmation is on, or always for a permanent
            # delete); any other window (the shell's, in the surrogate) is left to the serve loop
            if ($d -ne [IntPtr]::Zero -and [Tc523.Win]::Pid($d) -eq [uint32]$app.Id) { $r.Dialogs += ('confirm: ' + (Describe $d)); if (-not (Click-Rx $d '^(Yes|OK|Delete)$')) { [void][Tc523.Win]::Post($d, 0x0111, 6, 0) } }
            else { $r.Notes += 'no confirmation of the program' }
            Start-Sleep -Milliseconds 600
            Serve $app $r 600 3
            $left = @([Tc523.LP]::Tree('C:\A', $false))
            $r.Disk = "left=$($left.Count)"
            if ($left.Count) {
                # the top-level folders left are named in the reason (a KNOWN entry can match exactly them)
                $tops = @($left | ForEach-Object { ($_.Rel -split '\\')[0] } | Sort-Object -Unique)
                Fail $r ("disk: $($left.Count) items left [" + ((@($tops) | ForEach-Object { Esc $_ }) -join ', ') + ']')
                $r.Notes += @($left | Select-Object -First 30 | ForEach-Object { 'LEFT ' + (Esc $_.Rel) + " (len $($_.FullLen))" })
            }
        }
        Done $app $r
    }
    $script:ConfigDword = @{}
}

# ---------------- rename (Ctrl+F2 dialog / F2 dialog, field 210)
$T['rename'] = {
    $hi = [string][char]0xD83D
    $cases = @(
        @('rename_cs_to_mix', 'u', (U 'P\u0159\u00edli\u0161 \u017elu\u0165ou\u010dk\u00fd k\u016f\u0148 \u00fap\u011bl \u010f\u00e1belsk\u00e9 \u00f3dy.txt'), (U 'P\u0159ejmenov\u00e1no_\u65e5\u672c\u8a9e_\uD83D\uDE00_\uD835\uDD18.txt')),
        @('rename_emoji_to_mix', 'u', (U '\uD83D\uDCC1\uD83D\uDE00.txt'), (U '\u0416\u03a9_\u4e2d\u6587_\uD83C\uDDE8\uD83C\uDDFF.txt')),
        @('rename_nfc_to_nfd', 'n', (U 'caf\u00e9.txt'), (U 'cafe\u0301_nfd_new.txt')),
        @('rename_to_surrogate', 'x', ('lone_low_' + [char]0xDE00 + '.txt'), ('renamed_' + $hi + '_x.txt'))
    )
    foreach ($c in $cases) {
        $r = New-Row $c[0] 'rename (F2 dialog)' (Esc "$($c[2]) -> $($c[3])")
        Fresh 'C:\A\r'; [Tc523.LP]::CopyTree("$TD\$($c[1])\$($c[2])", "C:\A\r\$($c[2])")
        $app = Start-Tc $r 'C:\A\r'
        if (Alive $app) {
            Focus-First $app
            $nn = $c[3]
            [void](Do-Op $app $r $CM.RENAME { param($d) Set-Field $d 210 $nn } 60)
            $names = @([Tc523.LP]::Names('C:\A\r'))
            $r.Disk = 'on the disk: ' + (($names | ForEach-Object { Esc $_ }) -join ' | ')
            if (-not ($names.Count -eq 1 -and $names[0] -ceq $nn)) { Fail $r 'disk: the new name is not on the disk' }
        }
        Done $app $r
    }
    $r = New-Row 'rename_in_lp300' 'rename a file in a folder over 260' 'lp\L300'
    Fresh 'C:\A'; Clone 'lp\L300' 'C:\A'
    $app = Start-Tc $r 'C:\A\lp\L300'
    if (Alive $app) {
        $cur = Dive $app $r 'C:\A\lp\L300'
        if ($cur -ne '<lost>') {
            Focus-First $app
            $old = @(Files-In $cur)[0]; $nn = (U 'ren_\u65e5\u672c\u8a9e_') + $old
            [void](Do-Op $app $r $CM.RENAME { param($d) Set-Field $d 210 $nn } 60)
            $names = @([Tc523.LP]::Names($cur))
            $r.Disk = "length $(($cur + '\' + $nn).Length); on the disk: " + (($names | ForEach-Object { Esc $_ }) -join ' | ')
            if (-not ($names.Count -eq 1 -and $names[0] -ceq $nn)) { Fail $r 'disk: the new name is not on the disk' }
        }
        else { Fail $r 'walk: the folder was not reached' }
    }
    Done $app $r
}

# ---------------- find (Alt+F7): the results list against the manifest
function Find-Test([string]$id, [string]$named, [string]$containing, [string]$lookIn, [string[]]$expect) {
    $r = New-Row $id 'find (Alt+F7)' ("named '$(Esc $named)' containing '$(Esc $containing)' in $lookIn")
    $app = Start-Tc $r $lookIn
    if (Alive $app) {
        $known = @(Get-Tops $app); Cmd $app $CM.FIND
        $fd = Wait-NewWin $app $known 15
        if ($fd -eq [IntPtr]::Zero) { Fail $r 'the Find window did not open' }
        else {
            Start-Sleep -Milliseconds 800
            $ok1 = Set-Field $fd 2505 $named; $ok2 = Set-Field $fd 2501 $lookIn; $ok3 = Set-Field $fd 2504 $containing
            if (-not ($ok1 -and $ok2 -and $ok3)) { Fail $r 'a Find field did not take the text' }
            $sub = [Tc523.Win]::GetDlgItem($fd, 2503); if ($sub -ne [IntPtr]::Zero -and [Tc523.Win]::SendR($sub, 0x00F0, 0, 0, 5000) -ne 1) { Click $sub; Start-Sleep -Milliseconds 300 }
            $btn = [Tc523.Win]::GetDlgItem($fd, 2509); if ($btn -eq [IntPtr]::Zero) { $btn = [Tc523.Win]::GetDlgItem($fd, 1) }
            Click $btn; Start-Sleep -Seconds 2
            $fin = Wait-Until { -not (Alive $app) -or ((Btn-Text $btn) -notmatch 'Stop') } 300 500
            if (-not $fin) { Fail $r 'timeout: the search did not end in 300 s' }
            Serve $app $r 20 1 @($fd)
            $lv = [Tc523.Win]::GetDlgItem($fd, 2510)
            $rows = @(); if ($lv -ne [IntPtr]::Zero) { $rows = @([Tc523.Win]::LvItems($lv, 2, 5000)) }
            $hits = @($rows | ForEach-Object { ($_ -split "`t")[0] })
            # the results list shows an unpaired surrogate as U+FFFD by design (feature 042, SalU8ToWDisplay)
            $miss = @($expect | Where-Object { $hits -cnotcontains (Shown-Name $_) })
            $r.Disk = "expected=$($expect.Count) found=$($hits.Count) missing=$($miss.Count)"
            if ($miss.Count -or $expect.Count -eq 0) { Fail $r ('find: ' + $r.Disk) }
            $r.Notes += @($miss | Select-Object -First 20 | ForEach-Object { 'NOT FOUND ' + (Esc $_) })
            $r.Notes += @($hits | Select-Object -First 10 | ForEach-Object { 'HIT ' + (Esc $_) })
            [void](Shot "$StateName`_$id" $fd)
            [void][Tc523.Win]::Post($fd, 0x0010, 0, 0); Start-Sleep -Milliseconds 800
        }
    }
    Done $app $r
}
$T['find'] = {
    $man = @(Import-Csv -LiteralPath $Manifest -Encoding UTF8 | ForEach-Object { $_ | Add-Member -NotePropertyName Rel -NotePropertyValue ([Tc523.LP]::FromHex($_.RelHex)) -PassThru })
    function Leafs([scriptblock]$pred) { return @($man | ForEach-Object { $_.Rel.Substring($_.Rel.LastIndexOf('\') + 1) } | Where-Object $pred | Sort-Object -Unique) }
    $ja = U '\u65e5\u672c\u8a9e'; $zl = U '\u017elu\u0165'; $em = U '\uD83D\uDE00'; $hi = [string][char]0xD83D
    Find-Test 'find_name_ja' "*$ja*" '' $TD (Leafs { $_.Contains($ja) })
    Find-Test 'find_name_cs' "*$zl*" '' $TD (Leafs { $_.Contains($zl) })
    Find-Test 'find_name_emoji' "*$em*" '' $TD (Leafs { $_.Contains($em) })
    # a lone high surrogate in the mask matches the lone one only, never the first half of a pair (WTF-8 bytes)
    Find-Test 'find_name_surrogate' "*_$hi*" '' "$TD\x" (Leafs { $_ -cmatch '_\uD83D(?![\uDC00-\uDFFF])' })
    Find-Test 'find_name_nfd' ('*' + (U 'e\u0301') + '*') '' "$TD\n" (Leafs { $_.Contains((U 'e\u0301')) })
    Find-Test 'find_name_F32000' 'F32000_*' '' "$TD\lp" (Leafs { $_ -like 'F32000_*' })
    Find-Test 'find_name_F1000' 'F1000_*' '' "$TD\lp" (Leafs { $_ -like 'F1000_*' })
    Find-Test 'find_content_ascii' '*.txt' 'NEEDLE_ASCII_42' "$TD\t" @('utf8_bom.txt', 'utf8_nobom.txt', 'cp1250.txt', 'cp1251.txt', 'cp932.txt', (U 'hled\u00e1n\u00ed_\u65e5\u672c\u8a9e_\uD83D\uDE00.txt'))
    Find-Test 'find_content_cs' '*.txt' (U '\u017elu\u0165ou\u010dk\u00fd') "$TD\t" @('utf8_bom.txt', 'utf8_nobom.txt')
    Find-Test 'find_content_ja' '*.txt' (U '\u65e5\u672c\u8a9e\u30c6\u30ad\u30b9\u30c8') "$TD\t" @('utf8_bom.txt', 'utf8_nobom.txt')
}

# ---------------- view (F3): the viewer opens with the name in its title; the long-line files are closed
# with WM_CLOSE while the viewer may still ask about the long line (the close that crashed 0.6.1, feature 515)
function View-Test([string]$id, [string]$startDir, [string]$fileDir, [string]$leaf) {
    $r = New-Row $id 'view (F3), then the viewer closed' (Esc "$fileDir\$leaf (length $(("$fileDir\$leaf").Length))")
    $app = Start-Tc $r $startDir
    if (Alive $app) {
        $cur = $startDir
        if ($fileDir -ne $startDir) { $cur = Dive $app $r $startDir $fileDir }
        if ($cur -cne $fileDir) { Fail $r 'walk: the folder was not reached' }
        else {
            $files = @([Tc523.LP]::Names($fileDir)); $found = $false
            Key $app $VK.HOME
            for ($k = 0; $k -lt ($files.Count + 2); $k++) {
                Key $app $VK.DOWN
                Clear-Clip; Cmd $app $CM.CLIPNAME; [void](Sync $app); Start-Sleep -Milliseconds 200
                $nm = Clip-Text
                if ($nm -ceq $leaf) { $found = $true; break }
            }
            if (-not $found) { Fail $r 'the file could not be focused' }
            else {
                $known = @(Get-Tops $app); Cmd $app $CM.VIEW
                $vw = [IntPtr]::Zero
                [void](Wait-Until { foreach ($h in (Get-Tops $app)) { if ($known -notcontains $h -and [Tc523.Win]::Cls($h) -eq $ViewerClass) { $script:vwh = $h; return $true } }; return (-not (Alive $app)) } 15 200)
                $vw = $script:vwh; $script:vwh = [IntPtr]::Zero
                Start-Sleep -Seconds 3
                $other = @(Get-Tops $app | Where-Object { $known -notcontains $_ -and $_ -ne $vw })
                foreach ($h in $other) { $d = Describe $h; $r.Dialogs += ('with the viewer: ' + $d); if ($d -match $FatalRx) { $r.Crash += $d; Fail $r 'crash: window' } }
                if ($null -eq $vw -or $vw -eq [IntPtr]::Zero) { Fail $r 'view: no viewer window' }
                else {
                    $title = [Tc523.Win]::Title($vw)
                    $r.Disk = "viewer title length $($title.Length): '$(Esc ($title.Substring([Math]::Max(0, $title.Length - 80))))'"
                    # the title is '<full name> - Viewer...', or for a name over 259 bytes '...<its end> - Viewer...'
                    $full = "$fileDir\$leaf"; $cut = $title.IndexOf(' - Viewer'); $shown = $(if ($cut -ge 0) { $title.Substring(0, $cut) } else { $title })
                    $okTitle = ($shown -ceq $full) -or ($shown.StartsWith('...') -and $shown.Length -gt 43 -and $full.EndsWith($shown.Substring(3), [StringComparison]::Ordinal))
                    if (-not $okTitle) { Fail $r 'view: the title does not show the file name (the end of the full name)' }
                    [void](Shot "$StateName`_$id" $vw)
                    [void][Tc523.Win]::Post($vw, 0x0010, 0, 0)   # as the person closing it from the taskbar, a box may be open
                    [void](Wait-Until { -not [Tc523.Win]::IsWindow($vw) -or -not (Alive $app) } 15 200)
                    if ((Alive $app) -and [Tc523.Win]::IsWindow($vw)) { Serve $app $r 15 1 }
                }
            }
        }
    }
    Done $app $r
}
$T['view'] = {
    foreach ($f in @('utf8_bom.txt', 'utf16le.txt', 'cp1250.txt', (U 'hled\u00e1n\u00ed_\u65e5\u672c\u8a9e_\uD83D\uDE00.txt'))) { View-Test ('view_t_' + [IO.Path]::GetFileNameWithoutExtension(($f -replace '[^\x20-\x7e]', 'u'))) "$TD\t" "$TD\t" $f }
    View-Test 'view_name_ja' "$TD\u" "$TD\u" (U '\u65e5\u672c\u8a9e\u30d5\u30a9\u30eb\u30c0.txt')
    View-Test 'view_name_surrogate' "$TD\x" "$TD\x" ('lone_high_' + [char]0xD83D + '.txt')
    View-Test 'view_name_cjk255' "$TD\c" "$TD\c" ((Rep3 (U '\u65e5\u672c\u8a9e') 251) + '.txt')
    foreach ($L in 1000, 32000) {
        $dir = Deepest "$TD\lp\L$L"; $leaf = @(Files-In $dir)[0]
        View-Test "view_lp$L" "$TD\lp\L$L" $dir $leaf
    }
}
function Rep3([string]$s, [int]$n) { $sb = New-Object Text.StringBuilder; while ($sb.Length -lt $n) { [void]$sb.Append($s) }; return $sb.ToString().Substring(0, $n) }

# ---------------- compare (Ctrl+F10): exactly the changed file selected
$T['compare'] = {
    foreach ($c in @(@('compare_unicode', 'u'), @('compare_lu300', 'lu\L300'), @('compare_ld1000', 'ld\L1000'))) {
        $r = New-Row $c[0] 'compare directories (one file differs)' $c[1]
        Fresh 'C:\A'; Fresh 'C:\B'; Clone $c[1] 'C:\A'; Clone $c[1] 'C:\B'
        $da = Deepest "C:\A\$($c[1])"; $db = Deepest "C:\B\$($c[1])"
        if ($c[1] -eq 'u') { $da = 'C:\A\u'; $db = 'C:\B\u' }
        $victim = @(Files-In $db)[0]; [Tc523.LP]::WriteText("$db\$victim", 'changed content - longer than the original line')
        $app = Start-Tc $r 'C:\A' 'C:\B'
        if (Alive $app) {
            $okL = Set-Loc $app $r $da $CM.LEFT_CHANGEDIR; $okR = Set-Loc $app $r $db $CM.RIGHT_CHANGEDIR
            $loc = Get-Loc $app
            if ($loc.TrimEnd('\') -cne $da) { Fail $r ("location: the left panel shows length $($loc.Length), expected $($da.Length)") }
            [void](Do-Op $app $r $CM.COMPARE $null 120)
            $sel = @(Selected-Files $app | ForEach-Object { $_.Substring($_.LastIndexOf('\') + 1) })
            $r.Disk = "selected: " + (($sel | ForEach-Object { Esc $_ }) -join ' | ') + " (expected $(Esc $victim))"
            if (-not ($sel.Count -eq 1 -and $sel[0] -ceq $victim)) { Fail $r 'compare: the selection is not exactly the changed file' }
        }
        Done $app $r
    }
}

# ---------------- pack (Alt+F5) into ZIP, extracted by the suite's own reader and verified
# extracts the archive with the suite's own reader (WTF-8 names kept; .NET's ZipArchive turns them into U+FFFD)
function Expand-ZipLP([string]$zip, [string]$dest) { return [Tc523.Zip]::Extract($zip, $dest) }
$T['pack'] = {
    # pack_c255 and pack_long reach the plug-in interface's 259-byte relative names (known-failures.json)
    foreach ($g in @(@('pack_unicode', @('u', 'n', 'x')), @('pack_c255', @('c')), @('pack_long', @('lp\L300', 'lu\L300', 'lp\L1000')))) {
        $r = New-Row $g[0] 'pack (Alt+F5) into ZIP' ($g[1] -join ',')
        Fresh 'C:\A'; Fresh 'C:\B'; Fresh 'C:\X'; foreach ($c in $g[1]) { Clone $c 'C:\A' }
        $zip = "C:\B\$($g[0]).zip"
        $app = Start-Tc $r 'C:\A' 'C:\B'
        if (Alive $app) {
            Cmd $app $CM.SELECTALL; [void](Sync $app)
            [void](Do-Op $app $r $CM.PACK { param($d) Set-Field $d 210 $zip } 600)
            if (-not [Tc523.LP]::Exists($zip)) { Fail $r 'disk: the archive was not made' }
            else {
                try { $n = Expand-ZipLP $zip 'C:\X'; $r.Notes += "archive entries: $n"; [void](Verify-Disk $r 'C:\X' (($g[1]) -join ',') $Manifest) }
                catch { Fail $r ('disk: the archive cannot be extracted: ' + $_.Exception.Message) }
            }
        }
        Done $app $r
    }
}

# ---------------- unpack (Alt+F9) and copying out of a browsed archive
$T['unpack'] = {
    # legacy_cp1250.tar / .cab / .iso: the TAR, UnCAB and UnISO plug-ins read a legacy name like ZIP (review 2 of 523)
    foreach ($z in 'unicode.zip', 'longpath.zip', 'legacy_cp852.zip', 'legacy_cp1250.tar', 'legacy_cp1250.cab', 'legacy_cp1250.iso') {
        $r = New-Row ('unpack_' + (($z -replace '\.zip$', '') -replace '\.', '_')) 'unpack (Alt+F9)' "z\$z"
        Fresh 'C:\A'; Fresh 'C:\B'; [Tc523.LP]::CopyTree("$TD\z\$z", "C:\A\$z")
        $app = Start-Tc $r 'C:\A' 'C:\B'
        if (Alive $app) {
            Focus-First $app
            [void](Do-Op $app $r $CM.UNPACK { param($d) Set-Field $d 210 'C:\B' } 600)
            [void](Verify-Disk $r 'C:\B' '' "$TD\z\$z.manifest.csv")
        }
        Done $app $r
    }
    foreach ($z in 'unicode', 'longpath') {
        $r = New-Row "unpack_browse_$z" 'Enter into the archive, select all, copy (F5) out' "z\$z.zip"
        Fresh 'C:\A'; Fresh 'C:\B'; [Tc523.LP]::CopyTree("$TD\z\$z.zip", "C:\A\$z.zip")
        $app = Start-Tc $r 'C:\A' 'C:\B'
        if (Alive $app) {
            Focus-First $app; Key $app $VK.RETURN; Start-Sleep -Seconds 2; Serve $app $r 30 1
            Cmd $app $CM.SELECTALL; [void](Sync $app)
            [void](Do-Op $app $r $CM.COPY { param($d) Set-Field $d 210 'C:\B\' } 600)
            [void](Verify-Disk $r 'C:\B' '' "$TD\z\$z.zip.manifest.csv")
        }
        Done $app $r
    }
}

# ------------------------------------------------------------------ run
$order = @('browse', 'copy', 'move', 'delete', 'rename', 'find', 'view', 'compare', 'pack', 'unpack')
$run = if ($Tests -contains 'all') { $order } else { @($order | Where-Object { $Tests -contains $_ }) }
Log "=== SUITE $StateName exe=$Exe ACP=$([Tc523.Sys]::GetACP()) OEMCP=$([Tc523.Sys]::GetOEMCP()) LongPaths=$([Tc523.Sys]::LongPaths()) tests=$($run -join ',')"
foreach ($name in $run) {
    Log "----- GROUP $name"
    $before = $Rows
    try { & $T[$name] }
    catch {
        Log "GROUP $name EXCEPTION: $_ $($_.ScriptStackTrace)"
        $r = New-Row "${name}_harness" 'harness' ''; Fail $r ('harness: ' + $_.Exception.Message); Save-Row $r; $script:Rows++
    }
    Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $Exe } | ForEach-Object { Log "leftover process $($_.Id) killed"; try { $_.Kill() } catch {} }
    # a group that gave no row tested nothing: a failure, never silence (review of 523)
    if ($Rows -eq $before) { $r = New-Row "${name}_harness" 'harness' ''; Fail $r 'harness: the group gave no row'; Save-Row $r; $script:Rows++ }
    # the groups that ran to their end, checked by the host against the groups it asked for
    Add-Content -LiteralPath (Join-Path $StateOut 'groups.txt') -Value ('{0} {1}' -f $name, ($Rows - $before)) -Encoding ASCII
}
Log "=== SUITE DONE $StateName rows=$Rows"
Set-Content -LiteralPath (Join-Path $StateOut 'SUITE_DONE') -Value "rows=$Rows" -Encoding ASCII
