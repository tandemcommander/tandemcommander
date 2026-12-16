<#
.SYNOPSIS
    Feature 506 probe: Undelete never restores a deleted file or folder outside the target folder (nor
    under another meaning: a stream, the target's parent) when its name, read from the volume, is not one
    name - empty, with '\', '/' or ':', or only dots and spaces. Such an item gets a Skip / Skip all /
    Cancel box; the well-named items around it are restored.

.DESCRIPTION
    Fixtures under %TEMP%\tc506_un (removed at the end): make_images506.py writes small NTFS, FAT12 (long
    names) and exFAT images, each with a deleted folder "top" holding a deleted folder "wrap" (the case's
    crafted items and a well-named file "ok.txt") and a well-named file "zz.txt". Per image, one program
    instance (left panel: an empty folder, right panel: the case's output folder <case root>\x\out):
      OPEN     Change Directory "del:<image>\top": the folder lists.
      RESTORE  Select All (wrap, zz.txt), Copy (F5) into the output folder (-Move tries Move (F6): Undelete
               does not offer it - no FS_SERVICE_MOVEFROMFS; measured: result_move_not_offered.txt);
               the box naming an item whose name is not one name answered with the case's button (Skip /
               Skip all / Cancel), other boxes Skip / Yes / OK. PASS when the program lived and the case's
               number of name boxes appeared (and no other box but the case's own: the partial-recovery
               question of case partial, answered No). FAT's "Damaged Filename" dialog (cases fdmg, ddmg,
               dmgcancel; review 1 S1) gets the case's text typed and OK / Cancel, and is counted apart.
      ESCAPE   no file or folder under the case root outside the output folder (a restore of
               "..\..\f" in wrap writes <case root>\x\f; of a folder ".." in a folder ".." writes into
               <case root>\x).
      CONTENT  every well-named file expected in the target holds its data (wrap\ok.txt, zz.txt; the
               control's wrap\okdir\inner.txt); the case's "absent" names are not in the target (a
               stream's host file; Cancel inside wrap: wrap\ok.txt and the later zz.txt).
      END      the instance closes normally: exit 0, no stray window, no new crash report.
    Rows <fs>-list (ddots images: top\wrap holds a deleted FOLDER "..") and <fs>-listfile (fdots
    images: a deleted FILE ".."; review 1 NOTE 5): the panel lists top\wrap, the instance then
    closes - OPEN and a clean END (no Debug leak report).
    Run with -Expect before on the build before the fix: the same rows (FAIL = the defect).

    MUST run through tools\run_on_hidden_desktop.ps1 (refuses on the Default desktop). Refuses
    while any tandemcommander.exe runs. HKCU\Software\Tandem Commander exported before, restored
    and SHA-256-verified after. Exit code = number of FAIL rows.

.NOTES
    Windows PowerShell 5.1 compatible; pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [ValidateSet('fixed', 'before')][string]$Expect = 'fixed',
    [string]$OutFile,
    [string[]]$Only,
    [switch]$Move,
    [double]$OpenSeconds = 45,
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('REFUSED: tandemcommander.exe already runs: ' + (($others | ForEach-Object { '' + $_.Id + ' ' + $_.Path }) -join '; ')); exit 99 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')

$Root = $TempRoot + '\tc506_un'
$StartDir = $Root + '\start'
$ImgDir = $Root + '\img'
$NameBoxRx = 'not a valid file or folder name'
$OpCmd = $(if ($Move) { 728 } else { 727 })

function Sync([int]$Id) { [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000) }
function Start-P([string]$Left, [string]$Right) {
    $a = @('-t', 'T506', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $Right), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    if ((Get-Process -Id $p.Id).Path -ine $Exe) { throw "pid $($p.Id) is not $Exe" }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    Sync $p.Id
    Start-Sleep -Milliseconds 1500
    return $p.Id
}
function Outcome($Id, $r) {
    if ($r.Fatal) { return 'FATAL' }
    if ($r.Died -or -not (Test-Alive $Id)) { return 'CRASH' }
    if ($r.TimedOut) { return 'HANG' }
    $m = Get-Main $Id
    if ($m -eq [IntPtr]::Zero -or -not [Drv098f]::Send($m, 0, 0, 0, 10000)) { return 'HANG' }
    return 'ok'
}
# answers the box naming an unusable item name with $NamePick (Skip 173 / Skip all 174 / Cancel 2), every
# other box with Skip (173) / Yes (6) / OK (1) until the program is idle; records the boxes
function Kid([IntPtr]$Dlg, [int]$CtlId, [string]$Cls) { return @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId -and ((-not $Cls) -or [Drv098f]::Cls($_) -eq $Cls) }) | Select-Object -First 1 }
# the "Damaged Filename" dialog (edit 1301, All 1302): its text replaced by $DmgText (when given), then
# $DmgPick (1 OK / 2 Cancel); counted apart from the boxes (review 1 S1)
function Drive([int]$Id, [double]$Seconds, [int]$NamePick = 173, [string]$OtherRx = '', [int]$OtherPick = 0, [string]$DmgText = '', [int]$DmgPick = 1) {
    $res = [pscustomobject]@{ Boxes = New-Object System.Collections.ArrayList; Damaged = New-Object System.Collections.ArrayList; Fatal = $null; Died = $false; TimedOut = $false }
    $seen = @{}; $idleSince = $null
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        if ($sw.Elapsed.TotalSeconds -gt $Seconds) { $res.TimedOut = $true; break }
        if (-not (Test-Alive $Id)) { $res.Died = $true; break }
        $wins = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })
        if (-not $wins.Count) {
            if ($null -eq $idleSince) { $idleSince = $sw.Elapsed.TotalSeconds }
            if ($sw.Elapsed.TotalSeconds - $idleSince -gt 2.5 -and [Drv098f]::IsWindowEnabled((Get-Main $Id))) { break }
            Start-Sleep -Milliseconds 150; continue
        }
        $idleSince = $null
        foreach ($h in $wins) {
            if (-not [Drv098f]::IsWindow($h)) { continue }
            $d = WinDesc $h
            if ($d -match $FatalRx) { $res.Fatal = $d; return $res }
            if (-not [Drv098f]::IsWindowEnabled($h)) { continue }
            $key = $h.ToInt64()
            if (-not $seen.ContainsKey($key)) { $seen[$key] = $sw.Elapsed.TotalSeconds; continue }
            if ($sw.Elapsed.TotalSeconds - [double]$seen[$key] -lt 0.8) { continue }
            if ([Drv098f]::Cls($h) -ne '#32770') { [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); $seen.Remove($key); continue }
            $btn = Buttons $h
            $ids = @($btn | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) })
            if (($ids.Count -eq 1 -and $ids[0] -eq 2) -or ($ids.Count -eq 0)) { continue }   # progress
            $ed = Kid $h 1301 'Edit'; $allBtn = Kid $h 1302 'Button'
            if ($ed -and $allBtn) {
                if ($DmgText) { [void][Drv098f]::SetText($ed, $DmgText, 5000) }
                [void]$res.Damaged.Add((Tail $d 200))
                $b = Kid $h $DmgPick 'Button'
                if ($b) { Click $b } else { Close-Win $h }
                $seen.Remove($key); Start-Sleep -Milliseconds 600
                continue
            }
            [void]$res.Boxes.Add((Tail $d 260))
            $pick = $null
            $order = @(173, 6, 1); if ($d -match $NameBoxRx) { $order = @($NamePick) } elseif ($OtherRx -and $d -match $OtherRx) { $order = @($OtherPick) }
            foreach ($w in $order) { $pick = $btn | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $w } | Select-Object -First 1; if ($pick) { break } }
            if ($pick) { Click $pick } else { Close-Win $h }
            $seen.Remove($key); Start-Sleep -Milliseconds 600
        }
        Start-Sleep -Milliseconds 150
    }
    return $res
}
function Facts($r) {
    $o = 'ok'
    if ($r.Fatal) { $o = 'FATAL' } elseif ($r.Died) { $o = 'CRASH' } elseif ($r.TimedOut) { $o = 'HANG' }
    return $o
}
function BoxText($r) { if ($r.Boxes.Count) { return ' [' + (($r.Boxes | Select-Object -First 3) -join ' || ') + ']' } else { return '' } }
# files and folders under $dir (recursive), full paths; names Windows cannot open ("..", ".. ") listed as found
function EntriesUnder([string]$dir) {
    if (-not [IO.Directory]::Exists($LP + $dir)) { return @() }
    return @([IO.Directory]::GetFileSystemEntries($LP + $dir, '*', [IO.SearchOption]::AllDirectories) | ForEach-Object { $_.Substring($LP.Length) })
}
function Read-Main([string]$file) {
    try { return [IO.File]::ReadAllText($LP + $file, (New-Object Text.ASCIIEncoding)) } catch { return $null }
}
# an entry inside a folder whose name ends in a space or a dot can only be removed in the "\\?\" form
function Remove-Tree([string]$dir) {
    if ([IO.Directory]::Exists($LP + $dir)) { [IO.Directory]::Delete($LP + $dir, $true) }
}

function Run-Case($c) {
    $Case = $c.fs + '-' + $c.case
    $caseRoot = $Root + '\c_' + $Case
    $xDir = $caseRoot + '\x'
    $out = $xDir + '\out'; NewDir $out
    $id = 0; $before = Reports; $fatal = $null
    try {
        $id = Start-P $StartDir $out
        [void](Do-ChangeDir $id ('del:' + $ImgDir + '\' + $c.image + '\top'))
        $r = Serve $id $OpenSeconds @(1, 6)
        $o = Outcome $id $r
        $loc = ''
        if ($o -eq 'ok') { Sync $id; $loc = Get-Loc $id }
        $listed = ($loc -like '*\top')
        if ($r.Fatal) { $fatal = $r.Fatal }
        Row $Case 'OPEN' (V ($o -eq 'ok' -and $listed)) ("{0}; at '{1}'; windows: {2}" -f $o, (Tail $loc 80), (Tail (Msgs $r) 200))
        if (-not $listed) { return }

        # Select All, Copy (F5) / Move (F6) into the output folder
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 1500; Sync $id
        $dlg = Open-ByCmd $id $OpCmd 15
        if ($dlg -eq [IntPtr]::Zero) { Row $Case 'RESTORE' 'FAIL' ("command {0} opened no window" -f $OpCmd); return }
        Click-Ok $dlg
        $dmgText = ''; $dmgPick = 1; $dmgCount = 0
        if ($c.damaged) { $dmgText = [string]$c.damaged.text; $dmgPick = [int]$c.damaged.pick; $dmgCount = [int]$c.damaged.count }
        if ($dmgPick -eq 0) { $dmgPick = 1 }
        $rr = Drive $id 90 ([int]$c.pick) ([string]$c.other.rx) ([int]$c.other.pick) $dmgText $dmgPick
        $ro = Facts $rr
        if ($rr.Fatal) { $fatal = $rr.Fatal }
        $nbox = @($rr.Boxes | Where-Object { $_ -match $NameBoxRx }).Count
        $obox = 0; if ($c.other.rx) { $obox = @($rr.Boxes | Where-Object { $_ -match $c.other.rx }).Count }
        $dmgNote = ''; if ($dmgCount -or $rr.Damaged.Count) { $dmgNote = ("; Damaged Filename dialogs {0} (expected {1}, answered '{2}' + {3})" -f $rr.Damaged.Count, $dmgCount, $dmgText, $dmgPick) }
        Row $Case 'RESTORE' (V ($ro -eq 'ok' -and $nbox -eq [int]$c.boxes -and $obox -eq [int]$c.other.count -and $rr.Boxes.Count -eq ([int]$c.boxes + [int]$c.other.count) -and $rr.Damaged.Count -eq $dmgCount)) ("{0}; {1}; answer {2}; boxes {3} (naming an item {4}, expected {5}; other expected {6}, seen {7}){8}{9}" -f $ro, $(if ($Move) { 'Move' } else { 'Copy' }), $c.pick, $rr.Boxes.Count, $nbox, $c.boxes, [int]$c.other.count, $obox, $dmgNote, (BoxText $rr))
        if ($ro -ne 'ok') { return }

        $all = @(EntriesUnder $caseRoot)
        $outside = @($all | Where-Object { -not ($_ -ieq $xDir -or $_ -ieq $out -or $_.StartsWith($out + '\', [StringComparison]::OrdinalIgnoreCase)) })
        $want = @($c.escapes | ForEach-Object { $caseRoot + '\' + $_ })
        $predicted = @($outside | Where-Object { $want -contains $_ }).Count
        Row $Case 'ESCAPE' (V ($outside.Count -eq 0)) ("outside the target: {0}{1}" -f $(if ($outside.Count) { ($outside | ForEach-Object { "'" + $_.Substring($caseRoot.Length + 1) + "'" }) -join ', ' } else { 'none' }), $(if ($outside.Count) { " ($predicted of the predicted escapes)" } else { '' }))
        $inside = @($all | Where-Object { $_.StartsWith($out + '\', [StringComparison]::OrdinalIgnoreCase) } | ForEach-Object { $_.Substring($out.Length + 1) })
        $bad = @()
        foreach ($p in $c.present.PSObject.Properties) {
            $now = Read-Main ($out + '\' + $p.Name)
            if ($now -cne $p.Value) { $bad += ("'{0}' {1}" -f $p.Name, $(if ($null -eq $now) { 'missing' } else { 'WRONG' })) }
        }
        foreach ($a in @($c.absent)) { if ($inside -contains $a) { $bad += ("'{0}' present" -f $a) } }
        Row $Case 'CONTENT' (V ($bad.Count -eq 0)) ("{0}; in the target: {1}" -f $(if ($bad.Count) { $bad -join ', ' } else { 'as expected' }), $(if ($inside.Count) { ($inside | ForEach-Object { "'" + $_ + "'" }) -join ', ' } else { 'nothing' }))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        if ($id) {
            foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { if (-not $fatal) { [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) } }
            Start-Sleep -Milliseconds 800
            End-Row $Case $id $fatal $before
        }
    }
}

# LIST: the panel lists top\wrap of a ddots image - a deleted folder named ".." beside the panel's own
# up-dir ".."; the instance then closes: no new box, a clean end (no leak report)
function Run-List($c, [string]$Suffix = 'list') {
    $Case = $c.fs + '-' + $Suffix
    $id = 0; $before = Reports; $fatal = $null
    try {
        $id = Start-P $StartDir $StartDir
        [void](Do-ChangeDir $id ('del:' + $ImgDir + '\' + $c.image + '\top\wrap'))
        $r = Serve $id $OpenSeconds @(1, 6)
        $o = Outcome $id $r
        $loc = ''
        if ($o -eq 'ok') { Sync $id; $loc = Get-Loc $id }
        if ($r.Fatal) { $fatal = $r.Fatal }
        Row $Case 'OPEN' (V ($o -eq 'ok' -and $loc -like '*\top\wrap')) ("{0}; at '{1}'; windows: {2}" -f $o, (Tail $loc 80), (Tail (Msgs $r) 200))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        if ($id) {
            foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { if (-not $fatal) { [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) } }
            Start-Sleep -Milliseconds 800
            End-Row $Case $id $fatal $before
        }
    }
}

# ---- main ---------------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc506_un_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    Remove-Tree $Root
    NewDir $StartDir; NewDir $ImgDir
    $gen = & $Python (Join-Path $PSScriptRoot 'make_images506.py') $ImgDir 2>&1
    $cases = Get-Content -LiteralPath ($ImgDir + '\cases.json') -Raw | ConvertFrom-Json
    Set-Config
    Out ("undel506_probe (feature 506), expect: {0}; operation {1}" -f $Expect, $(if ($Move) { 'Move (F6)' } else { 'Copy (F5)' }))
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed)
    Out ("Images  : {0}" -f (($gen | ForEach-Object { '' + $_ }) -join ' '))
    Out ''
    foreach ($c in $cases) {
        $nm = $c.fs + '-' + $c.case
        if ($Only -and -not ($Only | Where-Object { $nm -like $_ })) { continue }
        Run-Case $c
    }
    foreach ($c in @($cases | Where-Object { $_.case -eq 'ddots' })) {
        $nm = $c.fs + '-list'
        if ($Only -and -not ($Only | Where-Object { $nm -like $_ })) { continue }
        Run-List $c
    }
    # review 1 NOTE 5: a deleted FILE named ".." listed (fdots images): the same clean end
    foreach ($c in @($cases | Where-Object { $_.case -eq 'fdots' })) {
        $nm = $c.fs + '-listfile'
        if ($Only -and -not ($Only | Where-Object { $nm -like $_ })) { continue }
        Run-List $c 'listfile'
    }
    if (-not $Only) {
        Row 'nd' 'ROUTE' 'NOT DRIVEN' 'raw volumes (\\.\X:): admin rights; the same CopyFileList route as an image'
        Row 'nd' 'ROUTE' 'NOT DRIVEN' 'an encrypted (EFS) deleted file: needs an EFS certificate; its name takes the same CopyFile route'
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { Remove-Tree $Root } catch { Out ("Fixture: could not delete $Root : " + $_.Exception.Message) }
    $leftover = @($Started | Where-Object { Test-Alive $_ })
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, $leftover.Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
