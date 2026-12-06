# Feature 454 test phase G3, A5: faults injected into the tree's folder reads (Debug probe seam 15,
# contracts/probe-seam.md). The seam makes TreeReadFolderItems - the one place that lists a folder for
# the tree: an expansion, a recursive one, a reveal, the re-read of the expanded folders by a refresh -
# fail for chosen folders: at once with an error, after N entries (a listing that breaks off), slowly
# (a delay per entry, a hang before the first one) or stopped as by the user's Esc after N entries.
# Rows (choose with -Only):
#
#   F1  expand under ERROR_ACCESS_DENIED, ERROR_PATH_NOT_FOUND, ERROR_NETNAME_DELETED, ERROR_BAD_NETPATH,
#       ERROR_NOT_READY: the row is marked [U], not expanded, no row of it, no box (FR-016); the reason
#       on the information line; the fault removed, the next expansion works
#   F2  a listing that breaks off after 0, 1, 2 entries: nothing of the folder is shown
#   F3  recursive expansion (Alt+Shift+Right) with a faulted folder inside it and with the start folder
#       faulted: the rest expands, the faulted folder [U], no box
#   F4  refresh with many folders expanded and one of them (or a top-level one, partly) faulted: shown
#       collapsed with [U] and kept for a retry with what was below it; the fault removed, the next
#       refresh brings the same tree back
#   F5  a fault for one read only, refresh after refresh (appears and disappears): the tree flips and
#       ends equal to the tree before
#   F6  idle with a permanently unreadable folder kept for a retry: no refresh and no read while
#       nothing changes (no retry loop); one change - one refresh
#   F7  re-root (Set as Root) into a folder whose remembered expansion holds a faulted folder
#   F8  Backspace up from a root that cannot be read as the parent's expanded row
#   F9  reveal (a direct path change) through a faulted folder
#   F10 a slow read stopped by Esc (seam: after N entries): expansion, refresh, recursive expansion
#   F11 a dead share in the tree: each read of one expanded folder hangs 4 s and fails; the root changes
#       every 1.5 s - the refresh pause must keep the reading a minority of the time (no storm). The
#       negative control (-Neg) expects one refresh per change and must fail.
#
# MUST run through tools\run_on_hidden_desktop.ps1. Registry backed up and restored + verified. ASCII.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$OutDir = '',
    [string]$Only = 'F1,F2,F3,F4,F5,F6,F7,F8,F9,F10,F11',
    [switch]$Neg   # negative control: the expectations are inverted where noted (every such row must FAIL)
)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$MyOut = $OutDir
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\454-panel-tree-view\probe\tree454_lib.ps1')
$OutDir = $MyOut
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'tc454a5_out' }
if (-not [IO.Directory]::Exists($OutDir)) { [void][IO.Directory]::CreateDirectory($OutDir) }

$Base = $TempRoot + '\tc454a5'
$Root = $Base + '\root'
$StartDir = $Base + '\right'
$CfgKey = "$RegKey\Settings\Configuration"
$CM_REFRESH = 740; $CM_LEFTTREE = 2980; $CM_SETROOT = 2955
$VK_RIGHT = 0x27; $VK_LEFT = 0x25; $VK_BACK = 0x08
$M_ALTSHIFT = 5
$Opts = New-Object T454+Opts
$Opts.Masks = [string[]]@()
$Opts.StrictUnreadable = $true
$Results = New-Object System.Collections.ArrayList
$FaultFile = $null

