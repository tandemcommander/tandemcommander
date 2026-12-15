<#
.SYNOPSIS
    Feature 455 probe, part C: Git's messages and data read correctly (O3, O6), operations do what
    Git would do (G1-G8) and the main window and the system see what the Git Client did (H1, H2,
    H6), plus P7-OWNERSHIP.

.DESCRIPTION
    Run 1 (QuickSync on - G3 and G4 take the quick path; G2's branch has no upstream, so its pull
    opens the dialog): O3-ENCODING, O6-PREFIX, G1-SEQUENCER, G2-TAGNAME, G3-LOCALUPSTREAM,
    G4-PUSHDEST, G5-MERGEMSG, G6-TAGHASH, G8-CHECKOUTSHA, G8-STASHNOTHING, H1-SUBST, H6-TITLE (+
    the source check of -SrcRoot, the plug-in's sources of the build under test). Run 2 (the
    program started with GIT_TEST_ASSUME_DIFFERENT_OWNER=1): P7-OWNERSHIP, H2-OWNERSHIP.
    G7-REFSPEC is NOT DRIVEN (see its row); H4-SUBSTFOCUS is driven in probe455_f.ps1.

    MUST run through tools\run_on_hidden_desktop.ps1. Exit code = number of FAIL rows. Pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$SrcRoot,
    [string]$ShotDir
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$P455 = Join-Path $Repo 'specs\455-git-client-audit\probe'
if (-not $SrcRoot) { $SrcRoot = Join-Path $Repo 'src\plugins\gitclient' }
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot 'shots_c' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
. (Join-Path $P455 'probe455_lib.ps1')
if (-not ('Tc455Title' -as [type])) {
    Add-Type -TypeDefinition @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class Tc455Title {
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int InternalGetWindowText(IntPtr h, StringBuilder s, int n);
    public static string Get(IntPtr h) { var sb = new StringBuilder(1024); InternalGetWindowText(h, sb, 1024); return sb.ToString(); }
}
'@
}
$script:ReportsAtStart = @(Reports)
Out ("Exe: {0}; gitclient.spl {1}; sources {2}" -f $Exe, (Get-FileHash -LiteralPath (Join-Path (Split-Path $Exe) 'plugins\gitclient\gitclient.spl')).Hash.Substring(0, 16), $SrcRoot)

$Zh = [string][char]0x4E2D; $Zcar = [string][char]0x017E
$Names = @('c_o3', 'c_o6', 'c_g1', 'c_g2', 'c_g2bare', 'c_g2up', 'c_g3', 'c_g3bare', 'c_g4', 'c_g4o', 'c_g4b', 'c_g5', 'c_g6', 'c_g8', 'c_h1', 'c_h6', 'c_own')
function FX([string]$n) { return (Join-Path $FxBase $n) }
function Make-Fixtures {
    $d = FX 'c_o3'; New-Repo $d; G $d @('config', 'i18n.commitEncoding', 'cp1250') | Out-Null; WriteF "$d\a.txt" "o3`n"
    $d = FX 'c_o6'; G $FxBase @('init', '-q', $d) | Out-Null
    $t = (1..12 | ForEach-Object { "line $_" }) -join "`n"
    WriteF "$d\a.txt" $t; WriteF "$d\sub\a.txt" $t; Commit $d 'Twins'
    G $d @('config', 'diff.srcPrefix', 'OLD/sub/') | Out-Null; G $d @('config', 'diff.dstPrefix', 'NEW/sub/') | Out-Null
    WriteF "$d\a.txt" ((1..12 | ForEach-Object { if ($_ -eq 3) { 'changed 3' } else { "line $_" } }) -join "`n")
    # G1: cherry-pick of two commits, the first stops on a conflict; the probe resolves it
    $d = FX 'c_g1'; New-Repo $d
    G $d @('switch', '-q', '-c', 'topic') | Out-Null
    WriteF "$d\a.txt" "topic`n"; Commit $d 'Pick one'
    WriteF "$d\p2.txt" "two`n"; Commit $d 'Pick two'
    G $d @('switch', '-q', 'main') | Out-Null; WriteF "$d\a.txt" "main`n"; Commit $d 'Main side'
    $ErrorActionPreference = 'Continue'; & $RealGit -C $d cherry-pick main..topic *> $null; $ErrorActionPreference = 'Stop'
    WriteF "$d\a.txt" "resolved`n"; G $d @('add', 'a.txt') | Out-Null
    # G2: the remote has a branch "feature" and a tag "feature" at another commit
    $u = FX 'c_g2up'; New-Repo $u
    G $u @('switch', '-q', '-c', 'feature') | Out-Null; WriteF "$u\f.txt" "branch`n"; Commit $u 'Feature branch'
    G $u @('switch', '-q', '-c', 'tagside', 'main') | Out-Null; WriteF "$u\t.txt" "tag`n"; Commit $u 'Tag commit'; G $u @('tag', 'feature') | Out-Null
    G $u @('switch', '-q', 'main') | Out-Null
    G $FxBase @('clone', '-q', '--bare', $u, (FX 'c_g2bare')) | Out-Null
    G $FxBase @('clone', '-q', (FX 'c_g2bare'), (FX 'c_g2')) | Out-Null
    G (FX 'c_g2') @('branch', '--unset-upstream') | Out-Null
    # G3: branch work whose upstream is the local main (remote "."); a remote origin too
    $b = FX 'c_g3bare'; G $FxBase @('init', '-q', '--bare', $b) | Out-Null
    $d = FX 'c_g3'; New-Repo $d; G $d @('remote', 'add', 'origin', $b) | Out-Null; G $d @('push', '-q', '-u', 'origin', 'main') | Out-Null
    G $d @('branch', 'work') | Out-Null; G $d @('branch', '-q', '--set-upstream-to=main', 'work') | Out-Null
    WriteF "$d\m.txt" "main ahead`n"; Commit $d 'Main ahead'
    G $d @('switch', '-q', 'work') | Out-Null
    # G4: upstream origin, pushRemote backup
    foreach ($n in 'c_g4o', 'c_g4b') { G $FxBase @('init', '-q', '--bare', (FX $n)) | Out-Null }
    $d = FX 'c_g4'; New-Repo $d
    G $d @('remote', 'add', 'origin', (FX 'c_g4o')) | Out-Null; G $d @('remote', 'add', 'backup', (FX 'c_g4b')) | Out-Null
    G $d @('push', '-q', '-u', 'origin', 'main') | Out-Null
    G $d @('config', 'branch.main.pushRemote', 'backup') | Out-Null
    WriteF "$d\n.txt" "to push`n"; Commit $d 'To push'
    # G5: a merge with a conflict, resolved by the probe
    $d = FX 'c_g5'; New-Repo $d
    G $d @('switch', '-q', '-c', 'theirs') | Out-Null; WriteF "$d\a.txt" "theirs`n"; Commit $d 'Theirs'
    G $d @('switch', '-q', 'main') | Out-Null; WriteF "$d\a.txt" "mine`n"; Commit $d 'Mine'
    $ErrorActionPreference = 'Continue'; & $RealGit -C $d merge theirs *> $null; $ErrorActionPreference = 'Stop'
    WriteF "$d\a.txt" "resolved`n"; G $d @('add', 'a.txt') | Out-Null
    $d = FX 'c_g6'; New-Repo $d
    $d = FX 'c_g8'; New-Repo $d; WriteF "$d\b.txt" "b`n"; Commit $d 'Second'; WriteF "$d\untracked.txt" "u`n"
    $d = FX 'c_h1'; New-Repo $d
    G $d @('branch', 'other') | Out-Null
    $d = FX 'c_h6'; New-Repo $d; WriteF ("$d\z" + $Zh + '.txt') "one`n"; Commit $d 'Wide name'; WriteF ("$d\z" + $Zh + '.txt') "two`n"
    $d = FX 'c_own'; New-Repo $d; WriteF "$d\sub\s.txt" "s`n"; Commit $d 'Sub folder'
}
function Commit-Text([IntPtr]$Frame, [string]$Text) { Post-Cmd $Frame (Cid 'CM_FILESTATUS'); Start-Sleep -Milliseconds 300; $e = Kid $Frame (Cid 'IDW_COMMITEDIT'); if ($e -ne [IntPtr]::Zero) { [void][Drv098f]::SetText($e, $Text, 5000) }; return ($e -ne [IntPtr]::Zero) }
function Raw([string]$Dir, [string]$A) { $f = Join-Path $FxBase 'raw.bin'; cmd.exe /c "`"$RealGit`" -C `"$Dir`" $A > `"$f`" 2>nul" | Out-Null; return [IO.File]::ReadAllBytes($f) }

$fails = 0
$regFile = Join-Path $env:TEMP ('tc455c_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
$subst = $null
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg; $env:GIT_CONFIG_NOSYSTEM = '1'
    $env:TC455_CTL = $CtlFile; $env:TC455_SLOW_LOG = $SlowLog; $env:TC455_REAL_GIT = $RealGit
    Fx-Reset $Names
    [void](Build-Helpers)
    Make-Fixtures
    Out ("Fixtures under {0}" -f $FxBase)

    Set-Config
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    Set-GcOptions @{ RestoreTabs = 0; BackgroundFetch = 0; QuickSync = 1; ConfirmHarmless = 0 } @{ GitPath = (Join-Path $BinDir 'git.exe') }
    $StartDir = FX 'c_g6'
    $id = Start-Tc (FX 'c_g6')
    Start-Sleep -Milliseconds 1000

    # ---- O3-ENCODING
    $r = Open-Repo $id (FX 'c_o3'); $frame = $r[0]; if ($frame -eq [IntPtr]::Zero) { throw 'no Git window' }
    [Tc449]::Size($frame, 1280, 800)
    [void](Wait-Until { (P $frame 'Unstaged') -gt 0 } 8)
    Post-Cmd $frame (Cid 'CM_STAGEALL'); Idle $frame
    [void](Wait-Until { (P $frame 'Staged') -gt 0 } 8); Start-Sleep -Milliseconds 500
    [void](Commit-Text $frame ('Zmena ' + $Zcar))
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_COMMIT') } @(1) 3
    [void](Wait-Until { (GQ (FX 'c_o3') @('rev-list', '--count', 'HEAD')) -eq '2' } 8)
    $bytes = Raw (FX 'c_o3') 'cat-file commit HEAD'
    $txt = [Text.Encoding]::GetEncoding(28591).GetString($bytes)
    $hasEnc = $txt -match "`nencoding "
    $utf8z = $txt.Contains(([Text.Encoding]::GetEncoding(28591).GetString([byte[]](0xC5, 0xBE))))
    Row 'O3-ENCODING' 'i18n.commitEncoding=cp1250: a commit with z-caron through the plug-in' (V (-not $hasEnc -and $utf8z)) ("encoding header {0}; subject bytes UTF-8 {1}; commit object '{2}'; windows {3}" -f $hasEnc, $utf8z, (Tail ($txt -replace "`n", ' / ') 160), (J $s))

    # ---- O6-PREFIX
    $r = Open-Repo $id (FX 'c_o6')
    $dw = Open-Diff $id $frame 'IDW_UNSTAGED' 0
    $s = @('<no diff window>')
    if ($dw -ne [IntPtr]::Zero) { $row = Select-Changed $dw; $known = @(Get-Tops $id); Post-Cmd $dw 104; $s = @("row $row") + @(Collect $id $known 3 1); Close-Top $dw }
    Idle $frame
    $cached = GQ (FX 'c_o6') @('diff', '--cached', '--name-only')
    Row 'O6-PREFIX' 'diff.srcPrefix=OLD/sub/: stage one line of a.txt' (V ($cached -eq 'a.txt')) ("staged '{0}'; windows: {1}" -f ($cached -replace "`n", ','), (J $s))

    # ---- G1-SEQUENCER: commit the resolved pick; the queue goes on
    $r = Open-Repo $id (FX 'c_g1')
    [void](Commit-Text $frame '')
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_COMMIT') } @(1, 1) 4
    Idle $frame
    $p2 = GQ (FX 'c_g1') @('cat-file', '-e', 'HEAD:p2.txt'); $p2ok = $LASTEXITCODE -eq 0 -or (GQ (FX 'c_g1') @('ls-tree', '--name-only', 'HEAD', 'p2.txt')) -eq 'p2.txt'
    $seq = Test-Path -LiteralPath ((FX 'c_g1') + '\.git\sequencer')
    Row 'G1-SEQUENCER' 'cherry-pick of two, the first resolved and committed: the second follows' (V ($p2ok -and -not $seq)) ("HEAD has p2.txt {0}; sequencer left {1}; log '{2}'; windows: {3}" -f $p2ok, $seq, ((GQ (FX 'c_g1') @('log', '-3', '--format=%s')) -replace "`n", ' / '), (J $s))

    # ---- G2-TAGNAME: Pull dialog, branch "feature" (a tag of that name exists)
    $r = Open-Repo $id (FX 'c_g2')
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_PULL') } @(1, 1, 1) 5 -Fill { param($w) [void](Set-Combo $w 'feature' 1) }
    Idle $frame
    $want = Rev (FX 'c_g2bare') 'refs/heads/feature'; $tag = Rev (FX 'c_g2bare') 'refs/tags/feature'
    $head = Rev (FX 'c_g2') 'HEAD'
    $hasBranch = (GQ (FX 'c_g2') @('merge-base', '--is-ancestor', $want, 'HEAD')) -eq '' -and $LASTEXITCODE -eq 0
    $hasTag = $false; $ErrorActionPreference = 'Continue'; & $RealGit -C (FX 'c_g2') merge-base --is-ancestor $tag HEAD 2>$null; $hasTag = $LASTEXITCODE -eq 0
    & $RealGit -C (FX 'c_g2') merge-base --is-ancestor $want HEAD 2>$null; $hasBranch = $LASTEXITCODE -eq 0; $ErrorActionPreference = 'Stop'
    Row 'G2-TAGNAME' 'pull of branch feature beside a tag feature' (V ($hasBranch -and -not $hasTag)) ("HEAD has the branch {0}, the tag's commit {1}; windows: {2}" -f $hasBranch, $hasTag, (J $s))

    # ---- G3-LOCALUPSTREAM: work tracks the local main; quick Pull
    $r = Open-Repo $id (FX 'c_g3')
    $cdb = 'C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\cdb.exe'
    $sym = (Split-Path $Exe) + ';' + (Join-Path (Split-Path $Exe) 'plugins\gitclient')
    $cf = Join-Path $env:TEMP 'tc493_g3cdb_cmds.txt'
    [IO.File]::WriteAllText($cf, "sxe -c `".echo FIRSTCHANCE; ~.; k 50; gn`" eh`r`nsxe -c `".echo FIRSTCHANCE; ~.; k 50; gn`" av`r`nsxe -c `".echo THREADEXIT; ~.; k 10; gn`" et`r`ng`r`n")
    $cdbLog = Join-Path $env:TEMP 'tc493_g3cdb.txt'
    $cdbIn = Join-Path $env:TEMP 'tc493_g3cdb_in.txt'; [IO.File]::WriteAllText($cdbIn, '')
    $cdbProc = Start-Process -FilePath $cdb -ArgumentList @('-p', $id, '-y', ('"' + $sym + '"'), '-cf', ('"' + $cf + '"')) -RedirectStandardOutput $cdbLog -RedirectStandardInput $cdbIn -PassThru -WindowStyle Hidden
    Start-Sleep -Seconds 4
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_PULL') } @(1, 1) 4
    Idle $frame
    $ok = (Rev (FX 'c_g3') 'work') -eq (Rev (FX 'c_g3') 'main')
    $diag = @(Get-CimInstance Win32_Process | Where-Object { $_.Name -match 'git|askpass|upload|sh\.exe' } | ForEach-Object { '{0} {1} parent {2}: {3}' -f $_.ProcessId, $_.Name, $_.ParentProcessId, $_.CommandLine })
    Out ('G3 DIAG processes at 4 s: ' + ($diag -join ' ## '))
    Out ('G3 DIAG cdb log: ' + $cdbLog)
    $sw3 = [Diagnostics.Stopwatch]::StartNew(); [void](Wait-Until { (Rev (FX 'c_g3') 'work') -eq (Rev (FX 'c_g3') 'main') } 30)
    Out ('G3 DIAG work = main after a further {0:N1} s: {1}' -f $sw3.Elapsed.TotalSeconds, ((Rev (FX 'c_g3') 'work') -eq (Rev (FX 'c_g3') 'main')))
    $diag = @(Get-CimInstance Win32_Process | Where-Object { $_.Name -match 'git|askpass|upload|sh\.exe' } | ForEach-Object { '{0} {1} parent {2}: {3}' -f $_.ProcessId, $_.Name, $_.ParentProcessId, $_.CommandLine })
    Out ('G3 DIAG processes later: ' + ($diag -join ' ## '))
    Row 'G3-LOCALUPSTREAM' 'pull of a branch whose upstream is local (remote ".")' (V $ok) ("work = main {0}; windows: {1}" -f $ok, (J $s))

    # ---- G4-PUSHDEST: pushRemote = backup
    $r = Open-Repo $id (FX 'c_g4')
    $o0 = Rev (FX 'c_g4o') 'main'
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_PUSH') } @(1, 1) 4
    Idle $frame
    $toBackup = (Rev (FX 'c_g4b') 'main') -eq (Rev (FX 'c_g4') 'HEAD'); $originSame = (Rev (FX 'c_g4o') 'main') -eq $o0
    Row 'G4-PUSHDEST' 'push of main with branch.main.pushRemote=backup' (V ($toBackup -and $originSame)) ("backup has HEAD {0}; origin unchanged {1}; windows: {2}" -f $toBackup, $originSame, (J $s))

    # ---- G5-MERGEMSG: the resolved merge committed with the prepared message
    $r = Open-Repo $id (FX 'c_g5')
    [void](Commit-Text $frame '')
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_COMMIT') } @(1) 3
    $msg = GQ (FX 'c_g5') @('log', '-1', '--format=%B')
    $merged = (GQ (FX 'c_g5') @('rev-list', '--parents', '-n', '1', 'HEAD')).Split(' ').Count -eq 3
    Row 'G5-MERGEMSG' 'merge commit with the prepared message: no "# Conflicts" lines' (V ($merged -and $msg -notmatch '(?m)^#')) ("merge commit {0}; message '{1}'; windows {2}" -f $merged, (Esc $msg), (J $s))

    # ---- G6-TAGHASH: an annotated tag whose message starts with "#"
    $r = Open-Repo $id (FX 'c_g6')
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_TAG') } @(1, 1) 4 -Fill {
        param($w)
        $ed = @(Kids-Of $w 'Edit'); if ($ed.Count -ge 2) { [void][Drv098f]::SetText($ed[0], 'v1', 5000); [void][Drv098f]::SetText($ed[1], '#123 fix', 5000) }
    }
    $tagObj = GQ (FX 'c_g6') @('cat-file', 'tag', 'v1')
    Row 'G6-TAGHASH' 'annotated tag with the message "#123 fix"' (V ($tagObj -match '(?m)^#123 fix')) ("tag object '{0}'; windows: {1}" -f (Tail ($tagObj -replace "`n", ' / ') 200), (J $s))

    # ---- G8-CHECKOUTSHA: a commit id typed in Checkout
    $r = Open-Repo $id (FX 'c_g8')
    $sha = Rev (FX 'c_g8') 'HEAD~1'
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_CHECKOUT') } @(1, 1, 1) 4 -Fill { param($w) [void](Set-Combo $w $sha) }
    $detached = -not (GQ (FX 'c_g8') @('symbolic-ref', '-q', 'HEAD')) -and (Rev (FX 'c_g8') 'HEAD') -eq $sha
    Row 'G8-CHECKOUTSHA' 'Checkout of a typed commit id' (V $detached) ("HEAD detached at it {0}; windows: {1}" -f $detached, (J $s))
    G (FX 'c_g8') @('switch', '-q', 'main') | Out-Null; Refresh-Wait $frame

    # ---- G8-STASHNOTHING: Stash with only an untracked file (not included)
    $s = Drive $id $frame { Post-Cmd $frame (Cid 'CM_STASH') } @(1, 1) 4 -Fill {
        param($w)
        [void](Set-Edit $w 'nothing')
        foreach ($c in (Kids-Of $w 'Button')) { [void][Drv098f]::Send($c, 0x00F1, 0, 0, 3000) } # BM_SETCHECK 0 (include untracked off)
    }
    $list = GQ (FX 'c_g8') @('stash', 'list')
    Row 'G8-STASHNOTHING' 'Stash with nothing to put aside: said so' (V (-not $list -and (J $s) -like '*no local changes to put aside*')) ("stash list '{0}'; windows: {1}" -f $list, (J $s))

    Row-ND 'G7-REFSPEC' 'delete a remote branch mapped by a team/* refspec' 'the command takes its target from the sidebar row of a remote-tracking branch (CtxRef); the probe helpers focus local branch rows only (TcGit.SideKind of a remote row is not published) - not built within the time box; SalGitRemoteBranchFromTracking is covered by saltests'
    Row-ND 'H4-SUBSTFOCUS' 'the focused folder is the root by identity' 'driven in probe455_f.ps1 (review round 2: Git resolves a SUBST drive, so the panel at its root with the repository folder focused is the case)'

    # ---- H6-TITLE: the diff window of a file named with a character outside the code page
    $r = Open-Repo $id (FX 'c_h6')
    $dw = Open-Diff $id $frame 'IDW_UNSTAGED' 0
    $t = if ($dw -ne [IntPtr]::Zero) { [Tc455Title]::Get($dw) } else { '<no diff window>' }
    if ($dw -ne [IntPtr]::Zero) { Close-Top $dw }
    $src = Join-Path $SrcRoot 'gcdiffwnd.cpp'
    $setText = @(Select-String -LiteralPath $src -Pattern 'SetWindowTextW\(HWindow' | ForEach-Object { 'gcdiffwnd.cpp:' + $_.LineNumber })
    Row 'H6-TITLE' 'diff window title of z<U+4E2D>.txt; no SetWindowTextW on the top-level diff window' (V ($t.StartsWith('z' + $Zh + '.txt') -and $setText.Count -eq 0)) ("title '{0}'; SetWindowTextW(HWindow) in {1}: {2}" -f (Esc $t), $src, $(if ($setText.Count) { $setText -join ', ' } else { 'none' }))

    # ---- H1-SUBST: opened through a SUBST drive; Show in Panel names that spelling
    $letter = Free-DriveLetter
    if ($letter) { cmd.exe /c "subst ${letter}: $FxBase" | Out-Null; $subst = $letter }
    $sp = "${letter}:\c_h1"
    $r = Open-Repo $id $sp
    [void](Do-ChangeDir $id $FxBase)
    Post-Cmd $frame (Cid 'CM_SHOWINPANEL'); Start-Sleep -Milliseconds 1500
    $loc = Get-Loc $id
    Row 'H1-SUBST' 'opened from a SUBST drive: Show in Panel goes to that spelling' (V ($loc.TrimEnd('\') -ieq $sp)) ("panel at '{0}' (want '{1}'); top level runs: {2}" -f $loc, $sp, (Tail ((@(SlowLog-Lines | Where-Object { $_ -match 'show-toplevel|show-prefix' }) | Select-Object -Last 1) -join '') 200))
    End-Program $id 'C1'
    if ($subst) { cmd.exe /c "subst ${subst}: /d" | Out-Null; $subst = $null }

    # ==== run 2: Git reports another owner for every repository
    Set-GcOptions @{ RestoreTabs = 0; BackgroundFetch = 0 } @{ GitPath = (Join-Path $BinDir 'git.exe') }
    Set-Ctl @('slow 4000 safe\.directory=C:/tc455_probe/c_own')
    $n0 = @(SlowLog-Lines | Where-Object { $_ -match '^\S+ sleep ' }).Count
    $StartDir = FX 'c_g6'
    $env:GIT_TEST_ASSUME_DIFFERENT_OWNER = '1'
    try { $id = Start-Tc ((FX 'c_own') + '\sub') } finally { $env:GIT_TEST_ASSUME_DIFFERENT_OWNER = $null }
    Start-Sleep -Milliseconds 1000
    $known = @(Get-Tops $id)
    [void](Open-GitFromPanel $id (Get-LeftList $id))
    $frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $id; $script:frame -ne [IntPtr]::Zero } 10)
    $slept = Wait-Until { @(SlowLog-Lines | Where-Object { $_ -match '^\S+ sleep ' }).Count -gt $n0 } 10
    Start-Sleep -Milliseconds 400
    $alive = if ($frame -ne [IntPtr]::Zero) { Ping $frame 1000 } else { $false }
    Set-Ctl @()
    $seen = @(); $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 15) {
        $w = Wait-NewWin $id $known 0.5
        if ($w -ne [IntPtr]::Zero -and $w -ne $frame) { $known += $w; $seen += (WinDescL $w); Press $w 1 }
        elseif ($w -eq $frame) { $known += $w }
        if ($frame -ne [IntPtr]::Zero -and (Frame-Title $frame) -like 'c_own *' -and $sw.Elapsed.TotalSeconds -gt 6) { break }
    }
    Row 'P7-OWNERSHIP' 'the ownership question''s discovery (slow): the Git window answers' (V ($slept -and $alive)) ("slow call seen {0}; WM_NULL answered {1}" -f $slept, $alive)
    $owners = @($seen | Where-Object { $_ -match 'safe' -or $_ -match 'owner' }).Count
    $entries = @((GQ $FxBase @('config', '--global', '--get-all', 'safe.directory')) -split "`n" | Where-Object { $_ })
    Row 'H2-OWNERSHIP' 'a subfolder of a repository owned by another user: one question, one entry, the repository opens' (V ($owners -eq 1 -and $entries.Count -eq 1 -and $frame -ne [IntPtr]::Zero -and (Frame-Title $frame) -like 'c_own *')) ("ownership questions {0}; safe.directory entries {1} ({2}); title '{3}'; windows: {4}" -f $owners, $entries.Count, ($entries -join ', '), (Esc (Frame-Title $frame)), (J $seen))
    End-Program $id 'C2'
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    Set-Ctl @()
    if ($subst) { cmd.exe /c "subst ${subst}: /d" | Out-Null }
    $env:GIT_CONFIG_GLOBAL = $oldGlobal; $env:GIT_CONFIG_NOSYSTEM = $null; $env:GIT_TEST_ASSUME_DIFFERENT_OWNER = $null
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Children $p; Kill-Mine $p } }
    [void](Restore-Reg $regFile $existed)
    Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Row 'BUGREPORTS-C' 'bug reports written during the run' (V ($newReports.Count -eq 0)) ("{0} new: {1}" -f $newReports.Count, ($newReports -join ', '))
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails }
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows
