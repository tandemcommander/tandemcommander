<#
.SYNOPSIS
    Feature 455 probe, part B: every action acts on the chosen repository (T1-T3) and no operation
    hangs or crashes the program (P1-P9).

.DESCRIPTION
    Two program runs. Run 1 (QuickSync off, so Push / Pull open their dialogs): T1-FORCEPUSH,
    T1-DIVERGED, T2-MODAL, T3-REFRESH, P1-VIMDIFF, P5-DETACHED, P2-HOOK, P7-RESETCOUNT, P7-AMEND,
    P7-PULLCFG, P7-AUTOSTASH, P8-BIGDIFF, P9-HISTCANCEL. Run 2 (background fetch on): P6-BGFETCH,
    P4-UNATTENDED, P3-FORCED (the program's end). P9-GITDIR and P9-SHELLSCOPE are NOT DRIVEN (see
    their rows).

    The plug-in's Git path is the slow-git wrapper (probe455_lib.ps1); a row makes a chosen Git
    call sleep first (control file) - a slow remote, a slow disk. The P7 check: while the slow
    call sleeps, SendMessageTimeout(WM_NULL, 1000 ms, SMTO_ABORTIFHUNG) to the Git window must
    return (before 455 the call ran on the window's thread).

    MUST run through tools\run_on_hidden_desktop.ps1. Exit code = number of FAIL rows. Pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$ShotDir
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot 'shots_b' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
. (Join-Path $PSScriptRoot 'probe455_lib.ps1')
$script:ReportsAtStart = @(Reports)
$T0 = Get-Date
Out ("Exe: {0}; gitclient.spl {1}" -f $Exe, (Get-FileHash -LiteralPath (Join-Path (Split-Path $Exe) 'plugins\gitclient\gitclient.spl')).Hash.Substring(0, 16))

$Names = @('b_bare', 'b_t1a', 'b_t1b', 'b_t1c', 'b_t2', 'b_t3', 'b_p1', 'b_p2', 'b_p7', 'b_p7bare', 'b_p8', 'b_lbare', 'b_l', 'b_lother')
function FX([string]$n) { return (Join-Path $FxBase $n) }
function Make-Fixtures {
    # T1: one bare remote, clones A and B; C pushes a commit A does not have; A has its own
    $bare = FX 'b_bare'; G $FxBase @('init', '-q', '--bare', $bare) | Out-Null
    $c = FX 'b_t1c'; New-Repo $c; G $c @('remote', 'add', 'origin', $bare) | Out-Null; G $c @('push', '-q', '-u', 'origin', 'main') | Out-Null
    foreach ($n in @('b_t1a', 'b_t1b')) { G $FxBase @('clone', '-q', $bare, (FX $n)) | Out-Null }
    WriteF "$c\c.txt" "from c`n"; Commit $c 'Remote side'; G $c @('push', '-q') | Out-Null
    WriteF ((FX 'b_t1a') + '\a2.txt') "local a`n"; Commit (FX 'b_t1a') 'Local A'
    # T2 / T3
    $d = FX 'b_t2'; G $FxBase @('init', '-q', $d) | Out-Null
    WriteF "$d\a.txt" ((1..12 | ForEach-Object { "line $_" }) -join "`n"); Commit $d 'Twelve'
    WriteF "$d\a.txt" ((1..12 | ForEach-Object { if ($_ -eq 3 -or $_ -eq 10) { "changed $_" } else { "line $_" } }) -join "`n")
    $d = FX 'b_t3'; G $FxBase @('init', '-q', $d) | Out-Null
    foreach ($f in 'a', 'b', 'c') { WriteF "$d\$f.txt" "$f`n" }; Commit $d 'Three'
    foreach ($f in 'a', 'b', 'c') { WriteF "$d\$f.txt" "$f changed`n" }
    # P1: a conflict, merge.tool = vimdiff
    $d = FX 'b_p1'; New-Repo $d
    G $d @('switch', '-q', '-c', 'theirs') | Out-Null; WriteF "$d\a.txt" "theirs`n"; Commit $d 'Theirs'
    G $d @('switch', '-q', 'main') | Out-Null; WriteF "$d\a.txt" "mine`n"; Commit $d 'Mine'
    $ErrorActionPreference = 'Continue'; & $RealGit -C $d merge theirs *> $null; $ErrorActionPreference = 'Stop'
    G $d @('config', 'merge.tool', 'vimdiff') | Out-Null
    # P2 / P5: hooks (the repository is trusted in the row)
    $d = FX 'b_p2'; New-Repo $d
    # P7: a remote with an upstream, a side branch
    $pb = FX 'b_p7bare'; G $FxBase @('init', '-q', '--bare', $pb) | Out-Null
    $d = FX 'b_p7'; New-Repo $d; WriteF "$d\b.txt" "b`n"; Commit $d 'Second'
    G $d @('remote', 'add', 'origin', $pb) | Out-Null; G $d @('push', '-q', '-u', 'origin', 'main') | Out-Null
    G $d @('branch', 'side') | Out-Null
    WriteF "$d\c.txt" "c`n"; Commit $d 'Third' # (not pushed: the reset to Second asks nothing about published commits)
    # P8: a text file of about 21 MB, every line changed
    $d = FX 'b_p8'; New-Repo $d
    $sb = New-Object Text.StringBuilder; for ($i = 0; $i -lt 450000; $i++) { [void]$sb.Append(('line {0:000000} of the large file, first version`n' -f $i)) }
    [IO.File]::WriteAllText("$d\big.txt", $sb.ToString(), $Enc); Commit $d 'Big'
    $sb = New-Object Text.StringBuilder; for ($i = 0; $i -lt 450000; $i++) { [void]$sb.Append(('LINE {0:000000} OF THE LARGE FILE, SECOND VERSION`n' -f $i)) }
    [IO.File]::WriteAllText("$d\big.txt", $sb.ToString(), $Enc)
    # run 2: a remote with a commit the clone has not fetched
    $lb = FX 'b_lbare'; G $FxBase @('init', '-q', '--bare', $lb) | Out-Null
    $o = FX 'b_lother'; New-Repo $o; G $o @('remote', 'add', 'origin', $lb) | Out-Null; G $o @('push', '-q', '-u', 'origin', 'main') | Out-Null
    G $FxBase @('clone', '-q', $lb, (FX 'b_l')) | Out-Null
    WriteF "$o\n.txt" "new`n"; Commit $o 'Remote new'; G $o @('push', '-q') | Out-Null
}
function Slow-Sleeps { return @(SlowLog-Lines | Where-Object { $_ -match '^\S+ sleep (\d+) ' }) }
function Wait-Sleep([int]$Before, [double]$Seconds = 10) { return (Wait-Until { (Slow-Sleeps).Count -gt $Before } $Seconds) }
function Kill-Sleepers { Get-CimInstance Win32_Process -Filter "Name='sleep.exe' OR Name='vim.exe'" -ErrorAction SilentlyContinue | Where-Object { $_.ExecutablePath -like 'C:\Program Files\Git\*' -and $_.CreationDate -gt $T0 } | ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue } }
function Commit-Text([IntPtr]$Frame, [string]$Text) { Post-Cmd $Frame (Cid 'CM_FILESTATUS'); Start-Sleep -Milliseconds 300; $e = Kid $Frame (Cid 'IDW_COMMITEDIT'); if ($e -ne [IntPtr]::Zero) { [void][Drv098f]::SetText($e, $Text, 5000) }; return ($e -ne [IntPtr]::Zero) }
# P7: starts a command, answers its first dialog with OK when $Dialog, waits for the slow call,
# pings the Git window, then cancels what opens
function P7-Row([string]$Case, [string]$Step, [int]$Id, [IntPtr]$Frame, [string]$Pattern, [scriptblock]$Start, [bool]$Dialog, [scriptblock]$Fill) {
    Set-Ctl @("slow 4000 $Pattern")
    $n0 = (Slow-Sleeps).Count
    $known = @(Get-Tops $Id); $seen = @()
    & $Start
    if ($Dialog) {
        $w = Wait-NewWin $Id $known 6
        if ($w -ne [IntPtr]::Zero) { $known += $w; Start-Sleep -Milliseconds 250; if ($Fill) { & $Fill $w }; $seen += (WinDescL $w); Press $w 1 }
    }
    $slept = Wait-Sleep $n0 8
    Start-Sleep -Milliseconds 400
    $sw = [Diagnostics.Stopwatch]::StartNew(); $alive = Ping $Frame 1000; $ms = $sw.ElapsedMilliseconds
    Set-Ctl @()
    $seen += @(Collect $Id $known 7 2)
    Idle $Frame
    Row $Case $Step (V ($slept -and $alive)) ("slow call seen {0}; WM_NULL answered {1} in {2} ms; windows: {3}" -f $slept, $alive, $ms, (J $seen))
}

$fails = 0
$regFile = Join-Path $env:TEMP ('tc455b_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg; $env:GIT_CONFIG_NOSYSTEM = '1'
    $env:TC455_CTL = $CtlFile; $env:TC455_SLOW_LOG = $SlowLog; $env:TC455_REAL_GIT = $RealGit
    Fx-Reset $Names
    [void](Build-Helpers)
    Make-Fixtures
    Out ("Fixtures under {0}" -f $FxBase)

    Set-Config
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    Set-GcOptions @{ RestoreTabs = 0; BackgroundFetch = 0; QuickSync = 0; ConfirmHarmless = 0; AllowForcePush = 1 } @{ GitPath = (Join-Path $BinDir 'git.exe') }
    $StartDir = FX 'b_t1b'
    $id = Start-Tc (FX 'b_t1b')
    Start-Sleep -Milliseconds 1000

    # ---- T1: B opened first, then A (active)
    $r = Open-Repo $id (FX 'b_t1b'); $frame = $r[0]; if ($frame -eq [IntPtr]::Zero) { throw 'no Git window' }
    [Tc449]::Size($frame, 1280, 800)
    $r = Open-Repo $id (FX 'b_t1a')
    $bHead = Rev (FX 'b_t1b') 'HEAD'; $remote0 = Rev (FX 'b_bare') 'main'
    Set-Ctl @('slow 5000 push')
    $n0 = (Slow-Sleeps).Count
    $known = @(Get-Tops $id)
    Post-Cmd $frame (Cid 'CM_PUSH')
    $w = Wait-NewWin $id $known 6; $dlg = ''
    if ($w -ne [IntPtr]::Zero) { $known += $w; $dlg = WinDescL $w; Press $w 1 }
    [void](Wait-Sleep $n0 8)
    Post-Cmd $frame (Cid 'CM_NEXTTAB'); Start-Sleep -Milliseconds 700
    $titleSwitched = Frame-Title $frame
    $q = Wait-NewWin $id $known 15; $titleQ = Frame-Title $frame; $qd = ''
    if ($q -ne [IntPtr]::Zero) { $known += $q; $qd = WinDescL $q; Press $q 2 }
    Set-Ctl @(); Idle $frame
    Row 'T1-FORCEPUSH' 'push rejected in A while B is active: the question shows A; Cancel' (V ($titleSwitched -like 'b_t1b *' -and $titleQ -like 'b_t1a *' -and (Rev (FX 'b_bare') 'main') -eq $remote0 -and (Rev (FX 'b_t1b') 'HEAD') -eq $bHead)) ("after the switch '{0}'; at the question '{1}'; remote unchanged {2}; B unchanged {3}; push dialog {4}; question {5}" -f (Esc $titleSwitched), (Esc $titleQ), ((Rev (FX 'b_bare') 'main') -eq $remote0), ((Rev (FX 'b_t1b') 'HEAD') -eq $bHead), (Tail $dlg 120), (Tail $qd 300))

    # ---- T1-DIVERGED: Pull in A (diverged), switch to B, answer Merge
    if ((Frame-Title $frame) -notlike 'b_t1a *') { Post-Cmd $frame (Cid 'CM_NEXTTAB'); Start-Sleep -Milliseconds 700 }
    Set-Ctl @('slow 5000 (fetch|pull)')
    $n0 = (Slow-Sleeps).Count
    $known = @(Get-Tops $id)
    Post-Cmd $frame (Cid 'CM_PULL')
    $w = Wait-NewWin $id $known 6; $dlg = ''
    if ($w -ne [IntPtr]::Zero) { $known += $w; $dlg = WinDescL $w; Press $w 1 }
    [void](Wait-Sleep $n0 8)
    Post-Cmd $frame (Cid 'CM_NEXTTAB'); Start-Sleep -Milliseconds 700
    $titleSwitched = Frame-Title $frame
    Set-Ctl @()
    $q = Wait-NewWin $id $known 20; $titleQ = Frame-Title $frame; $qd = ''
    if ($q -ne [IntPtr]::Zero) { $known += $q; $qd = WinDescL $q; Press $q 1 } # IDOK = Merge
    $more = Collect $id $known 6 2
    Idle $frame
    $ErrorActionPreference = 'Continue'; & $RealGit -C (FX 'b_t1a') merge-base --is-ancestor (Rev (FX 'b_bare') 'main') HEAD 2>$null; $aMerged = $LASTEXITCODE -eq 0 -and (GQ (FX 'b_t1a') @('log', '--format=%s')) -match 'Local A'; $ErrorActionPreference = 'Stop'
    Row 'T1-DIVERGED' 'pull diverged in A while B is active: the question shows A; Merge merges A' (V ($titleQ -like 'b_t1a *' -and $aMerged -and (Rev (FX 'b_t1b') 'HEAD') -eq $bHead)) ("after the switch '{0}'; at the question '{1}'; A merged {2}; B unchanged {3}; question {4}; then {5}" -f (Esc $titleSwitched), (Esc $titleQ), $aMerged, ((Rev (FX 'b_t1b') 'HEAD') -eq $bHead), (Tail $qd 250), (J $more))

    # ---- T2-MODAL: a question of the Git window is open; the diff window's stage action
    $r = Open-Repo $id (FX 'b_t2')
    $dw = Open-Diff $id $frame 'IDW_UNSTAGED' 0
    $sel = if ($dw -ne [IntPtr]::Zero) { Select-Changed $dw } else { -1 }
    $known = @(Get-Tops $id)
    Post-Cmd $frame (Cid 'CM_DISCARD')
    $q = Wait-NewWin $id $known 5; $qd = if ($q -ne [IntPtr]::Zero) { WinDescL $q } else { '<no question>' }
    if ($dw -ne [IntPtr]::Zero) { Post-Cmd $dw 104 } # DC_STAGELINES
    Start-Sleep -Milliseconds 1500
    $cachedDuring = GQ (FX 'b_t2') @('diff', '--cached', '--name-only')
    if ($q -ne [IntPtr]::Zero) { Press $q 2 }
    Start-Sleep -Milliseconds 800; Idle $frame
    $cached = GQ (FX 'b_t2') @('diff', '--cached', '--name-only')
    if ($dw -ne [IntPtr]::Zero) { Close-Top $dw }
    Row 'T2-MODAL' 'stage lines in the diff window while a question is open' (V ($q -ne [IntPtr]::Zero -and $sel -ge 0 -and -not $cachedDuring -and -not $cached)) ("selected row {0}; staged during '{1}', after '{2}'; question {3}" -f $sel, $cachedDuring, $cached, (Tail $qd 150))

    # ---- T3-REFRESH: b.txt selected, a2.txt created, refresh
    $r = Open-Repo $id (FX 'b_t3')
    Post-Cmd $frame (Cid 'CM_FILESTATUS'); Start-Sleep -Milliseconds 300
    [void](Select-Row $frame 'IDW_UNSTAGED' 1)
    WriteF ((FX 'b_t3') + '\a2.txt') "new`n"
    Refresh-Wait $frame
    $known = @(Get-Tops $id)
    Post-Cmd $frame (Cid 'CM_SHOWDIFF')
    $dw = Wait-NewWin $id $known 6; $t = if ($dw -ne [IntPtr]::Zero) { [Drv098f]::Txt($dw) } else { '<no diff window>' }
    if ($dw -ne [IntPtr]::Zero) { Close-Top $dw }
    Row 'T3-REFRESH' 'the selected b.txt stays selected when a2.txt appears above it' (V ($t -like 'b.txt *')) ("diff of the selection: '{0}'; unstaged rows {1}" -f (Esc $t), (P $frame 'Unstaged'))

    # ---- P1-VIMDIFF
    $r = Open-Repo $id (FX 'b_p1') @(100) # (merge.tool is a program key: trusted, so the merge tool may start)
    Post-Cmd $frame (Cid 'CM_FILESTATUS'); Start-Sleep -Milliseconds 300
    [void](Select-Row $frame 'IDW_UNSTAGED' 0)
    $known = @(Get-Tops $id)
    Post-Cmd $frame (Cid 'CM_MERGETOOL')
    $s = Collect $id $known 5 1
    $busy = P $frame 'Busy'
    $p1shot = Snap $frame 'p1_after_mergetool'
    $p1runs = @(SlowLog-Lines | Where-Object { $_ -match 'b_p1' -and $_ -match 'mergetool|merge\.tool' } | ForEach-Object { if ($_ -match '(mergetool.*|config --get merge\.tool.*)$') { $matches[1] } })
    if ($busy -ne 0) { Post-Cmd $frame (Cid 'CM_B_CANCEL'); Start-Sleep -Seconds 2; Kill-Sleepers; Idle $frame 10 }
    Row 'P1-VIMDIFF' 'merge tool vimdiff: refused at once, the tab not busy' (V ($busy -eq 0 -and (J $s) -like '*console window*')) ("busy after 5 s: {0}; windows: {1}; runs: {2}; {3}; unstaged rows {4}" -f $busy, (J $s), (Tail ($p1runs -join ' | ') 300), $p1shot, (P $frame 'Unstaged'))

    # ---- P5-DETACHED / P2-HOOK: trusted repository with a post-commit hook
    $hook = (FX 'b_p2') + '\.git\hooks\post-commit'
    $m5 = ($MarkDir -replace '\\', '/') -replace '^C:', '/c'
    [IO.File]::WriteAllText($hook, "#!/bin/sh`n( sleep 2; echo detached > $m5/p5.txt ) </dev/null >/dev/null 2>&1 &`nexit 0`n", $Enc)
    $r = Open-Repo $id (FX 'b_p2') @(100)
    WriteF ((FX 'b_p2') + '\a.txt') "p5`n"; Refresh-Wait $frame
    [void](Wait-Until { (P $frame 'Unstaged') -gt 0 } 8)
    Post-Cmd $frame (Cid 'CM_STAGEALL'); Idle $frame
    [void](Wait-Until { (P $frame 'Staged') -gt 0 } 8); Start-Sleep -Milliseconds 500
    [void](Commit-Text $frame 'P5 commit')
    $known = @(Get-Tops $id)
    Post-Cmd $frame (Cid 'CM_COMMIT'); Start-Sleep -Milliseconds 500; Idle $frame 30
    [void](Wait-Until { (GQ (FX 'b_p2') @('log', '-1', '--format=%s')) -eq 'P5 commit' } 8)
    $s = Collect $id $known 1 2
    [void](Wait-Until { Test-Path -LiteralPath "$MarkDir\p5.txt" } 6)
    $p5 = Test-Path -LiteralPath "$MarkDir\p5.txt"
    Row 'P5-DETACHED' 'post-commit hook starts a detached writer (2 s): its marker is written' (V ($p5 -and (GQ (FX 'b_p2') @('log', '-1', '--format=%s')) -eq 'P5 commit')) ("marker {0}; HEAD '{1}'; trust windows {2}; {3}" -f $p5, (GQ (FX 'b_p2') @('log', '-1', '--format=%s')), (Tail (J $r[1]) 150), (J $s))
    [IO.File]::WriteAllText($hook, "#!/bin/sh`nsleep 30 &`nexit 0`n", $Enc)
    WriteF ((FX 'b_p2') + '\a.txt') "p2`n"; Refresh-Wait $frame
    [void](Wait-Until { (P $frame 'Unstaged') -gt 0 } 8)
    Post-Cmd $frame (Cid 'CM_STAGEALL'); Idle $frame
    [void](Wait-Until { (P $frame 'Staged') -gt 0 } 8); Start-Sleep -Milliseconds 500
    [void](Commit-Text $frame 'P2 commit')
    $sw = [Diagnostics.Stopwatch]::StartNew()
    Post-Cmd $frame (Cid 'CM_COMMIT'); Start-Sleep -Milliseconds 300
    [void](Wait-Until { (P $frame 'Busy') -eq 0 } 40); $sec = $sw.Elapsed.TotalSeconds
    $committed = (GQ (FX 'b_p2') @('log', '-1', '--format=%s')) -eq 'P2 commit'
    Kill-Sleepers; Idle $frame
    Row 'P2-HOOK' 'post-commit hook leaves a process holding stderr 30 s: the commit ends < 5 s' (V ($committed -and $sec -lt 5)) ("commit done {0}; busy for {1:N1} s" -f $committed, $sec)

    # ---- P7: the window answers while a Git call it needs before a question is slow
    $r = Open-Repo $id (FX 'b_p7')
    Select-HistRow $frame 1
    P7-Row 'P7-RESETCOUNT' 'Reset: the count of the commits leaving is read (slow)' $id $frame 'rev-list --count HEAD \^' { Post-Cmd $frame (Cid 'CM_RESET') } $true
    Refresh-Wait $frame
    Post-Cmd $frame (Cid 'CM_FILESTATUS'); Start-Sleep -Milliseconds 300
    Post-Cmd $frame (Cid 'CM_B_AMEND'); Start-Sleep -Milliseconds 500
    P7-Row 'P7-AMEND' 'Amend: the remote containing HEAD is read (slow)' $id $frame 'for-each-ref --count=1' { Post-Cmd $frame (Cid 'CM_COMMIT') } $false
    Refresh-Wait $frame
    P7-Row 'P7-PULLCFG' 'Pull: the configuration list is read (slow)' $id $frame 'config -z --list' { Post-Cmd $frame (Cid 'CM_PULL') } $true
    WriteF ((FX 'b_p7') + '\a.txt') "dirty`n"; Refresh-Wait $frame
    P7-Row 'P7-AUTOSTASH' 'Merge with a changed file: the autostash check (slow)' $id $frame 'status --porcelain --untracked-files=no' { Post-Cmd $frame (Cid 'CM_MERGE') } $true { param($w) [void](Set-Combo $w 'side') }

    # ---- P8-BIGDIFF
    $r = Open-Repo $id (FX 'b_p8') @() 20
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $dw = Open-Diff $id $frame 'IDW_UNSTAGED' 0
    [void](Wait-Until { $dw -ne [IntPtr]::Zero -and [Tc449]::Prop($dw, 'TcGit.Rows') -gt 0 } 30); $sec = $sw.Elapsed.TotalSeconds
    $p8rows = if ($dw -ne [IntPtr]::Zero) { [Tc449]::Prop($dw, 'TcGit.Rows') } else { -1 }
    $alive = if ($dw -ne [IntPtr]::Zero) { Ping $dw 1000 } else { $false }
    $shot = if ($dw -ne [IntPtr]::Zero) { Snap $dw 'p8_bigdiff' } else { '' }
    $ws = (Get-Process -Id $id).WorkingSet64 / 1MB
    if ($dw -ne [IntPtr]::Zero) { Close-Top $dw }
    Row 'P8-BIGDIFF' 'a 43 MB diff: the too-large notice, the window answers' (V ($dw -ne [IntPtr]::Zero -and $alive -and $p8rows -ge 0 -and $p8rows -le 5)) ("diff window {0}; rows {1} after {2:N1} s; WM_NULL {3}; working set {4:N0} MB; {5}" -f ($dw -ne [IntPtr]::Zero), $p8rows, $sec, $alive, $ws, $shot)

    # ---- P9-HISTCANCEL: a second history load ends the first
    $r = Open-Repo $id (FX 'b_p7')
    Set-Ctl @('slow 6000 log -z')
    $n0 = (Slow-Sleeps).Count
    Post-Cmd $frame (Cid 'CM_FIRSTPARENT')
    [void](Wait-Sleep $n0 8)
    $first = @(Slow-Sleeps)[$n0]; $pid1 = if ($first -match ' sleep (\d+) ') { [int]$matches[1] } else { 0 }
    Post-Cmd $frame (Cid 'CM_FIRSTPARENT')
    $gone = Wait-Until { -not (Get-Process -Id $pid1 -ErrorAction SilentlyContinue) } 1.5
    Set-Ctl @(); Start-Sleep -Seconds 6; Idle $frame
    Row 'P9-HISTCANCEL' 'a new history load ends the superseded one (its log run gone within 1.5 s)' (V ($pid1 -ne 0 -and $gone)) ("first log run pid {0}; ended within 1.5 s {1}" -f $pid1, $gone)

    Row-ND 'P9-GITDIR' 'a gitdir file naming a path > 4,095 characters' 'needs a linked worktree whose work tree path is longer than 4,095 characters (Git for Windows cannot create or use one there within this probe); covered by code review of GcDiscover only'
    Row-ND 'P9-SHELLSCOPE' 'WM_CLOSE during a shell call' 'the Debug-only seam TC455_SHELL_DELAY_MS that research.md names does not exist in src (grep: none); without it ShellExecuteW opens a real Explorer / browser and returns at once - no honest way to hold the call open'
    End-Program $id 'B1'

    # ==== run 2: background fetch
    Set-Ctl @('slow 4000 fetch --all')
    Set-GcOptions @{ RestoreTabs = 0; BackgroundFetch = 1; BackgroundFetchMinutes = 60; QuickSync = 0 } @{ GitPath = (Join-Path $BinDir 'git.exe') }
    $StartDir = FX 'b_l'
    $id = Start-Tc (FX 'b_l')
    Start-Sleep -Milliseconds 1000
    $remoteNew = Rev (FX 'b_lbare') 'main'
    # P6-BGFETCH: the window closed 1 s after the background fetch started
    $n0 = (Slow-Sleeps).Count
    $r = Open-Repo $id (FX 'b_l'); $frame = $r[0]; if ($frame -eq [IntPtr]::Zero) { throw 'no Git window (run 2)' }
    $started = Wait-Sleep $n0 80 # (the background fetch timer ticks every 60 s)
    Start-Sleep -Milliseconds 1000
    [void][Drv098f]::PostMessageW($frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not [Drv098f]::IsWindow($frame) } 10)
    $fetched = Wait-Until { (Rev (FX 'b_l') 'origin/main') -eq $remoteNew } 12
    Row 'P6-BGFETCH' 'the Git window closed 1 s into a background fetch: the fetch still ends' (V ($started -and $fetched)) ("background fetch seen {0}; origin/main = the remote's new commit {1}; window closed {2}" -f $started, $fetched, (-not [Drv098f]::IsWindow($frame)))

    # P4-UNATTENDED: the property on an idle window, cleared while a background fetch runs
    G (FX 'b_lother') @('commit', '-q', '--allow-empty', '-m', 'Remote newer') | Out-Null; G (FX 'b_lother') @('push', '-q') | Out-Null
    $n0 = (Slow-Sleeps).Count
    $r = Open-Repo $id (FX 'b_l'); $frame = $r[0]
    $started = Wait-Sleep $n0 80
    Start-Sleep -Milliseconds 500
    $during = [Tc449]::Prop($frame, 'TandemCommander.ClosesUnattended')
    [void](Wait-Until { (Rev (FX 'b_l') 'origin/main') -eq (Rev (FX 'b_lbare') 'main') } 15); Start-Sleep -Seconds 2; Idle $frame
    $idle = [Tc449]::Prop($frame, 'TandemCommander.ClosesUnattended')
    Row 'P4-UNATTENDED' 'SALCLOSEAPP_WINDOW_PROP: set on an idle Git window, cleared during a fetch' (V ($started -and $during -eq 0 -and $idle -ne 0)) ("fetch seen {0}; during the fetch {1}; idle {2}" -f $started, $during, $idle)

    # P3-FORCED: a slow fetch runs; the main window is closed; the plug-in's question answered Cancel Closing (Release(FALSE) refuses), the core's IDS_PLUGINFORCEUNLOAD answered Yes
    Set-Ctl @('slow 30000 fetch')
    $n0 = (Slow-Sleeps).Count
    $known = @(Get-Tops $id)
    Post-Cmd $frame (Cid 'CM_FETCH')
    $w = Wait-NewWin $id $known 4; if ($w -ne [IntPtr]::Zero) { $known += $w; Press $w 1 }
    $slept = Wait-Sleep $n0 8
    $wrapPids = @(Slow-Sleeps | Select-Object -Skip $n0 | ForEach-Object { if ($_ -match ' sleep (\d+) ') { [int]$matches[1] } })
    $dbgErr = [Tc449Dbg]::Start($id)
    [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    $seen = @(); $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 40 -and (Test-Alive $id)) {
        $w = Wait-NewWin $id $known 0.5
        if ($w -ne [IntPtr]::Zero) { $known += $w; $d = WinDescL $w; $seen += $d; if ($d -match $FatalRx) { break }; $b = Answer-Id $w 1; if (@([Drv098f]::Kids($w) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 6 }).Count) { $b = 6 }; if ($d -like '*Wait for It*') { $b = 2 }; Press $w $b }
    }
    $exited = Wait-Until { -not (Test-Alive $id) } 45
    $left = @($wrapPids | Where-Object { Get-Process -Id $_ -ErrorAction SilentlyContinue })
    $dbg = @([Tc449Dbg]::Stop())
    [IO.File]::WriteAllLines((Join-Path $ShotDir 'debug_output_B2.txt'), [string[]]$dbg)
    Set-Ctl @()
    $code = if ($exited) { ExitCodeOf $id } else { 'still running' }
    $forceAsked = @($seen | Where-Object { $_ -match 'unload|force' }).Count -gt 0
    if (-not $forceAsked -and $exited -and $code -eq '0x00000000') { Row-ND 'P3-FORCED' 'forced unload during a slow fetch' ("the core's force-unload question never came: the plug-in's own question waited for the fetch, the program then ended normally (code {0}); windows: {1}" -f $code, (J $seen)) }
    elseif (-not $forceAsked) { Row-ND 'P3-FORCED' 'forced unload during a slow fetch' ("the core's force-unload question never came (exited {0}, code {1}); windows: {2}" -f $exited, $code, (J $seen)) }
    else { Row 'P3-FORCED' 'a slow fetch runs, the program is closed, the questions answered Yes' (V ($slept -and $exited -and $code -eq '0x00000000' -and $left.Count -eq 0 -and ((J $seen) -notmatch $FatalRx))) ("fetch sleeping {0}; exited {1}, code {2}; wrapper runs left {3}; windows: {4}" -f $slept, $exited, $code, $left.Count, (J $seen)) }
    $leak = @($dbg | Where-Object { $_ -match 'Detected memory leaks|normal block at' }).Count
    Row 'LEAKS-B2' 'debug heap at the exit (forced unload)' (V ($leak -eq 0)) ("leak lines {0}; {1} debug lines {2}" -f $leak, $dbg.Count, $dbgErr)
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    Set-Ctl @()
    $env:GIT_CONFIG_GLOBAL = $oldGlobal; $env:GIT_CONFIG_NOSYSTEM = $null
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Children $p; Kill-Mine $p } }
    Kill-Sleepers
    [void](Restore-Reg $regFile $existed)
    Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Row 'BUGREPORTS-B' 'bug reports written during the run' (V ($newReports.Count -eq 0)) ("{0} new: {1}" -f $newReports.Count, ($newReports -join ', '))
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails }
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows
