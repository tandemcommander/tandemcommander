# Feature 454 extra test phase: a soak of the panel's Tree view with resource growth limits.
#
# Fixture %TEMP%\tc454s\root: big\ (20 folders x 4 folders x 24 files = 2,020 rows) plus a few items.
# One cycle: Alt+Shift+Right on big (the whole subtree, timed), quick search 'a' + Esc, Alt+Shift+Left,
# Set as Root on big + Backspace, Detailed + Tree, a new tab + close it, a posted refresh; every 10th
# cycle also an outside create + delete (the subtree watch is on). Every 50 cycles the process is
# measured: handles, GDI and USER objects (seam 10's G line), threads, private bytes, CRT normal blocks
# and bytes (Q line), the root memory's count (M line) and the median expand time of the last 50 cycles.
# After -Warmup cycles (100) the growth from that point to the end must stay within: handles 20, GDI 5,
# USER 5, threads 2, CRT blocks 100, CRT bytes 256 KB, private 8 MB, expand median x1.3.
# Every cycle also checks the tree's invariants once it is back at the root (tree454_lib.ps1).
# -Neg: the limits are made impossible (0 growth, x1.0) - the negative control (must FAIL).
#
# MUST run through tools\run_on_hidden_desktop.ps1. Registry backed up and restored + verified. ASCII.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$OutDir = '',
    [double]$Minutes = 25,
    [int]$MaxCycles = 100000,
    [int]$Warmup = 100,
    [int]$Every = 50,
    [switch]$Neg
)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$MyOut = $OutDir
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\454-panel-tree-view\probe\tree454_lib.ps1')
$OutDir = $MyOut
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'tc454s_out' }
if (-not [IO.Directory]::Exists($OutDir)) { [void][IO.Directory]::CreateDirectory($OutDir) }

$Base = $TempRoot + '\tc454s'
$Root = $Base + '\root'
$StartDir = $Base + '\right'
$CfgKey = "$RegKey\Settings\Configuration"
$CM_REFRESH = 740; $CM_TREE = 2970; $CM_DETAILED = 2972; $CM_SETROOT = 2955; $CM_NEWTAB = 2861; $CM_CLOSETAB = 2864
$VK_RIGHT = 0x27; $VK_LEFT = 0x25; $VK_BACK = 0x08; $VK_ESC = 0x1B
$Limits = [ordered]@{ Handles = 20; Gdi = 5; User = 5; Threads = 2; CrtBlocks = 100; CrtBytes = 262144; PrivateBytes = 8388608; ExpandRatio = 1.3 }
if ($Neg) { foreach ($k in @($Limits.Keys)) { $Limits[$k] = 0 }; $Limits.ExpandRatio = 0.5 }
$Opts = New-Object T454+Opts
$Opts.Masks = [string[]]@()
$Opts.CheckListing = $true

function Make-Fixture {
    if ([IO.Directory]::Exists($LP + $Base)) { [IO.Directory]::Delete($LP + $Base, $true) }
    NewDir $StartDir; NewDir $Root
    for ($i = 0; $i -lt 20; $i++) {
        for ($j = 0; $j -lt 4; $j++) {
            $dir = "{0}\big\a{1:D2}\b{2}" -f $Root, $i, $j
            NewDir $dir
            for ($k = 0; $k -lt 24; $k++) { WriteFile ("{0}\f{1:D2}.txt" -f $dir, $k) 'x' }
        }
    }
    NewDir ($Root + '\alpha'); NewDir ($Root + '\beta'); WriteFile ($Root + '\abc.txt') 'a'; WriteFile ($Root + '\zed.txt') 'z'
}
function Reset-Reg {
    & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
    if ($existed) { & cmd.exe /c "reg import `"$backup`" >nul 2>&1" }
    & cmd.exe /c "reg query `"$RegKey\Settings\Configuration`" >nul 2>&1 || (reg query `"$RegKey\0.1\Configuration`" >nul 2>&1 && reg copy `"$RegKey\0.1`" `"$RegKey\Settings`" /s /f >nul 2>&1)"
    Set-Config
    foreach ($v in @(@('Quick Search Filter', 1), @('Quick Search Enter Alt', 0), @('Use Recycle Bin', 0), @('Hide Hidden and System Files and Directories', 1),
            @('Tree Remember Expansion', 1), @('Tree Show Excluded', 0), @('Save History', 1), @('Panel Tabs', 1), @('Tree Expand Limit', 100000))) {
        & reg.exe add "$CfgKey" /v $v[0] /t REG_DWORD /d $v[1] /f | Out-Null
    }
    # (an empty argument is dropped by PowerShell 5.1: reg.exe would then ask before overwriting and hang)
    & cmd.exe /c "reg add `"$CfgKey`" /v `"Tree Exclude Masks`" /t REG_SZ /d `"`" /f >nul 2>&1 <nul"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Left Panel`" /f >nul 2>&1"
}
function Focus([int]$id, [string]$name) { $d = Tl-Dump $id; return (Tl-FocusRow $id $d $name) }
function Median([double[]]$a) { if (-not $a -or $a.Count -eq 0) { return 0 }; $s = @($a | Sort-Object); $n = $s.Count; if ($n % 2) { return $s[($n - 1) / 2] }; return ($s[$n / 2 - 1] + $s[$n / 2]) / 2 }

$backup = Join-Path $env:TEMP 'tc454s_reg_backup.reg'
$existed = Backup-Reg $backup
Tl-Init
if ([IO.File]::Exists($TlRefuse)) { [IO.File]::Delete($TlRefuse) } # the subtree watch is on
$csv = Join-Path $OutDir 'soak.csv'
$fails = New-Object System.Collections.ArrayList
$samples = New-Object System.Collections.ArrayList
$expMs = New-Object System.Collections.ArrayList
$sw = [Diagnostics.Stopwatch]::StartNew()
$cycle = 0
try {
    Out ("Feature 454 soak; exe {0}; {1}; {2} min{3}" -f $Exe, (Get-Date -Format s), $Minutes, $(if ($Neg) { '; NEGATIVE CONTROL (impossible limits)' } else { '' }))
    Reset-Reg
    Make-Fixture
    $id = Start-Tc $Root
    Tl-PostCmd $id $CM_TREE
    $null = Tl-Settle $id 3
    [IO.File]::WriteAllText($csv, "cycle,seconds,handles,gdi,user,threads,private_bytes,crt_blocks,crt_bytes,memory_roots,expand_median_ms,rows_expanded`r`n")
    $base = Tl-Dump $id
    $baseShape = $base.Shape($false, $false, $false)
    $rowsExpanded = 0
    while ($sw.Elapsed.TotalMinutes -lt $Minutes -and $cycle -lt $MaxCycles) {
        $cycle++
        $err = $null
        # 1 expand all of big (timed)
        if (-not (Focus $id 'big')) { $err = 'no row big' }
        else {
            $t = [Diagnostics.Stopwatch]::StartNew()
            Tl-SeamKey $id $VK_RIGHT 5
            $null = Tl-Settle $id 1
            $t.Stop(); [void]$expMs.Add($t.Elapsed.TotalMilliseconds)
            $d = Tl-Dump $id
            $rowsExpanded = $d.Rows.Count
            if ($d.Rows.Count -lt 2000) { $err = "expand all: $($d.Rows.Count) rows" }
            # 2 quick search 'a' + Esc
            Tl-Type $id 'a'; $null = Tl-Settle $id 1; Tl-Keys $id $VK_ESC; $null = Tl-Settle $id 1
            # 3 collapse all of big
            [void](Focus $id 'big'); Tl-SeamKey $id $VK_LEFT 5; $null = Tl-Settle $id 1
            # 4 Set as Root on big + Backspace
            [void](Focus $id 'big'); Tl-PostCmd $id $CM_SETROOT; $null = Tl-Settle $id 2
            [void](Tl-SendOp $id 2 0); Tl-Keys $id $VK_BACK; $null = Tl-Settle $id 2
            # 5 Detailed + Tree
            Tl-PostCmd $id $CM_DETAILED; $null = Tl-Settle $id 1; Tl-PostCmd $id $CM_TREE; $null = Tl-Settle $id 2
            # 6 a new tab + close it
            Tl-PostCmd $id $CM_NEWTAB; $null = Tl-Settle $id 2; Tl-PostCmd $id $CM_CLOSETAB; $null = Tl-Settle $id 2
            # 7 a posted refresh; every 10th cycle an outside create + delete first
            if ($cycle % 10 -eq 0) {
                $f = "$Root\soak$cycle.txt"; WriteFile $f 's'; Start-Sleep -Milliseconds 300; [IO.File]::Delete($LP + $f); Start-Sleep -Milliseconds 300
            }
            Tl-PostCmd $id $CM_REFRESH; $null = Tl-Settle $id 2
        }
        $boxes = @(Tl-Boxes $id -Close)
        if (-not (Test-Alive $id)) { [void]$fails.Add("cycle ${cycle}: the process ended; " + ($boxes -join ' || ')); break }
        if ($boxes.Count) { $err = (($err, ('box: ' + ($boxes -join ' || '))) | Where-Object { $_ }) -join '; ' }
        $d = Tl-Dump $id
        # back at the root, collapsed big (its expansion is folded by Alt+Shift+Left), the tree as at the start
        if (-not (PEq $d.Path $Root) -or $d.Tree -ne 1) { $err = (($err, ("state: path $(Esc $d.Path) tree $($d.Tree)")) | Where-Object { $_ }) -join '; ' }
        else {
            $v = @([T454]::Check($d, $Opts) | Where-Object { $_ -notmatch '^(CRT|MEMCOUNT)' })
            if ($v.Count) { $err = (($err, ('invariants: ' + ($v -join '; '))) | Where-Object { $_ }) -join '; ' }
        }
        if ($err) {
            [void]$fails.Add("cycle ${cycle}: $err")
            Out ("  cycle {0}: {1}" -f $cycle, $err)
            if ($fails.Count -ge 5) { Out '  five failing cycles: stopped'; break }
            # back to a known state
            Tl-WriteFocus $Root; Tl-Post $id 7 0; $null = Tl-Settle $id 2
            if ((Tl-Dump $id).Tree -ne 1) { Tl-PostCmd $id $CM_TREE; $null = Tl-Settle $id 2 }
        }
        if ($cycle % $Every -eq 0) {
            $p = Get-Process -Id $id
            $p.Refresh()
            $last = @($expMs | Select-Object -Last $Every)
            $s = [pscustomobject]@{ Cycle = $cycle; Sec = [Math]::Round($sw.Elapsed.TotalSeconds, 1); Handles = $d.Handles; Gdi = $d.Gdi; User = $d.User; Threads = $p.Threads.Count
                PrivateBytes = $p.PrivateMemorySize64; CrtBlocks = $d.CrtCount; CrtBytes = $d.CrtBytes; Mem = $d.MemCount; ExpandMed = [Math]::Round((Median ([double[]]$last)), 1); Rows = $rowsExpanded }
            [void]$samples.Add($s)
            [IO.File]::AppendAllText($csv, ([string]::Format([Globalization.CultureInfo]::InvariantCulture, "{0},{1},{2},{3},{4},{5},{6},{7},{8},{9},{10},{11}`r`n", $s.Cycle, $s.Sec, $s.Handles, $s.Gdi, $s.User, $s.Threads, $s.PrivateBytes, $s.CrtBlocks, $s.CrtBytes, $s.Mem, $s.ExpandMed, $s.Rows)))
            Out ("  cycle {0} ({1:N0} s): handles {2}, GDI {3}, USER {4}, threads {5}, private {6:N1} MB, CRT {7} blocks / {8:N0} bytes, memory {9}, expand median {10} ms, rows {11}" -f $s.Cycle, $s.Sec, $s.Handles, $s.Gdi, $s.User, $s.Threads, ($s.PrivateBytes / 1MB), $s.CrtBlocks, $s.CrtBytes, $s.Mem, $s.ExpandMed, $s.Rows)
        }
    }
    Stop-Tc $id
    # the growth after the warm-up
    $w = @($samples | Where-Object { $_.Cycle -ge $Warmup } | Select-Object -First 1)
    $e = @($samples | Select-Object -Last 1)
    if ($w.Count -eq 0 -or $e.Count -eq 0 -or $w[0].Cycle -eq $e[0].Cycle) { [void]$fails.Add("too few cycles for a growth check ($cycle cycles, samples at $(@($samples | ForEach-Object { $_.Cycle }) -join ','))") }
    else {
        $w = $w[0]; $e = $e[0]
        $g = [ordered]@{ Handles = $e.Handles - $w.Handles; Gdi = $e.Gdi - $w.Gdi; User = $e.User - $w.User; Threads = $e.Threads - $w.Threads
            CrtBlocks = $e.CrtBlocks - $w.CrtBlocks; CrtBytes = $e.CrtBytes - $w.CrtBytes; PrivateBytes = $e.PrivateBytes - $w.PrivateBytes }
        $ratio = if ($w.ExpandMed -gt 0) { $e.ExpandMed / $w.ExpandMed } else { 1 }
        Out ("growth cycle {0} -> {1}: handles {2}, GDI {3}, USER {4}, threads {5}, CRT blocks {6}, CRT bytes {7:N0}, private {8:N0} bytes, expand median x{9:N2} ({10} -> {11} ms)" -f $w.Cycle, $e.Cycle, $g.Handles, $g.Gdi, $g.User, $g.Threads, $g.CrtBlocks, $g.CrtBytes, $g.PrivateBytes, $ratio, $w.ExpandMed, $e.ExpandMed)
        foreach ($k in @($g.Keys)) { if ($g[$k] -gt $Limits[$k]) { [void]$fails.Add("growth ${k}: $($g[$k]) > $($Limits[$k])") } }
        if ($ratio -gt $Limits.ExpandRatio) { [void]$fails.Add(("expand median x{0:N2} > x{1}" -f $ratio, $Limits.ExpandRatio)) }
    }
}
catch { [void]$fails.Add('PROBE ERROR: ' + $_.Exception.Message); Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { try { if ($p -is [int] -and $p -gt 0 -and (Test-Alive $p)) { Stop-Process -Id $p -Force } } catch { } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Base)) { [IO.Directory]::Delete($LP + $Base, $true) } } catch { Out ('fixture: cannot remove: ' + $_.Exception.Message) }
    foreach ($f in $fails) { Out ('FAIL: ' + $f) }
    Out ("SUMMARY: soak {0} cycles, {1:N1} min, {2}; CSV {3}; registry restored+identical: {4}" -f $cycle, $sw.Elapsed.TotalMinutes, $(if ($fails.Count) { 'FAIL' } else { 'PASS' }), $csv, $restored)
    [IO.File]::WriteAllLines((Join-Path $OutDir 'out_soak.txt'), [string[]]$script:Lines, (New-Object Text.ASCIIEncoding))
}
