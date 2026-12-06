# Feature 454 test phase G2: localizes the CRT heap growth of the soak (D6).
#
# Runs the soak's cycle (tree454_soak.ps1) split into actions, each set of actions in a fresh program:
#   expand    Alt+Shift+Right on big (the whole subtree, 2,020 rows)
#   qs        quick search 'a' + Esc
#   collapse  Alt+Shift+Left on big
#   root      Set as Root on big + Backspace
#   view      Detailed + Tree (in -View Detailed: Tree + Detailed)
#   tab       a new tab + close it
#   refresh   a posted refresh (Ctrl+R)
#   outside   an outside create + delete of a file in the root (the subtree watch reports it)
#   dumps     three op-10 dumps (the soak's Focus calls dump the panel before every focus)
#   idle      nothing (only the barrier)
# A set is given as 'name=action+action+...'; several sets with ';'. For each set: -Warmup cycles, then
# -Cycles cycles; the CRT normal blocks and bytes (op 10's Q line) at the warm-up's end and at the end,
# growth per cycle printed. With -HeapDump the CRT debug heap (op 13, _CrtMemDumpAllObjectsSince) is
# written at the warm-up's end and at the end (heap_<set>_a.txt / _b.txt) for tree454_heapdiff.py.
# -View Detailed: the program stays in the Detailed view (tree-only actions are skipped) - is the growth
# tree-specific?
#
# MUST run through tools\run_on_hidden_desktop.ps1. Registry backed up and restored + verified. ASCII.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$OutDir = '',
    [string]$Sets = 'all=expand+qs+collapse+root+view+tab+refresh+outside+dumps',
    [int]$Warmup = 30,
    [int]$Cycles = 100,
    [ValidateSet('Tree', 'Detailed')][string]$View = 'Tree',
    [switch]$HeapDump
)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$MyOut = $OutDir
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\454-panel-tree-view\probe\tree454_lib.ps1')
$OutDir = $MyOut
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'tc454h_out' }
if (-not [IO.Directory]::Exists($OutDir)) { [void][IO.Directory]::CreateDirectory($OutDir) }

$Base = $TempRoot + '\tc454h'
$Root = $Base + '\root'
$StartDir = $Base + '\right'
$CfgKey = "$RegKey\Settings\Configuration"
$CM_REFRESH = 740; $CM_TREE = 2970; $CM_DETAILED = 2972; $CM_SETROOT = 2955; $CM_NEWTAB = 2861; $CM_CLOSETAB = 2864
$VK_RIGHT = 0x27; $VK_LEFT = 0x25; $VK_BACK = 0x08; $VK_ESC = 0x1B
$HeapFile = $TlIo + '\heap.txt'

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
    & cmd.exe /c "reg add `"$CfgKey`" /v `"Tree Exclude Masks`" /t REG_SZ /d `"`" /f >nul 2>&1 <nul"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Left Panel`" /f >nul 2>&1"
}
function Focus([int]$id, [string]$name) { $d = Tl-Dump $id; return (Tl-FocusRow $id $d $name) }
function Heap-Dump([int]$id, [string]$file) {
    if ([IO.File]::Exists($HeapFile)) { [IO.File]::Delete($HeapFile) }
    [void](Tl-SendOp $id 13 1 120000)
    if (-not [IO.File]::Exists($HeapFile)) { Out "  heap dump: no file (op 13 missing in this build?)"; return }
    [IO.File]::Copy($HeapFile, $file, $true)
    Out ("  heap dump {0}: {1:N0} bytes" -f $file, (Get-Item -LiteralPath $file).Length)
}
function Do-Action([int]$id, [string]$a, [int]$cycle) {
    $tree = $View -eq 'Tree'
    switch ($a) {
        'expand' { if ($tree) { [void](Focus $id 'big'); Tl-SeamKey $id $VK_RIGHT 5; $null = Tl-Settle $id 1 } }
        'qs' { Tl-Type $id 'a'; $null = Tl-Settle $id 1; Tl-Keys $id $VK_ESC; $null = Tl-Settle $id 1 }
        'collapse' { if ($tree) { [void](Focus $id 'big'); Tl-SeamKey $id $VK_LEFT 5; $null = Tl-Settle $id 1 } }
        'root' {
            if ($tree) { [void](Focus $id 'big'); Tl-PostCmd $id $CM_SETROOT; $null = Tl-Settle $id 2 }
            else { [void](Focus $id 'big'); Tl-Keys $id 0x0D; $null = Tl-Settle $id 2 }
            [void](Tl-SendOp $id 2 0); Tl-Keys $id $VK_BACK; $null = Tl-Settle $id 2
        }
        'view' {
            if ($tree) { Tl-PostCmd $id $CM_DETAILED; $null = Tl-Settle $id 1; Tl-PostCmd $id $CM_TREE; $null = Tl-Settle $id 2 }
            else { Tl-PostCmd $id $CM_TREE; $null = Tl-Settle $id 1; Tl-PostCmd $id $CM_DETAILED; $null = Tl-Settle $id 2 }
        }
        'tab' { Tl-PostCmd $id $CM_NEWTAB; $null = Tl-Settle $id 2; Tl-PostCmd $id $CM_CLOSETAB; $null = Tl-Settle $id 2 }
        'refresh' { Tl-PostCmd $id $CM_REFRESH; $null = Tl-Settle $id 2 }
        'outside' { $f = "$Root\heap$cycle.txt"; WriteFile $f 's'; Start-Sleep -Milliseconds 300; [IO.File]::Delete($LP + $f); Start-Sleep -Milliseconds 300; $null = Tl-Settle $id 2 }
        'dumps' { $null = Tl-Dump $id; $null = Tl-Dump $id; $null = Tl-Dump $id }
        'idle' { $null = Tl-Settle $id 1 }
        default { throw "unknown action $a" }
    }
}

$backup = Join-Path $env:TEMP 'tc454h_reg_backup.reg'
$existed = Backup-Reg $backup
Tl-Init
$env:TC_PROBE_HEAP_DUMP = $HeapFile
if ([IO.File]::Exists($TlRefuse)) { [IO.File]::Delete($TlRefuse) }
$fails = New-Object System.Collections.ArrayList
$results = New-Object System.Collections.ArrayList
$sw = [Diagnostics.Stopwatch]::StartNew()
try {
    Out ("Feature 454 heap growth localization; exe {0}; {1}; view {2}; warm-up {3}, cycles {4}" -f $Exe, (Get-Date -Format s), $View, $Warmup, $Cycles)
    Make-Fixture
    foreach ($set in @($Sets -split ';' | Where-Object { $_ })) {
        $name, $acts = $set -split '=', 2
        $actions = @($acts -split '\+' | Where-Object { $_ })
        Reset-Reg
        $id = Start-Tc $Root
        if ($View -eq 'Tree') { Tl-PostCmd $id $CM_TREE }
        $null = Tl-Settle $id 3
        $t0 = $null; $c0 = $null
        $total = $Warmup + $Cycles
        $series = New-Object System.Collections.ArrayList
        for ($cycle = 1; $cycle -le $total; $cycle++) {
            foreach ($a in $actions) { Do-Action $id $a $cycle }
            $boxes = @(Tl-Boxes $id -Close)
            if ($boxes.Count) { [void]$fails.Add("${name} cycle ${cycle}: box " + ($boxes -join ' || ')) }
            if (-not (Test-Alive $id)) { [void]$fails.Add("${name} cycle ${cycle}: the process ended"); break }
            if ($cycle -eq $Warmup -or $cycle -eq $total -or ($cycle % 10) -eq 0) {
                $d = Tl-Dump $id
                [void]$series.Add(('{0}:{1}/{2}' -f $cycle, $d.CrtCount, $d.CrtBytes))
                if ($cycle -eq $Warmup) { $c0 = $d; if ($HeapDump) { Heap-Dump $id (Join-Path $OutDir "heap_${name}_a.txt") } }
                if ($cycle -eq $total) { if ($HeapDump) { Heap-Dump $id (Join-Path $OutDir "heap_${name}_b.txt") }; $t0 = $d }
            }
        }
        if ($c0 -and $t0) {
            $db = $t0.CrtBytes - $c0.CrtBytes; $dc = $t0.CrtCount - $c0.CrtCount
            $r = [pscustomobject]@{ Set = $name; Actions = ($actions -join '+'); Blocks = $dc; Bytes = $db; PerCycle = [Math]::Round($db / $Cycles, 1) }
            [void]$results.Add($r)
            Out ("SET {0,-10} [{1}] cycles {2}..{3}: CRT blocks {4:+#;-#;0}, bytes {5:+#;-#;0} ({6} B/cycle)" -f $name, $r.Actions, $Warmup, $total, $dc, $db, $r.PerCycle)
            Out ("    series cycle:blocks/bytes {0}" -f ($series -join ' '))
        }
        Stop-Tc $id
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
    Out ("SUMMARY: heap localization {0} sets, {1:N1} min, {2}; registry restored+identical: {3}" -f $results.Count, $sw.Elapsed.TotalMinutes, $(if ($fails.Count) { 'ERRORS' } else { 'DONE' }), $restored)
    [IO.File]::WriteAllLines((Join-Path $OutDir 'out_heap.txt'), [string[]]$script:Lines, (New-Object Text.ASCIIEncoding))
}
