<#
.SYNOPSIS
    Feature 493 probe: the Git Client notices a change of a repository's configuration or hooks in
    an open tab - new program keys never run silently, the Trust button shows the current findings.

.DESCRIPTION
    Fixtures under C:\tc455_probe\t493_* (the 455 probe library's root), built with plain git; the
    program and the probe's git run with GIT_CONFIG_GLOBAL = C:\tc455_probe\global.gitconfig and
    GIT_CONFIG_NOSYSTEM=1. Marker programs (455 library) record every run of theirs.

    Rows:
      KEEP-TRUSTED    control: a repository without findings opens without a question; a refresh
                      without a change keeps it trusted (no band)
      FSM-TRUSTED     the same kind of repository, opened trusted; core.fsmonitor = marker is then
                      written into .git\config; a refresh: the marker never runs, the tab drops to
                      Open Safely (TcGit.Untrusted = 1)
      FSM-TRUSTBTN    the band's Trust button of that tab lists the fsmonitor found later (Cancel)
      HOOK-TRUSTED    a trusted repository without findings; a post-index-change hook (a script
                      that runs a marker) is added and a.txt touched (the status writes the index):
                      the marker never runs, the tab drops to Open Safely
      FLT-SAFE        a repository with a finding (core.editor) opened safely; filter.y.clean =
                      marker and "*.txt filter=y" are added, a.txt touched (same size: Git hashes it
                      through the filter); a refresh: the marker never runs
      FLT-TRUSTBTN    the Trust button of that tab lists the filter found later
      FLT-TRUST       Trust pressed: the tab runs trusted (TcGit.Untrusted = 0, no band)
      FLT-RUNS        control: after Trust a refresh runs the filter (the marker runs)
      INC-TRUSTED     a repository whose .git\config includes a work-tree file, trusted at the opening
                      (Trust and Open); a clean filter = marker is then written into the included file
                      (what a pull could bring) and a.txt touched; a refresh: the marker never runs, the
                      tab drops to Open Safely (the included file is stamped since review 1)
      INC-SAFE        the same opened safely: the filter added later never runs (455 D-F1 kept)
      INC-ONBRANCH    includeIf onbranch:other holds a filter = marker from the start; the tab opens on
                      another branch, trusted; git switch other outside; a refresh: the marker never
                      runs, Open Safely (HEAD is stamped for an onbranch include)
      SUB-LATE        a gitlink whose sub/.git appears later (a repository with core.fsmonitor =
                      marker): the marker never runs, Open Safely (the entry is stamped while missing)
      LFS-OWN         Enable LFS for this repository on a trusted tab: the filter and hooks it writes
                      itself keep the tab trusted (the own write is adopted)
      LEAKS-493, EXIT-493, BUGREPORTS-493
    MUST run through tools\run_on_hidden_desktop.ps1. The product's registry key is backed up and
    restored. Exit code = number of FAIL rows. Pure ASCII.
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
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot 'shots' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
. (Join-Path $Repo 'specs\455-git-client-audit\probe\probe455_lib.ps1')
$script:ReportsAtStart = @(Reports)
Out ("Exe: {0}; gitclient.spl {1}" -f $Exe, (Get-FileHash -LiteralPath (Join-Path (Split-Path $Exe) 'plugins\gitclient\gitclient.spl')).Hash.Substring(0, 16))

$Names = @('t493_start', 't493_keep', 't493_fsm', 't493_hook', 't493_flt', 't493_inct', 't493_incs', 't493_incb', 't493_sub', 't493_lfs')
function FX([string]$n) { return (Join-Path $FxBase $n) }
function Make-Fixtures {
    New-Repo (FX 't493_start')
    New-Repo (FX 't493_keep')
    New-Repo (FX 't493_fsm')
    New-Repo (FX 't493_hook')
    $d = FX 't493_flt'; New-Repo $d
    G $d @('config', 'core.editor', 'notepad.exe') | Out-Null
    foreach ($n in @('t493_inct', 't493_incs')) {
        $d = FX $n; New-Repo $d
        WriteF "$d\shared.gitconfig" "[core]`n`tautocrlf = false`n"
        WriteF "$d\.gitattributes" "*.txt filter=y`n"
        Commit $d 'shared configuration'
        G $d @('config', 'include.path', '../shared.gitconfig') | Out-Null
    }
    # review 1 (S3): an include in force only on branch "other" (its file exists from the start)
    $d = FX 't493_incb'; New-Repo $d
    WriteF "$d\.gitattributes" "*.txt filter=y`n"
    Commit $d 'attributes'
    G $d @('branch', 'other') | Out-Null
    G $d @('config', 'includeIf.onbranch:other.path', '../branch.gitconfig') | Out-Null
    # review 1 (S1): a gitlink "sub" without its .git (not initialized)
    $d = FX 't493_sub'; New-Repo $d
    $head = (GQ $d @('rev-parse', 'HEAD')).Trim()
    G $d @('update-index', '--add', '--cacheinfo', "160000,$head,sub") | Out-Null
    G $d @('commit', '-q', '-m', 'gitlink') | Out-Null # (not Commit: its "add -A" drops a gitlink whose folder is missing)
    # review 1 (S2): Enable LFS in a trusted tab
    New-Repo (FX 't493_lfs')
}
# the trust state of the active tab (TcGit.Untrusted: 1 = Open Safely) - absent before 493 (0)
function Untrusted([IntPtr]$F) { return (P $F 'Untrusted') }
# opens the band's Trust question of the active tab; returns what it showed and closes it with $Button
function Trust-Question([int]$Id, [IntPtr]$Frame, [int]$Button) {
    $known = @(Get-Tops $Id)
    Post-Cmd $Frame (Cid 'CM_B_TRUST')
    $seen = @()
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 5 -and $seen.Count -eq 0) {
        foreach ($h in (Get-Tops $Id)) {
            if ($known -contains $h -or $h -eq $Frame -or -not [Drv098f]::IsWindowVisible($h)) { continue }
            Start-Sleep -Milliseconds 300
            $seen += (WinDescL $h)
            Press $h (Answer-Id $h $Button)
            break
        }
        Start-Sleep -Milliseconds 150
    }
    return (J $seen)
}
function Touch-A([string]$Dir) {
    Start-Sleep -Milliseconds 1100
    $f = "$Dir\a.txt"
    [IO.File]::SetLastWriteTimeUtc($f, [DateTime]::UtcNow) # (same content and size: Git must hash it)
}

