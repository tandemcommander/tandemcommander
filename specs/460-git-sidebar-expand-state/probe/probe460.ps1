<#
.SYNOPSIS
    Feature 460 probe: the Git Client's sidebar remembers per repository which groups are expanded
    or collapsed, and a repository without a remembered state opens with only WORKSPACE and
    BRANCHES expanded (TAGS, REMOTES, STASHES collapsed).

.DESCRIPTION
    Fixture outside every repository (C:\tcSB_probe or %TEMP%): repo (local main, feature/a,
    feature/b, tag v1.0, remote origin = up.git with three branches, one stash) and other (a clone
    of up.git: main, the tag, origin/*, no stash). The Git Client's configuration is neutralised
    for the run and the whole key restored at the end (backup / restore of
    HKCU\Software\Tandem Commander).

    Observed through the Git window's probe seam: TcGit.SideFold (new: bit 0..4 = the section
    workspace / branches / tags / remotes / stashes shown collapsed; from bit 8 the count of
    collapsed branch folders and remotes), TcGit.SideSection (new: the focused section 1..5),
    TcGit.SideKind (the focused row's kind + 1: 4 folder, 7 remote), TcGit.Tabs; the stored state
    read from the registry after the program's exit (Recent\<n>\Sidebar).

    Rows: DEFAULTS, TOGGLE, REOPEN-TAB, OTHER-REPO, FILTER-NOFLIP, STORED, RESTART, PRUNE, LEAKS,
    EXIT, BUGREPORTS. MUST run through tools\run_on_hidden_desktop.ps1. Exit code = number of FAIL
    rows. Pure ASCII.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$ShotDir,
    [string]$Repo
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
if (-not $Repo) { $Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path }
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot 'shots' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
$script:ReportsAtStart = @(Reports)

if (-not ('TcSb' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;

public static class TcSb
{
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, string l, uint flags, uint timeout, out IntPtr result);
    // WM_SETTEXT (a single-line edit sends EN_CHANGE to its parent)
    public static void SetText(IntPtr h, string t) { IntPtr r; SendMessageTimeoutW(h, 0x000C, IntPtr.Zero, t, 0, 10000, out r); }
}
'@
}

# ---- fixture (outside every repository) ---------------------------------------------------------
function Outside-Repo([string]$Dir) { $ErrorActionPreference = 'Continue'; & git.exe -C $Dir rev-parse --git-dir *> $null; return ($LASTEXITCODE -ne 0) }
$FxBase = $null
foreach ($c in @($TempRoot, ($env:SystemDrive + '\'), ((Split-Path $Repo -Qualifier) + '\'))) { if ((Test-Path -LiteralPath $c) -and (Outside-Repo $c)) { $FxBase = $c.TrimEnd('\'); break } }
if (-not $FxBase) { Write-Output 'REFUSED: no folder outside a Git repository for the fixture'; exit 98 }
$FxRoot = $FxBase + '\tcSB_probe'
$RA = $FxRoot + '\repo'; $RB = $FxRoot + '\other'; $Up = $FxRoot + '\up.git'
$GlobalCfg = $FxRoot + '\global.gitconfig'
$Enc = New-Object Text.UTF8Encoding($false)
function G([string]$Dir, [string[]]$a) {
    $ErrorActionPreference = 'Continue'
    $out = & git.exe -C $Dir @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " in $Dir failed: " + ($out -join ' ')) }
    return (($out | ForEach-Object { "$_" }) -join "`n")
}
function Make-Fixture {
    if (Test-Path -LiteralPath $FxRoot) { Remove-Item -LiteralPath $FxRoot -Recurse -Force }
    [void][IO.Directory]::CreateDirectory($FxRoot)
    [IO.File]::WriteAllText($GlobalCfg, "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n", $Enc)
    G $FxRoot @('init', '-q', $RA) | Out-Null
    [IO.File]::WriteAllText("$RA\readme.txt", "fixture`n", $Enc)
    G $RA @('add', '-A') | Out-Null
    G $RA @('commit', '-q', '-m', 'Initial') | Out-Null
    G $RA @('branch', 'feature/a') | Out-Null
    G $RA @('branch', 'feature/b') | Out-Null
    G $RA @('tag', 'v1.0') | Out-Null
    G $FxRoot @('clone', '-q', '--bare', $RA, $Up) | Out-Null
    G $RA @('remote', 'add', 'origin', $Up) | Out-Null
    G $RA @('fetch', '-q', 'origin') | Out-Null
    [IO.File]::WriteAllText("$RA\readme.txt", "fixture changed`n", $Enc)
    G $RA @('stash', 'push', '-q', '-m', 'probe stash') | Out-Null
    G $FxRoot @('clone', '-q', $Up, $RB) | Out-Null
}
function Wait-Until([scriptblock]$Cond, [double]$Seconds = 10) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (& $Cond) { return $true }; Start-Sleep -Milliseconds 100 }
    return [bool](& $Cond)
}
function P([IntPtr]$F, [string]$Name) { return [int][Tc449]::Prop($F, 'TcGit.' + $Name) }
function Busy([IntPtr]$F) { return (P $F 'Busy') -ne 0 }
function Idle([IntPtr]$F, [int]$Seconds = 20) { Start-Sleep -Milliseconds 300; [void](Wait-Until { -not (Busy $F) } $Seconds); Start-Sleep -Milliseconds 300 }
function Fold([IntPtr]$F) { return (P $F 'SideFold') }
function FoldText([int]$m) {
    $names = @('workspace', 'branches', 'tags', 'remotes', 'stashes')
    $c = @(); for ($i = 0; $i -lt 5; $i++) { if ($m -band (1 -shl $i)) { $c += $names[$i] } }
    return ("{0} (collapsed sections: {1}; collapsed folders/remotes: {2})" -f $m, ($c -join ','), ($m -shr 8))
}
function Cmd([IntPtr]$F, [string]$Name) { Post-Cmd $F (Cid $Name); Start-Sleep -Milliseconds 500; if ([Drv098f]::IsWindow($F)) { Pump $F } }
function Git-Key([int]$Id) { return (Open-GitFromPanel $Id (Get-LeftList $Id)) }
$GcKey = "$RegKey\Settings\Plugins Configuration\GITCLIENT"
function Set-Recent-Empty { & cmd.exe /c "reg delete `"$GcKey\Recent`" /f >nul 2>&1" }
function Set-OpenTabs-Empty { & cmd.exe /c "reg delete `"$GcKey`" /v OpenTabs /f >nul 2>&1" }
# SAFETY: every row acts on the fixture only
function Guard([IntPtr]$F) {
    if (-not [Drv098f]::IsWindow($F)) { return }
    $t = [Drv098f]::Txt($F)
    if ($t -like 'New Tab *' -or $t -like 'Git Client') { return }
    foreach ($n in @('repo', 'other')) { if ($t -like ($n + ' *')) { return } }
    throw ("SAFETY: the active tab is not a fixture repository ('" + $t + "') - the probe stops")
}
function Open-At([int]$Id, [string]$Dir) {
    [void](Do-ChangeDir $Id $Dir)
    [void](Git-Key $Id)
    $script:frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $Id; $script:frame -ne [IntPtr]::Zero } 15)
    if ($script:frame -eq [IntPtr]::Zero) { throw "no Git window for $Dir" }
    [void][Tc449]::ShowWindow($script:frame, 9); [Tc449]::Size($script:frame, 1100, 900)
    return $script:frame
}
function Closed([IntPtr]$F) { return (Wait-Until { -not [Drv098f]::IsWindow($F) } 8) }
function Side([IntPtr]$F) { return (Kid $F (Cid 'IDW_SIDEBAR')) }
# the focus on a sidebar row: Home, then Down until the condition holds (at most 60 rows)
function Focus-Row([IntPtr]$F, [scriptblock]$Cond) {
    $s = Side $F
    SendKey $s 0x24
    for ($i = 0; $i -lt 60; $i++) { Pump $F; if (& $Cond) { return $true }; SendKey $s 0x28 }
    return $false
}
function Focus-Section([IntPtr]$F, [int]$N) { return (Focus-Row $F { (P $F 'SideSection') -eq $N }) }
function Focus-Kind([IntPtr]$F, [int]$K) { return (Focus-Row $F { (P $F 'SideKind') -eq $K }) }
function Key-Side([IntPtr]$F, [int]$Vk) { SendKey (Side $F) $Vk; Pump $F; Start-Sleep -Milliseconds 200 }
$VK_LEFT = 0x25; $VK_RIGHT = 0x27
# the stored state of a repository after the program's exit: Recent\<n> whose Path is $Dir
function Stored-Sidebar([string]$Dir) {
    $base = 'HKCU:\Software\Tandem Commander\Settings\Plugins Configuration\GITCLIENT\Recent'
    if (-not (Test-Path $base)) { return '<no Recent key>' }
    foreach ($k in Get-ChildItem $base) {
        $p = Get-ItemProperty -LiteralPath $k.PSPath
        if ($p.Path -and [Text.Encoding]::UTF8.GetString([byte[]]$p.Path) -ieq $Dir) {
            if ($null -eq $p.Sidebar) { return '<none>' }
            return [Text.Encoding]::UTF8.GetString([byte[]]$p.Sidebar)
        }
    }
    return '<no entry>'
}
function Lines([string]$s) { return (($s -split "`n" | Where-Object { $_ -ne '' }) -join ' | ') }
function Exit-Program([int]$Id, [IntPtr]$F) {
    if ([Drv098f]::IsWindow($F)) { [void][Drv098f]::PostMessageW($F, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); [void](Closed $F) }
    [void][Drv098f]::PostMessageW((Get-Main $Id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    return (Wait-Until { -not (Test-Alive $Id) } 20)
}

# the defaults: tags, remotes, stashes collapsed (4 + 8 + 16)
$DEFAULT = 28
# after TOGGLE: stashes collapsed, folder feature and remote origin collapsed
$TOGGLED = 16 + (2 -shl 8)

# ---- run ---------------------------------------------------------------------------------------
$fails = 0
$regFile = Join-Path $env:TEMP ('tcSB_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    $env:GIT_CONFIG_NOSYSTEM = '1'
    Make-Fixture
    Out ("Fixture: {0}; exe {1}" -f $FxRoot, $Exe)
    Set-Config
    Set-Recent-Empty
    Set-OpenTabs-Empty
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    $StartDir = $FxRoot
    $id = Start-Tc $RA
    Start-Sleep -Milliseconds 1000

    # DEFAULTS: a repository never opened - WORKSPACE and BRANCHES expanded, the rest collapsed
    $frame = Open-At $id $RA
    [void](Wait-Until { (P $frame 'Tabs') -ge 1 } 15); Idle $frame
    Guard $frame
    $ok = Wait-Until { (Fold $frame) -eq $DEFAULT } 10
    $shot = Snap $frame 'defaults'
    Row 'DEFAULTS' 'a repository without a remembered state: only WORKSPACE and BRANCHES expanded' (V $ok) ("{0}; {1}" -f (FoldText (Fold $frame)), $shot)

    # TOGGLE: folder feature collapsed (Left), TAGS expanded (Right), REMOTES expanded, origin collapsed
    $f1 = Focus-Kind $frame 4; Key-Side $frame $VK_LEFT
    $f2 = Focus-Section $frame 3; Key-Side $frame $VK_RIGHT
    $f3 = Focus-Section $frame 4; Key-Side $frame $VK_RIGHT
    $f4 = Focus-Kind $frame 7; Key-Side $frame $VK_LEFT
    $shot = Snap $frame 'toggled'
    Row 'TOGGLE' 'the user folds: feature collapsed, TAGS and REMOTES expanded, origin collapsed' (V ($f1 -and $f2 -and $f3 -and $f4 -and (Fold $frame) -eq $TOGGLED)) ("focus found {0}/{1}/{2}/{3}; {4}; {5}" -f $f1, $f2, $f3, $f4, (FoldText (Fold $frame)), $shot)

    # REOPEN-TAB: the tab closed (Ctrl+W), the repository opened again - the folds come back
    Cmd $frame 'CM_CLOSETAB'; Idle $frame 5
    $closed = (P $frame 'Tabs') -eq 0
    [void](Do-ChangeDir $id $RA); [void](Git-Key $id)
    [void](Wait-Until { (P $frame 'Tabs') -eq 1 } 15); Idle $frame
    Guard $frame
    $ok = Wait-Until { (Fold $frame) -eq $TOGGLED } 10
    Row 'REOPEN-TAB' 'the tab closed and the repository opened again: the folds the user left' (V ($closed -and $ok)) ("tab closed {0}; {1}" -f $closed, (FoldText (Fold $frame)))

    # OTHER-REPO: another repository keeps its own state (here: the defaults)
    [void](Do-ChangeDir $id $RB); [void](Git-Key $id)
    [void](Wait-Until { (P $frame 'Tabs') -eq 2 -and [Drv098f]::Txt($frame) -like 'other *' } 15); Idle $frame
    Guard $frame
    $ok = Wait-Until { (Fold $frame) -eq $DEFAULT } 10
    Row 'OTHER-REPO' 'a second repository: its own folds (the defaults), not the first one''s' (V $ok) ("title '{0}'; {1}" -f [Drv098f]::Txt($frame), (FoldText (Fold $frame)))

    # FILTER-NOFLIP: with text in the branch filter every group shows expanded; Left on BRANCHES and
    # STASHES there changes no remembered fold (cleared filter: the folds from before)
    [void](Do-ChangeDir $id $RA); [void](Git-Key $id)
    [void](Wait-Until { [Drv098f]::Txt($frame) -like 'repo *' } 10); Idle $frame
    Guard $frame
    $before = Fold $frame
    $flt = Kid $frame (Cid 'IDW_SIDEFILTER')
    [TcSb]::SetText($flt, 'feat'); Pump $frame; Start-Sleep -Milliseconds 300
    $during = Fold $frame
    $g1 = Focus-Section $frame 2; Key-Side $frame $VK_LEFT
    $g2 = Focus-Section $frame 5; Key-Side $frame $VK_LEFT
    $afterKeys = Fold $frame
    [TcSb]::SetText($flt, ''); Pump $frame; Start-Sleep -Milliseconds 300
    $after = Fold $frame
    Row 'FILTER-NOFLIP' 'Left on groups while the filter holds text changes no remembered fold' (V ($before -eq $TOGGLED -and $during -eq 0 -and $g1 -and $g2 -and $afterKeys -eq 0 -and $after -eq $TOGGLED)) ("before {0}; filtering {1}; focus {2}/{3}; after the keys {4}; cleared {5}" -f $before, $during, $g1, $g2, $afterKeys, (FoldText $after))

    # STORED: the program ends - the state is in the repository's recent entry
    $gone = Exit-Program $id $frame
    $sa = Stored-Sidebar $RA; $sb = Stored-Sidebar $RB
    $okA = $sa -eq "1`nS:stashes`nF:feature`nR:origin`n"
    Row 'STORED' 'after the exit: the repository''s fold state stored with its recent entry; the other repository has none' (V ($gone -and $okA -and $sb -eq '<none>')) ("exited {0}; repo '{1}'; other '{2}'" -f $gone, (Lines $sa), (Lines $sb))
    if (-not $gone) { Stop-Tc $id }

    # RESTART: the program started again, the repository opened - the folds the user left
    Set-OpenTabs-Empty
    $id = Start-Tc $RA
    Start-Sleep -Milliseconds 1000
    $frame = Open-At $id $RA
    [void](Wait-Until { (P $frame 'Tabs') -ge 1 -and [Drv098f]::Txt($frame) -like 'repo *' } 15); Idle $frame
    Guard $frame
    $ok = Wait-Until { (Fold $frame) -eq $TOGGLED } 10
    $shot = Snap $frame 'restart'
    Row 'RESTART' 'the program started again: the repository opens with the folds the user left' (V $ok) ("{0}; {1}" -f (FoldText (Fold $frame)), $shot)

    # PRUNE: the folder feature is gone (branches deleted outside), TAGS collapsed by the user -
    # the stored state forgets feature, keeps origin and the sections
    G $RA @('branch', '-q', '-D', 'feature/a', 'feature/b') | Out-Null
    Cmd $frame 'CM_REFRESH'; Idle $frame
    $okRefresh = Wait-Until { (Fold $frame) -eq (16 + (1 -shl 8)) } 15
    $h1 = Focus-Section $frame 3; Key-Side $frame $VK_LEFT
    $shown = Fold $frame
    $dbgErr = [Tc449Dbg]::Start($id)
    $gone = Exit-Program $id $frame
    $leakWin = $false
    if (-not $gone) { $tops = @(Get-Tops $id | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ }); $leakWin = ($tops -join ' ') -match 'Detected memory leaks'; Out ("STILL RUNNING: " + ($tops -join ' || ')) }
    Stop-Tc $id
    $dbg = @([Tc449Dbg]::Stop())
    [IO.File]::WriteAllLines((Join-Path $ShotDir 'debug_output.txt'), [string[]]$dbg)
    $sa = Stored-Sidebar $RA
    Row 'PRUNE' 'a branch folder that no longer exists is forgotten; the rest of the state stays' (V ($okRefresh -and $h1 -and $shown -eq (16 + 4 + (1 -shl 8)) -and $sa -eq "1`nS:stashes`nS:tags`nR:origin`n")) ("refreshed {0}; shown {1}; stored '{2}'" -f $okRefresh, (FoldText $shown), (Lines $sa))

    $leakLines = @($dbg | Where-Object { $_ -match 'Detected memory leaks|normal block at' })
    Row 'LEAKS' 'debug heap at the exit' (V (-not $leakWin -and $leakLines.Count -eq 0)) ("leak box={0}; leak lines {1}; {2} debug lines {3}" -f $leakWin, $leakLines.Count, $dbg.Count, $dbgErr)
    $code = ExitCodeOf $id
    Row 'EXIT' 'program exit' (V ($code -eq '0x00000000' -or $code -eq 'unknown')) ("exit code {0}" -f $code)
    Row 'CLICK-EMPTY' 'a mouse click on an empty section or a header while filtering' 'NOT DRIVEN' 'no input desktop for clicks - the click and the keys share SalGitSidebarCanToggle (saltests); a person check'
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    $env:GIT_CONFIG_GLOBAL = $oldGlobal
    $env:GIT_CONFIG_NOSYSTEM = $null
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Mine $p } }
    if (Test-Path -LiteralPath $FxRoot) { Remove-Item -LiteralPath $FxRoot -Recurse -Force -ErrorAction SilentlyContinue }
    [void](Restore-Reg $regFile $existed)
    Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Row 'BUGREPORTS' 'bug reports written during the run' (V ($newReports.Count -eq 0)) ("{0} new: {1}" -f $newReports.Count, ($newReports -join ', '))
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails }
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows
