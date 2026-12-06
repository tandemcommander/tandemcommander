# Feature 454 test phase G2: scenarios across both panels, outside changes of the root and of expanded
# folders, and the viewer during a tree's refresh pause. Rows (choose with -Only):
#
#   B3  the root vanishes: the panel's root (and separately its parent) deleted or renamed from outside,
#       with folders expanded; inactive window (the hidden desktop) and, with probe seam 14, the active
#       window's refresh path; the same in the Detailed view for comparison. Then Back (seam 5).
#       Pass: the tree goes where Detailed goes (the nearest existing folder), no more boxes than
#       Detailed, no crash, the rows match the disk; Back to the vanished root ends sanely.
#   B4  both panels in the Tree view: F5 / F6 from the left tree into an expanded subfolder of the right
#       tree (and F6 right -> left); Swap Panels (Ctrl+U) with two trees of different roots and
#       expansion, and a tree against Detailed. Pass: the target tree shows the new rows in the expanded
#       folder, keeps its focus and expansion; after a swap each tree keeps its own root, expansion and
#       focus; after the swap back both are as before.
#   B5  an expanded folder renamed or moved: F2 and F6 from inside, a rename / move from outside, a
#       nested expanded folder, a case-only rename, the focus inside a folder renamed from outside.
#       Pass: no crash, the new name's row, no stale rows or state keys of the old name, the rows match
#       the disk, the focus on an existing row.
#   V5  the viewer's next file during a pending tree refresh pause (round 21): a refresh measured as
#       30 s (seam 12), a new file next to the viewed one - the dump shows the pause holds it back (the
#       control), then the viewer's Next file (CM_NEXTFILE) must show it at once; then a deleted file
#       is skipped.
#
# MUST run through tools\run_on_hidden_desktop.ps1. Registry backed up and restored + verified. ASCII.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$OutDir = '',
    [string]$Only = 'B3,B4,B5,V5',
    [string]$B3Modes = 'Tree-inactive,Detailed-inactive,Tree-active,Detailed-active',
    [switch]$NegV5,  # the negative control of V5: expects the OLD behaviour (the viewer does not see the new file)
    [switch]$Neg     # the negative control of B3-B5: the oracle also lists a hidden file of every fixture root, a swap
                     # expects the panels unchanged, a vanished root expects the panel to stay there (all must FAIL)
)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$MyOut = $OutDir
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\454-panel-tree-view\probe\tree454_lib.ps1')
$OutDir = $MyOut
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'tc454g2_out' }
if (-not [IO.Directory]::Exists($OutDir)) { [void][IO.Directory]::CreateDirectory($OutDir) }

$Base = $TempRoot + '\tc454g2'
$StartDir = $Base + '\right'
$CfgKey = "$RegKey\Settings\Configuration"
$CM_REFRESH = 740; $CM_TREE = 2970; $CM_DETAILED = 2972; $CM_LEFTTREE = 2980; $CM_LEFTDETAILED = 2982; $CM_RIGHTTREE = 2990; $CM_RIGHTDETAILED = 2992
$CM_COPYFILES = 727; $CM_MOVEFILES = 728; $CM_RENAMEFILE = 754; $CM_SWAPPANELS = 783; $CM_VIEW = 742; $CM_NEXTFILE = 6086; $CM_PREVFILE = 6085
$VK_RIGHT = 0x27; $VK_LEFT = 0x25; $VK_TAB = 0x09; $VK_INSERT = 0x2D
$Opts = New-Object T454+Opts
$Opts.Masks = [string[]]@()
$Opts.StrictUnreadable = $false
$Opts.NegHidden = [bool]$Neg
$Results = New-Object System.Collections.ArrayList

function Rec([string]$Case, [string]$Verdict, [string]$Facts, $d = $null) {
    Row $Case '' $Verdict $Facts
    [void]$Results.Add([pscustomobject]@{ Case = $Case; Verdict = $Verdict })
    if ($Verdict -ne 'PASS' -and $d) { foreach ($l in @($d.Raw)) { if ($l -notmatch '^(Q|G|P|END)\b') { Out ('           | ' + $l) } } }
}
function Reset-Reg {
    & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
    if ($existed) { & cmd.exe /c "reg import `"$backup`" >nul 2>&1" }
    & cmd.exe /c "reg query `"$RegKey\Settings\Configuration`" >nul 2>&1 || (reg query `"$RegKey\0.1\Configuration`" >nul 2>&1 && reg copy `"$RegKey\0.1`" `"$RegKey\Settings`" /s /f >nul 2>&1)"
    Set-Config
    foreach ($v in @(@('Use Recycle Bin', 0), @('Tree Remember Expansion', 1), @('Panel Tabs', 1), @('Hide Hidden and System Files and Directories', 1),
            @('Tree Show Excluded', 0), @('Save History', 1), @('Quick Search Filter', 1))) { & reg.exe add "$CfgKey" /v $v[0] /t REG_DWORD /d $v[1] /f | Out-Null }
    & cmd.exe /c "reg add `"$CfgKey`" /v `"Tree Exclude Masks`" /t REG_SZ /d `"`" /f >nul 2>&1 <nul"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Left Panel`" /f >nul 2>&1"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Right Panel`" /f >nul 2>&1"
}
function Tree-Files([string]$root, [string[]]$dirs, [string[]]$files) {
    NewDir $root
    foreach ($x in $dirs) { NewDir ($root + '\' + $x) }
    foreach ($x in $files) { WriteFile ($root + '\' + $x) $x }
    WriteFile ($root + '\hidden.txt') 'h'
    [IO.File]::SetAttributes($LP + $root + '\hidden.txt', [IO.FileAttributes]::Hidden)
}

# ---- both panels -------------------------------------------------------------------------------
function Lists([int]$Id) {
    $l = @([Drv098f]::Kids((Get-Main $Id)) | Where-Object { [Drv098f]::Cls($_) -eq 'SalamanderItemsBox' -and [Drv098f]::IsWindowVisible($_) })
    $r = @($l | Sort-Object { $rc = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($_, [ref]$rc); $rc.Left })
    if ($r.Count -lt 2) { throw "panel lists: $($r.Count)" }
    return $r
}
function PWin([int]$Id, [int]$Side) { return [Drv098f]::GetParent((Lists $Id)[$Side]) }
function OpP([int]$Id, [int]$Side, [int]$Op, [long]$L) { return (Tl-OpWin $Id (PWin $Id $Side) $Op $L 60000) }
function DumpP([int]$Id, [int]$Side) { return (Tl-DumpWin (PWin $Id $Side)) }
function KeyP([int]$Id, [int]$Side, [int]$Vk) { $l = (Lists $Id)[$Side]; [void][Drv098f]::Send($l, 0x0100, $Vk, 1, 30000); [void][Drv098f]::Send($l, 0x0101, $Vk, 0xC0000001, 30000) }
function Activate([int]$Id, [int]$Side) {
    for ($k = 0; $k -lt 3; $k++) {
        if ((DumpP $Id $Side).Active -eq 1) { return $true }
        KeyP $Id (1 - $Side) $VK_TAB; Start-Sleep -Milliseconds 300
    }
    return ((DumpP $Id $Side).Active -eq 1)
}
function FocusP([int]$Id, [int]$Side, [string]$name) {
    $d = DumpP $Id $Side; $r = Tl-RowOf $d $name
    if ($r -lt 0) { return $false }
    [void](OpP $Id $Side 2 $r); return $true
}
function ExpandP([int]$Id, [int]$Side, [string]$name) {
    $d = DumpP $Id $Side; $r = $d.Find($name)
    if (-not $r) { return $false }
    if (-not $r.E) { [void](OpP $Id $Side 2 $r.Index); [void](OpP $Id $Side 1 $VK_RIGHT); Start-Sleep -Milliseconds 200 }
    return ((DumpP $Id $Side).Find($name).E)
}
# message boxes (#32770) of the process: their texts; closed with OK / Yes, else Cancel
function Boxes([int]$Id, [switch]$Close) {
    $out = @()
    if (-not (Test-Alive $Id)) { return $out }
    foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowVisible($_) })) {
        $out += (WinDesc $h)
        if ($Close) {
            $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
            if ($b) { Click $b } else { Close-Win $h }
            Start-Sleep -Milliseconds 300
        }
    }
    return $out
}
# polls a panel until $cond (a script block on the dump) is true; boxes met on the way are closed and
# counted; returns the last dump, the seconds and the boxes
function WaitP([int]$Id, [int]$Side, [scriptblock]$cond, [double]$Seconds = 25) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); $boxes = @(); $ok = $false; $d = $null
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        if (-not (Test-Alive $Id)) { break }
        $boxes += @(Boxes $Id -Close)
        $d = DumpP $Id $Side
        if ($d.Complete -and (& $cond $d)) { $ok = $true; break }
        Start-Sleep -Milliseconds 250
    }
    return [pscustomobject]@{ Ok = $ok; D = $d; Sec = [Math]::Round($sw.Elapsed.TotalSeconds, 1); Boxes = $boxes }
}
function Checks($d) { return @([T454]::Check($d, $Opts) | Where-Object { $_ -notmatch '^(CRT|MEMCOUNT)' }) }
function Run-Dlg([int]$Id, [int]$C, $Text) {
    $dlg = Open-ByCmd $Id $C
    if ($dlg -eq [IntPtr]::Zero) { return [pscustomobject]@{ Shown = '<no dialog>'; Full = ''; Boxes = @(Boxes $Id -Close) } }
    $kids = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::IsWindowVisible($_) })
    $ctl = @($kids | Where-Object { [Drv098f]::Cls($_) -eq 'ComboBox' }) + @($kids | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' }) | Select-Object -First 1
    $full = FullText $dlg
    $shown = if ($ctl) { [Drv098f]::GetText($ctl, 5000) } else { '<no field>' }
    if ($ctl -and $null -ne $Text) { [void][Drv098f]::SetText($ctl, $Text, 5000) }
    Click-Ok $dlg
    Start-Sleep -Milliseconds 800
    $s = Serve $Id 8
    return [pscustomobject]@{ Shown = $shown; Full = $full; Boxes = @($s.Messages) }
}
function ChangeTo([int]$Id, [int]$Side, [string]$path) {
    Tl-WriteFocus $path
    [void](OpP $Id $Side 7 0)
    Start-Sleep -Milliseconds 300
}
function Stale($d, [string]$old) {
    $s = @()
    foreach ($r in $d.Rows) { if ((SEq $r.Name $old) -or $r.Name.StartsWith($old + '\', [StringComparison]::Ordinal)) { $s += ('row ' + $r.Name) } }
    foreach ($set in @(@('E', $d.E), @('T', $d.T), @('U', $d.U), @('X', $d.X))) {
        foreach ($k in $set[1]) { if ((SEq $k $old) -or $k.StartsWith($old + '\', [StringComparison]::Ordinal)) { $s += ($set[0] + ' ' + $k) } }
    }
    return $s
}
function Sum($d) {
    if (-not $d) { return '<no dump>' }
    return ("path {0}; tree {1}; focus {2}; rows {3}; E [{4}]" -f (Esc $d.Path), $d.Tree, (Esc $d.Focused), $d.Rows.Count, ((@($d.E) | Sort-Object) -join ','))
}
function Start-Two([string]$left, [string]$right) {
    $script:StartDir = $right
    $id = Start-Tc $left
    $null = Settle2 $id
    return $id
}
function Settle2([int]$Id) { $null = Serve $Id 2; Start-Sleep -Milliseconds 200 }

$backup = Join-Path $env:TEMP 'tc454g2_reg_backup.reg'
$existed = Backup-Reg $backup
Tl-Init
if ([IO.File]::Exists($TlRefuse)) { [IO.File]::Delete($TlRefuse) }
$swAll = [Diagnostics.Stopwatch]::StartNew()
$want = { param($c) (($Only -split ',') -contains $c) }
try {
    Out ("Feature 454 G2 scenarios; exe {0}; {1}; rows {2}" -f $Exe, (Get-Date -Format s), $Only)
    if ([IO.Directory]::Exists($LP + $Base)) { [IO.Directory]::Delete($LP + $Base, $true) }
    NewDir $StartDir

    # ===================================================================== B3 the root vanishes
    if (& $want 'B3') {
        $summary = @{}
        foreach ($mode in @($B3Modes -split ',')) {
            $view, $fg = $mode -split '-'
            Reset-Reg
            $mb = "$Base\b3\$mode"
            NewDir $mb
            $id = $null
            foreach ($var in @('delroot', 'renroot', 'delparent', 'renparent', 'delroot-deep')) {
                $p = "$mb\$var\p"; $root = "$p\root"
                Tree-Files $root @('a', 'a\a1', 'a\a1\a2', 'b', 'c') @('a\x.txt', 'a\a1\y.txt', 'a\a1\a2\z.txt', 'b\w.txt', 'f.txt')
                if ($null -eq $id -or -not (Test-Alive $id)) {
                    $id = Start-Two $root $StartDir
                    if ($view -eq 'Tree') { Tl-PostCmd $id $CM_LEFTTREE } else { Tl-PostCmd $id $CM_LEFTDETAILED }
                    Settle2 $id
                    if ($fg -eq 'active') { [void](OpP $id 0 14 1); [void](OpP $id 1 14 1) }
                }
                else { ChangeTo $id 0 $root; Settle2 $id }
                $d0 = DumpP $id 0
                if (-not (PEq $d0.Path $root)) { Rec "B3.$mode.$var" 'FAIL' ("setup: panel at " + (Esc $d0.Path)) $d0; continue }
                if ($view -eq 'Tree') {
                    [void](ExpandP $id 0 'a'); [void](ExpandP $id 0 'a\a1'); [void](ExpandP $id 0 'b')
                    [void](FocusP $id 0 'a\a1\y.txt')
                    if ($var -eq 'delroot-deep') { [void](ExpandP $id 0 'a\a1\a2'); [void](FocusP $id 0 'a\a1\a2\z.txt') }
                }
                else { [void](FocusP $id 0 'b') }
                Start-Sleep -Milliseconds 2500 # the refresh of the expansion and the inactive delay are over
                $d1 = DumpP $id 0
                $moveErr = ''
                try {
                    switch ($var) {
                        'delroot' { [IO.Directory]::Delete($LP + $root, $true); $expect = $p }
                        'delroot-deep' { [IO.Directory]::Delete($LP + $root, $true); $expect = $p }
                        'renroot' { [IO.Directory]::Move($LP + $root, $LP + "$p\root_renamed"); $expect = $p }
                        'delparent' { [IO.Directory]::Delete($LP + $p, $true); $expect = "$mb\$var" }
                        'renparent' { [IO.Directory]::Move($LP + $p, $LP + "$mb\$var\p_renamed"); $expect = "$mb\$var" }
                    }
                }
                catch { $moveErr = $_.Exception.InnerException.Message; if (-not $moveErr) { $moveErr = $_.Exception.Message }; $expect = $root }
                if ($Neg) { $expect = $root }
                $w = WaitP $id 0 { param($d) -not (PEq $d.Path $root) } $(if ($moveErr) { 5 } else { 20 })
                $actNote = ''
                if (-not $w.Ok -and -not $moveErr -and (Test-Alive $id)) {
                    # no change notice reaches the panel: what the user sees after switching back to the program
                    # (WM_ACTIVATEAPP: the panels check their path; the hidden desktop never activates by itself)
                    [void][Drv098f]::PostMessageW((Get-Main $id), 0x001C, [IntPtr]0, [IntPtr]::Zero); Start-Sleep -Milliseconds 300
                    [void][Drv098f]::PostMessageW((Get-Main $id), 0x001C, [IntPtr]1, [IntPtr]::Zero)
                    $wa = WaitP $id 0 { param($d) -not (PEq $d.Path $root) } 15
                    $actNote = ("no change in {0} s; after a posted activation: changed {1} in {2} s; " -f $w.Sec, $wa.Ok, $wa.Sec)
                    $wa.Boxes = @($w.Boxes) + @($wa.Boxes); $w = $wa
                    [void][Drv098f]::PostMessageW((Get-Main $id), 0x001C, [IntPtr]0, [IntPtr]::Zero)
                }
                if ($moveErr) { $actNote = ("the outside change was refused ({0}) - the panel keeps its folder; " -f (Esc $moveErr)); $w.Ok = $true }
                Start-Sleep -Milliseconds 3000
                $more = @(Boxes $id -Close)
                $d2 = DumpP $id 0
                $alive = Test-Alive $id
                $v = if ($alive -and $d2.Complete) { Checks $d2 } else { @('process gone') }
                # Back (seam 5, one step back): to the vanished root
                $backBoxes = @(); $d3 = $null
                if ($alive) {
                    [void](OpP $id 0 5 2); Start-Sleep -Milliseconds 1500
                    $backBoxes = @(Boxes $id -Close); Start-Sleep -Milliseconds 800; $backBoxes += @(Boxes $id -Close)
                    $d3 = DumpP $id 0
                }
                $alive = Test-Alive $id
                $boxCount = $w.Boxes.Count + $more.Count
                $summary["$mode.$var"] = [pscustomobject]@{ Path = $d2.Path; Boxes = $boxCount; BackPath = $(if ($d3) { $d3.Path } else { '<none>' }); BackBoxes = $backBoxes.Count; Sec = $w.Sec }
                $ok = $alive -and $w.Ok -and (PEq $d2.Path $expect) -and $v.Count -eq 0 -and ($view -ne 'Tree' -or $d2.Tree -eq 1) -and $boxCount -le 1 -and $d3 -and [IO.Directory]::Exists($LP + $d3.Path)
                Rec "B3.$mode.$var" (V $ok) ($actNote + "before: {0} | after {1} s: {2} | expected {3} | boxes {4} [{5}] | checks [{6}] | Back: path {7}, boxes {8} [{9}] | alive {10}" -f (Sum $d1), $w.Sec, (Sum $d2), (Esc $expect), $boxCount, (($w.Boxes + $more) -join ' || '), ($v -join '; '), $(if ($d3) { Esc $d3.Path } else { '-' }), $backBoxes.Count, ($backBoxes -join ' || '), $alive) $d2
                if (-not $alive) { $id = $null }
            }
            if ($id -and (Test-Alive $id)) { Stop-Tc $id }
        }
        # the tree is no worse than Detailed in the same situation
        foreach ($fg in @('inactive', 'active')) {
            foreach ($var in @('delroot', 'renroot', 'delparent', 'renparent', 'delroot-deep')) {
                $t = $summary["Tree-$fg.$var"]; $c = $summary["Detailed-$fg.$var"]
                if (-not $t -or -not $c) { continue }
                $tp = $t.Path -replace [regex]::Escape("\Tree-$fg\"), '\X\'; $cp = $c.Path -replace [regex]::Escape("\Detailed-$fg\"), '\X\'
                $tb = $t.BackPath -replace [regex]::Escape("\Tree-$fg\"), '\X\'; $cb = $c.BackPath -replace [regex]::Escape("\Detailed-$fg\"), '\X\'
                $ok = (PEq $tp $cp) -and $t.Boxes -le $c.Boxes -and $t.BackBoxes -le $c.BackBoxes -and (PEq $tb $cb)
                Rec "B3.cmp.$fg.$var" (V $ok) ("tree: {0}, {1} boxes, {2} s, Back {3} ({4} boxes) | detailed: {5}, {6} boxes, {7} s, Back {8} ({9} boxes)" -f (Esc $tp), $t.Boxes, $t.Sec, (Esc $tb), $t.BackBoxes, (Esc $cp), $c.Boxes, $c.Sec, (Esc $cb), $c.BackBoxes)
            }
        }
    }

    # ===================================================================== B4 two trees
    if (& $want 'B4') {
        Reset-Reg
        $L = "$Base\b4\L"; $R = "$Base\b4\R"
        Tree-Files $L @('la', 'lb', 'lb\lbsub') @('la\f1.txt', 'la\f2.txt', 'lb\g.txt', 'lb\lbsub\h.txt', 'l.txt')
        Tree-Files $R @('ra', 'ra\inner', 'rb') @('ra\inner\i.txt', 'ra\r.txt', 'r.txt')
        $id = Start-Two $L $R
        Tl-PostCmd $id $CM_LEFTTREE; Tl-PostCmd $id $CM_RIGHTTREE; Settle2 $id
        [void](ExpandP $id 0 'la'); [void](ExpandP $id 0 'lb'); [void](ExpandP $id 0 'lb\lbsub')
        [void](ExpandP $id 1 'ra'); [void](ExpandP $id 1 'ra\inner'); [void](FocusP $id 1 'ra\inner\i.txt')
        $a = Activate $id 0
        Start-Sleep -Milliseconds 2500
        $r0 = DumpP $id 1; $l0 = DumpP $id 0
        # S1 F5 of a nested file of the left tree into the right tree's expanded ra\inner
        [void](FocusP $id 0 'la\f1.txt')
        $dlg = Run-Dlg $id $CM_COPYFILES ($R + '\ra\inner\')
        $w = WaitP $id 1 { param($d) $null -ne $d.Find('ra\inner\f1.txt') } 25
        $l1 = DumpP $id 0; $r1 = $w.D
        $vr = Checks $r1; $vl = Checks $l1
        $ok = $a -and $w.Ok -and [IO.File]::Exists($LP + "$R\ra\inner\f1.txt") -and (SEq $r1.Focused 'ra\inner\i.txt') -and $r1.E.Contains('ra') -and $r1.E.Contains('ra\inner') -and (SEq $l1.Focused 'la\f1.txt') -and $l1.E.Contains('lb\lbsub') -and $vr.Count -eq 0 -and $vl.Count -eq 0
        Rec 'B4.F5' (V $ok) ("active left {0}; dialog target '{1}'; right after {2} s: {3}; left: {4}; checks R [{5}] L [{6}]; boxes [{7}]" -f $a, (Esc $dlg.Shown), $w.Sec, (Sum $r1), (Sum $l1), ($vr -join '; '), ($vl -join '; '), (($dlg.Boxes + $w.Boxes) -join ' || ')) $r1
        # S2 F6 of the expanded folder lb (with lbsub expanded) into the right tree's ra\inner
        [void](FocusP $id 0 'lb')
        $dlg = Run-Dlg $id $CM_MOVEFILES ($R + '\ra\inner\')
        $w = WaitP $id 1 { param($d) $null -ne $d.Find('ra\inner\lb') } 25
        $wl = WaitP $id 0 { param($d) $null -eq $d.Find('lb') } 25
        $l2 = $wl.D; $r2 = $w.D
        $vr = Checks $r2; $vl = Checks $l2; $st = Stale $l2 'lb'
        $ok = $w.Ok -and $wl.Ok -and [IO.Directory]::Exists($LP + "$R\ra\inner\lb\lbsub") -and -not [IO.Directory]::Exists($LP + "$L\lb") -and (SEq $r2.Focused 'ra\inner\i.txt') -and $r2.E.Contains('ra\inner') -and $st.Count -eq 0 -and $vr.Count -eq 0 -and $vl.Count -eq 0 -and $l2.Focused -ne '<none>'
        Rec 'B4.F6' (V $ok) ("right after {0} s: {1}; left after {2} s: {3}; stale left [{4}]; checks R [{5}] L [{6}]; boxes [{7}]" -f $w.Sec, (Sum $r2), $wl.Sec, (Sum $l2), ($st -join ','), ($vr -join '; '), ($vl -join '; '), (($dlg.Boxes + $w.Boxes) -join ' || ')) $l2
        # S3 F6 from the right tree (active right) into the left tree's expanded la
        $a = Activate $id 1
        [void](FocusP $id 1 'ra\r.txt')
        $dlg = Run-Dlg $id $CM_MOVEFILES ($L + '\la\')
        $w = WaitP $id 0 { param($d) $null -ne $d.Find('la\r.txt') } 25
        $wr = WaitP $id 1 { param($d) $null -eq $d.Find('ra\r.txt') } 25
        $vr = Checks $wr.D; $vl = Checks $w.D
        $ok = $a -and $w.Ok -and $wr.Ok -and $vr.Count -eq 0 -and $vl.Count -eq 0 -and $w.D.E.Contains('la')
        Rec 'B4.F6back' (V $ok) ("active right {0}; left after {1} s: {2}; right after {3} s: {4}; checks R [{5}] L [{6}]; boxes [{7}]" -f $a, $w.Sec, (Sum $w.D), $wr.Sec, (Sum $wr.D), ($vr -join '; '), ($vl -join '; '), (($dlg.Boxes + $w.Boxes) -join ' || ')) $w.D
        # S4 Swap Panels with two trees
        [void](Activate $id 0)
        [void](FocusP $id 0 'la\f2.txt'); [void](FocusP $id 1 'ra\inner\lb')
        $l0 = DumpP $id 0; $r0 = DumpP $id 1
        Tl-PostCmd $id $CM_SWAPPANELS; Settle2 $id; Start-Sleep -Milliseconds 800
        $l1 = DumpP $id 0; $r1 = DumpP $id 1
        $shL0 = $l0.Shape($false, $false, $true); $shR0 = $r0.Shape($false, $false, $true)
        if ($Neg) { $tmp = $shL0; $shL0 = $shR0; $shR0 = $tmp }
        $ok1 = (PEq $l1.Path $r0.Path) -and (PEq $r1.Path $l0.Path) -and ($l1.Shape($false, $false, $true) -ceq $shR0) -and ($r1.Shape($false, $false, $true) -ceq $shL0) -and $l1.Tree -eq 1 -and $r1.Tree -eq 1 -and (Checks $l1).Count -eq 0 -and (Checks $r1).Count -eq 0
        Rec 'B4.swap' (V $ok1) ("before L: {0} | R: {1} || after L: {2} | R: {3}" -f (Sum $l0), (Sum $r0), (Sum $l1), (Sum $r1)) $l1
        Tl-PostCmd $id $CM_SWAPPANELS; Settle2 $id; Start-Sleep -Milliseconds 800
        $l2 = DumpP $id 0; $r2 = DumpP $id 1
        $ok2 = (PEq $l2.Path $l0.Path) -and (PEq $r2.Path $r0.Path) -and ($l2.Shape($false, $false, $true) -ceq $shL0) -and ($r2.Shape($false, $false, $true) -ceq $shR0)
        Rec 'B4.swapback' (V $ok2) ("after the swap back L: {0} | R: {1}" -f (Sum $l2), (Sum $r2)) $l2
        # S5 a change from outside after the swap reaches the right tree (its watch follows the swap)
        WriteFile "$L\la\after_swap.txt" 's'
        $w = WaitP $id 0 { param($d) $null -ne $d.Find('la\after_swap.txt') } 25
        WriteFile "$R\ra\inner\after_swap2.txt" 's'
        $w2 = WaitP $id 1 { param($d) $null -ne $d.Find('ra\inner\after_swap2.txt') } 25
        Rec 'B4.swapwatch' (V ($w.Ok -and $w2.Ok)) ("left sees la\after_swap.txt after {0} s ({1}); right sees ra\inner\after_swap2.txt after {2} s ({3})" -f $w.Sec, $w.Ok, $w2.Sec, $w2.Ok) $w2.D
        # S6 a tree against Detailed: swap, the tree's expansion goes along
        Tl-PostCmd $id $CM_RIGHTDETAILED; Settle2 $id
        $l0 = DumpP $id 0; $r0 = DumpP $id 1
        Tl-PostCmd $id $CM_SWAPPANELS; Settle2 $id; Start-Sleep -Milliseconds 800
        $l1 = DumpP $id 0; $r1 = DumpP $id 1
        Tl-PostCmd $id $CM_SWAPPANELS; Settle2 $id; Start-Sleep -Milliseconds 800
        $l2 = DumpP $id 0; $r2 = DumpP $id 1
        $ok = $l1.Tree -eq 0 -and $r1.Tree -eq 1 -and (PEq $r1.Path $l0.Path) -and ($r1.Shape($false, $false, $true) -ceq $l0.Shape($false, $false, $true)) -and $l2.Tree -eq 1 -and ($l2.Shape($false, $false, $true) -ceq $l0.Shape($false, $false, $true)) -and (Checks $r1).Count -eq 0
        Rec 'B4.swapmixed' (V $ok) ("before L: {0} | R tree {1} || swapped L: tree {2} {3} | R: {4} || back L: {5}" -f (Sum $l0), $r0.Tree, $l1.Tree, (Esc $l1.Path), (Sum $r1), (Sum $l2)) $r1
        $b = @(Boxes $id -Close)
        End-Row 'B4' $id $null @()
    }

    # ===================================================================== B5 expanded folders renamed / moved
    if (& $want 'B5') {
        Reset-Reg
        $R = "$Base\b5\root"
        Tree-Files $R @('src', 'src\app', 'src\app\deep', 'src\lib', 'docs', 'docs\dsub', 'other', 'other\osub', 'Kase', 'Kase\k1', 'zeta') @('src\app\main.cpp', 'src\app\deep\d.txt', 'src\lib\u.cpp', 'src\s.txt', 'docs\readme.txt', 'other\o.txt', 'other\osub\os.txt', 'Kase\k1\k.txt', 'Kase\kf.txt', 'top.txt')
        $id = Start-Two $R $StartDir
        Tl-PostCmd $id $CM_LEFTTREE; Settle2 $id
        foreach ($n in @('src', 'src\app', 'src\app\deep', 'src\lib', 'docs', 'other', 'other\osub', 'Kase', 'Kase\k1')) { [void](ExpandP $id 0 $n) }
        Start-Sleep -Milliseconds 2500
        # R1 F2 on the expanded src (three levels expanded below it)
        [void](FocusP $id 0 'src')
        $dlg = Run-Dlg $id $CM_RENAMEFILE 'srcR'
        $w = WaitP $id 0 { param($d) $null -ne $d.Find('srcR') } 15
        Start-Sleep -Milliseconds 1500; $d = DumpP $id 0
        $st = Stale $d 'src'; $v = Checks $d
        $srcRow = $d.Find('srcR')
        $ok = $w.Ok -and [IO.Directory]::Exists($LP + "$R\srcR") -and $st.Count -eq 0 -and $v.Count -eq 0 -and (SEq $d.Focused 'srcR')
        Rec 'B5.F2' (V $ok) ("field '{0}'; after {1} s: {2}; srcR expanded {3}; stale [{4}]; checks [{5}]; memory {6}; boxes [{7}]" -f (Esc $dlg.Shown), $w.Sec, (Sum $d), $(if ($srcRow) { $srcRow.E } else { '-' }), ($st -join ','), ($v -join '; '), (Esc $d.Mem), ($dlg.Boxes -join ' || ')) $d
        # R2 F6 of the expanded srcR into its expanded sibling docs
        foreach ($n in @('srcR', 'srcR\app')) { [void](ExpandP $id 0 $n) }
        [void](FocusP $id 0 'srcR')
        $dlg = Run-Dlg $id $CM_MOVEFILES ($R + '\docs\')
        $w = WaitP $id 0 { param($d) $null -ne $d.Find('docs\srcR') -and $null -eq $d.Find('srcR') } 15
        Start-Sleep -Milliseconds 1500; $d = DumpP $id 0
        $st = Stale $d 'srcR'; $v = Checks $d
        $ok = $w.Ok -and [IO.Directory]::Exists($LP + "$R\docs\srcR\app\deep") -and $st.Count -eq 0 -and $v.Count -eq 0 -and $d.Focused -ne '<none>' -and $d.E.Contains('docs')
        Rec 'B5.F6' (V $ok) ("after {0} s: {1}; stale [{2}]; checks [{3}]; boxes [{4}]" -f $w.Sec, (Sum $d), ($st -join ','), ($v -join '; '), ($dlg.Boxes -join ' || ')) $d
        # R3 an outside rename of the expanded other (osub expanded), the focus on other\osub\os.txt
        [void](FocusP $id 0 'other\osub\os.txt')
        Start-Sleep -Milliseconds 2500
        [IO.Directory]::Move($LP + "$R\other", $LP + "$R\otherX")
        $w = WaitP $id 0 { param($d) $null -ne $d.Find('otherX') -and $null -eq $d.Find('other') } 25
        Start-Sleep -Milliseconds 1500; $d = DumpP $id 0
        $st = Stale $d 'other'; $v = Checks $d
        $ok = $w.Ok -and $st.Count -eq 0 -and $v.Count -eq 0 -and $d.Focused -ne '<none>'
        Rec 'B5.outren' (V $ok) ("after {0} s: {1}; stale [{2}]; checks [{3}]; boxes [{4}]" -f $w.Sec, (Sum $d), ($st -join ','), ($v -join '; '), ($w.Boxes -join ' || ')) $d
        # R4 an outside move of an expanded folder into an expanded sibling (otherX expanded first)
        [void](ExpandP $id 0 'otherX'); [void](ExpandP $id 0 'otherX\osub'); [void](FocusP $id 0 'otherX\osub')
        Start-Sleep -Milliseconds 2500
        [IO.Directory]::Move($LP + "$R\otherX", $LP + "$R\docs\otherX")
        $w = WaitP $id 0 { param($d) $null -ne $d.Find('docs\otherX') -and $null -eq $d.Find('otherX') } 25
        Start-Sleep -Milliseconds 1500; $d = DumpP $id 0
        $st = Stale $d 'otherX'; $v = Checks $d
        $ok = $w.Ok -and $st.Count -eq 0 -and $v.Count -eq 0 -and $d.Focused -ne '<none>'
        Rec 'B5.outmove' (V $ok) ("after {0} s: {1}; stale [{2}]; checks [{3}]; boxes [{4}]" -f $w.Sec, (Sum $d), ($st -join ','), ($v -join '; '), ($w.Boxes -join ' || ')) $d
        # R5 F2 on a nested expanded folder (docs\srcR\app, deep expanded)
        foreach ($n in @('docs\srcR', 'docs\srcR\app', 'docs\srcR\app\deep')) { [void](ExpandP $id 0 $n) }
        [void](FocusP $id 0 'docs\srcR\app')
        $dlg = Run-Dlg $id $CM_RENAMEFILE 'appR'
        $w = WaitP $id 0 { param($d) $null -ne $d.Find('docs\srcR\appR') } 15
        Start-Sleep -Milliseconds 1500; $d = DumpP $id 0
        $st = Stale $d 'docs\srcR\app'; $v = Checks $d
        $ok = $w.Ok -and $st.Count -eq 0 -and $v.Count -eq 0 -and (SEq $d.Focused 'docs\srcR\appR')
        Rec 'B5.F2nested' (V $ok) ("field '{0}'; after {1} s: {2}; stale [{3}]; checks [{4}]; boxes [{5}]" -f (Esc $dlg.Shown), $w.Sec, (Sum $d), ($st -join ','), ($v -join '; '), ($dlg.Boxes -join ' || ')) $d
        # R6 a case-only F2 rename of the expanded Kase (k1 expanded)
        [void](FocusP $id 0 'Kase')
        $dlg = Run-Dlg $id $CM_RENAMEFILE 'kase'
        $w = WaitP $id 0 { param($d) $null -ne $d.Find('kase') } 15
        Start-Sleep -Milliseconds 1500; $d = DumpP $id 0
        $st = Stale $d 'Kase'; $v = Checks $d
        $onDisk = @([IO.Directory]::GetDirectories($LP + $R) | ForEach-Object { [IO.Path]::GetFileName($_) }) -join ','
        $ok = $w.Ok -and $st.Count -eq 0 -and $v.Count -eq 0 -and (SEq $d.Focused 'kase')
        Rec 'B5.F2case' (V $ok) ("field '{0}'; disk [{1}]; after {2} s: {3}; stale [{4}]; checks [{5}]; boxes [{6}]" -f (Esc $dlg.Shown), $onDisk, $w.Sec, (Sum $d), ($st -join ','), ($v -join '; '), ($dlg.Boxes -join ' || ')) $d
        # R7 an outside rename of the folder that holds the focused nested row, its subtree expanded
        [void](ExpandP $id 0 'docs\srcR\appR'); [void](ExpandP $id 0 'docs\srcR\appR\deep'); [void](FocusP $id 0 'docs\srcR\appR\deep\d.txt')
        $pre = DumpP $id 0
        if (-not (SEq $pre.Focused 'docs\srcR\appR\deep\d.txt')) { Out ("           R7 setup: focus {0} (not the nested file)" -f (Esc $pre.Focused)) }
        Start-Sleep -Milliseconds 2500
        [IO.Directory]::Move($LP + "$R\docs\srcR\appR", $LP + "$R\docs\srcR\appQ")
        $w = WaitP $id 0 { param($d) $null -ne $d.Find('docs\srcR\appQ') -and $null -eq $d.Find('docs\srcR\appR') } 25
        Start-Sleep -Milliseconds 1500; $d = DumpP $id 0
        $st = Stale $d 'docs\srcR\appR'; $v = Checks $d
        $ok = $w.Ok -and $st.Count -eq 0 -and $v.Count -eq 0 -and $d.Focused -ne '<none>' -and $d.Focused.StartsWith('docs\srcR', [StringComparison]::Ordinal)
        Rec 'B5.outrenfocus' (V $ok) ("after {0} s: {1}; stale [{2}]; checks [{3}]; boxes [{4}]" -f $w.Sec, (Sum $d), ($st -join ','), ($v -join '; '), ($w.Boxes -join ' || ')) $d
        # R8 swap names from outside: zeta <-> docs (docs expanded) via a temporary name
        Start-Sleep -Milliseconds 2500
        [IO.Directory]::Move($LP + "$R\docs", $LP + "$R\tmpx"); [IO.Directory]::Move($LP + "$R\zeta", $LP + "$R\docs"); [IO.Directory]::Move($LP + "$R\tmpx", $LP + "$R\zeta")
        $w = WaitP $id 0 { param($d) $null -ne $d.Find('zeta\srcR') -or ($null -ne $d.Find('zeta') -and $null -eq $d.Find('docs\srcR')) } 25
        Start-Sleep -Milliseconds 2500; $d = DumpP $id 0
        $v = Checks $d
        $ok = $w.Ok -and $v.Count -eq 0 -and $d.Focused -ne '<none>' -and $null -eq $d.Find('docs\srcR')
        Rec 'B5.outswap' (V $ok) ("after {0} s: {1}; checks [{2}]; boxes [{3}]" -f $w.Sec, (Sum $d), ($v -join '; '), ($w.Boxes -join ' || ')) $d
        End-Row 'B5' $id $null @()
    }

    # ===================================================================== V5 viewer next during the pause
    if (& $want 'V5') {
        Reset-Reg
        $R = "$Base\v5\root"
        Tree-Files $R @('src', 'src\app') @('src\app\a.txt', 'src\app\c.txt', 'src\app\e.txt', 'top.txt')
        $id = Start-Two $R $StartDir
        Tl-PostCmd $id $CM_LEFTTREE; Settle2 $id
        [void](ExpandP $id 0 'src'); [void](ExpandP $id 0 'src\app')
        Start-Sleep -Milliseconds 2500
        $tl = New-Object System.Collections.ArrayList
        function TlNote([string]$what) { $dd = DumpP $id 0; [void]$tl.Add(("{0}: refreshes {1}, timer {2}, rows [{3}]" -f $what, $dd.RefreshCount, $dd.TimerPending, ((@($dd.Rows | Where-Object { $_.Name -like 'src\app\*' } | ForEach-Object { $_.Name.Substring(8) })) -join ','))); return $dd }
        # a measured fast refresh before the slow ones (the rule takes the shorter of the last two; a
        # run where only the listing of Alt+1 came before measured none - the pause was then the slow
        # one's, by the rule, and the control failed; 2026-12-06)
        WriteFile "$R\src\app\pre.txt" 'p'
        $wp = WaitP $id 0 { param($d) $null -ne $d.Find('src\app\pre.txt') } 30
        if (-not $wp.Ok) { Out '           V5 setup: pre.txt not seen' }
        Start-Sleep -Milliseconds 2500
        [void](OpP $id 0 12 30000)   # every refresh is measured 30 s longer: the pause is about 60 s
        $null = TlNote 'start'
        WriteFile "$R\src\app\zz0.txt" '0'
        $w0 = WaitP $id 0 { param($d) $null -ne $d.Find('src\app\zz0.txt') } 30
        $null = TlNote ("zz0 seen after {0} s" -f $w0.Sec)
        Start-Sleep -Milliseconds 1500
        WriteFile "$R\src\app\zz1.txt" '1'
        $w1 = WaitP $id 0 { param($d) $null -ne $d.Find('src\app\zz1.txt') } 6
        $null = TlNote ("zz1 seen {0} within 6 s ({1} s)" -f $w1.Ok, $w1.Sec)
        $heldA = -not $w1.Ok
        # the viewer on a.txt (F3 = the program's viewer for .txt)
        [void](FocusP $id 0 'src\app\a.txt')
        $known = Get-Tops $id
        Post-Cmd (Get-Main $id) $CM_VIEW
        $vw = Wait-NewWin $id $known 15
        $t1 = if ($vw -ne [IntPtr]::Zero) { [Drv098f]::Txt($vw) } else { '<no viewer>' }
        $nextCmd = if ($t1 -like '*Code Viewer*') { 117 } else { $CM_NEXTFILE }   # codeview.h CM_NEXTFILE / the internal viewer's
        Start-Sleep -Milliseconds 2000
        $dv = TlNote 'viewer open 2 s'
        WriteFile "$R\src\app\b.txt" 'b'
        Start-Sleep -Milliseconds 3000
        $dc = TlNote 'b.txt created 3 s ago'
        $heldB = ($null -eq $dc.Find('src\app\b.txt'))
        Rec 'V5.control' (V ($w0.Ok -and $w1.Ok -and $heldB)) ("the pause holds a change back (zz0 and zz1 make the last two refreshes slow; zz1 itself waits only the shorter one, held back {0}); b.txt not shown 3 s after its creation with the viewer open {1}; timeline: {2}" -f $heldA, $heldB, ($tl -join ' | ')) $dc
        $sw = [Diagnostics.Stopwatch]::StartNew()
        [void][Drv098f]::PostMessageW($vw, 0x0111, [IntPtr]$nextCmd, [IntPtr]::Zero)
        $t2 = $t1
        while ($sw.Elapsed.TotalSeconds -lt 8 -and (SEq $t2 $t1)) { Start-Sleep -Milliseconds 200; $t2 = [Drv098f]::Txt($vw) }
        $sec = [Math]::Round($sw.Elapsed.TotalSeconds, 1)
        $dn = TlNote 'after Next'
        $okN = $t2 -like '*src\app\b.txt*'
        if ($NegV5) { $okN = -not $okN }
        Rec 'V5.next' (V $okN) ("viewer '{0}' -> Next (id {1}) -> '{2}' after {3} s; the panel's row b.txt now {4}{5}" -f (Esc $t1), $nextCmd, (Esc $t2), $sec, ($null -ne $dn.Find('src\app\b.txt')), $(if ($NegV5) { ' (NEGATIVE CONTROL: expects the old file)' } else { '' })) $dn
        # a deleted file is skipped: c.txt deleted from outside, Next from b.txt must give e.txt
        Start-Sleep -Milliseconds 1500
        [IO.File]::Delete($LP + "$R\src\app\c.txt")
        Start-Sleep -Milliseconds 2500
        $dd = TlNote 'c.txt deleted 2.5 s ago'
        $ctl2 = $null -ne $dd.Find('src\app\c.txt')
        $t3 = [Drv098f]::Txt($vw)
        [void][Drv098f]::PostMessageW($vw, 0x0111, [IntPtr]$nextCmd, [IntPtr]::Zero)
        $sw = [Diagnostics.Stopwatch]::StartNew(); $t4 = $t3
        while ($sw.Elapsed.TotalSeconds -lt 8 -and (SEq $t4 $t3)) { Start-Sleep -Milliseconds 200; $t4 = [Drv098f]::Txt($vw) }
        $b = @(Boxes $id -Close)
        $okD = $t4 -like '*src\app\e.txt*'
        if ($NegV5) { $okD = -not $okD }
        Rec 'V5.deleted' (V $okD) ("c.txt deleted; 2.5 s later its row still shown {0} (pause); viewer '{1}' -> Next -> '{2}'; boxes [{3}]; timeline: {4}" -f $ctl2, (Esc $t3), (Esc $t4), ($b -join ' || '), ($tl -join ' | ')) $dd
        [void](OpP $id 0 12 0)
        if ($vw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($vw)) { [void][Drv098f]::PostMessageW($vw, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 800 }
        End-Row 'V5' $id $null @()
    }
}
catch { [void]$Results.Add([pscustomobject]@{ Case = 'ERROR'; Verdict = 'FAIL' }); Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { try { if ($p -is [int] -and $p -gt 0 -and (Test-Alive $p)) { Stop-Process -Id $p -Force } } catch { } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Base)) { [IO.Directory]::Delete($LP + $Base, $true) } } catch { Out ('fixture: cannot remove: ' + $_.Exception.Message) }
    $all = @($Results) + @($script:Rows | Where-Object { $_.Step -eq 'END' })
    $pass = @($all | Where-Object { $_.Verdict -eq 'PASS' }).Count; $fail = @($all | Where-Object { $_.Verdict -ne 'PASS' }).Count
    Out ("SUMMARY: G2 {0} PASS, {1} not PASS, {2:N1} min; registry restored+identical: {3}" -f $pass, $fail, $swAll.Elapsed.TotalMinutes, $restored)
    [IO.File]::WriteAllLines((Join-Path $OutDir 'out_g2.txt'), [string[]]$script:Lines, (New-Object Text.ASCIIEncoding))
}
