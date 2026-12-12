<#
.SYNOPSIS
    Feature 449 probe I1 (+ smoke of I2-I4 views): the Git window opens for the panel's
    repository, shows History / File Status / dialogs / the diff window, in Light and Dark, at the
    collapse widths of contracts/ui-layout.md; screenshots for the visual review.

.DESCRIPTION
    Fixture: %TEMP%\tc449\small - a repository built here with plain git (8 commits, a merged
    feature branch, tags, a Unicode file name, a staged change, an unstaged change, an untracked
    file). Nothing outside %TEMP%\tc449 is written except the program's registry key, which is
    exported first, restored and verified (hash) at the end.

    The Git window is opened with Ctrl+Shift+G sent to the left panel's list (modifiers in the
    shared key state, the technique of feature 444's probe - no real keyboard). Then the probe posts
    WM_COMMAND ids of the window (read from src\plugins\gitclient\gccmds.h) and sends keys to its
    lists. Screenshots are taken with PrintWindow(PW_RENDERFULLCONTENT) into -ShotDir.

    Rows:
      OPEN-<theme>       Ctrl+Shift+G opens a window of class TandemGitClientFrame titled with the repository
      NOGIT-PROC         no git.exe of the program runs while the panel only shows the folder (FR-014)
      HISTORY-<theme>    History screenshot (1280 / 1000 / 860 / 720 DIP wide)
      COMMIT-<theme>     a commit selected (details + changed files) screenshot
      STATUS-<theme>     File Status screenshot
      DIFF-<theme>       the diff window opens for the first unstaged file (Show Diff) - screenshot
      DIALOG-<name>      Options, New Branch, Repository Settings, Push, Pull, Fetch, Stash, Tag, Reset,
                         Clone, Initialize: the dialog opens (screenshot) and closes with Cancel
      CMDLOG             the command log window opens (screenshot)
      CLOSE-<theme>      the Git window closes; the program stays alive; no fatal window
    MUST run through tools\run_on_hidden_desktop.ps1. Exit code = number of FAIL rows. Pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$ShotDir,
    [string]$Themes = 'light,dark',
    [string]$Lib
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
if (-not $Lib) { $Lib = Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1' }
. $Lib
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot "shots" }
[void][IO.Directory]::CreateDirectory($ShotDir)

. (Join-Path $PSScriptRoot 'gc_probe_lib.ps1')
$script:ReportsAtStart = @(Reports)

# ---- fixture -----------------------------------------------------------------------------------
$FxRoot = $TempRoot + '\tc449'
$Small = $FxRoot + '\small'
function FxGit([string[]]$a) {
    $out = & git.exe -C $Small -c user.name=Probe -c user.email=probe@example.invalid -c core.autocrlf=false -c init.defaultBranch=main @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " failed: " + ($out -join ' ')) }
    return $out
}
function Make-Fixture {
    if (Test-Path -LiteralPath $Small) { Remove-Item -LiteralPath $Small -Recurse -Force }
    [void][IO.Directory]::CreateDirectory($Small)
    & git.exe -c init.defaultBranch=main init -q $Small | Out-Null
    FxGit @('config', 'user.name', 'Probe User') | Out-Null
    FxGit @('config', 'user.email', 'probe@example.invalid') | Out-Null
    $enc = New-Object Text.UTF8Encoding($false)
    [IO.File]::WriteAllText("$Small\README.md", "# Small`n`nA fixture of feature 449.`n", $enc)
    FxGit @('add', '-A') | Out-Null; FxGit @('commit', '-q', '-m', 'Initial commit') | Out-Null
    [void][IO.Directory]::CreateDirectory("$Small\src")
    for ($i = 1; $i -le 4; $i++) {
        $body = ''; for ($k = 1; $k -le 40; $k++) { $body += "line $k of file $i`r`n" }
        [IO.File]::WriteAllText("$Small\src\file$i.txt", $body, $enc)
        FxGit @('add', '-A') | Out-Null; FxGit @('commit', '-q', '-m', "Add file $i with forty lines of text") | Out-Null
    }
    FxGit @('tag', 'v1.0') | Out-Null
    FxGit @('checkout', '-q', '-b', 'feature/graph') | Out-Null
    [IO.File]::AppendAllText("$Small\src\file1.txt", "feature line`r`n", $enc)
    FxGit @('commit', '-q', '-am', 'Feature: extend file 1') | Out-Null
    $uni = 'n' + [char]0x00E1 + 'zev ' + [char]0x017E + 'lu' + [char]0x0165 + 'ou' + [char]0x010D + 'k' + [char]0x00FD + '.txt'
    [IO.File]::WriteAllText("$Small\$uni", "Unicode name`n", $enc)
    FxGit @('add', '-A') | Out-Null; FxGit @('commit', '-q', '-m', 'Feature: a file with a Unicode name') | Out-Null
    FxGit @('checkout', '-q', 'main') | Out-Null
    [IO.File]::AppendAllText("$Small\README.md", "`nMain line work.`n", $enc)
    FxGit @('commit', '-q', '-am', 'Main: update the readme') | Out-Null
    FxGit @('merge', '-q', '--no-ff', '-m', "Merge branch 'feature/graph'", 'feature/graph') | Out-Null
    FxGit @('tag', '-a', 'v1.1', '-m', 'Release 1.1') | Out-Null
    # working copy: staged, unstaged, untracked
    $t = [IO.File]::ReadAllText("$Small\src\file2.txt"); $t = $t.Replace("line 5 of file 2", "line 5 of file 2 (changed and staged)")
    [IO.File]::WriteAllText("$Small\src\file2.txt", $t, $enc); FxGit @('add', 'src/file2.txt') | Out-Null
    $t = [IO.File]::ReadAllText("$Small\src\file3.txt"); $t = $t.Replace("line 10 of file 3", "line 10 of file 3 - edited, not staged").Replace("line 30 of file 3`r`n", "")
    [IO.File]::WriteAllText("$Small\src\file3.txt", $t, $enc)
    [IO.File]::WriteAllText("$Small\notes.txt", "untracked`n", $enc)
}


# ---- run ---------------------------------------------------------------------------------------
$fails = 0
$regFile = Join-Path $env:TEMP ('tc449_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
try {
    Make-Fixture
    Out ("Fixture: {0} ({1} commits)" -f $Small, ((FxGit @('rev-list', '--all', '--count')) -join ''))
    # the archive of the ARCHIVE row: inside the repository, ignored there (the File Status lists keep their rows)
    $zipSrc = "$FxRoot\zipsrc\inner"
    [void][IO.Directory]::CreateDirectory($zipSrc); [IO.File]::WriteAllText("$zipSrc\a.txt", "in the archive`n")
    Compress-Archive -Path "$FxRoot\zipsrc\inner" -DestinationPath "$Small\docs.zip" -Force
    Add-Content -LiteralPath "$Small\.git\info\exclude" -Value '*.zip'
    # a SUBST drive of the fixture root: the right panel shows the same repository under another path
    $SubstDrive = Free-DriveLetter
    if ($SubstDrive) { & subst.exe ("{0}:" -f $SubstDrive) $FxRoot | Out-Null; if (-not (Test-Path ("{0}:\small" -f $SubstDrive))) { $SubstDrive = $null } }
    $StartDir = if ($SubstDrive) { "{0}:\small" -f $SubstDrive } else { $Small }
    $FirstTheme = ($Themes -split ',')[0]
    foreach ($theme in ($Themes -split ',')) {
        Set-Config
        & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d ([int]($theme -eq 'dark')) /f | Out-Null
        Set-GcProbeEnv # feature 466: the tester's saved Git Client tabs set aside for the run
        $id = Start-Tc $Small
        Start-Sleep -Milliseconds 1500
        $g0 = GitProcs
        Row "NOGIT-PROC-$theme" 'panel shows the repository' (V ($g0.Count -eq 0)) ("git.exe children: {0}" -f $g0.Count)

        $known = Get-Tops $id
        $ke = [Tc449]::KeyMods((Get-LeftList $id), 0x47, $true, $true, $false, 8000)
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $frame = [IntPtr]::Zero
        while ($sw.Elapsed.TotalSeconds -lt 15 -and $frame -eq [IntPtr]::Zero) { $frame = Get-GitFrame $id; Start-Sleep -Milliseconds 100 }
        if ($frame -eq [IntPtr]::Zero) {
            $other = @(Get-Tops $id | Where-Object { $known -notcontains $_ } | ForEach-Object { WinDesc $_ })
            Row "OPEN-$theme" 'Ctrl+Shift+G' 'FAIL' ("no Git window; key: '{0}'; other windows: {1}" -f $ke, ($other -join ' || '))
            $fails++; Stop-Tc $id; continue
        }
        $openMs = $sw.ElapsedMilliseconds
        $histRows = -1
        while ($sw.Elapsed.TotalSeconds -lt 15 -and $histRows -lt 0) { $histRows = [Tc449]::Prop($frame, 'TcGit.HistoryRows'); if ($histRows -le 0) { $histRows = -1 }; Start-Sleep -Milliseconds 20 }
        $histMs = $sw.ElapsedMilliseconds
        Row "HISTORY-TIME-$theme" 'rows of History after the key' (V ($histRows -eq 9 -and $histMs -le 1000)) ("{0} rows after {1} ms (window after {2} ms; Debug build; limit 1000 ms)" -f $histRows, $histMs, $openMs)
        Start-Sleep -Milliseconds 2000
        $title = [Drv098f]::Txt($frame)
        Row "OPEN-$theme" 'Ctrl+Shift+G' (V ($title -like '*small*')) ("window after {0} ms, title '{1}'" -f $openMs, $title)
        [void][Tc449]::ShowWindow($frame, 9) # restore (a stored maximized placement)
        $dpi = [Tc449]::GetDpiForWindow($frame)
        $sc = $dpi / 96.0
        Out ("DPI {0}" -f $dpi)

        foreach ($wd in @(1280, 1000, 860, 720)) {
            [Tc449]::Size($frame, [int]($wd * $sc), [int](800 * $sc)); Start-Sleep -Milliseconds 700
            Row "HISTORY-$theme-$wd" "width $wd DIP" 'INFO' (Snap $frame ("history_{0}_{1}" -f $theme, $wd))
        }
        [Tc449]::Size($frame, [int](1280 * $sc), [int](800 * $sc)); Start-Sleep -Milliseconds 500

        # a commit selected: Down twice (the uncommitted row, then the merge commit)
        $hist = Kid $frame (Cid 'IDW_HISTORY')
        if ($hist -ne [IntPtr]::Zero) {
            SendKey $hist 0x24; SendKey $hist 0x28; Start-Sleep -Milliseconds 1500
            Row "COMMIT-$theme" 'History: second row' 'INFO' (Snap $frame ("commit_{0}" -f $theme))
            # the commit's changed files: the first file, Show Diff
            $chg = Kid $frame (Cid 'IDW_CHANGED')
            if ($chg -ne [IntPtr]::Zero) {
                SendKey $chg 0x24; SendKey $chg 0x28; Start-Sleep -Milliseconds 800
                # SC-015: selecting commits and files reads no patch; only Show Diff does
                $log = Read-CommandLog $id $frame
                if ($null -eq $log) { Row "NODIFF-$theme" 'command log before Show Diff' 'FAIL' 'no command log window' }
                else {
                    $p = @(Patch-Runs $log)
                    Row "NODIFF-$theme" 'command log before Show Diff' (V ($log.Count -gt 0 -and $p.Count -eq 0)) ("{0} entries, {1} patch reads {2}" -f $log.Count, $p.Count, (Tail ($p -join ' | ') 200))
                }
                $known = Get-Tops $id
                Post-Cmd $frame (Cid 'CM_SHOWDIFF')
                $dw = Wait-NewWin $id $known 6
                if ($dw -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 1500; Row "DIFF-COMMIT-$theme" 'Show Diff of a commit file' 'PASS' ((Snap $dw ("diff_commit_{0}" -f $theme)) + '; ' + [Drv098f]::Txt($dw)); [void][Drv098f]::PostMessageW($dw, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 400 }
                else { Row "DIFF-COMMIT-$theme" 'Show Diff of a commit file' 'FAIL' 'no diff window'; $fails++ }
            }
            else { Row "DIFF-COMMIT-$theme" 'changed-files list' 'FAIL' 'IDW_CHANGED not visible'; $fails++ }
        }
        else { Row "COMMIT-$theme" 'History list' 'FAIL' 'IDW_HISTORY not visible'; $fails++ }

        # File Status
        Post-Cmd $frame (Cid 'CM_FILESTATUS'); Start-Sleep -Milliseconds 1500
        Row "STATUS-$theme" 'File Status' 'INFO' (Snap $frame ("status_{0}" -f $theme))
        # the commit box with a summary over 72 characters (the counter's colours), then emptied
        $ce = Kid $frame (Cid 'IDW_COMMITEDIT')
        if ($ce -ne [IntPtr]::Zero) {
            [void][Drv098f]::SetText($ce, ('A summary line that is clearly longer than the seventy-two characters Git suggests' + [char]13 + [char]10 + [char]13 + [char]10 + 'Body text.'), 5000)
            # typing sends EN_CHANGE; a text set from outside does not (a multi-line edit)
            [void][Drv098f]::PostMessageW($frame, 0x0111, [IntPtr]((0x0300 -shl 16) -bor (Cid 'IDW_COMMITEDIT')), $ce)
            Start-Sleep -Milliseconds 400
            Row "COMMITBOX-$theme" 'commit box, long summary' 'INFO' (Snap $frame ("commitbox_{0}" -f $theme))
            [void][Drv098f]::SetText($ce, '', 5000)
        }
        $uns = Kid $frame (Cid 'IDW_UNSTAGED')
        if ($uns -ne [IntPtr]::Zero) {
            SendKey $uns 0x24; SendKey $uns 0x28; Start-Sleep -Milliseconds 300 # the second row: the modified file3.txt
            $known = Get-Tops $id
            Post-Cmd $frame (Cid 'CM_SHOWDIFF')
            $dw = Wait-NewWin $id $known 6
            if ($dw -ne [IntPtr]::Zero) {
                Start-Sleep -Milliseconds 1500
                Row "DIFF-$theme" 'Show Diff (unstaged)' 'PASS' ((Snap $dw ("diff_unstaged_{0}" -f $theme)) + '; ' + [Drv098f]::Txt($dw))
                [void][Drv098f]::PostMessageW($dw, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 400
            }
            else { Row "DIFF-$theme" 'Show Diff (unstaged)' 'FAIL' 'no diff window'; $fails++ }
        }
        else { Row "DIFF-$theme" 'unstaged list' 'FAIL' 'IDW_UNSTAGED not visible'; $fails++ }
        Post-Cmd $frame (Cid 'CM_HISTORY'); Start-Sleep -Milliseconds 800

        # dialogs
        $dlgs = @(@('options', 'CM_OPTIONS'), @('branch', 'CM_BRANCH'), @('tag', 'CM_TAG'), @('stash', 'CM_STASH'), @('reposettings', 'CM_REPOSETTINGS'), @('clone', 'CM_CLONE'), @('init', 'CM_INIT'), @('about', 'CM_ABOUT'))
        foreach ($d in $dlgs) { Dialog-Row $id $frame $d[0] $d[1] $theme }
        # command log
        $known = Get-Tops $id
        Post-Cmd $frame (Cid 'CM_COMMANDLOG')
        $lw = Wait-NewWin $id $known 6
        if ($lw -ne [IntPtr]::Zero) { Row "CMDLOG-$theme" 'Command log' 'PASS' (Snap $lw ("cmdlog_{0}" -f $theme)); Post-Cmd $lw 2; Start-Sleep -Milliseconds 400; if ([Drv098f]::IsWindow($lw)) { [void][Drv098f]::PostMessageW($lw, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) } }
        else { Row "CMDLOG-$theme" 'Command log' 'FAIL' 'no window'; $fails++ }

        # the same repository through a SUBST drive (the right panel): the open tab is activated, no second tab
        if ($SubstDrive -and $theme -eq $FirstTheme) {
            $lists = @([Drv098f]::Kids((Get-Main $id)) | Where-Object { [Drv098f]::Cls($_) -eq 'SalamanderItemsBox' -and [Drv098f]::IsWindowVisible($_) })
            $left = Get-LeftList $id
            $right = @($lists | Where-Object { $_ -ne $left })[0]
            SendKey $left 0x09; Start-Sleep -Milliseconds 500 # Tab: the right panel becomes active
            $ke = Open-GitFromPanel $id $right
            Start-Sleep -Milliseconds 2500
            $tabs = [Tc449]::Prop($frame, 'TcGit.Tabs')
            $others = @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq $GitFrameClass })
            # the request reached the plug-in: Git ran in the SUBST path (the identity check)
            $log = Read-CommandLog $id $frame
            $viaSubst = @($log | Where-Object { $_ -like ("*[{0}:\small]*" -f $SubstDrive) })
            Row "SUBST-$theme" ("{0}:\small (SUBST of the fixture root)" -f $SubstDrive) (V ($tabs -eq 1 -and $others.Count -eq 1 -and $viaSubst.Count -gt 0)) ("tabs={0}; Git windows={1}; Git runs in the SUBST path {2}; key '{3}'; title '{4}'" -f $tabs, $others.Count, $viaSubst.Count, $ke, [Drv098f]::Txt($frame))
        }

        $fatal = Fatal-Win $id
        [void][Drv098f]::PostMessageW($frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 10 -and [Drv098f]::IsWindow($frame)) { Start-Sleep -Milliseconds 100 }
        $gone = -not [Drv098f]::IsWindow($frame)
        $alive = Test-Alive $id
        $ok = $gone -and $alive -and -not $fatal
        if (-not $ok) { $fails++ }
        Row "CLOSE-$theme" 'close the Git window' (V $ok) ("closed={0} program alive={1} fatal={2}" -f $gone, $alive, $fatal)
        # close the program; when it is still running after 20 s, name the windows that keep it. The
        # program's debug output is captured meanwhile: the debug heap reports leaks of a plug-in there.
        $dbgErr = [Tc449Dbg]::Start($id)
        [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 20 -and (Test-Alive $id)) { Start-Sleep -Milliseconds 200 }
        $leakWin = $false
        if (Test-Alive $id) {
            $tops = @(Get-Tops $id | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ })
            $leakWin = ($tops -join ' ') -match 'Detected memory leaks'
            Out ("STILL RUNNING after WM_CLOSE: " + ($tops -join ' || '))
        }
        Stop-Tc $id
        $dbg = @([Tc449Dbg]::Stop())
        $leakFile = Join-Path $ShotDir ("debug_output_{0}.txt" -f $theme)
        [IO.File]::WriteAllLines($leakFile, [string[]]$dbg)
        Row "LEAKS-$theme" 'debug heap at the exit' (V (-not $leakWin)) ("leak box={0}; {1} debug lines ({2}) {3}" -f $leakWin, $dbg.Count, (Split-Path $leakFile -Leaf), $dbgErr)
        $code = ExitCodeOf $id
        Row "EXIT-$theme" 'program exit' (V ($code -eq '0x00000000' -or $code -eq 'unknown')) ("exit code {0}; reports {1}" -f $code, ((Reports) -join ','))
    }

    # the panel inside an archive: the Git window opens for the folder holding the archive (FR-012)
    $StartDir = $Small
    $id = Start-Tc "$Small\docs.zip\inner"
    Start-Sleep -Milliseconds 1500
    $mainTitle = [Drv098f]::Txt((Get-Main $id))
    $ke = Open-GitFromPanel $id (Get-LeftList $id)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $frame = [IntPtr]::Zero
    while ($sw.Elapsed.TotalSeconds -lt 15 -and $frame -eq [IntPtr]::Zero) { $frame = Get-GitFrame $id; Start-Sleep -Milliseconds 100 }
    $title = ''
    while ($frame -ne [IntPtr]::Zero -and $sw.Elapsed.TotalSeconds -lt 15 -and $title -notlike 'small*') { $title = [Drv098f]::Txt($frame); Start-Sleep -Milliseconds 100 }
    $other = @(Get-Tops $id | Where-Object { [Drv098f]::IsWindowVisible($_) -and [Drv098f]::Cls($_) -eq '#32770' } | ForEach-Object { WinDesc $_ })
    Row 'ARCHIVE' 'panel in docs.zip\inner, Ctrl+Shift+G' (V ($title -like 'small*' -and $mainTitle -like '* inner *')) ("main window '{0}'; Git window '{1}'; key '{2}'; dialogs {3}" -f $mainTitle, $title, $ke, ($other -join ' || '))
    if ($frame -ne [IntPtr]::Zero) { [void][Drv098f]::PostMessageW($frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 1000 }
    Stop-Tc $id
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Mine $p } }
    if ($SubstDrive) { & subst.exe ("{0}:" -f $SubstDrive) /D | Out-Null }
    # feature 466 (review 3): the backup is deleted only after a restore checked identical
    if (Restore-Reg $regFile $existed) { Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue }
    else { Out "Registry: NOT restored identical - the backup is kept: $regFile"; $fails++ }
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Row 'BUGREPORTS' 'bug reports written during the run' (V ($newReports.Count -eq 0)) ("{0} new: {1}" -f $newReports.Count, ($newReports -join ', '))
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails } # a probe error without a row
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows
