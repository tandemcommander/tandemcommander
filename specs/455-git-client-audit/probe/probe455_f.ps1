<#
.SYNOPSIS
    Feature 455 probe, part F: the three MUST findings of the first independent review.

.DESCRIPTION
    Rows:
    - M1-MODALTAB: tabs B and A (A active). In A, Reset Hard to the parent commit; its "what is
      lost" read is slowed (wrapper, 6 s). Meanwhile the probe switches to B and opens B's Discard
      question for a.txt. The reset's read ends under that question: after - the window stays on
      B and A's question waits; Yes to Discard: B's a.txt is restored; then A's question shows in
      A's tab (Cancel) and A's change is kept; before - the window switched to A and Discard ran
      in A (A's change lost); in review round 1's build A's question came over B's (FAIL too).
    - T1-OPENUNDERQ (review round 2): B shown; C opened from the panel with a slow discovery;
      B's Discard question opens meanwhile: the window stays on B, Discard acts on B, C's tab opens
      after the question; before - C became the active tab under the question, Discard ran in C.
    - P7-OWNERCONFIG (review round 2, second program run): Trust in the ownership question while
      the safe.directory read is slow: the Git window answers WM_NULL; before - the read ran on
      the window's thread.
    - M2-RESOLVEUNDO: a merge stopped on a conflict in c.txt; Use Mine, then Undo: the conflict is
      back (c.txt unmerged, its markers in the file); before - Undo was refused (the index tree of
      an unmerged index cannot be written, D9's gate refused the whole undo).
    - M3-RESETSUB: a submodule "sub" with an uncommitted line, submodule.recurse=true; Reset Hard
      to the parent commit: the submodule's line is kept; before - `reset --hard` recursed into the
      submodule and the line was gone.
    - H4-SUBSTFOCUS (review round 2): the panel shows the root of a SUBST drive for the fixtures'
      folder and the repository folder f_h4 is focused there; Ctrl+Shift+G: Git names the top level
      by its real path (C:\...\f_h4), the focused folder is Q:\f_h4 - after: the same folder by
      identity, the repository opens; before: compared as text (_wcsicmp), the New Tab page.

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
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot 'shots_f' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
. (Join-Path $PSScriptRoot 'probe455_lib.ps1')
$script:ReportsAtStart = @(Reports)
Out ("Exe: {0}; gitclient.spl {1}" -f $Exe, (Get-FileHash -LiteralPath (Join-Path (Split-Path $Exe) 'plugins\gitclient\gitclient.spl')).Hash.Substring(0, 16))

$Names = @('f_m1a', 'f_m1b', 'f_m2', 'f_m3', 'f_m3sub', 'f_h4', 'f_t4b', 'f_t4c', 'f_own')
$subst = $null
function FX([string]$n) { return (Join-Path $FxBase $n) }
function Slow-Sleeps { return @(SlowLog-Lines | Where-Object { $_ -match '^\S+ sleep (\d+) ' }) }
function Wait-Sleep([int]$Before, [double]$Seconds = 10) { return (Wait-Until { (Slow-Sleeps).Count -gt $Before } $Seconds) }
function Read-F([string]$Path) { if (Test-Path -LiteralPath $Path) { return [IO.File]::ReadAllText($Path) }; return '<missing>' }
function Make-Fixtures {
    # M1: two repositories with a changed a.txt; A has two commits
    $d = FX 'f_m1a'; New-Repo $d; WriteF "$d\b.txt" "b`n"; Commit $d 'Second'; WriteF "$d\a.txt" "A change`n"
    $d = FX 'f_m1b'; New-Repo $d; WriteF "$d\a.txt" "B change`n"
    # M2: a merge stopped on a conflict in c.txt
    $d = FX 'f_m2'; New-Repo $d
    WriteF "$d\c.txt" "base`n"; Commit $d 'C base'
    G $d @('checkout', '-q', '-b', 'other') | Out-Null; WriteF "$d\c.txt" "theirs`n"; Commit $d 'C theirs'
    G $d @('checkout', '-q', 'main') | Out-Null; WriteF "$d\c.txt" "mine`n"; Commit $d 'C mine'
    $ErrorActionPreference = 'Continue'; & $RealGit -C $d merge -q other 2>&1 | Out-Null; $ErrorActionPreference = 'Stop'
    if (-not (Test-Path -LiteralPath "$d\.git\MERGE_HEAD")) { throw 'M2 fixture: no conflict' }
    # M3: a submodule with an uncommitted line, submodule.recurse=true, two parent commits
    $sub = FX 'f_m3sub'; New-Repo $sub
    $d = FX 'f_m3'; New-Repo $d
    G $d @('-c', 'protocol.file.allow=always', 'submodule', 'add', '--quiet', ('file://' + ($sub -replace '\\', '/')), 'sub') | Out-Null; Commit $d 'add sub'
    WriteF "$d\b.txt" "b`n"; Commit $d 'Second'
    G $d @('config', 'submodule.recurse', 'true') | Out-Null
    WriteF "$d\sub\a.txt" "a`nuncommitted line`n"
    # H4: a plain repository
    New-Repo (FX 'f_h4')
    # T1-OPENUNDERQ: B shown, C opened from the panel; both with a changed a.txt
    $d = FX 'f_t4b'; New-Repo $d; WriteF "$d\a.txt" "B change`n"
    $d = FX 'f_t4c'; New-Repo $d; WriteF "$d\a.txt" "C change`n"
    # P7-OWNERCONFIG: a plain repository (Git is told it has another owner)
    New-Repo (FX 'f_own')
}
# opens the Reset dialog on the history row of $Target, chooses Hard and OK; the dialog text or ''
function Start-ResetHard([int]$Id, [IntPtr]$Frame, [string]$Target) {
    for ($k = 0; $k -le 3; $k++) {
        Select-HistRow $Frame $k
        $known = @(Get-Tops $Id)
        Post-Cmd $Frame (Cid 'CM_RESET')
        $w = Wait-NewWin $Id $known 5
        if ($w -eq [IntPtr]::Zero) { continue }
        $d = WinDesc $w
        if ($d -like ('*' + $Target.Substring(0, 7) + '*')) {
            $h = Find-Button $w 'Hard*'; if ($h -ne [IntPtr]::Zero) { [void][Drv098f]::Send($h, 0x00F5, 0, 0, 5000) }
            Press $w 1
            return $d
        }
        Press $w 2
    }
    return ''
}

$fails = 0
$regFile = Join-Path $env:TEMP ('tc455f_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg; $env:GIT_CONFIG_NOSYSTEM = '1'
    $env:TC455_CTL = $CtlFile; $env:TC455_SLOW_LOG = $SlowLog; $env:TC455_REAL_GIT = $RealGit
    Fx-Reset $Names
    Set-Ctl @()
    [void](Build-Helpers)
    Make-Fixtures
    Out ("Fixtures under {0}" -f $FxBase)

    Set-Config
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    Set-GcOptions @{ RestoreTabs = 0; BackgroundFetch = 0; QuickSync = 0; ConfirmHarmless = 0 } @{ GitPath = (Join-Path $BinDir 'git.exe') }
    $StartDir = FX 'f_m1b'
    $id = Start-Tc (FX 'f_m1b')
    Start-Sleep -Milliseconds 1000

    # ---- M1-MODALTAB
    $a = FX 'f_m1a'; $b = FX 'f_m1b'
    $r = Open-Repo $id $b; $frame = $r[0]; if ($frame -eq [IntPtr]::Zero) { throw 'no Git window' }
    [Tc449]::Size($frame, 1280, 800)
    $r = Open-Repo $id $a
    $aHead = Rev $a 'HEAD'; $tgt = Rev $a 'HEAD~1'
    Set-Ctl @('slow 6000 rev-list.--count.HEAD.\^')
    $n0 = (Slow-Sleeps).Count
    $dlg = Start-ResetHard $id $frame $tgt
    $slept = Wait-Sleep $n0 8
    Post-Cmd $frame (Cid 'CM_NEXTTAB'); Start-Sleep -Milliseconds 700
    $titleSwitched = Frame-Title $frame
    Post-Cmd $frame (Cid 'CM_FILESTATUS'); Start-Sleep -Milliseconds 400
    [void](Select-Row $frame 'IDW_UNSTAGED' 0)
    $known = @(Get-Tops $id)
    Post-Cmd $frame (Cid 'CM_DISCARD')
    $qDiscard = Wait-NewWin $id $known 5; $dDiscard = ''
    if ($qDiscard -ne [IntPtr]::Zero) { $known += $qDiscard; $dDiscard = WinDescL $qDiscard }
    # the reset's read ends while Discard's question is open (before: A's question over B's; since
    # review round 2: none - it waits)
    $qReset = Wait-NewWin $id $known 12; $titleQ = Frame-Title $frame; $dReset = ''
    Set-Ctl @()
    if ($qReset -ne [IntPtr]::Zero) { $known += $qReset; $dReset = WinDescL $qReset; Press $qReset 2 } # Cancel the reset
    if ($qDiscard -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($qDiscard)) { Press $qDiscard 1 }       # Discard
    # a reset question held until now shows in A's tab: Cancel
    $qLater = Wait-NewWin $id $known 8; $titleLater = ''; $dLater = ''
    if ($qLater -ne [IntPtr]::Zero) { $known += $qLater; $titleLater = Frame-Title $frame; $dLater = WinDescL $qLater; Press $qLater 2 }
    $more = Collect $id $known 4 2
    Idle $frame
    $aText = Read-F "$a\a.txt"; $bText = Read-F "$b\a.txt"
    $resetAsked = $dReset -like '*Reset Hard*' -or $dLater -like '*Reset Hard*'
    Row 'M1-MODALTAB' "A's reset read ends under B's Discard question: the window stays on B; Discard acts on B; A's question comes after it, in A; A's change kept" (V ($slept -and $titleSwitched -like 'f_m1b *' -and $titleQ -like 'f_m1b *' -and $qReset -eq [IntPtr]::Zero -and $titleLater -like 'f_m1a *' -and $dLater -like '*Reset Hard*' -and $dDiscard -ne '' -and $aText -eq "A change`n" -and $bText -eq "a`n" -and (Rev $a 'HEAD') -eq $aHead)) ("slow read {0}; reset dialog '{1}'; after the switch '{2}'; while Discard's question was open: title '{3}', reset question '{4}'; after it: title '{5}', reset question '{6}'; A a.txt '{7}'; B a.txt '{8}'; A HEAD unchanged {9}; discard question {10}; then {11}" -f $slept, (Tail $dlg 80), (Esc $titleSwitched), (Esc $titleQ), (Tail $dReset 120), (Esc $titleLater), (Tail $dLater 120), (Esc $aText), (Esc $bText), ((Rev $a 'HEAD') -eq $aHead), (Tail $dDiscard 120), (J $more))

    # ---- T1-OPENUNDERQ: a repository opened from the panel; its discovery (slow) ends under B's
    # Discard question
    $b2 = FX 'f_t4b'; $c2 = FX 'f_t4c'
    $r = Open-Repo $id $b2
    Set-Ctl @('slow 6000 rev-parse.--show-prefix')
    $n0 = (Slow-Sleeps).Count
    [void](Do-ChangeDir $id $c2)
    [void](Open-GitFromPanel $id (Get-LeftList $id))
    $slept = Wait-Sleep $n0 8
    Post-Cmd $frame (Cid 'CM_FILESTATUS'); Start-Sleep -Milliseconds 400
    [void](Select-Row $frame 'IDW_UNSTAGED' 0)
    $known = @(Get-Tops $id)
    Post-Cmd $frame (Cid 'CM_DISCARD')
    $q = Wait-NewWin $id $known 5; $dq = ''
    if ($q -ne [IntPtr]::Zero) { $known += $q; $dq = WinDescL $q }
    Set-Ctl @()
    [void](Wait-Until { @(SlowLog-Lines | Where-Object { $_ -match 'show-prefix' }).Count -gt 0 -and (Slow-Sleeps).Count -gt $n0 } 2)
    Start-Sleep -Seconds 8 # the discovery ends (and its tab would open) under the question
    $titleQ = Frame-Title $frame
    if ($q -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($q)) { Press $q 1 } # Discard
    $more = @(Collect $id $known 5 2)
    Idle $frame; Start-Sleep -Milliseconds 800
    $bText = Read-F "$b2\a.txt"; $cText2 = Read-F "$c2\a.txt"; $titleAfter = Frame-Title $frame
    Row 'T1-OPENUNDERQ' 'a repository opened while B''s Discard question is open: the tab waits; Discard acts on B; C opens afterwards' (V ($slept -and $titleQ -like 'f_t4b *' -and $bText -eq "a`n" -and $cText2 -eq "C change`n" -and $titleAfter -like 'f_t4c *')) ("slow discovery {0}; at the question '{1}'; afterwards '{2}'; B a.txt '{3}'; C a.txt '{4}'; question {5}; then {6}" -f $slept, (Esc $titleQ), (Esc $titleAfter), (Esc $bText), (Esc $cText2), (Tail $dq 120), (J $more))

    # ---- M2-RESOLVEUNDO
    $d = FX 'f_m2'
    $r = Open-Repo $id $d
    Post-Cmd $frame (Cid 'CM_FILESTATUS'); Start-Sleep -Milliseconds 500
    $ul = Kid $frame (Cid 'IDW_UNSTAGED'); SendKey $ul 0x24; Start-Sleep -Milliseconds 300
    $s1 = Drive $id $frame { Post-Cmd $frame (Cid 'CM_USEMINE') } @(1)
    $resolved = Wait-Until { (Read-F "$d\c.txt") -eq "mine`n" -and -not (GQ $d @('diff', '--name-only', '--diff-filter=U')) } 10
    Idle $frame; Refresh-Wait $frame
    $s2 = Drive $id $frame { Post-Cmd $frame (Cid 'CM_UNDO') } @(1, 1) 5
    Idle $frame
    $unmerged = GQ $d @('ls-files', '-u', '--', 'c.txt')
    $cText = Read-F "$d\c.txt"
    Row 'M2-RESOLVEUNDO' 'Use Mine on a conflicted file, then Undo: the conflict is back' (V ($resolved -and $unmerged -ne '' -and $cText -like '*<<<<<<<*')) ("resolved {0}; after Undo unmerged '{1}'; c.txt '{2}'; windows: {3}" -f $resolved, (Tail $unmerged 120), (Tail $cText 120), (J ($s1 + $s2)))

    # ---- M3-RESETSUB
    $d = FX 'f_m3'
    $r = Open-Repo $id $d
    $tgt = Rev $d 'HEAD~1'
    $known = @(Get-Tops $id)
    $dlg = Start-ResetHard $id $frame $tgt
    $s = @(Collect $id $known 8 1)
    Idle $frame
    $subText = Read-F "$d\sub\a.txt"
    Row 'M3-RESETSUB' 'Reset Hard with submodule.recurse=true: the submodule''s uncommitted line is kept' (V ($dlg -ne '' -and (Rev $d 'HEAD') -eq $tgt -and $subText -like '*uncommitted line*')) ("reset done {0}; sub\a.txt '{1}'; windows: {2}" -f ((Rev $d 'HEAD') -eq $tgt), (Esc $subText), (J $s))

    # ---- H4-SUBSTFOCUS
    $letter = Free-DriveLetter
    if ($letter) { cmd.exe /c "subst ${letter}: $FxBase" | Out-Null; $subst = $letter }
    if (-not $letter -or -not (Test-Path -LiteralPath "${letter}:\f_h4")) { Row-ND 'H4-SUBSTFOCUS' 'the focused folder is the root by identity' 'no free drive letter for SUBST' }
    else {
        $gitTop = GQ "${letter}:\f_h4" @('rev-parse', '--show-toplevel')
        [void](Do-ChangeDir $id "${letter}:\f_h4")
        $list = Get-LeftList $id
        SendKey $list 0x08; Start-Sleep -Milliseconds 800 # Backspace: up to the drive's root, f_h4 focused
        $loc = Get-Loc $id
        $known = @(Get-Tops $id)
        $tabs0 = P $frame 'Tabs'
        [void](Open-GitFromPanel $id (Get-LeftList $id))
        $seen = @(); $title = ''
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 8) {
            $w = Wait-NewWin $id $known 0.5
            if ($w -ne [IntPtr]::Zero -and $w -ne $frame) { $known += $w; $seen += (WinDescL $w); Press $w 2 }
            $title = Frame-Title $frame
            if ($title -like 'f_h4 *') { break }
        }
        Start-Sleep -Milliseconds 500; $title = Frame-Title $frame
        Row 'H4-SUBSTFOCUS' 'panel at the root of a SUBST drive, the repository folder focused: Ctrl+Shift+G opens it' (V ($loc.TrimEnd('\') -ieq "${letter}:" -and $title -like 'f_h4 *')) ("panel at '{0}'; Git's top level '{1}'; tabs before {2}; window title '{3}'; windows: {4}" -f $loc, $gitTop, $tabs0, (Esc $title), (J $seen))
    }
    End-Program $id 'F1'
    if ($subst) { cmd.exe /c "subst ${subst}: /d" | Out-Null; $subst = $null }

    # ==== run 2: P7-OWNERCONFIG - Git reports another owner; Trust in the ownership question with
    # a slow `config --global --get-all safe.directory`: the Git window answers meanwhile
    $StartDir = FX 'f_own'
    $ErrorActionPreference = 'Continue'; & $RealGit config --global --unset-all safe.directory 2>$null | Out-Null; $ErrorActionPreference = 'Stop'
    $env:GIT_TEST_ASSUME_DIFFERENT_OWNER = '1'
    try { $id = Start-Tc (FX 'f_own') } finally { $env:GIT_TEST_ASSUME_DIFFERENT_OWNER = $null }
    Start-Sleep -Milliseconds 1000
    $known = @(Get-Tops $id)
    [void](Open-GitFromPanel $id (Get-LeftList $id))
    $frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $id; $script:frame -ne [IntPtr]::Zero } 10)
    if ($frame -ne [IntPtr]::Zero) { $known += $frame }
    $q = [IntPtr]::Zero; $dq = ''
    [void](Wait-Until { $w = Wait-NewWin $id $known 0.5; if ($w -ne [IntPtr]::Zero) { $script:known += $w; if ((WinDescL $w) -match 'safe|owner') { $script:q = $w; return $true } }; return $false } 12)
    $slept = $false; $alive = $false
    if ($q -ne [IntPtr]::Zero) {
        $dq = WinDescL $q
        Set-Ctl @('slow 5000 config.--global.--get-all.safe\.directory')
        $n0 = (Slow-Sleeps).Count
        Post-Cmd $q 1 # Trust (Validate reads and adds the safe.directory entry)
        $slept = Wait-Sleep $n0 8
        Start-Sleep -Milliseconds 400
        $alive = Ping $frame 1000
        Set-Ctl @()
    }
    $seen = @(); $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 15) {
        $w = Wait-NewWin $id $known 0.5
        if ($w -ne [IntPtr]::Zero -and $w -ne $frame) { $known += $w; $seen += (WinDescL $w); Press $w 1 }
        if ($frame -ne [IntPtr]::Zero -and (Frame-Title $frame) -like 'f_own *' -and $sw.Elapsed.TotalSeconds -gt 4) { break }
    }
    $entries = @((GQ $FxBase @('config', '--global', '--get-all', 'safe.directory')) -split "`n" | Where-Object { $_ })
    Row 'P7-OWNERCONFIG' 'Trust in the ownership question with a slow safe.directory read: the Git window answers, the repository opens' (V ($slept -and $alive -and $entries.Count -eq 1 -and $frame -ne [IntPtr]::Zero -and (Frame-Title $frame) -like 'f_own *')) ("question '{0}'; slow call seen {1}; WM_NULL answered {2}; safe.directory entries {3}; title '{4}'; then {5}" -f (Tail $dq 120), $slept, $alive, $entries.Count, (Esc (Frame-Title $frame)), (J $seen))
    End-Program $id 'F2'
    $ErrorActionPreference = 'Continue'; & $RealGit config --global --unset-all safe.directory 2>$null | Out-Null; $ErrorActionPreference = 'Stop'
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    Set-Ctl @()
    if ($subst) { cmd.exe /c "subst ${subst}: /d" | Out-Null }
    $env:GIT_CONFIG_GLOBAL = $oldGlobal; $env:GIT_CONFIG_NOSYSTEM = $null
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Children $p; Kill-Mine $p } }
    [void](Restore-Reg $regFile $existed)
    Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Row 'BUGREPORTS-F' 'bug reports written during the run' (V ($newReports.Count -eq 0)) ("{0} new: {1}" -f $newReports.Count, ($newReports -join ', '))
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails }
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows
