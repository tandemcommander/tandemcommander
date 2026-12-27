<#
.SYNOPSIS
    Feature 559 probe: what is cleaned up after an unpack by an external program was cancelled, and what stays.

.DESCRIPTION
    Runs on a hidden desktop (run_probe.ps1) in one running copy of the program; the helpers come from
    specs\557-mark-without-freeze\probe\mark557_probe.ps1. Rows for a target on the disk (-L) and over the network (-N). Most of them hold the
    temporary folder open, so that its removal waits while the row does something, and let it go then.
      DOC        a document of the unpack is open in another program at Cancel, is changed and saved afterwards, and a new file is saved
                 beside it: both stay; the rest of the temporary folder goes
      PLAIN      nobody touches anything: the temporary folder and the folder made for the target go
      USERDIR    an empty folder the user has made in the new folder stays
      TWICE      a second unpack to the same new folder is cancelled as well: no PACK* folder is left, and a folder the user made between
                 the two stays
      REMADE     an empty folder the command has unpacked into the target, deleted and made again by the user, stays
      OTHERNAME  a second unpack to the same place typed the other way (disk / network): what it unpacks is whole, its empty folder too
      OTHERPROG  the same by a second copy of the program
      SWAPNEW    the new folder is replaced by another empty one of the same name: that one stays
      F7COPY     a file the user has put into an empty folder of the unpack stays
      CLOSE      the program is closed meanwhile: it ends within 15 s
      LIFE       the program ends by itself, no crash report
#>
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label = '',
    [string[]]$Only,
    [int]$Files = 1500
)
$ErrorActionPreference = 'Stop'
$SevenZip = 'C:\Program Files\7-Zip\7z.exe'
$Exe = (Resolve-Path -LiteralPath $Exe).Path; $ExFat = ''
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
$t557 = [IO.File]::ReadAllText((Join-Path $PSScriptRoot '..\..\557-mark-without-freeze\probe\mark557_probe.ps1'))
Add-Type -TypeDefinition ([regex]::Match($t557, "(?s)Add-Type -TypeDefinition @'\r?\n(.*?)\r?\n'@").Groups[1].Value)
$from = $t557.IndexOf('$Root = $TempRoot'); $to = $t557.IndexOf('$backup = Join-Path')
. ([scriptblock]::Create($t557.Substring($from, $to - $from).Replace("'\tc557p'", "'\tc559\c'")))
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$O = "$Root\o"; $NO = "$NetRoot\o"
function Add-Unpackers559 {
    $k = $RKey + '\Packers & Unpackers\Custom Unpackers'; if (-not (Test-Path $k)) { throw 'no list of unpackers in the registry' }
    foreach ($c in @(@('cwd', $Tar, '-xf "$(ArchiveFullName)"'), @('tp', $Tar, '-xf "$(ArchiveFullName)" -C "$(TargetPath)"'))) {
        $i = 1; while (Test-Path "$k\$i") { $i++ }; [void](New-Item "$k\$i"); $v = "$k\$i"
        foreach ($p in @(@('Type', 0), @('Support Long Names', 1), @('Need ANSI List', 0))) { Set-ItemProperty -LiteralPath $v -Name $p[0] -Value $p[1] -Type DWord }
        foreach ($p in @(@('Title', ('T557 ' + $c[0] + ' .')), @('Ext', '*.cwd'), @('Extract Command', $c[1]), @('Extract Arguments', $c[2]))) { Set-ItemProperty -LiteralPath $v -Name $p[0] -Value $p[1] -Type String }
    }
    foreach ($b in @('\Configuration\Packers & Unpackers\Predefined Packers', '\Packers & Unpackers\Predefined Packers')) {
        foreach ($q in (Get-ChildItem ($RKey + $b) -ErrorAction SilentlyContinue)) { if ((Get-ItemProperty -LiteralPath $q.PSPath -Name 'Packer UID' -ErrorAction SilentlyContinue).'Packer UID' -eq 13) { Set-ItemProperty -LiteralPath $q.PSPath -Name 'Packer Executable' -Value $SevenZip } }
    }
}
function Yes([int]$s = 20) {
    $w = [Diagnostics.Stopwatch]::StartNew()
    while ($w.Elapsed.TotalSeconds -lt $s) {
        foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' })) { $y = @(Buttons $h | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 6 })[0]; if ($y) { Click $y; return $true } }
        if ([IO.Directory]::Exists("$P\new")) { return $false }; Start-Sleep -Milliseconds 10
    }
    return $false
}
function HoldDir([string]$dir) { $h = [P557]::CreateFileW("\\?\$dir", 1, 3, [IntPtr]::Zero, 3, 0x02000000, [IntPtr]::Zero); if ($h.IsInvalid) { throw "no hold of $dir" }; return $h }
function Packs { if ([IO.Directory]::Exists("$P\new")) { @([IO.Directory]::GetDirectories("$P\new", 'PACK*')) } }
function Cancel-Now { $w = [Diagnostics.Stopwatch]::StartNew(); $hit = $false; while (-not $hit -and $w.ElapsedMilliseconds -lt 1500) { $hit = Cancel-Wait $id; if (-not $hit) { Start-Sleep -Milliseconds 5 } }; return $hit }
function Gone([scriptblock]$there, [int]$s = 15) { $w = [Diagnostics.Stopwatch]::StartNew(); while ((& $there) -and $w.Elapsed.TotalSeconds -lt $s) { Start-Sleep -Milliseconds 50 }; return -not (& $there) }
function Now-There { if (-not [IO.Directory]::Exists($P)) { return 'nothing' }; return (@([IO.Directory]::GetFileSystemEntries($P, '*', [IO.SearchOption]::AllDirectories) | Where-Object { $_ -notlike '*.txt' } | ForEach-Object { $_.Substring($P.Length + 1) }) -join ', ') + "; files $(@([IO.Directory]::GetFiles($P, '*', [IO.SearchOption]::AllDirectories)).Count)" }
# the temporary folder is let go: it goes, and then a moment more for what must not happen
function Let-Go { $hold.Dispose(); $g = Gone { @(Packs).Count }; Start-Sleep -Milliseconds 1500; return $g }
# an unpack to a new folder is cancelled, its temporary folder is held
function Pending([string]$n, [string]$loc, [string]$r) {
    $script:P = "$O\$n"; Drop $P; $script:To = $(if ($loc -eq 'N') { "$NO\$n\new\" } else { "$P\new\" }); $script:D = Case-Dir $n "$Root\many.tar" 'cwd' $Mark
    Begin-Unpack $id $D $To "T557 $r .*"; [void](Yes); $w = [Diagnostics.Stopwatch]::StartNew(); while (-not @(Packs).Count -and $w.Elapsed.TotalSeconds -lt 20) { Start-Sleep -Milliseconds 5 }
    $script:hold = HoldDir @(Packs)[0]; [void][P557]::WaitFiles($P, [int]($Files / 3), 30000); if ($r -eq 'cwd') { $e = "$P\new\a_empty"; while (-not [IO.Directory]::Exists($e) -and $w.Elapsed.TotalSeconds -lt 30) { Start-Sleep -Milliseconds 5 } }
    $script:Hit = Cancel-Now; $script:M1 = End-Unpack $id 60; $script:G1 = $script:Gap
}
function Try-Row559([string]$n, [scriptblock]$b) {
    if (-not (Want $n)) { return }
    try { & $b } catch { Row $n 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace); try { [void][P557]::MonStop() } catch {}; [void](Serve $id 5 @(2, 1)) }
    finally { if ($script:hold) { $script:hold.Dispose(); $script:hold = $null }; for ($q = 0; $q -lt 10; $q++) { try { Drop "$O\$n"; break } catch { Start-Sleep -Milliseconds 700 } } }
}

$backup = Join-Path $env:TEMP 'tc559\c_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $id = 0; $before = Reports; $t = [Diagnostics.Stopwatch]::StartNew()
try {
    Drop $Root; NewDir $StartDir; NewDir $O; Set-Config
    Out ('clean559_probe {0}: {1}, {2} files' -f $Label, $Exe, $Files)
    $src = "$Root\src"; for ($d = 0; $d -lt 8; $d++) { NewDir "$src\many\d$d" }; $x = [byte[]](1..200)
    for ($i = 0; $i -lt $Files; $i++) { [IO.File]::WriteAllBytes("$src\many\d$($i % 8)\f$i.txt", $x) }; NewDir "$src\many\a_empty"; NewDir "$src\few\a_empty"; WriteFile "$src\few\f1.txt" 'x'
    & $Tar -cf "$Root\many.tar" -C "$src\many" a_empty d0 d1 d2 d3 d4 d5 d6 d7; & $Tar -cf "$Root\few.tar" -C "$src\few" a_empty f1.txt
    if (-not (Test-Path ($RKey + '\Packers & Unpackers'))) { $id = Start-Tc $StartDir; Stop-Tc $id; $id = 0 }
    Add-Unpackers559
    $id = Start-Tc $StartDir
    foreach ($loc in 'L', 'N') {
        $n = "DOC-$loc"
        Try-Row559 $n {
            $script:P = "$O\$n"; NewDir "$P\new"; $d = Case-Dir $n "$Root\many.tar" 'cwd' $Mark; Begin-Unpack $id $d $(if ($loc -eq 'N') { "$NO\$n\new" } else { "$P\new" }) 'T557 tp .*'; [void][P557]::WaitFiles($P, [int]($Files / 3), 30000)
            $doc = @([IO.Directory]::GetFiles(@(Packs)[0], 'f*.txt', 'AllDirectories'))[0]; $fs = [IO.File]::Open($doc, 'Open', 'ReadWrite', 'Read'); $hit = Cancel-Now; $m = End-Unpack $id 60; $others = Gone { @([IO.Directory]::GetFiles($P, 'f*.txt', 'AllDirectories')).Count -gt 1 }
            $b = [Text.Encoding]::ASCII.GetBytes('WORK OF THE USER ' * 200); $fs.Position = 0; $fs.Write($b, 0, $b.Length); $fs.Close(); $notes = (Split-Path $doc) + '\notes of the user.txt'; WriteFile $notes 'MINE'; Start-Sleep 7
            $s1 = [IO.File]::Exists($doc); $s2 = [IO.File]::Exists($notes); Row $n 'RUN' (V ($hit -and $others -and $s1 -and $s2)) "Cancel $hit; the other files gone $others; 7 s after the document was saved and closed: it is there $s1, the new file beside it $s2; now $(Now-There); messages $(Say $m)"
        }
        $n = "PLAIN-$loc"
        Try-Row559 $n { Pending $n $loc 'tp'; $b = Now-There; $hold.Dispose(); $g = Gone { [IO.Directory]::Exists($P) }; if (-not $g -and [IO.Directory]::GetFileSystemEntries($P).Count -eq 0) { $g = 'its parent made as well' }; Row $n 'RUN' (V ($Hit -and $g)) "Cancel $Hit; before it was let go: $b; the new folders gone $g; now $(Now-There); gap $G1 ms; messages $(Say $M1)" }
        $n = "USERDIR-$loc"
        Try-Row559 $n { Pending $n $loc 'tp'; NewDir "$P\new\Mine"; $g = Let-Go; $ok = [IO.Directory]::Exists("$P\new\Mine"); Row $n 'RUN' (V ($Hit -and $g -and $ok)) "Cancel $Hit; PACK gone $g; the empty folder the user made after Cancel is there $ok; now $(Now-There)" }
        $n = "TWICE-$loc"
        Try-Row559 $n { Pending $n $loc 'tp'; NewDir "$P\new\Mine"; $h1 = $hold; $w = [Diagnostics.Stopwatch]::StartNew(); Begin-Unpack $id $D $To 'T557 tp .*'; while (@(Packs).Count -lt 2 -and $w.Elapsed.TotalSeconds -lt 20) { Start-Sleep -Milliseconds 5 }; Start-Sleep -Milliseconds 100; $h2 = Cancel-Now; $m2 = End-Unpack $id 60; $g = Let-Go; $ok = [IO.Directory]::Exists("$P\new\Mine"); Row $n 'RUN' (V ($Hit -and $h2 -and $g -and $ok)) "Cancel $Hit, $h2; PACK gone $g; the empty folder the user made between the two is there $ok; now $(Now-There); messages $(Say $m2)" }
        $n = "REMADE-$loc"
        Try-Row559 $n { Pending $n $loc 'cwd'; $e = "$P\new\a_empty"; $was = [IO.Directory]::Exists($e); [IO.Directory]::Delete($e); NewDir $e; $g = Let-Go; $ok = [IO.Directory]::Exists($e); Row $n 'RUN' (V ($was -and $g -and $ok)) "an empty folder of the unpack was there $was, deleted and made again by the user: there $ok; PACK gone $g" }
        $n = "OTHERNAME-$loc"
        Try-Row559 $n { Pending $n $loc 'cwd'; $d2 = Case-Dir "$n-2" "$Root\few.tar" 'cwd' $Mark; $w2 = $(if ($loc -eq 'L') { "$NO\$n\new\" } else { "$P\new\" }); Begin-Unpack $id $d2 $w2 'T557 cwd .*'; $m2 = End-Unpack $id 60; $g = Let-Go; $ok = [IO.Directory]::Exists("$P\new\a_empty"); $f = [IO.File]::Exists("$P\new\f1.txt"); Row $n 'RUN' (V ($Hit -and $g -and $ok -and $f)) "the second unpack ended (messages $(Say $m2)): its file $f, its empty folder $ok; PACK gone $g" }
        $n = "OTHERPROG-$loc"
        Try-Row559 $n { Pending $n $loc 'cwd'; $i1 = $id; $script:id = Start-Tc $StartDir; $i2 = $id; $d2 = Case-Dir "$n-2" "$Root\few.tar" 'cwd' $Mark; Begin-Unpack $id $d2 $To 'T557 cwd .*'; $m2 = End-Unpack $id 60; $g = Let-Go; $ok = [IO.Directory]::Exists("$P\new\a_empty"); $f = [IO.File]::Exists("$P\new\f1.txt"); Stop-Tc $i2; $script:id = $i1; Row $n 'RUN' (V ($Hit -and $g -and $ok -and $f)) "a second copy of the program unpacked there meanwhile (messages $(Say $m2)): its file $f, its empty folder $ok; PACK gone $g" }
        $n = "SWAPNEW-$loc"
        Try-Row559 $n { Pending $n $loc 'tp'; $hold.Dispose(); $script:hold = $null; $made = $false; $w = [Diagnostics.Stopwatch]::StartNew(); while (-not $made -and $w.Elapsed.TotalSeconds -lt 20) { if ([IO.Directory]::Exists("$P\new")) { try { [IO.Directory]::Move("$P\new", "$P\old"); NewDir "$P\new"; $made = $true } catch { } } else { NewDir "$P\new"; $made = $true } }; Start-Sleep 4; $ok = [IO.Directory]::Exists("$P\new"); Row $n 'RUN' (V ($made -and $ok)) "the new folder replaced by the user's empty one $made after $($w.ElapsedMilliseconds) ms: there $ok; now $(Now-There)" }
        $n = "F7COPY-$loc"
        Try-Row559 $n { Pending $n $loc 'cwd'; WriteFile "$P\new\a_empty\users.txt" 'MINE'; $g = Let-Go; $ok = [IO.File]::Exists("$P\new\a_empty\users.txt"); Row $n 'RUN' (V ($g -and $ok)) "a file the user put into an empty folder of the unpack is there $ok; PACK gone $g" }
        $n = "CLOSE-$loc"
        Try-Row559 $n { Pending $n $loc 'tp'; $w = [Diagnostics.Stopwatch]::StartNew(); [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); while ((Test-Alive $id) -and $w.Elapsed.TotalSeconds -lt 60) { Start-Sleep -Milliseconds 50 }; $al = Test-Alive $id; Row $n 'RUN' (V (-not $al -and $w.Elapsed.TotalSeconds -lt 15)) "closed while the folder is held for good: ended after $($w.ElapsedMilliseconds) ms, exit $(ExitCodeOf $id); stays: $(Now-There)"; $script:id = Start-Tc $StartDir }
    }
    [void](Do-ChangeDir $id $StartDir)
}
catch { Row 'PROBE' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    if ($id) { End-Row 'LIFE' $id (Fatal-Win $id) $before }
    foreach ($p1 in @($Started)) { if (Test-Alive $p1) { Stop-Process -Id $p1 -Force } }
    Start-Sleep -Milliseconds 300
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    Drop $Root
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count; $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ('Rows: PASS {0}, FAIL {1}; {2:N0} s; fixture removed: {3}; registry restored+identical: {4}' -f $np, $nf, $t.Elapsed.TotalSeconds, (-not [IO.Directory]::Exists($Root)), $restored)
}
exit $nf
