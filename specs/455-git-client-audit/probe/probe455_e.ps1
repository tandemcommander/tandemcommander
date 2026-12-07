<#
.SYNOPSIS
    Feature 455 probe, part E: the rows whose first form passed on the negative control too
    (the defect's condition was not built) and the shell-call row that needed a seam.

.DESCRIPTION
    Rows:
    - D10-DELETED: the branch left by a checkout is deleted and a tracked, changed file carries
      its name; Undo of the checkout - after: refused by Git, the file's change kept; before
      (`checkout --end-of-options <old>`): Git takes the name as a path and the change is gone.
    - H2-INSIDEGIT: Git reports another owner (GIT_TEST_ASSUME_DIFFERENT_OWNER=1) and the Git
      window is opened from inside the repository's .git folder: one question, one
      safe.directory entry, the repository opens - before, the question came again for .git and
      each answer added the entry again.
    - P3-FORCEDWRITE: a slow write (Stash, the wrapper sleeps 30 s first) runs; the main window is
      closed, the plug-in's question answered Cancel Closing, the core's force-unload question
      Yes: the program ends with code 0 and no Git process of the run is left - before, the
      write's process outlived the program (Release(force) never ended a write).
    - P8-BIGDIFFMEM: a diff of about 170 MB: the window answers and the program's peak working set
      grows by less than 150 MB while it is read - before, the whole output was read (256 MiB cap).
    - P9-SHELLSCOPE: with the Debug-only seam TC455_SHELL_DELAY_MS (gcwidgets.cpp
      GcProbeShellCall) the Explorer command pumps messages for 3 s; WM_CLOSE is posted to the Git
      window 0.5 s into it: the window is still alive after the call (seam log "alive=1") and
      closes afterwards. The negative control for this row is the 455 plug-in with the
      CGcModalScope of CM_EXPLORER removed (the seam does not exist before 455).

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
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot 'shots_e' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
. (Join-Path $PSScriptRoot 'probe455_lib.ps1')
$script:ReportsAtStart = @(Reports)
Out ("Exe: {0}; gitclient.spl {1}" -f $Exe, (Get-FileHash -LiteralPath (Join-Path (Split-Path $Exe) 'plugins\gitclient\gitclient.spl')).Hash.Substring(0, 16))

$Names = @('e_d10', 'e_own', 'e_p3', 'e_p8', 'e_p9')
$ShellLog = $FxBase + '\shell.log'
function FX([string]$n) { return (Join-Path $FxBase $n) }
function Slow-Sleeps { return @(SlowLog-Lines | Where-Object { $_ -match '^\S+ sleep (\d+) ' }) }
function Wait-Sleep([int]$Before, [double]$Seconds = 10) { return (Wait-Until { (Slow-Sleeps).Count -gt $Before } $Seconds) }
function Make-Fixtures {
    # D10: on branch "old"; branch "feat" has a tracked file named "old"
    $d = FX 'e_d10'; New-Repo $d
    G $d @('checkout', '-q', '-b', 'old') | Out-Null
    G $d @('checkout', '-q', '-b', 'feat') | Out-Null
    WriteF "$d\old" "committed`n"; Commit $d 'A file named old'
    G $d @('checkout', '-q', 'old') | Out-Null
    # H2: a plain repository
    $d = FX 'e_own'; New-Repo $d
    # P3: a change to stash
    $d = FX 'e_p3'; New-Repo $d; WriteF "$d\a.txt" "changed`n"
    # P8: about 85 MB per version, every line changed (the diff about 170 MB)
    $d = FX 'e_p8'; New-Repo $d
    $n = 1700000
    $sb = New-Object Text.StringBuilder (60 * $n); for ($i = 0; $i -lt $n; $i++) { [void]$sb.Append(('line {0:0000000} of the very large file, version one`n' -f $i)) }
    [IO.File]::WriteAllText("$d\big.txt", $sb.ToString(), $Enc); $sb = $null; Commit $d 'Big'
    $sb = New-Object Text.StringBuilder (60 * $n); for ($i = 0; $i -lt $n; $i++) { [void]$sb.Append(('LINE {0:0000000} OF THE VERY LARGE FILE, VERSION TWO`n' -f $i)) }
    [IO.File]::WriteAllText("$d\big.txt", $sb.ToString(), $Enc); $sb = $null
    [GC]::Collect()
    # P9: a plain repository
    $d = FX 'e_p9'; New-Repo $d
}

$fails = 0
$regFile = Join-Path $env:TEMP ('tc455e_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg; $env:GIT_CONFIG_NOSYSTEM = '1'
    $env:TC455_CTL = $CtlFile; $env:TC455_SLOW_LOG = $SlowLog; $env:TC455_REAL_GIT = $RealGit
    Fx-Reset $Names
    if (Test-Path -LiteralPath $ShellLog) { Remove-Item -LiteralPath $ShellLog -Force }
    [void](Build-Helpers)
    Make-Fixtures
    Out ("Fixtures under {0}" -f $FxBase)

    Set-Config
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    Set-GcOptions @{ RestoreTabs = 0; BackgroundFetch = 0; QuickSync = 0; ConfirmHarmless = 0 } @{ GitPath = (Join-Path $BinDir 'git.exe') }

    # ==== run 1: D10, P8, P9 (the shell seam is in the program's environment)
    $env:TC455_SHELL_DELAY_MS = '3000'; $env:TC455_SHELL_LOG = $ShellLog
    $StartDir = FX 'e_d10'
    try { $id = Start-Tc (FX 'e_d10') } finally { $env:TC455_SHELL_DELAY_MS = $null; $env:TC455_SHELL_LOG = $null }
    Start-Sleep -Milliseconds 1000

    # ---- D10-DELETED
    $d = FX 'e_d10'
    $r = Open-Repo $id $d; $frame = $r[0]; if ($frame -eq [IntPtr]::Zero) { throw 'no Git window' }
    [Tc449]::Size($frame, 1280, 800)
    $s1 = Drive $id $frame { Post-Cmd $frame (Cid 'CM_CHECKOUT') } @(1, 1) 4 -Fill { param($w) [void](Set-Combo $w 'feat') }
    $h1 = GQ $d @('symbolic-ref', '--short', '-q', 'HEAD')
    G $d @('branch', '-D', 'old') | Out-Null
    WriteF "$d\old" "my uncommitted change`n"
    Refresh-Wait $frame
    $s2 = Drive $id $frame { Post-Cmd $frame (Cid 'CM_UNDO') } @(1, 1) 4
    Start-Sleep -Milliseconds 500
    $text = [IO.File]::ReadAllText("$d\old")
    $undoRun = @(SlowLog-Lines | Where-Object { $_ -match 'e_d10' -and $_ -match ' (switch|checkout) ' } | Select-Object -Last 1)
    Row 'D10-DELETED' 'checkout feat, branch old deleted, a changed file named old: Undo keeps the change' (V ($h1 -eq 'feat' -and $text -eq "my uncommitted change`n")) ("after checkout '{0}'; file old '{1}'; last run '{2}'; windows: {3}" -f $h1, (Esc $text), (Tail ($undoRun -join '') 200), (J ($s1 + $s2)))
    Close-Top $frame

    # ---- S6-LFSCWD: the detection's "version" / "lfs version" runs (at the first window) start in
    # the folder of git.exe, not in the program's current folder (a repository whose configuration
    # "git lfs version" would read)
    $ver = @(SlowLog-Lines | Where-Object { $_ -match ' start \d+ \[[^\]]*\] (lfs )?version' })
    $dirs = @($ver | ForEach-Object { if ($_ -match ' start \d+ \[([^\]]*)\]') { $matches[1] } })
    $bad = @($dirs | Where-Object { $_.TrimEnd('\') -ine $BinDir })
    if ($ver.Count -eq 0) { Row-ND 'S6-LFSCWD' 'the version runs start in the folder of git.exe' 'no version run of the wrapper was logged (the detection ran before the wrapper was the Git path?)' }
    else { Row 'S6-LFSCWD' 'the version runs start in the folder of git.exe, not the program''s current folder' (V ($bad.Count -eq 0)) ("{0} version runs; folders: {1} (want {2})" -f $ver.Count, (($dirs | Select-Object -Unique) -join ', '), $BinDir) }

    # ---- P8-BIGDIFFMEM
    $r = Open-Repo $id (FX 'e_p8') @() 40; $frame = $r[0]
    $proc = Get-Process -Id $id; $proc.Refresh(); $ws0 = $proc.WorkingSet64; $peak0 = $proc.PeakWorkingSet64
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $dw = Open-Diff $id $frame 'IDW_UNSTAGED' 0
    [void](Wait-Until { $dw -ne [IntPtr]::Zero -and [Tc449]::Prop($dw, 'TcGit.Rows') -gt 0 } 60); $sec = $sw.Elapsed.TotalSeconds
    $alive = if ($dw -ne [IntPtr]::Zero) { Ping $dw 1000 } else { $false }
    $drows = if ($dw -ne [IntPtr]::Zero) { [Tc449]::Prop($dw, 'TcGit.Rows') } else { -1 }
    Start-Sleep -Seconds 2
    $proc.Refresh(); $peak1 = $proc.PeakWorkingSet64
    $growth = ([Math]::Max($peak1, $peak0) - $ws0) / 1MB
    if ($peak1 -le $peak0) { $growth = 0 } # (no new peak: the read stayed below the earlier one)
    $shot = if ($dw -ne [IntPtr]::Zero) { Snap $dw 'p8_bigdiffmem' } else { '' }
    if ($dw -ne [IntPtr]::Zero) { Close-Top $dw }
    Row 'P8-BIGDIFFMEM' 'a 170 MB diff: the window answers, the peak working set grows < 150 MB' (V ($dw -ne [IntPtr]::Zero -and $alive -and $growth -lt 150)) ("diff window {0}; rows {1} after {2:N1} s; WM_NULL {3}; working set before {4:N0} MB, peak before {5:N0} MB, peak after {6:N0} MB, growth {7:N0} MB; {8}" -f ($dw -ne [IntPtr]::Zero), $drows, $sec, $alive, ($ws0 / 1MB), ($peak0 / 1MB), ($peak1 / 1MB), $growth, $shot)
    Close-Top $frame

    # ---- P9-SHELLSCOPE
    $r = Open-Repo $id (FX 'e_p9'); $frame = $r[0]
    $dbgErr = [Tc449Dbg]::Start($id)
    Post-Cmd $frame (Cid 'CM_EXPLORER')
    Start-Sleep -Milliseconds 500
    [void][Drv098f]::PostMessageW($frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    $logged = Wait-Until { (Test-Path -LiteralPath $ShellLog) -and (Read-Shared $ShellLog) -match 'alive=' } 8
    $closed = Wait-Until { -not [Drv098f]::IsWindow($frame) } 5
    $running = Test-Alive $id
    $dbg = @([Tc449Dbg]::Stop())
    [IO.File]::WriteAllLines((Join-Path $ShotDir 'debug_output_E_p9.txt'), [string[]]$dbg)
    $slog = if (Test-Path -LiteralPath $ShellLog) { (Read-Shared $ShellLog).Trim() } else { '' }
    $fatal = Fatal-Win $id
    Row 'P9-SHELLSCOPE' 'WM_CLOSE during a shell call (seam, 3 s): the window outlives the call, closes after it' (V ($logged -and $slog -eq 'alive=1' -and $closed -and $running -and -not $fatal)) ("seam log '{0}'; window closed after {1}; program running {2}; fatal '{3}'; {4} debug lines" -f (Esc $slog), $closed, $running, $fatal, $dbg.Count)
    if (Test-Alive $id) { End-Program $id 'E1' } else { Row 'EXIT-E1' 'program exit' 'FAIL' ("the program ended during the row: exit code {0}" -f (ExitCodeOf $id)) }

    # ==== run 2: H2 - Git reports another owner for every repository; opened from inside .git
    $StartDir = FX 'e_own'
    $env:GIT_TEST_ASSUME_DIFFERENT_OWNER = '1'
    try { $id = Start-Tc ((FX 'e_own') + '\.git') } finally { $env:GIT_TEST_ASSUME_DIFFERENT_OWNER = $null }
    Start-Sleep -Milliseconds 1000
    $known = @(Get-Tops $id)
    [void](Open-GitFromPanel $id (Get-LeftList $id))
    $frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $id; $script:frame -ne [IntPtr]::Zero } 10)
    $seen = @(); $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 20) {
        $w = Wait-NewWin $id $known 0.5
        if ($w -ne [IntPtr]::Zero -and $w -ne $frame) { $known += $w; $seen += (WinDescL $w); Press $w 1 }
        elseif ($w -eq $frame) { $known += $w }
        if ($frame -ne [IntPtr]::Zero -and (Frame-Title $frame) -like 'e_own *' -and $sw.Elapsed.TotalSeconds -gt 8) { break }
        if (@($seen).Count -ge 4) { break } # (the question loops: stop answering)
    }
    $owners = @($seen | Where-Object { $_ -match 'safe' -or $_ -match 'owner' }).Count
    $entries = @((GQ $FxBase @('config', '--global', '--get-all', 'safe.directory')) -split "`n" | Where-Object { $_ })
    $title = if ($frame -ne [IntPtr]::Zero) { Frame-Title $frame } else { '' }
    Row 'H2-INSIDEGIT' 'opened from inside .git of a repository owned by another user: one question, one entry, the repository opens' (V ($owners -eq 1 -and $entries.Count -eq 1 -and $title -like 'e_own *')) ("ownership questions {0}; safe.directory entries {1} ({2}); title '{3}'; windows: {4}" -f $owners, $entries.Count, ($entries -join ', '), (Esc $title), (J $seen))
    End-Program $id 'E2'
    G $FxBase @('config', '--global', '--unset-all', 'safe.directory') 2>$null | Out-Null

    # ==== run 3: P3 - forced unload during a slow write
    $StartDir = FX 'e_p3'
    $id = Start-Tc (FX 'e_p3')
    Start-Sleep -Milliseconds 1000
    $r = Open-Repo $id (FX 'e_p3'); $frame = $r[0]; if ($frame -eq [IntPtr]::Zero) { throw 'no Git window (run 3)' }
    Set-Ctl @('slow 30000 stash')
    $n0 = (Slow-Sleeps).Count
    $known = @(Get-Tops $id)
    Post-Cmd $frame (Cid 'CM_STASH')
    $w = Wait-NewWin $id $known 4
    if ($w -ne [IntPtr]::Zero) { $known += $w; Start-Sleep -Milliseconds 250; [void](Set-Edit $w 'probe'); Press $w 1 }
    $slept = Wait-Sleep $n0 8
    $wrapPids = @(Slow-Sleeps | Select-Object -Skip $n0 | ForEach-Object { if ($_ -match ' sleep (\d+) ') { [int]$matches[1] } })
    $dbgErr = [Tc449Dbg]::Start($id)
    [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    $seen = @(); $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 25 -and (Test-Alive $id)) {
        $w = Wait-NewWin $id $known 0.5
        if ($w -ne [IntPtr]::Zero) {
            $known += $w; $d = WinDescL $w; $seen += $d
            if ($d -match $FatalRx) { break }
            $b = Answer-Id $w 1
            if (@([Drv098f]::Kids($w) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 6 }).Count) { $b = 6 }
            if ($d -like '*Wait for It*') { $b = 2 }
            Press $w $b
        }
    }
    $exited = Wait-Until { -not (Test-Alive $id) } 10
    Start-Sleep -Milliseconds 500
    $left = @($wrapPids | Where-Object { Get-Process -Id $_ -ErrorAction SilentlyContinue })
    foreach ($p in $left) { Stop-Process -Id $p -Force -ErrorAction SilentlyContinue }
    $dbg = @([Tc449Dbg]::Stop())
    [IO.File]::WriteAllLines((Join-Path $ShotDir 'debug_output_E_p3.txt'), [string[]]$dbg)
    Set-Ctl @()
    $code = if ($exited) { ExitCodeOf $id } else { 'still running' }
    $forceAsked = @($seen | Where-Object { $_ -match 'unload|force' }).Count -gt 0
    $stashed = GQ (FX 'e_p3') @('stash', 'list')
    Row 'P3-FORCEDWRITE' 'a slow Stash runs, the program is closed, the force-unload question answered Yes: ends, no Git process left' (V ($slept -and $forceAsked -and $exited -and $code -eq '0x00000000' -and $left.Count -eq 0 -and ((J $seen) -notmatch $FatalRx))) ("write sleeping {0}; force asked {1}; exited {2}, code {3}; wrapper runs left {4}; stash list '{5}'; windows: {6}" -f $slept, $forceAsked, $exited, $code, $left.Count, $stashed, (J $seen))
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
Row 'BUGREPORTS-E' 'bug reports written during the run' (V ($newReports.Count -eq 0)) ("{0} new: {1}" -f $newReports.Count, ($newReports -join ', '))
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails }
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows
