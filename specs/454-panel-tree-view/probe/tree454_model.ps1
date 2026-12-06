# Feature 454 extra test phase: a model-based random walk of the panel's Tree view.
#
# A seeded fixture under %TEMP%\tc454m (case twins in a case-sensitive folder, composed and decomposed
# e-acute, CJK, an emoji, names hidden by the exclusion mask zz_*, hidden items with "Hide hidden" on,
# a junction back to the root and one to a sibling) is walked by weighted random steps: keys, expander
# clicks, refreshes, selections, re-roots, Backspace, views, tabs, quick search, Find's Focus, Change
# Directory, history, outside changes (create, delete, rename, case-only rename, listing denied and
# allowed) and restarts. After every step the panel's machine-readable dump (probe seam 10, read after
# barriers - seam 11) is checked against an independent oracle (FindFirstFileExW of the root and of every
# expanded folder) and against the invariants of a tree (tree454_lib.ps1), plus paired checks (a refresh
# changes nothing, Detailed->Tree / tab away and back / restart restore rows, expansion and focus, quick
# search + Esc restores the rows, Set as Root + Backspace returns).
#
# Modes: det - the subtree watch is refused (TC_PROBE_REFUSE_SUBTREE_WATCH), every outside change is
# followed by a posted refresh; live - the watch is on, the walk polls (12 s) until the rows match the disk.
# Steps are logged as JSONL; a failure prints the seed, the step, the last 30 steps, the dumps and the
# violations, and is shrunk (halves, quarters...; at most -MaxShrink replays). -Replay <file> runs a log.
# -Neg hidden|mask makes the oracle wrong on purpose (negative control: the walk must fail).
#
# MUST run through tools\run_on_hidden_desktop.ps1. The registry key is backed up, reset before every run
# and restored + verified at the end. Pure ASCII.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$OutDir = '',
    [ValidateSet('det', 'live')][string]$Mode = 'det',
    [string]$Seeds = '1',
    [int]$Steps = 400,
    [string]$Replay = '',
    [int]$ReplaySeed = 0,
    [int]$MaxShrink = 30,
    [string]$Neg = '',
    [switch]$StrictKnown,
    [switch]$NoShrink
)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$MyOut = $OutDir # (the library sets its own $OutDir)
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\454-panel-tree-view\probe\tree454_lib.ps1')
$OutDir = $MyOut
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'tc454m_out' }
if (-not [IO.Directory]::Exists($OutDir)) { [void][IO.Directory]::CreateDirectory($OutDir) }

$Base = $TempRoot + '\tc454m'
$Root = $Base + '\root'
$StartDir = $Base + '\right'
$Outside = $Base + '\outside'
$CfgKey = "$RegKey\Settings\Configuration"
$CM_REFRESH = 740; $CM_TREE = 2970; $CM_DETAILED = 2972; $CM_SETROOT = 2955
$CM_NEWTAB = 2861; $CM_CLOSETAB = 2864; $CM_NEXTTAB = 2867; $CM_PREVTAB = 2870
$VK_RIGHT = 0x27; $VK_LEFT = 0x25; $VK_DOWN = 0x28; $VK_RETURN = 0x0D; $VK_BACK = 0x08; $VK_INSERT = 0x2D; $VK_ESC = 0x1B
$Masks = @('zz_*')
$KnownOk = -not $StrictKnown # known defects found by this walk are noted, not failed (-StrictKnown fails them)
$Protected = @('cs', 'jsub', 'lnk', 'sib', 'hid.txt', 'hdir', 'zz_x', 'zz_y.txt')

# ---- names -------------------------------------------------------------------------------------
$EAcute = [string][char]0xE9
$EComb = 'e' + [string][char]0x301
$Cjk = [string][char]0x6587 + [string][char]0x4EF6
$Emoji = [string][char]0xD83D + [string][char]0xDE00
$RCaron = [string][char]0x158
$Words = @('alpha', 'beta', 'gamma', 'delta', 'src', 'lib', 'app', 'docs', 'test', 'util', 'core', 'data', 'misc', 'x1', 'y2', 'readme',
    ('caf' + $EAcute), ('caf' + $EComb), $Cjk, ('img' + $Emoji), ($RCaron + 'eka'), 'Mixed', 'UPPER', 'a.b')
$Exts = @('.txt', '.md', '.cpp', '.h', '')

function Gen-Dir([System.Random]$r, [string]$dir, [int]$depth) {
    $n = if ($depth -eq 0) { 5 + $r.Next(4) } else { $r.Next(7) }
    $used = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    for ($i = 0; $i -lt $n; $i++) {
        $isDir = $depth -lt 4 -and $r.NextDouble() -lt 0.45
        $w = $Words[$r.Next($Words.Count)]
        $name = if ($isDir) { $w } else { $w + $Exts[$r.Next($Exts.Count)] }
        if ($depth -eq 0 -and $Protected -contains $name) { continue }
        if ($name.StartsWith('zz_')) { continue }
        if (-not $used.Add($name)) { continue }
        $p = $dir + '\' + $name
        if ($isDir) { NewDir $p; Gen-Dir $r $p ($depth + 1) } else { [IO.File]::WriteAllText($LP + $p, $name, $Utf8) }
    }
}
function Remove-All {
    foreach ($p in @($script:Denied)) { Tl-Allow $p }
    $script:Denied = New-Object System.Collections.ArrayList
    if ([IO.Directory]::Exists($LP + $Base)) {
        # the links first (icacls /T would follow the one back to the root), then allow everything that
        # may still be denied (a run broken off)
        foreach ($j in @(($Root + '\jsub\loop'), ($Root + '\lnk'))) { if ([IO.Directory]::Exists($LP + $j)) { & cmd.exe /c "rmdir `"$j`" >nul 2>&1" } }
        & cmd.exe /c "icacls `"$Base`" /remove:d *S-1-1-0 /T /C /Q >nul 2>&1"
        try { [IO.Directory]::Delete($LP + $Base, $true) } catch { Out ('fixture: cannot remove: ' + $_.Exception.Message) }
    }
}
function Make-Fixture([int]$seed) {
    Remove-All
    NewDir $Root; NewDir $StartDir; NewDir $Outside; NewDir ($Outside + '\o1'); WriteFile ($Outside + '\o.txt') 'o'
    $r = New-Object System.Random $seed
    Gen-Dir $r $Root 0
    # specials: a case-sensitive folder with twins
    NewDir ($Root + '\cs')
    & fsutil.exe file setCaseSensitiveInfo ($Root + '\cs') enable | Out-Null
    NewDir ($Root + '\cs\Tw'); NewDir ($Root + '\cs\tw'); WriteFile ($Root + '\cs\Tw\a.txt') 'T'; WriteFile ($Root + '\cs\tw\a.txt') 't'
    WriteFile ($Root + '\cs\A.txt') 'A'; WriteFile ($Root + '\cs\a.txt') 'a'
    # masked by zz_*, hidden
    NewDir ($Root + '\zz_x'); WriteFile ($Root + '\zz_x\in.txt') 'z'; WriteFile ($Root + '\zz_y.txt') 'z'
    WriteFile ($Root + '\hid.txt') 'h'; [IO.File]::SetAttributes($LP + $Root + '\hid.txt', [IO.FileAttributes]::Hidden)
    NewDir ($Root + '\hdir'); WriteFile ($Root + '\hdir\h.txt') 'h'
    [IO.File]::SetAttributes($LP + $Root + '\hdir', [IO.FileAttributes]::Directory -bor [IO.FileAttributes]::Hidden)
    # junctions: back to the root (a cycle) and to a sibling
    NewDir ($Root + '\jsub'); WriteFile ($Root + '\jsub\j.txt') 'j'
    & cmd.exe /c "mklink /J `"$Root\jsub\loop`" `"$Root`" >nul 2>&1"
    NewDir ($Root + '\sib'); NewDir ($Root + '\sib\inner'); WriteFile ($Root + '\sib\s1.txt') 's'; WriteFile ($Root + '\sib\inner\s2.txt') 's'
    & cmd.exe /c "mklink /J `"$Root\lnk`" `"$Root\sib`" >nul 2>&1"
    # a composed and a decomposed e-acute side by side
    NewDir ($Root + '\caf' + $EAcute); WriteFile ($Root + '\caf' + $EAcute + '\c1.txt') 'c'
    NewDir ($Root + '\caf' + $EComb); WriteFile ($Root + '\caf' + $EComb + '\c2.txt') 'c'
}

# ---- the disk (for targets of steps) ----------------------------------------------------------------
# entries below 'dir' (not through links), with what keeps them from being shown or listed
function Disk-Walk([string]$dir, [int]$maxDepth = 6) {
    $out = New-Object System.Collections.ArrayList
    $queue = New-Object System.Collections.Queue
    $queue.Enqueue(@($dir, '', $false, 0))
    while ($queue.Count) {
        $q = $queue.Dequeue()
        $err = 0
        $list = [T454]::ListRaw($q[0], [ref]$err)
        if ($null -eq $list) { continue }
        foreach ($e in $list) {
            $rel = if ($q[1]) { $q[1] + '\' + $e.Name } else { $e.Name }
            $hidden = ($e.Attr -band 6) -ne 0
            $masked = $false; foreach ($m in $Masks) { if ([T454]::WildMatch($m, $e.Name)) { $masked = $true } }
            $link = ($e.Attr -band 0x400) -ne 0
            $o = [pscustomobject]@{ Rel = $rel; Abs = ($q[0] + '\' + $e.Name); Dir = $e.Dir; Link = $link; Invisible = ($q[2] -or $hidden -or $masked); Depth = $q[3] }
            [void]$out.Add($o)
            if ($e.Dir -and -not $link -and $q[3] + 1 -lt $maxDepth) { $queue.Enqueue(@($o.Abs, $rel, ($o.Invisible), ($q[3] + 1))) }
        }
    }
    return $out.ToArray()
}
function Under([string]$abs, [string]$dir) { return $abs.Length -gt $dir.Length + 1 -and $abs.StartsWith($dir + '\', [StringComparison]::OrdinalIgnoreCase) }
function Rel-Of([string]$abs, [string]$cur) { if (Under $abs $cur) { return $abs.Substring($cur.Length + 1) }; return $null }
function Is-Denied([string]$abs) { foreach ($p in $script:Denied) { if ((PEq $abs $p) -or (Under $abs $p)) { return $true } }; return $false }
function Is-Protected([string]$abs) {
    $rel = Rel-Of $abs $Root
    if ($null -eq $rel) { return $true }
    $top = $rel.Split('\')[0]
    return ($Protected -contains $top) -or ($top -like 'caf*' -and $rel -notlike '*\*')
}
# can 'rel' (below the panel path 'cur') be reached by the tree's reveal: 'ok' = every folder on the way
# shown, listed, no link; 'hidden' = a hidden or masked one on the way (FR-021: re-rooted there); else
# 'no' (missing, denied, through a link - not checked)
function Reveal-Kind([string]$cur, [string]$rel) {
    if (-not $rel) { return 'no' }
    $parts = $rel.Split('\'); $acc = $cur
    $kind = 'ok'
    for ($i = 0; $i -lt $parts.Count; $i++) {
        $parent = $acc; $acc = $acc + '\' + $parts[$i]
        if (Is-Denied $parent) { return 'no' }
        $err = 0; $list = [T454]::ListRaw($parent, [ref]$err); if ($null -eq $list) { return 'no' }
        $e = $null; foreach ($x in $list) { if ((SEq $x.Name $parts[$i])) { $e = $x } }
        if ($null -eq $e) { return 'no' }
        if (($e.Attr -band 6) -ne 0) { $kind = 'hidden' }
        foreach ($m in $Masks) { if ([T454]::WildMatch($m, $e.Name)) { $kind = 'hidden' } }
        if ($i -lt $parts.Count - 1 -and ((-not $e.Dir) -or ($e.Attr -band 0x400))) { return 'no' }
    }
    if (Is-Denied $acc) { return 'no' }
    return $kind
}
function Revealable([string]$cur, [string]$rel) { return (Reveal-Kind $cur $rel) -eq 'ok' }
function Is-Link([string]$abs) { try { return ([IO.File]::GetAttributes($LP + $abs) -band [IO.FileAttributes]::ReparsePoint) -ne 0 } catch { return $false } }

# ---- one run --------------------------------------------------------------------------------------
$script:Denied = New-Object System.Collections.ArrayList
$backup = Join-Path $env:TEMP 'tc454m_reg_backup.reg'
$existed = $false
function Reset-Reg {
    & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
    if ($existed) { & cmd.exe /c "reg import `"$backup`" >nul 2>&1" }
    & cmd.exe /c "reg query `"$RegKey\Settings\Configuration`" >nul 2>&1 || (reg query `"$RegKey\0.1\Configuration`" >nul 2>&1 && reg copy `"$RegKey\0.1`" `"$RegKey\Settings`" /s /f >nul 2>&1)"
    Set-Config
    foreach ($v in @(@('Quick Search Filter', 1), @('Quick Search Enter Alt', 0), @('Use Recycle Bin', 0), @('Hide Hidden and System Files and Directories', 1),
            @('Tree Remember Expansion', 1), @('Tree Show Excluded', 0), @('Save History', 1), @('Panel Tabs', 1))) {
        & reg.exe add "$CfgKey" /v $v[0] /t REG_DWORD /d $v[1] /f | Out-Null
    }
    & reg.exe add "$CfgKey" /v 'Tree Exclude Masks' /t REG_SZ /d ($Masks -join ';') /f | Out-Null
    # the left panel starts from the program's defaults: no tabs or stored tree of the user or an earlier run
    & cmd.exe /c "reg delete `"$RegKey\Settings\Left Panel`" /f >nul 2>&1"
}

$Opts = New-Object T454+Opts
$Opts.Masks = $Masks
if ($Neg -eq 'hidden') { $Opts.NegHidden = $true }
if ($Neg -eq 'mask') { $Opts.NegMask = $true }
# live: a change of a folder's rights is not a change the watch reports (no FILE_NOTIFY_CHANGE_SECURITY, as in the
# classic panel) - an expanded folder denied outside stays shown until a refresh
if ($Mode -eq 'live') { $Opts.StrictUnreadable = $false }

function Pick($rng, $list) { $a = @($list); if ($a.Count -eq 0) { return $null }; return $a[$rng.Next($a.Count)] }
function Weighted($rng, $table) {
    $sum = 0; foreach ($t in $table) { $sum += $t[1] }
    $x = $rng.Next($sum)
    foreach ($t in $table) { if ($x -lt $t[1]) { return $t[0] }; $x -= $t[1] }
    return $table[0][0]
}
function Toggle-Case([string]$s) {
    $sb = New-Object Text.StringBuilder
    foreach ($c in $s.ToCharArray()) { if ([char]::IsUpper($c)) { [void]$sb.Append([char]::ToLowerInvariant($c)) } elseif ([char]::IsLower($c)) { [void]$sb.Append([char]::ToUpperInvariant($c)) } else { [void]$sb.Append($c) } }
    return $sb.ToString()
}

# generates the next step from the state (dump $d, panel path $cur)
function New-Step($rng, $d, [int]$n) {
    $cur = $d.Path
    $inFixture = (PEq $cur $Root) -or (Under $cur $Root) -or (PEq $cur $Base) -or (PEq $cur $Outside) -or (Under $cur $Outside)
    if ($d.Tree -ne 1) { return [ordered]@{ k = 'tree' } }
    if (-not $inFixture) { return [ordered]@{ k = 'cd'; p = $Root; v = 'home' } }
    if ((-not ((PEq $cur $Root) -or (Under $cur $Root))) -and $rng.NextDouble() -lt 0.3) { return [ordered]@{ k = 'cd'; p = $Root; v = 'home' } }
    $rows = @($d.Rows | Where-Object { -not $_.Up })
    $dirs = @($rows | Where-Object { $_.Dir })
    $table = @(@('right', 12), @('left', 7), @('enter', 4), @('click', 4), @('aclick', 2), @('asr', 4), @('asl', 3), @('refresh', 5), @('insert', 5),
        @('shiftdown', 4), @('setroot', 2), @('setrootback', 3), @('backspace', 4), @('detailedtree', 3), @('tabround', 2), @('tabswitch', 2),
        @('tabclose', 2), @('qf', 5), @('find', 5), @('cd', 6), @('history', 2), @('mk', 5), @('rm', 4), @('mv', 3), @('case', 2), @('deny', 2),
        @('allow', 3), @('restart', 1))
    for ($try = 0; $try -lt 20; $try++) {
        $k = Weighted $rng $table
        switch ($k) {
            { @('right', 'enter', 'click', 'aclick', 'asr', 'setroot', 'setrootback') -contains $_ } {
                $r = Pick $rng $dirs; if (-not $r) { break }
                return [ordered]@{ k = $k; p = ($cur + '\' + $r.Name) }
            }
            { @('left', 'asl', 'insert', 'backspace') -contains $_ } {
                $r = Pick $rng $rows; if (-not $r) { break }
                if ($k -eq 'backspace' -and (PEq $cur $Base) -and -not $r.Name.Contains('\')) { break }
                return [ordered]@{ k = $k; p = ($cur + '\' + $r.Name) }
            }
            'shiftdown' { $r = Pick $rng $rows; if (-not $r) { break }; return [ordered]@{ k = $k; p = ($cur + '\' + $r.Name); i = (1 + $rng.Next(3)) } }
            { @('refresh', 'detailedtree', 'tabround', 'tabswitch', 'history', 'restart') -contains $_ } { return [ordered]@{ k = $k } }
            'tabclose' { if ($d.Tabs -le 1) { break }; return [ordered]@{ k = $k } }
            'qf' {
                $pool = 'abcdeilmprstuxy'
                $t = [string]$pool[$rng.Next($pool.Length)]; if ($rng.NextDouble() -lt 0.4) { $t += [string]$pool[$rng.Next($pool.Length)] }
                return [ordered]@{ k = $k; q = $t }
            }
            'find' {
                $all = @(Disk-Walk $cur 5)
                $files = @($all | Where-Object { -not $_.Dir -and -not $_.Invisible -and $_.Rel.Contains('\') })
                if ($rng.NextDouble() -lt 0.2) {
                    $fd = Pick $rng @($all | Where-Object { $_.Dir -and -not $_.Invisible -and -not $_.Link })
                    if (-not $fd) { break }
                    return [ordered]@{ k = 'find'; p = ($fd.Abs + '\gone' + $n + '.txt'); v = 'missing' }
                }
                $f = Pick $rng $files; if (-not $f) { break }
                return [ordered]@{ k = 'find'; p = $f.Abs; v = 'file' }
            }
            'cd' {
                $x = $rng.NextDouble()
                if ($x -lt 0.12) { return [ordered]@{ k = 'cd'; p = $Outside; v = 'outside' } }
                if ($x -lt 0.2) { return [ordered]@{ k = 'cd'; p = $Root; v = 'home' } }
                if ($x -lt 0.26) { return [ordered]@{ k = 'cd'; p = ($Root + '\hdir'); v = 'hidden' } }
                if ($x -lt 0.32) { return [ordered]@{ k = 'cd'; p = ($Root + '\zz_x'); v = 'masked' } }
                $all = @(Disk-Walk $cur 5)
                $fd = Pick $rng @($all | Where-Object { $_.Dir -and -not $_.Invisible -and -not $_.Link })
                if (-not $fd) { break }
                if ($x -lt 0.45) { return [ordered]@{ k = 'cd'; p = ($fd.Abs + '\missing' + $n); v = 'missing' } }
                if ($x -lt 0.6) { return [ordered]@{ k = 'cd'; p = ($cur + '\' + (Toggle-Case $fd.Rel)); v = 'case' } }
                return [ordered]@{ k = 'cd'; p = $fd.Abs; v = 'inside' }
            }
            { @('mk', 'rm', 'mv', 'case', 'deny') -contains $_ } {
                if (-not ((PEq $cur $Root) -or (Under $cur $Root))) { break }
                $all0 = @(Disk-Walk $Root 6); $all = @($all0 | Where-Object { -not (Is-Protected $_.Abs) -and -not (Is-Denied $_.Abs) })
                if ($k -eq 'mk') {
                    $fd = Pick $rng @(@($all | Where-Object { $_.Dir -and -not $_.Link }) + @([pscustomobject]@{ Abs = $Root }))
                    $nm = 'n' + $n + $(if ($rng.NextDouble() -lt 0.2) { $Cjk } else { '' })
                    $isDir = $rng.NextDouble() -lt 0.35
                    if (-not $isDir) { $nm += '.txt' }
                    return [ordered]@{ k = 'mk'; p = ($fd.Abs + '\' + $nm); i = $(if ($isDir) { 1 } else { 0 }) }
                }
                if ($k -eq 'rm') {
                    $foc = $d.Focused
                    if ($foc -ne '<none>' -and $foc -ne '..' -and $rng.NextDouble() -lt 0.4) {
                        $fa = $cur + '\' + $foc
                        if (-not (Is-Protected $fa) -and -not (Is-Denied $fa) -and ([IO.File]::Exists($LP + $fa) -or [IO.Directory]::Exists($LP + $fa))) { return [ordered]@{ k = 'rm'; p = $fa } }
                    }
                    $e = Pick $rng $all; if (-not $e) { break }
                    return [ordered]@{ k = 'rm'; p = $e.Abs }
                }
                if ($k -eq 'mv') { $e = Pick $rng $all; if (-not $e) { break }; return [ordered]@{ k = 'mv'; p = $e.Abs; q = ('m' + $n + '_' + [IO.Path]::GetFileName($e.Abs)) } }
                if ($k -eq 'case') {
                    $e = Pick $rng @($all | Where-Object { -not (SEq (Toggle-Case ([IO.Path]::GetFileName($_.Abs))) ([IO.Path]::GetFileName($_.Abs))) })
                    if (-not $e) { break }
                    return [ordered]@{ k = 'case'; p = $e.Abs; q = (Toggle-Case ([IO.Path]::GetFileName($e.Abs))) }
                }
                if ($k -eq 'deny') {
                    if ($script:Denied.Count -ge 2) { break }
                    $e = Pick $rng @($all | Where-Object { $_.Dir -and -not $_.Link }); if (-not $e) { break }
                    return [ordered]@{ k = 'deny'; p = $e.Abs }
                }
            }
            'allow' { if ($script:Denied.Count -eq 0) { break }; return [ordered]@{ k = 'allow'; p = (Pick $rng $script:Denied) } }
        }
    }
    return [ordered]@{ k = 'refresh' }
}

# the state after a step: barriers, boxes, the dump, the invariants
function Observe([int]$Id) {
    $ok = Tl-Settle $Id 2
    $boxes = @(Tl-Boxes $Id -Close)
    if ($boxes.Count) { $null = Tl-Settle $Id 2; $boxes += @(Tl-Boxes $Id -Close) }
    if (-not (Test-Alive $Id)) { return [pscustomobject]@{ D = $null; V = @('DIED: the process ended'); Boxes = $boxes } }
    if (-not $ok) { return [pscustomobject]@{ D = $null; V = @('HANG: a barrier was not handled in 30 s'); Boxes = $boxes } }
    $d = Tl-Dump $Id
    $v = @([T454]::Check($d, $Opts))
    return [pscustomobject]@{ D = $d; V = $v; Boxes = $boxes }
}

function Focus-Abs([int]$Id, $d, [string]$abs) {
    $rel = Rel-Of $abs $d.Path
    if ($null -eq $rel) { return $null }
    if (-not (Tl-FocusRow $Id $d $rel)) { return $null }
    return $rel
}

# runs one step; returns the violations of its expectations (besides the invariants checked after it)
function Do-Step([int]$Id, $st, $d) {
    $x = New-Object System.Collections.ArrayList
    $cur = $d.Path
    $script:Skipped = $false
    $script:BoxOk = $false
    switch ($st.k) {
        { @('right', 'left', 'enter', 'insert', 'backspace') -contains $_ } {
            $rel = Focus-Abs $Id $d $st.p
            if ($null -eq $rel) { $script:Skipped = $true; break }
            $row = $d.Find($rel)
            $vk = @{ right = $VK_RIGHT; left = $VK_LEFT; enter = $VK_RETURN; insert = $VK_INSERT; backspace = $VK_BACK }[$st.k]
            if ($st.k -eq 'backspace' -and -not $rel.Contains('\')) { $script:BoxOk = $true } # a parent that cannot be read
            [void](Tl-PostKeys $Id $vk)
            $script:Expect = @{ kind = $st.k; rel = $rel; wasE = $row.E; dir = $row.Dir; cur = $cur }
        }
        { @('click', 'aclick') -contains $_ } {
            $rel = Rel-Of $st.p $cur; if ($null -eq $rel) { $script:Skipped = $true; break }
            $r = Tl-RowOf $d $rel; if ($r -lt 0) { $script:Skipped = $true; break }
            $row = $d.Find($rel)
            $alt = if ($st.k -eq 'aclick') { 4 -shl 16 } else { 0 }
            Tl-Post $Id 3 ($r -bor $alt)
            $script:Expect = @{ kind = $st.k; rel = $rel; wasE = $row.E; dir = $true; cur = $cur; noExp = $row.NoExp }
        }
        { @('asr', 'asl') -contains $_ } {
            $rel = Focus-Abs $Id $d $st.p
            if ($null -eq $rel) { $script:Skipped = $true; break }
            $script:BoxOk = $true # the expansion limit's notice
            Tl-SeamKey $Id $(if ($st.k -eq 'asr') { $VK_RIGHT } else { $VK_LEFT }) 5
            $script:Expect = @{ kind = $st.k; rel = $rel; cur = $cur }
        }
        'refresh' { Tl-PostCmd $Id $CM_REFRESH; $script:Expect = @{ kind = 'refresh' } }
        'shiftdown' {
            $rel = Focus-Abs $Id $d $st.p
            if ($null -eq $rel) { $script:Skipped = $true; break }
            [void](Tl-SendOp $Id 4 0)
            for ($k = 0; $k -lt [int]$st.i; $k++) { Tl-SeamKey $Id $VK_DOWN 1 }
            $script:Expect = @{ kind = 'shiftdown' }
        }
        { @('setroot', 'setrootback') -contains $_ } {
            $rel = Focus-Abs $Id $d $st.p
            if ($null -eq $rel) { $script:Skipped = $true; break }
            $script:BoxOk = $true # an unreadable folder: the classic change reports it
            Tl-PostCmd $Id $CM_SETROOT
            $script:Expect = @{ kind = $st.k; rel = $rel; cur = $cur; abs = $st.p; before = $d }
            if ($st.k -eq 'setrootback') {
                $null = Tl-Settle $Id 3; $null = @(Tl-Boxes $Id -Close)
                $mid = Tl-Dump $Id
                $script:Expect.mid = $mid
                if ((PEq $mid.Path $st.p) -and $mid.Rows.Count -gt 0) {
                    [void](Tl-SendOp $Id 2 0) # the first row ('..')
                    [void](Tl-PostKeys $Id $VK_BACK)
                }
                else { $script:Expect.kind = 'setroot' }
            }
        }
        'detailedtree' {
            $script:Expect = @{ kind = 'detailedtree'; before = $d }
            Tl-PostCmd $Id $CM_DETAILED; $null = Tl-Settle $Id 2
            Tl-PostCmd $Id $CM_TREE; $null = Tl-Settle $Id 2
        }
        'tabround' {
            Tl-PostCmd $Id $CM_NEWTAB; $null = Tl-Settle $Id 2
            $t = Tl-Dump $Id
            $orig = if ($t.Tab -le $d.Tab) { $d.Tab + 1 } else { $d.Tab } # a new tab opened before it moves it
            $script:Expect = @{ kind = 'tabround'; before = $d; tab = $orig }
            for ($k = 0; $k -lt 8; $k++) {
                if ($t.Tab -eq $orig) { break }
                Tl-PostCmd $Id $(if ($t.Tab -gt $orig) { $CM_PREVTAB } else { $CM_NEXTTAB }); $null = Tl-Settle $Id 2
                $t = Tl-Dump $Id
            }
        }
        'tabswitch' { Tl-PostCmd $Id $CM_NEXTTAB; $script:Expect = @{ kind = 'tabswitch' } }
        'tree' { Tl-PostCmd $Id $CM_TREE; $script:Expect = @{ kind = 'tree' } }
        'tabclose' { Tl-PostCmd $Id $CM_CLOSETAB; $script:Expect = @{ kind = 'tabclose' } }
        'history' { $script:BoxOk = $true; Tl-Post $Id 5 2; $script:Expect = @{ kind = 'history' } }
        'qf' {
            $script:Expect = @{ kind = 'qf'; before = $d }
            Tl-Type $Id $st.q
            $null = Tl-Settle $Id 2
            $mid = Tl-Dump $Id
            $mv = @([T454]::Check($mid, $Opts))
            foreach ($m in $mv) { [void]$x.Add('QFDURING: ' + $m) }
            $script:Expect.mid = $mid
            [void](Tl-PostKeys $Id $VK_ESC)
        }
        'find' {
            $parent = Split-Path $st.p -Parent; $leaf = Split-Path $st.p -Leaf
            Tl-WriteFocus ($parent + '|' + $leaf)
            Tl-Post $Id 6 0
            $rel = Rel-Of $st.p $cur
            $frel = if ($st.v -eq 'missing') { Rel-Of $parent $cur } else { $rel }
            $script:BoxOk = $true
            $script:Expect = @{ kind = 'find'; rel = $frel; v = $st.v; cur = $cur; abs = $st.p; ok = ($null -ne $frel) -and (Revealable $cur $frel) }
        }
        'cd' {
            Tl-WriteFocus $st.p
            $rel = Rel-Of $st.p $cur
            $script:BoxOk = @('missing', 'case') -contains $st.v
            $real = $null
            if ($st.v -eq 'case' -and $null -ne $rel) {
                # the listed spelling (the folders on the way do not tell names apart by case)
                $real = ''; $acc = $cur
                foreach ($part in $rel.Split('\')) {
                    $err = 0; $list = [T454]::ListRaw($acc, [ref]$err); $hit = $null
                    if ($null -ne $list) { foreach ($e in $list) { if ((PEq $e.Name $part)) { $hit = $e.Name } } }
                    if ($null -eq $hit) { $real = $null; break }
                    $acc = $acc + '\' + $hit; $real = if ($real) { $real + '\' + $hit } else { $hit }
                }
                if ($real -and ($acc -like '*\cs\*')) { $real = $null } # the case-sensitive folder: another name
            }
            # what must happen: 'reveal' (the root stays, rel focused), 'root' (the path becomes the target),
            # 'stay' (the root stays, rel - the nearest folder of a missing one - focused), '' = not checked
            $want = ''; $okRel = $null
            if ($st.v -eq 'case') { if ($real -and (Revealable $cur $real)) { $want = 'reveal'; $okRel = $real } }
            elseif ($st.v -eq 'missing') {
                $pr = Rel-Of (Split-Path $st.p -Parent) $cur
                if ($pr -and (Revealable $cur $pr)) { $want = 'stay'; $okRel = $pr }
            }
            elseif (PEq $st.p $cur) { $want = 'same' }
            elseif ($null -ne $rel) {
                $rk = Reveal-Kind $cur $rel
                if ($rk -eq 'ok') { $want = 'reveal'; $okRel = $rel } elseif ($rk -eq 'hidden') { $want = 'root' }
            }
            elseif (-not (Is-Denied $st.p) -and [IO.Directory]::Exists($LP + $st.p)) { $want = 'root' }
            $script:Expect = @{ kind = 'cd'; v = $st.v; rel = $okRel; cur = $cur; abs = $st.p; want = $want }
            Tl-Post $Id 7 0
        }
        'mk' {
            try { if ([int]$st.i) { NewDir $st.p } else { [IO.File]::WriteAllText($LP + $st.p, 'n', $Utf8) } } catch { $script:Skipped = $true }
            $script:Expect = @{ kind = 'outside' }
        }
        'rm' {
            $foc = $d.Focused
            $script:Expect = @{ kind = 'rm'; before = $d; rel = (Rel-Of $st.p $cur); cur = $cur }
            try {
                if ([IO.Directory]::Exists($LP + $st.p)) { [IO.Directory]::Delete($LP + $st.p, $true) }
                elseif ([IO.File]::Exists($LP + $st.p)) { [IO.File]::Delete($LP + $st.p) }
                else { $script:Skipped = $true }
            }
            catch { $script:Skipped = $true; $script:Expect.kind = 'outside' }
        }
        { @('mv', 'case') -contains $_ } {
            $to = (Split-Path $st.p -Parent) + '\' + $st.q
            try {
                if ([IO.Directory]::Exists($LP + $st.p)) { [IO.Directory]::Move($LP + $st.p, $LP + $to) }
                elseif ([IO.File]::Exists($LP + $st.p)) { [IO.File]::Move($LP + $st.p, $LP + $to) }
                else { $script:Skipped = $true }
            }
            catch { $script:Skipped = $true }
            $script:Expect = @{ kind = 'outside' }
        }
        'deny' { if (-not (Is-Denied $st.p) -and [IO.Directory]::Exists($LP + $st.p)) { Tl-Deny $st.p; [void]$script:Denied.Add($st.p) } else { $script:Skipped = $true }; $script:Expect = @{ kind = 'outside' } }
        'allow' {
            $hit = @($script:Denied | Where-Object { PEq $_ $st.p })
            if ($hit.Count) { Tl-Allow $st.p; $script:Denied.Remove($hit[0]) } else { $script:Skipped = $true }
            $script:Expect = @{ kind = 'outside' }
        }
        'restart' {
            $script:Expect = @{ kind = 'restart'; before = $d }
            Stop-Tc $Id
            $script:Id = Start-Tc $cur
            $t = Tl-Dump $script:Id
            if ($t.Tree -ne 1) { Tl-PostCmd $script:Id $CM_TREE; $null = Tl-Settle $script:Id 3 }
        }
    }
    # outside changes: det = a posted refresh; live = poll until the rows match the disk
    if (@('outside', 'rm') -contains $script:Expect.kind -and -not $script:Skipped) {
        if ($Mode -eq 'det') { Start-Sleep -Milliseconds 30; Tl-PostCmd $script:Id $CM_REFRESH }
        else { $script:LivePoll = $true }
    }
    return $x.ToArray()
}

# checks the step's own expectation on the state after it
function Check-Expect($e, $d) {
    $x = New-Object System.Collections.ArrayList
    if ($null -eq $e -or $null -eq $d -or $script:Skipped) { return $x.ToArray() }
    $f = $d.Focused
    switch ($e.kind) {
        { @('right', 'click') -contains $_ } {
            if ($e.dir -and -not $e.wasE -and (SEq $d.Path $e.cur)) {
                $abs = $e.cur + '\' + $e.rel
                $err = 0; $list = [T454]::ListRaw($abs, [ref]$err)
                $isLink = Is-Link $abs
                $r = $d.Find($e.rel)
                # the maintainer's report 2026-12-06: a folder with nothing the tree shows has no expander -
                # a click there does nothing; the row must really be empty of shown items (det mode: the
                # folders do not change under the walk)
                if ($e.kind -eq 'click' -and $e.noExp) {
                    if ($Mode -eq 'det' -and $null -ne $list -and -not $isLink) {
                        $shown = @($list | Where-Object { $n = $_.Name; ($_.Attr -band 6) -eq 0 -and @($Masks | Where-Object { [T454]::WildMatch($_, $n) }).Count -eq 0 })
                        if ($shown.Count -gt 0) { [void]$x.Add("NOEXP: the folder $([T454]::Esc($e.rel)) has no expander but holds $($shown.Count) shown item(s), e.g. $([T454]::Esc($shown[0].Name))") }
                    }
                    break
                }
                if ($null -ne $list -and -not $isLink -and $r -and -not $r.E) { [void]$x.Add("EXPAND: $($e.kind) on the readable folder $([T454]::Esc($e.rel)) left it collapsed") }
                if ($null -eq $list -and $r -and -not $r.U) { [void]$x.Add("UNRMARK: $($e.kind) on the unreadable folder $([T454]::Esc($e.rel)) shows no mark") }
            }
        }
        'left' {
            if ((SEq $d.Path $e.cur)) {
                $r = $d.Find($e.rel)
                if ($e.wasE -and $r -and $r.E) { [void]$x.Add("COLLAPSE: Left on the expanded $([T454]::Esc($e.rel)) left it expanded") }
                if (-not $e.wasE -and $e.rel.Contains('\') -and -not (SEq $f ([T454]::Parent($e.rel)))) { [void]$x.Add("LEFTPARENT: Left on $([T454]::Esc($e.rel)) focused $([T454]::Esc($f)), want its parent") }
            }
        }
        'enter' {
            if ((SEq $d.Path $e.cur)) {
                $abs = $e.cur + '\' + $e.rel
                $isLink = Is-Link $abs
                $err = 0; $list = [T454]::ListRaw($abs, [ref]$err)
                $r = $d.Find($e.rel)
                if ($r -and -not $isLink -and ($null -ne $list -or $e.wasE) -and $r.E -eq $e.wasE) { [void]$x.Add("TOGGLE: Enter on $([T454]::Esc($e.rel)) did not toggle it (expanded $($e.wasE))") }
            }
            else { [void]$x.Add("ENTERPATH: Enter on the folder row $([T454]::Esc($e.rel)) changed the path to $([T454]::Esc($d.Path))") }
        }
        'backspace' {
            if ($e.rel.Contains('\')) {
                if (-not (SEq $f ([T454]::Parent($e.rel))) -or -not (SEq $d.Path $e.cur)) { [void]$x.Add("BSPARENT: Backspace on $([T454]::Esc($e.rel)) -> path $([T454]::Esc($d.Path)) focus $([T454]::Esc($f))") }
            }
            elseif ((PEq $d.Path (Split-Path $e.cur -Parent))) {
                $leaf = Split-Path $e.cur -Leaf
                $r = $d.Find($leaf)
                $hiddenOld = $false
                try { $hiddenOld = ([IO.File]::GetAttributes($LP + $e.cur) -band 6) -ne 0 } catch { }
                foreach ($m in $Masks) { if ([T454]::WildMatch($m, $leaf)) { $hiddenOld = $true } }
                # (a link as the old root comes back collapsed: FR-015 wins over FR-020 - noted, finding L1)
                $linkOld = Is-Link $e.cur
                if ($linkOld -and $r -and $r.F -and -not $r.E) { $script:Notes.Add("note step $($script:StepNo): Backspace up from the link root $([T454]::Esc($e.cur)): its row focused but collapsed") | Out-Null }
                if (-not $hiddenOld -and (-not $r -or -not $r.F -or (-not $r.E -and -not $linkOld))) { [void]$x.Add("BSUP: Backspace up from $([T454]::Esc($e.cur)): old root row $(if ($r) { $r.Flags } else { 'missing' }), focus $([T454]::Esc($f))") }
            }
        }
        'setroot' {
            if (-not (Is-Denied $e.abs) -and [IO.Directory]::Exists($LP + $e.abs) -and -not (SEq $d.Path $e.abs) -and -not ($e.abs -like '*\jsub\loop')) {
                [void]$x.Add("SETROOT: Set as Root on $([T454]::Esc($e.rel)) -> path $([T454]::Esc($d.Path))")
            }
        }
        'setrootback' {
            # Backspace goes one level up: to the folder's parent, with the folder expanded and focused
            $up = Split-Path $e.abs -Parent; $leaf = Split-Path $e.abs -Leaf
            $r = $d.Find($leaf)
            if (-not (SEq $d.Path $up) -or -not $r -or -not $r.F -or (-not $r.E -and -not (Is-Link $e.abs))) { [void]$x.Add("SETROOTBACK: Set as Root on $([T454]::Esc($e.rel)) + Backspace -> path $([T454]::Esc($d.Path)), row $(if ($r) { $r.Flags } else { 'missing' }), focus $([T454]::Esc($f))") }
            elseif (SEq $up $e.cur) {
                # the rest of the tree as before (the folder's own subtree may follow its remembered root)
                $pre = $e.rel + '\'
                $b = @($e.before.Rows | Where-Object { -not $_.Name.StartsWith($pre, [StringComparison]::Ordinal) -and -not (SEq $_.Name $e.rel) -and -not [T454+Dump]::UnderAny($_.Name, $e.before.X) } | ForEach-Object { $_.Name + $(if ($_.E -and -not $e.before.X.Contains($_.Name)) { '[E]' } else { '' }) }) -join "`n"
                $a = @($d.Rows | Where-Object { -not $_.Name.StartsWith($pre, [StringComparison]::Ordinal) -and -not (SEq $_.Name $e.rel) -and -not [T454+Dump]::UnderAny($_.Name, $e.before.X) } | ForEach-Object { $_.Name + $(if ($_.E -and -not $e.before.X.Contains($_.Name)) { '[E]' } else { '' }) }) -join "`n"
                if (-not (SEq $a $b)) { [void]$x.Add("SETROOTBACK: the rows outside $([T454]::Esc($e.rel)) changed: before [$([T454]::Esc(($b -replace "`n", ',')))] after [$([T454]::Esc(($a -replace "`n", ',')))]") }
                $sb = @($e.before.Rows | Where-Object { $_.Name.StartsWith($pre, [StringComparison]::Ordinal) } | ForEach-Object { $_.Name + $(if ($_.E) { '[E]' } else { '' }) }) -join ','
                $sa = @($d.Rows | Where-Object { $_.Name.StartsWith($pre, [StringComparison]::Ordinal) } | ForEach-Object { $_.Name + $(if ($_.E) { '[E]' } else { '' }) }) -join ','
                if ($e.before.Find($e.rel).E -and -not (SEq $sa $sb)) { $script:Notes.Add("note step $($script:StepNo): Set as Root + Backspace on the expanded $([T454]::Esc($e.rel)): its subtree before [$([T454]::Esc($sb))] after [$([T454]::Esc($sa))]") | Out-Null }
            }
        }
        'refresh' {
            if ($null -ne $script:Prev -and $script:LastWasConsistent) {
                $b = $script:Prev.Shape($true, $true, $true); $a = $d.Shape($true, $true, $true)
                if (-not (SEq $a $b)) {
                    # known K1: only the focus moved to a case twin (reported once per run as a note)
                    $pf = $script:Prev.Focused
                    if ((SEq ($script:Prev.Shape($true, $true, $false)) ($d.Shape($true, $true, $false))) -and (PEq $pf $f) -and -not (SEq $pf $f) -and $KnownOk) {
                        $script:Notes.Add("note step $($script:StepNo): K1 a refresh moved the focus from $([T454]::Esc($pf)) to its case twin $([T454]::Esc($f))") | Out-Null
                    }
                    else { [void]$x.Add('REFRESHDIFF: a refresh without a change on the disk changed the tree: ' + (Diff-Text $b $a)) }
                }
            }
        }
        'detailedtree' {
            $lk = $e.before.X; $wf = -not $e.before.FocusInLinks($lk)
            $b = $e.before.ShapeEx($false, $false, $wf, $lk); $a = $d.ShapeEx($false, $false, $wf, $lk)
            if (-not (SEq $a $b)) { [void]$x.Add('VIEWDIFF: Detailed -> Tree did not restore the tree: ' + (Diff-Text $b $a)) }
        }
        'tabround' {
            $lk = $e.before.X; $wf = -not $e.before.FocusInLinks($lk)
            $b = $e.before.ShapeEx($true, $false, $wf, $lk); $a = $d.ShapeEx($true, $false, $wf, $lk)
            if ($d.Tab -ne $e.tab) { [void]$x.Add("TABDIFF: back at tab $($d.Tab), want $($e.tab)") }
            elseif (-not (SEq $a $b)) { [void]$x.Add('TABDIFF: a new tab and back did not restore the tree: ' + (Diff-Text $b $a)) }
        }
        'restart' {
            $lk = $e.before.X; $wf = -not $e.before.FocusInLinks($lk)
            $b = $e.before.ShapeEx($false, $false, $wf, $lk); $a = $d.ShapeEx($false, $false, $wf, $lk)
            if (-not (SEq $a $b)) { [void]$x.Add('RESTARTDIFF: a restart did not restore the tree: ' + (Diff-Text $b $a)) }
        }
        'qf' {
            $b = $e.before.Shape($false, $false, $false); $a = $d.Shape($false, $false, $false)
            if (-not (SEq $a $b)) { [void]$x.Add('QFDIFF: quick search + Esc did not restore the rows: ' + (Diff-Text $b $a)) }
            if ($d.Qf -ne 0) { [void]$x.Add('QFEND: the filter is still on after Esc') }
        }
        'find' {
            if ($e.ok -and (PEq $d.Path $e.cur)) {
                $want = $e.rel
                if ($want -and -not (SEq $f $want)) { [void]$x.Add("FINDFOCUS: Find's Focus on $([T454]::Esc($e.abs)) focused $([T454]::Esc($f)), want $([T454]::Esc($want))") }
            }
            elseif ($e.ok) { [void]$x.Add("FINDROOT: Find's Focus on $([T454]::Esc($e.abs)) below the root moved the root to $([T454]::Esc($d.Path))") }
        }
        'cd' {
            if ($script:PrevTree -ne 1) { break }
            $what = "Change Directory ($($e.v)) to $([T454]::Esc($e.abs)) from $([T454]::Esc($e.cur)) -> path $([T454]::Esc($d.Path)) focus $([T454]::Esc($f))"
            if ($e.want -eq 'root' -and -not (PEq $d.Path $e.abs)) { [void]$x.Add("CDPATH: $what") }
            if ($e.want -eq 'same' -and -not (PEq $d.Path $e.cur)) { [void]$x.Add("CDSAME: $what") }
            if (($e.want -eq 'reveal' -or $e.want -eq 'stay') -and (-not (SEq $d.Path $e.cur) -or -not (SEq $f $e.rel))) { [void]$x.Add("CDREVEAL: $what, want $([T454]::Esc($e.rel))") }
        }
        'rm' {
            # FR-038: the focused row removed (or a folder above it): the focus goes to the next sibling of
            # the removed row, else the one before it, else its parent
            $b = $e.before; $foc = $b.Focused
            if ($null -ne $e.rel -and (SEq $d.Path $e.cur) -and $foc -ne '<none>' -and ((SEq $foc $e.rel) -or $foc.StartsWith($e.rel + '\', [StringComparison]::Ordinal))) {
                $p = [T454]::Parent($e.rel)
                $sibs = @($b.Rows | Where-Object { -not $_.Up -and (SEq ([T454]::Parent($_.Name)) $p) } | ForEach-Object { $_.Name })
                $i = [array]::IndexOf($sibs, $e.rel)
                $want = $null
                for ($k = $i + 1; $k -lt $sibs.Count -and -not $want; $k++) { if ($d.Find($sibs[$k])) { $want = $sibs[$k] } }
                for ($k = $i - 1; $k -ge 0 -and -not $want; $k--) { if ($d.Find($sibs[$k])) { $want = $sibs[$k] } }
                if (-not $want -and $p) { $want = $p }
                if ($want -and -not (SEq $f $want)) { [void]$x.Add("FOCUSGONE: $([T454]::Esc($e.rel)) removed with the focus on $([T454]::Esc($foc)): focus $([T454]::Esc($f)), want $([T454]::Esc($want))") }
            }
        }
    }
    return $x.ToArray()
}

function Diff-Text([string]$b, [string]$a) {
    $bl = $b -split "`n"; $al = $a -split "`n"
    $out = @()
    $max = [Math]::Max($bl.Count, $al.Count)
    for ($i = 0; $i -lt $max -and $out.Count -lt 6; $i++) {
        $x = if ($i -lt $bl.Count) { $bl[$i] } else { '<end>' }; $y = if ($i -lt $al.Count) { $al[$i] } else { '<end>' }
        if (-not (SEq $x $y)) { $out += ("#{0}: before '{1}' after '{2}'" -f $i, $x, $y) }
    }
    return ($out -join '; ')
}

# runs a walk; $given = the steps of a replay (else generated); returns the result
function Run-Walk([int]$seed, [int]$count, $given, [string]$logFile, [switch]$Quiet) {
    Reset-Reg
    Make-Fixture $seed
    if ($Mode -eq 'det') { [IO.File]::WriteAllText($TlRefuse, '1') } elseif ([IO.File]::Exists($TlRefuse)) { [IO.File]::Delete($TlRefuse) }
    $script:Id = Start-Tc $Root
    Tl-PostCmd $script:Id $CM_TREE
    $null = Tl-Settle $script:Id 3
    $rng = New-Object System.Random ($seed * 7919 + 1)
    $res = [pscustomobject]@{ Seed = $seed; Fail = -1; Violations = @(); Steps = (New-Object System.Collections.ArrayList); Before = $null; After = $null; Executed = 0; Skipped = 0; Ms = 0 }
    $script:Notes = New-Object System.Collections.ArrayList
    $o = Observe $script:Id
    $script:Prev = $o.D; $script:LastWasConsistent = $true
    if ($logFile) { [IO.File]::WriteAllText($logFile, '') }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    if ($o.V.Count) { $res.Fail = 0; $res.Violations = $o.V; $res.After = $o.D }
    $total = if ($null -ne $given) { @($given).Count } else { $count }
    for ($n = 1; $n -le $total -and $res.Fail -lt 0; $n++) {
        $script:StepNo = $n
        $d = $script:Prev
        $st = if ($null -ne $given) { $g = @($given)[$n - 1]; $h = [ordered]@{}; foreach ($p in $g.PSObject.Properties) { if (@('n', 'r', 'box') -notcontains $p.Name) { $h[$p.Name] = $p.Value } }; $h } else { New-Step $rng $d $n }
        $script:Expect = $null; $script:LivePoll = $false; $script:PrevTree = if ($d) { $d.Tree } else { 1 }
        $t0 = $sw.ElapsedMilliseconds
        $x = @(Do-Step $script:Id $st $d)
        $o = Observe $script:Id
        if ($script:LivePoll -and $null -ne $o.D) {
            $lsw = [Diagnostics.Stopwatch]::StartNew()
            while ($lsw.Elapsed.TotalSeconds -lt 12 -and @($o.V | Where-Object { $_ -match '^(LIST|EKEYS|STRUCT|KIND)' }).Count) { Start-Sleep -Milliseconds 300; $o = Observe $script:Id; if ($null -eq $o.D) { break } }
            if (@($o.V | Where-Object { $_ -match '^(LIST|EKEYS|STRUCT|KIND)' }).Count) { $o.V = @($o.V | ForEach-Object { 'LIVE(12 s): ' + $_ }) }
        }
        $v = @($x) + @($o.V)
        # the notice of names that differ only by their Unicode spelling (another feature's, shown once per folder)
        $bx = @($o.Boxes | Where-Object { $_ -notmatch 'different Unicode spellings' })
        $fatal = @($bx | Where-Object { $_ -match $FatalRx })
        # a tab whose folder vanished meanwhile (also one spelled through the junction loop, which the
        # model does not resolve): the classic "Error Changing Directory" box is the program's answer -
        # the step is not judged (the tab's state after it is the program's; the next step starts from it)
        $tabGone = $false
        if ($bx.Count -and -not $fatal.Count -and @('tabround', 'tabswitch') -contains $st.k) {
            # the box text comes escaped (\uXXXX for every character outside ASCII, review 25) and is cut in
            # the middle when long ("...(N)...") - a cut path is never taken for gone; only one under the root
            $gone = @($bx | Where-Object {
                    if ($_ -notmatch 'Error Changing Directory.*Path: "([^"]+)"') { return $false }
                    $gp = [regex]::Replace($Matches[1], '\\u([0-9A-Fa-f]{4})', { param($m) [string][char][Convert]::ToInt32($m.Groups[1].Value, 16) })
                    -not ($gp -match '\.\.\.\(\d+\)\.\.\.') -and $gp.StartsWith($Root + '\', [StringComparison]::OrdinalIgnoreCase) -and
                    -not [IO.Directory]::Exists($LP + $gp)
                })
            if ($gone.Count -eq $bx.Count) { $tabGone = $true; $script:Skipped = $true }
        }
        if ($fatal.Count) { $v += ('FATAL: ' + ($fatal -join ' || ')) }
        elseif ($bx.Count -and -not $script:BoxOk -and -not $tabGone) { $v += ('BOX: ' + ($bx -join ' || ')) }
        if ($null -ne $o.D -and -not $tabGone) { $v += @(Check-Expect $script:Expect $o.D) }
        $st['n'] = $n
        $st['r'] = $(if ($script:Skipped) { 'skip' } elseif ($v.Count) { 'FAIL' } else { 'ok' })
        if ($bx.Count) { $st['box'] = (($bx -join ' || ') -replace '\s+', ' ') }
        [void]$res.Steps.Add($st)
        if ($logFile) { [IO.File]::AppendAllText($logFile, (($st | ConvertTo-Json -Compress -Depth 3) + "`n"), $Utf8) }
        if ($script:Skipped) { $res.Skipped++ } else { $res.Executed++ }
        if ($v.Count) { $res.Fail = $n; $res.Violations = $v; $res.Before = $d; $res.After = $o.D; break }
        $script:LastWasConsistent = -not (@('outside', 'rm') -contains $script:Expect.kind) -or $Mode -eq 'det' -or $script:LivePoll
        if ($null -ne $o.D) { $script:Prev = $o.D }
        if (-not $Quiet -and ($n % 50) -eq 0) { Out ("  seed {0}: step {1}, {2:N1} s, rows {3}, path {4}" -f $seed, $n, ($sw.ElapsedMilliseconds / 1000), $o.D.Rows.Count, (Esc $o.D.Path)) }
    }
    $res.Ms = $sw.ElapsedMilliseconds
    Stop-Tc $script:Id
    foreach ($p in @($script:Denied)) { Tl-Allow $p }
    $script:Denied.Clear()
    return $res
}

function Show-Failure($res, [string]$what) {
    Out ("FAIL ({0}) seed {1} step {2}:" -f $what, $res.Seed, $res.Fail)
    foreach ($v in $res.Violations) { Out ('   violation: ' + (Esc $v)) }
    Out '   last steps:'
    $from = [Math]::Max(0, $res.Steps.Count - 30)
    for ($i = $from; $i -lt $res.Steps.Count; $i++) { Out ('     ' + (Esc (($res.Steps[$i] | ConvertTo-Json -Compress -Depth 3)))) }
    foreach ($pair in @(@('before', $res.Before), @('after', $res.After))) {
        if ($null -eq $pair[1]) { continue }
        Out ("   dump {0}: path {1} focus {2} sel {3} qf {4} tab {5}/{6} E [{7}] T [{8}] U [{9}] C [{10}]" -f $pair[0], (Esc $pair[1].Path), (Esc $pair[1].Focused), $pair[1].Sel, $pair[1].Qf, $pair[1].Tab, $pair[1].Tabs,
                (Esc ((@($pair[1].E) | Sort-Object) -join '|')), (Esc ((@($pair[1].T)) -join '|')), (Esc ((@($pair[1].U)) -join '|')), (Esc ((@($pair[1].C)) -join '|')))
        foreach ($r in $pair[1].Rows) { Out ("     {0,3} {1} {2,-4} {3}" -f $r.Index, $(if ($r.Dir) { 'D' } else { 'F' }), $r.Flags, (Esc $r.Name)) }
    }
}

# the failure's id: the violations' first words (a shrunk replay must fail the same way)
function Fail-Id($res) { return (@($res.Violations | ForEach-Object { ($_ -split ':')[0] } | Sort-Object -Unique) -join ',') }

function Shrink($res) {
    $want = Fail-Id $res
    $steps = @($res.Steps | Select-Object -First $res.Fail)
    $runs = 0
    $gran = 2
    $best = $res
    while ($steps.Count -gt 1 -and $runs -lt $MaxShrink) {
        $chunk = [Math]::Ceiling($steps.Count / $gran)
        $reduced = $false
        for ($s = 0; $s -lt $steps.Count -and $runs -lt $MaxShrink; $s += $chunk) {
            $cand = @(); for ($i = 0; $i -lt $steps.Count; $i++) { if ($i -lt $s -or $i -ge $s + $chunk) { $cand += $steps[$i] } }
            if ($cand.Count -eq 0) { continue }
            $runs++
            $json = @($cand | ForEach-Object { [pscustomobject]$_ })
            $r = Run-Walk $res.Seed 0 $json '' -Quiet
            $fid = if ($r.Fail -ge 0) { Fail-Id $r } else { '' }
            Out ("   shrink run {0}: {1} steps -> {2}" -f $runs, $cand.Count, $(if ($r.Fail -ge 0) { "fails at {0} ({1})" -f $r.Fail, $fid } else { 'passes' }))
            if ($r.Fail -ge 0 -and $fid -ne $want) {
                # another failure on the way: kept for a replay of its own
                $other = Join-Path $OutDir ("other_{0}_{1}_run{2}.jsonl" -f $Mode, $res.Seed, $runs)
                [IO.File]::WriteAllText($other, ((@($r.Steps | ForEach-Object { $_ | ConvertTo-Json -Compress -Depth 3 }) -join "`n") + "`n"), $Utf8)
                Out ("     (another failure: {0}; its log {1})" -f (($r.Violations | Select-Object -First 2) -join ' | '), $other)
            }
            if ($r.Fail -ge 0 -and $fid -eq $want) {
                $steps = @($r.Steps | Select-Object -First $r.Fail | ForEach-Object { $h = [ordered]@{}; foreach ($k in $_.Keys) { if ($k -ne 'n' -and $k -ne 'r' -and $k -ne 'box') { $h[$k] = $_[$k] } }; $h })
                $best = $r; $reduced = $true
                $gran = [Math]::Max($gran - 1, 2)
                break
            }
        }
        if (-not $reduced) {
            if ($chunk -le 1) { break }
            $gran = [Math]::Min($gran * 2, $steps.Count)
        }
    }
    return $best
}

$existed = Backup-Reg $backup
Tl-Init
$summary = @()
try {
    Out ("Feature 454 model walk; mode {0}; exe {1}; {2}{3}" -f $Mode, $Exe, (Get-Date -Format s), $(if ($Neg) { "; NEGATIVE CONTROL '$Neg'" } else { '' }))
    if ($Replay) {
        $given = @(Get-Content -LiteralPath $Replay -Encoding UTF8 | Where-Object { $_.Trim() } | ForEach-Object { $_ | ConvertFrom-Json })
        $res = Run-Walk $ReplaySeed 0 $given (Join-Path $OutDir 'replay.jsonl')
        if ($res.Fail -ge 0) { Show-Failure $res 'replay' } else { Out ("replay: {0} steps, no violation" -f $res.Executed) }
        $summary += [pscustomobject]@{ Seed = $ReplaySeed; Steps = $res.Executed; Fail = $res.Fail; Id = $(if ($res.Fail -ge 0) { Fail-Id $res } else { '' }) }
    }
    else {
        foreach ($seed in @($Seeds -split ',' | ForEach-Object { [int]$_ })) {
            $log = Join-Path $OutDir ("walk_{0}_{1}.jsonl" -f $Mode, $seed)
            $res = Run-Walk $seed $Steps $null $log
            Out ("seed {0}: {1} steps executed, {2} skipped, {3:N1} s, {4}" -f $seed, $res.Executed, $res.Skipped, ($res.Ms / 1000), $(if ($res.Fail -ge 0) { 'FAIL at step ' + $res.Fail } else { 'PASS' }))
            foreach ($nt in $script:Notes) { Out ('   ' + $nt) }
            if ($res.Fail -ge 0) {
                Show-Failure $res 'walk'
                if (-not $NoShrink -and $res.Fail -gt 1) {
                    $s = Shrink $res
                    $min = Join-Path $OutDir ("min_{0}_{1}.jsonl" -f $Mode, $seed)
                    [IO.File]::WriteAllText($min, ((@($s.Steps | Select-Object -First $s.Fail | ForEach-Object { $_ | ConvertTo-Json -Compress -Depth 3 }) -join "`n") + "`n"), $Utf8)
                    Show-Failure $s 'shrunk'
                    Out ("   minimal log: {0} ({1} steps); replay: -Replay {0} -ReplaySeed {2} -Mode {3}" -f $min, $s.Fail, $seed, $Mode)
                }
            }
            $summary += [pscustomobject]@{ Seed = $seed; Steps = $res.Executed; Fail = $res.Fail; Id = $(if ($res.Fail -ge 0) { Fail-Id $res } else { '' }) }
        }
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { try { if ($p -is [int] -and $p -gt 0 -and (Test-Alive $p)) { Stop-Process -Id $p -Force } } catch { } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    Remove-All
    foreach ($s in $summary) { Out ("RESULT seed {0}: {1} steps, {2}" -f $s.Seed, $s.Steps, $(if ($s.Fail -ge 0) { 'FAIL at ' + $s.Fail + ' (' + $s.Id + ')' } else { 'PASS' })) }
    Out ("SUMMARY: mode {0}, {1} run(s), {2} failed; registry restored+identical: {3}" -f $Mode, $summary.Count, @($summary | Where-Object { $_.Fail -ge 0 }).Count, $restored)
    [IO.File]::WriteAllLines((Join-Path $OutDir ("out_{0}.txt" -f $Mode)), [string[]]$script:Lines, (New-Object Text.ASCIIEncoding))
}
