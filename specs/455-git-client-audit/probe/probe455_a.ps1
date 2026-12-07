<#
.SYNOPSIS
    Feature 455 probe, part A: an untrusted repository runs none of its programs (S1, S2, S3, S6)
    and nothing the user made is thrown away silently (D1-D10).

.DESCRIPTION
    Fixtures under C:\tc455_probe\a_* built here with plain git; the program and the probe's git
    run with GIT_CONFIG_GLOBAL = C:\tc455_probe\global.gitconfig and GIT_CONFIG_NOSYSTEM=1. The
    plug-in's Git path is the slow-git wrapper (probe455_lib.ps1) - here only as a pass-through
    that logs every call, and for D9 the holder of an index.lock while `write-tree` runs. The
    plug-in option "lines of context" is 0 for this run (D4; no other row of this part reads a
    diff's lines).

    Each repository is opened in the one Git window: the panel goes to it (Change Directory) and
    Ctrl+Shift+G; a trust question is answered by its button id (IDOK = Open Safely, 100 = Trust).

    Rows: S1-FSMONITOR, S1-FILTER, S2-EXT, S2-CRED, S3-LAZY, S6-UPSTREAM, D1-SUBMODULE,
    D2-SUBMODULE, D3-RESETHARD, D4-CONTEXT0, D5-UNSTAGEALL, D6-SPARSE, D7-ITA, D9-LOCKED,
    D10-UNDOCHECKOUT, LEAKS-A, EXIT-A, BUGREPORTS-A. MUST run through
    tools\run_on_hidden_desktop.ps1. Exit code = number of FAIL rows. Pure ASCII.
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
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot 'shots_a' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
. (Join-Path $PSScriptRoot 'probe455_lib.ps1')
$script:ReportsAtStart = @(Reports)
Out ("Exe: {0}; gitclient.spl {1}" -f $Exe, (Get-FileHash -LiteralPath (Join-Path (Split-Path $Exe) 'plugins\gitclient\gitclient.spl')).Hash.Substring(0, 16))

$Names = @('a_s1fsm', 'a_s1flt', 'a_s2ext', 'a_s2cred', 'a_s3src', 'a_s3lazy', 'a_s6up', 'a_s6bare', 'a_d1', 'a_d1sub', 'a_d2', 'a_d2sub', 'a_d3', 'a_d4', 'a_d5', 'a_d6', 'a_d7', 'a_d9', 'a_d10')
function FX([string]$n) { return (Join-Path $FxBase $n) }
function Make-Fixtures {
    # S1: an embedded submodule (its own .git folder, not under .git/modules) that names a program
    $d = FX 'a_s1fsm'; New-Repo $d; New-Repo "$d\sub"
    G "$d\sub" @('config', 'core.fsmonitor', (New-Marker 'fsm')) | Out-Null
    G $d @('-c', 'protocol.file.allow=always', 'submodule', 'add', '--quiet', './sub', 'sub') | Out-Null; Commit $d 'add sub'
    WriteF "$d\sub\a.txt" "b`n"
    $d = FX 'a_s1flt'; New-Repo $d; New-Repo "$d\sub"
    G "$d\sub" @('config', 'filter.x.clean', (New-Marker 'filter_s1')) | Out-Null
    WriteF "$d\sub\.gitattributes" "*.txt filter=x`n"; Commit "$d\sub" 'attrs'
    G $d @('-c', 'protocol.file.allow=always', 'submodule', 'add', '--quiet', './sub', 'sub') | Out-Null; Commit $d 'add sub'
    Start-Sleep -Milliseconds 1100; WriteF "$d\sub\a.txt" "b`n" # (same size: Git must hash it - through the filter)
    # S2: an ext:: remote with the transport allowed by the repository; a URL credential helper
    $d = FX 'a_s2ext'; New-Repo $d
    G $d @('remote', 'add', 'origin', ('ext::' + (New-Marker 'ext') + ' %S x')) | Out-Null
    G $d @('config', 'protocol.ext.allow', 'always') | Out-Null
    $d = FX 'a_s2cred'; New-Repo $d
    G $d @('config', 'credential.https://example.invalid.helper', (New-Marker 'cred')) | Out-Null
    # S3: a partial clone whose promisor is an ext:: command, the transport allowed
    $s = FX 'a_s3src'; New-Repo $s
    WriteF "$s\big.txt" "one`n"; Commit $s 'Lazy one'
    WriteF "$s\big.txt" "two`n"; Commit $s 'Lazy two'
    G $s @('config', 'uploadpack.allowFilter', 'true') | Out-Null
    G $FxBase @('clone', '-q', '--filter=blob:none', ('file://' + ($s -replace '\\', '/')), (FX 'a_s3lazy')) | Out-Null
    $d = FX 'a_s3lazy'
    G $d @('config', 'remote.origin.url', ('ext::' + (New-Marker 'lazy') + ' %S x')) | Out-Null
    G $d @('config', 'protocol.ext.allow', 'always') | Out-Null
    # S6: a local branch named "origin/x" beside the remote-tracking origin/x
    $b = FX 'a_s6bare'; G $FxBase @('init', '-q', '--bare', $b) | Out-Null
    $d = FX 'a_s6up'; New-Repo $d
    G $d @('remote', 'add', 'origin', $b) | Out-Null
    G $d @('push', '-q', 'origin', 'main:x') | Out-Null
    G $d @('fetch', '-q', 'origin') | Out-Null
    G $d @('branch', 'origin/x') | Out-Null
    # D1 / D2: a submodule with a new commit and an uncommitted line (D1, submodule.recurse); with an
    # untracked file (D2)
    foreach ($n in @('a_d1', 'a_d2')) {
        $sub = FX ($n + 'sub'); New-Repo $sub
        $d = FX $n; New-Repo $d
        G $d @('-c', 'protocol.file.allow=always', 'submodule', 'add', '--quiet', ('file://' + ($sub -replace '\\', '/')), 'sub') | Out-Null; Commit $d 'add sub'
    }
    $d = FX 'a_d1'; G $d @('config', 'submodule.recurse', 'true') | Out-Null
    WriteF "$d\sub\n.txt" "new`n"; Commit "$d\sub" 'Sub new'
    WriteF "$d\sub\a.txt" "a`nuncommitted line`n"
    $d = FX 'a_d2'; WriteF "$d\sub\keep.txt" "keep me`n"
    # D3: the target has file foo and folder dir; HEAD has neither; untracked foo/bar and file dir
    $d = FX 'a_d3'; New-Repo $d
    WriteF "$d\foo" "foo`n"; WriteF "$d\dir\x" "x`n"; Commit $d 'Target'
    G $d @('rm', '-q', '-r', 'foo', 'dir') | Out-Null; G $d @('commit', '-q', '-m', 'Head') | Out-Null
    WriteF "$d\foo\bar" "untracked bar`n"; WriteF "$d\dir" "untracked dir file`n"
    # D4: one changed line in ten
    $d = FX 'a_d4'; G $FxBase @('init', '-q', $d) | Out-Null
    WriteF "$d\a.txt" ((1..10 | ForEach-Object { "line $_" }) -join "`n"); Commit $d 'Ten'
    WriteF "$d\a.txt" ((1..10 | ForEach-Object { if ($_ -eq 5) { 'line five changed' } else { "line $_" } }) -join "`n")
    # D5: a merge with a conflict plus a clean added file in the index
    $d = FX 'a_d5'; New-Repo $d
    G $d @('switch', '-q', '-c', 'theirs') | Out-Null; WriteF "$d\a.txt" "theirs`n"; Commit $d 'Theirs'
    G $d @('switch', '-q', 'main') | Out-Null; WriteF "$d\a.txt" "mine`n"; Commit $d 'Mine'
    $ErrorActionPreference = 'Continue'; & $RealGit -C $d merge theirs *> $null; $ErrorActionPreference = 'Stop'
    WriteF "$d\new.txt" "new`n"; G $d @('add', 'new.txt') | Out-Null
    # D6: a sparse checkout (cone "in")
    $d = FX 'a_d6'; New-Repo $d
    WriteF "$d\in\a.txt" "in`n"; WriteF "$d\out\b.txt" "out`n"; WriteF "$d\out\c.txt" "out c`n"; Commit $d 'Two folders'
    G $d @('sparse-checkout', 'set', '--cone', 'in') | Out-Null
    WriteF "$d\in\a.txt" "in changed`n"
    # D7: an intent-to-add file with content
    $d = FX 'a_d7'; New-Repo $d
    WriteF "$d\ita.txt" "content of the intent-to-add file`n"; G $d @('add', '-N', 'ita.txt') | Out-Null
    # D9: a change to stage
    $d = FX 'a_d9'; New-Repo $d; WriteF "$d\a.txt" "changed`n"
    # D10: two branches
    $d = FX 'a_d10'; New-Repo $d; G $d @('branch', 'feat') | Out-Null
}

$fails = 0
$regFile = Join-Path $env:TEMP ('tc455a_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg; $env:GIT_CONFIG_NOSYSTEM = '1'
    $env:TC455_CTL = $CtlFile; $env:TC455_SLOW_LOG = $SlowLog; $env:TC455_REAL_GIT = $RealGit
    Fx-Reset $Names
    [void](Build-Helpers)
    Make-Fixtures
    Get-ChildItem -LiteralPath $MarkDir -File | Remove-Item -Force # (the fixture's own git may have run them)
    Out ("Fixtures under {0}" -f $FxBase)

    Set-Config
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    Set-GcOptions @{ RestoreTabs = 0; DiffContext = 0; BackgroundFetch = 0; ConfirmHarmless = 0 } @{ GitPath = (Join-Path $BinDir 'git.exe') }
    $StartDir = FX 'a_d10'
    $id = Start-Tc (FX 'a_d10')
    Start-Sleep -Milliseconds 1000

    # ---- S1-FSMONITOR
    $r = Open-Repo $id (FX 'a_s1fsm') @(1)
    $frame = $r[0]; if ($frame -eq [IntPtr]::Zero) { throw 'no Git window' }
    [Tc449]::Size($frame, 1280, 800)
    Refresh-Wait $frame
    $hit = Marker-Hit 'fsm'; $q = J $r[1]
    Row 'S1-FSMONITOR' 'embedded submodule with core.fsmonitor = marker: open, refresh' (V (-not $hit -and $q -like '*Submodule sub*fsmonitor*')) ("marker '{0}'; windows: {1}" -f (Esc $hit), $q)

    # ---- S1-FILTER
    $r = Open-Repo $id (FX 'a_s1flt') @(1); Refresh-Wait $frame
    $hit = Marker-Hit 'filter_s1'; $q = J $r[1]
    Row 'S1-FILTER' 'embedded submodule with a clean filter = marker: open, refresh' (V (-not $hit -and $q -like '*Submodule sub*filter*')) ("marker '{0}'; windows: {1}" -f (Esc $hit), $q)

    # ---- S2-EXT: open (Open Safely when asked), Fetch
    $r = Open-Repo $id (FX 'a_s2ext') @(1)
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_FETCH') } @(1, 1, 1) 4
    Start-Sleep -Seconds 2; Idle $frame
    $hit = Marker-Hit 'ext'; $q = J $r[1]
    Row 'S2-EXT' 'ext:: remote + protocol.ext.allow=always: open safely, fetch' (V (-not $hit -and $q -like '*protocol.ext.allow*')) ("marker '{0}'; trust windows: {1}; fetch windows: {2}" -f (Esc $hit), $q, (J $s))

    # ---- S2-CRED: the question lists the URL helper
    $r = Open-Repo $id (FX 'a_s2cred') @(1)
    $q = J $r[1]
    Row 'S2-CRED' 'credential.<url>.helper: listed by the trust question' (V ($q -like '*{list:*credential helper*m_cred*' -or $q -like '*{list:*example.invalid*')) ("marker '{0}'; windows: {1}" -f (Esc (Marker-Hit 'cred')), $q)

    # ---- S3-LAZY: trusted (Trust), the older commit's diff
    $r = Open-Repo $id (FX 'a_s3lazy') @(100)
    Select-HistRow $frame 1
    Start-Sleep -Milliseconds 800
    [void](Select-Row $frame 'IDW_CHANGED' 0)
    $known = Get-Tops $id
    Post-Cmd $frame (Cid 'CM_SHOWDIFF')
    $dw = Wait-NewWin $id $known 6
    Start-Sleep -Seconds 2
    $dt = if ($dw -ne [IntPtr]::Zero) { [Drv098f]::Txt($dw) } else { '<no diff window>' }
    if ($dw -ne [IntPtr]::Zero) { Close-Top $dw }
    $hit = Marker-Hit 'lazy'
    $lazyRuns = @(SlowLog-Lines | Where-Object { $_ -match 'a_s3lazy' -and $_ -match ' (show|diff|cat-file)' } | Select-Object -Last 2)
    Row 'S3-LAZY' 'partial clone, ext:: promisor allowed by the repository, trusted: a commit diff' (V (-not $hit -and $dw -ne [IntPtr]::Zero)) ("marker '{0}'; diff window '{1}'; trust windows {2}; runs: {3}" -f (Esc $hit), (Esc $dt), (J $r[1]), (Tail ($lazyRuns -join ' | ') 300))

    # ---- S6-UPSTREAM: Track origin/x while a local branch origin/x exists
    $r = Open-Repo $id (FX 'a_s6up')
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_TRACKREMOTE') } @(1, 1) 4 -Fill { param($w) [void](Set-Combo $w 'origin/x') }
    $rm = GQ (FX 'a_s6up') @('config', 'branch.main.remote'); $mg = GQ (FX 'a_s6up') @('config', 'branch.main.merge')
    Row 'S6-UPSTREAM' 'Track origin/x with a local branch named origin/x' (V ($rm -eq 'origin' -and $mg -eq 'refs/heads/x')) ("branch.main.remote '{0}', merge '{1}'; windows: {2}" -f $rm, $mg, (J $s))

    # ---- D1-SUBMODULE: Discard of a submodule (submodule.recurse=true)
    $r = Open-Repo $id (FX 'a_d1')
    Post-Cmd $frame (Cid 'CM_FILESTATUS'); Start-Sleep -Milliseconds 400
    [void](Select-Row $frame 'IDW_UNSTAGED' 0)
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_DISCARD') } @(1, 1, 1) 4
    $sa = [IO.File]::ReadAllText((FX 'a_d1') + '\sub\a.txt')
    Row 'D1-SUBMODULE' 'Discard of a submodule with an uncommitted line' (V ($sa -like '*uncommitted line*' -and (J $s) -like '*Submodules were left out*')) ("sub\a.txt '{0}'; windows: {1}" -f (Esc $sa), (J $s))

    # ---- D2-SUBMODULE: Remove of a submodule
    $r = Open-Repo $id (FX 'a_d2')
    Post-Cmd $frame (Cid 'CM_FILESTATUS'); Start-Sleep -Milliseconds 400
    [void](Select-Row $frame 'IDW_UNSTAGED' 0)
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_REMOVE') } @(1, 1, 1) 4
    $kept = Test-Path -LiteralPath ((FX 'a_d2') + '\sub\keep.txt')
    Row 'D2-SUBMODULE' 'Remove of a submodule with an untracked file' (V ($kept -and (J $s) -like '*cannot be removed here*')) ("sub\keep.txt exists {0}; windows: {1}" -f $kept, (J $s))

    # ---- D3-RESETHARD: untracked foo/bar and file dir in the way of the target
    $r = Open-Repo $id (FX 'a_d3')
    $tgt = (Rev (FX 'a_d3') 'HEAD~1'); $found = $false; $s = @()
    for ($k = 0; $k -le 3 -and -not $found; $k++) {
        Select-HistRow $frame $k
        $known = @(Get-Tops $id)
        Post-Cmd $frame (Cid 'CM_RESET')
        $w = Wait-NewWin $id $known 5
        if ($w -eq [IntPtr]::Zero) { continue }
        $d = WinDesc $w
        if ($d -like ('*' + $tgt.Substring(0, 7) + '*') -or $d -like '*Target*') {
            $found = $true
            $h = Find-Button $w 'Hard*'; if ($h -ne [IntPtr]::Zero) { [void][Drv098f]::Send($h, 0x00F5, 0, 0, 5000) }
            $s += $d
            $known += $w; Press $w 1
            $s += @(Collect $id $known 5 1)
        }
        else { Press $w 2 }
    }
    Idle $frame
    $snapNames = ''
    foreach ($ref in @((GQ (FX 'a_d3') @('for-each-ref', '--format=%(refname)', 'refs/tandem/')) -split "`n" | Where-Object { $_ })) { $snapNames += ' ' + ((GQ (FX 'a_d3') @('ls-tree', '-r', '--name-only', $ref)) -replace "`n", ',') }
    $qt = J $s
    Row 'D3-RESETHARD' 'Reset Hard: untracked foo/bar and dir are listed and kept in the snapshot' (V ($found -and (Rev (FX 'a_d3') 'HEAD') -eq $tgt -and $qt -like '*foo/bar*' -and $snapNames -like '*foo/bar*' -and $snapNames -match '(^|[ ,])dir(,|$)')) ("reset done {0}; snapshot files:{1}; windows: {2}" -f ((Rev (FX 'a_d3') 'HEAD') -eq $tgt), (Esc $snapNames), $qt)

    # ---- D4-CONTEXT0: diff with 0 lines of context, stage a line
    $r = Open-Repo $id (FX 'a_d4')
    $dw = Open-Diff $id $frame 'IDW_UNSTAGED' 0
    $s = @('<no diff window>')
    if ($dw -ne [IntPtr]::Zero) {
        $row = Select-Changed $dw
        $known = @(Get-Tops $id)
        Post-Cmd $dw 104 # DC_STAGELINES
        $s = @("row $row") + @(Collect $id $known 4 1)
        Close-Top $dw
    }
    Idle $frame
    $cached = GQ (FX 'a_d4') @('diff', '--cached', '--name-only')
    Row 'D4-CONTEXT0' 'context 0: stage a line - refused, index unchanged' (V ($dw -ne [IntPtr]::Zero -and -not $cached -and (J $s) -like '*at least one line of context*')) ("staged '{0}'; windows: {1}" -f $cached, (J $s))

    # ---- D5-UNSTAGEALL: during a merge
    $r = Open-Repo $id (FX 'a_d5')
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_UNSTAGEALL') } @(1) 3
    $mh = Test-Path -LiteralPath ((FX 'a_d5') + '\.git\MERGE_HEAD')
    $cached = GQ (FX 'a_d5') @('diff', '--cached', '--name-only', '--', 'new.txt')
    Row 'D5-UNSTAGEALL' 'Unstage All during a merge with a conflict' (V ($mh -and -not $cached)) ("MERGE_HEAD exists {0}; new.txt still staged '{1}'; windows: {2}" -f $mh, $cached, (J $s))

    # ---- D6-SPARSE: stage in the cone, Undo
    $r = Open-Repo $id (FX 'a_d6')
    $before = GQ (FX 'a_d6') @('ls-files', '-t')
    $s1 = Drive $id $frame { Post-Cmd $frame (Cid 'CM_STAGEALL') } @(1) 3
    $staged = GQ (FX 'a_d6') @('diff', '--cached', '--name-only')
    $s2 = Drive $id $frame { Post-Cmd $frame (Cid 'CM_UNDO') } @(1, 1) 4
    $after = GQ (FX 'a_d6') @('ls-files', '-t')
    $unstaged = -not (GQ (FX 'a_d6') @('diff', '--cached', '--name-only'))
    Row 'D6-SPARSE' 'sparse checkout: stage, Undo - out-of-cone entries keep S' (V ($staged -eq 'in/a.txt' -and $unstaged -and $after -match 'S out/b.txt' -and $after -match 'S out/c.txt')) ("before '{0}'; staged '{1}'; after undo '{2}'; windows: {3}" -f (Esc $before), $staged, (Esc $after), (J ($s1 + $s2)))

    # ---- D7-ITA: Discard of an intent-to-add file
    $r = Open-Repo $id (FX 'a_d7')
    Post-Cmd $frame (Cid 'CM_FILESTATUS'); Start-Sleep -Milliseconds 400
    [void](Select-Row $frame 'IDW_UNSTAGED' 0)
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_DISCARD') } @(1, 1) 4
    $p = (FX 'a_d7') + '\ita.txt'
    $exists = Test-Path -LiteralPath $p; $len = if ($exists) { (Get-Item -LiteralPath $p).Length } else { -1 }
    $inIndex = GQ (FX 'a_d7') @('ls-files', '--', 'ita.txt')
    Row 'D7-ITA' 'Discard of an intent-to-add file' (V (-not ($exists -and $len -eq 0) -and -not $inIndex -and -not $exists)) ("on disk {0} ({1} bytes); in the index '{2}'; windows: {3}" -f $exists, $len, $inIndex, (J $s))

    # ---- D9-LOCKED: index.lock held while the stage records its index tree
    $r = Open-Repo $id (FX 'a_d9')
    Set-Ctl @(('lock write-tree ' + (FX 'a_d9') + '\.git\index.lock'))
    $s1 = Drive $id $frame { Post-Cmd $frame (Cid 'CM_STAGEALL') } @(1) 3
    Set-Ctl @()
    $staged = GQ (FX 'a_d9') @('diff', '--cached', '--name-only')
    $known = @(Get-Tops $id)
    Post-Cmd $frame (Cid 'CM_UNDO')
    $s2 = Collect $id $known 4 2 # (an undo question is cancelled)
    $locks = @(SlowLog-Lines | Where-Object { $_ -match '^\S+ lock ' }).Count
    $undoAsked = @($s2 | Where-Object { $_ -notlike '*cannot be undone safely*' -and $_ -notlike '*no operation to undo*' }).Count
    Row 'D9-LOCKED' 'index.lock held at the stage: Undo not offered' (V ($staged -eq 'a.txt' -and $locks -gt 0 -and $undoAsked -eq 0)) ("staged '{0}'; locks taken {1}; undo windows: {2}" -f $staged, $locks, (J $s2))

    # ---- D10-UNDOCHECKOUT
    $r = Open-Repo $id (FX 'a_d10')
    $s1 = Drive $id $frame { Post-Cmd $frame (Cid 'CM_CHECKOUT') } @(1, 1) 4 -Fill { param($w) [void](Set-Combo $w 'feat') }
    $h1 = GQ (FX 'a_d10') @('symbolic-ref', '--short', '-q', 'HEAD')
    Refresh-Wait $frame
    $s2 = Drive $id $frame { Post-Cmd $frame (Cid 'CM_UNDO') } @(1, 1) 4
    $h2 = GQ (FX 'a_d10') @('symbolic-ref', '--short', '-q', 'HEAD')
    $undoRun = @(SlowLog-Lines | Where-Object { $_ -match 'a_d10' -and $_ -match ' (switch|checkout) ' } | Select-Object -Last 1)
    Row 'D10-UNDOCHECKOUT' 'checkout feat, Undo: back on main' (V ($h1 -eq 'feat' -and $h2 -eq 'main')) ("after checkout '{0}', after undo '{1}'; last run '{2}'; windows: {3}" -f $h1, $h2, (Tail ($undoRun -join '') 200), (J ($s1 + $s2)))

    End-Program $id 'A'
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    $env:GIT_CONFIG_GLOBAL = $oldGlobal; $env:GIT_CONFIG_NOSYSTEM = $null
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Children $p; Kill-Mine $p } }
    [void](Restore-Reg $regFile $existed)
    Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Row 'BUGREPORTS-A' 'bug reports written during the run' (V ($newReports.Count -eq 0)) ("{0} new: {1}" -f $newReports.Count, ($newReports -join ', '))
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails }
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows
