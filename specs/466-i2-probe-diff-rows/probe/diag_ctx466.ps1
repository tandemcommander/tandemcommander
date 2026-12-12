<#
.SYNOPSIS
    Feature 449 probe I2: the working copy and the commit - staging by hunk and by line with byte
    fidelity (SC-006), unstaging, discard + Undo restoring the bytes, the Recycle Bin for an
    untracked file, commit, amend, sign-off, the message draft surviving a window close.

.DESCRIPTION
    Fixture %TEMP%\tc449\stage, built here with plain git: crlf.txt (CRLF), cp1250.txt (code page
    1250 bytes), nofinal.txt (no final newline), a Unicode file name and a name with '[' - each
    with two or three separate changes (hunks) - and an untracked file. A copy of the fixture
    (stage_ref) is the reference: `git add -p` answering "y, q" stages the first hunk there; the
    index blob the Git window stages for the same hunk must have the same id. Line staging is
    compared with the expected bytes computed here (HEAD with exactly the selected line applied).

    The Git window is driven by its commands (WM_COMMAND ids from gccmds.h), the diff window by
    mouse messages on its body (the row height comes from the window property TcGit.RowH) and its
    commands (104 stage lines, 105 unstage lines, 106 discard lines). Confirmations are answered
    with IDOK (the action button) - except the permanent-deletion question, which is cancelled.

    Rows: HUNK-<file>, LINE-PLUS, LINE-MINUS, UNSTAGE-HUNK, DISCARD-HUNK, UNDO, RECYCLE, COMMIT, DISCARD-RENAME, DISCARD-BLOCKED,
    AMEND, SIGNOFF, DRAFT, LEAKS, EXIT. MUST run through tools\run_on_hidden_desktop.ps1. Exit
    code = number of FAIL rows. Pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$ShotDir,
    [string]$Lib,
    [int]$Ctx = -1,
    [int]$Sbs = -1
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
if (-not $Lib) { $Lib = Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1' }
. $Lib
if (-not $ShotDir) { $ShotDir = Join-Path $env:TEMP 'tc466_shots' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $PSScriptRoot '..\..\449-git-client-plugin\probe\gc_probe_lib.ps1')
$script:ReportsAtStart = @(Reports)

# ---- fixture -----------------------------------------------------------------------------------
$FxRoot = $TempRoot + '\tc449'
$Stage = $FxRoot + '\stage'
$Ref = $FxRoot + '\stage_ref'
$Enc = New-Object Text.UTF8Encoding($false)
$Cp = [Text.Encoding]::GetEncoding(1250)
$NameU = [string][char]0x010D + 'e' + [char]0x0161 + 'tina ' + [char]0x017E + '.txt'
$NameB = '[x] name.txt'
function G([string]$Dir, [string[]]$a, [string]$In) {
    $psi = New-Object Diagnostics.ProcessStartInfo
    $psi.FileName = 'git.exe'
    # the fixture is written with core.autocrlf=false; `checkout -p` (the discard reference) runs with
    # the user's own configuration, as the Git window does
    $q = @('-C', $Dir, '-c', 'core.quotepath=false') + $a
    if ($a[0] -ne 'checkout') { $q = @('-C', $Dir, '-c', 'core.autocrlf=false', '-c', 'core.quotepath=false') + $a }
    $psi.Arguments = ($q | ForEach-Object { if ($_ -match '[\s"\[]' -or $_ -eq '') { '"' + ($_ -replace '"', '\"') + '"' } else { $_ } }) -join ' '
    $psi.UseShellExecute = $false; $psi.RedirectStandardOutput = $true; $psi.RedirectStandardError = $true; $psi.RedirectStandardInput = $true
    $psi.StandardOutputEncoding = $Enc
    $psi.EnvironmentVariables['GIT_AUTHOR_DATE'] = '1700000000 +0100'; $psi.EnvironmentVariables['GIT_COMMITTER_DATE'] = '1700000000 +0100'
    $p = [Diagnostics.Process]::Start($psi)
    if ($In) { $p.StandardInput.Write($In) }
    $p.StandardInput.Close()
    $o = $p.StandardOutput.ReadToEnd(); $e = $p.StandardError.ReadToEnd(); $p.WaitForExit()
    $script:GLastExit = $p.ExitCode
    if ($p.ExitCode -ne 0 -and $a[0] -notin @('diff', 'add')) { throw ("git " + ($a -join ' ') + " in $Dir failed: " + $e) }
    return $o
}
function Lines([int]$n, [string]$fmt, [string]$eol) { $s = ''; for ($k = 1; $k -le $n; $k++) { $s += ($fmt -f $k) + $eol }; return $s }
function Make-Fixture {
    foreach ($d in @($Stage, $Ref)) { if (Test-Path -LiteralPath $d) { Remove-Item -LiteralPath $d -Recurse -Force } }
    [void][IO.Directory]::CreateDirectory($Stage)
    & git.exe -c init.defaultBranch=main init -q $Stage | Out-Null
    G $Stage @('config', 'user.name', 'Fixture User') | Out-Null
    G $Stage @('config', 'user.email', 'fixture@example.invalid') | Out-Null
    [IO.File]::WriteAllText("$Stage\crlf.txt", (Lines 60 'line {0}' "`r`n"), $Enc)
    $cz = [string][char]0x0159 + [char]0x00ED + [char]0x0161 + [char]0x017E
    [IO.File]::WriteAllBytes("$Stage\cp1250.txt", $Cp.GetBytes((Lines 20 ("r{0} $cz") "`r`n")))
    [IO.File]::WriteAllText("$Stage\nofinal.txt", (Lines 12 'n {0}' "`n").TrimEnd("`n"), $Enc)
    [IO.File]::WriteAllText("$Stage\$NameU", (Lines 20 'u {0}' "`n"), $Enc)
    [IO.File]::WriteAllText("$Stage\$NameB", (Lines 20 'b {0}' "`n"), $Enc)
    G $Stage @('add', '-A') | Out-Null
    G $Stage @('commit', '-q', '-m', 'Base') | Out-Null
    # the changes: separate hunks (more than 6 lines apart)
    $t = [IO.File]::ReadAllText("$Stage\crlf.txt")
    $t = $t.Replace("line 10`r`n", "line 10 changed`r`n").Replace("line 40`r`n", "line 40 changed`r`n").Replace("line 50`r`n", "")
    [IO.File]::WriteAllText("$Stage\crlf.txt", $t, $Enc)
    $t = $Cp.GetString([IO.File]::ReadAllBytes("$Stage\cp1250.txt"))
    $t = $t.Replace("r3 $cz", "r3 $cz zm" + [char]0x011B + "na").Replace("r15 $cz", "r15 " + [char]0x00FA + "prava")
    [IO.File]::WriteAllBytes("$Stage\cp1250.txt", $Cp.GetBytes($t))
    [IO.File]::WriteAllText("$Stage\nofinal.txt", ((Lines 12 'n {0}' "`n").TrimEnd("`n")).Replace("n 2`n", "n 2 changed`n").Replace("n 12", "n 12 changed"), $Enc)
    foreach ($f in @($NameU, $NameB)) {
        $t = [IO.File]::ReadAllText("$Stage\$f"); $p = $t.Substring(0, 1)
        $t = $t.Replace("$p 2`n", "$p 2 changed`n").Replace("$p 18`n", "$p 18 changed`n")
        [IO.File]::WriteAllText("$Stage\$f", $t, $Enc)
    }
    [IO.File]::WriteAllText("$Stage\trash me.txt", "untracked, to the Recycle Bin`n", $Enc)
    Copy-Item -LiteralPath $Stage -Destination $Ref -Recurse
}
function Sha([string]$Path) {
    # the window may be replacing the file this moment (Undo writes through a temporary file): retry
    for ($t = 0; $t -lt 20; $t++) { try { return (Get-FileHash -LiteralPath $Path -Algorithm SHA256 -ErrorAction Stop).Hash } catch { Start-Sleep -Milliseconds 100 } }
    return ''
}
function IndexBlob([string]$Dir, [string]$Name) { return (G $Dir @('rev-parse', ":$Name")).Trim() }
function HeadBlob([string]$Dir, [string]$Name) { return (G $Dir @('rev-parse', "HEAD:$Name")).Trim() }
function BlobOf([byte[]]$Bytes) {
    $tmp = Join-Path $FxRoot ('blob_' + [Guid]::NewGuid().ToString('N'))
    [IO.File]::WriteAllBytes($tmp, $Bytes)
    $h = (G $Stage @('hash-object', '--no-filters', $tmp)).Trim()
    Remove-Item -LiteralPath $tmp -Force
    return $h
}
function HeadBytes([string]$Name) { return $Enc.GetBytes((G $Stage @('cat-file', 'blob', "HEAD:$Name"))) } # (ASCII files only)
function Wait-Until([scriptblock]$Cond, [int]$Seconds = 10) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (& $Cond) { return $true }; Start-Sleep -Milliseconds 150 }
    return [bool](& $Cond)
}
# answers a confirmation of the window with IDOK (or IDCANCEL); returns its text
function Answer-Dialog([int]$Id, [object[]]$Known, [int]$Button = 1, [int]$Seconds = 6) {
    $w = Wait-NewWin $Id $Known $Seconds
    if ($w -eq [IntPtr]::Zero) { return $null }
    $d = WinDesc $w
    # a Yes/No message box has no IDOK: its "yes" is IDYES
    if ($Button -eq 1 -and @([Drv098f]::Kids($w) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 6 }).Count) { $Button = 6 }
    Post-Cmd $w $Button
    [void](Wait-Until { -not [Drv098f]::IsWindow($w) } 5)
    return $d
}

# ---- driving the Git window --------------------------------------------------------------------
$DC_STAGELINES = 104; $DC_UNSTAGELINES = 105; $DC_DISCARDLINES = 106
function Diff-Body([IntPtr]$Dw) {
    $best = [IntPtr]::Zero; $bestH = 0
    foreach ($c in [Drv098f]::Kids($Dw)) {
        if (-not [Drv098f]::IsWindowVisible($c)) { continue }
        $r = New-Object Drv098f+RECT
        [void][Drv098f]::GetWindowRect($c, [ref]$r)
        $h = $r.Bottom - $r.Top
        if ($h -gt $bestH) { $best = $c; $bestH = $h }
    }
    return $best
}
function Click-Row([IntPtr]$Dw, [int]$Row, [switch]$Shift) {
    $body = Diff-Body $Dw
    $rh = [int][Tc449]::Prop($Dw, 'TcGit.RowH'); if ($rh -le 0) { $rh = 20 }
    $y = $Row * $rh + [int]($rh / 2); $x = 300
    $lp = ($y -shl 16) -bor $x
    $mk = 1; if ($Shift) { $mk = $mk -bor 4 }
    [void][Drv098f]::Send($body, 0x0201, $mk, $lp, 5000)
    [void][Drv098f]::Send($body, 0x0202, ($mk -band 4), $lp, 5000)
    return [int][Tc449]::Prop($Dw, 'TcGit.Sel')
}
# opens the diff window of row k of a File Status list (1 staged, 2 unstaged)
function Open-Diff([int]$Id, [IntPtr]$Frame, [string]$ListName, [int]$K) {
    $list = Kid $Frame (Cid $ListName)
    if ($list -eq [IntPtr]::Zero) { return [IntPtr]::Zero }
    SendKey $list 0x24
    for ($i = 0; $i -lt $K; $i++) { SendKey $list 0x28 }
    Start-Sleep -Milliseconds 200
    $known = Get-Tops $Id
    Post-Cmd $Frame (Cid 'CM_SHOWDIFF')
    $dw = Wait-NewWin $Id $known 6
    if ($dw -ne [IntPtr]::Zero) { [void](Wait-Until { [Tc449]::Prop($dw, 'TcGit.Rows') -gt 0 } 6) }
    return $dw
}
function Close-Win([IntPtr]$W) { if ([Drv098f]::IsWindow($W)) { [void][Drv098f]::PostMessageW($W, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); [void](Wait-Until { -not [Drv098f]::IsWindow($W) } 5) } }
# the row of each unstaged file (by the diff window's title "<name> - Unstaged changes - ...")
function Map-Unstaged([int]$Id, [IntPtr]$Frame) {
    $map = @{}
    $n = [int][Tc449]::Prop($Frame, 'TcGit.Unstaged')
    for ($k = 0; $k -lt $n; $k++) {
        $dw = Open-Diff $Id $Frame 'IDW_UNSTAGED' $k
        if ($dw -eq [IntPtr]::Zero) { continue }
        $t = [Drv098f]::Txt($dw)
        $name = ($t -split (' ' + [char]0x2014 + ' '))[0] # the title: name, view, Git Client
        $map[$name] = $k
        Close-Win $dw
    }
    return $map
}
function Refresh-Wait([IntPtr]$Frame) { Post-Cmd $Frame (Cid 'CM_REFRESH'); Start-Sleep -Milliseconds 400; [void](Wait-Until { [Tc449]::Prop($Frame, 'TcGit.Busy') -eq 0 } 10); Start-Sleep -Milliseconds 400 }
function CommitEdit([IntPtr]$Frame) { return (Kid $Frame (Cid 'IDW_COMMITEDIT')) }

# ---- run ---------------------------------------------------------------------------------------
$fails = 0
$regFile = Join-Path $env:TEMP ('tc449_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
try {
    Make-Fixture
    Out ("Fixture: {0}; status lines {1}" -f $Stage, @((G $Stage @('status', '--porcelain')) -split "`n" | Where-Object { $_ }).Count)
    # the reference: `git add -p` "y, q" stages the first hunk of each file
    $refBlob = @{}
    foreach ($f in @('crlf.txt', 'cp1250.txt', 'nofinal.txt', $NameU, $NameB)) {
        G $Ref @('reset', '-q') | Out-Null
        G $Ref @('add', '-p', '--', $f) "y`nq`n" | Out-Null
        $refBlob[$f] = IndexBlob $Ref $f
    }
    G $Ref @('reset', '-q') | Out-Null

    Set-Config
    Set-GcProbeEnv # (466 review 1: the tester's saved tabs set aside; diff options deliberately NOT pinned here)
    if ($Ctx -ge 0) { & reg.exe add "$RegKey\Settings\Plugins Configuration\GITCLIENT\Options" /v DiffContext /t REG_DWORD /d $Ctx /f | Out-Null }
    if ($Sbs -ge 0) { & reg.exe add "$RegKey\Settings\Plugins Configuration\GITCLIENT\Options" /v DiffSideBySide /t REG_DWORD /d $Sbs /f | Out-Null }
    Out ("Options: Ctx={0} Sbs={1}" -f $Ctx, $Sbs)
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    $StartDir = $Stage
    $id = Start-Tc $Stage
    Start-Sleep -Milliseconds 1200
    $ke = Open-GitFromPanel $id (Get-LeftList $id)
    $frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $id; $script:frame -ne [IntPtr]::Zero } 15)
    if ($frame -eq [IntPtr]::Zero) { throw "no Git window (key '$ke')" }
    [void](Wait-Until { [Tc449]::Prop($frame, 'TcGit.HistoryRows') -gt 0 } 15)
    [void][Tc449]::ShowWindow($frame, 9); [Tc449]::Size($frame, 1280, 800)
    Post-Cmd $frame (Cid 'CM_FILESTATUS')
    [void](Wait-Until { [Tc449]::Prop($frame, 'TcGit.Unstaged') -ge 6 } 10)
    $map = Map-Unstaged $id $frame
    Out ("Unstaged rows: " + (($map.GetEnumerator() | Sort-Object Value | ForEach-Object { "{0}={1}" -f $_.Value, (Esc $_.Key) }) -join ', '))

    # HUNK-<file>: the first hunk staged through the diff window = git add -p "y"
    foreach ($f in @('crlf.txt', 'cp1250.txt', 'nofinal.txt', $NameU, $NameB)) {
        if (-not $map.ContainsKey($f)) { Row ("HUNK-" + (Esc $f)) 'stage hunk 1' 'FAIL' 'file not in the unstaged list'; continue }
        $dw = Open-Diff $id $frame 'IDW_UNSTAGED' $map[$f]
        if ($dw -eq [IntPtr]::Zero) { Row ("HUNK-" + (Esc $f)) 'stage hunk 1' 'FAIL' 'no diff window'; continue }
        if ($f -eq 'crlf.txt') { [void](Snap $dw 'diff_crlf_before') }
        $sel = Click-Row $dw 0
        [void][Drv098f]::PostMessageW($dw, 0x0111, [IntPtr]$DC_STAGELINES, [IntPtr]::Zero)
        $ok = Wait-Until { (IndexBlob $Stage $f) -ne (HeadBlob $Stage $f) } 10
        $got = IndexBlob $Stage $f
        Row ("HUNK-" + (Esc $f)) 'stage hunk 1' (V ($got -eq $refBlob[$f])) ("selected {0} lines; index {1} / git add -p {2}" -f $sel, $got.Substring(0, 10), $refBlob[$f].Substring(0, 10))
        Close-Win $dw
        G $Stage @('reset', '-q', '--', $f) | Out-Null
    }
    Refresh-Wait $frame

    # LINE-PLUS / LINE-MINUS: one line of crlf.txt's second hunk (line 40 changed: '-' row 13, '+' row 14)
    $head = $Enc.GetString((HeadBytes 'crlf.txt'))
    foreach ($case in @(@('LINE-PLUS', 14, $head.Replace("line 40`r`n", "line 40`r`nline 40 changed`r`n")), @('LINE-MINUS', 13, $head.Replace("line 40`r`n", "")))) {
        $dw = Open-Diff $id $frame 'IDW_UNSTAGED' $map['crlf.txt']
        $sel = Click-Row $dw $case[1]
        [void][Drv098f]::PostMessageW($dw, 0x0111, [IntPtr]$DC_STAGELINES, [IntPtr]::Zero)
        [void](Wait-Until { (IndexBlob $Stage 'crlf.txt') -ne (HeadBlob $Stage 'crlf.txt') } 10)
        $got = IndexBlob $Stage 'crlf.txt'
        $want = BlobOf ($Enc.GetBytes($case[2]))
        Row $case[0] ("stage row {0} only" -f $case[1]) (V ($sel -eq 1 -and $got -eq $want)) ("selected {0}; index {1} / expected {2}" -f $sel, $got.Substring(0, 10), $want.Substring(0, 10))
        Close-Win $dw
        G $Stage @('reset', '-q', '--', 'crlf.txt') | Out-Null
        Refresh-Wait $frame
    }

    # UNSTAGE-HUNK: stage the whole file (CM_STAGE), then unstage hunk 1 in the staged diff
    $list = Kid $frame (Cid 'IDW_UNSTAGED')
    SendKey $list 0x24; for ($i = 0; $i -lt $map[$NameB]; $i++) { SendKey $list 0x28 }
    Post-Cmd $frame (Cid 'CM_STAGE')
    $staged = Wait-Until { (IndexBlob $Stage $NameB) -eq (G $Stage @('hash-object', '--no-filters', "$Stage\$NameB")).Trim() } 10
    [void](Wait-Until { [Tc449]::Prop($frame, 'TcGit.Staged') -ge 1 } 6)
    $dw = Open-Diff $id $frame 'IDW_STAGED' 0
    $t = if ($dw -ne [IntPtr]::Zero) { [Drv098f]::Txt($dw) } else { '' }
    $sel = if ($dw -ne [IntPtr]::Zero) { Click-Row $dw 0 } else { 0 }
    if ($dw -ne [IntPtr]::Zero) { [void][Drv098f]::PostMessageW($dw, 0x0111, [IntPtr]$DC_UNSTAGELINES, [IntPtr]::Zero) }
    # expected index: the work tree with the first change taken back = HEAD with only the second change
    $hb = $Enc.GetString((HeadBytes $NameB)); $wantB = BlobOf ($Enc.GetBytes($hb.Replace("b 18`n", "b 18 changed`n")))
    [void](Wait-Until { (IndexBlob $Stage $NameB) -eq $wantB } 10)
    $got = IndexBlob $Stage $NameB
    Row 'UNSTAGE-HUNK' ('stage file, unstage hunk 1 of ' + (Esc $NameB)) (V ($staged -and $got -eq $wantB)) ("file staged={0}; staged diff '{1}'; selected {2}; index {3} / expected {4}" -f $staged, (Esc $t), $sel, $got.Substring(0, 10), $wantB.Substring(0, 10))
    Close-Win $dw
    G $Stage @('reset', '-q') | Out-Null
    Refresh-Wait $frame

    # DISCARD-HUNK + UNDO: the second hunk of nofinal.txt (the last line, no final newline)
    $before = Sha "$Stage\nofinal.txt"
    $dw = Open-Diff $id $frame 'IDW_UNSTAGED' $map['nofinal.txt']
    $rowsN = [int][Tc449]::Prop($dw, 'TcGit.Rows')
    # the rows: header 0, then the first hunk; the second hunk's header is the next 'h' row - found by clicking rows until the selection jumps
    $h2 = -1
    for ($r = 1; $r -lt $rowsN; $r++) { $s1 = Click-Row $dw $r; if ($s1 -gt 1) { $h2 = $r; break } }
    $known = Get-Tops $id
    [void][Drv098f]::PostMessageW($dw, 0x0111, [IntPtr]$DC_DISCARDLINES, [IntPtr]::Zero)
    $q = Answer-Dialog $id $known 1
    # the reference: `git checkout -p` keeping hunk 1 ("n") and discarding hunk 2 ("y") in the copy
    G $Ref @('checkout', '-p', '--', 'nofinal.txt') "n`ny`n" | Out-Null
    $wantD = [IO.File]::ReadAllText("$Ref\nofinal.txt")
    [void](Wait-Until { (Sha "$Stage\nofinal.txt") -ne $before } 10)
    $now = [IO.File]::ReadAllText("$Stage\nofinal.txt")
    Row 'DISCARD-HUNK' 'discard hunk 2 of nofinal.txt' (V ($q -ne $null -and $now -eq $wantD)) ("hunk 2 header row {0}; question: {1}; file now '{2}' / git checkout -p '{3}'" -f $h2, (Tail $q 160), (Tail $now 40), (Tail $wantD 40))
    Close-Win $dw
}
catch { Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage) }
finally {
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Mine $p } }
    # feature 466 (review 3): the backup is deleted only after a restore checked identical
    if (Restore-Reg $regFile $existed) { Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue }
    else { Out "Registry: NOT restored identical - the backup is kept: $regFile"; $fails++ }
}
exit 0
