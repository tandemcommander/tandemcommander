# Feature 454 probe: the panel's Tree view (Alt+1).
#
# Drives the Debug build on the hidden desktop through window messages and the Debug-only probe seam
# (specs/454-panel-tree-view/contracts/probe-seam.md): RegisterWindowMessage("TandemCommander.TreeProbe454")
# sent to the left panel window appends the panel's rows (display order, depth, focus, selection,
# expansion) to the file TC_PROBE_TREE_DUMP names; wParam 1 runs the tree's key handler with modifiers
# (the hidden desktop has no keyboard state - those rows say "key via seam"), wParam 2 focuses a row.
#
# Fixture %TEMP%\tc454\root: folders docs, src (app, lib, loop = junction to root), z_empty, locked
# (listing denied), files a.txt, README.md, docs\README.md (a twin name), src\app\main.cpp ...
#
# MUST run through tools\run_on_hidden_desktop.ps1. The registry key is exported first, restored and
# verified (hash) at the end. Pure ASCII.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$OutFile,
    [string]$Only = ''
)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')

if (-not ('Tp454' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Tp454
{
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern uint RegisterWindowMessageW(string s);
    [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int hh, bool repaint);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
}
'@
}

$Base = $TempRoot + '\tc454'
$Root = $Base + '\root'
$Dump = $Base + '\dump.txt'
$StartDir = $Base + '\right'
$CfgKey = "$RegKey\Settings\Configuration"
$LeftKey = "$RegKey\Settings\Left Panel"
$ProbeMsg = [Tp454]::RegisterWindowMessageW('TandemCommander.TreeProbe454')
$CM_STORESEL = 866; $CM_RESTORESEL = 867; $CM_QUICKRENAMEINPLACE = 2954; $CM_TREE = 2970; $CM_DETAILED = 2972; $CM_REFRESH = 740
$CM_COPYFILES = 727; $CM_MOVEFILES = 728; $CM_DELETEFILES = 729; $CM_CREATEDIR = 730; $CM_RENAMEFILE = 754; $CM_ACTIVE_TREESETROOT = 2955; $CM_PACK = 850
$CM_LEFT_NEWTAB = 2861; $CM_LEFT_CLOSETAB = 2864; $CM_LEFT_NEXTTAB = 2867; $CM_LEFT_PREVTAB = 2870; $CM_LEFT_DUPTAB = 2873; $CM_LBACK = 834; $CM_LFORWARD = 835
$VK_RIGHT = 0x27; $VK_LEFT = 0x25; $VK_UP = 0x26; $VK_DOWN = 0x28; $VK_RETURN = 0x0D; $VK_BACK = 0x08; $VK_INSERT = 0x2D; $VK_HOME = 0x24; $VK_END = 0x23
$M_SHIFT = 1; $M_CTRL = 2; $M_ALT = 4

function P([string]$rel) { if ($rel) { return ($Root + '\' + $rel) } else { return $Root } }
$DeepC = 'deep\' + ('a' * 200) + '\' + ('b' * 200) + '\' + ('c' * 200)
$DeepD = $DeepC + '\' + ('d' * 200)

function Make-Fixture {
    if ([IO.Directory]::Exists($LP + $Base)) { Remove-Fixture }
    NewDir $Root
    NewDir $StartDir
    foreach ($d in @('docs', 'src', 'src\app', 'src\lib', 'z_empty', 'locked', 'locked\inner')) { NewDir (P $d) }
    WriteFile (P 'a.txt') 'a'
    WriteFile (P 'README.md') 'root readme'
    WriteFile (P 'docs\README.md') 'docs readme'
    WriteFile (P 'docs\guide.txt') 'guide'
    WriteFile (P 'src\app\main.cpp') 'int main() {}'
    WriteFile (P 'src\app\README.md') 'app readme'
    WriteFile (P 'src\lib\util.cpp') 'util'
    WriteFile (P 'src\build.cmd') 'rem'
    WriteFile (P 'locked\inner\x.txt') 'x'
    & cmd.exe /c "mklink /J `"$(P 'src\loop')`" `"$Root`" >nul 2>&1"
    # the listing of 'locked' is denied to everyone (restored before the fixture is removed)
    & icacls.exe (P 'locked') /deny '*S-1-1-0:(RD)' | Out-Null
}
function Remove-Fixture {
    if ([IO.Directory]::Exists($LP + (P 'locked'))) { & icacls.exe (P 'locked') /remove:d '*S-1-1-0' | Out-Null }
    if ([IO.Directory]::Exists($LP + (P 'r61'))) { & icacls.exe (P 'r61') /remove:d '*S-1-1-0' | Out-Null } # R61 broken off
    if ([IO.Directory]::Exists($LP + (P 'r62'))) { & icacls.exe (P 'r62') /remove:d '*S-1-1-0' | Out-Null } # R62 broken off
    if ([IO.Directory]::Exists($LP + (P 'r69'))) { & icacls.exe (P 'r69') /remove:d '*S-1-1-0' | Out-Null } # R69 broken off
    if ([IO.Directory]::Exists($LP + (P 'src\loop'))) { & cmd.exe /c "rmdir `"$(P 'src\loop')`"" }
    try { [IO.Directory]::Delete($LP + $Base, $true) } catch { Out ('fixture: cannot remove ' + $Base + ': ' + $_.Exception.Message) }
}

function Panel-Win([int]$Id) { return [Drv098f]::GetParent((Get-LeftList $Id)) }
# the left panel's state: the dump of the probe seam, parsed
function Get-Tree([int]$Id) {
    if ([IO.File]::Exists($Dump)) { [IO.File]::Delete($Dump) }
    [void][Drv098f]::Send((Panel-Win $Id), $ProbeMsg, 0, 0, 30000)
    $lines = @(); if ([IO.File]::Exists($Dump)) { $lines = [IO.File]::ReadAllLines($Dump, $Utf8) }
    $script:Raw = $lines
    $rows = @()
    $head = ''; $info = ''; $mem = ''; $rootLine = ''
    foreach ($l in $lines) {
        if ($l.StartsWith('== ')) { $head = $l; continue }
        if ($l.StartsWith('   info=')) { $info = $l.Substring(8); continue }
        if ($l.StartsWith('   memory=')) { $mem = $l.Substring(10); continue }
        if ($l.StartsWith('   root=')) { $rootLine = $l; continue }
        if ($l -match '^row (\d+) item=(\d+) d=(\d+) ([DF]) (.*?)((?: \[[FSEU-]\])*) pfx=(\d+)$') {
            $g = @($matches[0], $matches[1], $matches[2], $matches[3], $matches[4], $matches[5], $matches[6], $matches[7]) # -match below overwrites $matches
            $rows += [pscustomobject]@{ Row = [int]$g[1]; Item = [int]$g[2]; Depth = [int]$g[3]; Dir = ($g[4] -eq 'D'); Name = $g[5]
                Focus = $g[6].Contains('[F]'); Sel = $g[6].Contains('[S]'); Exp = $g[6].Contains('[E]'); Unr = $g[6].Contains('[U]'); NoExp = $g[6].Contains('[-]'); Pfx = [int]$g[7] }
        }
    }
    $h = @{}
    foreach ($kv in ($head -split ' ')) { if ($kv -match '^(\w+)=(.*)$') { $h[$matches[1]] = $matches[2] } }
    return [pscustomobject]@{ Head = $head; H = $h; Rows = $rows; Info = $info; Memory = $mem; RootLine = $rootLine }
}
# a row; a failed one is followed by the last dump of the panel
function Check([string]$Case, [string]$Step, [string]$Verdict, [string]$Facts) {
    Row $Case $Step $Verdict $Facts
    if ($Verdict -ne 'PASS') { foreach ($l in @($script:Raw)) { Out ('           | ' + $l) } }
}
function Names($t) { return (@($t.Rows | ForEach-Object { $_.Name }) -join ',') }
function Focused($t) { $f = @($t.Rows | Where-Object { $_.Focus }); if ($f.Count) { return $f[0].Name }; return '<none>' }
function Selected($t) { return (@($t.Rows | Where-Object { $_.Sel } | ForEach-Object { $_.Name }) -join ',') }
function Dups($t) { return @($t.Rows | Group-Object Name -CaseSensitive | Where-Object { $_.Count -gt 1 }).Count } # twins D/d are two rows (R52)
function RowOf($t, [string]$name) { foreach ($r in $t.Rows) { if ($r.Name -ceq $name) { return $r.Row } }; return -1 }
function Focus-Name([int]$Id, [string]$name) {
    $t = Get-Tree $Id; $r = RowOf $t $name
    if ($r -lt 0) { throw "row '$name' not shown: $(Names $t)" }
    [void][Drv098f]::Send((Panel-Win $Id), $ProbeMsg, 2, $r, 30000)
}
function SeamKey([int]$Id, [int]$Vk, [int]$Mods) { [void][Drv098f]::Send((Panel-Win $Id), $ProbeMsg, 1, ($Vk -bor ($Mods -shl 16)), 60000) }
function Cmd([int]$Id, [int]$C) { [void][Drv098f]::Send((Get-Main $Id), 0x0111, $C, 0, 30000) }
# tabs by index: the user's configuration decides where a new tab goes (the active one need not be
# the last), so "the previous tab" is not always the tab a new one was opened from
function Tab-Index([int]$Id) { return [int](Get-Tree $Id).H['tab'] }
function Go-Tab([int]$Id, [int]$Want) {
    for ($k = 0; $k -lt 10; $k++) {
        $cur = Tab-Index $Id
        if ($cur -eq $Want) { return }
        Cmd $Id $(if ($cur -gt $Want) { $CM_LEFT_PREVTAB } else { $CM_LEFT_NEXTTAB }); $null = Settle $Id
    }
}
function Tab-New([int]$Id) { $script:TabFrom = Tab-Index $Id; Cmd $Id $CM_LEFT_NEWTAB; $null = Settle $Id; $script:TabOpened = Tab-Index $Id }
function Tab-From([int]$Id) { Go-Tab $Id $script:TabFrom }
function Tab-Opened([int]$Id) { Go-Tab $Id $script:TabOpened }
function Type-Text([int]$Id, [string]$s) { $l = Get-LeftList $Id; foreach ($c in $s.ToCharArray()) { [void][Drv098f]::Send($l, 0x0102, [int]$c, 1, 30000) } }
function Settle([int]$Id) { $s = Serve $Id 3; Start-Sleep -Milliseconds 300; return $s }
function Has-File([string]$rel) { return [IO.File]::Exists($LP + (P $rel)) }
function Has-Dir([string]$rel) { return [IO.Directory]::Exists($LP + (P $rel)) }
function List-Abs([string]$abs) { return (@([IO.Directory]::GetFileSystemEntries($LP + $abs) | ForEach-Object { [IO.Path]::GetFileName($_) }) -join ',') }
function List-Dir([string]$rel) { return (List-Abs (P $rel)) }
function Remove-Fixture-Dir([string]$p) { try { if ([IO.Directory]::Exists($LP + $p)) { [IO.Directory]::Delete($LP + $p, $true) } } catch { Out ("           cleanup: " + $_.Exception.Message) } }
function Ensure-Expanded([int]$Id, [string]$name) {
    $t = Get-Tree $Id; $r = $t.Rows | Where-Object { $_.Name -ceq $name }
    if ($r -and -not $r.Exp) { Focus-Name $Id $name; Key $Id $VK_RIGHT; $null = Settle $Id }
}
# a command's dialog: its first text field is read (Shown), set to $Text (unless $null) and OK is
# pressed; the dialog's whole text (Full) and the windows after it (Serve) are returned
function Run-Dlg([int]$Id, [int]$C, $Text) {
    $dlg = Open-ByCmd $Id $C
    if ($dlg -eq [IntPtr]::Zero) { return [pscustomobject]@{ Shown = '<no dialog>'; Full = ''; Serve = (Settle $Id) } }
    $kids = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::IsWindowVisible($_) })
    $ctl = @($kids | Where-Object { [Drv098f]::Cls($_) -eq 'ComboBox' }) + @($kids | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' }) | Select-Object -First 1
    $full = FullText $dlg
    $shown = if ($ctl) { [Drv098f]::GetText($ctl, 5000) } else { '<no field>' }
    if ($ctl -and $null -ne $Text) { [void][Drv098f]::SetText($ctl, $Text, 5000) }
    Click-Ok $dlg
    $s = Settle $Id
    return [pscustomobject]@{ Shown = $shown; Full = $full; Serve = $s }
}

$want = { param($c) (-not $Only) -or (($Only -split ',') -contains $c) }
$backup = Join-Path $env:TEMP 'tc454_reg_backup.reg'
$existed = Backup-Reg $backup
$env:TC_PROBE_TREE_DUMP = $Dump
$Refuse = $Base + '\refuse.flag' # R41: while it exists, a Debug build refuses the subtree watch
$env:TC_PROBE_REFUSE_SUBTREE_WATCH = $Refuse
$FocusFile = $Base + '\focus.txt' # R46: Find's Focus reads "folder|name" from it (seam wParam 6)
$env:TC_PROBE_FOCUS_FILE = $FocusFile
try {
    Out ("Feature 454 probe; exe {0}; {1}" -f $Exe, (Get-Date -Format s))
    Make-Fixture
    Set-Config
    & reg.exe add "$CfgKey" /v 'Quick Search Filter' /t REG_DWORD /d 1 /f | Out-Null
    & reg.exe add "$CfgKey" /v 'Quick Search Enter Alt' /t REG_DWORD /d 0 /f | Out-Null
    & reg.exe add "$CfgKey" /v 'Use Recycle Bin' /t REG_DWORD /d 0 /f | Out-Null
    & reg.exe add "$CfgKey" /v 'Tree Exclude Masks' /t REG_SZ /d 'zz_hidden' /f | Out-Null # R40
    $id = Start-Tc $Root
    $null = Settle $id

    # R1 Alt+1 (CM_ACTIVEMODE_1): the tree of the root, folders first, the same panel path
    if (& $want 'R1') {
        Cmd $id $CM_TREE; $null = Settle $id
        $t = Get-Tree $id
        $names = Names $t
        $ok = $t.H['tmpl'] -eq '0' -and $t.H['tree'] -eq '1' -and $names -ceq '..,docs,locked,src,z_empty,a.txt,README.md' -and $t.H['path'] -ceq $Root
        Check 'R1' 'Alt+1 shows the tree of the panel path' (V $ok) ("{0} | rows {1}" -f $t.Head, $names)
    }
    # R2 Right on a collapsed folder expands it; its children follow it (folders first), indented one level
    if (& $want 'R2') {
        Focus-Name $id 'src'; Key $id $VK_RIGHT; $null = Settle $id
        $t = Get-Tree $id; $names = Names $t
        $src = $t.Rows | Where-Object { $_.Name -ceq 'src' }
        $app = $t.Rows | Where-Object { $_.Name -ceq 'src\app' }
        $ok = $names -ceq '..,docs,locked,src,src\app,src\lib,src\loop,src\build.cmd,z_empty,a.txt,README.md' -and $src.Exp -and $app.Depth -eq 1 -and ($app.Pfx - $src.Pfx) -eq [int]$t.H['indent'] -and (Focused $t) -ceq 'src'
        Check 'R2' 'Right expands a folder (children below it, one level deeper)' (V $ok) ("rows {0}; focus {1}; pfx src {2} app {3} indent {4}" -f $names, (Focused $t), $src.Pfx, $app.Pfx, $t.H['indent'])
    }
    # R3 Right on an expanded folder goes to its first child; Left on a collapsed child goes to the parent
    if (& $want 'R3') {
        Key $id $VK_RIGHT; $null = Settle $id; $f1 = Focused (Get-Tree $id)
        Key $id $VK_LEFT; $null = Settle $id; $f2 = Focused (Get-Tree $id)
        Check 'R3' 'Right -> first child, Left -> parent row' (V ($f1 -ceq 'src\app' -and $f2 -ceq 'src')) ("after Right {0}; after Left {1}" -f $f1, $f2)
    }
    # R4 Enter on a folder row toggles it; F3 on a nested file views exactly that file
    if (& $want 'R4') {
        Focus-Name $id 'src\app'; Key $id $VK_RETURN; $null = Settle $id
        Focus-Name $id 'src\app\main.cpp'
        $title = Which-Viewer $id
        $ok = $title -like ('*' + (P 'src\app\main.cpp') + '*')
        Check 'R4' 'Enter expands; F3 on src\app\main.cpp views that file' (V $ok) ("viewer: {0}" -f $title)
    }
    # R5 twin names: docs\README.md vs README.md - F3 views the focused one
    if (& $want 'R5') {
        Focus-Name $id 'docs'; Key $id $VK_RIGHT; $null = Settle $id
        Focus-Name $id 'docs\README.md'
        $title = Which-Viewer $id
        $ok = $title -like ('*' + (P 'docs\README.md') + '*')
        Check 'R5' 'twin README.md: F3 views docs\README.md' (V $ok) ("viewer: {0}" -f $title)
    }
    # R6 a junction back to the root is never expandable (no endless tree)
    if (& $want 'R6') {
        Focus-Name $id 'src\loop'; Key $id $VK_RIGHT; $s = Settle $id
        $t = Get-Tree $id; $loop = $t.Rows | Where-Object { $_.Name -ceq 'src\loop' }
        $nested = @($t.Rows | Where-Object { $_.Name -like 'src\loop\*' }).Count
        Check 'R6' 'junction to an ancestor: not expanded, no expander' (V ((-not $loop.Exp) -and $loop.NoExp -and $nested -eq 0)) ("loop exp={0} noexp={1} nested={2}; {3}" -f $loop.Exp, $loop.NoExp, $nested, (Msgs $s))
    }
    # R7 a folder that cannot be listed gets a mark and no message box
    if (& $want 'R7') {
        Focus-Name $id 'locked'; Key $id $VK_RIGHT; $s = Settle $id
        $t = Get-Tree $id; $lk = $t.Rows | Where-Object { $_.Name -ceq 'locked' }
        Check 'R7' 'unreadable folder: marked, no message box' (V ($lk.Unr -and $s.Messages.Count -eq 0)) ("locked unr={0} exp={1}; {2}" -f $lk.Unr, $lk.Exp, (Msgs $s))
    }
    # R8 selection stays in one folder: Insert in src\app, then Insert in docs clears the first
    if (& $want 'R8') {
        Focus-Name $id 'src\app\main.cpp'; Key $id $VK_INSERT; $null = Settle $id
        $s1 = Selected (Get-Tree $id)
        Focus-Name $id 'docs\guide.txt'; Key $id $VK_INSERT; $null = Settle $id
        $t = Get-Tree $id; $s2 = Selected $t
        Check 'R8' 'selection confined to one folder (FR-032)' (V ($s1 -ceq 'src\app\main.cpp' -and $s2 -ceq 'docs\guide.txt' -and $t.H['sel'] -eq '1')) ("after 1st: {0}; after 2nd: {1}; sel={2}" -f $s1, $s2, $t.H['sel'])
    }
    # R9 Shift+Down (key via seam) from the last file of a folder does not select into the next folder
    if (& $want 'R9') {
        Focus-Name $id 'docs\README.md'
        [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 4, 0, 30000)   # Shift pressed here (the range anchor)
        SeamKey $id $VK_UP $M_SHIFT; SeamKey $id $VK_DOWN $M_SHIFT; SeamKey $id $VK_DOWN $M_SHIFT; SeamKey $id $VK_DOWN $M_SHIFT; $null = Settle $id
        $t = Get-Tree $id; $sel = Selected $t
        $bad = @($t.Rows | Where-Object { $_.Sel -and -not $_.Name.StartsWith('docs\') }).Count
        Check 'R9' 'Shift+arrows: the range stays in the anchor folder (key via seam)' (V ($bad -eq 0)) ("selected {0}; focus {1}" -f $sel, (Focused $t))
    }
    # R10 Alt+Shift+Right (seam) expands recursively, never through the junction
    if (& $want 'R10') {
        Focus-Name $id 'src'; SeamKey $id $VK_LEFT 0; $null = Settle $id   # collapse src first
        Focus-Name $id 'src'; SeamKey $id $VK_RIGHT ($M_ALT -bor $M_SHIFT); $null = Settle $id
        $t = Get-Tree $id; $names = Names $t
        $ok = ($names -like '*src\app\main.cpp*') -and ($names -like '*src\lib\util.cpp*') -and -not ($names -like '*src\loop\*')
        Check 'R10' 'Alt+Shift+Right expands all subfolders, not through links (key via seam)' (V $ok) ("rows {0}" -f $names)
    }
    # R11 Alt+Shift+Left on a top-level row collapses the whole tree
    if (& $want 'R11') {
        Focus-Name $id 'a.txt'; SeamKey $id $VK_LEFT ($M_ALT -bor $M_SHIFT); $null = Settle $id
        $t = Get-Tree $id; $names = Names $t
        $okA = $names -ceq '..,docs,locked,src,z_empty,a.txt,README.md'
        $fa = "file: rows {0}; focus {1}" -f $names, (Focused $t)
        # review 8: on an expanded top-level folder too (it collapsed only that folder)
        Ensure-Expanded $id 'docs'; Ensure-Expanded $id 'src'
        Focus-Name $id 'src'; SeamKey $id $VK_LEFT ($M_ALT -bor $M_SHIFT); $null = Settle $id
        $t = Get-Tree $id; $names = Names $t
        $okB = $names -ceq '..,docs,locked,src,z_empty,a.txt,README.md'
        Check 'R11' 'Alt+Shift+Left on a top-level row (a file, an expanded folder) collapses everything (key via seam)' (V ($okA -and $okB)) ("{0}; expanded src: rows {1}; focus {2}" -f $fa, $names, (Focused $t))
    }
    # R12 Detailed and back: flat listing in Detailed, the expansion back in Tree
    if (& $want 'R12') {
        Focus-Name $id 'src'; Key $id $VK_RIGHT; $null = Settle $id
        # review 12 (FR-022, US3-3): the focused nested row comes back too
        Ensure-Expanded $id 'src\app'; Focus-Name $id 'src\app\main.cpp'; $null = Settle $id
        Cmd $id $CM_DETAILED; $null = Settle $id
        $d = Get-Tree $id; $dn = Names $d
        Cmd $id $CM_TREE; $null = Settle $id; Start-Sleep -Milliseconds 800; $null = Settle $id
        $t = Get-Tree $id; $tn = Names $t
        $ok = $d.H['tmpl'] -eq '2' -and -not ($dn -like '*\*') -and ($tn -like '*src\app*') -and (Focused $t) -ceq 'src\app\main.cpp'
        Check 'R12' 'Detailed is flat; back in Tree the expansion and the focused row return' (V $ok) ("detailed {0} | tree {1} | focus {2}" -f $dn, $tn, (Focused $t))
    }
    # R13 Backspace on a top-level row re-roots one level up with the old root expanded and focused
    if (& $want 'R13') {
        Focus-Name $id 'a.txt'; Key $id $VK_BACK; $null = Settle $id; Start-Sleep -Milliseconds 500
        $t = Get-Tree $id
        if ($t.Rows.Count -eq 0) { Out '           (no rows - dump again after 3 s)'; Start-Sleep -Seconds 3; $t = Get-Tree $id }
        $ok = $t.H['path'] -ceq $Base -and (Focused $t) -ceq 'root' -and (($t.Rows | Where-Object { $_.Name -ceq 'root' }).Exp) -and ((Names $t) -like '*root\src\app*')
        Check 'R13' 'Backspace on a top-level row: one level up, old root expanded and focused' (V $ok) ("{0} | rows {1}" -f $t.Head, (Names $t))
        # back: Set as Tree Root (the View menu's command of Ctrl+PgDn) on the "root" row (FR-019); a Change
        # Directory to a folder below the root would only reveal it (FR-021)
        Focus-Name $id 'root'; Cmd $id $CM_ACTIVE_TREESETROOT; $null = Settle $id; Start-Sleep -Milliseconds 500
        $t = Get-Tree $id
        $ok = $t.H['path'] -ceq $Root -and $t.H['tree'] -eq '1' -and ((Names $t) -like '..,docs,*')
        Check 'R13b' 'Set as Tree Root on the row "root": the tree is rooted there again' (V $ok) ("{0} | rows {1}" -f $t.Head, (Names $t))
    }
    # R13c Change Directory to a folder below the root reveals it: no re-root, its parents expand (FR-021)
    if (& $want 'R13c') {
        $t0 = Get-Tree $id
        if (($t0.Rows | Where-Object { $_.Name -ceq 'src' }).Exp) { Focus-Name $id 'src'; SeamKey $id $VK_LEFT ($M_ALT -bor $M_SHIFT); $null = Settle $id }
        $null = Do-ChangeDir $id (P 'src\lib'); $null = Settle $id
        $t = Get-Tree $id
        $ok = $t.H['path'] -ceq $Root -and (Focused $t) -ceq 'src\lib' -and (($t.Rows | Where-Object { $_.Name -ceq 'src' }).Exp)
        Check 'R13c' 'Change Directory to root\src\lib: stays rooted, src opens, src\lib focused' (V $ok) ("{0} | rows {1}" -f $t.Head, (Names $t))
    }
    # R14 a change in an expanded folder appears by itself (recursive watch)
    if (& $want 'R14') {
        $t0 = Get-Tree $id
        if (-not (($t0.Rows | Where-Object { $_.Name -ceq 'src\app' }))) { Focus-Name $id 'src'; Key $id $VK_RIGHT; $null = Settle $id }
        $t0 = Get-Tree $id
        if (-not (($t0.Rows | Where-Object { $_.Name -ceq 'src\app' }).Exp)) { Focus-Name $id 'src\app'; Key $id $VK_RIGHT; $null = Settle $id }
        WriteFile (P 'src\app\new_by_probe.txt') 'n'
        $seen = $false; $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 10 -and -not $seen) { Start-Sleep -Milliseconds 500; $seen = (Names (Get-Tree $id)) -like '*src\app\new_by_probe.txt*' }
        $t = Get-Tree $id
        Check 'R14' 'a new file in an expanded folder appears (FR-038)' (V $seen) ("after {0:N1} s; snoopRec={1}; rows {2}" -f $sw.Elapsed.TotalSeconds, $t.H['snoopRec'], (Names $t))
        # R57 the focused file deleted from outside: the focus goes to its next sibling, the last file of
        # the folder to the one before it (FR-038; review 10: it went to the folder row)
        if (& $want 'R57') {
            WriteFile (P 'src\app\zq57a.txt') 'a'; WriteFile (P 'src\app\zq57b.txt') 'b'; WriteFile (P 'src\app\zq57c.txt') 'c'
            for ($k = 0; $k -lt 20 -and (RowOf (Get-Tree $id) 'src\app\zq57c.txt') -lt 0; $k++) { Start-Sleep -Milliseconds 500; $null = Settle $id }
            Focus-Name $id 'src\app\zq57b.txt'
            Remove-Item -LiteralPath (P 'src\app\zq57b.txt') -Force
            for ($k = 0; $k -lt 20 -and (RowOf (Get-Tree $id) 'src\app\zq57b.txt') -ge 0; $k++) { Start-Sleep -Milliseconds 500; $null = Settle $id }
            $f1 = Focused (Get-Tree $id)
            Focus-Name $id 'src\app\zq57c.txt'
            Remove-Item -LiteralPath (P 'src\app\zq57c.txt') -Force
            for ($k = 0; $k -lt 20 -and (RowOf (Get-Tree $id) 'src\app\zq57c.txt') -ge 0; $k++) { Start-Sleep -Milliseconds 500; $null = Settle $id }
            $t = Get-Tree $id
            $f2 = Focused $t
            $lastBefore = @($t.Rows | Where-Object { $_.Name -like 'src\app\*' -and $_.Name -notlike 'src\app\*\*' } | Select-Object -Last 1).Name
            # review 11: a top-level folder the same way - the last folder of the root deleted: the
            # next row is the root's first file (it went to the folder before it)
            NewDir (P 'zz57')
            for ($k = 0; $k -lt 20 -and (RowOf (Get-Tree $id) 'zz57') -lt 0; $k++) { Start-Sleep -Milliseconds 500; $null = Settle $id }
            Focus-Name $id 'zz57'
            Remove-Item -LiteralPath (P 'zz57') -Force
            for ($k = 0; $k -lt 20 -and (RowOf (Get-Tree $id) 'zz57') -ge 0; $k++) { Start-Sleep -Milliseconds 500; $null = Settle $id }
            $t3 = Get-Tree $id
            $f3 = Focused $t3
            $firstRootFile = @($t3.Rows | Where-Object { -not $_.Name.Contains('\') -and -not $_.Dir } | Select-Object -First 1).Name
            $ok = $f1 -ceq 'src\app\zq57c.txt' -and $f2 -ceq $lastBefore -and $f2 -ne 'src\app' -and $f3 -ceq $firstRootFile
            $lastBefore = "{0}; top-level last folder deleted: {1}, want {2}" -f $lastBefore, $f3, $firstRootFile
            Check 'R57' 'the focused file deleted from outside: focus to the next sibling, at the end to the one before' (V $ok) ("after b: {0}; after c (last): {1}, want {2}" -f $f1, $f2, $lastBefore)
            Remove-Item -LiteralPath (P 'src\app\zq57a.txt') -Force -ErrorAction SilentlyContinue
            $null = Settle $id
        }
    }
    # R15 restart: Tree, root and expansion come back; the registry says View Type 2 + Tree 1
    if (& $want 'R15') {
        # review 12 (SC-004): the focused nested row comes back too
        Ensure-Expanded $id 'src'; Ensure-Expanded $id 'src\app'; Focus-Name $id 'src\app\main.cpp'; $null = Settle $id
        Stop-Tc $id
        $vt = (Get-ItemProperty -Path ('Registry::' + $LeftKey) -Name 'View Type' -ErrorAction SilentlyContinue).'View Type'
        $tr = (Get-ItemProperty -Path ('Registry::' + $LeftKey) -Name 'Tree' -ErrorAction SilentlyContinue).'Tree'
        $ts = (Get-ItemProperty -Path ('Registry::' + $LeftKey) -Name 'Tree State' -ErrorAction SilentlyContinue).'Tree State'
        $id = Start-Tc $Root; $null = Settle $id; Start-Sleep -Milliseconds 800; $null = Settle $id
        $t = Get-Tree $id
        $ok = $vt -eq 2 -and $tr -eq 1 -and $ts -like ('1|' + $Root + '*') -and $t.H['tree'] -eq '1' -and ((Names $t) -like '*src\app\main.cpp*') -and (Focused $t) -ceq 'src\app\main.cpp'
        Check 'R15' 'restart: Tree with its expansion and focused row; View Type 2 + Tree 1 stored' (V $ok) ("View Type={0} Tree={1} Tree State={2} | {3} | focus {5} | rows {4}" -f $vt, $tr, ((@(([string]$ts) -split [regex]::Escape("|") | Where-Object { $_.StartsWith($Root + [char]0x1F) }) -join "") -replace [char]0x1F, "^"), $t.Head, (Names $t), (Focused $t))
    }
    # R16 the information line names the focused row's path relative to the root
    if (& $want 'R16') {
        Focus-Name $id 'src\app\main.cpp'; $null = Settle $id
        $t = Get-Tree $id
        Check 'R16' 'info line shows the relative path (FR-018)' (V ($t.Info -like '*src\app\main.cpp*')) ("info: {0}" -f $t.Info)
    }
    # R17 quick search (filter mode) searches each row's own name and keeps the folders above a match
    if (& $want 'R17') {
        Focus-Name $id 'a.txt'
        Type-Text $id 'main'; $null = Settle $id
        $t = Get-Tree $id; $names = Names $t
        $ok = $t.H['qf'] -eq '1' -and $names -ceq 'src,src\app,src\app\main.cpp' -and (Focused $t) -ceq 'src\app\main.cpp'
        Key $id 0x1B; $null = Settle $id   # Esc ends the search
        $t2 = Get-Tree $id
        $ok = $ok -and $t2.H['qf'] -eq '0' -and (Focused $t2) -ceq 'src\app\main.cpp' -and ((Names $t2) -like '..,docs*')
        Check 'R17' 'quick search: own names, parents of a match kept; Esc keeps the focus (FR-037)' (V $ok) ("during {0} focus {1} qf {2} | after focus {3} qf {4}" -f $names, (Focused $t), $t.H['qf'], (Focused $t2), $t2.H['qf'])
    }
    # R18 expanding a folder during a search ends the search first (rule 244) and expands it
    if (& $want 'R18') {
        Focus-Name $id 'a.txt'
        Type-Text $id 'lib'; $null = Settle $id
        $t = Get-Tree $id; $during = Names $t
        Key $id $VK_RIGHT; $null = Settle $id
        $t2 = Get-Tree $id; $names = Names $t2
        $ok = $during -ceq 'src,src\lib' -and $t2.H['qf'] -eq '0' -and ($names -like '*src\lib,src\lib\util.cpp*') -and (Focused $t2) -ceq 'src\lib'
        Check 'R18' 'Right during a search: the search ends, the folder expands' (V $ok) ("during {0} | after {1} focus {2} qf {3}" -f $during, $names, (Focused $t2), $t2.H['qf'])
    }
    # R19 F7 on a nested file: the new folder goes into that file's folder, the dialog names it (FR-033)
    if (& $want 'R19') {
        Ensure-Expanded $id 'src'; Ensure-Expanded $id 'src\app'
        Focus-Name $id 'src\app\main.cpp'
        $r = Run-Dlg $id $CM_CREATEDIR 'newdir'
        $t = Get-Tree $id
        $ok = (Has-Dir 'src\app\newdir') -and -not (Has-Dir 'newdir') -and $r.Full -like '*(in src\app)*' -and (Focused $t) -ceq 'src\app\newdir'
        Check 'R19' 'F7 on src\app\main.cpp creates src\app\newdir and focuses it' (V $ok) ("dialog {0} | focus {1}; {2}" -f (Tail $r.Full 90), (Focused $t), (Msgs $r.Serve))
    }
    # R20 F7 on a collapsed folder: created inside it, the folder opens and the new one has the focus
    if (& $want 'R20') {
        $t0 = Get-Tree $id
        if (($t0.Rows | Where-Object { $_.Name -ceq 'docs' }).Exp) { Focus-Name $id 'docs'; Key $id $VK_LEFT; $null = Settle $id }
        Focus-Name $id 'docs'
        $r = Run-Dlg $id $CM_CREATEDIR 'sub'
        $null = Settle $id; Start-Sleep -Milliseconds 500
        $t = Get-Tree $id
        $ok = (Has-Dir 'docs\sub') -and -not (Has-Dir 'sub') -and (($t.Rows | Where-Object { $_.Name -ceq 'docs' }).Exp) -and (Focused $t) -ceq 'docs\sub'
        Check 'R20' 'F7 on the collapsed folder docs creates docs\sub, docs opens, docs\sub focused' (V $ok) ("dialog {0} | focus {1}; rows {2}" -f (Tail $r.Full 90), (Focused $t), (Names $t))
    }
    # R21 rename (F2) of a nested file edits its own name and renames it in its folder
    if (& $want 'R21') {
        Ensure-Expanded $id 'src\lib'
        Focus-Name $id 'src\lib\util.cpp'
        $r = Run-Dlg $id $CM_RENAMEFILE 'util2.cpp'
        $null = Settle $id
        $t = Get-Tree $id
        $ok = $r.Shown -ceq 'util.cpp' -and (Has-File 'src\lib\util2.cpp') -and -not (Has-File 'src\lib\util.cpp') -and -not (Has-File 'util2.cpp') -and (Focused $t) -ceq 'src\lib\util2.cpp'
        Check 'R21' 'rename src\lib\util.cpp: the field shows util.cpp; util2.cpp in src\lib, focused' (V $ok) ("shown '{0}' | focus {1}; {2}" -f $r.Shown, (Focused $t), (Msgs $r.Serve))
    }
    # R22 F5 with a plain name as the target: the copy lands next to the source (not in the root)
    if (& $want 'R22') {
        Focus-Name $id 'src\app\main.cpp'
        $r = Run-Dlg $id $CM_COPYFILES 'copy.cpp'
        $null = Settle $id
        $ok = (Has-File 'src\app\copy.cpp') -and -not (Has-File 'copy.cpp') -and (Has-File 'src\app\main.cpp')
        Check 'R22' 'F5 src\app\main.cpp to "copy.cpp": src\app\copy.cpp, nothing in the root' (V $ok) ("app {0} | root {1}; {2}" -f (List-Dir 'src\app'), (List-Dir ''), (Msgs $r.Serve))
    }
    # R23 F5 to the other panel copies the focused nested file itself (twin names elsewhere untouched)
    if (& $want 'R23') {
        Focus-Name $id 'src\app\README.md'
        $r = Run-Dlg $id $CM_COPYFILES $null
        $null = Settle $id
        $tgt = $StartDir + '\README.md'
        $txt = if ([IO.File]::Exists($LP + $tgt)) { [IO.File]::ReadAllText($LP + $tgt) } else { '<missing>' }
        $ok = $txt -ceq 'app readme' -and -not [IO.Directory]::Exists($LP + $StartDir + '\src')
        Check 'R23' 'F5 src\app\README.md to the other panel: right\README.md = app readme, no src\ structure' (V $ok) ("target field '{0}'; right\README.md '{1}'; right {2}" -f $r.Shown, $txt, (List-Abs $StartDir))
    }
    # R24 F6 to the other panel moves exactly the focused nested file
    if (& $want 'R24') {
        Focus-Name $id 'src\app\copy.cpp'
        $r = Run-Dlg $id $CM_MOVEFILES $null
        $null = Settle $id
        $ok = [IO.File]::Exists($LP + $StartDir + '\copy.cpp') -and -not (Has-File 'src\app\copy.cpp') -and (Has-File 'src\app\main.cpp')
        Check 'R24' 'F6 src\app\copy.cpp to the other panel: moved, main.cpp stays' (V $ok) ("app {0} | right {1}; {2}" -f (List-Dir 'src\app'), (List-Abs $StartDir), (Msgs $r.Serve))
    }
    # R25 F8 (no Recycle Bin) deletes exactly the focused nested file
    if (& $want 'R25') {
        Ensure-Expanded $id 'docs'
        Focus-Name $id 'docs\guide.txt'
        Post-Cmd (Get-Main $id) $CM_DELETEFILES
        $s = Settle $id; $null = Settle $id
        $t = Get-Tree $id
        $ok = -not (Has-File 'docs\guide.txt') -and (Has-File 'docs\README.md') -and (Has-File 'README.md') -and (Has-File 'a.txt') -and -not ((Names $t) -like '*docs\guide.txt*')
        Check 'R25' 'F8 on docs\guide.txt deletes only it' (V $ok) ("docs {0} | root {1}; {2}" -f (List-Dir 'docs'), (List-Dir ''), (Msgs $s))
    }
    # R26 a selection over two folders cannot be made, so a command never mixes them: Insert on
    # src\app\main.cpp, then F8 on docs\README.md acts on docs\README.md only (the selection moved)
    if (& $want 'R26') {
        Ensure-Expanded $id 'src\app'
        Focus-Name $id 'src\app\main.cpp'; Key $id $VK_INSERT; $null = Settle $id
        Focus-Name $id 'docs\README.md'; Key $id $VK_INSERT; $null = Settle $id
        $t = Get-Tree $id; $sel = Selected $t
        Post-Cmd (Get-Main $id) $CM_DELETEFILES
        $s = Settle $id; $null = Settle $id
        $ok = $sel -ceq 'docs\README.md' -and -not (Has-File 'docs\README.md') -and (Has-File 'src\app\main.cpp') -and (Has-File 'README.md')
        Check 'R26' 'F8 after Insert in two folders deletes only the second folder''s item' (V $ok) ("selected {0}; docs {1}; app {2}; {3}" -f $sel, (List-Dir 'docs'), (List-Dir 'src\app'), (Msgs $s))
    }
    # R27 Alt+F5 (Pack) on a nested file: the archive is made next to it from that file alone
    if (& $want 'R27') {
        Ensure-Expanded $id 'src'; Ensure-Expanded $id 'src\lib'
        Focus-Name $id 'src\lib\util2.cpp'
        $r = Run-Dlg $id $CM_PACK $null
        $null = Settle $id; Start-Sleep -Milliseconds 800; $null = Settle $id
        $arc = @([IO.Directory]::GetFiles($LP + (P 'src\lib'), 'util2.*') | Where-Object { $_ -notlike '*.cpp' })
        $ok = $arc.Count -eq 1 -and -not (@([IO.Directory]::GetFiles($LP + $Root, 'util2.*')).Count) -and (Has-File 'src\lib\util2.cpp')
        Check 'R27' 'Alt+F5 on src\lib\util2.cpp packs into src\lib (not the root)' (V $ok) ("dialog {0} | lib {1} | root {2}; {3}" -f (Tail $r.Full 120), (List-Dir 'src\lib'), (List-Dir ''), (Msgs $r.Serve))
        $script:ArcName = if ($arc.Count -eq 1) { [IO.Path]::GetFileName($arc[0]) } else { '' }
    }
    # R28 Enter on the archive row opens it (Detailed, Tree stays chosen); Backspace at its top returns
    # the tree at its root with the archive row focused (FR-003, FR-023)
    if (& $want 'R28' -and $script:ArcName) {
        $an = 'src\lib\' + $script:ArcName
        Focus-Name $id $an; Key $id $VK_RETURN; $null = Settle $id; Start-Sleep -Milliseconds 500
        $a = Get-Tree $id
        Key $id $VK_HOME; Key $id $VK_BACK; $null = Settle $id; Start-Sleep -Milliseconds 800; $null = Settle $id
        $t = Get-Tree $id
        $ok = $a.H['tree'] -eq '0' -and $a.H['wanted'] -eq '1' -and $t.H['path'] -ceq $Root -and $t.H['tree'] -eq '1' -and (Focused $t) -ceq $an
        Check 'R28' 'archive row: opens in Detailed (Tree kept chosen); back at the root, archive focused' (V $ok) ("in archive: {0} | back: {1} focus {2}" -f $a.Head, $t.Head, (Focused $t))
    }
    # R30 quick search End / Home go to the last / first matching ROW (review 1: they used item order,
    # where src\app\README.md sorts after README.md although it is shown above it)
    if (& $want 'R30') {
        Ensure-Expanded $id 'src'; Ensure-Expanded $id 'src\app'
        Focus-Name $id 'a.txt'
        Type-Text $id 'readme'; $null = Settle $id
        $t = Get-Tree $id; $during = Names $t
        Key $id $VK_END; $null = Settle $id; $tEnd = Get-Tree $id
        Key $id $VK_HOME; $null = Settle $id; $tHome = Get-Tree $id
        Key $id 0x1B; $null = Settle $id
        $ok = $t.H['qf'] -eq '1' -and (Focused $tEnd) -ceq 'README.md' -and (Focused $tHome) -ceq 'src\app\README.md'
        Check 'R30' 'quick search: End = the last matching row, Home = the first' (V $ok) ("during {0} | End {1} | Home {2}" -f $during, (Focused $tEnd), (Focused $tHome))
    }
    # R31 back at a remembered root the focus is the row it had there (FR-022; review 1: stored, never read)
    if (& $want 'R31') {
        Focus-Name $id 'a.txt'; $null = Settle $id
        $null = Do-ChangeDir $id $StartDir; $null = Settle $id
        $tAway = Get-Tree $id
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        $t = Get-Tree $id
        $ok = $tAway.H['path'] -ceq $StartDir -and $t.H['path'] -ceq $Root -and (Focused $t) -ceq 'a.txt'
        Check 'R31' 'away to another root and back: the focus returns to a.txt' (V $ok) ("away {0} memory {3} | back {1} focus {2}" -f $tAway.H['path'], $t.H['path'], (Focused $t), $tAway.Memory)
    }
    # R29 a folder whose children would exceed the length of a relative name is not listed: marked,
    # no message box, the tree stays usable
    if (& $want 'R29') {
        NewDir (P $DeepD); WriteFile (P ($DeepD + '\x.txt')) 'deep'
        Cmd $id $CM_REFRESH; $null = Settle $id; Start-Sleep -Milliseconds 500
        Focus-Name $id 'deep'; SeamKey $id $VK_RIGHT ($M_ALT -bor $M_SHIFT); $s = Settle $id
        $t = Get-Tree $id
        $c = $t.Rows | Where-Object { $_.Name -ceq $DeepC }
        $nestedD = @($t.Rows | Where-Object { $_.Name.StartsWith($DeepC + '\') }).Count
        $ok = $c -and $c.Unr -and $nestedD -eq 0 -and $s.Messages.Count -eq 0
        Focus-Name $id $DeepC; $t2 = Get-Tree $id
        Check 'R29' 'too deep below the root: the folder is marked, nothing cut, no message box' (V $ok) ("c shown={0} unr={1} nested={2}; info {3}; {4}" -f [bool]$c, $c.Unr, $nestedD, (Tail $t2.Info 140), (Msgs $s))
    }
    # R32 a tab switch reads the target tab's own root - never reveals it in the rows of the tab left
    # (review 2: tab B below tab A's root stayed at A's root, an expanded folder was listed twice)
    if (& $want 'R32') {
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Ensure-Expanded $id 'src'
        Tab-New $id
        Focus-Name $id 'src'; Cmd $id $CM_ACTIVE_TREESETROOT; $null = Settle $id
        Focus-Name $id 'app'; $null = Settle $id # a real row: the switch back would reveal it
        $tB = Get-Tree $id
        Tab-From $id
        $tA = Get-Tree $id
        Tab-Opened $id
        $tB2 = Get-Tree $id
        $dupB = @($tB2.Rows | Group-Object Name | Where-Object { $_.Count -gt 1 }).Count
        $ok = $tB.H['path'] -ceq (P 'src') -and $tA.H['path'] -ceq $Root -and (RowOf $tA 'src\app') -ge 0 -and
              $tB2.H['path'] -ceq (P 'src') -and (RowOf $tB2 'app') -ge 0 -and $dupB -eq 0
        Check 'R32' 'tab switch: each tab shows its own root, no row twice' (V $ok) ("B {0} | A {1} src\app={2} | B again {3} app={4} dup={5} tabs={6}" -f $tB.H['path'], $tA.H['path'], (RowOf $tA 'src\app'), $tB2.H['path'], (RowOf $tB2 'app'), $dupB, $tB2.H['tabs'])
        Cmd $id $CM_LEFT_CLOSETAB; $null = Settle $id; Tab-From $id
    }
    # R60 a selection renamed in case only while its tab is inactive comes back on the renamed row
    # (review 13: matching exactly - for twins, R58 - lost it; a case-insensitive name has no twin)
    if (& $want 'R60') {
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        WriteFile (P 'src\app\Case60.txt') 'c'
        Ensure-Expanded $id 'src'
        Ensure-Expanded $id 'src\app'
        for ($k = 0; $k -lt 20 -and (RowOf (Get-Tree $id) 'src\app\Case60.txt') -lt 0; $k++) { Start-Sleep -Milliseconds 500; $null = Settle $id }
        Focus-Name $id 'src\app\Case60.txt'; Key $id $VK_INSERT; $null = Settle $id
        $before = Selected (Get-Tree $id)
        Tab-New $id
        [IO.File]::Move($LP + (P 'src\app\Case60.txt'), $LP + (P 'src\app\case60.txt')) # case only
        Tab-From $id
        $after = Selected (Get-Tree $id)
        Tab-Opened $id; Cmd $id $CM_LEFT_CLOSETAB; $null = Settle $id; Tab-From $id
        Remove-Item -LiteralPath (P 'src\app\case60.txt') -Force
        $null = Settle $id
        $ok = $before -ceq 'src\app\Case60.txt' -and $after -ceq 'src\app\case60.txt'
        Check 'R60' 'a selected file renamed in case only while its tab is inactive is selected again' (V $ok) ("before {0}; after {1}" -f $before, $after)
    }
    # R61 an expanded folder a refresh cannot read for a while keeps its expansion and the folders
    # expanded below it: they come back when it can be read again (review 13: they were forgotten)
    if (& $want 'R61') {
        # the refreshes are posted: a refresh command sent from this process while the refresh the
        # snooper started for the new folders runs is handled inside it (a sent message is delivered at
        # any wait of the panel's thread) and doubles the listing - in Detailed too, never by a key
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        NewDir (P 'r61'); NewDir (P 'r61\sub'); WriteFile (P 'r61\sub\f.txt') 'f'
        Post-Cmd (Get-Main $id) $CM_REFRESH; $null = Settle $id
        for ($k = 0; $k -lt 20 -and (RowOf (Get-Tree $id) 'r61') -lt 0; $k++) { Start-Sleep -Milliseconds 500; $null = Settle $id }
        Ensure-Expanded $id 'r61'
        for ($k = 0; $k -lt 20 -and (RowOf (Get-Tree $id) 'r61\sub') -lt 0; $k++) { Start-Sleep -Milliseconds 500; $null = Settle $id }
        Ensure-Expanded $id 'r61\sub'
        $t0 = Get-Tree $id
        & icacls.exe (P 'r61') /deny '*S-1-1-0:(RD)' | Out-Null
        Post-Cmd (Get-Main $id) $CM_REFRESH; $null = Settle $id
        $t1 = Get-Tree $id
        $r1 = $t1.Rows | Where-Object { $_.Name -ceq 'r61' } | Select-Object -First 1
        & icacls.exe (P 'r61') /remove:d '*S-1-1-0' | Out-Null
        Post-Cmd (Get-Main $id) $CM_REFRESH; $null = Settle $id
        $t2 = Get-Tree $id
        $ok = (RowOf $t0 'r61\sub\f.txt') -ge 0 -and $r1 -and $r1.Unr -and (RowOf $t1 'r61\sub') -lt 0 -and
              (RowOf $t2 'r61\sub\f.txt') -ge 0
        Check 'R61' 'a folder unreadable for one refresh: marked, then back with the expansion below it' (V $ok) ("before f.txt {0}; locked: unr {1}, sub {2}; unlocked: f.txt {3}" -f (RowOf $t0 'r61\sub\f.txt'), $(if ($r1) { $r1.Unr } else { 'no row' }), (RowOf $t1 'r61\sub'), (RowOf $t2 'r61\sub\f.txt'))
        Remove-Fixture-Dir (P 'r61')
        Post-Cmd (Get-Main $id) $CM_REFRESH; $null = Settle $id
    }
    # R69 (review 17) a folder kept for a retry that a reveal passes through (cd r69\other) is not the
    # user's own expansion: the folder expanded below it (r69\sub) comes back with the next refresh
    # (round 16 gave it up)
    if (& $want 'R69') {
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        NewDir (P 'r69'); NewDir (P 'r69\sub'); NewDir (P 'r69\other'); WriteFile (P 'r69\sub\f.txt') 'f'
        Post-Cmd (Get-Main $id) $CM_REFRESH; $null = Settle $id
        for ($k = 0; $k -lt 20 -and (RowOf (Get-Tree $id) 'r69') -lt 0; $k++) { Start-Sleep -Milliseconds 500; $null = Settle $id }
        Ensure-Expanded $id 'r69'
        for ($k = 0; $k -lt 20 -and (RowOf (Get-Tree $id) 'r69\sub') -lt 0; $k++) { Start-Sleep -Milliseconds 500; $null = Settle $id }
        Ensure-Expanded $id 'r69\sub'
        $t0 = Get-Tree $id
        & icacls.exe (P 'r69') /deny '*S-1-1-0:(RD)' | Out-Null
        Post-Cmd (Get-Main $id) $CM_REFRESH; $null = Settle $id
        $t1 = Get-Tree $id
        & icacls.exe (P 'r69') /remove:d '*S-1-1-0' | Out-Null
        $null = Do-ChangeDir $id (P 'r69\other'); $null = Settle $id
        $t2 = Get-Tree $id
        Post-Cmd (Get-Main $id) $CM_REFRESH; $null = Settle $id
        $t3 = Get-Tree $id
        $ok = (RowOf $t0 'r69\sub\f.txt') -ge 0 -and (RowOf $t1 'r69\sub') -lt 0 -and $t2.H['path'] -ceq $Root -and
              (Focused $t2) -ceq 'r69\other' -and (RowOf $t3 'r69\sub\f.txt') -ge 0
        Check 'R69' 'a reveal through a folder kept for a retry: the folders below it come back' (V $ok) ("before f.txt {0}; locked sub {1}; cd: root {2} focus {3}; refresh: f.txt {4}" -f (RowOf $t0 'r69\sub\f.txt'), (RowOf $t1 'r69\sub'), $t2.H['path'], (Focused $t2), (RowOf $t3 'r69\sub\f.txt'))
        Remove-Fixture-Dir (P 'r69')
        Post-Cmd (Get-Main $id) $CM_REFRESH; $null = Settle $id
    }
    # R71 (review 18) a folder collapsed under a root set below the old one stays collapsed after
    # Backspace up: the root R, src and src\app expanded; src made the root; app collapsed there; up
    # again - src\app is collapsed (the parent's old record brought it back expanded)
    if (& $want 'R71') {
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Ensure-Expanded $id 'src'; Ensure-Expanded $id 'src\app'
        $t0 = Get-Tree $id
        Focus-Name $id 'src'; Cmd $id $CM_ACTIVE_TREESETROOT; $null = Settle $id; Start-Sleep -Milliseconds 500
        $t1 = Get-Tree $id
        $a = $t1.Rows | Where-Object { $_.Name -ceq 'app' } | Select-Object -First 1
        if ($a -and $a.Exp) { Focus-Name $id 'app'; Key $id $VK_LEFT; $null = Settle $id }
        $t2 = Get-Tree $id
        Focus-Name $id 'app'; Key $id $VK_BACK; $null = Settle $id; Start-Sleep -Milliseconds 800; $null = Settle $id
        $t3 = Get-Tree $id
        $r3 = $t3.Rows | Where-Object { $_.Name -ceq 'src\app' } | Select-Object -First 1
        $ok = (RowOf $t0 'src\app\main.cpp') -ge 0 -and $t1.H['path'] -ceq (P 'src') -and (RowOf $t2 'app\main.cpp') -lt 0 -and
              $t3.H['path'] -ceq $Root -and $r3 -and -not $r3.Exp -and (RowOf $t3 'src\app\main.cpp') -lt 0
        Check 'R71' 'collapsed under a lower root: Backspace up keeps it collapsed' (V $ok) ("root src {0}; app collapsed {1}; up: root {2}, src\app expanded {3}, main.cpp row {4}" -f $t1.H['path'], ((RowOf $t2 'app\main.cpp') -lt 0), $t3.H['path'], $(if ($r3) { $r3.Exp } else { 'no row' }), (RowOf $t3 'src\app\main.cpp'))
    }
    # R62 (review 14) a folder kept for a retry: (a) an Esc during its failed read gives it up (seam 9
    # stops the read as Esc does - before, every later refresh read it again); (b) expanded again by
    # the user and collapsed before a refresh, it stays collapsed (before, the refresh re-opened it)
    if (& $want 'R62') {
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        NewDir (P 'r62'); NewDir (P 'r62\sub'); WriteFile (P 'r62\sub\f.txt') 'f'
        Post-Cmd (Get-Main $id) $CM_REFRESH; $null = Settle $id
        for ($k = 0; $k -lt 20 -and (RowOf (Get-Tree $id) 'r62') -lt 0; $k++) { Start-Sleep -Milliseconds 500; $null = Settle $id }
        Focus-Name $id 'a.txt'; SeamKey $id $VK_LEFT ($M_ALT -bor $M_SHIFT); $null = Settle $id # only r62 expanded below
        Ensure-Expanded $id 'r62'
        for ($k = 0; $k -lt 20 -and (RowOf (Get-Tree $id) 'r62\sub') -lt 0; $k++) { Start-Sleep -Milliseconds 500; $null = Settle $id }
        Ensure-Expanded $id 'r62\sub'
        $t0 = Get-Tree $id
        & icacls.exe (P 'r62') /deny '*S-1-1-0:(RD)' | Out-Null
        [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 9, 1, 30000)
        Post-Cmd (Get-Main $id) $CM_REFRESH; $null = Settle $id
        [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 9, 0, 30000)
        & icacls.exe (P 'r62') /remove:d '*S-1-1-0' | Out-Null
        Post-Cmd (Get-Main $id) $CM_REFRESH; $null = Settle $id
        $t1 = Get-Tree $id
        $okA = (RowOf $t0 'r62\sub\f.txt') -ge 0 -and (RowOf $t1 'r62') -ge 0 -and (RowOf $t1 'r62\sub') -lt 0
        # (b)
        Ensure-Expanded $id 'r62'
        Ensure-Expanded $id 'r62\sub'
        & icacls.exe (P 'r62') /deny '*S-1-1-0:(RD)' | Out-Null
        Post-Cmd (Get-Main $id) $CM_REFRESH; $null = Settle $id
        $t2 = Get-Tree $id
        & icacls.exe (P 'r62') /remove:d '*S-1-1-0' | Out-Null
        Focus-Name $id 'r62'; Key $id $VK_RIGHT; $null = Settle $id
        $t3 = Get-Tree $id
        Focus-Name $id 'r62'; Key $id $VK_LEFT; $null = Settle $id
        Post-Cmd (Get-Main $id) $CM_REFRESH; $null = Settle $id
        $t4 = Get-Tree $id
        $r4 = $t4.Rows | Where-Object { $_.Name -ceq 'r62' } | Select-Object -First 1
        $okB = (RowOf $t2 'r62\sub') -lt 0 -and (RowOf $t3 'r62\sub') -ge 0 -and $r4 -and -not $r4.Exp -and (RowOf $t4 'r62\sub') -lt 0
        Check 'R62' 'a folder kept for a retry: Esc gives it up; collapsed after a re-expand it stays collapsed' (V ($okA -and $okB)) ("(a) before sub\f {0}, after Esc+unlock sub {1}; (b) locked sub {2}, re-expanded sub {3}, collapsed+refresh exp {4} sub {5}" -f (RowOf $t0 'r62\sub\f.txt'), (RowOf $t1 'r62\sub'), (RowOf $t2 'r62\sub'), (RowOf $t3 'r62\sub'), $(if ($r4) { $r4.Exp } else { 'no row' }), (RowOf $t4 'r62\sub'))
        Remove-Fixture-Dir (P 'r62')
        Post-Cmd (Get-Main $id) $CM_REFRESH; $null = Settle $id
    }
    # R33 Duplicate Tab keeps the tab's tree roots (FR-022; review 2: the copy opened collapsed)
    if (& $want 'R33') {
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Ensure-Expanded $id 'src'
        $t0 = Get-Tree $id
        Cmd $id $CM_LEFT_DUPTAB; $null = Settle $id
        $t = Get-Tree $id
        $ok = [int]$t.H['tabs'] -eq [int]$t0.H['tabs'] + 1 -and [int]$t.H['tab'] -eq [int]$t0.H['tab'] + 1 -and $t.H['path'] -ceq $Root -and (RowOf $t 'src\app') -ge 0
        Check 'R33' 'Duplicate Tab: the copy shows the expansion of the original' (V $ok) ("tabs={0} tab={1} path {2} src\app={3}" -f $t.H['tabs'], $t.H['tab'], $t.H['path'], (RowOf $t 'src\app'))
        Cmd $id $CM_LEFT_CLOSETAB; $null = Settle $id; Go-Tab $id ([int]$t0.H['tab'])
    }
    # R34 Back / Forward walk the history of roots: Forward re-roots at the deeper root again
    # (review 2: it only revealed the folder while the history moved on)
    if (& $want 'R34') {
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Focus-Name $id 'src'; Cmd $id $CM_ACTIVE_TREESETROOT; $null = Settle $id
        Focus-Name $id 'app'; $null = Settle $id # a real row: Forward would reveal it
        $tSet = Get-Tree $id
        Cmd $id $CM_LBACK; $null = Settle $id; $tBack = Get-Tree $id
        Cmd $id $CM_LFORWARD; $null = Settle $id; $tFwd = Get-Tree $id
        $ok = $tSet.H['path'] -ceq (P 'src') -and $tBack.H['path'] -ceq $Root -and $tFwd.H['path'] -ceq (P 'src')
        Check 'R34' 'Alt+Left / Alt+Right: back to the root, forward to the deeper root' (V $ok) ("set {0} | back {1} | forward {2}" -f $tSet.H['path'], $tBack.H['path'], $tFwd.H['path'])
        $null = Do-ChangeDir $id $Root; $null = Settle $id
    }
    # R37 the focused item of the root vanishes (deleted outside): the focus goes to an item of the root,
    # never into an expanded folder (review 2: it went to the first larger name of any folder)
    if (& $want 'R37') {
        # its own folder: a nested file that sorts between a.txt and README.md (earlier rows move docs)
        NewDir (P 'b_fold'); WriteFile (P 'b_fold\f.txt') 'f'
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        for ($k = 0; $k -lt 12 -and (RowOf (Get-Tree $id) 'b_fold') -lt 0; $k++) { $null = Settle $id; Start-Sleep -Milliseconds 500 }
        Ensure-Expanded $id 'b_fold'
        Focus-Name $id 'a.txt'; $null = Settle $id
        [IO.File]::Delete($LP + (P 'a.txt'))
        for ($k = 0; $k -lt 12 -and (RowOf (Get-Tree $id) 'a.txt') -ge 0; $k++) { $null = Settle $id; Start-Sleep -Milliseconds 500 }
        $null = Settle $id
        $t = Get-Tree $id
        $f = Focused $t
        $ok = (RowOf $t 'a.txt') -lt 0 -and (RowOf $t 'b_fold\f.txt') -ge 0 -and $f -cne '<none>' -and -not $f.Contains('\')
        Check 'R37' 'the focused root item vanishes: the focus stays among the root items' (V $ok) ("focus {0} | a.txt row {1} b_fold\f.txt row {2}" -f $f, (RowOf $t 'a.txt'), (RowOf $t 'b_fold\f.txt'))
        WriteFile (P 'a.txt') 'a'
    }
    # R38 Back from an archive to an entry below the tree it was entered from: the tree is rooted at the
    # entry (review 3: the archive's return to its tree root won, the panel stayed at the old root)
    if (& $want 'R38') {
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        $zp = P 'arc.zip'
        if (-not [IO.File]::Exists($zp)) {
            $z = [IO.Compression.ZipFile]::Open($zp, 'Create')
            $w = New-Object IO.StreamWriter(($z.CreateEntry('inner.txt')).Open()); $w.Write('x'); $w.Close(); $z.Dispose()
        }
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        for ($k = 0; $k -lt 12 -and (RowOf (Get-Tree $id) 'arc.zip') -lt 0; $k++) { $null = Settle $id; Start-Sleep -Milliseconds 500 }
        Focus-Name $id 'src'; Cmd $id $CM_ACTIVE_TREESETROOT; $null = Settle $id; Start-Sleep -Milliseconds 500
        $a = Get-Tree $id
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Ensure-Expanded $id 'src' # a subtree watch is on before the archive is entered
        $b = Get-Tree $id
        $null = Do-ChangeDir $id $zp; $null = Settle $id; Start-Sleep -Milliseconds 500
        $c = Get-Tree $id
        [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 5, 3, 30000); $null = Settle $id; Start-Sleep -Milliseconds 500; $null = Settle $id
        $t = Get-Tree $id
        $ok = $a.H['path'] -ceq (P 'src') -and $b.H['path'] -ceq $Root -and $b.H['snoopRec'] -eq '1' -and $c.H['tree'] -eq '0' -and $c.H['snoopRec'] -eq '0' -and $t.H['path'] -ceq (P 'src') -and $t.H['tree'] -eq '1'
        Check 'R38' 'Back from an archive two entries: rooted at root\src; the archive watched flat' (V $ok) ("set {0} | up {1} snoopRec={7} | archive {2} tree={3} snoopRec={6} | back {4} tree={5}" -f $a.H['path'], $b.H['path'], $c.H['path'], $c.H['tree'], $t.H['path'], $t.H['tree'], $c.H['snoopRec'], $b.H['snoopRec'])
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        try { [IO.File]::Delete($zp) } catch { }
    }
    # R40 the exclusion masks ("zz_hidden", set at the start) apply when the view changes to Tree on a
    # root with nothing remembered, and the names come back in Detailed (review 3, FR-011)
    if (& $want 'R40') {
        NewDir (P 'mroot'); NewDir (P 'mroot\zz_hidden'); NewDir (P 'mroot\keep'); WriteFile (P 'mroot\m.txt') 'm'
        Cmd $id $CM_DETAILED; $null = Settle $id
        $null = Do-ChangeDir $id (P 'mroot'); $null = Settle $id; Start-Sleep -Milliseconds 300; $null = Settle $id
        $d = Get-Tree $id
        Cmd $id $CM_TREE; $null = Settle $id; Start-Sleep -Milliseconds 800; $null = Settle $id
        $t = Get-Tree $id
        Cmd $id $CM_DETAILED; $null = Settle $id; Start-Sleep -Milliseconds 800; $null = Settle $id
        $u = Get-Tree $id
        Cmd $id $CM_TREE; $null = Settle $id
        $ok = (RowOf $d 'zz_hidden') -ge 0 -and $t.H['tree'] -eq '1' -and (RowOf $t 'zz_hidden') -lt 0 -and (RowOf $t 'keep') -ge 0 -and (RowOf $u 'zz_hidden') -ge 0
        Check 'R40' 'masks: Alt+1 hides zz_hidden at once, Detailed shows it again' (V $ok) ("detailed {0} | tree {1} | detailed again {2}" -f (Names $d), (Names $t), (Names $u))
        $null = Do-ChangeDir $id $Root; $null = Settle $id
    }
    # R41 a file system that refuses the subtree watch (Debug fault injection): the panel keeps its flat
    # watch - a new file in the root still appears by itself (review 3: automatic refresh was lost)
    if (& $want 'R41') {
        NewDir (P 'docs\rsub'); WriteFile (P 'docs\rsub\k.txt') 'k'
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        [IO.File]::WriteAllText($Refuse, '1')
        Focus-Name $id 'docs'; Cmd $id $CM_ACTIVE_TREESETROOT; $null = Settle $id; Start-Sleep -Milliseconds 500
        for ($k = 0; $k -lt 12 -and (RowOf (Get-Tree $id) 'rsub') -lt 0; $k++) { $null = Settle $id; Start-Sleep -Milliseconds 500 }
        Ensure-Expanded $id 'rsub'
        $t0 = Get-Tree $id
        WriteFile (P 'docs\refused_probe.txt') 'r'
        $sw = [Diagnostics.Stopwatch]::StartNew(); $seen = $false
        while ($sw.Elapsed.TotalSeconds -lt 8 -and -not $seen) { $null = Serve $id 2; Start-Sleep -Milliseconds 300; $seen = (RowOf (Get-Tree $id) 'refused_probe.txt') -ge 0 }
        $t = Get-Tree $id
        $ok = $t0.H['path'] -ceq (P 'docs') -and (RowOf $t0 'rsub\k.txt') -ge 0 -and $seen
        $fa = "after {0:N1} s" -f $sw.Elapsed.TotalSeconds
        # review 7: the program's own notice "the root with its subfolders" (Delete to the Recycle Bin,
        # a plug-in's refresh request) refreshes the tree - the flat watch does not see the nested file
        WriteFile (P 'docs\rsub\n41.txt') 'n'
        for ($k = 0; $k -lt 5; $k++) { $null = Serve $id 1; Start-Sleep -Milliseconds 300 }
        $before = (RowOf (Get-Tree $id) 'rsub\n41.txt') -ge 0
        [IO.File]::WriteAllText($FocusFile, ((P 'docs') + '|1'), (New-Object Text.UTF8Encoding($false)))
        [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 8, 0, 30000)
        $sw = [Diagnostics.Stopwatch]::StartNew(); $seen = $false
        while ($sw.Elapsed.TotalSeconds -lt 6 -and -not $seen) { $null = Serve $id 1; Start-Sleep -Milliseconds 300; $seen = (RowOf (Get-Tree $id) 'rsub\n41.txt') -ge 0 }
        $t = Get-Tree $id
        $ok = $ok -and -not $before -and $seen
        Check 'R41' 'subtree watch refused: a new root file still appears (flat watch kept); the program''s notice refreshes below' (V $ok) ("{0}; nested seen before the notice {1}, after {2} ({3:N1} s) | {4} | rows {5}" -f $fa, $before, $seen, $sw.Elapsed.TotalSeconds, $t.Head, (Names $t))
        [IO.File]::Delete($Refuse)
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        try { [IO.File]::Delete($LP + (P 'docs\refused_probe.txt')); [IO.File]::Delete($LP + (P 'docs\rsub\n41.txt')) } catch { }
    }
    # R44 the focused file vanishes with its whole folder and no root file sorts after it: the focus goes
    # to the last root item, never to the old caret position (a row of another folder; review 3)
    if (& $want 'R44') {
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Ensure-Expanded $id 'src'; Ensure-Expanded $id 'src\app'
        NewDir (P 'zz_last'); WriteFile (P 'zz_last\inner.txt') 'i'
        for ($k = 0; $k -lt 12 -and (RowOf (Get-Tree $id) 'zz_last') -lt 0; $k++) { $null = Settle $id; Start-Sleep -Milliseconds 500 }
        Ensure-Expanded $id 'zz_last'
        Focus-Name $id 'zz_last\inner.txt'; $null = Settle $id
        $t0 = Get-Tree $id
        [IO.Directory]::Delete($LP + (P 'zz_last'), $true)
        for ($k = 0; $k -lt 12 -and (RowOf (Get-Tree $id) 'zz_last') -ge 0; $k++) { $null = Settle $id; Start-Sleep -Milliseconds 500 }
        $null = Settle $id
        $t = Get-Tree $id
        $f = Focused $t
        $ok = (Focused $t0) -ceq 'zz_last\inner.txt' -and (RowOf $t 'zz_last') -lt 0 -and $f -cne '<none>' -and -not $f.Contains('\')
        Check 'R44' 'the focused file vanishes with its folder: the focus goes to a root item' (V $ok) ("before {0} | after {1} | rows {2}" -f (Focused $t0), $f, (Names $t))
    }
    # R74 (review 20) an inactive window (the hidden desktop never has the foreground) waits the tree's
    # own pause too: a refresh measured as 15 s (seam 12, a slow share) - the next change is not read
    # within 15 s (the inactive delay alone capped it at 10 s), and it still appears (pause 30 s)
    if (& $want 'R74') {
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Ensure-Expanded $id 'src'; Ensure-Expanded $id 'src\app'
        [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 12, 15000, 30000)
        WriteFile (P 'src\app\r74_a.txt') 'a'
        $sw = [Diagnostics.Stopwatch]::StartNew(); $seenA = $false
        while ($sw.Elapsed.TotalSeconds -lt 25 -and -not $seenA) { Start-Sleep -Milliseconds 200; $seenA = (RowOf (Get-Tree $id) 'src\app\r74_a.txt') -ge 0 }
        $ta = $sw.Elapsed.TotalSeconds
        WriteFile (P 'src\app\r74_b.txt') 'b'
        $sw = [Diagnostics.Stopwatch]::StartNew(); $seenB = $false
        while ($sw.Elapsed.TotalSeconds -lt 45 -and -not $seenB) { Start-Sleep -Milliseconds 200; $seenB = (RowOf (Get-Tree $id) 'src\app\r74_b.txt') -ge 0 }
        $tb = $sw.Elapsed.TotalSeconds
        [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 12, 0, 30000)
        $ok = $seenA -and $seenB -and $tb -ge 15
        Check 'R74' 'inactive window, a slow tree refresh: the next change waits the tree pause and appears' (V $ok) ("first after {0:N1} s; second after {1:N1} s (seen {2})" -f $ta, $tb, $seenB)
        foreach ($n in @('r74_a.txt', 'r74_b.txt')) { try { [IO.File]::Delete($LP + (P ('src\app\' + $n))) } catch { } }
        Cmd $id $CM_REFRESH; $null = Settle $id
    }
    # R45 two changes in an expanded folder right after each other: the second waits for the tree's own
    # pause (its timer) and still appears - nothing is lost (review 4: the panel waits, not the snooper)
    if (& $want 'R45') {
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Ensure-Expanded $id 'src'; Ensure-Expanded $id 'src\app'
        # an inactive window delays every reported change by itself (2 s) before the tree's own pause
        # applies; the hidden desktop gives no foreground (fg False): the tree's timer is NOT DRIVEN here
        [void][Tp454]::SetForegroundWindow((Get-Main $id)); Start-Sleep -Milliseconds 300
        $fg = ([Tp454]::GetForegroundWindow() -eq (Get-Main $id))
        WriteFile (P 'src\app\r45_a.txt') 'a'
        $sw = [Diagnostics.Stopwatch]::StartNew(); $seenA = $false
        while ($sw.Elapsed.TotalSeconds -lt 8 -and -not $seenA) { Start-Sleep -Milliseconds 100; $seenA = (RowOf (Get-Tree $id) 'src\app\r45_a.txt') -ge 0 }
        $ta = $sw.Elapsed.TotalSeconds
        WriteFile (P 'src\app\r45_b.txt') 'b'
        $sw = [Diagnostics.Stopwatch]::StartNew(); $seenB = $false
        while ($sw.Elapsed.TotalSeconds -lt 8 -and -not $seenB) { Start-Sleep -Milliseconds 100; $seenB = (RowOf (Get-Tree $id) 'src\app\r45_b.txt') -ge 0 }
        $tb = $sw.Elapsed.TotalSeconds
        $t = Get-Tree $id
        Check 'R45' 'two quick changes in an expanded folder: both appear (the second after the pause)' (V ($seenA -and $seenB)) ("foreground {3}; first after {0:N1} s, second after {1:N1} s | {2}" -f $ta, $tb, $t.Head, $fg)
        foreach ($n in @('r45_a.txt', 'r45_b.txt')) { try { [IO.File]::Delete($LP + (P ('src\app\' + $n))) } catch { } }
        $null = Settle $id
    }
    # R46 Find's Focus on f46\README.md (a twin of the root's README.md), f46 collapsed: f46 expands
    # and f46\README.md gets the focus - not the root's twin, not the folder row; then Focus on a file
    # of f46 that is gone: the tree keeps its root and focuses f46 (review 4)
    if (& $want 'R46') {
        [void][IO.Directory]::CreateDirectory($LP + (P 'f46'))
        WriteFile (P 'f46\README.md') 'f46 readme'
        if (-not (Has-File 'README.md')) { WriteFile (P 'README.md') 'root readme' }
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Focus-Name $id 'a.txt'
        [IO.File]::WriteAllText($FocusFile, ((P 'f46') + '|README.md'), (New-Object Text.UTF8Encoding($false)))
        [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 6, 0, 30000)
        $null = Settle $id
        $t = Get-Tree $id
        $okA = (Focused $t) -ceq 'f46\README.md' -and $t.H['path'] -ceq $Root
        $fa = "focus {0} root {1}" -f (Focused $t), $t.H['path']
        Focus-Name $id 'f46'; Key $id $VK_LEFT; $null = Settle $id; Focus-Name $id 'a.txt'
        [IO.File]::WriteAllText($FocusFile, ((P 'f46') + '|gone46.txt'), (New-Object Text.UTF8Encoding($false)))
        [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 6, 0, 30000)
        $null = Settle $id
        $t = Get-Tree $id
        $okB = (Focused $t) -ceq 'f46' -and $t.H['path'] -ceq $Root
        Check 'R46' "Find's Focus in a tree: f46\README.md is focused (not the root's twin); a gone file focuses its folder, same root" (V ($okA -and $okB)) ("{0}; gone: focus {1} root {2} | {3}" -f $fa, (Focused $t), $t.H['path'], (Names $t))
        Focus-Name $id 'a.txt'
        try { [IO.Directory]::Delete($LP + (P 'f46'), $true) } catch { }
        $null = Settle $id
    }
    # R47 Space on an expanded folder row: it is selected and the focus goes to the next ROW (its first
    # child), not the next item of the listing (review 5)
    if (& $want 'R47') {
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Ensure-Expanded $id 'src'; Ensure-Expanded $id 'src\app'
        $t = Get-Tree $id; $r = RowOf $t 'src\app'
        $next = @($t.Rows | Where-Object { $_.Row -eq ($r + 1) })[0].Name
        Focus-Name $id 'src\app'
        Key $id 0x20
        $null = Settle $id
        $t = Get-Tree $id
        $ok = (Focused $t) -ceq $next -and (Selected $t) -ceq 'src\app'
        Check 'R47' 'Space on an expanded folder: selected, the focus on the next row' (V $ok) ("next row {0}; focus {1}; selected {2}" -f $next, (Focused $t), (Selected $t))
        Focus-Name $id 'src\app'; Key $id 0x20; $null = Settle $id
    }
    # R48 Unselect All with the focus in another folder: the selection in src\app goes (review 5)
    if (& $want 'R48') {
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Ensure-Expanded $id 'src'; Ensure-Expanded $id 'src\app'
        Focus-Name $id 'src\app\main.cpp'; Key $id $VK_INSERT; $null = Settle $id
        $s0 = Selected (Get-Tree $id)
        Focus-Name $id 'a.txt'
        Cmd $id 844 # CM_ACTIVEUNSELECTALL
        $null = Settle $id
        $t = Get-Tree $id
        Check 'R48' 'Unselect All with the focus in another folder clears the selection there' (V ($s0 -ceq 'src\app\main.cpp' -and (Selected $t) -eq '')) ("before {0}; after '{1}'" -f $s0, (Selected $t))
    }
    # R49 Ctrl+Home in a tree: the first file of the root, by rows (review 5)
    if (& $want 'R49') {
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Ensure-Expanded $id 'src'; Ensure-Expanded $id 'src\app'
        $t = Get-Tree $id
        $firstRootFile = @($t.Rows | Where-Object { -not $_.Dir -and $_.Name -notmatch '\\' })[0].Name
        Focus-Name $id 'src\app\main.cpp'
        SeamKey $id $VK_HOME 2
        $null = Settle $id
        $t = Get-Tree $id
        $okA = $firstRootFile -and (Focused $t) -ceq $firstRootFile
        $fa = "expected {0}; focus {1}" -f $firstRootFile, (Focused $t)
        # Ctrl+Shift+Home from the last file of src\app: the range runs to the first file of src\app
        # (one folder), never into the root (review 6)
        $t = Get-Tree $id
        $appFiles = @($t.Rows | Where-Object { -not $_.Dir -and $_.Name -match '^src\\app\\[^\\]+$' } | ForEach-Object { $_.Name })
        Focus-Name $id $appFiles[-1]
        [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 4, 0, 30000) # the Shift press
        SeamKey $id $VK_HOME 3
        $null = Settle $id
        $t = Get-Tree $id
        $want49 = ($appFiles -join ',')
        $okB = (Focused $t) -ceq $appFiles[0] -and (Selected $t) -ceq $want49
        Check 'R49' 'Ctrl+Home focuses the first file of the root; Ctrl+Shift+Home selects to the first file of the folder' (V ($okA -and $okB)) ("{0}; shift: focus {1} selected {2} (want {3})" -f $fa, (Focused $t), (Selected $t), $want49)
        Focus-Name $id $appFiles[0]; Cmd $id 844; $null = Settle $id
    }
    # R50 a folder below the root that does not exist: Change Directory and Find's Focus check the
    # path themselves (ChangeDir: reported, the panel stays); a direct disk path change (the directory
    # history Alt+F12, a plug-in's ChangePanelPathToDisk - seam 7) reports it, the root stays and its
    # nearest existing folder src is focused - no new root at src (FR-021, review 6)
    if (& $want 'R50') {
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Focus-Name $id 'a.txt'
        $null = Do-ChangeDir $id (P 'src\nonexist50')
        $s = Settle $id
        $t = Get-Tree $id
        $okA = $t.H['path'] -ceq $Root -and @($s.Messages).Count -ge 1
        $fa = "cd: root {0}; messages {1}" -f $t.H['path'], @($s.Messages).Count
        Focus-Name $id 'a.txt'
        [IO.File]::WriteAllText($FocusFile, ((P 'src\nonexist50') + '|x50.txt'), (New-Object Text.UTF8Encoding($false)))
        [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 6, 0, 30000)
        $s = Settle $id
        $t = Get-Tree $id
        $okB = $t.H['path'] -ceq $Root -and (Focused $t) -ceq 'a.txt' -and @($s.Messages).Count -ge 1
        $fb = "find: root {0}; focus {1}; messages {2}" -f $t.H['path'], (Focused $t), @($s.Messages).Count
        [IO.File]::WriteAllText($FocusFile, (P 'src\nonexist50'), (New-Object Text.UTF8Encoding($false)))
        [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 7, 0, 30000)
        $s = Settle $id
        $t = Get-Tree $id
        $msgs = @($s.Messages).Count
        $okC = $t.H['path'] -ceq $Root -and (Focused $t) -ceq 'src' -and $msgs -ge 1
        Check 'R50' 'a missing folder below the root: reported, the root stays (a direct change: src focused)' (V ($okA -and $okB -and $okC)) ("{0}; {1}; direct: root {2}; focus {3}; messages {4}: {5}" -f $fa, $fb, $t.H['path'], (Focused $t), $msgs, ((@($s.Messages) -join ' / ') -replace '\s+', ' '))
    }
    # R51 a tab switch keeps an expansion larger than the stored value's 32 KiB (review 7: the tab's
    # memory went through the registry cap - the deeper folders came back collapsed); Alt+Shift+Left
    # then collapses all of it (one pass, review 7)
    if (& $want 'R51') {
        $n51 = 900
        NewDir (P 'big51')
        for ($k = 0; $k -lt $n51; $k++) { $dd = P ('big51\folder_with_a_rather_long_name_{0:D4}' -f $k); NewDir $dd; WriteFile ($dd + '\f.txt') 'f' }
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Focus-Name $id 'big51'; SeamKey $id $VK_RIGHT ($M_ALT -bor $M_SHIFT); $null = Settle $id
        $t0 = Get-Tree $id
        $before = @($t0.Rows | Where-Object { $_.Name -like 'big51\*\f.txt' }).Count
        Tab-New $id
        Tab-From $id
        $t = Get-Tree $id
        $after = @($t.Rows | Where-Object { $_.Name -like 'big51\*\f.txt' }).Count
        Tab-Opened $id; Cmd $id $CM_LEFT_CLOSETAB; $null = Settle $id; Tab-From $id
        $t = Get-Tree $id
        $sw = [Diagnostics.Stopwatch]::StartNew()
        Focus-Name $id 'a.txt'; SeamKey $id $VK_LEFT ($M_ALT -bor $M_SHIFT); $null = Settle $id
        $ms = $sw.ElapsedMilliseconds
        $t2 = Get-Tree $id
        $nested = @($t2.Rows | Where-Object { $_.Name.Contains('\') }).Count
        $ok = $before -eq $n51 -and $after -eq $n51 -and $nested -eq 0
        Check 'R51' 'tab switch keeps an expansion over 32 KiB; Alt+Shift+Left collapses all' (V $ok) ("files shown before {0}, after the switch back {1} (of {2}); collapse-all with settling {3} ms, nested rows left {4}" -f $before, $after, $n51, $ms, $nested)
        Remove-Fixture-Dir (P 'big51')
        $null = Do-ChangeDir $id $Root; $null = Settle $id
    }
    # R52 twins of a case-sensitive folder (D and d): each keeps its own expansion (review 7: one
    # folded key - expanding D showed d expanded without its items, d's own items never came)
    if (& $want 'R52') {
        NewDir (P 'cs52')
        & fsutil.exe file setCaseSensitiveInfo (P 'cs52') enable | Out-Null
        NewDir (P 'cs52\D'); WriteFile (P 'cs52\D\x52.txt') 'x'
        NewDir (P 'cs52\d'); WriteFile (P 'cs52\d\y52.txt') 'y'
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Ensure-Expanded $id 'cs52'
        $t0 = Get-Tree $id
        $twins = (RowOf $t0 'cs52\D') -ge 0 -and (RowOf $t0 'cs52\d') -ge 0
        Focus-Name $id 'cs52\D'; Key $id $VK_RIGHT; $null = Settle $id
        $t1 = Get-Tree $id
        $dRow = $t1.Rows | Where-Object { $_.Name -ceq 'cs52\d' }
        $okA = (RowOf $t1 'cs52\D\x52.txt') -ge 0 -and $dRow -and -not $dRow.Exp
        Focus-Name $id 'cs52\d'; Key $id $VK_RIGHT; $null = Settle $id
        $t2 = Get-Tree $id
        $okB = (RowOf $t2 'cs52\d\y52.txt') -ge 0 -and (RowOf $t2 'cs52\D\x52.txt') -ge 0
        Focus-Name $id 'cs52\d'; Key $id $VK_LEFT; $null = Settle $id
        Cmd $id $CM_REFRESH; $null = Settle $id
        $t3 = Get-Tree $id
        $okC = (RowOf $t3 'cs52\D\x52.txt') -ge 0 -and (RowOf $t3 'cs52\d\y52.txt') -lt 0 -and (Dups $t3) -eq 0
        Check 'R52' 'case-sensitive twins D and d: each its own expansion' (V ($twins -and $okA -and $okB -and $okC)) ("twins {0}; D only: x {1} d expanded {2}; both: y {3}; d collapsed + refresh: x {4} y {5} dups {6}" -f $twins, (RowOf $t1 'cs52\D\x52.txt'), [bool]($dRow -and $dRow.Exp), (RowOf $t2 'cs52\d\y52.txt'), (RowOf $t3 'cs52\D\x52.txt'), (RowOf $t3 'cs52\d\y52.txt'), (Dups $t3))
        Remove-Fixture-Dir (P 'cs52')
        $null = Do-ChangeDir $id $Root; $null = Settle $id
    }
    # R53 Esc while a reveal reads a folder on the way (seam 9 stops the read as Esc in its wait
    # window does): the root stays, the folder reached is focused, no box (review 8: the classic
    # change re-rooted inside the folder the user had just stopped)
    if (& $want 'R53') {
        NewDir (P 'slow53'); NewDir (P 'slow53\deep53')
        for ($k = 0; $k -lt 300; $k++) { WriteFile (P ('slow53\f{0:D3}.txt' -f $k)) 'f' }
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Focus-Name $id 'a.txt'
        [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 9, 1, 30000)
        [IO.File]::WriteAllText($FocusFile, (P 'slow53\deep53'), (New-Object Text.UTF8Encoding($false)))
        [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 7, 0, 30000)
        $s = Settle $id
        [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 9, 0, 30000)
        $t = Get-Tree $id
        $inside = @($t.Rows | Where-Object { $_.Name -like 'slow53\*' }).Count
        $msgs = @($s.Messages).Count
        $ok = $t.H['path'] -ceq $Root -and (Focused $t) -ceq 'slow53' -and $inside -eq 0 -and $msgs -eq 0
        Check 'R53' 'Esc during a reveal: the root stays, the folder reached is focused, no box' (V $ok) ("root {0}; focus {1}; rows inside {2}; messages {3}: {4}" -f $t.H['path'], (Focused $t), $inside, $msgs, ((@($s.Messages) -join ' / ') -replace '\s+', ' '))
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Remove-Fixture-Dir (P 'slow53')
        $null = Do-ChangeDir $id $Root; $null = Settle $id
    }
    # R54 the root D of a case-sensitive folder and a path through its twin d: another folder - the
    # tree re-roots there instead of revealing D's own folder of that name (review 8)
    if (& $want 'R54') {
        NewDir (P 'cs54')
        & fsutil.exe file setCaseSensitiveInfo (P 'cs54') enable | Out-Null
        NewDir (P 'cs54\D'); NewDir (P 'cs54\D\foo'); WriteFile (P 'cs54\D\foo\big.txt') 'D'
        NewDir (P 'cs54\d'); NewDir (P 'cs54\d\foo'); WriteFile (P 'cs54\d\foo\small.txt') 'd'
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Ensure-Expanded $id 'cs54'
        Focus-Name $id 'cs54\D'; Cmd $id $CM_ACTIVE_TREESETROOT; $null = Settle $id
        $t0 = Get-Tree $id
        $okRoot = $t0.H['path'] -ceq (P 'cs54\D')
        [IO.File]::WriteAllText($FocusFile, (P 'cs54\d\foo'), (New-Object Text.UTF8Encoding($false)))
        [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 7, 0, 30000)
        $s = Settle $id
        $t = Get-Tree $id
        $ok = $okRoot -and $t.H['path'] -ceq (P 'cs54\d\foo') -and (RowOf $t 'small.txt') -ge 0 -and @($s.Messages).Count -eq 0
        Check 'R54' 'root D, path d\foo of its case-sensitive twin: re-rooted there, D\foo not revealed' (V $ok) ("root D set {0}; now root {1}; rows {2}; messages {3}" -f $okRoot, $t.H['path'], (Names $t), @($s.Messages).Count)
        # R55 the twins' remembered roots stay apart (review 9: the memory found D's record for d and
        # replaced it), and a missing folder below the twin goes the classic way (shortened to d, not
        # revealed or reported in D's tree)
        if (& $want 'R55') {
            Focus-Name $id 'small.txt'
            [IO.File]::WriteAllText($FocusFile, (P 'cs54\D'), (New-Object Text.UTF8Encoding($false)))
            [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 7, 0, 30000); $null = Settle $id
            Ensure-Expanded $id 'foo'
            [IO.File]::WriteAllText($FocusFile, (P 'cs54\d'), (New-Object Text.UTF8Encoding($false)))
            [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 7, 0, 30000); $null = Settle $id
            $t1 = Get-Tree $id
            $okA = $t1.H['path'] -ceq (P 'cs54\d') -and (RowOf $t1 'foo\small.txt') -lt 0 -and (RowOf $t1 'foo') -ge 0
            [IO.File]::WriteAllText($FocusFile, (P 'cs54\D'), (New-Object Text.UTF8Encoding($false)))
            [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 7, 0, 30000); $null = Settle $id
            $t2 = Get-Tree $id
            $okB = $t2.H['path'] -ceq (P 'cs54\D') -and (RowOf $t2 'foo\big.txt') -ge 0
            [IO.File]::WriteAllText($FocusFile, (P 'cs54\d\missing55\x'), (New-Object Text.UTF8Encoding($false)))
            [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 7, 0, 30000)
            $s3 = Settle $id
            $t3 = Get-Tree $id
            $okC = $t3.H['path'] -ceq (P 'cs54\d')
            Check 'R55' 'twins D and d: each its own remembered root; a missing folder below d shortens to d' (V ($okA -and $okB -and $okC)) ("d: root {0} small {1}; D again: big {2}; missing below d: root {3}, messages {4}" -f $t1.H['path'], (RowOf $t1 'foo\small.txt'), (RowOf $t2 'foo\big.txt'), $t3.H['path'], @($s3.Messages).Count)
        }
        # R58 a selection in one twin comes back on that twin after a tab switch (review 12: the
        # names were matched without case, so both twins matched and the first one drawn was kept)
        if (& $want 'R58') {
            WriteFile (P 'cs54\D\t58.txt') 'D'; WriteFile (P 'cs54\d\t58.txt') 'd'
            $null = Do-ChangeDir $id $Root; $null = Settle $id
            Ensure-Expanded $id 'cs54'; Ensure-Expanded $id 'cs54\D'; Ensure-Expanded $id 'cs54\d'
            $t0 = Get-Tree $id
            # the twin drawn second: a match of both would keep the first one
            $pick = if ((RowOf $t0 'cs54\D\t58.txt') -gt (RowOf $t0 'cs54\d\t58.txt')) { 'cs54\D\t58.txt' } else { 'cs54\d\t58.txt' }
            Focus-Name $id $pick; Key $id $VK_INSERT; $null = Settle $id
            $before = Selected (Get-Tree $id)
            Tab-New $id
            Tab-From $id
            $after = Selected (Get-Tree $id)
            Tab-Opened $id; Cmd $id $CM_LEFT_CLOSETAB; $null = Settle $id; Tab-From $id
            $ok = $before -ceq $pick -and $after -ceq $pick
            Check 'R58' 'a selection in one of twins D and d returns on that twin after a tab switch' (V $ok) ("picked {0}; before {1}; after {2}" -f $pick, $before, $after)
        }
        # R63 (review 14) a selected file gone while its tab is inactive: in a case-sensitive folder its
        # twin is not selected instead (round 13 took a name no row spells as renamed by case)
        if (& $want 'R63') {
            WriteFile (P 'cs54\M63.txt') 'M'; WriteFile (P 'cs54\m63.txt') 'm'
            $null = Do-ChangeDir $id $Root; $null = Settle $id
            Ensure-Expanded $id 'cs54'
            for ($k = 0; $k -lt 20 -and (RowOf (Get-Tree $id) 'cs54\m63.txt') -lt 0; $k++) { Start-Sleep -Milliseconds 500; $null = Settle $id }
            Focus-Name $id 'cs54\M63.txt'; Key $id $VK_INSERT; $null = Settle $id
            $before = Selected (Get-Tree $id)
            Tab-New $id
            [IO.File]::Delete($LP + (P 'cs54\M63.txt'))
            Tab-From $id
            $t63 = Get-Tree $id
            $after = Selected $t63
            Tab-Opened $id; Cmd $id $CM_LEFT_CLOSETAB; $null = Settle $id; Tab-From $id
            $ok = $before -ceq 'cs54\M63.txt' -and $after -eq '' -and (RowOf $t63 'cs54\m63.txt') -ge 0
            Check 'R63' 'a selected file gone in a case-sensitive folder: its twin is not selected' (V $ok) ("before {0}; after '{1}'; twin row {2}" -f $before, $after, (RowOf $t63 'cs54\m63.txt'))
        }
        # R64 (review 15) the same name in the twin FOLDER: D\a64.txt selected and gone, d (made not
        # case-sensitive) holds a64.txt - it is not selected (round 14 folded the whole relative name)
        if (& $want 'R64') {
            & fsutil.exe file setCaseSensitiveInfo (P 'cs54\d') disable | Out-Null
            WriteFile (P 'cs54\D\a64.txt') 'D'; WriteFile (P 'cs54\d\a64.txt') 'd'
            $null = Do-ChangeDir $id $Root; $null = Settle $id
            Ensure-Expanded $id 'cs54'; Ensure-Expanded $id 'cs54\D'; Ensure-Expanded $id 'cs54\d'
            for ($k = 0; $k -lt 20 -and (RowOf (Get-Tree $id) 'cs54\d\a64.txt') -lt 0; $k++) { Start-Sleep -Milliseconds 500; $null = Settle $id }
            Focus-Name $id 'cs54\D\a64.txt'; Key $id $VK_INSERT; $null = Settle $id
            $before = Selected (Get-Tree $id)
            Tab-New $id
            [IO.File]::Delete($LP + (P 'cs54\D\a64.txt'))
            Tab-From $id
            $t64 = Get-Tree $id
            $after = Selected $t64
            Tab-Opened $id; Cmd $id $CM_LEFT_CLOSETAB; $null = Settle $id; Tab-From $id
            $csInfo = (& fsutil.exe file queryCaseSensitiveInfo (P 'cs54\d')) -join ' '
            $ok = $before -ceq 'cs54\D\a64.txt' -and $after -eq '' -and (RowOf $t64 'cs54\d\a64.txt') -ge 0
            Check 'R64' 'a selected file gone: the same name in the twin folder is not selected' (V $ok) ("before {0}; after '{1}'; twin row {2}; d: {3}" -f $before, $after, (RowOf $t64 'cs54\d\a64.txt'), $csInfo)
        }
        # R68 (review 16) Save Selection + Load Selection in the case-sensitive folder cs54 below a root
        # that is not: s68.txt selects only itself, not its twin S68.txt (the root's rule was used)
        if (& $want 'R68') {
            WriteFile (P 'cs54\s68.txt') 's'; WriteFile (P 'cs54\S68.txt') 'S'
            $null = Do-ChangeDir $id $Root; $null = Settle $id
            Ensure-Expanded $id 'cs54'
            for ($k = 0; $k -lt 20 -and (RowOf (Get-Tree $id) 'cs54\S68.txt') -lt 0; $k++) { Start-Sleep -Milliseconds 500; $null = Settle $id }
            Focus-Name $id 'cs54\s68.txt'; Key $id $VK_INSERT; $null = Settle $id
            $saved = Selected (Get-Tree $id)
            Cmd $id $CM_STORESEL; $null = Settle $id
            Focus-Name $id 'cs54\s68.txt'; Key $id $VK_INSERT; $null = Settle $id
            $cleared = Selected (Get-Tree $id)
            Focus-Name $id 'cs54\s68.txt'
            $d68 = Run-Dlg $id $CM_RESTORESEL $null
            $after = Selected (Get-Tree $id)
            Key $id $VK_INSERT; $null = Settle $id
            $ok = $saved -ceq 'cs54\s68.txt' -and $cleared -eq '' -and $after -ceq 'cs54\s68.txt'
            Check 'R68' 'Load Selection in a case-sensitive folder below the root: the twin is not selected' (V $ok) ("saved '{0}'; cleared '{1}'; dialog {2}; after '{3}'" -f $saved, $cleared, $(if ($d68.Shown -eq '<no dialog>') { 'none' } else { 'shown' }), $after)
        }
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Remove-Fixture-Dir (P 'cs54')
        $null = Do-ChangeDir $id $Root; $null = Settle $id
    }
    # R35 a row wider than the panel: the Name column keeps its width - reached by scrolling, never
    # cut (FR-010; review 2: Smart Mode of the Tree template narrowed it)
    if (& $want 'R35') {
        $long = 'wide\' + ('n' * 230) + '.txt'
        # no Refresh command here: the probe sends commands with SendMessage from another process, and
        # Refresh ends the stop-refresh mode on purpose, so a refresh sent while the snooper's refresh
        # reads the folder (ReadDirectory's PeekMessage delivers sent messages) is read into the same
        # listing - every row twice. A key press is posted and cannot do that (fix-log, review round 2)
        $d0 = Dups (Get-Tree $id)
        NewDir (P 'wide'); WriteFile (P $long) 'w'
        for ($k = 0; $k -lt 12 -and (RowOf (Get-Tree $id) 'wide') -lt 0; $k++) { $null = Settle $id; Start-Sleep -Milliseconds 500 }
        $null = Settle $id; Start-Sleep -Milliseconds 1200; $null = Settle $id
        $d1 = Dups (Get-Tree $id); $d2 = $d1
        Ensure-Expanded $id 'wide'
        $t = Get-Tree $id
        $ok = (RowOf $t $long) -ge 0 -and [int]$t.H['nameW'] -gt [int]$t.H['boxW'] -and $t.H['narrowed'] -eq '0'
        Check 'R35' 'a long row: the Name column is not narrowed to the panel' (V $ok) ("row={0} nameW={1} boxW={2} narrowed={3} | rows twice: start {5}, new folder (snooper) {6}, refresh {7}, expanded {8} | rows {4}" -f (RowOf $t $long), $t.H['nameW'], $t.H['boxW'], $t.H['narrowed'], (Tail (Names $t) 200), $d0, $d1, $d2, (Dups $t))
        # R39 the window resized (smaller, then larger): still not narrowed (review 3: the layout's own
        # Smart Mode pass narrowed the tree on every WM_SIZE)
        if (& $want 'R39') {
            $main = Get-Main $id
            [void][Tp454]::ShowWindow($main, 9)
            [void][Tp454]::MoveWindow($main, 0, 0, 700, 500, $true); $null = Settle $id
            $s = Get-Tree $id
            [void][Tp454]::MoveWindow($main, 0, 0, 1500, 900, $true); $null = Settle $id
            $l = Get-Tree $id
            $ok = $s.H['narrowed'] -eq '0' -and $l.H['narrowed'] -eq '0' -and [int]$s.H['nameW'] -gt [int]$s.H['boxW'] -and [int]$l.H['nameW'] -gt [int]$l.H['boxW']
            Check 'R39' 'window resized: the Name column of the tree is never narrowed' (V $ok) ("small nameW={0} boxW={1} narrowed={2} | large nameW={3} boxW={4} narrowed={5}" -f $s.H['nameW'], $s.H['boxW'], $s.H['narrowed'], $l.H['nameW'], $l.H['boxW'], $l.H['narrowed'])
        }
    }
    # R75 (round 19/20) with *Remember expanded folders* on: a "Tree State" longer than the program writes
    # (40,000 characters - the portable edition expands $(PortableDir)) is read without a box (its root
    # kept, the invalid entry dropped); one over 1 MiB (a hand edit) is ignored without a box
    if (& $want 'R75') {
        Stop-Tc $id
        $oldRem = (Get-ItemProperty -Path ('Registry::' + $CfgKey) -ErrorAction SilentlyContinue).'Tree Remember Expansion'
        & reg.exe add "$CfgKey" /v 'Tree Remember Expansion' /t REG_DWORD /d 1 /f | Out-Null
        $res = @()
        foreach ($len in @(40000, 1100000)) {
            Set-ItemProperty -Path ('Registry::' + $LeftKey) -Name 'Tree State' -Value ('1|' + $Root + [char]0x1F + [char]0x1F + ('x' * $len))
            $id = Start-Tc $Root; $r = Serve $id 8; $t0 = Get-Tree $id
            $mem = if ($t0.RootLine -match 'memory=(\d+)') { [int]$matches[1] } else { -1 }
            $res += [pscustomobject]@{ Len = $len; Msgs = (Msgs $r); Mem = $mem }
            Stop-Tc $id
        }
        Remove-ItemProperty -Path ('Registry::' + $LeftKey) -Name 'Tree State' -ErrorAction SilentlyContinue
        if ($null -ne $oldRem) { & reg.exe add "$CfgKey" /v 'Tree Remember Expansion' /t REG_DWORD /d ([int]$oldRem) /f | Out-Null }
        else { & reg.exe delete "$CfgKey" /v 'Tree Remember Expansion' /f 2>$null | Out-Null }
        $id = Start-Tc $Root; $null = Settle $id
        $tt = Get-Tree $id; if ($tt.H['tree'] -ne '1') { Cmd $id $CM_TREE; $null = Settle $id }
        $ok = $res[0].Msgs -eq 'no window' -and $res[0].Mem -eq 1 -and $res[1].Msgs -eq 'no window' -and $res[1].Mem -eq 0
        Check 'R75' 'Remember on: a long Tree State is read, one over 1 MiB ignored - no box either way' (V $ok) (($res | ForEach-Object { "{0} chars: {1}, memory={2}" -f $_.Len, $_.Msgs, $_.Mem }) -join ' | ')
    }
    # R43 an over-long "Tree State" (40,000 characters, a hand edit) with *Remember expanded folders* off
    # is not taken at the start, without the "Error Loading Configuration" box; R42 with it off nothing
    # is remembered: browsing roots leaves the memory empty and the exit writes no "Tree State" (review 3;
    # round 20: a stored value is not read with the memory off at all)
    if ((& $want 'R42') -or (& $want 'R43')) {
        Stop-Tc $id
        $oldRem42 = (Get-ItemProperty -Path ('Registry::' + $CfgKey) -ErrorAction SilentlyContinue).'Tree Remember Expansion'
        & reg.exe add "$CfgKey" /v 'Tree Remember Expansion' /t REG_DWORD /d 0 /f | Out-Null
        $big = '1|' + $Root + [char]0x1F + ('x' * 40000)
        Set-ItemProperty -Path ('Registry::' + $LeftKey) -Name 'Tree State' -Value $big
        $tcUp = $true
        try { $id = Start-Tc $Root } catch { $tcUp = $false; Out ('start: ' + $_.Exception.Message) }
        $r = $null; if ($tcUp) { $r = Serve $id 8 }
        $t0 = $null; if ($tcUp) { $t0 = Get-Tree $id }
        $msgs = if ($r) { Msgs $r } else { '<not started>' }
        $mem0 = if ($t0 -and $t0.RootLine -match 'memory=(\d+)') { [int]$matches[1] } else { -1 }
        Check 'R43' 'over-long Tree State: no box at the start, nothing remembered from it' (V ($tcUp -and $msgs -eq 'no window' -and $mem0 -eq 0)) ("windows: {0} | {1} | {2}" -f $msgs, $(if ($t0) { $t0.Head } else { '' }), $(if ($t0) { $t0.RootLine } else { '' }))
        if ($tcUp) {
            if ($t0.H['tree'] -ne '1') { Cmd $id $CM_TREE; $null = Settle $id }
            Ensure-Expanded $id 'src'
            Focus-Name $id 'src'; Cmd $id $CM_ACTIVE_TREESETROOT; $null = Settle $id; Start-Sleep -Milliseconds 500
            Ensure-Expanded $id 'app'
            $null = Do-ChangeDir $id $Root; $null = Settle $id
            $t = Get-Tree $id
            $mem = if ($t.RootLine -match 'memory=(\d+)') { [int]$matches[1] } else { -1 }
            Stop-Tc $id
            $ts = (Get-ItemProperty -Path ('Registry::' + $LeftKey) -Name 'Tree State' -ErrorAction SilentlyContinue).'Tree State'
            $ok = $t.H['path'] -ceq $Root -and $mem -eq 0 -and $null -eq $ts
            Check 'R42' 'Remember off: browsing roots keeps no memory, the exit stores no Tree State' (V $ok) ("memory={0} | Tree State {1} | {2} | {3}" -f $mem, (Tail $ts 60), $t.Head, $t.RootLine)
            # R56 (Remember still off) the root spelled otherwise - the same folder: the expansion stays
            # (review 9: an exact comparison made it a new root and dropped it)
            if (& $want 'R56') {
                $id = Start-Tc $Root; $null = Settle $id
                $t0 = Get-Tree $id
                if ($t0.H['tree'] -ne '1') { Cmd $id $CM_TREE; $null = Settle $id }
                Ensure-Expanded $id 'src'
                $other = $Base + '\ROOT'
                [IO.File]::WriteAllText($FocusFile, $other, (New-Object Text.UTF8Encoding($false)))
                [void][Drv098f]::Send((Panel-Win $id), $ProbeMsg, 7, 0, 30000)
                $s = Settle $id
                $t = Get-Tree $id
                $ok = (RowOf $t 'src\app') -ge 0 -and @($s.Messages).Count -eq 0
                Check 'R56' 'Remember off: the root spelled in another case keeps its expansion' (V $ok) ("root {0}; src\app row {1}; rows {2}" -f $t.H['path'], (RowOf $t 'src\app'), (Tail (Names $t) 120))
                Stop-Tc $id
            }
        }
        # round 20: the rows after this one run with the user's setting again, in a running program (they
        # ran with the memory off, and a run of selected rows found the program stopped)
        if (Get-Process -Id $id -ErrorAction SilentlyContinue) { Stop-Tc $id }
        if ($null -ne $oldRem42) { & reg.exe add "$CfgKey" /v 'Tree Remember Expansion' /t REG_DWORD /d ([int]$oldRem42) /f | Out-Null }
        else { & reg.exe delete "$CfgKey" /v 'Tree Remember Expansion' /f 2>$null | Out-Null }
        $id = Start-Tc $Root; $null = Settle $id
        $tt = Get-Tree $id; if ($tt.H['tree'] -ne '1') { Cmd $id $CM_TREE; $null = Settle $id }
    }
    # R65/R66 (review 15) the in-place rename (Shift+F6) of a nested row: R66 Full Row Select off, the
    # indentation 12 characters, a row 14 levels deep (its name right of the panel's edge) - the panel
    # scrolls sideways and the editor is visible and wide; R65 Full Row Select on - the editor opens
    # over the row's own name, after its indentation (it opened where top-level names start)
    if ((& $want 'R65') -or (& $want 'R66')) {
        $deep = (1..14 | ForEach-Object { 'n' + $_ }) -join '\'
        NewDir (P 'deep65'); $acc = 'deep65'
        foreach ($c in $deep.Split('\')) { $acc = $acc + '\' + $c; NewDir (P $acc) }
        WriteFile (P ($acc + '\leaf66.txt')) 'x'; WriteFile (P 'deep65\n1\mid65.txt') 'x'
        $leaf = $acc + '\leaf66.txt'
        $cfgProps = Get-ItemProperty -Path ('Registry::' + $CfgKey) -ErrorAction SilentlyContinue
        $oldFrs = $cfgProps.'Full Row Select'; $oldInd = $cfgProps.'Tree Indent Chars'
        function Ren-Rect([int]$Id) {
            $l = Get-LeftList $Id
            $e = @([Drv098f]::Kids($l) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
            if (-not $e) { return $null }
            $er = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($e, [ref]$er)
            $lr = New-Object Drv098f+RECT; [void][Drv098f]::GetClientRect($l, [ref]$lr)
            $pt = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($l, [ref]$pt)
            return [pscustomobject]@{ E = $e; L = $er.Left - $pt.Left; R = $er.Right - $pt.Left; W = $lr.Right; Text = [Drv098f]::GetText($e, 5000) }
        }
        foreach ($frs in 0, 1) {
            $case = if ($frs) { 'R65' } else { 'R66' }
            if (-not (& $want $case)) { continue }
            Stop-Tc $id
            & reg.exe add "$CfgKey" /v 'Full Row Select' /t REG_DWORD /d $frs /f | Out-Null
            & reg.exe add "$CfgKey" /v 'Tree Indent Chars' /t REG_DWORD /d 12 /f | Out-Null
            $id = Start-Tc $Root; $null = Settle $id
            $t0 = Get-Tree $id
            if ($t0.H['tree'] -ne '1') { Cmd $id $CM_TREE; $null = Settle $id }
            Focus-Name $id 'deep65'; SeamKey $id $VK_RIGHT ($M_ALT -bor $M_SHIFT); $null = Settle $id
            $t = Get-Tree $id
            $ind = [int]$t.H['indent']
            $target = if ($frs) { 'deep65\n1\mid65.txt' } else { $leaf }
            $depth = $target.Split('\').Count - 1
            Focus-Name $id $target
            Post-Cmd (Get-Main $id) $CM_QUICKRENAMEINPLACE
            [void](Serve $id 5)
            $r = Ren-Rect $id
            $ts = Get-Tree $id
            if ($r) { [void][Drv098f]::Send($r.E, 0x0102, 27, 1, 30000); Start-Sleep -Milliseconds 400 }
            $own = [IO.Path]::GetFileName($target)
            if (-not $r) { $facts = 'no editor' } else { $facts = ("editor {0}..{1} of {2}, text '{3}'; indent {4} depth {5}; boxW {6} nameW {7} itemW {8} xoff {9}" -f $r.L, $r.R, $r.W, $r.Text, $ind, $depth, $ts.H['boxW'], $ts.H['nameW'], $ts.H['itemW'], $ts.H['xoff']) }
            if ($frs) {
                $ok = $r -and $r.Text -ceq $own -and $r.L -ge ($depth * $ind)
                Check 'R65' 'Full Row Select: the rename editor of a nested row opens after its indentation' (V $ok) $facts
            }
            else {
                $ok = $r -and $r.Text -ceq $own -and ($depth * $ind) -gt [int]$ts.H['boxW'] -and $r.L -ge 0 -and $r.R -le $r.W + 4 -and ($r.R - $r.L) -ge 40 -and [int]$ts.H['xoff'] -gt 0
                Check 'R66' 'a deep row whose name is right of the panel: the rename editor is in view and wide' (V $ok) $facts
            }
        }
        Stop-Tc $id
        foreach ($v in @(@('Full Row Select', $oldFrs), @('Tree Indent Chars', $oldInd))) {
            if ($null -ne $v[1]) { & reg.exe add "$CfgKey" /v $v[0] /t REG_DWORD /d ([int]$v[1]) /f | Out-Null }
            else { & reg.exe delete "$CfgKey" /v $v[0] /f 2>$null | Out-Null }
        }
        $id = Start-Tc $Root; $null = Settle $id
        Remove-Fixture-Dir (P 'deep65')
    }
    # R73 (review 19) a share that cannot say whether it tells names apart by case (\\localhost\C$, the
    # loopback admin share): "cd" to a folder of the tree spelled in another case reveals it - both
    # spellings open the same folder - and does not re-root there
    if (& $want 'R73') {
        $unc = '\\localhost\C$' + $Root.Substring(2)
        if (-not (Test-Path -LiteralPath ($unc + '\src'))) { Check 'R73' 'share: cd in another case reveals the folder' 'NOT DRIVEN' 'the loopback admin share cannot be opened' }
        else {
            NewDir (P 'Share73'); NewDir (P 'Share73\Inner'); WriteFile (P 'Share73\Inner\s73.txt') 's'
            $null = Do-ChangeDir $id $unc; $null = Settle $id
            $t0 = Get-Tree $id
            $null = Do-ChangeDir $id ($unc + '\share73\inner'); $null = Settle $id; Start-Sleep -Milliseconds 500
            $t1 = Get-Tree $id
            $ok = $t0.H['path'] -ieq $unc -and $t1.H['path'] -ieq $unc -and (Focused $t1) -ceq 'Share73\Inner' -and (RowOf $t1 'Share73\Inner') -ge 0
            Check 'R73' 'share: cd in another case reveals the folder, the root stays' (V $ok) ("root {0}; after cd: root {1} focus {2}" -f $t0.H['path'], $t1.H['path'], (Focused $t1))
            $null = Do-ChangeDir $id $Root; $null = Settle $id
            Remove-Fixture-Dir (P 'Share73')
        }
    }
    # R72 (review 18) "cd D\foo" in a case-sensitive folder whose D is hidden (hidden files hidden) and
    # whose twin d is shown: the tree does not reveal d\foo by a match without case - the classic change
    # shows the real D\foo (as the help says for a folder the tree does not show)
    if (& $want 'R72') {
        NewDir (P 'cs72')
        & fsutil.exe file setCaseSensitiveInfo (P 'cs72') enable | Out-Null
        NewDir (P 'cs72\D'); NewDir (P 'cs72\D\foo'); WriteFile (P 'cs72\D\foo\big.txt') 'D'
        NewDir (P 'cs72\d'); NewDir (P 'cs72\d\foo'); WriteFile (P 'cs72\d\foo\small.txt') 'd'
        [IO.File]::SetAttributes($LP + (P 'cs72\D'), [IO.FileAttributes]::Directory -bor [IO.FileAttributes]::Hidden)
        $oldHide = (Get-ItemProperty -Path ('Registry::' + $CfgKey) -ErrorAction SilentlyContinue).'Hide Hidden and System Files and Directories'
        Stop-Tc $id
        & reg.exe add "$CfgKey" /v 'Hide Hidden and System Files and Directories' /t REG_DWORD /d 1 /f | Out-Null
        $id = Start-Tc $Root; $null = Settle $id
        $t0 = Get-Tree $id
        if ($t0.H['tree'] -ne '1') { Cmd $id $CM_TREE; $null = Settle $id }
        Ensure-Expanded $id 'cs72'
        $t1 = Get-Tree $id
        $s = Do-ChangeDir $id (P 'cs72\D\foo'); $null = Settle $id
        $t2 = Get-Tree $id
        $ok = (RowOf $t1 'cs72\d') -ge 0 -and (RowOf $t1 'cs72\D') -lt 0 -and $t2.H['path'] -ceq (P 'cs72\D\foo') -and (RowOf $t2 'big.txt') -ge 0
        Check 'R72' 'cd to a hidden folder whose case twin is shown: the real folder, not the twin' (V $ok) ("shown d {0} D {1}; after cd: root {2}; rows {3}" -f (RowOf $t1 'cs72\d'), (RowOf $t1 'cs72\D'), $t2.H['path'], (Tail (Names $t2) 80))
        Stop-Tc $id
        if ($null -ne $oldHide) { & reg.exe add "$CfgKey" /v 'Hide Hidden and System Files and Directories' /t REG_DWORD /d ([int]$oldHide) /f | Out-Null }
        else { & reg.exe delete "$CfgKey" /v 'Hide Hidden and System Files and Directories' /f 2>$null | Out-Null }
        $id = Start-Tc $Root; $null = Settle $id
        $t3 = Get-Tree $id
        if ($t3.H['tree'] -ne '1') { Cmd $id $CM_TREE; $null = Settle $id }
        Remove-Fixture-Dir (P 'cs72')
    }
    # R67 (review 16) the classic Detailed view: Shift+F6 on a short name opens the editor on its label,
    # not at the panel's right edge (round 15's minimum width pinned every short name's editor there)
    if (& $want 'R67') {
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        Cmd $id $CM_DETAILED; $null = Settle $id
        $l67 = Get-LeftList $id
        Focus-Name $id 'a.txt'
        Post-Cmd (Get-Main $id) $CM_QUICKRENAMEINPLACE
        [void](Serve $id 5)
        $e = @([Drv098f]::Kids($l67) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
        $facts = 'no editor'; $ok = $false
        if ($e) {
            $er = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($e, [ref]$er)
            $lw = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($l67, [ref]$lw)
            $lc = New-Object Drv098f+RECT; [void][Drv098f]::GetClientRect($l67, [ref]$lc)
            $txt = [Drv098f]::GetText($e, 5000)
            $facts = "editor {0}..{1} of {2}, text '{3}'" -f ($er.Left - $lw.Left), ($er.Right - $lw.Left), $lc.Right, $txt
            $ok = $txt -ceq 'a.txt' -and ($er.Left - $lw.Left) -lt 60 -and ($er.Right - $er.Left) -lt ($lc.Right / 2)
            [void][Drv098f]::Send($e, 0x0102, 27, 1, 30000); Start-Sleep -Milliseconds 400
        }
        $t67 = Get-Tree $id
        Check 'R67' 'Detailed: the rename editor of a short name stays on its label' (V $ok) ("{0}; tree={1}" -f $facts, $t67.H['tree'])
        Cmd $id $CM_TREE; $null = Settle $id
    }
    # R70 (review 17, measured) the cost of one expand and one collapse in a large tree: 40 folders of
    # 1,000 files expanded (about 40,000 rows), then a folder of 20 items expanded and collapsed by the
    # keys - each must take under 2 s on the Debug build (SC-001's 2 s for a whole 10,000-item read)
    if (& $want 'R70') {
        $null = Do-ChangeDir $id $Root; $null = Settle $id
        NewDir (P 'big70')
        foreach ($k in 1..40) { $d = P ("big70\d{0:D2}" -f $k); NewDir $d; foreach ($j in 1..1000) { [IO.File]::WriteAllBytes($LP + $d + ("\f{0:D4}.txt" -f $j), [byte[]]@()) } }
        NewDir (P 'big70\last'); foreach ($j in 1..20) { WriteFile (P ("big70\last\s{0:D2}.txt" -f $j)) 'x' }
        Post-Cmd (Get-Main $id) $CM_REFRESH; $null = Settle $id
        for ($k = 0; $k -lt 20 -and (RowOf (Get-Tree $id) 'big70') -lt 0; $k++) { Start-Sleep -Milliseconds 500; $null = Settle $id }
        Ensure-Expanded $id 'big70'
        foreach ($k in 1..40) { Ensure-Expanded $id ("big70\d{0:D2}" -f $k) }
        $t0 = Get-Tree $id
        Focus-Name $id 'big70\last'
        $sw = [Diagnostics.Stopwatch]::StartNew(); Key $id $VK_RIGHT; $expMs = $sw.ElapsedMilliseconds
        $t1 = Get-Tree $id
        Focus-Name $id 'big70\last'
        $sw = [Diagnostics.Stopwatch]::StartNew(); Key $id $VK_LEFT; $colMs = $sw.ElapsedMilliseconds
        $t2 = Get-Tree $id
        $ok = $t0.Rows.Count -ge 40000 -and (RowOf $t1 'big70\last\s01.txt') -ge 0 -and (RowOf $t2 'big70\last\s01.txt') -lt 0 -and $expMs -lt 2000 -and $colMs -lt 2000
        Check 'R70' 'a large tree (40,000 rows): one expand and one collapse take under 2 s' (V $ok) ("rows {0}; expand {1} ms; collapse {2} ms" -f $t0.Rows.Count, $expMs, $colMs)
        Focus-Name $id 'big70'; Key $id $VK_LEFT; $null = Settle $id
        Remove-Fixture-Dir (P 'big70')
        Post-Cmd (Get-Main $id) $CM_REFRESH; $null = Settle $id
    }
    # R59 Alt+Shift+Right stops at the expansion limit (SC-006; review 12: no row reached it): the
    # limit 100, three folders of 60 files - the folder in which the limit is reached is read whole,
    # the notice gives the rows added, the third folder is not read
    if (& $want 'R59') {
        Stop-Tc $id
        & reg.exe add "$CfgKey" /v 'Tree Expand Limit' /t REG_DWORD /d 100 /f | Out-Null
        NewDir (P 'big59')
        foreach ($k in 1..3) { NewDir (P "big59\f$k"); foreach ($j in 1..60) { WriteFile (P ("big59\f{0}\n{1:D3}.txt" -f $k, $j)) 'x' } }
        $id = Start-Tc $Root; $null = Settle $id
        $t0 = Get-Tree $id
        if ($t0.H['tree'] -ne '1') { Cmd $id $CM_TREE; $null = Settle $id }
        Focus-Name $id 'big59'
        # posted: the notice is a modal box the probe has to answer
        [void][Drv098f]::PostMessageW((Panel-Win $id), $ProbeMsg, [IntPtr]1, [IntPtr]($VK_RIGHT -bor (($M_ALT -bor $M_SHIFT) -shl 16)))
        $s = Serve $id 20
        $t = Get-Tree $id
        $cnt59 = @($t.Rows | Where-Object { $_.Name.StartsWith('big59\') }).Count
        $msg = Msgs $s
        $n = if ($msg -match 'stopped after (\d+)') { [int]$matches[1] } else { -1 }
        $ok = $n -eq $cnt59 -and $cnt59 -ge 100 -and $cnt59 -lt 183
        Check 'R59' 'Alt+Shift+Right stops at the limit: a folder whole, the notice counts the rows added' (V $ok) ("rows below big59 {0} (of 183), notice {1}" -f $cnt59, (Tail $msg 120))
        Stop-Tc $id
        Remove-Fixture-Dir (P 'big59')
    }
    # R76 (the maintainer's report 2026-12-06) a collapsed folder with nothing the tree would show has no
    # expander from the start, never opened: empty76 (empty), only76 (only a folder that is empty - it
    # holds a row, so it HAS one), full76 (a file - negative control: it has one); a file created in
    # empty76 brings its expander back with the refresh the change starts
    if (& $want 'R76') {
        Stop-Tc $id
        NewDir (P 'e76'); NewDir (P 'e76\empty76'); NewDir (P 'e76\only76'); NewDir (P 'e76\only76\inner'); NewDir (P 'e76\full76')
        WriteFile (P 'e76\full76\a.txt') 'x'
        $id = Start-Tc $Root; $null = Settle $id
        $t0 = Get-Tree $id
        if ($t0.H['tree'] -ne '1') { Cmd $id $CM_TREE; $null = Settle $id }
        Focus-Name $id 'e76'; Key $id $VK_RIGHT; $null = Settle $id
        $t = Get-Tree $id
        $row = { param($tt, $n) $tt.Rows | Where-Object { $_.Name -ceq $n } }
        $em = & $row $t 'e76\empty76'; $on = & $row $t 'e76\only76'; $fu = & $row $t 'e76\full76'
        $before = "empty noexp={0} exp={1}; only noexp={2}; full noexp={3}" -f $em.NoExp, $em.Exp, $on.NoExp, $fu.NoExp
        WriteFile (P 'e76\empty76\new.txt') 'x'
        $null = Serve $id 6; Start-Sleep -Milliseconds 1500; $null = Settle $id
        $t2 = Get-Tree $id; $em2 = & $row $t2 'e76\empty76'
        $ok = $em -and $em.NoExp -and -not $em.Exp -and $on -and -not $on.NoExp -and $fu -and -not $fu.NoExp -and $em2 -and -not $em2.NoExp
        Check 'R76' 'an empty folder has no expander before it is opened; a file created in it brings it back' (V $ok) ("{0} | after a file in empty76: noexp={1}" -f $before, $em2.NoExp)
        Stop-Tc $id
        # R77 (review 26) the same with nothing expanded - the tree opened at e76 itself (Alt+1 on a
        # folder): empty76b (empty) has none, full76 keeps one; hid76 holds only a hidden file - the
        # hidden-files switch (Ctrl+H) flips its expander both ways (an answer of other rules is dropped)
        NewDir (P 'e76\empty76b'); NewDir (P 'e76\hid76')
        WriteFile (P 'e76\hid76\h.txt') 'x'
        [IO.File]::SetAttributes($LP + (P 'e76\hid76\h.txt'), [IO.FileAttributes]::Hidden)
        $id = Start-Tc (P 'e76'); $null = Settle $id
        $t0 = Get-Tree $id
        if ($t0.H['tree'] -ne '1') { Cmd $id $CM_TREE; $null = Settle $id }
        $ta = Get-Tree $id
        $eb = & $row $ta 'empty76b'; $fa = & $row $ta 'full76'; $ha = & $row $ta 'hid76'
        Cmd $id 853; $null = Settle $id # CM_TOGGLEHIDDENFILES
        $tb = Get-Tree $id; $hb = & $row $tb 'hid76'; $ebb = & $row $tb 'empty76b'
        Cmd $id 853; $null = Settle $id # back
        $tc = Get-Tree $id; $hc = & $row $tc 'hid76'
        $nested = @($ta.Rows | Where-Object { $_.Name.Contains('\') }).Count
        $ok77 = $eb -and $eb.NoExp -and $fa -and -not $fa.NoExp -and $ha -and $hb -and $hc -and ($ha.NoExp -ne $hb.NoExp) -and ($hc.NoExp -eq $ha.NoExp) -and $ebb -and $ebb.NoExp -and $nested -eq 0
        Check 'R77' 'nothing expanded: an empty folder has no expander; Ctrl+H flips that of a folder with only a hidden file' (V $ok77) ("nested={0}; empty76b noexp={1}; full76 noexp={2}; hid76 noexp {3} -> {4} -> {5}" -f $nested, $eb.NoExp, $fa.NoExp, $ha.NoExp, $hb.NoExp, $hc.NoExp)
        Stop-Tc $id
        # R78 (review 27) the default configuration: no exclusion masks, nothing remembered - Alt+1 from
        # Detailed switches without a refresh; the empty folder has no expander right after the switch
        $oldMasks = (Get-ItemProperty -Path ('Registry::' + $CfgKey) -ErrorAction SilentlyContinue).'Tree Exclude Masks'
        & reg.exe delete "$CfgKey" /v 'Tree Exclude Masks' /f 2>$null | Out-Null
        $id = Start-Tc (P 'e76'); $null = Settle $id
        $t0 = Get-Tree $id
        if ($t0.H['tree'] -eq '1') { Cmd $id $CM_DETAILED; $null = Settle $id }
        $td = Get-Tree $id
        Cmd $id $CM_TREE; $null = Serve $id 2
        $tt = Get-Tree $id
        $e8 = & $row $tt 'empty76b'; $f8 = & $row $tt 'full76'
        $ok78 = $td.H['tree'] -ne '1' -and $tt.H['tree'] -eq '1' -and $e8 -and $e8.NoExp -and $f8 -and -not $f8.NoExp
        Check 'R78' 'no masks, nothing remembered: Alt+1 from Detailed - the empty folder has no expander at once' (V $ok78) ("tree before {0} after {1}; empty76b noexp={2}; full76 noexp={3}" -f $td.H['tree'], $tt.H['tree'], $e8.NoExp, $f8.NoExp)
        # R79 (review 28) nothing expanded: a file created in the empty folder by another program brings
        # its expander back (only a subtree watch sees it - a watch of the root alone does not, measured)
        WriteFile (P 'e76\empty76b\new.txt') 'x'
        $null = Serve $id 6; Start-Sleep -Milliseconds 2500; $null = Settle $id
        $t9 = Get-Tree $id; $e9 = & $row $t9 'empty76b'
        $nested9 = @($t9.Rows | Where-Object { $_.Name.Contains('\') }).Count
        # review 29: by looking at the "empty" folders again, not by a watch of the whole subtree (a tree
        # with nothing expanded keeps the watch of the root alone: no refresh storm on a busy C:\)
        $ok79 = $ok78 -and $e9 -and -not $e9.NoExp -and $nested9 -eq 0 -and $tt.H['snoopRec'] -eq '0' -and $t9.H['snoopRec'] -eq '0'
        Check 'R79' 'nothing expanded: a file created in an empty folder brings its expander back (the root watched alone)' (V $ok79) ("before noexp={0}; after noexp={1}; nested={2}; snoopRec {3} -> {4}" -f $e8.NoExp, $e9.NoExp, $nested9, $tt.H['snoopRec'], $t9.H['snoopRec'])
        # R80 (review 30) full76 (a file: an expander) is deleted and created again empty under the same
        # name: the new folder is looked into anew - no expander (the old "has items" answer is forgotten
        # when the row leaves the listing)
        Remove-Fixture-Dir (P 'e76\full76')
        $null = Serve $id 6; Start-Sleep -Milliseconds 1500; $null = Settle $id
        $tgone = Get-Tree $id; $gone = -not (& $row $tgone 'full76')
        NewDir (P 'e76\full76')
        $null = Serve $id 6; Start-Sleep -Milliseconds 1500; $null = Settle $id
        $t80 = Get-Tree $id; $f80 = & $row $t80 'full76'
        $ok80 = $f8 -and -not $f8.NoExp -and $gone -and $f80 -and $f80.NoExp
        Check 'R80' 'a folder with items deleted and created again empty: no expander' (V $ok80) ("before noexp={0}; row gone {1}; again noexp={2}" -f $f8.NoExp, $gone, $(if ($f80) { $f80.NoExp } else { 'missing' }))
        Stop-Tc $id
        if ($null -ne $oldMasks) { & reg.exe add "$CfgKey" /v 'Tree Exclude Masks' /t REG_SZ /d $oldMasks /f | Out-Null }
        Remove-Fixture-Dir (P 'e76')
    }
    Stop-Tc $id
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    # nothing here may throw before the registry is restored
    foreach ($p in @($Started)) { try { if ($p -is [int] -and $p -gt 0 -and (Test-Alive $p)) { Stop-Process -Id $p -Force } } catch { } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    Remove-Fixture
    $pass = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $fail = @($script:Rows | Where-Object { $_.Verdict -ne 'PASS' }).Count
    Out ("SUMMARY: {0} PASS, {1} not PASS; registry restored+identical: {2}" -f $pass, $fail, $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
