# Feature 454 test phase G3, A3: reentrancy - messages that reach the tree while it reads or while a box
# of its own runs a nested message loop. A slow tree read comes from the Debug probe seam 15 (a delay
# per entry of the folder 'big', 400 entries, about 15 ms each (the timer's resolution), contracts/probe-seam.md); the panel's thread is busy in
# it (checked: WM_NULL is not answered within 150 ms) when the test acts. Rows (choose with -Only):
#
#   R1  a change reported by the snooper during a slow expansion (a file in an expanded folder and in
#       the root): shown after the read
#   R2  a change in the other panel's tree during the left panel's slow expansion: shown there after it
#   R3  keys posted during a slow expansion: Down x3 (handled after the read, on the new rows), Left
#       (collapses the folder just expanded); keys posted during a read stopped by Esc (seam: Esc after
#       10 entries) - recorded (the program drops the keys queued behind the Esc that stopped a read)
#   R4  commands posted during a slow expansion: Set as Root; Detailed and back to Tree; a new tab and
#       its close
#   R5  WM_CLOSE posted during a slow expansion and during a slow refresh: the program exits (code 0)
#   R6  the recursive expansion's limit notice (a box: a nested message loop) while the tree refreshes
#       slowly behind it, the view is switched, a second recursive expansion runs, a tab is closed, the
#       program is asked to exit
#   R7  the "Error Changing Directory" box of a reveal to a missing folder (TreeRevealMissing) while a
#       refresh, a view switch and a new tab are posted behind it
#   R8  the configuration dialog open (a modal loop) while a slow refresh of the tree runs inside it
#
# Pass everywhere: no crash, no fatal window, no box other than the expected one, the tree's rows match
# the disk (tree454_lib's oracle), the program answers and exits with code 0. -Neg: the negative control
# (the expectations of R1-R4 inverted; every such row must FAIL).
#
# MUST run through tools\run_on_hidden_desktop.ps1. Registry backed up and restored + verified. ASCII.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$OutDir = '',
    [string]$Only = 'R1,R2,R3,R4,R5,R6,R7,R8',
    [int]$DelayMs = 10,
    [switch]$Neg
)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$MyOut = $OutDir
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\454-panel-tree-view\probe\tree454_lib.ps1')
$OutDir = $MyOut
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'tc454a3_out' }
if (-not [IO.Directory]::Exists($OutDir)) { [void][IO.Directory]::CreateDirectory($OutDir) }

$Base = $TempRoot + '\tc454a3'
$Root = $Base + '\root'
$Root2 = $Base + '\right'
$StartDir = $Root2
$CfgKey = "$RegKey\Settings\Configuration"
$CM_REFRESH = 740; $CM_LEFTTREE = 2980; $CM_LEFTDETAILED = 2982; $CM_RIGHTTREE = 2990; $CM_SETROOT = 2955
$CM_LEFT_NEWTAB = 2861; $CM_LEFT_CLOSETAB = 2864; $CM_CONFIGURATION = 686
$VK_RIGHT = 0x27; $VK_LEFT = 0x25; $VK_DOWN = 0x28
$M_ALTSHIFT = 5
$Opts = New-Object T454+Opts
$Opts.Masks = [string[]]@()
$Opts.StrictUnreadable = $true
$Results = New-Object System.Collections.ArrayList
$FaultFile = $null

function Rec([string]$Case, [string]$Verdict, [string]$Facts, $d = $null, [double]$Sec = -1) {
    if ($Sec -ge 0) { $Facts = ("{0} [{1:N1} s]" -f $Facts, $Sec) }
    Row $Case '' $Verdict $Facts
    [void]$Results.Add([pscustomobject]@{ Case = $Case; Verdict = $Verdict })
    if ($Verdict -ne 'PASS' -and $d) { $n = 0; foreach ($l in @($d.Raw)) { if ($l -notmatch '^(Q|G|END)\b' -and $n -lt 40) { Out ('           | ' + $l); $n++ } } }
}
function Reset-Reg([int]$Limit = 5000) {
    & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
    if ($existed) { & cmd.exe /c "reg import `"$backup`" >nul 2>&1" }
    & cmd.exe /c "reg query `"$RegKey\Settings\Configuration`" >nul 2>&1 || (reg query `"$RegKey\0.1\Configuration`" >nul 2>&1 && reg copy `"$RegKey\0.1`" `"$RegKey\Settings`" /s /f >nul 2>&1)"
    Set-Config
    foreach ($v in @(@('Use Recycle Bin', 0), @('Tree Remember Expansion', 1), @('Panel Tabs', 1), @('Hide Hidden and System Files and Directories', 1),
            @('Tree Show Excluded', 0), @('Save History', 1), @('Quick Search Filter', 1), @('Tree Expand Limit', $Limit))) { & reg.exe add "$CfgKey" /v $v[0] /t REG_DWORD /d $v[1] /f | Out-Null }
    & cmd.exe /c "reg add `"$CfgKey`" /v `"Tree Exclude Masks`" /t REG_SZ /d `"`" /f >nul 2>&1 <nul"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Left Panel`" /f >nul 2>&1"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Right Panel`" /f >nul 2>&1"
}
function Make-Fixture {
    if ([IO.Directory]::Exists($LP + $Base)) { [IO.Directory]::Delete($LP + $Base, $true) }
    foreach ($x in @('a', 'a\a1', 'big', 'big\sub', 'deep', 'c')) { NewDir ($Root + '\' + $x) }
    foreach ($x in @('a\x.txt', 'a\a1\y.txt', 'f.txt', 'big\sub\s.txt', 'c\w.txt')) { WriteFile ($Root + '\' + $x) $x }
    for ($i = 0; $i -lt 400; $i++) { WriteFile ("{0}\big\f{1:D4}.txt" -f $Root, $i) 'x' }
    for ($k = 0; $k -lt 10; $k++) { NewDir ("{0}\deep\d{1:D2}" -f $Root, $k); for ($i = 0; $i -lt 30; $i++) { WriteFile ("{0}\deep\d{1:D2}\g{2:D2}.txt" -f $Root, $k, $i) 'g' } }
    foreach ($x in @('q', 'q\q1')) { NewDir ($Root2 + '\' + $x) }
    WriteFile ($Root2 + '\q\r.txt') 'r'
}
function FR([string]$rel, [int]$err, [int]$after = -1, [int]$delay = 0, [int]$esc = -1, [int]$times = -1, [int]$first = 0) {
    return ("{0}`t{1}`t{2}`t{3}`t{4}`t{5}`t{6}" -f ($Root + '\' + $rel), $err, $after, $delay, $esc, $times, $first)
}
function Set-Faults([int]$Id, [string[]]$rules) {
    if (-not $rules -or $rules.Count -eq 0) { [void](Tl-SendOp $Id 15 0); return }
    [IO.File]::WriteAllLines($FaultFile, [string[]]$rules, $Utf8)
    [void](Tl-SendOp $Id 15 1)
}
# both panels: the left list is the leftmost visible items box
function Lists([int]$Id) {
    $l = @([Drv098f]::Kids((Get-Main $Id)) | Where-Object { [Drv098f]::Cls($_) -eq 'SalamanderItemsBox' -and [Drv098f]::IsWindowVisible($_) })
    return @($l | Sort-Object { $rc = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($_, [ref]$rc); $rc.Left })
}
function PWin([int]$Id, [int]$Side) { return [Drv098f]::GetParent((Lists $Id)[$Side]) }
function DumpP([int]$Id, [int]$Side) { return (Tl-DumpWin (PWin $Id $Side)) }
function OpP([int]$Id, [int]$Side, [int]$Op, [long]$L) { return (Tl-OpWin $Id (PWin $Id $Side) $Op $L 60000) }
function Busy([int]$Id) { return -not [Drv098f]::Send((Get-Main $Id), 0, 0, 0, 150) }
function PostKey([int]$Id, [int]$Vk) { $l = (Lists $Id)[0]; [void][T454]::PostMessageW($l, 0x0100, [IntPtr]$Vk, [IntPtr]1); [void][T454]::PostMessageW($l, 0x0101, [IntPtr]$Vk, [IntPtr]0xC0000001) }
function Focus([int]$Id, [string]$name) { $d = Tl-Dump $Id; return (Tl-FocusRow $Id $d $name) }
function Expand([int]$Id, [string]$name, [int]$Mods = 0) { if (-not (Focus $Id $name)) { return $false }; Tl-SeamKey $Id $VK_RIGHT $Mods; $null = Tl-Settle $Id 2; return $true }
function CollapseAll([int]$Id) {
    $d = Tl-Dump $Id
    $top = @($d.Rows | Where-Object { -not $_.Up -and $_.Depth -eq 0 } | Select-Object -First 1)
    if ($top.Count -eq 0) { return }
    [void](Tl-SendOp $Id 2 $top[0].Index); Tl-SeamKey $Id $VK_LEFT $M_ALTSHIFT; $null = Tl-Settle $Id 2
}
# posts the expansion of 'big' (slow) without waiting; returns $true when the panel's thread is busy in it
function Start-SlowExpand([int]$Id, [int]$Esc = -1) {
    # only 'big' collapsed: the rest of the tree (an expanded 'a' of R1) stays as it is
    $d = Tl-Dump $Id; $r = $d.Find('big')
    if ($r -and $r.E) { [void](Tl-SendOp $Id 2 $r.Index); Tl-SeamKey $Id $VK_LEFT 0; $null = Tl-Settle $Id 2 }
    $null = Focus $Id 'big'
    Set-Faults $Id @(FR 'big' 0 -1 $DelayMs $Esc)
    Tl-Post $Id 1 $VK_RIGHT
    Start-Sleep -Milliseconds 400
    return (Busy $Id)
}
function Finish([int]$Id, [double]$Seconds = 90) { $ok = Tl-Barrier $Id $Seconds; $null = Tl-Settle $Id 2; Set-Faults $Id @(); return $ok }
function Checks($d) { return @([T454]::Check($d, $Opts) | Where-Object { $_ -notmatch '^MEMCOUNT' }) }
function WaitRow([int]$Id, [int]$Side, [string]$name, [double]$Seconds = 15) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { $d = DumpP $Id $Side; if ($d.Find($name)) { return $d }; Start-Sleep -Milliseconds 300 }
    return (DumpP $Id $Side)
}
function Start-Trees([int]$Limit = 5000) {
    Reset-Reg $Limit
    $id = Start-Tc $Root
    $null = Serve $id 2
    Tl-PostCmd $id $CM_LEFTTREE; Tl-PostCmd $id $CM_RIGHTTREE
    $null = Tl-Settle $id 3
    if ((DumpP $id 0).Tree -ne 1 -or (DumpP $id 1).Tree -ne 1) { throw 'the panels did not switch to the Tree view' }
    return $id
}
function Ensure([int]$Id, [int]$Limit = 5000) {
    if ($Id -and (Test-Alive $Id) -and -not (Fatal-Win $Id)) { return $Id }
    if ($Id -and (Test-Alive $Id)) { Out ('FATAL window: ' + (Fatal-Win $Id)); Kill-Mine $Id }
    return (Start-Trees $Limit)
}
function Exit-And-Check([string]$Case, [int]$Id, [double]$Seconds = 60) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $boxes = @()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds -and (Test-Alive $Id)) {
        $f = Fatal-Win $Id; if ($f) { $boxes += ('FATAL ' + $f); break }
        Start-Sleep -Milliseconds 200
    }
    $alive = Test-Alive $Id
    $ec = if ($alive) { 'still running' } else { ExitCodeOf $Id }
    if ($alive) { Kill-Mine $Id }
    $rep = Take-Reports $script:Before
    $ok = -not $alive -and $ec -eq '0x00000000' -and $rep.Count -eq 0 -and $boxes.Count -eq 0
    Rec $Case (V $ok) ("exit {0} after {1:N1} s; reports {2}; {3}" -f $ec, $sw.Elapsed.TotalSeconds, $rep.Count, ((@($boxes) + @($rep)) -join ' || '))
}

$backup = Join-Path $env:TEMP 'tc454a3_reg_backup.reg'
$existed = Backup-Reg $backup
Tl-Init
$FaultFile = $TlIo + '\faults.txt'
$env:TC_PROBE_TREE_FAULTS = $FaultFile
if ([IO.File]::Exists($TlRefuse)) { [IO.File]::Delete($TlRefuse) }
$swAll = [Diagnostics.Stopwatch]::StartNew()
$want = { param($c) (($Only -split ',') -contains $c) }
$id = $null
try {
    Out ("Feature 454 G3 A3 (reentrancy); exe {0}; {1}; rows {2}; delay {3} ms/entry; neg {4}" -f $Exe, (Get-Date -Format s), $Only, $DelayMs, [bool]$Neg)
    Make-Fixture
    $script:Before = Reports
    $id = Start-Trees

    # ===================================================================== R1 the snooper during a slow read
    if (& $want 'R1') {
        $id = Ensure $id
        $null = Expand $id 'a'
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $busy = Start-SlowExpand $id
        WriteFile ($Root + '\a\new1.txt') 'n'; WriteFile ($Root + '\new2.txt') 'n'
        $still = Busy $id
        $fin = Finish $id
        $d = WaitRow $id 0 'a\new1.txt'
        $d = WaitRow $id 0 'new2.txt'
        $v = @(Checks $d)
        $ok = $busy -and $still -and $fin -and $v.Count -eq 0 -and $d.Find('big').E -and $d.Find('a\new1.txt') -and $d.Find('new2.txt')
        if ($Neg) { $ok = $ok -and -not $d.Find('new2.txt') }
        Rec 'A3.R1.snooper' (V $ok) ("busy at the change {0}/{1}; big [E] {2}; new rows {3}/{4}; {5}" -f $busy, $still, $d.Find('big').E, [bool]$d.Find('a\new1.txt'), [bool]$d.Find('new2.txt'), ($v -join '; ')) $d $sw.Elapsed.TotalSeconds
        Remove-Item -LiteralPath ($Root + '\a\new1.txt'), ($Root + '\new2.txt') -Force
        # the deletion appears after the tree's refresh pause (twice the last refresh, which read 'big' slowly)
        $sw.Restart(); $gone = $false
        while ($sw.Elapsed.TotalSeconds -lt 40) { $d = Tl-Dump $id; if (-not $d.Find('new2.txt') -and -not $d.Find('a\new1.txt')) { $gone = $true; break }; Start-Sleep -Milliseconds 500 }
        Rec 'A3.R1.deleted' (V $gone) ("the deleted rows gone after {0:N1} s; {1}" -f $sw.Elapsed.TotalSeconds, ((@(Checks $d)) -join '; ')) $d
    }

    # ===================================================================== R2 the other panel
    if (& $want 'R2') {
        $id = Ensure $id
        $dr = DumpP $id 1; $r = $dr.Find('q'); if ($r -and -not $r.E) { [void](OpP $id 1 2 $r.Index); [void](OpP $id 1 1 $VK_RIGHT) }
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $busy = Start-SlowExpand $id
        WriteFile ($Root2 + '\q\n.txt') 'n'
        $fin = Finish $id
        $d = WaitRow $id 1 'q\n.txt'
        $v = @(Checks $d)
        $ok = $busy -and $fin -and $v.Count -eq 0 -and $d.Find('q\n.txt')
        if ($Neg) { $ok = $ok -and -not $d.Find('q\n.txt') }
        Rec 'A3.R2.otherpanel' (V $ok) ("busy {0}; right shows q\n.txt {1}; {2}" -f $busy, [bool]$d.Find('q\n.txt'), ($v -join '; ')) $d $sw.Elapsed.TotalSeconds
        Remove-Item -LiteralPath ($Root2 + '\q\n.txt') -Force
    }

    # ===================================================================== R3 keys during a slow read
    if (& $want 'R3') {
        $id = Ensure $id
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $busy = Start-SlowExpand $id
        PostKey $id $VK_DOWN; PostKey $id $VK_DOWN; PostKey $id $VK_DOWN
        $fin = Finish $id
        $d = Tl-Dump $id
        $rb = $d.Find('big').Index
        $v = @(Checks $d)
        $ok = $busy -and $fin -and $v.Count -eq 0 -and $d.Find('big').E -and $d.FocusRow -eq $rb + 3
        if ($Neg) { $ok = $ok -and $d.FocusRow -eq $rb }
        Rec 'A3.R3.down3' (V $ok) ("busy {0}; big row {1}, focus row {2} ({3}); {4}" -f $busy, $rb, $d.FocusRow, (Esc $d.Focused), ($v -join '; ')) $d $sw.Elapsed.TotalSeconds

        $sw.Restart()
        $busy = Start-SlowExpand $id
        PostKey $id $VK_LEFT
        $fin = Finish $id
        $d = Tl-Dump $id
        $v = @(Checks $d)
        $ok = $busy -and $fin -and $v.Count -eq 0 -and -not $d.Find('big').E -and (SEq $d.Focused 'big')
        if ($Neg) { $ok = $ok -and $d.Find('big').E }
        Rec 'A3.R3.left' (V $ok) ("busy {0}; big flags '{1}', focus {2}; {3}" -f $busy, $d.Find('big').Flags, (Esc $d.Focused), ($v -join '; ')) $d $sw.Elapsed.TotalSeconds

        # a read stopped by Esc (after 10 entries; the stop is seen at entry 128)
        $sw.Restart()
        $busy = Start-SlowExpand $id 10
        PostKey $id $VK_DOWN; PostKey $id $VK_DOWN
        $fin = Finish $id
        $d = Tl-Dump $id
        $v = @(Checks $d)
        $ok = $fin -and $v.Count -eq 0 -and -not $d.Find('big').E
        Rec 'A3.R3.stopped' (V $ok) ("busy {0}; big flags '{1}', focus {2} (keys posted during the stopped read: {3})" -f $busy, $d.Find('big').Flags, (Esc $d.Focused), $(if (SEq $d.Focused 'big') { 'dropped' } else { 'handled' })) $d $sw.Elapsed.TotalSeconds
    }

    # ===================================================================== R4 commands during a slow read
    if (& $want 'R4') {
        $id = Ensure $id
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $busy = Start-SlowExpand $id
        Tl-PostCmd $id $CM_SETROOT
        $fin = Finish $id
        $d = Tl-Dump $id
        $v = @(Checks $d)
        $ok = $busy -and $fin -and $v.Count -eq 0 -and (PEq $d.Path ($Root + '\big')) -and $d.Tree -eq 1
        if ($Neg) { $ok = $ok -and (PEq $d.Path $Root) }
        Rec 'A3.R4.setroot' (V $ok) ("busy {0}; path {1}; rows {2}; {3}" -f $busy, (Esc $d.Path), $d.Rows.Count, ($v -join '; ')) $d $sw.Elapsed.TotalSeconds
        # back (Backspace on a top-level row)
        $null = Focus $id 'sub'; Tl-Keys $id 0x08; $null = Tl-Settle $id 3
        $d = Tl-Dump $id
        Rec 'A3.R4.back' (V ((PEq $d.Path $Root) -and (SEq $d.Focused 'big') -and (@(Checks $d).Count -eq 0))) ("path {0}; focus {1}; big flags '{2}'" -f (Esc $d.Path), (Esc $d.Focused), $(if ($d.Find('big')) { $d.Find('big').Flags })) $d

        $sw.Restart()
        $busy = Start-SlowExpand $id
        Tl-PostCmd $id $CM_LEFTDETAILED
        Tl-PostCmd $id $CM_LEFTTREE
        $fin = Finish $id
        $d = Tl-Dump $id
        $v = @(Checks $d)
        $ok = $busy -and $fin -and $v.Count -eq 0 -and $d.Tree -eq 1 -and $d.Find('big').E
        if ($Neg) { $ok = $ok -and $d.Tree -eq 0 }
        Rec 'A3.R4.view' (V $ok) ("busy {0}; tree {1}; big flags '{2}'; {3}" -f $busy, $d.Tree, $(if ($d.Find('big')) { $d.Find('big').Flags }), ($v -join '; ')) $d $sw.Elapsed.TotalSeconds

        $sw.Restart()
        $busy = Start-SlowExpand $id
        Tl-PostCmd $id $CM_LEFT_NEWTAB
        Tl-PostCmd $id $CM_LEFT_CLOSETAB
        $fin = Finish $id
        $null = Serve $id 3
        $d = Tl-Dump $id
        $v = @(Checks $d)
        $ok = $busy -and $fin -and $v.Count -eq 0 -and $d.Tabs -eq 1 -and $d.Tree -eq 1
        Rec 'A3.R4.tabs' (V $ok) ("busy {0}; tabs {1}; tree {2}; path {3}; big flags '{4}'; {5}" -f $busy, $d.Tabs, $d.Tree, (Esc $d.Path), $(if ($d.Find('big')) { $d.Find('big').Flags }), ($v -join '; ')) $d $sw.Elapsed.TotalSeconds
    }

    # ===================================================================== R5 exit during a slow read
    if (& $want 'R5') {
        $id = Ensure $id
        $busy = Start-SlowExpand $id
        [void][T454]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        Out ("R5.expand: busy {0}" -f $busy)
        Exit-And-Check 'A3.R5.close-in-expand' $id
        $id = Ensure $null
        CollapseAll $id
        Set-Faults $id @()
        $null = Expand $id 'big'
        Set-Faults $id @(FR 'big' 0 -1 $DelayMs)
        Tl-PostCmd $id $CM_REFRESH
        Start-Sleep -Milliseconds 600
        $busy = Busy $id
        [void][T454]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        Out ("R5.refresh: busy {0}" -f $busy)
        Exit-And-Check 'A3.R5.close-in-refresh' $id
        $id = $null
    }

    # ===================================================================== R6 the limit notice's nested loop
    if (& $want 'R6') {
        foreach ($what in @('slowrefresh', 'view', 'second', 'closetab', 'exit')) {
            if ($id -and (Test-Alive $id)) { Stop-Tc $id }
            $id = Start-Trees 100
            $null = Expand $id 'big'
            if ($what -eq 'closetab') { Tl-PostCmd $id $CM_LEFT_NEWTAB; $null = Tl-Settle $id 3; Tl-PostCmd $id $CM_LEFTTREE; $null = Tl-Settle $id 3; $null = Expand $id 'big' }
            $null = Focus $id 'deep'
            $sw = [Diagnostics.Stopwatch]::StartNew()
            Tl-Post $id 1 ($VK_RIGHT -bor ($M_ALTSHIFT -shl 16))
            # the box
            $box = [IntPtr]::Zero
            $t = [Diagnostics.Stopwatch]::StartNew()
            while ($t.Elapsed.TotalSeconds -lt 15 -and $box -eq [IntPtr]::Zero) {
                foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowVisible($_) })) { $box = $h }
                Start-Sleep -Milliseconds 100
            }
            $boxText = if ($box -ne [IntPtr]::Zero) { WinDesc $box } else { '<no box>' }
            switch ($what) {
                'slowrefresh' { Set-Faults $id @() ; [IO.File]::WriteAllLines($FaultFile, [string[]]@(FR 'big' 0 -1 $DelayMs), $Utf8); Tl-Post $id 15 1; WriteFile ($Root + '\big\new.txt') 'n'; Start-Sleep -Seconds 3 }
                'view' { Tl-PostCmd $id $CM_LEFTDETAILED; Start-Sleep -Seconds 1 }
                'second' { Tl-Post $id 1 ($VK_RIGHT -bor ($M_ALTSHIFT -shl 16)); Start-Sleep -Seconds 2 }
                'closetab' { Tl-PostCmd $id $CM_LEFT_CLOSETAB; Start-Sleep -Seconds 1 }
                'exit' { [void][T454]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Seconds 1 }
            }
            $fatal = Fatal-Win $id
            # close every box (the nested one first)
            $closed = @()
            for ($k = 0; $k -lt 6 -and (Test-Alive $id); $k++) {
                $tops = @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowVisible($_) })
                if ($tops.Count -eq 0) { break }
                foreach ($h in $tops) { $closed += (('{0:X}=' -f $h.ToInt64()) + (Tail ([Drv098f]::Txt($h)) 20)); $b = Buttons $h | Where-Object { @(1, 2, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1; if ($b) { Click $b } else { Close-Win $h } }
                Start-Sleep -Milliseconds 700
            }
            if (-not $fatal) { $fatal = Fatal-Win $id }
            if ($what -eq 'exit') {
                Start-Sleep -Seconds 3
                $honoured = -not (Test-Alive $id)
                Out ("R6.exit: box {0}; boxes closed: {1}; WM_CLOSE posted during the box honoured: {2}" -f $boxText, ($closed -join ' || '), $honoured)
                if (-not $honoured -and (Test-Alive $id)) { [void][T454]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }
                Exit-And-Check 'A3.R6.exit' $id 30
                $id = $null
                continue
            }
            if ($what -eq 'slowrefresh') { Set-Faults $id @() }
            $ok1 = Tl-Settle $id 3
            $d = Tl-Dump $id
            $v = @(Checks $d)
            $ok = $ok1 -and -not $fatal -and $box -ne [IntPtr]::Zero -and $v.Count -eq 0 -and (Test-Alive $id)
            if ($what -eq 'slowrefresh') { $ok = $ok -and $null -ne $d.Find('big\new.txt') }
            if ($what -eq 'view') { $ok = $ok -and $d.Tree -eq 0 }
            Rec "A3.R6.$what" (V $ok) ("box '{0}'; closed {1} box(es) [{7}]; tree {2}; tabs {3}; rows {4}; {5}{6}" -f (Tail $boxText 60), $closed.Count, $d.Tree, $d.Tabs, $d.Rows.Count, ($v -join '; '), $(if ($fatal) { '; FATAL ' + $fatal } else { '' }), ((@($closed | ForEach-Object { Tail $_ 50 })) -join ' || ')) $d $sw.Elapsed.TotalSeconds
            if ($what -eq 'slowrefresh') { Remove-Item -LiteralPath ($Root + '\big\new.txt') -Force -ErrorAction SilentlyContinue }
        }
    }

    # ===================================================================== R7 a reveal's error box
    if (& $want 'R7') {
        foreach ($what in @('refresh', 'view', 'newtab')) {
            $id = Ensure $id
            $d = Tl-Dump $id
            if (-not (PEq $d.Path $Root)) { Tl-WriteFocus ($Root + '|'); [void](Tl-SendOp $id 7 0); $null = Tl-Settle $id 3 }
            $null = Expand $id 'a'
            $sw = [Diagnostics.Stopwatch]::StartNew()
            Tl-WriteFocus ($Root + '\a\missing\deeper|')
            Tl-Post $id 7 0
            $box = [IntPtr]::Zero
            $t = [Diagnostics.Stopwatch]::StartNew()
            while ($t.Elapsed.TotalSeconds -lt 10 -and $box -eq [IntPtr]::Zero) {
                foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowVisible($_) })) { $box = $h }
                Start-Sleep -Milliseconds 100
            }
            $boxText = if ($box -ne [IntPtr]::Zero) { WinDesc $box } else { '<no box>' }
            switch ($what) {
                'refresh' { WriteFile ($Root + '\a\new3.txt') 'n'; Start-Sleep -Seconds 2 }
                'view' { Tl-PostCmd $id $CM_LEFTDETAILED; Start-Sleep -Seconds 1 }
                'newtab' { Tl-PostCmd $id $CM_LEFT_NEWTAB; Start-Sleep -Seconds 1 }
            }
            $fatal = Fatal-Win $id
            $closed = @(Tl-Boxes $id -Close)
            Start-Sleep -Milliseconds 500
            $closed += @(Tl-Boxes $id -Close)
            $null = Tl-Settle $id 3
            $d = Tl-Dump $id
            $v = @(Checks $d)
            $ok = -not $fatal -and $box -ne [IntPtr]::Zero -and $v.Count -eq 0 -and (Test-Alive $id)
            Rec "A3.R7.$what" (V $ok) ("box '{0}'; closed {1}; tree {2}; tabs {3}; path {4}; focus {5}; {6}" -f (Tail $boxText 70), $closed.Count, $d.Tree, $d.Tabs, (Esc $d.Path), (Esc $d.Focused), ($v -join '; ')) $d $sw.Elapsed.TotalSeconds
            Remove-Item -LiteralPath ($Root + '\a\new3.txt') -Force -ErrorAction SilentlyContinue
            if ($what -ne 'refresh') { Stop-Tc $id; $id = $null }
        }
    }

    # ===================================================================== R8 the configuration dialog's loop
    if (& $want 'R8') {
        $id = Ensure $id
        CollapseAll $id
        $null = Expand $id 'big'
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $dlg = Open-ByCmd $id $CM_CONFIGURATION 15
        $dlgText = if ($dlg -ne [IntPtr]::Zero) { WinDesc $dlg } else { '<no dialog>' }
        [IO.File]::WriteAllLines($FaultFile, [string[]]@(FR 'big' 0 -1 $DelayMs), $Utf8); Tl-Post $id 15 1
        WriteFile ($Root + '\big\cfg.txt') 'n'
        Start-Sleep -Seconds 12
        $fatal = Fatal-Win $id
        if ($dlg -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($dlg)) { Close-Win $dlg; Start-Sleep -Milliseconds 800 }
        $null = Tl-Boxes $id -Close
        Set-Faults $id @()
        $null = Tl-Settle $id 2
        $d = WaitRow $id 0 'big\cfg.txt'
        $v = @(Checks $d)
        $ok = -not $fatal -and $dlg -ne [IntPtr]::Zero -and $v.Count -eq 0 -and $d.Find('big\cfg.txt')
        Rec 'A3.R8.config' (V $ok) ("dialog '{0}'; refresh inside it: new row {1}; P refreshes {2}; {3}" -f (Tail $dlgText 50), [bool]$d.Find('big\cfg.txt'), $d.RefreshCount, ($v -join '; ')) $d $sw.Elapsed.TotalSeconds
        Remove-Item -LiteralPath ($Root + '\big\cfg.txt') -Force -ErrorAction SilentlyContinue
    }

    if ($id -and (Test-Alive $id)) { Set-Faults $id @(); End-Row 'A3' $id (Fatal-Win $id) $script:Before }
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
    Out ("SUMMARY: A3 {0} PASS, {1} not PASS, {2:N1} min; registry restored+identical: {3}" -f $pass, $fail, $swAll.Elapsed.TotalMinutes, $restored)
    [IO.File]::WriteAllLines((Join-Path $OutDir 'out_a3.txt'), [string[]]$script:Lines, (New-Object Text.ASCIIEncoding))
}
