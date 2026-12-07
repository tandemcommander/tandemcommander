<#
.SYNOPSIS
    Feature 455 probe, part F: the three MUST findings of the first independent review.

.DESCRIPTION
    Rows:
    - M1-MODALTAB: tabs B and A (A active). In A, Reset Hard to the parent commit; its "what is
      lost" read is slowed (wrapper, 6 s). Meanwhile the probe switches to B and opens B's Discard
      question for a.txt. The reset's read ends under that question: after - the window stays on
      B (A's question is asked over B's), Cancel there, Yes to Discard: B's a.txt is restored and
      A's change is kept; before - the window switched to A and Discard ran in A (A's change lost).
    - M2-RESOLVEUNDO: a merge stopped on a conflict in c.txt; Use Mine, then Undo: the conflict is
      back (c.txt unmerged, its markers in the file); before - Undo was refused (the index tree of
      an unmerged index cannot be written, D9's gate refused the whole undo).
    - M3-RESETSUB: a submodule "sub" with an uncommitted line, submodule.recurse=true; Reset Hard
      to the parent commit: the submodule's line is kept; before - `reset --hard` recursed into the
      submodule and the line was gone.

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

$Names = @('f_m1a', 'f_m1b', 'f_m2', 'f_m3', 'f_m3sub')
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
    $qReset = Wait-NewWin $id $known 15; $titleQ = Frame-Title $frame; $dReset = ''
    Set-Ctl @()
    if ($qReset -ne [IntPtr]::Zero) { $known += $qReset; $dReset = WinDescL $qReset; Press $qReset 2 } # Cancel the reset
    if ($qDiscard -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($qDiscard)) { Press $qDiscard 1 }       # Discard
    $more = Collect $id $known 4 1
    Idle $frame
    $aText = Read-F "$a\a.txt"; $bText = Read-F "$b\a.txt"
    Row 'M1-MODALTAB' "A's reset read ends under B's Discard question: the window stays on B; Discard acts on B, A's change kept" (V ($slept -and $titleSwitched -like 'f_m1b *' -and $titleQ -like 'f_m1b *' -and $dDiscard -ne '' -and $aText -eq "A change`n" -and $bText -eq "a`n" -and (Rev $a 'HEAD') -eq $aHead)) ("slow read {0}; reset dialog '{1}'; after the switch '{2}'; at A's question '{3}'; A a.txt '{4}'; B a.txt '{5}'; A HEAD unchanged {6}; discard question {7}; reset question {8}; then {9}" -f $slept, (Tail $dlg 80), (Esc $titleSwitched), (Esc $titleQ), (Esc $aText), (Esc $bText), ((Rev $a 'HEAD') -eq $aHead), (Tail $dDiscard 160), (Tail $dReset 200), (J $more))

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
    End-Program $id 'F1'
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    Set-Ctl @()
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