$fails = 0
$regFile = Join-Path $env:TEMP ('tc493_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg; $env:GIT_CONFIG_NOSYSTEM = '1'
    Fx-Reset $Names
    [void](Build-Helpers)
    Make-Fixtures
    Get-ChildItem -LiteralPath $MarkDir -File | Remove-Item -Force
    Out ("Fixtures under {0}" -f $FxBase)

    Set-Config
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    Set-GcOptions @{ RestoreTabs = 0; BackgroundFetch = 0; ConfirmHarmless = 0; AutoRefresh = 0 } $null
    $StartDir = FX 't493_start'
    $id = Start-Tc (FX 't493_start')
    Start-Sleep -Milliseconds 1000

    # ---- KEEP-TRUSTED (control)
    $r = Open-Repo $id (FX 't493_keep') @() 30
    $frame = $r[0]
    if ($frame -eq [IntPtr]::Zero) {
        $tops = @(Get-Tops $id | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ })
        throw ('no Git window; seen: ' + (J $r[1]) + '; top windows: ' + ($tops -join ' || '))
    }
    [Tc449]::Size($frame, 1280, 800)
    Refresh-Wait $frame
    Row 'KEEP-TRUSTED' 'no findings, no change: opened without a question, stays trusted after a refresh' (V (@($r[1]).Count -eq 0 -and (Untrusted $frame) -eq 0)) ("windows: {0}; untrusted {1}" -f (J $r[1]), (Untrusted $frame))

    # ---- FSM-TRUSTED / FSM-TRUSTBTN
    $d = FX 't493_fsm'
    $r = Open-Repo $id $d @()
    $before = Untrusted $frame
    G $d @('config', 'core.fsmonitor', (New-Marker 'fsm493')) | Out-Null
    Get-ChildItem -LiteralPath $MarkDir -File | Remove-Item -Force
    Refresh-Wait $frame
    Start-Sleep -Milliseconds 800
    $hit = Marker-Hit 'fsm493'
    Row 'FSM-TRUSTED' 'trusted tab, core.fsmonitor = marker added later, refresh: never runs, Open Safely' (V (-not $hit -and $before -eq 0 -and (Untrusted $frame) -eq 1)) ("question at open: {0}; untrusted before {1}, after {2}; marker '{3}'" -f (J $r[1]), $before, (Untrusted $frame), (Esc $hit))
    $q = Trust-Question $id $frame 2
    Row 'FSM-TRUSTBTN' 'the Trust button lists the fsmonitor found later' (V ($q -like '*{list:*fsm493*')) ("question: {0}" -f $q)

    # ---- HOOK-TRUSTED
    $d = FX 't493_hook'
    $r = Open-Repo $id $d @()
    $before = Untrusted $frame
    $m = New-Marker 'hook493'
    WriteF "$d\.git\hooks\post-index-change" ("#!/bin/sh`n'" + $m + "' `"`$@`"`nexit 0`n")
    Get-ChildItem -LiteralPath $MarkDir -File | Remove-Item -Force
    Touch-A $d
    Refresh-Wait $frame
    Start-Sleep -Milliseconds 800
    $hit = Marker-Hit 'hook493'
    # (the control: plain git runs the hook for the same change - after the row, outside the program)
    Row 'HOOK-TRUSTED' 'trusted tab, a post-index-change hook added later, a.txt touched, refresh: never runs, Open Safely' (V (-not $hit -and $before -eq 0 -and (Untrusted $frame) -eq 1)) ("question at open: {0}; untrusted before {1}, after {2}; marker '{3}'" -f (J $r[1]), $before, (Untrusted $frame), (Esc $hit))

    # ---- FLT-SAFE / FLT-TRUSTBTN / FLT-TRUST / FLT-RUNS
    $d = FX 't493_flt'
    $r = Open-Repo $id $d @(1)
    $before = Untrusted $frame
    G $d @('config', 'filter.y.clean', (New-Marker 'filter493')) | Out-Null
    WriteF "$d\.gitattributes" "*.txt filter=y`n"
    Get-ChildItem -LiteralPath $MarkDir -File | Remove-Item -Force
    Touch-A $d
    Refresh-Wait $frame
    Start-Sleep -Milliseconds 800
    $hit = Marker-Hit 'filter493'
    Row 'FLT-SAFE' 'opened safely (core.editor), a clean filter = marker added later, a.txt touched, refresh: never runs' (V (-not $hit -and $before -eq 1 -and (Untrusted $frame) -eq 1 -and (J $r[1]) -like '*{list:*notepad*')) ("question at open: {0}; untrusted before {1}, after {2}; marker '{3}'" -f (J $r[1]), $before, (Untrusted $frame), (Esc $hit))
    $q = Trust-Question $id $frame 100
    Row 'FLT-TRUSTBTN' 'the Trust button lists the filter found later (and the editor)' (V ($q -like '*{list:*filter493*' -and $q -like '*notepad*')) ("question: {0}" -f $q)
    Idle $frame
    Row 'FLT-TRUST' 'Trust pressed: the tab runs trusted' (V ((Untrusted $frame) -eq 0)) ("untrusted {0}" -f (Untrusted $frame))
    Get-ChildItem -LiteralPath $MarkDir -File | Remove-Item -Force
    Touch-A $d
    Refresh-Wait $frame
    Start-Sleep -Milliseconds 800
    $hit = Marker-Hit 'filter493'
    Row 'FLT-RUNS' 'control: trusted now, the filter runs at the next refresh' (V ([bool]$hit)) ("marker '{0}'" -f (Esc $hit))

    # ---- INC-TRUSTED / INC-SAFE
    foreach ($w in @(@{ Case = 'INC-TRUSTED'; Dir = 't493_inct'; Answer = 100; Before = 0; Marker = 'inct493' }, @{ Case = 'INC-SAFE'; Dir = 't493_incs'; Answer = 1; Before = 1; Marker = 'incs493' })) {
        $d = FX $w.Dir
        $r = Open-Repo $id $d @($w.Answer)
        $before = Untrusted $frame
        $m = New-Marker $w.Marker
        WriteF "$d\shared.gitconfig" ("[core]`n`tautocrlf = false`n[filter `"y`"]`n`tclean = " + $m + "`n")
        Get-ChildItem -LiteralPath $MarkDir -File | Remove-Item -Force
        Touch-A $d
        Refresh-Wait $frame
        Start-Sleep -Milliseconds 800
        $hit = Marker-Hit $w.Marker
        Row $w.Case ('include of a work-tree file, answered ' + $w.Answer + ', a clean filter = marker added to the included file, a.txt touched, refresh: never runs, Open Safely') (V (-not $hit -and $before -eq $w.Before -and (Untrusted $frame) -eq 1 -and (J $r[1]) -like '*{list:*shared.gitconfig*')) ("question at open: {0}; untrusted before {1}, after {2}; marker '{3}'" -f (J $r[1]), $before, (Untrusted $frame), (Esc $hit))
    }

    # ---- INC-ONBRANCH (review 1, S3): the include's file holds a filter from the start; it comes into
    # force by a branch switch alone (no file of the configuration changes - only HEAD)
    $d = FX 't493_incb'
    WriteF "$d\branch.gitconfig" ("[filter `"y`"]`n`tclean = " + (New-Marker 'incb493') + "`n")
    $r = Open-Repo $id $d @(100)
    Refresh-Wait $frame
    $before = Untrusted $frame
    G $d @('switch', '-q', 'other') | Out-Null
    Get-ChildItem -LiteralPath $MarkDir -File | Remove-Item -Force
    Touch-A $d
    Refresh-Wait $frame
    Start-Sleep -Milliseconds 800
    $hit = Marker-Hit 'incb493'
    Row 'INC-ONBRANCH' 'trusted tab, includeIf onbranch:other with a filter = marker, git switch other outside, a.txt touched, refresh: never runs, Open Safely' (V (-not $hit -and $before -eq 0 -and (Untrusted $frame) -eq 1)) ("question at open: {0}; untrusted before {1}, after {2}; marker '{3}'" -f (J $r[1]), $before, (Untrusted $frame), (Esc $hit))

    # ---- SUB-LATE (review 1, S1): a gitlink whose .git appears later (a repository with an fsmonitor)
    $d = FX 't493_sub'
    $r = Open-Repo $id $d @()
    Refresh-Wait $frame
    $before = Untrusted $frame
    G $d @('init', '-q', 'sub') | Out-Null
    G "$d\sub" @('config', 'core.fsmonitor', (New-Marker 'sub493')) | Out-Null
    Get-ChildItem -LiteralPath $MarkDir -File | Remove-Item -Force
    Touch-A $d
    Refresh-Wait $frame
    Start-Sleep -Milliseconds 800
    $hit = Marker-Hit 'sub493'
    Row 'SUB-LATE' 'trusted tab, sub/.git made later (a repository with core.fsmonitor = marker), refresh: never runs, Open Safely' (V (-not $hit -and $before -eq 0 -and (Untrusted $frame) -eq 1)) ("question at open: {0}; untrusted before {1}, after {2}; marker '{3}'" -f (J $r[1]), $before, (Untrusted $frame), (Esc $hit))

    # ---- LFS-OWN (review 1, S2): Enable LFS for this repository keeps a trusted tab trusted
    $d = FX 't493_lfs'
    $r = Open-Repo $id $d @()
    Refresh-Wait $frame
    $before = Untrusted $frame
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_LFS_INSTALLREPO') } @(1) 5
    [void](Wait-Until { (GQ $d @('config', '--local', '--get', 'filter.lfs.clean')) -ne '' } 15)
    Idle $frame
    Refresh-Wait $frame
    $mid = Untrusted $frame
    Touch-A $d
    Refresh-Wait $frame
    $lfs = GQ $d @('config', '--local', '--get', 'filter.lfs.clean')
    Row 'LFS-OWN' 'trusted tab, Enable LFS for this repository: filter and hooks written, the tab stays trusted' (V ($before -eq 0 -and $lfs -ne '' -and $mid -eq 0 -and (Untrusted $frame) -eq 0)) ("windows: {0}; filter.lfs.clean '{1}'; untrusted before {2}, after the job {3}, after a refresh {4}" -f (J $s), (Esc $lfs), $before, $mid, (Untrusted $frame))

    End-Program $id '493'
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    $env:GIT_CONFIG_GLOBAL = $oldGlobal; $env:GIT_CONFIG_NOSYSTEM = $null
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Children $p; Kill-Mine $p } }
    $restored = Restore-Reg $regFile $existed
    Out ("registry restored: {0}" -f $restored)
    Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Row 'BUGREPORTS-493' 'bug reports written during the run' (V ($newReports.Count -eq 0)) ("{0} new: {1}" -f $newReports.Count, ($newReports -join ', '))
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails }
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows
