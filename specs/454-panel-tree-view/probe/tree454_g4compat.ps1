# Feature 454 test phase G4, B6: the configuration shared with the installed 0.4.0 (no Tree view).
#
#   O1  this build: both panels in Tree, the left one with a, a\b expanded and a\b\x.txt focused, a second
#       left tab in Tree at root2 (r2a expanded, r2a\r2b focused) -> exit -> 0.4.0 starts (no path on the
#       command line: the stored ones), shows no box, keeps running, takes Alt+1 (CM_LEFTMODE_1) without
#       harm -> exit -> this build again: what comes back (the spec: FR-041/SC-008 - 0.4.0 opens it in
#       Detailed without an error; FR-022 - root, expansion and focus while remembering and Save history
#       are on). Records which of the tree's values 0.4.0 kept, rewrote or deleted.
#   O2  a 0.4.0 configuration first (left Brief with two tabs, right Icons) -> this build opens it unchanged
#       (views, paths, tabs; no tree, no box) -> exit: every value 0.4.0 wrote is kept -> 0.4.0 again.
#   O3  this build in Tree -> 0.4.0 switches the left panel to Brief (CM_LEFTMODE_2) -> this build: Brief
#       (the user's later choice wins). O3b: 0.4.0 chooses Detailed (CM_LEFTMODE_3), the view the stored
#       Tree pair already says -> recorded what this build shows (Tree comes back: the pair cannot tell).
#   NEG the comparison of the stored values must find a difference between two different snapshots.
#
# MUST run through tools\run_on_hidden_desktop.ps1. Registry backed up and restored + verified. The
# installed 0.4.0 is only started and closed, never changed. ASCII.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$Old = 'C:\Program Files\Tandem Commander\tandemcommander.exe',
    [string]$OutDir = '',
    [string]$Only = 'O1,O2,O3,NEG'
)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$MyOut = $OutDir
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\454-panel-tree-view\probe\tree454_lib.ps1')
$OutDir = $MyOut
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'tc454g4b6_out' }
if (-not [IO.Directory]::Exists($OutDir)) { [void][IO.Directory]::CreateDirectory($OutDir) }
$NewExe = $Exe

$Base = $TempRoot + '\tc454g4b6'
$Root = $Base + '\root'
$Root2 = $Base + '\root2'
$StartDir = $Base + '\right'
$CfgKey = "$RegKey\Settings\Configuration"
$SubSet = 'Software\Tandem Commander\Settings'
$CM_LEFTMODE_1 = 2980; $CM_LEFTMODE_2 = 2981; $CM_LEFTMODE_3 = 2982; $CM_RIGHTMODE_1 = 2990; $CM_RIGHTMODE_4 = 2993
$CM_LEFT_NEWTAB = 2861; $CM_LEFT_NEXTTAB = 2867; $CM_LEFT_PREVTAB = 2870
$VK_RIGHT = 0x27
$Opts = New-Object T454+Opts
$Opts.Masks = [string[]]@()
$Opts.StrictUnreadable = $false
$Results = New-Object System.Collections.ArrayList
$swAll = [Diagnostics.Stopwatch]::StartNew()

function Rec([string]$Case, [string]$Verdict, [string]$Facts, [double]$Sec = -1) {
    if ($Sec -ge 0) { $Facts = ("{0} [{1:N1} s]" -f $Facts, $Sec) }
    Row $Case '' $Verdict $Facts
    [void]$Results.Add([pscustomobject]@{ Case = $Case; Verdict = $Verdict; Sec = $Sec })
}
function Reset-Reg {
    & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
    if ($existed) { & cmd.exe /c "reg import `"$backup`" >nul 2>&1" }
    & cmd.exe /c "reg query `"$RegKey\Settings\Configuration`" >nul 2>&1 || (reg query `"$RegKey\0.1\Configuration`" >nul 2>&1 && reg copy `"$RegKey\0.1`" `"$RegKey\Settings`" /s /f >nul 2>&1)"
    Set-Config
    foreach ($v in @(@('Use Recycle Bin', 0), @('Tree Remember Expansion', 1), @('Panel Tabs', 1), @('Hide Hidden and System Files and Directories', 1),
            @('Save History', 1), @('Save Configuration On Exit', 1), @('Check For New Version', 0))) { & reg.exe add "$CfgKey" /v $v[0] /t REG_DWORD /d $v[1] /f | Out-Null }
    & cmd.exe /c "reg delete `"$RegKey\Settings\Left Panel`" /f >nul 2>&1"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Right Panel`" /f >nul 2>&1"
}
function Make-Fixture {
    if ([IO.Directory]::Exists($LP + $Base)) { [IO.Directory]::Delete($LP + $Base, $true) }
    foreach ($x in @('a\b', 'a2')) { NewDir ($Root + '\' + $x) }
    WriteFile ($Root + '\a\b\x.txt') 'x'; WriteFile ($Root + '\z.txt') 'z'
    NewDir ($Root2 + '\r2a\r2b'); NewDir ($StartDir + '\rr\rr2')
}
# starts 'exe' (no path arguments when -NoPaths): main window up, the boxes before it answered and recorded
function Start-X([string]$exe, [switch]$NoPaths, [System.Collections.ArrayList]$Boxes) {
    $a = @('-t', 'T454B6')
    if (-not $NoPaths) { $a += @('-l', ('"{0}"' -f $Root), '-r', ('"{0}"' -f $StartDir), '-p', '1') }
    $p = Start-Process -FilePath $exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) {
        foreach ($h in @(Get-Tops $p.Id)) {
            if ([Drv098f]::Cls($h) -eq $MainClass -or -not [Drv098f]::IsWindowVisible($h)) { continue }
            $t = WinDesc $h
            if ($t -match "^\[#32770 ''\]\s*$") { continue }
            Start-Sleep -Milliseconds 300
            [void]$Boxes.Add('before the main window: ' + $t)
            $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
            if ($b) { Click $b } else { Close-Win $h }
            Start-Sleep -Milliseconds 400
        }
        Start-Sleep -Milliseconds 100
    }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw "the program did not show its main window ($exe)" }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    [void][Drv098f]::Send((Get-Main $p.Id), 0, 0, 0, 20000)
    Start-Sleep -Milliseconds 2500
    foreach ($h in @(Get-Tops $p.Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and [Drv098f]::IsWindowVisible($_) })) {
        $t = WinDesc $h
        if ($t -match "^\[#32770 ''\]\s*$") { continue }
        [void]$Boxes.Add($t)
        $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
        if ($b) { Click $b } else { Close-Win $h }
        Start-Sleep -Milliseconds 400
    }
    return $p.Id
}
function Stop-X([int]$Id) {
    if (-not (Test-Alive $Id)) { return 'gone before the exit (' + (ExitCodeOf $Id) + ')' }
    [void][Drv098f]::PostMessageW((Get-Main $Id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $extra = @()
    while ($sw.Elapsed.TotalSeconds -lt 30 -and (Test-Alive $Id)) {
        foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowVisible($_) })) {
            $t = WinDesc $h; if ($t -match "^\[#32770 ''\]\s*$") { continue }
            $extra += $t; $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1; if ($b) { Click $b }
        }
        Start-Sleep -Milliseconds 200
    }
    if (Test-Alive $Id) { Kill-Mine $Id; return 'did not exit in 30 s' }
    $ec = ExitCodeOf $Id
    if ($extra.Count) { return "exit $ec; at exit: " + ($extra -join ' || ') }
    if ($ec -ne '0x00000000') { return "exit $ec" }
    return ''
}
# every value below Left Panel / Right Panel (with the tabs), as "key\name=kind:value"
function Snap {
    $h = [ordered]@{}
    foreach ($side in @('Left Panel', 'Right Panel')) {
        $k = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($SubSet + '\' + $side)
        if (-not $k) { continue }
        $stack = New-Object System.Collections.Stack
        $stack.Push(@($side, $k))
        while ($stack.Count) {
            $e = $stack.Pop(); $name = $e[0]; $key = $e[1]
            foreach ($v in $key.GetValueNames()) {
                $val = $key.GetValue($v, $null, [Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames)
                if ($val -is [string]) { $val = ($val -replace [char]0x1F, '^') }
                $h[$name + '\' + $v] = [string]$key.GetValueKind($v) + ':' + [string]$val
            }
            foreach ($s in $key.GetSubKeyNames()) { $stack.Push(@(($name + '\' + $s), $key.OpenSubKey($s))) }
        }
    }
    return $h
}
function Diff-Snap($a, $b) {
    $out = @()
    foreach ($k in $a.Keys) { if (-not $b.Contains($k)) { $out += "deleted $k" } elseif ($a[$k] -cne $b[$k]) { $out += ("changed {0}: {1} -> {2}" -f $k, (Tail $a[$k] 60), (Tail $b[$k] 60)) } }
    foreach ($k in $b.Keys) { if (-not $a.Contains($k)) { $out += ("added {0} = {1}" -f $k, (Tail $b[$k] 60)) } }
    return $out
}
function Expand([int]$Id, [string]$name) {
    $d = Tl-Dump $Id; $r = $d.Find($name); if (-not $r) { return $false }
    if (-not $r.E) { [void](Tl-SendOp $Id 2 $r.Index); Tl-SeamKey $Id $VK_RIGHT 0; $null = Tl-Settle $Id 2 }
    return $true
}
function Tab-Of([int]$Id, [int]$want) {
    for ($k = 0; $k -lt 6; $k++) { $d = Tl-Dump $Id; if ($d.Tab -eq $want) { return $d }; Tl-PostCmd $Id $CM_LEFT_NEXTTAB; $null = Tl-Settle $Id 3 }
    return (Tl-Dump $Id)
}

$backup = Join-Path $env:TEMP 'tc454g4b6_reg_backup.reg'
$existed = Backup-Reg $backup
Tl-Init
if ([IO.File]::Exists($TlRefuse)) { [IO.File]::Delete($TlRefuse) }
$want = { param($c) (($Only -split ',') -contains $c) }
try {
    Out ("Feature 454 G4 B6 (0.4.0 round trip); new {0}; old {1} ({2}); {3}" -f $NewExe, $Old, (Get-Item $Old).VersionInfo.FileVersion, (Get-Date -Format s))
    Make-Fixture
    $before = Reports

    if (& $want 'O1') {
        $sw = [Diagnostics.Stopwatch]::StartNew()
        Reset-Reg
        $bx = New-Object System.Collections.ArrayList
        $id = Start-X $NewExe -Boxes $bx
        Tl-PostCmd $id $CM_LEFTMODE_1; $null = Tl-Settle $id 3
        [void](Expand $id 'a'); [void](Expand $id 'a\b')
        $d = Tl-Dump $id; [void](Tl-FocusRow $id $d 'a\b\x.txt'); $null = Tl-Settle $id 1
        Tl-PostCmd $id $CM_LEFT_NEWTAB; $null = Tl-Settle $id 3
        Tl-WriteFocus ($Root2 + '|'); Tl-Post $id 7 0; $null = Tl-Settle $id 3
        $d = Tl-Dump $id; if ($d.Tree -ne 1) { Tl-PostCmd $id $CM_LEFTMODE_1; $null = Tl-Settle $id 3 }
        [void](Expand $id 'r2a'); $d = Tl-Dump $id; [void](Tl-FocusRow $id $d 'r2a\r2b'); $null = Tl-Settle $id 1
        $dTab1 = Tl-Dump $id
        Tl-PostCmd $id $CM_LEFT_PREVTAB; $null = Tl-Settle $id 3
        Tl-PostCmd $id $CM_RIGHTMODE_1; $null = Tl-Settle $id 3
        $dTab0 = Tl-Dump $id
        $setup = "tab0 tree {0} path {1} E[{2}] focus {3}; tab1 tree {4} path {5} E[{6}] focus {7}" -f $dTab0.Tree, (Tail $dTab0.Path 20), ((@($dTab0.E) | Sort-Object) -join ','), $dTab0.Focused, $dTab1.Tree, (Tail $dTab1.Path 20), ((@($dTab1.E) | Sort-Object) -join ','), $dTab1.Focused
        $e1 = Stop-X $id
        $s1 = Snap
        # 0.4.0 on this configuration
        $bx2 = New-Object System.Collections.ArrayList
        $okOld = $true; $oldNote = ''
        try {
            $oid = Start-X $Old -NoPaths -Boxes $bx2
            $title = [Drv098f]::Txt((Get-Main $oid))
            Post-Cmd (Get-Main $oid) $CM_LEFTMODE_1; Start-Sleep -Milliseconds 1500
            $alive = Test-Alive $oid
            $resp = $alive -and [Drv098f]::Send((Get-Main $oid), 0, 0, 0, 10000)
            $e2 = Stop-X $oid
            $oldNote = "title '{0}'; alive after Alt+1 {1}; responds {2}; exit '{3}'" -f (Esc $title), $alive, $resp, $e2
            $okOld = $alive -and $resp -and -not $e2 -and $bx2.Count -eq 0
        }
        catch { $okOld = $false; $oldNote = 'START: ' + $_.Exception.Message }
        $s2 = Snap
        $chg = @(Diff-Snap $s1 $s2)
        $treeChg = @($chg | Where-Object { $_ -match '\\Tree( State)?\b|View Type' })
        foreach ($c in $chg) { Out ('   0.4.0: ' + $c) }
        Rec 'B6.O1.old' (V $okOld) ("{0}; boxes {1}; 0.4.0 changed {2} values, of the tree's: [{3}]" -f $oldNote, $(if ($bx2.Count) { $bx2 -join ' || ' } else { 'none' }), $chg.Count, ($treeChg -join ' ; ')) $sw.Elapsed.TotalSeconds
        # this build again
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $bx3 = New-Object System.Collections.ArrayList
        $id = Start-X $NewExe -NoPaths -Boxes $bx3
        $null = Tl-Settle $id 3; Start-Sleep -Milliseconds 800; $null = Tl-Settle $id 2
        $r0 = Tab-Of $id 0
        $v0 = @([T454]::Check($r0, $Opts) | Where-Object { $_ -notmatch '^(MEMCOUNT|ELISTFAIL)' })
        $ok0 = $r0.Tree -eq 1 -and (PEq $r0.Path $Root) -and ((@($r0.E) | Sort-Object) -join ',') -ceq 'a,a\b' -and (SEq $r0.Focused 'a\b\x.txt') -and $v0.Count -eq 0
        Rec 'B6.O1.back.tab0' (V $ok0) ("set up: {0}; back: tree {1} path {2} E[{3}] focus {4}; boxes {5}{6}" -f $setup, $r0.Tree, (Tail $r0.Path 20), ((@($r0.E) | Sort-Object) -join ','), $r0.Focused, $(if ($bx3.Count) { $bx3 -join ' || ' } else { 'none' }), $(if ($v0.Count) { '; ' + ($v0 -join '; ') } else { '' })) $sw.Elapsed.TotalSeconds
        $r1 = Tab-Of $id 1
        $ok1 = $r1.Tab -eq 1 -and $r1.Tree -eq 1 -and (PEq $r1.Path $Root2) -and ((@($r1.E) | Sort-Object) -join ',') -ceq 'r2a' -and (SEq $r1.Focused 'r2a\r2b')
        Rec 'B6.O1.back.tab1' (V $ok1) ("tab {0}: tree {1} view {2} path {3} E[{4}] focus {5} (0.4.0 rewrote the tab list: {6})" -f $r1.Tab, $r1.Tree, $r1.Tmpl, (Tail $r1.Path 20), ((@($r1.E) | Sort-Object) -join ','), $r1.Focused, (@($chg | Where-Object { $_ -match 'Tabs' }) -join ' ; '))
        $e3 = Stop-X $id
        if ($e3) { Out "   exit of the new build: $e3" }
    }

    if (& $want 'O2') {
        $sw = [Diagnostics.Stopwatch]::StartNew()
        Reset-Reg
        $bx = New-Object System.Collections.ArrayList
        $oid = Start-X $Old -Boxes $bx
        Post-Cmd (Get-Main $oid) $CM_LEFTMODE_2; Start-Sleep -Milliseconds 800
        Post-Cmd (Get-Main $oid) $CM_LEFT_NEWTAB; Start-Sleep -Milliseconds 800
        Post-Cmd (Get-Main $oid) $CM_RIGHTMODE_4; Start-Sleep -Milliseconds 800
        $e = Stop-X $oid
        $s3 = Snap
        $bx2 = New-Object System.Collections.ArrayList
        $id = Start-X $NewExe -NoPaths -Boxes $bx2
        $null = Tl-Settle $id 3
        $d = Tl-Dump $id
        $tabs = $d.Tabs
        $e2 = Stop-X $id
        $s4 = Snap
        $chg = @(Diff-Snap $s3 $s4)
        $notAdded = @($chg | Where-Object { $_ -notmatch '^added ' })
        $added = @($chg | Where-Object { $_ -match '^added ' })
        $okAdd = @($added | Where-Object { $_ -notmatch '\\Tree = DWord:0$' }).Count -eq 0
        $ok = $d.Tree -eq 0 -and $d.Tmpl -eq 1 -and $tabs -eq 2 -and $bx.Count -eq 0 -and $bx2.Count -eq 0 -and -not $e -and -not $e2 -and $notAdded.Count -eq 0 -and $okAdd
        Rec 'B6.O2.new-on-old' (V $ok) ("0.4.0 exit '{0}' boxes {1}; this build: tree {2} view {3} tabs {4} boxes {5} exit '{6}'; values changed (not added): [{7}]; added: [{8}]" -f $e, $bx.Count, $d.Tree, $d.Tmpl, $tabs, $(if ($bx2.Count) { $bx2 -join ' || ' } else { '0' }), $e2, ($notAdded -join ' ; '), ($added -join ' ; ')) $sw.Elapsed.TotalSeconds
        $bx3 = New-Object System.Collections.ArrayList
        $oid = Start-X $Old -NoPaths -Boxes $bx3
        $e3 = Stop-X $oid
        $s5 = Snap
        Rec 'B6.O2.old-again' (V ($bx3.Count -eq 0 -and -not $e3)) ("0.4.0 again: boxes {0}, exit '{1}'; values it changed: [{2}]" -f $(if ($bx3.Count) { $bx3 -join ' || ' } else { '0' }), $e3, ((@(Diff-Snap $s4 $s5)) -join ' ; '))
    }

    if (& $want 'O3') {
        foreach ($variant in @(@('O3', $CM_LEFTMODE_2, 1), @('O3b', $CM_LEFTMODE_3, 2))) {
            $sw = [Diagnostics.Stopwatch]::StartNew()
            Reset-Reg
            $bx = New-Object System.Collections.ArrayList
            $id = Start-X $NewExe -Boxes $bx
            Tl-PostCmd $id $CM_LEFTMODE_1; $null = Tl-Settle $id 3
            [void](Expand $id 'a')
            $e = Stop-X $id
            $oid = Start-X $Old -NoPaths -Boxes $bx
            Post-Cmd (Get-Main $oid) $variant[1]; Start-Sleep -Milliseconds 1000
            $e2 = Stop-X $oid
            $s = Snap
            $id = Start-X $NewExe -NoPaths -Boxes $bx
            $null = Tl-Settle $id 3
            $d = Tl-Dump $id
            $e3 = Stop-X $id
            $note = "0.4.0 chose template {0}; stored View Type {1} Tree {2}; this build shows tree {3} view {4}" -f $variant[2], $s['Left Panel\View Type'], $s['Left Panel\Tree'], $d.Tree, $d.Tmpl
            if ($variant[0] -eq 'O3') { Rec 'B6.O3' (V ($d.Tree -eq 0 -and $d.Tmpl -eq 1 -and $bx.Count -eq 0)) $note $sw.Elapsed.TotalSeconds }
            else { Rec 'B6.O3b' 'INFO' ($note + ' (the stored pair cannot tell an explicit Detailed in 0.4.0 from Tree kept)') $sw.Elapsed.TotalSeconds }
        }
    }

    if (& $want 'NEG') {
        $a = [ordered]@{ 'Left Panel\Tree' = 'DWord:1'; 'Left Panel\View Type' = 'DWord:2' }
        $b = [ordered]@{ 'Left Panel\View Type' = 'DWord:1'; 'Left Panel\X' = 'DWord:0' }
        $dd = @(Diff-Snap $a $b)
        Rec 'B6.NEG' (V ($dd.Count -eq 3)) ("the snapshot comparison finds {0} differences between two different snapshots: {1}" -f $dd.Count, ($dd -join ' ; '))
    }
    $rep = @(Take-Reports $before)
    Rec 'B6.reports' (V ($rep.Count -eq 0)) ("new crash reports: {0}" -f $rep.Count)
}
catch { [void]$Results.Add([pscustomobject]@{ Case = 'ERROR'; Verdict = 'FAIL'; Sec = -1 }); Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { try { if ($p -is [int] -and $p -gt 0 -and (Test-Alive $p)) { Stop-Process -Id $p -Force } } catch { } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Base)) { [IO.Directory]::Delete($LP + $Base, $true) } } catch { Out ('fixture: cannot remove: ' + $_.Exception.Message) }
    $pass = @($Results | Where-Object { $_.Verdict -eq 'PASS' }).Count; $fail = @($Results | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ("SUMMARY: G4 B6 {0} PASS, {1} FAIL, {2:N1} min; registry restored+identical: {3}" -f $pass, $fail, $swAll.Elapsed.TotalMinutes, $restored)
    [IO.File]::WriteAllLines((Join-Path $OutDir 'out_g4compat.txt'), [string[]]$script:Lines, (New-Object Text.UTF8Encoding($false)))
}
