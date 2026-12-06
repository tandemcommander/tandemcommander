# Feature 454 test phase G2 (B1): git checkout churn under a tree root.
#
# Fixture %TEMP%\tc454c\repo: a git repository with -Dirs folders x 5 subfolders x -Files files (3,000 by
# default); branch 'one' and branch 'two' differ in about a third of the files (changed, deleted, and new
# files in new folders). The tree is rooted at the repository with several folders expanded, also folders
# whose content the checkout changes.
# For each mode - 'inactive' (the hidden desktop: never the foreground window) and 'active' (probe seam
# 14: the refresh rules take the main window for the foreground one) - `git checkout` alternates between
# the branches for -Seconds, then the panel is left to settle. Measured from the probe seam's P line: the
# refreshes the refresh handler did and the milliseconds they took (the share of the wall time the panel
# spent reading), the time until the rows match the disk after the last checkout, no crash, no box.
# Pass: alive, no box, the rows match the disk (tree454_lib.ps1 oracle) within -SettleSeconds after the
# churn, and the panel read less than -MaxReadShare of the churn's wall time.
# -Neg: the negative control - the oracle is given a mask the panel does not have (every .txt is hidden
# from the oracle), so the final comparison must FAIL.
#
# MUST run through tools\run_on_hidden_desktop.ps1. Registry backed up and restored + verified. ASCII.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$OutDir = '',
    [int]$Dirs = 20,
    [int]$Files = 30,
    [double]$Seconds = 60,
    [double]$SettleSeconds = 60,
    [double]$MaxReadShare = 0.5,
    [string]$Modes = 'inactive,active',
    [switch]$ExpandAll,  # every folder of the repository expanded (about 3,500 rows)
    [switch]$RefreshFocusCheck,  # with -ExpandAll: a refresh right after focusing each top folder keeps the focus
    [switch]$Neg
)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$MyOut = $OutDir
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\454-panel-tree-view\probe\tree454_lib.ps1')
$OutDir = $MyOut
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'tc454c_out' }
if (-not [IO.Directory]::Exists($OutDir)) { [void][IO.Directory]::CreateDirectory($OutDir) }

$Base = $TempRoot + '\tc454c'
$Git = $Base + '\repo'
$StartDir = $Base + '\right'
$CfgKey = "$RegKey\Settings\Configuration"
$CM_TREE = 2970
$VK_RIGHT = 0x27
$Opts = New-Object T454+Opts
$Opts.Masks = [string[]]@()
if ($Neg) { $Opts.Masks = [string[]]@('*.txt') }
$Results = New-Object System.Collections.ArrayList

function G([string[]]$a) {
    $out = & git.exe -C $Git @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git {0}: {1}" -f ($a -join ' '), ($out -join ' ')) }
    return $out
}
function Make-Fixture {
    if ([IO.Directory]::Exists($LP + $Base)) { [IO.Directory]::Delete($LP + $Base, $true) }
    NewDir $StartDir; NewDir $Git
    for ($i = 0; $i -lt $Dirs; $i++) {
        for ($j = 0; $j -lt 5; $j++) {
            $dir = "{0}\d{1:D2}\s{2}" -f $Git, $i, $j
            NewDir $dir
            for ($k = 0; $k -lt $Files; $k++) { WriteFile ("{0}\f{1:D2}.txt" -f $dir, $k) ("one {0} {1} {2}" -f $i, $j, $k) }
        }
    }
    $null = G @('init', '-q', '-b', 'one')
    $null = G @('config', 'user.email', 'probe@example.invalid'); $null = G @('config', 'user.name', 'probe'); $null = G @('config', 'core.autocrlf', 'false')
    $null = G @('add', '-A'); $null = G @('commit', '-q', '-m', 'one')
    $null = G @('checkout', '-q', '-b', 'two')
    for ($i = 0; $i -lt $Dirs; $i++) {
        for ($j = 0; $j -lt 5; $j++) {
            $dir = "{0}\d{1:D2}\s{2}" -f $Git, $i, $j
            for ($k = 0; $k -lt $Files; $k++) {
                $f = "{0}\f{1:D2}.txt" -f $dir, $k
                if ($k % 3 -eq 0) { WriteFile $f ("two {0} {1} {2}" -f $i, $j, $k) }       # changed
                elseif ($k % 10 -eq 1) { [IO.File]::Delete($LP + $f) }                     # deleted
            }
        }
        if ($i % 2 -eq 0) { $nd = "{0}\d{1:D2}\new{1:D2}" -f $Git, $i; NewDir $nd; for ($k = 0; $k -lt $Files; $k++) { WriteFile ("{0}\n{1:D2}.txt" -f $nd, $k) 'new' } }
    }
    $null = G @('add', '-A'); $null = G @('commit', '-q', '-m', 'two')
    $null = G @('checkout', '-q', 'one')
}
function Reset-Reg {
    & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
    if ($existed) { & cmd.exe /c "reg import `"$backup`" >nul 2>&1" }
    & cmd.exe /c "reg query `"$RegKey\Settings\Configuration`" >nul 2>&1 || (reg query `"$RegKey\0.1\Configuration`" >nul 2>&1 && reg copy `"$RegKey\0.1`" `"$RegKey\Settings`" /s /f >nul 2>&1)"
    Set-Config
    foreach ($v in @(@('Use Recycle Bin', 0), @('Tree Remember Expansion', 1), @('Panel Tabs', 1), @('Hide Hidden and System Files and Directories', 1),
            @('Tree Show Excluded', 0), @('Tree Expand Limit', 100000))) { & reg.exe add "$CfgKey" /v $v[0] /t REG_DWORD /d $v[1] /f | Out-Null }
    & cmd.exe /c "reg add `"$CfgKey`" /v `"Tree Exclude Masks`" /t REG_SZ /d `"`" /f >nul 2>&1 <nul"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Left Panel`" /f >nul 2>&1"
}
function Expand([int]$id, [string]$name) {
    $d = Tl-Dump $id; $r = $d.Find($name)
    if ($r -and -not $r.E) { [void](Tl-SendOp $id 2 $r.Index); Tl-SeamKey $id $VK_RIGHT 0; $null = Tl-Settle $id 1 }
}

$backup = Join-Path $env:TEMP 'tc454c_reg_backup.reg'
$existed = Backup-Reg $backup
Tl-Init
if ([IO.File]::Exists($TlRefuse)) { [IO.File]::Delete($TlRefuse) }
$swAll = [Diagnostics.Stopwatch]::StartNew()
try {
    Out ("Feature 454 G2 churn (B1); exe {0}; {1}; {2} folders x 5 x {3} files; churn {4} s per mode{5}" -f $Exe, (Get-Date -Format s), $Dirs, $Files, $Seconds, $(if ($Neg) { '; NEGATIVE CONTROL (the oracle masks *.txt)' } else { '' }))
    $t = [Diagnostics.Stopwatch]::StartNew(); Make-Fixture; Out ("fixture made in {0:N1} s" -f $t.Elapsed.TotalSeconds)
    foreach ($mode in @($Modes -split ',')) {
        Reset-Reg
        $null = G @('checkout', '-q', '-f', 'one')
        $id = Start-Tc $Git
        Tl-PostCmd $id $CM_TREE; $null = Tl-Settle $id 3
        if ($mode -eq 'active') { [void](Tl-SendOp $id 14 1) }
        foreach ($n in @('d00', 'd00\s0', 'd00\s1', 'd02', 'd02\s4', 'd05', 'd05\s2', 'd10', 'd10\s0', 'd10\s3', 'd19', 'd19\s4')) { Expand $id $n }
        if ($ExpandAll) {
            # every folder expanded (Alt+Shift+Right on each top folder): every refresh re-reads them all
            for ($i = 0; $i -lt $Dirs; $i++) {
                $n = 'd{0:D2}' -f $i; $d = Tl-Dump $id; $r = $d.Find($n)
                if ($r) {
                    [void](Tl-SendOp $id 2 $r.Index)
                    $df = Tl-Dump $id
                    Tl-SeamKey $id $VK_RIGHT 5; $null = Tl-Settle $id 1
                    $da = Tl-Dump $id
                    if (-not $da.E.Contains($n)) {
                        Out ("  {0}: Alt+Shift+Right on {1} (row {2}, focus before the key {3}, refreshes {4} -> {5}) did not expand it; rows {6} -> {7}; boxes [{8}]" -f $mode, $n, $r.Index, (Esc $df.Focused), $df.RefreshCount, $da.RefreshCount, $df.Rows.Count, $da.Rows.Count, ((Tl-Boxes $id) -join ' || '))
                    }
                }
            }
            if ($RefreshFocusCheck) {
                # a refresh between focusing a top folder and the next key (the program's own change notice
                # for the root and its subfolders, seam 8): the focus must stay on that folder
                $moved = @()
                for ($k = 0; $k -lt 3; $k++) {
                    for ($i = 0; $i -lt $Dirs; $i++) {
                        $n = 'd{0:D2}' -f $i; $d = Tl-Dump $id; $r = $d.Find($n)
                        if (-not $r) { continue }
                        [void](Tl-SendOp $id 2 $r.Index)
                        if ($k -eq 1) { WriteFile "$Git\d00\s0\touch$i.txt" 't' } # a real change in an expanded folder
                        Tl-WriteFocus "$Git|1"; Tl-Post $id 8 0; $null = Tl-Settle $id 3
                        $d2 = Tl-Dump $id
                        if (-not (SEq $d2.Focused $n)) { $moved += ("{0}->{1} (refreshes {2}->{3}, rows {4}->{5})" -f $n, (Esc $d2.Focused), $d.RefreshCount, $d2.RefreshCount, $d.Rows.Count, $d2.Rows.Count) }
                    }
                }
                Row "B1.focus.$mode" '' (V ($moved.Count -eq 0)) ("a refresh after focusing each top folder (3 x {0}): focus moved {1} times [{2}]" -f $Dirs, $moved.Count, (($moved | Select-Object -First 8) -join '; '))
                [void]$Results.Add([pscustomobject]@{ Case = "B1.focus.$mode"; Verdict = (V ($moved.Count -eq 0)) })
                for ($i = 0; $i -lt $Dirs; $i++) { try { [IO.File]::Delete($LP + "$Git\d00\s0\touch$i.txt") } catch { } }
            }
            $dx = Tl-Dump $id
            Start-Sleep -Milliseconds 3000
            $dy = Tl-Dump $id
            $lostSetup = @($dx.E | Where-Object { -not $dy.E.Contains($_) })
            if ($lostSetup.Count) { Out ("  {0}: lost within 3 s after the expansion (refreshes {1} -> {2}): [{3}]" -f $mode, $dx.RefreshCount, $dy.RefreshCount, ($lostSetup -join ',')) }
        }
        Start-Sleep -Milliseconds 3000
        $d0 = Tl-Dump $id
        $c0 = $d0.RefreshCount; $m0 = $d0.RefreshMs
        if ($ExpandAll) {
            $notE = @($d0.Rows | Where-Object { $_.Dir -and -not $_.Up -and -not $_.E } | ForEach-Object { $_.Name + $(if ($_.U) { '[U]' } else { '' }) + $(if ($_.NoExp) { '[-]' } else { '' }) })
            Out ("  {0}: after the expansion of everything: {1} expanded, {2} folder rows not expanded [{3}]; retry [{4}]; refreshes so far {5}" -f $mode, $d0.E.Count, $notE.Count, ($notE -join ','), ((@($d0.T) | Sort-Object) -join ','), $d0.RefreshCount)
        }
        $boxes = @(); $n = 0; $gitMs = 0
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $branch = 'one'
        while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
            $branch = if ($branch -eq 'one') { 'two' } else { 'one' }
            $g = [Diagnostics.Stopwatch]::StartNew(); $null = G @('checkout', '-q', $branch); $gitMs += $g.ElapsedMilliseconds
            $n++
            $boxes += @(Tl-Boxes $id -Close)
            if (-not (Test-Alive $id)) { break }
        }
        $churnSec = $sw.Elapsed.TotalSeconds
        $d1 = Tl-Dump $id
        $c1 = $d1.RefreshCount; $m1 = $d1.RefreshMs
        # settle: until the rows match the disk
        $ss = [Diagnostics.Stopwatch]::StartNew(); $v = @('not checked')
        while ($ss.Elapsed.TotalSeconds -lt $SettleSeconds -and (Test-Alive $id)) {
            $boxes += @(Tl-Boxes $id -Close)
            $d2 = Tl-Dump $id
            $v = @([T454]::Check($d2, $Opts) | Where-Object { $_ -notmatch '^(CRT|MEMCOUNT)' })
            if ($v.Count -eq 0) { break }
            Start-Sleep -Milliseconds 500
        }
        $settle = $ss.Elapsed.TotalSeconds
        $alive = Test-Alive $id
        $d3 = if ($alive) { Tl-Dump $id } else { $null }
        if ($d3) {
            $lost = @($d0.E | Where-Object { -not $d3.E.Contains($_) } | Sort-Object)
            $gained = @($d3.E | Where-Object { -not $d0.E.Contains($_) } | Sort-Object)
            $branchNow = (G @('rev-parse', '--abbrev-ref', 'HEAD')) -join ''
            Out ("  {0}: branch {1}; expanded before the churn {2}, after {3}; lost [{4}]; gained [{5}]; retry [{6}]; unreadable [{7}]" -f $mode, $branchNow, $d0.E.Count, $d3.E.Count, ($lost -join ','), ($gained -join ','), ((@($d3.T) | Sort-Object) -join ','), ((@($d3.U) | Sort-Object) -join ','))
        }
        $share = if ($churnSec -gt 0) { ($m1 - $m0) / 1000.0 / $churnSec } else { 0 }
        $perRefresh = if ($c1 - $c0 -gt 0) { [Math]::Round(($m1 - $m0) / ($c1 - $c0), 0) } else { 0 }
        $ok = $alive -and $boxes.Count -eq 0 -and $v.Count -eq 0 -and $share -le $MaxReadShare
        Row "B1.$mode" '' (V $ok) ("{0} checkouts in {1:N1} s (git {2:N1} s); refreshes during the churn {3} ({4} ms, {5} ms each), share of the wall time reading {6:P0}; after the churn the rows matched the disk in {7:N1} s ({8}); refreshes after the churn {9}; rows {10}; E {11}; boxes {12} [{13}]; alive {14}" -f $n, $churnSec, ($gitMs / 1000.0), ($c1 - $c0), ($m1 - $m0), $perRefresh, $share, $settle, $(if ($v.Count) { 'NOT: ' + (($v | Select-Object -First 4) -join '; ') } else { 'match' }), $(if ($d3) { $d3.RefreshCount - $c1 } else { '-' }), $(if ($d3) { $d3.Rows.Count } else { '-' }), $(if ($d3) { $d3.E.Count } else { '-' }), $boxes.Count, (($boxes | Select-Object -First 3) -join ' || '), $alive)
        [void]$Results.Add([pscustomobject]@{ Case = "B1.$mode"; Verdict = (V $ok) })
        if ($alive) { End-Row "B1.$mode" $id $null @() } else { Stop-Tc $id }
    }
}
catch { [void]$Results.Add([pscustomobject]@{ Case = 'ERROR'; Verdict = 'FAIL' }); Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { try { if ($p -is [int] -and $p -gt 0 -and (Test-Alive $p)) { Stop-Process -Id $p -Force } } catch { } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Base)) { & cmd.exe /c "attrib -r -h -s `"$Base\*`" /s /d >nul 2>&1"; [IO.Directory]::Delete($LP + $Base, $true) } } catch { Out ('fixture: cannot remove: ' + $_.Exception.Message) }
    $all = @($Results) + @($script:Rows | Where-Object { $_.Step -eq 'END' })
    $pass = @($all | Where-Object { $_.Verdict -eq 'PASS' }).Count; $fail = @($all | Where-Object { $_.Verdict -ne 'PASS' }).Count
    Out ("SUMMARY: churn {0} PASS, {1} not PASS, {2:N1} min; registry restored+identical: {3}" -f $pass, $fail, $swAll.Elapsed.TotalMinutes, $restored)
    [IO.File]::WriteAllLines((Join-Path $OutDir 'out_churn.txt'), [string[]]$script:Lines, (New-Object Text.ASCIIEncoding))
}
