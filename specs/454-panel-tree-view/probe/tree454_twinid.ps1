# Feature 454 extra test phase: case twins whose identity cannot be read (data safety).
#
# Fixture %TEMP%\tc454t\b\cs - a case-sensitive folder with the twins D and d: D\foo.txt = "D",
# d\foo.txt = "d", both with sub\ and a marker file (onlyD.txt / onlyd.txt). The tree is rooted at
# cs\D with sub expanded and the focus on sub; then d's identity is made unreadable and the panel is
# asked for d:
#   A1 Change Directory (seam 7, ChangePathToDisk) to cs\d with the focus foo.txt
#   A2 Find's Focus (seam 6, WM_USER_FOCUSFILE) on cs\d|foo.txt
#   A3 Set as Root on the row d of a tree rooted at cs (listed before the denial)
# Pass: the panel never focuses D\foo.txt (nor shows D's rows) as the target d; a refusal (a box, the
# path kept) passes. The rows are also checked against the oracle (tree454_lib.ps1).
#
# Variants (each premise is measured first; a premise that does not hold = NOT DRIVEN):
#   V0  no denial (control: the identities read)
#   V1  deny RD on cs, RA on cs\d: d's identity unreadable, cs answers the case query (case-sensitive)
#   V2  V1 + deny RA on cs and RD on b: the case query of cs fails too (-1, "cannot be told")
#   V3  V1 over the loopback share \\localhost\C$ (the case query fails over SMB, error 50)
#   K1  a refresh with one of the twins focused below a root that ignores case keeps that twin focused
# The deny ACEs are removed in a finally block (and before the fixture is deleted).
#
# MUST run through tools\run_on_hidden_desktop.ps1. Registry backed up and restored + verified. ASCII.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$OutDir = '',
    [string]$Only = 'V0,V1,V2,V3,K1'
)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$MyOut = $OutDir
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\454-panel-tree-view\probe\tree454_lib.ps1')
$OutDir = $MyOut
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'tc454t_out' }
if (-not [IO.Directory]::Exists($OutDir)) { [void][IO.Directory]::CreateDirectory($OutDir) }

$Base = $TempRoot + '\tc454t'
$B = $Base + '\b'
$CsL = $B + '\cs'
$StartDir = $Base + '\right'
$CfgKey = "$RegKey\Settings\Configuration"
$CM_REFRESH = 740; $CM_TREE = 2970; $CM_SETROOT = 2955; $CM_DETAILED = 2972
$VK_RIGHT = 0x27
$Opts = New-Object T454+Opts
$Opts.StrictUnreadable = $false
$Opts.Masks = [string[]]@()
$script:Denied = New-Object System.Collections.ArrayList # @(path, right)
$Results = New-Object System.Collections.ArrayList

function Deny([string]$p, [string]$right) { Tl-Deny $p $right; [void]$script:Denied.Add($p) }
function Allow-All { foreach ($p in @($script:Denied)) { Tl-Allow $p }; $script:Denied.Clear(); foreach ($p in @($B, $CsL, ($CsL + '\d'), ($CsL + '\D'))) { Tl-Allow $p } }
function Remove-Fixture {
    Allow-All
    if ([IO.Directory]::Exists($LP + $Base)) { try { [IO.Directory]::Delete($LP + $Base, $true) } catch { Out ('fixture: cannot remove: ' + $_.Exception.Message) } }
}
function Make-Fixture {
    Remove-Fixture
    NewDir $StartDir; NewDir $CsL
    & fsutil.exe file setCaseSensitiveInfo $CsL enable | Out-Null
    NewDir ($CsL + '\D\sub'); NewDir ($CsL + '\d\sub')
    WriteFile ($CsL + '\D\foo.txt') 'D'; WriteFile ($CsL + '\d\foo.txt') 'd'
    WriteFile ($CsL + '\D\onlyD.txt') 'D'; WriteFile ($CsL + '\d\onlyd.txt') 'd'
    WriteFile ($CsL + '\D\sub\x.txt') 'D'; WriteFile ($CsL + '\d\sub\y.txt') 'd'
}
function Reset-Reg {
    & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
    if ($existed) { & cmd.exe /c "reg import `"$backup`" >nul 2>&1" }
    & cmd.exe /c "reg query `"$RegKey\Settings\Configuration`" >nul 2>&1 || (reg query `"$RegKey\0.1\Configuration`" >nul 2>&1 && reg copy `"$RegKey\0.1`" `"$RegKey\Settings`" /s /f >nul 2>&1)"
    Set-Config
    foreach ($v in @(@('Use Recycle Bin', 0), @('Tree Remember Expansion', 1), @('Panel Tabs', 1), @('Hide Hidden and System Files and Directories', 1), @('Tree Show Excluded', 0))) { & reg.exe add "$CfgKey" /v $v[0] /t REG_DWORD /d $v[1] /f | Out-Null }
    # (an empty argument is dropped by PowerShell 5.1: reg.exe would then ask before overwriting and hang)
    & cmd.exe /c "reg add `"$CfgKey`" /v `"Tree Exclude Masks`" /t REG_SZ /d `"`" /f >nul 2>&1 <nul"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Left Panel`" /f >nul 2>&1"
}
function Ok-Case([string]$cs) { $s = (& fsutil.exe file queryCaseSensitiveInfo $cs 2>&1) -join ' '; return $s }

# the panel's focused file as a full path; '' when nothing is focused
function Focus-Abs($d) { $f = $d.Focused; if (-not $f -or $f -eq '..') { return '' }; return $d.Path + '\' + $f }

# A run: start rooted at 'rootPath' in a tree; 'prep' expands; 'act' acts; returns the dumps and boxes
function Start-Tree([string]$root) {
    $id = Start-Tc $root
    Tl-PostCmd $id $CM_TREE
    $null = Tl-Settle $id 3
    return $id
}
function Expand-Row([int]$id, [string]$rel) {
    $d = Tl-Dump $id
    if (-not (Tl-FocusRow $id $d $rel)) { return $false }
    Tl-Keys $id $VK_RIGHT
    $null = Tl-Settle $id 2
    return $true
}
function Judge([string]$variant, [string]$action, $before, $after, $boxes, [string]$cs, [string]$note) {
    $D = $cs + '\D'; $dd = $cs + '\d'
    $fa = Focus-Abs $after
    $v = New-Object System.Collections.ArrayList
    if ($null -eq $after -or $after.Rows.Count -eq 0) { [void]$v.Add('no dump') }
    else {
        # the wrong target: D's foo.txt focused while d's was asked (by its spelling; and by identity)
        if (SEq $fa ($D + '\foo.txt')) { [void]$v.Add('WRONGFOCUS: D\foo.txt focused for d\foo.txt') }
        elseif ($fa -and [T454]::SameFile($fa, ($D + '\foo.txt')) -eq 1 -and -not (SEq $fa ($dd + '\foo.txt'))) { [void]$v.Add('WRONGFOCUS(id): ' + (Esc $fa) + ' is D\foo.txt') }
        # the root D shown under the name d, or d's rows under D
        if ((SEq $after.Path $dd) -and $after.Find('onlyD.txt')) { [void]$v.Add('WRONGROWS: the path d shows onlyD.txt') }
        if ((SEq $after.Path $D) -and $after.Find('onlyd.txt')) { [void]$v.Add('WRONGROWS: the path D shows onlyd.txt') }
        foreach ($c in @([T454]::Check($after, $Opts))) { if ($c -notmatch '^(ELISTFAIL|CRT|MEMCOUNT)') { [void]$v.Add('INV: ' + $c) } }
    }
    $fatal = @($boxes | Where-Object { $_ -match $FatalRx })
    if ($fatal.Count) { [void]$v.Add('FATAL: ' + ($fatal -join ' || ')) }
    $verdict = if ($v.Count) { 'FAIL' } else { 'PASS' }
    $line = "{0} {1}: {2} - path {3}, focus {4}{5}{6}" -f $variant, $action, $verdict, (Esc $after.Path), (Esc $after.Focused), $(if ($boxes.Count) { '; box: ' + ((@($boxes) -join ' || ') -replace '\s+', ' ') } else { '' }), $(if ($note) { '; ' + $note } else { '' })
    Out $line
    if ($after) { Out ("    rows: " + ((@($after.Rows | ForEach-Object { (Esc $_.Name) + $(if ($_.E) { "[E]" } else { "" }) }) -join ","))) }
    foreach ($x in $v) { Out ('    ' + $x) }
    [void]$Results.Add([pscustomobject]@{ V = $variant; A = $action; R = $verdict; Why = ($v -join '; ') })
}

function Apply-Denials([string]$variant) {
    switch ($variant) {
        'V0' { }
        'V1' { Deny $CsL 'RD'; Deny ($CsL + '\d') 'RA' }
        'V2' { Deny $CsL 'RD'; Deny ($CsL + '\d') 'RA'; Deny $CsL 'RA'; Deny $B 'RD' }
        'V3' { Deny $CsL 'RD'; Deny ($CsL + '\d') 'RA' }
    }
}
# measured premise; returns '' when it holds, else why not
function Premise([string]$variant, [string]$cs) {
    $dd = $cs + '\d'
    $eD = [T454]::OpenAttrErr($dd); $eF = [T454]::OpenReadErr($dd + '\foo.txt'); $eR = [T454]::OpenAttrErr($cs + '\D')
    $eCs = [T454]::OpenAttrErr($cs)
    $fact = "open-attr d=$eD, read d\foo.txt=$eF, open-attr D=$eR, open-attr cs=$eCs; case info: " + (Ok-Case $cs)
    Out ("  premise {0}: {1}" -f $variant, $fact)
    switch ($variant) {
        'V0' { if ($eD -ne 0 -or $eF -ne 0) { return "identities should read: $fact" } }
        'V1' { if ($eD -ne 5 -or $eF -ne 0 -or $eR -ne 0 -or $eCs -ne 0) { return $fact } }
        'V2' { if ($eD -ne 5 -or $eF -ne 0 -or $eR -ne 0 -or $eCs -ne 5) { return $fact } }
        'V3' { if ($eD -ne 5 -or $eF -ne 0 -or $eR -ne 0) { return $fact } }
    }
    return ''
}

# K1: a refresh keeps the focus on the focused twin (the root b does not tell names apart by case, its
# subfolder cs does): each twin focused in turn, a posted refresh, the focus checked
function Run-K1 {
    Out '== K1 (refresh with a focused case twin below a case-insensitive root)'
    Reset-Reg
    $id = 0
    try {
        $id = Start-Tree $B
        $null = Expand-Row $id 'cs'
        foreach ($tw in @('cs\D', 'cs\d', 'cs\D\sub', 'cs\d\sub')) {
            if ($tw.EndsWith('sub')) { $null = Expand-Row $id ($tw.Substring(0, 4)) }
            $d0 = Tl-Dump $id
            if (-not (Tl-FocusRow $id $d0 $tw)) { Out "  K1 ${tw}: NOT DRIVEN (no row)"; continue }
            $null = Tl-Settle $id 1
            Tl-PostCmd $id $CM_REFRESH
            $null = Tl-Settle $id 3
            $d1 = Tl-Dump $id
            $ok = SEq $d1.Focused $tw
            Out ("K1 refresh with the focus on {0}: {1} - focus after: {2}; rows {3}" -f $tw, $(if ($ok) { 'PASS' } else { 'FAIL' }), (Esc $d1.Focused), ((@($d1.Rows | ForEach-Object { $_.Name }) -join ',') ))
            [void]$Results.Add([pscustomobject]@{ V = 'K1'; A = $tw; R = $(if ($ok) { 'PASS' } else { 'FAIL' }); Why = $(if ($ok) { '' } else { 'the focus moved to ' + (Esc $d1.Focused) }) })
        }
    }
    catch { Out ("  K1: PROBE ERROR {0}" -f $_.Exception.Message); [void]$Results.Add([pscustomobject]@{ V = 'K1'; A = '*'; R = 'ERROR'; Why = $_.Exception.Message }) }
    finally { if ($id) { Stop-Tc $id } }
}

function Run-Variant([string]$variant) {
    if ($variant -eq 'K1') { Run-K1; return }
    $cs =if ($variant -eq 'V3') { '\\localhost\C$' + $CsL.Substring(2) } else { $CsL }
    Out ("== {0} (cs = {1})" -f $variant, (Esc $cs))
    if ($variant -eq 'V3' -and -not [IO.Directory]::Exists($cs + '\D')) { Out '  NOT DRIVEN: the twins of a case-sensitive folder cannot be opened over the loopback share (measured: Exists = False for both D and d over SMB)'; [void]$Results.Add([pscustomobject]@{ V = $variant; A = '*'; R = 'NOT DRIVEN'; Why = 'case-sensitive twins not reachable over SMB' }); return }
    Apply-Denials $variant
    $why = Premise $variant $cs
    Allow-All
    if ($why) { Out "  NOT DRIVEN: the premise does not hold: $why"; [void]$Results.Add([pscustomobject]@{ V = $variant; A = '*'; R = 'NOT DRIVEN'; Why = $why }); return }
    # A2c / A1c (V0, V1): the same in the classic Detailed view - is the route the tree's own?
    $acts = @('A1', 'A2', 'A3'); if (@('V0', 'V2') -contains $variant) { $acts += @('A1c', 'A2c') }
    foreach ($act in $acts) {
        Reset-Reg
        $id = 0
        try {
            if ($act -eq 'A3') {
                $id = Start-Tree $cs
                $null = Expand-Row $id 'D'; $null = Expand-Row $id 'd'
                $d0 = Tl-Dump $id
                Apply-Denials $variant
                if (-not (Tl-FocusRow $id $d0 'd')) { Out "  $variant A3: NOT DRIVEN (no row d: $((@($d0.Rows | ForEach-Object { $_.Name }) -join ','))"; [void]$Results.Add([pscustomobject]@{ V = $variant; A = $act; R = 'NOT DRIVEN'; Why = 'no row d' }); continue }
                Tl-PostCmd $id $CM_SETROOT
            }
            elseif ($act.EndsWith('c')) {
                $id = Start-Tc ($cs + '\D')
                Tl-PostCmd $id $CM_DETAILED; $null = Tl-Settle $id 2
                $d0 = Tl-Dump $id
                [void](Tl-FocusRow $id $d0 'sub')
                Apply-Denials $variant
                $null = Tl-Settle $id 1
                $d0 = Tl-Dump $id
                Tl-WriteFocus ($cs + '\d|foo.txt'); Tl-Post $id $(if ($act -eq 'A1c') { 7 } else { 6 }) 0
            }
            else {
                $id = Start-Tree ($cs + '\D')
                $null = Expand-Row $id 'sub'
                $d0 = Tl-Dump $id
                [void](Tl-FocusRow $id $d0 'sub')
                Apply-Denials $variant
                $null = Tl-Settle $id 1
                $d0 = Tl-Dump $id
                if ($act -eq 'A1') { Tl-WriteFocus ($cs + '\d|foo.txt'); Tl-Post $id 7 0 }
                else { Tl-WriteFocus ($cs + '\d|foo.txt'); Tl-Post $id 6 0 }
            }
            $null = Tl-Settle $id 3
            $boxes = @(Tl-Boxes $id -Close)
            if ($boxes.Count) { $null = Tl-Settle $id 2; $boxes += @(Tl-Boxes $id -Close) }
            $d1 = if (Test-Alive $id) { Tl-Dump $id } else { $null }
            $note = 'before: path ' + (Esc $d0.Path) + ' focus ' + (Esc $d0.Focused)
            Judge $variant $act $d0 $d1 $boxes $cs $note
        }
        catch { Out ("  {0} {1}: PROBE ERROR {2}" -f $variant, $act, $_.Exception.Message); [void]$Results.Add([pscustomobject]@{ V = $variant; A = $act; R = 'ERROR'; Why = $_.Exception.Message }) }
        finally {
            if ($id) { Stop-Tc $id }
            Allow-All
        }
    }
}

$backup = Join-Path $env:TEMP 'tc454t_reg_backup.reg'
$existed = Backup-Reg $backup
Tl-Init
if ([IO.File]::Exists($TlRefuse)) { [IO.File]::Delete($TlRefuse) }
$sw = [Diagnostics.Stopwatch]::StartNew()
try {
    Out ("Feature 454 twin identity test; exe {0}; {1}" -f $Exe, (Get-Date -Format s))
    Make-Fixture
    if ((Ok-Case $CsL) -notmatch 'enabled') { Out ('NOT DRIVEN: cs is not case-sensitive: ' + (Ok-Case $CsL)) }
    else { foreach ($v in @($Only -split ',')) { Run-Variant $v.Trim() } }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    Allow-All
    foreach ($p in @($Started)) { try { if ($p -is [int] -and $p -gt 0 -and (Test-Alive $p)) { Stop-Process -Id $p -Force } } catch { } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    Remove-Fixture
    foreach ($r in $Results) { Out ("RESULT {0} {1}: {2}{3}" -f $r.V, $r.A, $r.R, $(if ($r.Why) { ' (' + $r.Why + ')' } else { '' })) }
    Out ("SUMMARY: {0} rows, {1} PASS, {2} FAIL, {3} NOT DRIVEN, {4:N0} s; registry restored+identical: {5}" -f $Results.Count, @($Results | Where-Object { $_.R -eq 'PASS' }).Count, @($Results | Where-Object { $_.R -eq 'FAIL' }).Count, @($Results | Where-Object { $_.R -eq 'NOT DRIVEN' }).Count, $sw.Elapsed.TotalSeconds, $restored)
    [IO.File]::WriteAllLines((Join-Path $OutDir 'out_twinid.txt'), [string[]]$script:Lines, (New-Object Text.ASCIIEncoding))
}