function Rec([string]$Case, [string]$Verdict, [string]$Facts, $d = $null, [double]$Sec = -1) {
    if ($Sec -ge 0) { $Facts = ("{0} [{1:N1} s]" -f $Facts, $Sec) }
    Row $Case '' $Verdict $Facts
    [void]$Results.Add([pscustomobject]@{ Case = $Case; Verdict = $Verdict; Sec = $Sec })
    if ($Verdict -ne 'PASS' -and $d) { foreach ($l in @($d.Raw)) { if ($l -notmatch '^(Q|G|END)\b') { Out ('           | ' + $l) } } }
}
function Reset-Reg {
    & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
    if ($existed) { & cmd.exe /c "reg import `"$backup`" >nul 2>&1" }
    & cmd.exe /c "reg query `"$RegKey\Settings\Configuration`" >nul 2>&1 || (reg query `"$RegKey\0.1\Configuration`" >nul 2>&1 && reg copy `"$RegKey\0.1`" `"$RegKey\Settings`" /s /f >nul 2>&1)"
    Set-Config
    foreach ($v in @(@('Use Recycle Bin', 0), @('Tree Remember Expansion', 1), @('Panel Tabs', 1), @('Hide Hidden and System Files and Directories', 1),
            @('Tree Show Excluded', 0), @('Save History', 1), @('Quick Search Filter', 1), @('Tree Expand Limit', 5000))) { & reg.exe add "$CfgKey" /v $v[0] /t REG_DWORD /d $v[1] /f | Out-Null }
    & cmd.exe /c "reg add `"$CfgKey`" /v `"Tree Exclude Masks`" /t REG_SZ /d `"`" /f >nul 2>&1 <nul"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Left Panel`" /f >nul 2>&1"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Right Panel`" /f >nul 2>&1"
}
function Make-Fixture {
    if ([IO.Directory]::Exists($LP + $Base)) { [IO.Directory]::Delete($LP + $Base, $true) }
    NewDir $StartDir
    foreach ($x in @('a', 'a\a1', 'a\a1\a2', 'a\a1\a3', 'b', 'b\b1', 'c', 'c\c1', 'big', 'big\sub')) { NewDir ($Root + '\' + $x) }
    foreach ($x in @('a\x.txt', 'a\a1\y.txt', 'a\a1\a2\z.txt', 'b\w.txt', 'b\b1\v.txt', 'c\c1\u.txt', 'f.txt', 'big\sub\s.txt')) { WriteFile ($Root + '\' + $x) $x }
    for ($i = 0; $i -lt 1000; $i++) { WriteFile ("{0}\big\f{1:D4}.txt" -f $Root, $i) 'x' }
}

# ---- the seam --------------------------------------------------------------------------------------
# a rule: the folder relative to the root (or a full path), the error, after N entries (-1 = at once),
# the delay per entry, Esc after N entries, times (-1 = always), the hang before the listing
function FR([string]$rel, [int]$err, [int]$after = -1, [int]$delay = 0, [int]$esc = -1, [int]$times = -1, [int]$first = 0) {
    $p = $rel; if (-not ($rel -match '^[A-Za-z]:\\|^\\\\')) { $p = $Root + '\' + $rel }
    return ("{0}`t{1}`t{2}`t{3}`t{4}`t{5}`t{6}" -f $p, $err, $after, $delay, $esc, $times, $first)
}
function Set-Faults([int]$Id, [string[]]$rules) {
    if (-not $rules -or $rules.Count -eq 0) { [void](Tl-SendOp $Id 15 0); return }
    [IO.File]::WriteAllLines($FaultFile, [string[]]$rules, $Utf8)
    [void](Tl-SendOp $Id 15 1)
}
function ReadsOf($d) {
    foreach ($l in @($d.Raw)) { if ($l.StartsWith("A`t")) { $f = $l.Split("`t"); return [long]$f[1] } }
    return -1
}
function HitsOf($d) {
    foreach ($l in @($d.Raw)) { if ($l.StartsWith("A`t")) { $f = @($l.Split("`t")); if ($f.Count -gt 2) { return @($f[2..($f.Count - 1)] | ForEach-Object { [long]$_ }) } } }
    return @()
}
# the information line's text (op 0's "info=" line), the focused row's note
function InfoLine([int]$Id) {
    try { if ([IO.File]::Exists($TlDump)) { [IO.File]::Delete($TlDump) } } catch { }
    [void](Tl-SendOp $Id 0 0)
    $t = ''
    try { foreach ($l in [IO.File]::ReadAllLines($TlDump, $Utf8)) { if ($l.StartsWith('   info=')) { $t = $l.Substring(8) } } } catch { }
    return $t
}

# ---- driving ---------------------------------------------------------------------------------------
function Focus([int]$Id, [string]$name) { $d = Tl-Dump $Id; return (Tl-FocusRow $Id $d $name) }
function Expand([int]$Id, [string]$name, [int]$Mods = 0) {
    if (-not (Focus $Id $name)) { return $false }
    Tl-SeamKey $Id $VK_RIGHT $Mods
    $null = Tl-Settle $Id 2
    return $true
}
function CollapseAll([int]$Id) {
    $d = Tl-Dump $Id
    $top = @($d.Rows | Where-Object { -not $_.Up -and $_.Depth -eq 0 } | Select-Object -First 1)
    if ($top.Count -eq 0) { return }
    [void](Tl-SendOp $Id 2 $top[0].Index)
    Tl-SeamKey $Id $VK_LEFT $M_ALTSHIFT
    $null = Tl-Settle $Id 2
}
function Refresh([int]$Id) { Tl-PostCmd $Id $CM_REFRESH; $null = Tl-Settle $Id 3 }
function Start-Tree {
    Reset-Reg
    $id = Start-Tc $Root
    $null = Serve $id 2
    Tl-PostCmd $id $CM_LEFTTREE
    $null = Tl-Settle $id 3
    $d = Tl-Dump $id
    if ($d.Tree -ne 1) { throw 'the left panel did not switch to the Tree view' }
    return $id
}
function Ensure([int]$Id) {
    if ($Id -and (Test-Alive $Id) -and -not (Fatal-Win $Id)) { return $Id }
    if ($Id -and (Test-Alive $Id)) { $f = Fatal-Win $Id; Out ('FATAL window: ' + $f); Kill-Mine $Id }
    return (Start-Tree)
}

# ---- expectations ----------------------------------------------------------------------------------
# U: rows that must be [U] and not [E]; E: rows that must be [E] and not [U]; Absent: rows that must not
# exist (with everything below them); Present: rows that must exist
function Expect($d, [string[]]$U = @(), [string[]]$E = @(), [string[]]$Absent = @(), [string[]]$Present = @()) {
    $v = New-Object System.Collections.ArrayList
    if (-not $d.Complete) { [void]$v.Add('no complete dump'); return ,$v }
    foreach ($x in @([T454]::Check($d, $Opts) | Where-Object { $_ -notmatch '^(MEMCOUNT)' })) { [void]$v.Add($x) }
    foreach ($n in $U) { $r = $d.Find($n); if (-not $r) { [void]$v.Add("U: no row $n") } elseif (-not $r.U -or $r.E) { [void]$v.Add("U: $n flags '$($r.Flags)'") } }
    foreach ($n in $E) { $r = $d.Find($n); if (-not $r) { [void]$v.Add("E: no row $n") } elseif (-not $r.E -or $r.U) { [void]$v.Add("E: $n flags '$($r.Flags)'") } }
    foreach ($n in $Absent) { foreach ($r in $d.Rows) { if ((SEq $r.Name $n) -or $r.Name.StartsWith($n + '\', [StringComparison]::Ordinal)) { [void]$v.Add("ABSENT: row $($r.Name)") } } }
    foreach ($n in $Present) { if (-not $d.Find($n)) { [void]$v.Add("PRESENT: no row $n") } }
    return ,$v
}
function Verdict($v, [int]$boxes) { if ($v.Count -eq 0 -and $boxes -eq 0) { return 'PASS' } else { return 'FAIL' } }
function Facts($v, $boxes, [string]$extra = '') {
    $s = "boxes $(@($boxes).Count)"
    if (@($boxes).Count) { $s += ' (' + (@($boxes) -join ' || ') + ')' }
    if ($v.Count) { $s += '; ' + (@($v) -join '; ') }
    if ($extra) { $s += '; ' + $extra }
    return $s
}
function TSet($d) { return ((@($d.T) | Sort-Object) -join ',') }

$backup = Join-Path $env:TEMP 'tc454a5_reg_backup.reg'
$existed = Backup-Reg $backup
Tl-Init
$FaultFile = $TlIo + '\faults.txt'
$env:TC_PROBE_TREE_FAULTS = $FaultFile
if ([IO.File]::Exists($TlRefuse)) { [IO.File]::Delete($TlRefuse) }
$swAll = [Diagnostics.Stopwatch]::StartNew()
$want = { param($c) (($Only -split ',') -contains $c) }
$id = $null
try {
    Out ("Feature 454 G3 A5 (faults in the tree's reads); exe {0}; {1}; rows {2}; neg {3}" -f $Exe, (Get-Date -Format s), $Only, [bool]$Neg)
    Make-Fixture
    $before = Reports
    $id = Start-Tree

    # ===================================================================== F1 an expansion that fails
    if (& $want 'F1') {
        $infos = @{}
        foreach ($err in @(5, 3, 64, 53, 21)) {
            $id = Ensure $id; CollapseAll $id
            $sw = [Diagnostics.Stopwatch]::StartNew()
            Set-Faults $id @(FR 'a' $err)
            $null = Expand $id 'a'
            $boxes = @(Tl-Boxes $id -Close)
            $d = Tl-Dump $id
            $v = Expect $d -U @('a') -Absent @('a\x.txt', 'a\a1')
            if (-not (SEq $d.Focused 'a')) { [void]$v.Add("FOCUS: $($d.Focused)") }
            if ($d.T.Contains('a')) { [void]$v.Add('RETRY: a kept for a retry after the user''s own attempt') }
            $info = InfoLine $id
            $infos[$err] = $info
            if (-not $info) { [void]$v.Add('INFO: the information line shows no reason') }
            if ($Neg) { $v = Expect $d -E @('a') }
            Rec "A5.F1.err$err.fail" (Verdict $v $boxes.Count) (Facts $v $boxes ("info '" + (Esc $info) + "'")) $d $sw.Elapsed.TotalSeconds
            $sw.Restart()
            Set-Faults $id @()
            $null = Expand $id 'a'
            $boxes = @(Tl-Boxes $id -Close)
            $d = Tl-Dump $id
            $v = Expect $d -E @('a') -Present @('a\x.txt', 'a\a1')
            Rec "A5.F1.err$err.recover" (Verdict $v $boxes.Count) (Facts $v $boxes) $d $sw.Elapsed.TotalSeconds
        }
        $distinct = @($infos.Values | Sort-Object -Unique).Count
        Rec 'A5.F1.reasons' (V ($distinct -ge 4)) ("{0} distinct reasons of 5 errors: {1}" -f $distinct, ((@($infos.Keys | Sort-Object) | ForEach-Object { "$_=" + (Esc $infos[$_]) }) -join ' | '))
    }

    # ===================================================================== F2 a listing that breaks off
    if (& $want 'F2') {
        foreach ($after in @(0, 1, 2)) {
            $id = Ensure $id; CollapseAll $id
            $sw = [Diagnostics.Stopwatch]::StartNew()
            Set-Faults $id @(FR 'a' 64 $after)
            $null = Expand $id 'a'
            $boxes = @(Tl-Boxes $id -Close)
            $d = Tl-Dump $id
            $v = Expect $d -U @('a') -Absent @('a\x.txt', 'a\a1')
            $h = HitsOf $d
            if ($h.Count -lt 1 -or $h[0] -lt 1) { [void]$v.Add('SEAM: the fault was not hit') }
            if ($Neg) { $v = Expect $d -Present @('a\x.txt') }
            Rec "A5.F2.after$after" (Verdict $v $boxes.Count) (Facts $v $boxes) $d $sw.Elapsed.TotalSeconds
            Set-Faults $id @()
        }
    }

    # ===================================================================== F3 recursive expansion
    if (& $want 'F3') {
        foreach ($var in @(@('denied', (FR 'a\a1' 5)), @('partial', (FR 'a\a1' 64 1)), @('notready-deep', (FR 'a\a1\a2' 21)))) {
            $id = Ensure $id; CollapseAll $id
            $sw = [Diagnostics.Stopwatch]::StartNew()
            Set-Faults $id @($var[1])
            $null = Expand $id 'a' $M_ALTSHIFT
            $boxes = @(Tl-Boxes $id -Close)
            $d = Tl-Dump $id
            if ($var[0] -eq 'notready-deep') { $v = Expect $d -U @('a\a1\a2') -E @('a', 'a\a1') -Absent @('a\a1\a2\z.txt') -Present @('a\a1\a3') }
            else { $v = Expect $d -U @('a\a1') -E @('a') -Absent @('a\a1\y.txt', 'a\a1\a2') -Present @('a\x.txt') }
            if ($Neg) { if ($var[0] -eq 'notready-deep') { $v = Expect $d -E @('a\a1\a2') } else { $v = Expect $d -E @('a\a1') } }
            Rec "A5.F3.$($var[0])" (Verdict $v $boxes.Count) (Facts $v $boxes ("T [" + (TSet $d) + "]")) $d $sw.Elapsed.TotalSeconds
            Set-Faults $id @()
        }
        # the start folder itself
        $id = Ensure $id; CollapseAll $id
        $sw = [Diagnostics.Stopwatch]::StartNew()
        Set-Faults $id @(FR 'a' 5)
        $null = Expand $id 'a' $M_ALTSHIFT
        $boxes = @(Tl-Boxes $id -Close)
        $d = Tl-Dump $id
        $v = Expect $d -U @('a') -Absent @('a\x.txt', 'a\a1')
        Rec 'A5.F3.start' (Verdict $v $boxes.Count) (Facts $v $boxes) $d $sw.Elapsed.TotalSeconds
        # the fault gone: a recursive expansion shows everything
        Set-Faults $id @()
        CollapseAll $id
        $sw.Restart()
        $null = Expand $id 'a' $M_ALTSHIFT
        $boxes = @(Tl-Boxes $id -Close)
        $d = Tl-Dump $id
        $v = Expect $d -E @('a', 'a\a1', 'a\a1\a2') -Present @('a\a1\a2\z.txt', 'a\a1\a3')
        Rec 'A5.F3.recover' (Verdict $v $boxes.Count) (Facts $v $boxes) $d $sw.Elapsed.TotalSeconds
    }

    # common: a, b, c expanded recursively (a3 empty)
    function Expand-ABC([int]$Id) {
        CollapseAll $Id
        foreach ($n in @('a', 'b', 'c')) { $null = Expand $Id $n $M_ALTSHIFT }
        $null = Tl-Boxes $Id -Close
        return (Tl-Dump $Id)
    }
    $ExpABC = @('a', 'a\a1', 'a\a1\a2', 'b', 'b\b1', 'c', 'c\c1')

    # ===================================================================== F4 refresh with folders expanded
    if (& $want 'F4') {
        foreach ($var in @(@('deep-netname', @(FR 'a\a1' 64), @('a\a1'), @('a\a1', 'a\a1\a2', 'a\a1\a3'), @('a', 'b', 'b\b1', 'c', 'c\c1')),
                @('top-partial', @(FR 'a' 64 2), @('a'), @('a', 'a\a1', 'a\a1\a2', 'a\a1\a3'), @('b', 'b\b1', 'c', 'c\c1')),
                @('two-errors', @((FR 'a\a1' 5), (FR 'c' 21)), @('a\a1', 'c'), @('a\a1', 'a\a1\a2', 'a\a1\a3', 'c', 'c\c1'), @('a', 'b', 'b\b1')))) {
            $id = Ensure $id
            $d0 = Expand-ABC $id
            $s0 = $d0.Shape($false, $true, $true)
            $sw = [Diagnostics.Stopwatch]::StartNew()
            Set-Faults $id $var[1]
            Refresh $id
            $boxes = @(Tl-Boxes $id -Close)
            $d = Tl-Dump $id
            $absent = @(); foreach ($u in $var[2]) { $absent += @($d.Rows | Where-Object { $_.Name.StartsWith($u + '\', [StringComparison]::Ordinal) } | ForEach-Object { $_.Name }) }
            $v = Expect $d -U $var[2] -E $var[4]
            foreach ($x in $absent) { [void]$v.Add("ABSENT: row $x") }
            foreach ($t in $var[3]) { if (-not $d.T.Contains($t)) { [void]$v.Add("RETRY: $t not kept for a retry") } }
            if ($Neg) { $v = Expect $d -E $var[2] }
            Rec "A5.F4.$($var[0]).fail" (Verdict $v $boxes.Count) (Facts $v $boxes ("T [" + (TSet $d) + "]")) $d $sw.Elapsed.TotalSeconds
            $sw.Restart()
            Set-Faults $id @()
            Refresh $id
            $boxes = @(Tl-Boxes $id -Close)
            $d = Tl-Dump $id
            $v = Expect $d -E $ExpABC
            $s1 = $d.Shape($false, $true, $true)
            if ($s1 -ne $s0) { [void]$v.Add('SHAPE: the tree differs from the one before the fault') }
            if ($d.T.Count) { [void]$v.Add("RETRY: still kept [$(TSet $d)]") }
            Rec "A5.F4.$($var[0]).recover" (Verdict $v $boxes.Count) (Facts $v $boxes) $d $sw.Elapsed.TotalSeconds
        }
    }

    # ===================================================================== F5 a fault that comes and goes
    if (& $want 'F5') {
        $id = Ensure $id
        $d0 = Expand-ABC $id
        $s0 = $d0.Shape($false, $true, $true)
        $bad = @()
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $errs = @(64, 5, 53, 21, 3)
        for ($k = 0; $k -lt 10; $k++) {
            if ($k % 2 -eq 0) {
                $rule = @(FR 'a\a1' $errs[($k / 2) % $errs.Count] -1 0 -1 1)
                if ($k % 4 -eq 2) { $rule = @(FR 'a' 64 1 0 -1 1) }
                Set-Faults $id $rule
            }
            Refresh $id
            $d = Tl-Dump $id
            $boxes = @(Tl-Boxes $id -Close)
            if ($boxes.Count) { $bad += "cycle $k boxes $($boxes.Count)" }
            $chk = @([T454]::Check($d, $Opts) | Where-Object { $_ -notmatch '^MEMCOUNT' })
            if ($chk.Count) { $bad += "cycle ${k}: " + ($chk -join '; ') }
            if ($k % 2 -eq 0) {
                $f = if ($k % 4 -eq 2) { 'a' } else { 'a\a1' }
                $r = $d.Find($f); if (-not $r -or -not $r.U) { $bad += "cycle ${k}: $f not [U]" }
            }
            else {
                if ($d.Shape($false, $true, $true) -ne $s0) { $bad += "cycle ${k}: the tree differs from the one before" }
            }
        }
        $d = Tl-Dump $id
        $ok = $bad.Count -eq 0 -and $d.Shape($false, $true, $true) -eq $s0
        if ($Neg) { $ok = -not $ok }
        Rec 'A5.F5.flap' (V $ok) ("10 refreshes, faults on 5 of them; " + $(if ($bad.Count) { $bad -join ' | ' } else { 'every faulted refresh marked, every clean one restored the tree' })) $d $sw.Elapsed.TotalSeconds
        Set-Faults $id @()
    }

    # ===================================================================== F6 idle with a folder kept for a retry
    if (& $want 'F6') {
        $id = Ensure $id
        $null = Expand-ABC $id
        Set-Faults $id @(FR 'a\a1' 64)
        Refresh $id
        $sw = [Diagnostics.Stopwatch]::StartNew()
        foreach ($fg in @(0, 1)) {
            [void](Tl-SendOp $id 14 $fg)
            $d1 = Tl-Dump $id; $r1 = ReadsOf $d1; $p1 = $d1.RefreshCount
            Start-Sleep -Seconds 10
            $d2 = Tl-Dump $id; $r2 = ReadsOf $d2; $p2 = $d2.RefreshCount
            $ok = ($r2 - $r1) -eq 0 -and ($p2 - $p1) -eq 0 -and $d2.T.Contains('a\a1')
            Rec "A5.F6.idle.fg$fg" (V $ok) ("10 s idle: reads +{0}, refreshes +{1}, retry [{2}]" -f ($r2 - $r1), ($p2 - $p1), (TSet $d2)) $d2
            # one change in the root: one refresh, a few reads, the folder still marked
            WriteFile ($Root + "\new$fg.txt") 'n'
            $res = $null; $sw2 = [Diagnostics.Stopwatch]::StartNew()
            while ($sw2.Elapsed.TotalSeconds -lt 15) { $d3 = Tl-Dump $id; if ($d3.Find("new$fg.txt")) { break }; Start-Sleep -Milliseconds 250 }
            Start-Sleep -Seconds 4
            $d3 = Tl-Dump $id; $r3 = ReadsOf $d3; $p3 = $d3.RefreshCount
            $r = $d3.Find('a\a1')
            $ok = $null -ne $d3.Find("new$fg.txt") -and ($p3 - $p2) -ge 1 -and ($p3 - $p2) -le 2 -and ($r3 - $r2) -le 2 * 8 -and $r -and $r.U
            if ($Neg) { $ok = -not $ok }
            Rec "A5.F6.change.fg$fg" (V $ok) ("a new file shown after {0:N1} s: refreshes +{1}, reads +{2}, a\a1 flags '{3}'" -f $sw2.Elapsed.TotalSeconds, ($p3 - $p2), ($r3 - $r2), $(if ($r) { $r.Flags } else { 'missing' })) $d3
            Remove-Item -LiteralPath ($Root + "\new$fg.txt") -Force
            Start-Sleep -Seconds 3
        }
        [void](Tl-SendOp $id 14 0)
        Set-Faults $id @()
        Refresh $id
    }

    # ===================================================================== F7 re-root
    if (& $want 'F7') {
        $id = Ensure $id
        $null = Expand-ABC $id
        $sw = [Diagnostics.Stopwatch]::StartNew()
        Set-Faults $id @(FR 'a\a1' 5)
        $null = Focus $id 'a'
        Tl-PostCmd $id $CM_SETROOT
        $null = Tl-Settle $id 3
        $boxes = @(Tl-Boxes $id -Close)
        $d = Tl-Dump $id
        $v = Expect $d -U @('a1') -Present @('x.txt') -Absent @('a1\y.txt', 'a1\a2')
        if (-not (PEq $d.Path ($Root + '\a'))) { [void]$v.Add("PATH: $($d.Path)") }
        if ($Neg) { $v = Expect $d -E @('a1') }
        Rec 'A5.F7.reroot.fail' (Verdict $v $boxes.Count) (Facts $v $boxes ("path " + (Esc $d.Path) + "; T [" + (TSet $d) + "]")) $d $sw.Elapsed.TotalSeconds
        $sw.Restart()
        Set-Faults $id @()
        Refresh $id
        $boxes = @(Tl-Boxes $id -Close)
        $d = Tl-Dump $id
        $v = Expect $d -E @('a1', 'a1\a2')
        Rec 'A5.F7.reroot.recover' (Verdict $v $boxes.Count) (Facts $v $boxes ("T [" + (TSet $d) + "]")) $d $sw.Elapsed.TotalSeconds
    }

    # ===================================================================== F8 Backspace up
    if (& $want 'F8') {
        $id = Ensure $id
        $d = Tl-Dump $id
        if (-not (PEq $d.Path ($Root + '\a'))) {
            $null = Expand-ABC $id; $null = Focus $id 'a'; Tl-PostCmd $id $CM_SETROOT; $null = Tl-Settle $id 3
        }
        $null = Focus $id 'x.txt'
        $sw = [Diagnostics.Stopwatch]::StartNew()
        Set-Faults $id @(FR ($Root + '\a') 64)
        Tl-Keys $id $VK_BACK
        $null = Tl-Settle $id 3
        $boxes = @(Tl-Boxes $id -Close)
        $d = Tl-Dump $id
        $v = Expect $d -U @('a') -Absent @('a\x.txt', 'a\a1')
        if (-not (PEq $d.Path $Root)) { [void]$v.Add("PATH: $($d.Path)") }
        if (-not (SEq $d.Focused 'a')) { [void]$v.Add("FOCUS: $($d.Focused)") }
        if ($Neg) { $v = Expect $d -E @('a') }
        Rec 'A5.F8.up.fail' (Verdict $v $boxes.Count) (Facts $v $boxes ("path " + (Esc $d.Path) + "; T [" + (TSet $d) + "]")) $d $sw.Elapsed.TotalSeconds
        $sw.Restart()
        Set-Faults $id @()
        Refresh $id
        $boxes = @(Tl-Boxes $id -Close)
        $d = Tl-Dump $id
        $v = Expect $d -E @('a', 'a\a1')
        Rec 'A5.F8.up.recover' (Verdict $v $boxes.Count) (Facts $v $boxes ("T [" + (TSet $d) + "]")) $d $sw.Elapsed.TotalSeconds
    }

    # ===================================================================== F9 reveal through a faulted folder
    if (& $want 'F9') {
        foreach ($var in @(@('denied', (FR 'a\a1' 5)), @('partial-top', (FR 'a' 64 1)), @('netpath-target', (FR 'a\a1\a2' 53)))) {
            $id = Ensure $id
            $d = Tl-Dump $id
            if (-not (PEq $d.Path $Root)) { Tl-WriteFocus ($Root + '|'); [void](Tl-SendOp $id 7 0); $null = Tl-Settle $id 3 }
            CollapseAll $id
            $sw = [Diagnostics.Stopwatch]::StartNew()
            Set-Faults $id @($var[1])
            Tl-WriteFocus ($Root + '\a\a1\a2|z.txt')
            [void](Tl-SendOp $id 7 0)
            $null = Tl-Settle $id 3
            $boxes = @(Tl-Boxes $id -Close)
            $d = Tl-Dump $id
            $v = New-Object System.Collections.ArrayList
            foreach ($x in @([T454]::Check($d, $Opts) | Where-Object { $_ -notmatch '^MEMCOUNT' })) { [void]$v.Add($x) }
            $how = ''
            if (PEq $d.Path $Root) {
                $how = 'revealed in place'
                if ($var[0] -eq 'netpath-target') { if (-not (SEq $d.Focused 'a\a1\a2')) { [void]$v.Add("FOCUS: $($d.Focused)") } }
            }
            elseif (PEq $d.Path ($Root + '\a\a1\a2')) { $how = 're-rooted at the target (classic change)'; if (-not (SEq $d.Focused 'z.txt')) { [void]$v.Add("FOCUS: $($d.Focused)") } }
            else { [void]$v.Add("PATH: $($d.Path)") }
            Rec "A5.F9.$($var[0])" (Verdict $v $boxes.Count) (Facts $v $boxes ("$how; path " + (Esc $d.Path) + "; focus " + (Esc $d.Focused) + "; U [" + ((@($d.U) | Sort-Object) -join ',') + "]; T [" + (TSet $d) + "]")) $d $sw.Elapsed.TotalSeconds
            Set-Faults $id @()
        }
    }

    # ===================================================================== F10 a slow read stopped by Esc
    if (& $want 'F10') {
        $id = Ensure $id
        $d = Tl-Dump $id
        if (-not (PEq $d.Path $Root)) { Tl-WriteFocus ($Root + '|'); [void](Tl-SendOp $id 7 0); $null = Tl-Settle $id 3 }
        CollapseAll $id
        # expansion
        $sw = [Diagnostics.Stopwatch]::StartNew()
        Set-Faults $id @(FR 'big' 0 -1 4 10)
        $null = Expand $id 'big'
        $boxes = @(Tl-Boxes $id -Close)
        $d = Tl-Dump $id
        $v = Expect $d -Absent @('big\sub', 'big\f0000.txt')
        $r = $d.Find('big'); if (-not $r -or $r.E -or $r.U) { [void]$v.Add("BIG: flags '$(if ($r) { $r.Flags })'") }
        if (-not (SEq $d.Focused 'big')) { [void]$v.Add("FOCUS: $($d.Focused)") }
        if ($sw.Elapsed.TotalSeconds -gt 3) { [void]$v.Add('SLOW: the stop came late') }
        if ($Neg) { $v = Expect $d -E @('big') }
        Rec 'A5.F10.expand' (Verdict $v $boxes.Count) (Facts $v $boxes) $d $sw.Elapsed.TotalSeconds
        # a refresh: big and c expanded; the read of big stopped
        Set-Faults $id @()
        $null = Expand-ABC $id
        $null = Expand $id 'big'
        $d0 = Tl-Dump $id
        $sw.Restart()
        Set-Faults $id @(FR 'big' 0 -1 4 10)
        Refresh $id
        $boxes = @(Tl-Boxes $id -Close)
        $d = Tl-Dump $id
        $v = New-Object System.Collections.ArrayList
        foreach ($x in @([T454]::Check($d, $Opts) | Where-Object { $_ -notmatch '^MEMCOUNT' })) { [void]$v.Add($x) }
        $r = $d.Find('big'); if (-not $r -or $r.E -or $r.U) { [void]$v.Add("BIG: flags '$(if ($r) { $r.Flags })'") }
        if ($d.T.Count) { [void]$v.Add("RETRY: [$(TSet $d)] (a stop is the user's: given up)") }
        Rec 'A5.F10.refresh' (Verdict $v $boxes.Count) (Facts $v $boxes ("expanded after the stop [" + ((@($d.E) | Sort-Object) -join ',') + "] (before [" + ((@($d0.E) | Sort-Object) -join ',') + "])")) $d $sw.Elapsed.TotalSeconds
        # recursive expansion stopped inside big
        Set-Faults $id @()
        CollapseAll $id
        $sw.Restart()
        Set-Faults $id @(FR 'big' 0 -1 4 10)
        $null = Expand $id 'big' $M_ALTSHIFT
        $boxes = @(Tl-Boxes $id -Close)
        $d = Tl-Dump $id
        $v = Expect $d -Absent @('big\sub', 'big\f0000.txt')
        $r = $d.Find('big'); if (-not $r -or $r.E -or $r.U) { [void]$v.Add("BIG: flags '$(if ($r) { $r.Flags })'") }
        Rec 'A5.F10.recursive' (Verdict $v $boxes.Count) (Facts $v $boxes) $d $sw.Elapsed.TotalSeconds
        # and without the fault: the same expansion works
        Set-Faults $id @()
        $sw.Restart()
        $null = Expand $id 'big'
        $d = Tl-Dump $id
        $v = Expect $d -E @('big') -Present @('big\sub', 'big\f0999.txt')
        Rec 'A5.F10.recover' (Verdict $v 0) (Facts $v @()) $d $sw.Elapsed.TotalSeconds
        CollapseAll $id
    }

    # ===================================================================== F11 a dead share: no refresh storm
    if (& $want 'F11') {
        $id = Ensure $id
        $d = Tl-Dump $id
        if (-not (PEq $d.Path $Root)) { Tl-WriteFocus ($Root + '|'); [void](Tl-SendOp $id 7 0); $null = Tl-Settle $id 3 }
        $null = Expand-ABC $id
        [void](Tl-SendOp $id 14 1)
        Set-Faults $id @(FR 'b' 64 -1 0 -1 -1 4000)
        $d1 = Tl-Dump $id; $p1 = $d1.RefreshCount; $ms1 = $d1.RefreshMs; $r1 = ReadsOf $d1
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $k = 0
        while ($sw.Elapsed.TotalSeconds -lt 45) {
            WriteFile ($Root + "\churn$($k % 3).txt") ("$k")
            $k++
            Start-Sleep -Milliseconds 1500
        }
        Start-Sleep -Seconds 2
        $d2 = Tl-Dump $id; $p2 = $d2.RefreshCount; $ms2 = $d2.RefreshMs; $r2 = ReadsOf $d2
        $busy = ($ms2 - $ms1) / 1000.0
        $frac = $busy / $sw.Elapsed.TotalSeconds
        $boxes = @(Tl-Boxes $id -Close)
        $ok = ($p2 - $p1) -ge 2 -and $frac -le 0.5 -and $boxes.Count -eq 0
        if ($Neg) { $ok = ($p2 - $p1) -ge $k - 2 }
        Rec 'A5.F11.storm' (V $ok) ("{0} changes in {1:N0} s: refreshes +{2}, reading {3:N1} s ({4:P0} of the time), tree reads +{5}, b flags '{6}'" -f $k, $sw.Elapsed.TotalSeconds, ($p2 - $p1), $busy, $frac, ($r2 - $r1), $(if ($d2.Find('b')) { $d2.Find('b').Flags } else { 'missing' })) $d2 $sw.Elapsed.TotalSeconds
        Set-Faults $id @()
        [void](Tl-SendOp $id 14 0)
        foreach ($j in 0..2) { Remove-Item -LiteralPath ($Root + "\churn$j.txt") -Force -ErrorAction SilentlyContinue }
        Start-Sleep -Seconds 3
        Refresh $id
        $d = Tl-Dump $id
        $v = Expect $d -E $ExpABC
        Rec 'A5.F11.recover' (Verdict $v 0) (Facts $v @()) $d
    }

    if ($id -and (Test-Alive $id)) { Set-Faults $id @() }
    End-Row 'A5' $id (Fatal-Win $id) $before
}
catch { [void]$Results.Add([pscustomobject]@{ Case = 'ERROR'; Verdict = 'FAIL'; Sec = -1 }); Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { try { if ($p -is [int] -and $p -gt 0 -and (Test-Alive $p)) { Stop-Process -Id $p -Force } } catch { } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Base)) { [IO.Directory]::Delete($LP + $Base, $true) } } catch { Out ('fixture: cannot remove: ' + $_.Exception.Message) }
    $all = @($Results) + @($script:Rows | Where-Object { $_.Step -eq 'END' })
    $pass = @($all | Where-Object { $_.Verdict -eq 'PASS' }).Count; $fail = @($all | Where-Object { $_.Verdict -ne 'PASS' }).Count
    Out ("SUMMARY: A5 {0} PASS, {1} not PASS, {2:N1} min; registry restored+identical: {3}" -f $pass, $fail, $swAll.Elapsed.TotalMinutes, $restored)
    [IO.File]::WriteAllLines((Join-Path $OutDir 'out_a5.txt'), [string[]]$script:Lines, (New-Object Text.ASCIIEncoding))
}
