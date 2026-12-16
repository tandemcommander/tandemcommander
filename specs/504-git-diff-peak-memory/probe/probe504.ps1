<#
.SYNOPSIS
    The Git Client's memory bound for a very large diff (455 P8): every way a diff window reads a
    file's diff, with a diff of about 170 MB - the program's peak working set grows by less than
    150 MB and the window shows one notice row (the too-large notice); a small diff is shown whole.

.DESCRIPTION
    Each case runs in its own program start (the peak working set only grows within a process):
    - UNSTAGED : the 455 row - a tracked file of 85 MB, every line changed in the work tree;
    - STAGED   : the same change staged (diff --cached);
    - UNTRACKED: an untracked file of 85 MB (diff --no-index /dev/null);
    - COMMIT   : the same change committed, opened from History (git show);
    - SMALL    : a control - a small change is parsed and shown whole (many rows).
    Every case also records IDLE: the growth while the opened repository sits idle for 2 s before
    the diff (the control that the growth belongs to the diff, not to the opening).

    MUST run through tools\run_on_hidden_desktop.ps1. Exit code = number of FAIL rows. Pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$ShotDir,
    [string[]]$Cases = @('UNSTAGED', 'LINES', 'STAGED', 'UNTRACKED', 'COMMIT', 'SMALL'),
    [int]$Repeat = 1,
    [switch]$NoIdle,
    [string]$Repo
)
$ErrorActionPreference = 'Stop'
$Cases = @($Cases | ForEach-Object { $_ -split ',' } | Where-Object { $_ }) # (-File passes "A,B" as one string)
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
if (-not $Repo) { $Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path }
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot 'shots' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
. (Join-Path $Repo 'specs\455-git-client-audit\probe\probe455_lib.ps1')
$script:ReportsAtStart = @(Reports)
Out ("Exe: {0}; gitclient.spl {1}" -f $Exe, (Get-FileHash -LiteralPath (Join-Path (Split-Path $Exe) 'plugins\gitclient\gitclient.spl')).Hash.Substring(0, 16))

$Names = @('m_unst', 'm_lines', 'm_stg', 'm_untr', 'm_cmt', 'm_small')
function FX([string]$n) { return (Join-Path $FxBase $n) }
function Big-Text([string]$Form) {
    $n = 1700000
    $sb = New-Object Text.StringBuilder (60 * $n)
    for ($i = 0; $i -lt $n; $i++) { [void]$sb.Append(($Form -f $i)) }
    return $sb.ToString()
}
function Make-Fixtures {
    # (455 P8's fixture: the format is single-quoted, so each `n stays two characters - the file is ONE line of
    # about 85 MB; the case LINES has 1.7 million real lines)
    $v1 = Big-Text 'line {0:0000000} of the very large file, version one`n'
    $v2 = Big-Text 'LINE {0:0000000} OF THE VERY LARGE FILE, VERSION TWO`n'
    if ($Cases -contains 'LINES') {
        $l1 = Big-Text "line {0:0000000} of the very large file, version one`n"; $l2 = Big-Text "LINE {0:0000000} OF THE VERY LARGE FILE, VERSION TWO`n"
        $d = FX 'm_lines'; New-Repo $d; [IO.File]::WriteAllText("$d\big.txt", $l1, $Enc); Commit $d 'Big'; [IO.File]::WriteAllText("$d\big.txt", $l2, $Enc)
        $l1 = $null; $l2 = $null
    }
    if ($Cases -contains 'UNSTAGED') { $d = FX 'm_unst'; New-Repo $d; [IO.File]::WriteAllText("$d\big.txt", $v1, $Enc); Commit $d 'Big'; [IO.File]::WriteAllText("$d\big.txt", $v2, $Enc) }
    if ($Cases -contains 'STAGED') { $d = FX 'm_stg'; New-Repo $d; [IO.File]::WriteAllText("$d\big.txt", $v1, $Enc); Commit $d 'Big'; [IO.File]::WriteAllText("$d\big.txt", $v2, $Enc); G $d @('add', 'big.txt') | Out-Null }
    if ($Cases -contains 'UNTRACKED') { $d = FX 'm_untr'; New-Repo $d; [IO.File]::WriteAllText("$d\big.txt", $v1, $Enc) }
    if ($Cases -contains 'COMMIT') { $d = FX 'm_cmt'; New-Repo $d; [IO.File]::WriteAllText("$d\big.txt", $v1, $Enc); Commit $d 'Big'; [IO.File]::WriteAllText("$d\big.txt", $v2, $Enc); Commit $d 'Big changed' }
    if ($Cases -contains 'SMALL') {
        $d = FX 'm_small'; New-Repo $d
        $s1 = (1..200 | ForEach-Object { "small line $_`n" }) -join ''
        WriteF "$d\s.txt" $s1; Commit $d 'Small'
        WriteF "$d\s.txt" ($s1 -replace 'small line 1', 'SMALL LINE 1')
    }
    $v1 = $null; $v2 = $null; [GC]::Collect()
}
function Mem([int]$Id) { $p = Get-Process -Id $Id; $p.Refresh(); return @($p.WorkingSet64, $p.PeakWorkingSet64, $p.PeakPagedMemorySize64) }

$fails = 0
$regFile = Join-Path $env:TEMP ('tc504_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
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
    Set-GcOptions @{ RestoreTabs = 0; BackgroundFetch = 0; QuickSync = 0; ConfirmHarmless = 0 } @{ GitPath = (Join-Path $BinDir 'git.exe') }

    $k = 0
    foreach ($case in $Cases) {
        for ($rep = 1; $rep -le $Repeat; $rep++) {
            $k++
            $tag = if ($Repeat -gt 1) { "{0}-{1}" -f $case, $rep } else { $case }
            $dir = switch ($case) { 'UNSTAGED' { FX 'm_unst' } 'LINES' { FX 'm_lines' } 'STAGED' { FX 'm_stg' } 'UNTRACKED' { FX 'm_untr' } 'COMMIT' { FX 'm_cmt' } 'SMALL' { FX 'm_small' } }
            $StartDir = $dir
            $id = Start-Tc $dir
            Start-Sleep -Milliseconds 1000
            $r = Open-Repo $id $dir @() 40; $frame = $r[0]
            if ($frame -eq [IntPtr]::Zero) { Row ("P8-" + $tag) 'the Git window opens' 'FAIL' 'no Git window'; End-Program $id $tag; continue }
            if (-not $NoIdle) { Idle $frame 40; $m0 = Mem $id; Start-Sleep -Seconds 2; $m1 = Mem $id }
            else { $m0 = Mem $id; $m1 = $m0 } # (the 455 row's order: the diff at once, the tab still loading)
            $runs0 = @(SlowLog-Lines).Count
            $idle = ([Math]::Max($m1[1], $m0[1]) - $m0[0]) / 1MB; if ($m1[1] -le $m0[1]) { $idle = 0 }
            $ws0 = $m1[0]; $peak0 = $m1[1]; $priv0 = $m1[2]
            $sw = [Diagnostics.Stopwatch]::StartNew()
            if ($case -eq 'COMMIT') {
                Select-HistRow $frame 0
                Start-Sleep -Milliseconds 1500
                [void](Select-Row $frame 'IDW_CHANGED' 0)
                $known = Get-Tops $id
                Post-Cmd $frame (Cid 'CM_SHOWDIFF')
                $dw = Wait-NewWin $id $known 8
            }
            else {
                $list = if ($case -eq 'STAGED') { 'IDW_STAGED' } else { 'IDW_UNSTAGED' }
                $dw = Open-Diff $id $frame $list 0
            }
            [void](Wait-Until { $dw -ne [IntPtr]::Zero -and [Tc449]::Prop($dw, 'TcGit.Rows') -gt 0 } 60); $sec = $sw.Elapsed.TotalSeconds
            $alive = if ($dw -ne [IntPtr]::Zero) { Ping $dw 1000 } else { $false }
            $drows = if ($dw -ne [IntPtr]::Zero) { [int][Tc449]::Prop($dw, 'TcGit.Rows') } else { -1 }
            $title = if ($dw -ne [IntPtr]::Zero) { [Drv098f]::Txt($dw) } else { '' }
            Start-Sleep -Seconds 2
            $m2 = Mem $id
            $growth = ([Math]::Max($m2[1], $peak0) - $ws0) / 1MB
            if ($m2[1] -le $peak0) { $growth = 0 } # (no new peak: the read stayed below the earlier one)
            $privGrowth = ($m2[2] - $priv0) / 1MB
            $dr = @(SlowLog-Lines | Select-Object -Skip $runs0 | Where-Object { $_ -match ' start \d+ \[[^\]]*\] .*(-U\d+|--no-index)' })
            $diffRuns = $dr.Count
            $shot = if ($dw -ne [IntPtr]::Zero) { Snap $dw ('p8_' + $tag.ToLower()) } else { '' }
            if ($dw -ne [IntPtr]::Zero) { Close-Top $dw }
            $detail = "diff window {0} '{1}'; rows {2} after {3:N1} s; WM_NULL {4}; idle growth {5:N0} MB; working set before {6:N0} MB, peak before {7:N0} MB, peak after {8:N0} MB, growth {9:N0} MB; peak private growth {10:N0} MB; diff reads {12}; {11}" -f ($dw -ne [IntPtr]::Zero), (Esc $title), $drows, $sec, $alive, $idle, ($ws0 / 1MB), ($peak0 / 1MB), ($m2[1] / 1MB), $growth, $privGrowth, $shot, $diffRuns
            if ($case -eq 'SMALL') {
                Row ("P8-" + $tag) 'a small diff: shown whole (more than 3 rows), the window answers' (V ($dw -ne [IntPtr]::Zero -and $alive -and $drows -gt 3 -and $title -like '*s.txt*')) $detail
            }
            else {
                Row ("P8-" + $tag) ("a 170 MB diff ({0}): one notice row, the window answers, the peak working set grows < 150 MB" -f $case.ToLower()) (V ($dw -ne [IntPtr]::Zero -and $alive -and $drows -eq 1 -and $title -like '*big.txt*' -and $growth -lt 150)) $detail
            }
            Close-Top $frame
            End-Program $id $tag
        }
    }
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
Row 'BUGREPORTS' 'bug reports written during the run' (V ($newReports.Count -eq 0)) ("{0} new: {1}" -f $newReports.Count, ($newReports -join ', '))
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails }
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows
