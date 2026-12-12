<#
.SYNOPSIS
    Feature 449 probe I4: branches and repair - create / checkout / rename (F2) / delete (Del) a
    branch, a tag, cherry-pick, revert, reset (Mixed + Undo, Hard with its snapshot), a merge with
    a conflict resolved by Use Mine and Continue, rebase, stash and pop, Repository Settings.

.DESCRIPTION
    Fixture under %TEMP%\tc449\i4, built here with plain git (no remote, no network). Commit
    dates are fixed in 2020, so the history's order is known: Main three, Conflict theirs, Topic
    one, Main two, Base. Commits made by the window carry today's date and come first.

    The program and the probe's git run with GIT_CONFIG_GLOBAL = a fixture file (identity
    fixture@example.invalid) and GIT_CONFIG_NOSYSTEM=1. The window is driven by its commands
    (gccmds.h ids), keys posted to its lists (Home / Down / F2 / Delete) and its forms answered by
    button id (IDOK = the action, IDCANCEL). TcGit.SideKind tells which kind of sidebar row has the
    focus (5 = a local branch).

    Rows: BRANCH-CREATE, CHECKOUT, RENAME, DELETE, TAG, CHERRY-PICK, REVERT, RESET-MIXED, UNDO,
    RESET-HARD, MERGE-CONFLICT, USE-MINE, CONTINUE, REBASE, STASH, STASH-POP, REPO-SETTINGS, LEAKS,
    EXIT, BUGREPORTS. MUST run through tools\run_on_hidden_desktop.ps1. Exit code = number of FAIL
    rows. Pure ASCII.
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
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot 'shots_i4' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $PSScriptRoot 'gc_probe_lib.ps1')
$script:ReportsAtStart = @(Reports)

# ---- fixture -----------------------------------------------------------------------------------
$FxRoot = $TempRoot + '\tc449\i4'
$Work = $FxRoot + '\work'
$GlobalCfg = $FxRoot + '\global.gitconfig'
$Enc = New-Object Text.UTF8Encoding($false)
function G([string]$Dir, [string[]]$a) {
    $ErrorActionPreference = 'Continue' # (git writes hints to stderr)
    $out = & git.exe -C $Dir @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " in $Dir failed: " + ($out -join ' ')) }
    return (($out | ForEach-Object { "$_" }) -join "`n")
}
function GQ([string[]]$a) { $ErrorActionPreference = 'Continue'; $o = & git.exe -C $Work @a 2>$null; if ($LASTEXITCODE -ne 0) { return '' }; return (($o | ForEach-Object { "$_" }) -join "`n").Trim() }
function Rev([string]$Ref) { return (GQ @('rev-parse', '--verify', '--quiet', $Ref)) }
function Head-Branch { return (GQ @('symbolic-ref', '--short', '-q', 'HEAD')) }
function Subject([string]$Ref) { return (GQ @('log', '-1', '--format=%s', $Ref)) }
function Parents([string]$Ref) { return @((GQ @('rev-list', '--parents', '-n', '1', $Ref)) -split ' ').Count - 1 }
function Branches { return @((GQ @('for-each-ref', '--format=%(refname:short)', 'refs/heads')) -split "`n" | Where-Object { $_ }) }
function Read-Work([string]$Name) { $p = "$Work\$Name"; if (Test-Path -LiteralPath $p) { return [IO.File]::ReadAllText($p) }; return '<none>' }
$script:Hour = 0
function Commit-At([string]$Name, [string]$Text, [string]$Subject) {
    $script:Hour++
    [IO.File]::WriteAllText("$Work\$Name", $Text, $Enc)
    G $Work @('add', '-A') | Out-Null
    $d = ('2020-01-01T{0:00}:00:00+00:00' -f $script:Hour)
    $env:GIT_AUTHOR_DATE = $d; $env:GIT_COMMITTER_DATE = $d
    try { G $Work @('commit', '-q', '-m', $Subject) | Out-Null } finally { $env:GIT_AUTHOR_DATE = $null; $env:GIT_COMMITTER_DATE = $null }
}
function Make-Fixture {
    if (Test-Path -LiteralPath $FxRoot) { Remove-Item -LiteralPath $FxRoot -Recurse -Force }
    [void][IO.Directory]::CreateDirectory($FxRoot)
    [IO.File]::WriteAllText($GlobalCfg, "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n", $Enc)
    G $FxRoot @('init', '-q', $Work) | Out-Null
    Commit-At 'a.txt' "base`n" 'Base'
    Commit-At 'm2.txt' "two`n" 'Main two'
    G $Work @('checkout', '-q', '-b', 'topic') | Out-Null
    Commit-At 't.txt' "topic`n" 'Topic one'
    G $Work @('checkout', '-q', '-b', 'conflict', 'main') | Out-Null
    Commit-At 'a.txt' "theirs`n" 'Conflict theirs'
    G $Work @('checkout', '-q', 'main') | Out-Null
    Commit-At 'a.txt' "mine`n" 'Main three'
}
function Wait-Until([scriptblock]$Cond, [int]$Seconds = 10) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (& $Cond) { return $true }; Start-Sleep -Milliseconds 150 }
    return [bool](& $Cond)
}
function Idle([IntPtr]$Frame) { Start-Sleep -Milliseconds 300; [void](Wait-Until { [Tc449]::Prop($Frame, 'TcGit.Busy') -eq 0 } 20); Start-Sleep -Milliseconds 400 }
function Refresh-Wait([IntPtr]$Frame) { Post-Cmd $Frame (Cid 'CM_REFRESH'); Idle $Frame; Start-Sleep -Milliseconds 400 }
function Press([IntPtr]$W, [int]$Button) { Post-Cmd $W $Button; [void](Wait-Until { -not [Drv098f]::IsWindow($W) } 5) }
function Find-Button([IntPtr]$W, [string]$Like) {
    foreach ($c in [Drv098f]::Kids($W)) { if ([Drv098f]::Cls($c) -eq 'Button' -and ([Drv098f]::Txt($c) -replace '&', '') -like $Like) { return $c } }
    return [IntPtr]::Zero
}
function First-Kid([IntPtr]$W, [string]$Class) {
    $k = @([Drv098f]::Kids($W) | Where-Object { [Drv098f]::Cls($_) -eq $Class -and [Drv098f]::IsWindowVisible($_) })
    if ($k.Count) { return $k[0] }; return [IntPtr]::Zero
}
function PostKey([IntPtr]$H, [int]$Vk) {
    [void][Drv098f]::PostMessageW($H, 0x0100, [IntPtr]$Vk, [IntPtr]1)
    [void][Drv098f]::PostMessageW($H, 0x0101, [IntPtr]$Vk, [IntPtr]0xC0000001)
}
# posts a command (or a key) and answers the windows it opens, in turn, with the given buttons;
# returns the descriptions of the windows seen
function Drive([int]$Id, [IntPtr]$Frame, [scriptblock]$Start, [int[]]$Answers, [double]$Seconds = 6, [scriptblock]$Fill) {
    $seen = @()
    $known = @(Get-Tops $Id)
    & $Start
    for ($i = 0; $i -lt $Answers.Count; $i++) {
        $w = Wait-NewWin $Id $known $Seconds
        if ($w -eq [IntPtr]::Zero) { $seen += '<no window>'; break }
        $known += $w
        Start-Sleep -Milliseconds 250
        if ($i -eq 0 -and $Fill) { & $Fill $w }
        $seen += (WinDesc $w)
        [void](Snap $w ('dlg_{0:00}' -f $script:SnapNo)); $script:SnapNo++
        Press $w $Answers[$i]
    }
    Idle $Frame
    return , $seen
}
$script:SnapNo = 0
function Set-Combo([IntPtr]$W, [string]$Text) {
    $c = First-Kid $W 'ComboBox'
    if ($c -eq [IntPtr]::Zero) { return $false }
    [void][Drv098f]::SetText($c, $Text, 5000); return $true
}
function Set-Edit([IntPtr]$W, [string]$Text) {
    $e = First-Kid $W 'Edit'
    if ($e -eq [IntPtr]::Zero) { return $false }
    [void][Drv098f]::SetText($e, $Text, 5000); return $true
}
function Select-HistRow([IntPtr]$Frame, [int]$N) {
    Post-Cmd $Frame (Cid 'CM_HISTORY'); Start-Sleep -Milliseconds 300
    $h = Kid $Frame (Cid 'IDW_HISTORY')
    SendKey $h 0x24
    for ($i = 0; $i -lt $N; $i++) { SendKey $h 0x28 }
    Start-Sleep -Milliseconds 400
}
# focuses the sidebar row of local branch 'Name' (the filter narrows the list to it)
function Focus-SideBranch([IntPtr]$Frame, [string]$Name) {
    $f = Kid $Frame (Cid 'IDW_SIDEFILTER'); $s = Kid $Frame (Cid 'IDW_SIDEBAR')
    if ($f -eq [IntPtr]::Zero -or $s -eq [IntPtr]::Zero) { return $false }
    [void][Drv098f]::SetText($f, $Name, 5000); Start-Sleep -Milliseconds 700
    SendKey $s 0x24
    for ($i = 0; $i -lt 20; $i++) {
        if ([Tc449]::Prop($Frame, 'TcGit.SideKind') -eq 5) { return $true }
        SendKey $s 0x28; Start-Sleep -Milliseconds 100
    }
    return $false
}
function Clear-SideFilter([IntPtr]$Frame) { $f = Kid $Frame (Cid 'IDW_SIDEFILTER'); if ($f -ne [IntPtr]::Zero) { [void][Drv098f]::SetText($f, '', 5000) } }
function J([object[]]$Seen) { return (Tail (($Seen | ForEach-Object { "$_" }) -join ' || ') 260) }

# ---- run ---------------------------------------------------------------------------------------
$fails = 0
$regFile = Join-Path $env:TEMP ('tc449_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    $env:GIT_CONFIG_NOSYSTEM = '1'
    Make-Fixture
    $c3 = Rev 'main'
    Out ("Fixture: {0}; main {1}" -f $FxRoot, $c3.Substring(0, 7))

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
    Idle $frame

    # BRANCH-CREATE: Branch (toolbar), name newb, Check out (default on)
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_BRANCH') } @(1) -Fill { param($w) [void](Set-Edit $w 'newb') }
    $ok = Wait-Until { (Head-Branch) -eq 'newb' } 10
    Row 'BRANCH-CREATE' 'Branch: newb, check out' (V ($ok -and (Rev 'newb') -eq $c3)) ("HEAD branch '{0}'; dialog: {1}" -f (Head-Branch), (J $s))

    # CHECKOUT: Checkout (pick main)
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_CHECKOUT') } @(1) -Fill { param($w) [void](Set-Combo $w 'main') }
    $ok = Wait-Until { (Head-Branch) -eq 'main' } 10
    Row 'CHECKOUT' 'Checkout: main' (V $ok) ("HEAD branch '{0}'; dialog: {1}" -f (Head-Branch), (J $s))
    Refresh-Wait $frame

    # RENAME: the sidebar's newb row, F2, new name renamed
    $found = Focus-SideBranch $frame 'newb'
    $s = @('<no sidebar row>')
    if ($found) { $sb = Kid $frame (Cid 'IDW_SIDEBAR'); $s = Drive $id $frame { PostKey $sb 0x71 } @(1) -Fill { param($w) [void](Set-Edit $w 'renamed') } }
    $ok = Wait-Until { (Branches) -contains 'renamed' -and (Branches) -notcontains 'newb' } 10
    Row 'RENAME' 'sidebar F2: newb -> renamed' (V ($found -and $ok)) ("branches: {0}; dialog: {1}" -f ((Branches) -join ','), (J $s))
    [void](Snap $frame 'sidebar_renamed')

    # DELETE: the sidebar's renamed row, Del, Delete
    $found = Focus-SideBranch $frame 'renamed'
    $s = @('<no sidebar row>')
    if ($found) { $sb = Kid $frame (Cid 'IDW_SIDEBAR'); $s = Drive $id $frame { PostKey $sb 0x2E } @(1) }
    $ok = Wait-Until { (Branches) -notcontains 'renamed' } 10
    Row 'DELETE' 'sidebar Del: renamed' (V ($found -and $ok -and ((J $s) -like '*renamed*'))) ("branches: {0}; question: {1}" -f ((Branches) -join ','), (J $s))
    Clear-SideFilter $frame; Idle $frame

    # TAG: annotated tag v1 at HEAD
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_TAG') } @(1) -Fill {
        param($w)
        $ed = @([Drv098f]::Kids($w) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) })
        if ($ed.Count -ge 2) { [void][Drv098f]::SetText($ed[0], 'v1', 5000); [void][Drv098f]::SetText($ed[1], 'Release one', 5000) }
    }
    $ok = Wait-Until { (GQ @('cat-file', '-t', 'v1')) -eq 'tag' } 10
    Row 'TAG' 'Tag: annotated v1 at HEAD' (V ($ok -and (Rev 'v1^{commit}') -eq $c3)) ("v1 type '{0}' -> {1}; dialog: {2}" -f (GQ @('cat-file', '-t', 'v1')), (Rev 'v1^{commit}'), (J $s))

    # CHERRY-PICK: history row 2 = Topic one onto main
    Select-HistRow $frame 2
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_CHERRYPICK') } @(1)
    $ok = Wait-Until { (Subject 'HEAD') -eq 'Topic one' -and (Rev 'HEAD~1') -eq $c3 } 10
    $pick = Rev 'HEAD'
    Row 'CHERRY-PICK' 'Cherry Pick of Topic one' (V $ok) ("HEAD '{0}'; question: {1}" -f (Subject 'HEAD'), (J $s))

    # REVERT: history row 0 = the picked commit
    Refresh-Wait $frame
    Select-HistRow $frame 0
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_REVERT') } @(1)
    $ok = Wait-Until { (Subject 'HEAD') -like 'Revert*Topic one*' -and -not (Test-Path -LiteralPath "$Work\t.txt") } 10
    $rev = Rev 'HEAD'
    Row 'REVERT' 'Reverse commit of the pick' (V $ok) ("HEAD '{0}', t.txt exists {1}; question: {2}" -f (Subject 'HEAD'), (Test-Path -LiteralPath "$Work\t.txt"), (J $s))

    # RESET-MIXED: history rows revert, pick, Main three - reset main to Main three (Mixed, default)
    Refresh-Wait $frame
    Select-HistRow $frame 2
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_RESET') } @(1, 1) # the dialog, then the commits leaving the branch (FR-090)
    $ok = Wait-Until { (Rev 'HEAD') -eq $c3 } 10
    Row 'RESET-MIXED' 'Reset to Main three, Mixed' (V $ok) ("HEAD {0} (want {1}); dialog: {2}" -f (Rev 'HEAD'), $c3, (J $s))

    # UNDO: Edit > Undo moves main back to the revert commit
    Refresh-Wait $frame
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_UNDO') } @(1) 4
    $ok = Wait-Until { (Rev 'HEAD') -eq $rev } 10
    Row 'UNDO' 'Undo of the reset' (V $ok) ("HEAD {0} (want {1}); windows: {2}" -f (Rev 'HEAD'), $rev, (J $s))

    # RESET-HARD: a changed a.txt; reset Hard to Main three; the change is kept in a snapshot
    Refresh-Wait $frame
    [IO.File]::WriteAllText("$Work\a.txt", "dirty`n", $Enc)
    Refresh-Wait $frame
    Select-HistRow $frame 3 # (the uncommitted row, revert, pick, Main three)
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_RESET') } @(1, 1) -Fill { param($w) $h = Find-Button $w 'Hard*'; if ($h -ne [IntPtr]::Zero) { [void][Drv098f]::Send($h, 0x00F5, 0, 0, 5000) } }
    $ok = Wait-Until { (Rev 'HEAD') -eq $c3 -and (Read-Work 'a.txt') -eq "mine`n" } 10
    $snaps = GQ @('for-each-ref', '--format=%(refname)', 'refs/tandem/')
    Row 'RESET-HARD' 'Reset Hard with a changed file' (V ($ok -and $snaps)) ("HEAD = Main three {0}; a.txt '{1}'; snapshot refs '{2}'; windows: {3}" -f ((Rev 'HEAD') -eq $c3), (Esc (Read-Work 'a.txt')), (Esc $snaps), (J $s))

    # MERGE-CONFLICT: Merge (pick conflict) - a.txt conflicts
    Refresh-Wait $frame
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_MERGE') } @(1, 1) -Fill { param($w) [void](Set-Combo $w 'conflict') }
    $ok = Wait-Until { Test-Path -LiteralPath "$Work\.git\MERGE_HEAD" } 10
    Refresh-Wait $frame
    $uu = GQ @('diff', '--name-only', '--diff-filter=U')
    Row 'MERGE-CONFLICT' 'Merge conflict into main' (V ($ok -and $uu -eq 'a.txt')) ("MERGE_HEAD {0}; unmerged '{1}'; windows: {2}" -f $ok, $uu, (J $s))
    [void](Snap $frame 'merge_conflict')

    # USE-MINE: File Status, the conflicted a.txt, Resolve > Use Mine
    Post-Cmd $frame (Cid 'CM_FILESTATUS'); Start-Sleep -Milliseconds 500
    $ul = Kid $frame (Cid 'IDW_UNSTAGED'); SendKey $ul 0x24; Start-Sleep -Milliseconds 300
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_USEMINE') } @(1)
    $ok = Wait-Until { (Read-Work 'a.txt') -eq "mine`n" -and -not (GQ @('diff', '--name-only', '--diff-filter=U')) } 10
    Row 'USE-MINE' 'Use Mine on a.txt' (V $ok) ("a.txt '{0}'; unmerged '{1}'; question: {2}" -f (Esc (Read-Work 'a.txt')), (GQ @('diff', '--name-only', '--diff-filter=U')), (J $s))

    # CONTINUE: the band's Continue commits the merge
    Refresh-Wait $frame
    Post-Cmd $frame (Cid 'CM_CONTINUE')
    $ok = Wait-Until { -not (Test-Path -LiteralPath "$Work\.git\MERGE_HEAD") -and (Parents 'HEAD') -eq 2 } 10
    Idle $frame
    Row 'CONTINUE' 'Continue the merge' (V $ok) ("merge commit {0}: '{1}'" -f ((Parents 'HEAD') -eq 2), (Subject 'HEAD'))

    # REBASE: check out topic, rebase it onto main
    $s1 = Drive $id $frame { Post-Cmd $frame (Cid 'CM_CHECKOUT') } @(1) -Fill { param($w) [void](Set-Combo $w 'topic') }
    [void](Wait-Until { (Head-Branch) -eq 'topic' } 10); Refresh-Wait $frame
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_REBASE') } @(1, 1) -Fill { param($w) [void](Set-Combo $w 'main') }
    $ok = Wait-Until { (GQ @('merge-base', 'topic', 'main')) -eq (Rev 'main') -and (Subject 'topic') -eq 'Topic one' } 10
    Row 'REBASE' 'Rebase topic onto main' (V ($ok -and (Head-Branch) -eq 'topic')) ("merge-base = main {0}; HEAD '{1}'; windows: {2}" -f $ok, (Head-Branch), (J ($s1 + $s)))

    # STASH: a changed t.txt stashed with a message; POP brings it back
    Refresh-Wait $frame
    [IO.File]::WriteAllText("$Work\t.txt", "stashed change`n", $Enc)
    Refresh-Wait $frame
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_STASH') } @(1) -Fill { param($w) [void](Set-Edit $w 'probe stash') }
    $ok = Wait-Until { (GQ @('stash', 'list')) -like '*probe stash*' -and (Read-Work 't.txt') -eq "topic`n" } 10
    Row 'STASH' 'Stash a change' (V $ok) ("stash list '{0}'; t.txt '{1}'; dialog: {2}" -f (GQ @('stash', 'list')), (Esc (Read-Work 't.txt')), (J $s))
    Refresh-Wait $frame
    $known = @(Get-Tops $id)
    Post-Cmd $frame (Cid 'CM_STASHPOP')
    $q = Wait-NewWin $id $known 2
    $qd = if ($q -ne [IntPtr]::Zero) { WinDesc $q } else { '' }
    if ($q -ne [IntPtr]::Zero) { Press $q 1 }
    $ok = Wait-Until { (Read-Work 't.txt') -eq "stashed change`n" -and -not (GQ @('stash', 'list')) } 10
    Idle $frame
    Row 'STASH-POP' 'Pop the stash' (V $ok) ("t.txt '{0}'; stash list '{1}'; window '{2}'" -f (Esc (Read-Work 't.txt')), (GQ @('stash', 'list')), (Tail $qd 120))

    # REPO-SETTINGS: the dialog opens (remotes, identity); Cancel
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_REPOSETTINGS') } @(2)
    Row 'REPO-SETTINGS' 'Repository Settings opens' (V ((J $s) -notlike '*<no window>*')) ("dialog: {0}" -f (J $s))
    [void](Snap $frame 'history_end')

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
    [IO.File]::WriteAllLines((Join-Path $ShotDir 'debug_output_i4.txt'), [string[]]$dbg)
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
