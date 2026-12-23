<#
Feature 539 probe, INSIDE Windows Sandbox (started by ads539_sbx.ps1). -Setup (as System): V: = FAT32, W: = NTFS,
X: = a small NTFS disk (virtual disks). -Label <x>: the rows with the build C:\map\b_<x>. A folder D with streams of
its own is moved / copied by F6 / F5 to a place where a folder D exists already:
  MOVE-SAME, MOVE-OTHER, COPY   NTFS, the same volume / another one: the streams (a long one, a Chinese name) are in the
               target, the file inside too, the source folder is gone (move) or whole (copy)
  NESTED       the stream is on D\E, D\E exists in the target
  RACE         the target folder did not exist when the operation was prepared, it is made while a question waits
  SAMEDATA     the target has the same stream with the same data: no question
  DIFF-YES     the target has a stream of the same name with other data: a question, Yes = the source's data
  DIFF-SKIP    Skip: the target keeps its data, the source folder and its stream stay, the file inside is moved
  DIFF-SKIPN   the same one level deeper
  DIFF-CANCEL  Cancel: neither side changed, also for the other stream of the folder
  DIFF-CANCELMANY  Cancel at the first stream, before 60 others that both sides have: all of them stay in the target
  DIFF-COPYSK  a copy, Skip: the target keeps its data, the rest is copied
  DIFF-SKIPALL "Skip All" given for a file of another folder: the stream is not asked about, both sides keep theirs
  JUNCTION     the target folder is a junction to a read-only folder: that folder gets the streams, the attribute stays
  READONLY     the target folder is read-only: the stream comes, the attribute stays
  FULL         no room for the stream on X: - the error's Skip: the source is whole, the target folder is there
               (it was empty) and holds no half stream
  FAT-YES, FAT-SKIP, FAT-CANCEL, FAT-COPY, FAT-NEST   the target disk is FAT32: the "streams will be lost" question
  FAT-ZONE     only Zone.Identifier: no question
  NOSTREAM, NEW   controls: no stream at all; the target folder does not exist
  RV-*         rows of the second reviewer: disk full after an agreed replacement (Cancel, Skip, Retry with room made),
               a locked target stream (Retry, Skip), "Yes" then "Cancel", "Yes" "Skip" "Yes", FAT32 with streams on two levels
  LIFE         the program ended by itself with code 0, no crash report
#>
param([switch]$Setup, [switch]$Heap, [string]$Label = '', [string]$Only = '')
$ErrorActionPreference = 'Continue'
if (-not (Test-Path 'C:\map\out')) { Write-Output 'NOT RUN: inside Windows Sandbox only'; exit 3 }
if ($Setup) {
    if ($Heap) {
        # page heap for the program: new memory is filled with a pattern, never zero by luck (a value read
        # before it is set is then seen; without it DIFF-CANCELMANY passed with that very mistake in the code)
        & reg.exe add 'HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options\tandemcommander.exe' /v GlobalFlag /t REG_DWORD /d 0x02000000 /f | Out-Null
        & reg.exe add 'HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options\tandemcommander.exe' /v PageHeapFlags /t REG_DWORD /d 0 /f | Out-Null
        'page heap on'
    }
    [void][IO.Directory]::CreateDirectory('C:\P'); & icacls.exe C:\P /grant 'Everyone:(OI)(CI)F' /T | Out-Null
    foreach ($d in @(@('fat', 300, 'fat32', 'V'), @('ntfs', 300, 'ntfs', 'W'), @('small', 16, 'ntfs', 'X'))) {
        $f = "C:\$($d[0]).vhd"
        Set-Content -LiteralPath C:\dp.txt -Value @("create vdisk file=$f maximum=$($d[1]) type=expandable", "select vdisk file=$f", 'attach vdisk', 'create partition primary', "format fs=$($d[2]) quick", "assign letter=$($d[3])") -Encoding ASCII
        & diskpart.exe /s C:\dp.txt | Out-Null
        "$($d[3]): $(Test-Path "$($d[3]):\") $((New-Object IO.DriveInfo $d[3]).DriveFormat)"
        & icacls.exe "$($d[3]):\" /grant 'Everyone:(OI)(CI)F' 2>$null | Out-Null
    }
    exit 0
}
$StateOut = "C:\map\out\$Label"; $StateName = $Label
[void][IO.Directory]::CreateDirectory($StateOut)
$Dst = "C:\TC_$Label"; & robocopy "C:\map\b_$Label" $Dst /E /NFL /NDL /NJH /NJS /NP | Out-Null
$Exe = "$Dst\tandemcommander.exe"
New-Item -ItemType Directory -Force C:\lib | Out-Null; Copy-Item C:\map\regression\* C:\lib -Force
. C:\lib\lib.ps1
$res = "C:\map\out\results_$Label.txt"; Remove-Item -LiteralPath $res -Force -ErrorAction SilentlyContinue
function Out-Row([bool]$ok, [string]$id, [string]$t) { [IO.File]::AppendAllText($res, ('{0} {1}: {2}' -f $(if ($ok) { 'PASS' } else { 'FAIL' }), $id, (Esc $t)) + "`r`n") }
function Want([string]$id) { return (-not $Only) -or (@($Only -split ';' | Where-Object { $id -like "$_*" }).Count -gt 0) }

# a fresh configuration, kept for every start (lib.ps1 Restore-Config)
& cmd.exe /c 'reg delete "HKCU\Software\Tandem Commander" /f >nul 2>&1'
$p = Start-Process -FilePath $Exe -ArgumentList @('-l', 'C:\', '-r', 'C:\') -PassThru
$sw = [Diagnostics.Stopwatch]::StartNew()
while ($sw.Elapsed.TotalSeconds -lt 12 -and -not $p.HasExited) { foreach ($h in [Tc523.Win]::Top([uint32]$p.Id)) { if ([Tc523.Win]::Cls($h) -eq '#32770') { [void][Tc523.Win]::Post($h, 0x0111, 1, 0) } }; Start-Sleep -Milliseconds 400 }
[void]$p.CloseMainWindow(); [void]$p.WaitForExit(20000); if (-not $p.HasExited) { $p.Kill() }
$k = 'HKCU\Software\Tandem Commander\Settings\Configuration'
& reg.exe add $k /v 'Language' /t REG_SZ /d 'english.slg' /f | Out-Null
& reg.exe add "$k\Confirmation" /v 'Close Salamander' /t REG_DWORD /d 0 /f | Out-Null
& cmd.exe /c "reg export `"HKCU\Software\Tandem Commander`" `"$env:TEMP\tc523_config.reg`" /y >nul 2>&1"

$cn = [string][char]0x4e2d + [char]0x6587
function Put([string]$p, [string]$t) { [Tc523.LP]::WriteText($p, $t) }
# a stream's text, a short form of a long one, '-' when there is none
function St([string]$p) { try { $b = [Tc523.LP]::ReadBytes($p) } catch { return '-' }; if ($b.Length -gt 40) { return "$($b.Length):" + [Tc523.LP]::Sha256Bytes($b).Substring(0, 8) }; return [Text.Encoding]::UTF8.GetString($b) }
function There([string]$p) { return [Tc523.LP]::Exists($p) }
$rnd = New-Object byte[] 3000000; (New-Object Random 5).NextBytes($rnd); $big = "$($rnd.Length):" + [Tc523.LP]::Sha256Bytes($rnd).Substring(0, 8)

# one row: $prep makes the two sides ($src = the folder shown in the panel, $tgt = the target), everything in $src is
# selected and moved / copied; $answers = @(regex of a window's text, button regex), others close the row as unexpected
function Ads-Row([string]$id, [string]$op, [string]$tgt, [scriptblock]$prep, [object[]]$answers, [scriptblock]$check, [scriptblock]$onFirst = $null) {
    if (-not (Want $id)) { return }
    # one program for all rows (a start and an exit cost 10 s a row); a crash ends it and the next row starts a new one
    $r = New-Row $id $op ''; $src = "C:\P\s_$id"
    foreach ($d in @($src, $tgt)) { if ([Tc523.LP]::Exists($d)) { [Tc523.LP]::RemoveTree($d) }; [Tc523.LP]::MkDirs($d) }
    & $prep $src $tgt
    if ($script:app -and (Alive $script:app)) { [void](Set-Loc $script:app $script:r1 $src) } else { $script:r1 = $r; $script:app = Start-Tc $r $src 'C:\' }
    $app = $script:app
    Cmd $app $CM.SELECTALL; [void](Sync $app); Start-Sleep -Milliseconds 300
    $known = @(Get-Tops $app); Cmd $app $(if ($op -eq 'move') { $CM.MOVE } else { $CM.COPY })
    $d = Wait-NewWin $app $known 15
    $okf = Set-Field $d 210 "$tgt\"
    [void][Tc523.Win]::Post($d, 0x0111, 1, 0); [void](Wait-Until { -not [Tc523.Win]::IsWindow($d) } 5 50)
    $hits = @(); $odd = @(); $quiet = 0; $t = [Diagnostics.Stopwatch]::StartNew(); $n = 0
    while ($quiet -lt 12 -and $t.Elapsed.TotalSeconds -lt 60) {
        Start-Sleep -Milliseconds 250
        $w = @(Get-Others $app | Where-Object { [Tc523.Win]::IsWindowEnabled($_) -and @(Button-Texts $_ | Where-Object { $_ -match '^(Yes|OK|Skip|Retry|Ignore|No|Close)$' }).Count })
        if ($w.Count -eq 0) { if (@(Get-Others $app).Count -eq 0) { $quiet++ }; continue }
        $quiet = 0; Start-Sleep -Milliseconds 300; $n++
        $txt = Describe $w[0]; [void](Shot "$Label`_$id`_$n" $w[0]); $hit = $false
        if ($onFirst -and $n -eq 1) { & $onFirst $src $tgt }
        foreach ($a in $answers) { if ($txt -match $a[0]) { $hits += $a[0]; if ($a.Count -gt 2) { & $a[2] $src $tgt }; [void](Click-Rx $w[0] $a[1]); $hit = $true; break } }
        if (-not $hit) { $odd += $txt; if (-not (Click-Rx $w[0] '^(Cancel|OK|Close)$')) { [void][Tc523.Win]::Post($w[0], 0x0010, 0, 0) } }
        Start-Sleep -Milliseconds 300
        if ($n -gt 20) { break }
    }
    $script:asked = $hits -join ','
    $v = & $check $src $tgt   # @(ok, text)
    Out-Row ($v[0] -and $odd.Count -eq 0 -and $okf) $id ("asked [$($script:asked)] $($v[1])" + $(if ($odd.Count) { ' UNEXPECTED ' + ($odd -join ' || ') } else { '' }))
    if (-not (Alive $app)) { End-Life } else { [void](Set-Loc $app $script:r1 'C:\P') }
}
function End-Life { if (-not $script:app) { return }; End-Row $script:app $script:r1 $null; $script:app = $null; $c = @($script:r1.Reasons + $script:r1.Crash); Out-Row ($c.Count -eq 0) 'LIFE' "the program ended with $($script:r1.Exit) $($c -join '; ')" }
$two = { param($s, $t) [Tc523.LP]::MkDirs("$s\D"); [Tc523.LP]::MkDirs("$t\D"); Put "$s\D\f.txt" 'file'; Put "$s\D:$cn" 'one'; [Tc523.LP]::WriteBytes("$s\D:big", $rnd) }
function Is2([string]$d) { return ((St "$d`:$cn") -eq 'one' -and (St "$d`:big") -eq $big) }
function Show([string]$d) { return "$cn='$(St "$d`:$cn")' big='$(St "$d`:big")' file '$(St "$d\f.txt")'" }
$moved = { param($s, $t) @(((Is2 "$t\D") -and (St "$t\D\f.txt") -eq 'file' -and -not (There "$s\D") -and $asked -eq ''), "target $(Show "$t\D"); source there $(There "$s\D")") }
Ads-Row 'MOVE-SAME' 'move' 'C:\P\tgt' $two @() $moved
Ads-Row 'MOVE-OTHER' 'move' 'W:\tgt' $two @() $moved
Ads-Row 'COPY' 'copy' 'W:\tgt' $two @() { param($s, $t) @(((Is2 "$t\D") -and (Is2 "$s\D") -and (St "$t\D\f.txt") -eq 'file' -and $asked -eq ''), "target $(Show "$t\D"); source $(Show "$s\D")") }
Ads-Row 'NESTED' 'move' 'W:\tgt' { param($s, $t) [Tc523.LP]::MkDirs("$s\D\E"); [Tc523.LP]::MkDirs("$t\D\E"); Put "$s\D\E:n" 'deep' } @() { param($s, $t) @(((St "$t\D\E:n") -eq 'deep' -and -not (There "$s\D")), "target '$(St "$t\D\E:n")'; source there $(There "$s\D")") }
Ads-Row 'RACE' 'move' 'W:\tgt' { param($s, $t) [Tc523.LP]::MkDirs("$s\A"); [Tc523.LP]::MkDirs("$t\A"); Put "$s\A\f.txt" 'new'; Put "$t\A\f.txt" 'old'; [Tc523.LP]::MkDirs("$s\B"); Put "$s\B:n" 'late' } @(, @('Confirm File Overwrite', '^Yes$')) { param($s, $t) @(((St "$t\B:n") -eq 'late' -and (There "$t\B\mark.txt") -and -not (There "$s\B")), "target B '$(St "$t\B:n")', made meanwhile $(There "$t\B\mark.txt"); source there $(There "$s\B")") } { param($s, $t) [Tc523.LP]::MkDirs("$t\B"); Put "$t\B\mark.txt" 'm' }
Ads-Row 'SAMEDATA' 'move' 'W:\tgt' { param($s, $t) & $two $s $t; Put "$t\D:$cn" 'one'; [Tc523.LP]::WriteBytes("$t\D:big", $rnd) } @() $moved
$diff = { param($s, $t) [Tc523.LP]::MkDirs("$s\D"); [Tc523.LP]::MkDirs("$t\D"); Put "$s\D\f.txt" 'file'; Put "$s\D:a" 'extra'; Put "$s\D:c" 'fromsource'; Put "$t\D:c" 'fromtarget' }
function ShowD([string]$d) { return "a='$(St "$d`:a")' c='$(St "$d`:c")' file '$(St "$d\f.txt")'" }
Ads-Row 'DIFF-YES' 'move' 'W:\tgt' { param($s, $t) & $diff $s $t; & attrib.exe +h "$t\D" } @(, @('Confirm File Overwrite', '^Yes$')) { param($s, $t) @(($asked -ne '' -and (ShowD "$t\D") -eq "a='extra' c='fromsource' file 'file'" -and -not (There "$s\D")), "target $(ShowD "$t\D"); source there $(There "$s\D")") }
Ads-Row 'DIFF-SKIP' 'move' 'W:\tgt' $diff @(, @('Confirm File Overwrite', '^Skip$')) { param($s, $t) @(($asked -ne '' -and (ShowD "$t\D") -eq "a='extra' c='fromtarget' file 'file'" -and (St "$s\D:c") -eq 'fromsource'), "target $(ShowD "$t\D"); source $(ShowD "$s\D")") }
Ads-Row 'DIFF-SKIPN' 'move' 'W:\tgt' { param($s, $t) [Tc523.LP]::MkDirs("$s\D\E"); [Tc523.LP]::MkDirs("$t\D\E"); Put "$s\D\E:c" 'fromsource'; Put "$t\D\E:c" 'fromtarget' } @(@('Confirm File Overwrite', '^Skip$'), @('Error Deleting', '^Skip$')) { param($s, $t) @(($asked -like 'Confirm File*' -and (St "$t\D\E:c") -eq 'fromtarget' -and (St "$s\D\E:c") -eq 'fromsource'), "target '$(St "$t\D\E:c")'; source '$(St "$s\D\E:c")'") }
Ads-Row 'DIFF-CANCEL' 'move' 'W:\tgt' $diff @(, @('Confirm File Overwrite', '^Cancel$')) { param($s, $t) @(($asked -ne '' -and (ShowD "$t\D") -eq "a='-' c='fromtarget' file '-'" -and (ShowD "$s\D") -eq "a='extra' c='fromsource' file 'file'"), "target $(ShowD "$t\D"); source $(ShowD "$s\D")") }
$many = { param($s, $t) [Tc523.LP]::MkDirs("$s\D"); [Tc523.LP]::MkDirs("$t\D"); foreach ($k in 0..60) { $n = 'm{0:00}' -f $k; Put "$t\D:$n" "t$k"; Put "$s\D:$n" "s$k" } }
Ads-Row 'DIFF-CANCELMANY' 'move' 'W:\tgt' $many @(, @('Confirm File Overwrite', '^Cancel$')) { param($s, $t) $lt = @(0..60 | Where-Object { (St ("$t\D:m{0:00}" -f $_)) -ne "t$_" }); $ls = @(0..60 | Where-Object { (St ("$s\D:m{0:00}" -f $_)) -ne "s$_" }); @(($asked -eq 'Confirm File Overwrite' -and $lt.Count -eq 0 -and $ls.Count -eq 0), "of 61 streams lost or changed: target $($lt.Count), source $($ls.Count)") }
Ads-Row 'DIFF-COPYSK' 'copy' 'W:\tgt' $diff @(, @('Confirm File Overwrite', '^Skip$')) { param($s, $t) @(($asked -ne '' -and (ShowD "$t\D") -eq "a='extra' c='fromtarget' file 'file'" -and (ShowD "$s\D") -eq "a='extra' c='fromsource' file 'file'"), "target $(ShowD "$t\D"); source $(ShowD "$s\D")") }
Ads-Row 'READONLY' 'move' 'W:\tgt' { param($s, $t) & $two $s $t; & attrib.exe +r "$t\D" } @() { param($s, $t) $a = [string](Get-Item "$t\D").Attributes; $v = & $moved $s $t; & attrib.exe -r "$t\D" | Out-Null; @(($v[0] -and $a -match 'ReadOnly'), "$($v[1]); attributes $a") }
Ads-Row 'FULL' 'move' 'X:\tgt' { param($s, $t) [Tc523.LP]::MkDirs("$s\D"); [Tc523.LP]::MkDirs("$t\D"); Put "$s\D\f.txt" 'file'; Put "$s\D:a" 'extra'; $b = New-Object byte[] 20000000; [Tc523.LP]::WriteBytes("$s\D:zbig", $b) } @(@('enough space on target', '^(Yes|OK|Ignore)$'), @('zbig', '^Skip$')) { param($s, $t) @(($asked -match 'zbig' -and (There "$t\D") -and (St "$t\D:zbig") -eq '-' -and (St "$t\D:a") -eq '-' -and (St "$s\D:a") -eq 'extra' -and (St "$s\D:zbig") -like '20000000:*' -and (St "$s\D\f.txt") -eq 'file'), "target there $(There "$t\D") a '$(St "$t\D:a")' zbig '$(St "$t\D:zbig")'; source a '$(St "$s\D:a")' zbig '$(St "$s\D:zbig")' file '$(St "$s\D\f.txt")'") }
Ads-Row 'JUNCTION' 'move' 'W:\tgt' { param($s, $t) if (There 'W:\real') { & attrib.exe -r W:\real | Out-Null; [Tc523.LP]::RemoveTree('W:\real') }; & $two $s $t; [Tc523.LP]::RemoveTree("$t\D"); [Tc523.LP]::MkDirs('W:\real'); & cmd.exe /c "mklink /j $t\D W:\real" | Out-Null; & attrib.exe +r W:\real } @() { param($s, $t) $a = [string](Get-Item 'W:\real').Attributes; & attrib.exe -r W:\real | Out-Null; @(((Is2 'W:\real') -and -not (There "$s\D") -and $a -match 'ReadOnly' -and $asked -eq ''), "junction's folder $(Show 'W:\real') $a; source there $(There "$s\D")") }
Ads-Row 'DIFF-SKIPALL' 'move' 'W:\tgt' { param($s, $t) & $diff $s $t; [Tc523.LP]::MkDirs("$s\A"); [Tc523.LP]::MkDirs("$t\A"); Put "$s\A\g.txt" 'new'; Put "$t\A\g.txt" 'old' } @(@('g\.txt', '^Skip All$'), @('Error Deleting', '^Skip$')) { param($s, $t) @(($asked -like 'g*' -and $asked -notmatch 'Overwrite' -and (ShowD "$t\D") -eq "a='extra' c='fromtarget' file 'file'" -and (St "$s\D:c") -eq 'fromsource'), "target $(ShowD "$t\D"); source $(ShowD "$s\D")") }
$loss = 'Alternate Data Streams Loss'
$srcWhole = { param($s, $t) @(($asked -eq $loss -and (Is2 "$s\D") -and (St "$s\D\f.txt") -eq 'file' -and -not (There "$t\D\f.txt")), "source $(Show "$s\D"); target file there $(There "$t\D\f.txt")") }
Ads-Row 'FAT-YES' 'move' 'V:\tgt' $two @(, @($loss, '^Yes$')) { param($s, $t) @(($asked -eq $loss -and (St "$t\D\f.txt") -eq 'file' -and -not (There "$s\D")), "target file '$(St "$t\D\f.txt")'; source there $(There "$s\D")") }
Ads-Row 'FAT-SKIP' 'move' 'V:\tgt' $two @(, @($loss, '^Skip$')) $srcWhole
Ads-Row 'FAT-CANCEL' 'move' 'V:\tgt' $two @(, @($loss, '^Cancel$')) $srcWhole
Ads-Row 'FAT-COPY' 'copy' 'V:\tgt' $two @(, @($loss, '^Skip$')) $srcWhole
Ads-Row 'FAT-NEST' 'move' 'V:\tgt' { param($s, $t) [Tc523.LP]::MkDirs("$s\D\E"); [Tc523.LP]::MkDirs("$t\D\E"); Put "$s\D\E:n" 'deep'; Put "$s\D\f.txt" 'file'; & attrib.exe +r "$s\D" } @(, @($loss, '^Skip$')) { param($s, $t) $a = [string](Get-Item "$s\D").Attributes; & attrib.exe -r "$s\D" | Out-Null; @(($asked -eq $loss -and (St "$s\D\E:n") -eq 'deep' -and (St "$t\D\f.txt") -eq 'file' -and $a -match 'ReadOnly'), "source E '$(St "$s\D\E:n")', D $a; target file '$(St "$t\D\f.txt")'") }
Ads-Row 'FAT-ZONE' 'move' 'V:\tgt' { param($s, $t) [Tc523.LP]::MkDirs("$s\D"); [Tc523.LP]::MkDirs("$t\D"); Put "$s\D:Zone.Identifier" 'z' } @(, @($loss, '^Yes$')) { param($s, $t) @(($asked -eq '' -and -not (There "$s\D")), "source there $(There "$s\D")") }
Ads-Row 'NOSTREAM' 'move' 'W:\tgt' { param($s, $t) [Tc523.LP]::MkDirs("$s\D"); [Tc523.LP]::MkDirs("$t\D"); Put "$s\D\f.txt" 'file'; Put "$t\D:c" 'fromtarget' } @() { param($s, $t) @(((St "$t\D\f.txt") -eq 'file' -and (St "$t\D:c") -eq 'fromtarget' -and -not (There "$s\D")), "target $(ShowD "$t\D"); source there $(There "$s\D")") }
Ads-Row 'NEW' 'move' 'W:\tgt' { param($s, $t) & $two $s $t; [Tc523.LP]::RemoveTree("$t\D") } @() $moved
Add-Type -Namespace RV -Name F -MemberDefinition '[DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)] public static extern IntPtr CreateFileW(string n,uint a,uint s,IntPtr p,uint c,uint f,IntPtr t); [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);'
$script:lock = [IntPtr]::Zero
$z5 = New-Object byte[] 5000000; (New-Object Random 9).NextBytes($z5); $z5s = "$($z5.Length):" + [Tc523.LP]::Sha256Bytes($z5).Substring(0, 8)
function Unfill { Remove-Item X:\fill -Force -ErrorAction SilentlyContinue }
function Fill { $f = (New-Object IO.DriveInfo 'X').AvailableFreeSpace - 1000000; if ($f -gt 0) { $h = [IO.File]::Create('X:\fill'); $h.SetLength($f); $h.Close() } }
$sp = 'enough space on target'; $ov = 'Confirm File Overwrite'
function Four([string]$d) { return "a='$(St "$d`:a")' m='$(St "$d`:m")' own='$(St "$d`:own")' zbig='$(St "$d`:zbig")' file '$(St "$d\f.txt")'" }
$full = { param($s, $t) [Tc523.LP]::MkDirs("$s\D"); [Tc523.LP]::MkDirs("$t\D"); Put "$s\D\f.txt" 'file'; Put "$s\D:a" 'extra'; Put "$s\D:m" 'new'; Put "$t\D:m" 'old'; Put "$t\D:own" 'mine'; [Tc523.LP]::WriteBytes("$s\D:zbig", (New-Object byte[] 20000000)) }
$srcAll = "a='extra' m='new' own='-' zbig='20000000:"
Unfill
Ads-Row 'RV-FULLCANCEL' 'move' 'X:\tgt' $full @(@($sp, '^(Yes|OK|Ignore)$'), @($ov, '^Yes$'), @('zbig', '^Cancel$')) { param($s, $t) $a = Four "$t\D"; $b = Four "$s\D"; @(($asked -match 'zbig' -and $a -eq "a='-' m='new' own='mine' zbig='-' file '-'" -and $b.StartsWith($srcAll) -and $b.EndsWith("'file'")), "target $a; source $b") }
Ads-Row 'RV-FULLSKIP' 'move' 'X:\tgt' $full @(@($sp, '^(Yes|OK|Ignore)$'), @($ov, '^Yes$'), @('zbig', '^Skip$')) { param($s, $t) $a = Four "$t\D"; $b = Four "$s\D"; @(($asked -match 'zbig' -and $a -eq "a='-' m='new' own='mine' zbig='-' file '-'" -and $b.StartsWith($srcAll) -and $b.EndsWith("'file'")), "target $a; source $b") }
$pre = { param($s, $t) Unfill; [Tc523.LP]::MkDirs("$s\A"); [Tc523.LP]::MkDirs("$t\A"); Put "$s\A\g.txt" 'new'; Put "$t\A\g.txt" 'old'; [Tc523.LP]::MkDirs("$s\D"); [Tc523.LP]::MkDirs("$t\D"); Put "$s\D\f.txt" 'file'; Put "$s\D:a" 'extra'; Put "$t\D:own" 'mine'; [Tc523.LP]::WriteBytes("$s\D:zbig", $z5) }
Ads-Row 'RV-RETRYADD' 'move' 'X:\tgt' $pre @(@('g\.txt', '^Yes$', { Fill }), @('zbig', '^Retry$', { Unfill })) { param($s, $t) $a = Four "$t\D"; @(($asked -match 'zbig' -and $a -eq "a='extra' m='-' own='mine' zbig='$z5s' file 'file'" -and -not (There "$s\D")), "target $a; source there $(There "$s\D")") }
Ads-Row 'RV-RETRYREPL' 'move' 'X:\tgt' { param($s, $t) & $pre $s $t; Put "$t\D:zbig" 'oldz' } @(@('g\.txt', '^Yes$', { Fill }), @($ov, '^Yes$'), @('zbig', '^Retry$', { Unfill })) { param($s, $t) $a = Four "$t\D"; @(($asked -match 'zbig' -and $a -eq "a='extra' m='-' own='mine' zbig='$z5s' file 'file'" -and -not (There "$s\D")), "target $a; source there $(There "$s\D")") }
Unfill
Ads-Row 'RV-LOCKRETRY' 'move' 'W:\tgt' { param($s, $t) & $diff $s $t; $script:lock = [RV.F]::CreateFileW("$t\D:c", 0x80000000L, 0, [IntPtr]::Zero, 3, 0, [IntPtr]::Zero) } @(@($ov, '^Yes$'), @('D:c', '^Retry$', { [void][RV.F]::CloseHandle($script:lock) })) { param($s, $t) $a = ShowD "$t\D"; @(($asked -match 'D:c' -and $a -eq "a='extra' c='fromsource' file 'file'" -and -not (There "$s\D")), "target $a; source there $(There "$s\D")") }
Ads-Row 'RV-LOCKSKIP' 'move' 'W:\tgt' { param($s, $t) & $diff $s $t; $script:lock = [RV.F]::CreateFileW("$t\D:c", 0x80000000L, 0, [IntPtr]::Zero, 3, 0, [IntPtr]::Zero) } @(@($ov, '^Yes$'), @('D:c', '^Skip$')) { param($s, $t) [void][RV.F]::CloseHandle($script:lock); $a = ShowD "$t\D"; $b = ShowD "$s\D"; @(($asked -match 'D:c' -and $a -eq "a='-' c='fromtarget' file '-'" -and $b -eq "a='extra' c='fromsource' file 'file'"), "target $a; source $b") }
$three = { param($s, $t) [Tc523.LP]::MkDirs("$s\D"); [Tc523.LP]::MkDirs("$t\D"); foreach ($k in 'a', 'b', 'c') { Put "$s\D:$k" "s$k"; Put "$t\D:$k" "t$k" }; Put "$s\D:z" 'sz'; Put "$t\D:own" 'mine' }
function Five([string]$d) { return (@('a', 'b', 'c', 'own', 'z') | ForEach-Object { St "$d`:$_" }) -join ' ' }
Ads-Row 'RV-YESCANCEL' 'move' 'W:\tgt' $three @(@('D:a', '^Yes$'), @('D:b', '^Cancel$')) { param($s, $t) $a = Five "$t\D"; $b = Five "$s\D"; @(($asked -eq 'D:a,D:b' -and $a -eq 'ta tb tc mine -' -and $b -eq 'sa sb sc - sz'), "target $a; source $b") }
Ads-Row 'RV-YESSKIPYES' 'move' 'W:\tgt' $three @(@('D:a', '^Yes$'), @('D:b', '^Skip$'), @('D:c', '^Yes$')) { param($s, $t) $a = Five "$t\D"; $b = Five "$s\D"; @(($asked -eq 'D:a,D:b,D:c' -and $a -eq 'sa tb sc mine sz' -and $b -eq 'sa sb sc - sz'), "target $a; source $b") }
Ads-Row 'RV-FATNESTCOPY' 'move' 'V:\tgt' { param($s, $t) [Tc523.LP]::MkDirs("$s\D\E"); [Tc523.LP]::MkDirs("$t\D\E"); Put "$s\D:n" 'top'; Put "$s\D\E:n" 'deep'; Put "$s\D\f.txt" 'file' } @(, @('Alternate Data Streams Loss', '^Skip$')) { param($s, $t) @(((St "$s\D:n") -eq 'top' -and (St "$s\D\E:n") -eq 'deep' -and (St "$s\D\f.txt") -eq 'file' -and -not (There "$t\D\f.txt")), "source '$(St "$s\D:n")' '$(St "$s\D\E:n")'") }

End-Life
Set-Content -LiteralPath "C:\map\out\DONE_$Label" -Value 'DONE'
