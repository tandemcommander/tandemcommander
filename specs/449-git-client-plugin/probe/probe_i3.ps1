<#
.SYNOPSIS
    Feature 449 probe I3: remotes - fetch, pull (fast-forward without a question, the diverged
    question and its remembered answer, the repository's configured mode winning), push, the
    explained rejection, the force push bound to the remote commit the window saw (confirmed,
    refused when stale, refused for a protected branch), ahead / behind counts, clone, LFS track.

.DESCRIPTION
    Fixture under %TEMP%\tc449\i3, built here with plain git and no network: a bare remote
    remote.git, the window's clone work, and another clone other that moves the remote the way a
    colleague would. The program and the probe's own git run with GIT_CONFIG_GLOBAL pointing to a
    fixture file (identity, LFS filter) so the user's own global settings (pull.rebase, ...) do not
    decide the rows; the system configuration stays.

    The Git window is driven by its commands (gccmds.h ids); its forms are answered by their
    button ids (IDOK, 100 = the second action, IDCANCEL). Credential prompts and cancelling a
    clone are NOT DRIVEN (no network on the hidden desktop; a local clone ends too fast) and are
    owed to a person.

    Rows: FETCH, BEHIND, PULL-FF, AHEAD, PULL-ASK, PULL-REMEMBERED, PULL-CFG, PUSH, PUSH-REJECTED,
    PULL-THEN-PUSH, FORCE-PUSH, FORCE-STALE, FORCE-PROTECTED, CLONE, LFS-TRACK, CLONE-CANCEL,
    CREDENTIALS, LEAKS, EXIT, BUGREPORTS. MUST run through tools\run_on_hidden_desktop.ps1. Exit
    code = number of FAIL rows. Pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$ShotDir,
    [string]$Lib
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
if (-not $Lib) { $Lib = Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1' }
. $Lib
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot 'shots_i3' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $PSScriptRoot 'gc_probe_lib.ps1')
# 461: every operation shows its progress window after 0.3 s - a new top-level window that is not
# the question, the dialog or the "extra window" the rows look for; skip it here
function Wait-NewWin([int]$Id, $Known, [double]$Seconds = 8) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        foreach ($h in (Get-Tops $Id)) {
            if ($Known -notcontains $h -and [Tc449]::Prop($h, 'TcGit.Progress') -eq 0) { Start-Sleep -Milliseconds 400; return $h }
        }
        Start-Sleep -Milliseconds 100
    }
    return [IntPtr]::Zero
}
$script:ReportsAtStart = @(Reports)

# ---- fixture -----------------------------------------------------------------------------------
$FxRoot = $TempRoot + '\tc449\i3'
$Remote = $FxRoot + '\remote.git'
$Work = $FxRoot + '\work'
$Other = $FxRoot + '\other'
$Clones = $FxRoot + '\clones'
$GlobalCfg = $FxRoot + '\global.gitconfig'
$Enc = New-Object Text.UTF8Encoding($false)
function G([string]$Dir, [string[]]$a) {
    $ErrorActionPreference = 'Continue' # (git writes progress and hints to stderr)
    $out = & git.exe -C $Dir @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " in $Dir failed: " + ($out -join ' ')) }
    return (($out | ForEach-Object { "$_" }) -join "`n")
}
function Rev([string]$Dir, [string]$Ref) { $ErrorActionPreference = 'Continue'; $o = & git.exe -C $Dir rev-parse --verify --quiet $Ref 2>$null; if ($LASTEXITCODE -ne 0) { return '' }; return "$o".Trim() }
function Parents([string]$Dir, [string]$Ref) { return @((G $Dir @('rev-list', '--parents', '-n', '1', $Ref)).Trim() -split ' ').Count - 1 }
$script:Seq = 0
function Commit-In([string]$Dir, [string]$What) {
    $script:Seq++
    $f = "$Dir\file_$($script:Seq).txt"
    [IO.File]::WriteAllText($f, "$What`n", $Enc)
    G $Dir @('add', '-A') | Out-Null
    G $Dir @('commit', '-q', '-m', $What) | Out-Null
}
function Other-Push([string]$What, [string]$Branch = 'main') {
    G $Other @('fetch', '-q', 'origin') | Out-Null
    G $Other @('checkout', '-q', '-B', $Branch, "origin/$Branch") | Out-Null
    Commit-In $Other $What
    G $Other @('push', '-q', 'origin', $Branch) | Out-Null
}
function Make-Fixture {
    if (Test-Path -LiteralPath $FxRoot) { Remove-Item -LiteralPath $FxRoot -Recurse -Force }
    [void][IO.Directory]::CreateDirectory($FxRoot)
    $cfg = "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n" +
    "[filter `"lfs`"]`n`tclean = git-lfs clean -- %f`n`tsmudge = git-lfs smudge -- %f`n`tprocess = git-lfs filter-process`n`trequired = true`n"
    [IO.File]::WriteAllText($GlobalCfg, $cfg, $Enc)
    G $FxRoot @('init', '-q', '--bare', $Remote) | Out-Null
    G $FxRoot @('clone', '-q', $Remote, $Work) | Out-Null
    Commit-In $Work 'Base'
    G $Work @('push', '-q', '-u', 'origin', 'main') | Out-Null
    G $FxRoot @('clone', '-q', $Remote, $Other) | Out-Null
}
function Wait-Until([scriptblock]$Cond, [int]$Seconds = 10) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (& $Cond) { return $true }; Start-Sleep -Milliseconds 150 }
    return [bool](& $Cond)
}
function Idle([IntPtr]$Frame) { Start-Sleep -Milliseconds 300; [void](Wait-Until { [Tc449]::Prop($Frame, 'TcGit.Busy') -eq 0 } 20); Start-Sleep -Milliseconds 300 }
function Refresh-Wait([IntPtr]$Frame) { Close-KeptResult $Frame; Post-Cmd $Frame (Cid 'CM_REFRESH'); Idle $Frame; Start-Sleep -Milliseconds 500 }
# 461: a result the window keeps (an operation that asked a question - the rebase / merge after
# the pull's question -, a message, a failure) keeps the repository locked until it is closed, as
# a person closes it before the next command; Close (4545) once the operation has ended
function Close-KeptResult([IntPtr]$Frame) {
    [void](Wait-Until { [Tc449]::Prop($Frame, 'TcGit.Busy') -eq 0 } 20)
    $pw = [IntPtr][Tc449]::Prop($Frame, 'TcGit.ProgressHwnd')
    if ($pw -ne [IntPtr]::Zero -and [Drv098f]::IsWindowVisible($pw)) {
        [void][Drv098f]::PostMessageW($pw, 0x0111, [IntPtr]4545, [IntPtr]::Zero)
        [void](Wait-Until { -not [Drv098f]::IsWindowVisible($pw) } 3); Start-Sleep -Milliseconds 300
    }
}
# opens a form by a command; returns its window
function Open-Form([int]$Id, [IntPtr]$Frame, [string]$Cmd, [int]$Seconds = 6) {
    Close-KeptResult $Frame
    $known = Get-Tops $Id
    Post-Cmd $Frame (Cid $Cmd)
    return (Wait-NewWin $Id $known $Seconds)
}
function Press([IntPtr]$W, [int]$Button) { Post-Cmd $W $Button; [void](Wait-Until { -not [Drv098f]::IsWindow($W) } 5) }
function Find-Button([IntPtr]$W, [string]$Like) {
    foreach ($c in [Drv098f]::Kids($W)) { if ([Drv098f]::Cls($c) -eq 'Button' -and ([Drv098f]::Txt($c) -replace '&', '') -like $Like) { return $c } }
    return [IntPtr]::Zero
}
function Has-ButtonId([IntPtr]$W, [int]$CtlId) { return [bool](@([Drv098f]::Kids($W) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId -and [Drv098f]::Cls($_) -eq 'Button' }).Count) }
# a window that appears within 'Seconds' (a question the run should not ask, or one it should)
function Next-Win([int]$Id, $Known, [double]$Seconds) { return (Wait-NewWin $Id $Known $Seconds) }
# a file another process may have open for writing: '' while it cannot be read
function Read-Shared([string]$Path) {
    try {
        $fs = New-Object IO.FileStream($Path, [IO.FileMode]::Open, [IO.FileAccess]::Read, ([IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete))
        try { $sr = New-Object IO.StreamReader($fs); return $sr.ReadToEnd() } finally { $fs.Dispose() }
    }
    catch { return '' }
}

# ---- run ---------------------------------------------------------------------------------------
$fails = 0
$regFile = Join-Path $env:TEMP ('tc449_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    # Git for Windows' system configuration sets pull.rebase=false (its installer's default): off too
    $env:GIT_CONFIG_NOSYSTEM = '1'
    Make-Fixture
    Out ("Fixture: {0}; remote main {1}" -f $FxRoot, (Rev $Remote 'main').Substring(0, 7))

    Set-Config
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    Set-GcProbeEnv # feature 466: the tester's saved Git Client tabs set aside for the run
    $StartDir = $Work
    $id = Start-Tc $Work
    Start-Sleep -Milliseconds 1200
    $ke = Open-GitFromPanel $id (Get-LeftList $id)
    $frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $id; $script:frame -ne [IntPtr]::Zero } 15)
    if ($frame -eq [IntPtr]::Zero) { throw "no Git window (key '$ke')" }
    [void](Wait-Until { [Tc449]::Prop($frame, 'TcGit.HistoryRows') -gt 0 } 15)
    [void][Tc449]::ShowWindow($frame, 9); [Tc449]::Size($frame, 1280, 800)

    # FETCH + BEHIND: the colleague pushes two commits; Fetch (dialog, Fetch) brings them
    Other-Push 'Remote one'; Other-Push 'Remote two'
    $w = Open-Form $id $frame 'CM_FETCH'
    $d = if ($w -ne [IntPtr]::Zero) { WinDesc $w } else { '<no dialog>' }
    if ($w -ne [IntPtr]::Zero) { [void](Snap $w 'dlg_fetch'); Press $w 1 }
    $ok = Wait-Until { (Rev $Work 'origin/main') -eq (Rev $Remote 'main') } 15
    Idle $frame
    Row 'FETCH' 'Fetch dialog, Fetch' (V ($w -ne [IntPtr]::Zero -and $ok)) ("dialog: {0}; origin/main = remote main: {1}" -f (Tail $d 160), $ok)
    $behind = Wait-Until { [Tc449]::Prop($frame, 'TcGit.Behind') -eq 2 } 8
    Row 'BEHIND' 'behind count after the fetch' (V $behind) ("ahead {0}, behind {1}" -f [Tc449]::Prop($frame, 'TcGit.Ahead'), [Tc449]::Prop($frame, 'TcGit.Behind'))
    [void](Snap $frame 'history_behind')

    # PULL-FF: nothing configured, nothing remembered - a fast-forward runs without a question
    $w = Open-Form $id $frame 'CM_PULL'
    $d = if ($w -ne [IntPtr]::Zero) { WinDesc $w } else { '<no dialog>' }
    $known = Get-Tops $id
    if ($w -ne [IntPtr]::Zero) { [void](Snap $w 'dlg_pull'); Press $w 1 }
    $ok = Wait-Until { (Rev $Work 'HEAD') -eq (Rev $Remote 'main') } 15
    Idle $frame
    $q = Next-Win $id ($known | Where-Object { $_ -ne $w }) 1
    $qd = if ($q -ne [IntPtr]::Zero) { WinDesc $q } else { '' }
    if ($q -ne [IntPtr]::Zero) { Press $q 2 }
    Row 'PULL-FF' 'Pull, fast-forward' (V ($ok -and -not $qd)) ("HEAD = remote main: {0}; extra window: '{1}'; dialog: {2}" -f $ok, (Tail $qd 120), (Tail $d 120))

    # AHEAD: a local commit and a remote one - diverged
    Commit-In $Work 'Local A'
    Other-Push 'Remote three'
    $w = Open-Form $id $frame 'CM_FETCH'; if ($w -ne [IntPtr]::Zero) { Press $w 1 }
    [void](Wait-Until { (Rev $Work 'origin/main') -eq (Rev $Remote 'main') } 15); Idle $frame
    $ab = Wait-Until { [Tc449]::Prop($frame, 'TcGit.Ahead') -eq 1 -and [Tc449]::Prop($frame, 'TcGit.Behind') -eq 1 } 8
    Row 'AHEAD' 'ahead / behind when diverged' (V $ab) ("ahead {0}, behind {1}" -f [Tc449]::Prop($frame, 'TcGit.Ahead'), [Tc449]::Prop($frame, 'TcGit.Behind'))

    # PULL-ASK: diverged with nothing configured - Merge / Rebase / Cancel; Rebase
    $w = Open-Form $id $frame 'CM_PULL'
    $known = Get-Tops $id
    if ($w -ne [IntPtr]::Zero) { Press $w 1 }
    $q = Wait-NewWin $id ($known | Where-Object { $_ -ne $w }) 15
    $qd = if ($q -ne [IntPtr]::Zero) { WinDesc $q } else { '<no question>' }
    if ($q -ne [IntPtr]::Zero) { [void](Snap $q 'dlg_pull_question'); Press $q 100 }
    $ok = Wait-Until { (Rev $Work 'HEAD~1') -eq (Rev $Remote 'main') } 15
    Idle $frame
    Row 'PULL-ASK' 'diverged, nothing configured: the question, Rebase' (V ($q -ne [IntPtr]::Zero -and $qd -like '*How should Pull combine*' -and $ok -and (Parents $Work 'HEAD') -eq 1)) ("question: {0}; rebased on remote main: {1}" -f (Tail $qd 200), $ok)

    # PULL-REMEMBERED: diverged again - no question, rebased again
    Commit-In $Work 'Local B'
    Other-Push 'Remote four'
    $w = Open-Form $id $frame 'CM_PULL'
    $known = Get-Tops $id
    if ($w -ne [IntPtr]::Zero) { Press $w 1 }
    $ok = Wait-Until { (Rev $Work 'HEAD~2') -eq (Rev $Remote 'main') -and (Parents $Work 'HEAD') -eq 1 -and (Parents $Work 'HEAD~1') -eq 1 } 15
    Idle $frame
    $q = Next-Win $id ($known | Where-Object { $_ -ne $w }) 1
    $qd = if ($q -ne [IntPtr]::Zero) { WinDesc $q } else { '' }
    if ($q -ne [IntPtr]::Zero) { Press $q 2 }
    $why = ''
    if (-not $ok) {
        $log = Read-CommandLog $id $frame
        if ($log) { $why = '; pulls: ' + (Tail ((@($log | Where-Object { $_ -match 'git (pull|stash)' }) | Select-Object -Last 3) -join ' | ') 400) }
        $why += '; graph: ' + (Esc ((G $Work @('log', '--format=%h %p %s', '-4')) -replace "`n", ' / '))
    }
    Row 'PULL-REMEMBERED' 'diverged again: the remembered Rebase, no question' (V ($ok -and -not $qd)) ("rebased: {0}; extra window: '{1}'{2}" -f $ok, (Tail $qd 120), $why)

    # PULL-CFG: pull.rebase=false in the repository wins over the remembered Rebase: a merge commit
    G $Work @('config', 'pull.rebase', 'false') | Out-Null
    Commit-In $Work 'Local C'
    Other-Push 'Remote five'
    Refresh-Wait $frame
    $w = Open-Form $id $frame 'CM_PULL'
    $known = Get-Tops $id
    if ($w -ne [IntPtr]::Zero) { Press $w 1 }
    $ok = Wait-Until { (Parents $Work 'HEAD') -eq 2 } 15
    Idle $frame
    $q = Next-Win $id ($known | Where-Object { $_ -ne $w }) 1
    $qd = if ($q -ne [IntPtr]::Zero) { WinDesc $q } else { '' }
    if ($q -ne [IntPtr]::Zero) { Press $q 2 }
    Row 'PULL-CFG' 'pull.rebase=false: a merge, no question' (V ($ok -and -not $qd)) ("merge commit: {0}; extra window: '{1}'" -f $ok, (Tail $qd 120))
    G $Work @('config', '--unset', 'pull.rebase') | Out-Null

    # PUSH: the local commits go to origin/main
    Refresh-Wait $frame
    $w = Open-Form $id $frame 'CM_PUSH'
    $d = if ($w -ne [IntPtr]::Zero) { WinDesc $w } else { '<no dialog>' }
    if ($w -ne [IntPtr]::Zero) { [void](Snap $w 'dlg_push'); Press $w 1 }
    $ok = Wait-Until { (Rev $Remote 'main') -eq (Rev $Work 'HEAD') } 15
    Idle $frame
    Row 'PUSH' 'Push dialog, Push' (V $ok) ("remote main = HEAD: {0}; dialog: {1}" -f $ok, (Tail $d 160))

    # PUSH-REJECTED: the remote moved; the refusal is explained, Pull offered, no force for main
    Other-Push 'Remote six'
    Commit-In $Work 'Local D'
    Refresh-Wait $frame
    $before = Rev $Remote 'main'
    $w = Open-Form $id $frame 'CM_PUSH'
    $known = Get-Tops $id
    if ($w -ne [IntPtr]::Zero) { Press $w 1 }
    $q = Wait-NewWin $id ($known | Where-Object { $_ -ne $w }) 15
    $qd = if ($q -ne [IntPtr]::Zero) { WinDesc $q } else { '<no explanation>' }
    $hasPull = $q -ne [IntPtr]::Zero -and (Find-Button $q 'Pull') -ne [IntPtr]::Zero
    $hasForce = $q -ne [IntPtr]::Zero -and (Has-ButtonId $q 100)
    if ($q -ne [IntPtr]::Zero) { [void](Snap $q 'dlg_push_rejected'); Press $q 2 }
    Idle $frame
    Row 'PUSH-REJECTED' 'the remote has new commits' (V ($qd -like '*push was refused*' -and $hasPull -and -not $hasForce -and (Rev $Remote 'main') -eq $before)) ("explanation: {0}; Pull button {1}; force button {2} (main is protected); remote unchanged {3}" -f (Tail $qd 200), $hasPull, $hasForce, ((Rev $Remote 'main') -eq $before))

    # PULL-THEN-PUSH: pull (the remembered Rebase) and push again
    $w = Open-Form $id $frame 'CM_PULL'; if ($w -ne [IntPtr]::Zero) { Press $w 1 }
    [void](Wait-Until { (Rev $Work 'HEAD~1') -eq (Rev $Remote 'main') } 15); Idle $frame
    $w = Open-Form $id $frame 'CM_PUSH'; if ($w -ne [IntPtr]::Zero) { Press $w 1 }
    $ok = Wait-Until { (Rev $Remote 'main') -eq (Rev $Work 'HEAD') } 15
    Idle $frame
    Row 'PULL-THEN-PUSH' 'pull, then the push goes through' (V $ok) ("remote main = HEAD: {0}" -f $ok)

    # FORCE-PUSH: a rewritten feature branch; the rejection offers Force Push; the confirmation names the lost commit
    G $Work @('checkout', '-q', '-b', 'feature') | Out-Null
    Commit-In $Work 'Feature one'
    G $Work @('push', '-q', '-u', 'origin', 'feature') | Out-Null
    G $Work @('commit', '-q', '--amend', '-m', 'Feature one rewritten') | Out-Null
    Refresh-Wait $frame
    $w = Open-Form $id $frame 'CM_PUSH'
    $known = Get-Tops $id
    if ($w -ne [IntPtr]::Zero) { Press $w 1 }
    $q = Wait-NewWin $id ($known | Where-Object { $_ -ne $w }) 15
    $qd = if ($q -ne [IntPtr]::Zero) { WinDesc $q } else { '<no explanation>' }
    $known2 = Get-Tops $id
    $cd = '<no confirmation>'
    if ($q -ne [IntPtr]::Zero -and (Has-ButtonId $q 100)) {
        Press $q 100
        $c = Wait-NewWin $id $known2 8
        if ($c -ne [IntPtr]::Zero) { $cd = WinDesc $c; [void](Snap $c 'dlg_force_confirm'); Press $c 1 }
    }
    elseif ($q -ne [IntPtr]::Zero) { Press $q 2 }
    $ok = Wait-Until { (Rev $Remote 'feature') -eq (Rev $Work 'HEAD') } 15
    Idle $frame
    Row 'FORCE-PUSH' 'rejected, Force Push, confirmed' (V ($ok -and $cd -like '*loses these commits*' -and $cd -like '*Feature one*')) ("rejection: {0}; confirmation: {1}; remote feature = HEAD: {2}" -f (Tail $qd 100), (Tail $cd 220), $ok)

    # FORCE-STALE: the colleague moves feature; our rewrite is force pushed with the lease of what
    # the window saw - refused, the colleague's commit stays
    Other-Push 'Colleague on feature' 'feature'
    $theirs = Rev $Remote 'feature'
    G $Work @('commit', '-q', '--amend', '-m', 'Feature one rewritten again') | Out-Null
    Refresh-Wait $frame
    $w = Open-Form $id $frame 'CM_PUSH'
    $cb = if ($w -ne [IntPtr]::Zero) { Find-Button $w 'Force*' } else { [IntPtr]::Zero }
    if ($cb -ne [IntPtr]::Zero) { [void][Drv098f]::Send($cb, 0x00F5, 0, 0, 5000) }
    $known = Get-Tops $id
    $cd = '<no confirmation>'
    if ($w -ne [IntPtr]::Zero) {
        Press $w 1
        $c = Wait-NewWin $id ($known | Where-Object { $_ -ne $w }) 8
        if ($c -ne [IntPtr]::Zero) { $cd = WinDesc $c; Press $c 1 }
    }
    Start-Sleep -Milliseconds 1500; Idle $frame
    $kept = (Rev $Remote 'feature') -eq $theirs
    Row 'FORCE-STALE' 'force push after the remote moved unseen' (V ($cb -ne [IntPtr]::Zero -and $cd -like '*loses these commits*' -and $kept)) ("force box {0}; confirmation: {1}; colleague's commit kept: {2}" -f ($cb -ne [IntPtr]::Zero), (Tail $cd 120), $kept)
    [void](Snap $frame 'history_force_stale')

    # FORCE-PROTECTED: main is protected - a force push is refused before anything runs
    G $Work @('checkout', '-q', 'main') | Out-Null
    G $Work @('commit', '-q', '--amend', '-m', 'Rewritten on main') | Out-Null
    Refresh-Wait $frame
    $before = Rev $Remote 'main'
    $w = Open-Form $id $frame 'CM_PUSH'
    $cb = if ($w -ne [IntPtr]::Zero) { Find-Button $w 'Force*' } else { [IntPtr]::Zero }
    if ($cb -ne [IntPtr]::Zero) { [void][Drv098f]::Send($cb, 0x00F5, 0, 0, 5000) }
    $known = Get-Tops $id
    if ($w -ne [IntPtr]::Zero) { Press $w 1 }
    $c = Next-Win $id ($known | Where-Object { $_ -ne $w }) 2
    $cd = if ($c -ne [IntPtr]::Zero) { WinDesc $c } else { '' }
    if ($c -ne [IntPtr]::Zero) { Press $c 2 }
    Idle $frame
    # the refusal is a message naming the protection - never the force push's confirmation
    Row 'FORCE-PROTECTED' 'force push of main' (V ($cd -like '*protected*' -and $cd -notlike '*loses these commits*' -and (Rev $Remote 'main') -eq $before)) ("window: '{0}'; remote unchanged {1}" -f (Tail $cd 100), ((Rev $Remote 'main') -eq $before))
    [void](Snap $frame 'history_protected')
    G $Work @('reset', '-q', '--hard', 'origin/main') | Out-Null

    # CLONE: the remote into clones\cloned; a new tab opens it
    [void][IO.Directory]::CreateDirectory($Clones)
    $tabs = [int][Tc449]::Prop($frame, 'TcGit.Tabs')
    $w = Open-Form $id $frame 'CM_CLONE'
    $set = $false
    if ($w -ne [IntPtr]::Zero) {
        $u = Kid $w 1000; $p = Kid $w 1001; $n = Kid $w 1002
        if ($u -ne [IntPtr]::Zero -and $p -ne [IntPtr]::Zero -and $n -ne [IntPtr]::Zero) {
            [void][Drv098f]::SetText($u, $Remote, 5000); [void][Drv098f]::SetText($p, $Clones, 5000); [void][Drv098f]::SetText($n, 'cloned', 5000); $set = $true
        }
        [void](Snap $w 'dlg_clone_filled')
        Press $w 1
    }
    $ok = Wait-Until { Test-Path -LiteralPath "$Clones\cloned\.git" } 20
    $tabOk = Wait-Until { [int][Tc449]::Prop($frame, 'TcGit.Tabs') -eq $tabs + 1 } 10
    Idle $frame
    Row 'CLONE' 'clone the remote' (V ($set -and $ok -and $tabOk -and (Rev "$Clones\cloned" 'HEAD') -eq (Rev $Remote 'main'))) ("fields set {0}; cloned {1}; tabs {2} -> {3}" -f $set, $ok, $tabs, [Tc449]::Prop($frame, 'TcGit.Tabs'))
    # back to the work tab (the first)
    Post-Cmd $frame (Cid 'CM_CLOSETAB'); Start-Sleep -Milliseconds 800; Idle $frame

    # LFS-TRACK: Git LFS > Track pattern
    $lfsOk = $true
    try { G $Work @('lfs', 'version') | Out-Null } catch { $lfsOk = $false }
    if ($lfsOk) {
        $w = Open-Form $id $frame 'CM_LFS_TRACK'
        if ($w -ne [IntPtr]::Zero) {
            $e = @([Drv098f]::Kids($w) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) })[0]
            if ($null -eq $e) { $e = [IntPtr]::Zero }
            if ($e -ne [IntPtr]::Zero) { [void][Drv098f]::SetText($e, '*.bin', 5000) }
            Press $w 1
        }
        $ok = Wait-Until { (Read-Shared "$Work\.gitattributes") -match '\*\.bin filter=lfs' } 15
        Idle $frame
        $ga = Read-Shared "$Work\.gitattributes"
        $why = ''
        if (-not $ok) { $log = Read-CommandLog $id $frame; if ($log) { $why = '; log: ' + (Tail ((@($log | Where-Object { $_ -match 'git lfs' }) | Select-Object -Last 2) -join ' | ') 300) } }
        Row 'LFS-TRACK' 'Track pattern *.bin' (V $ok) (".gitattributes: '{0}'; exists {1}{2}" -f (Esc $ga), (Test-Path -LiteralPath "$Work\.gitattributes"), $why)
        Idle $frame
    }
    else { Row 'LFS-TRACK' 'Track pattern *.bin' 'NOT DRIVEN' 'Git LFS is not installed' }

    Row 'CLONE-CANCEL' 'cancel a running clone' 'NOT DRIVEN' 'a local clone ends before a cancel; a network clone is a person check'
    Row 'CREDENTIALS' 'credential / passphrase prompts' 'NOT DRIVEN' 'no network or credential helper on the hidden desktop - a person check'

    # exit: no leak box, exit code 0
    [void][Drv098f]::PostMessageW($frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not [Drv098f]::IsWindow($frame) } 10)
    $dbgErr = [Tc449Dbg]::Start($id)
    [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not (Test-Alive $id) } 20)
    $leakWin = $false
    if (Test-Alive $id) { $tops = @(Get-Tops $id | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ }); $leakWin = ($tops -join ' ') -match 'Detected memory leaks'; Out ("STILL RUNNING: " + ($tops -join ' || ')) }
    Stop-Tc $id
    $dbg = @([Tc449Dbg]::Stop())
    [IO.File]::WriteAllLines((Join-Path $ShotDir 'debug_output_i3.txt'), [string[]]$dbg)
    Row 'LEAKS' 'debug heap at the exit' (V (-not $leakWin)) ("leak box={0}; {1} debug lines {2}" -f $leakWin, $dbg.Count, $dbgErr)
    $code = ExitCodeOf $id
    Row 'EXIT' 'program exit' (V ($code -eq '0x00000000' -or $code -eq 'unknown')) ("exit code {0}" -f $code)
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    $env:GIT_CONFIG_GLOBAL = $oldGlobal
    $env:GIT_CONFIG_NOSYSTEM = $null
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Mine $p } }
    # feature 466 (review 3): the backup is deleted only after a restore checked identical
    if (Restore-Reg $regFile $existed) { Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue }
    else { Out "Registry: NOT restored identical - the backup is kept: $regFile"; $fails++ }
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Row 'BUGREPORTS' 'bug reports written during the run' (V ($newReports.Count -eq 0)) ("{0} new: {1}" -f $newReports.Count, ($newReports -join ', '))
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails }
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows
