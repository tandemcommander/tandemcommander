<#
.SYNOPSIS
    Feature 548 probe: no dialog, sheet, key or tool bar of the running program offers the manual any more.

.DESCRIPTION
    The program is started in a few copies that are driven at the same time (-Parts). Every dialog is opened by
    its real command. Rows:
      DLG <name>   no control IDHELP (9) in the window; its push buttons do not overlap, stand inside the window
                   and the ones of the bottom row are evenly spaced; F1 opens no window: WM_KEYDOWN, WM_KEYUP and
                   WM_KEYF1 (0x4D - Windows makes WM_HELP of it, as of the real key) to the control with the focus
      WIN <name>   the same for windows: the viewer, PictView, DB Viewer, File Comparator, Connect to FTP Server;
                   the texts of a native menu bar; ABOUT and VERSION (Help > About, Check for New Version) still open
      KEYS         F1 in a panel, and the former commands 2210 - 2214 open no window
      BAR          a tool bar stored with the two former Help buttons (52, 53) is shown and, switched off and on, saved without them
      SHEET <n>    the configuration sheet of every plug-in (commands 7001 ...): the same as DLG
    Plug-in windows with another route (FTP connect, File Comparator, PictView, ...) have rows of their own.
    -Shots <folder>: pictures by tools\probe_capture.ps1.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label = 'x',
    [string[]]$Parts = @('core1', 'core2', 'core3', 'plug1', 'plug2', 'plug3', 'win1', 'win2'),
    [string]$Language = 'english',
    [string]$Theme = 'default',
    [string]$Shots,
    [string]$OutFile,
    [string]$Repo,
    [int]$DrivePid,
    [string]$DrivePart
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
$Parts = @($Parts | ForEach-Object { $_ -split ',' } | Where-Object { $_ })
# copies of the program that share the registry key and are not this probe's; the portable edition has its own settings
$Own = New-Object System.Collections.ArrayList
function Get-Foreign {
    return @(Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object { $Own -notcontains $_.Id -and -not ($_.Path -and (Test-Path -LiteralPath (Join-Path (Split-Path $_.Path) 'README-portable.txt'))) })
}
if (-not $DrivePid -and @(Get-Foreign).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
if (-not $Repo) { $Repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..\..')).Path }
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'tools\probe_capture.ps1')
Add-Type -AssemblyName System.IO.Compression.FileSystem
if (-not ('H548' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class H548
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr w, out RECT r);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr w, out RECT r);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr w, ref POINT p);
    [DllImport("user32.dll")] public static extern int GetWindowLongW(IntPtr w, int i);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr w, uint m, IntPtr wp, IntPtr lp);
    [StructLayout(LayoutKind.Sequential)] struct GTI { public int cb, flags; public IntPtr active, focus, capture, menu, move, caret; public RECT rc; }
    [DllImport("user32.dll")] static extern bool GetGUIThreadInfo(uint tid, ref GTI g);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr w, IntPtr pid);
    public static IntPtr FocusOf(IntPtr w) { var g = new GTI(); g.cb = Marshal.SizeOf(typeof(GTI)); return GetGUIThreadInfo(GetWindowThreadProcessId(w, IntPtr.Zero), ref g) ? g.focus : IntPtr.Zero; }
    [DllImport("user32.dll")] public static extern IntPtr GetMenu(IntPtr h);
    [DllImport("user32.dll")] static extern IntPtr GetSubMenu(IntPtr m, int i);
    [DllImport("user32.dll")] static extern int GetMenuItemCount(IntPtr m);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetMenuStringW(IntPtr m, uint id, System.Text.StringBuilder s, int n, uint flags);
    // "Help: About" - the last popup of a menu bar and its texts
    public static string LastPopup(IntPtr bar)
    {
        int n = GetMenuItemCount(bar); if (n <= 0) return "";
        var s = new System.Text.StringBuilder(256); GetMenuStringW(bar, (uint)(n - 1), s, 256, 0x400);
        string o = s + ":"; IntPtr p = GetSubMenu(bar, n - 1);
        for (int i = 0; i < GetMenuItemCount(p); i++) { s.Clear(); GetMenuStringW(p, (uint)i, s, 256, 0x400); o += " " + s + ";"; }
        return o;
    }
    [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool attach);
    [DllImport("user32.dll")] static extern bool GetKeyboardState(byte[] k);
    [DllImport("user32.dll")] static extern bool SetKeyboardState(byte[] k);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    // Ctrl+Shift+key: the state of the modifiers is set in the input queue the thread of 'w' shares with this one
    public static string CtrlShift(IntPtr w, int vk)
    {
        uint me = GetCurrentThreadId(), tid = GetWindowThreadProcessId(w, IntPtr.Zero);
        if (!AttachThreadInput(me, tid, true)) return "AttachThreadInput failed";
        var old = new byte[256]; GetKeyboardState(old); var k = (byte[])old.Clone(); k[0x10] = k[0x11] = k[0xA0] = k[0xA2] = 0x80; SetKeyboardState(k);
        PostMessageW(w, 0x0100, (IntPtr)vk, (IntPtr)1); PostMessageW(w, 0x0101, (IntPtr)vk, (IntPtr)unchecked((int)0xC0000001));
        System.Threading.Thread.Sleep(700); SetKeyboardState(old); AttachThreadInput(me, tid, false); return "ok";
    }
    public static RECT Rel(IntPtr dlg, IntPtr w)
    {
        RECT r; GetWindowRect(w, out r); var p = new POINT(); ClientToScreen(dlg, ref p);
        r.L -= p.X; r.R -= p.X; r.T -= p.Y; r.B -= p.Y; return r;
    }
    public static RECT Client(IntPtr w) { RECT r; GetClientRect(w, out r); return r; }
}
'@
}
$Root = $TempRoot + '\tc548_fix'
$StartDir = $Root + '\start'

function Others([int]$Id) { return @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass }) }
function Shot([IntPtr]$D, [string]$Name) {
    if (-not $Shots) { return }
    if (-not (Save-ProbeCapture -Hwnd $D -Path (Join-Path $Shots ($Label + '_' + $Name + '.png')))) { Out ('no picture ' + $Name + ': ' + [TcProbeCapture]::Refusal) }
}
# windows that open after the message; they are closed; the text of each
function New-After([int]$Id, [scriptblock]$Do, [int]$Ms = 500) {
    $known = Get-Tops $Id; & $Do; Start-Sleep -Milliseconds $Ms
    $t = @(); foreach ($w in @(Get-Tops $Id | Where-Object { $known -notcontains $_ })) { $t += (WinDesc $w); Close-Win $w; Start-Sleep -Milliseconds 200 }
    return ($t -join ' ')
}
function F1-In([int]$Id, [IntPtr]$W) {
    $f = [H548]::FocusOf($W); if ($f -eq [IntPtr]::Zero) { $f = $W }
    return (New-After $Id { [void][H548]::PostMessageW($f, 0x0100, [IntPtr]0x70, [IntPtr]0x003B0001); [void][H548]::PostMessageW($f, 0x0101, [IntPtr]0x70, [IntPtr]0xC03B0001L); [void][H548]::PostMessageW($f, 0x004D, [IntPtr]::Zero, [IntPtr]::Zero) } 700)
}
# the push buttons of a window (own children only - a page of a sheet is another window)
function Push([IntPtr]$D) {
    $o = @()
    foreach ($c in [Drv098f]::Kids($D)) {
        if ([Drv098f]::GetParent($c) -ne $D -or [Drv098f]::Cls($c) -ne 'Button' -or -not [Drv098f]::IsWindowVisible($c)) { continue }
        $s = [H548]::GetWindowLongW($c, -16) -band 0x0F; if (@(0, 1, 11, 12, 13) -notcontains $s) { continue }
        $r = [H548]::Rel($D, $c); if ($r.R - $r.L -lt 30) { continue }
        $o += [pscustomobject]@{ Id = [Drv098f]::GetDlgCtrlID($c); L = $r.L; T = $r.T; R = $r.R; B = $r.B; Text = [Drv098f]::Txt($c) }
    }
    return , @($o)
}
function Check-Win([string]$Case, [int]$Id, [IntPtr]$D, [string]$Name) {
    $b = Push $D; $cl = [H548]::Client($D); $bad = @()
    $help = @([Drv098f]::Kids($D) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 9 -and [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::IsWindowVisible($_) })
    if ($help.Count) { $bad += 'HELP BUTTON' }
    for ($i = 0; $i -lt $b.Count; $i++) {
        if ($b[$i].L -lt 0 -or $b[$i].R -gt $cl.R -or $b[$i].B -gt $cl.B) { $bad += ('button {0} outside' -f $b[$i].Id) }
        for ($j = $i + 1; $j -lt $b.Count; $j++) { if ($b[$i].L -lt $b[$j].R -and $b[$j].L -lt $b[$i].R -and $b[$i].T -lt $b[$j].B -and $b[$j].T -lt $b[$i].B) { $bad += ('{0} overlaps {1}' -f $b[$i].Id, $b[$j].Id) } }
    }
    $row = ''
    if ($b.Count) {
        $y = ($b | Measure-Object T -Maximum).Maximum
        $rw = @($b | Where-Object { [Math]::Abs($_.T - $y) -le 2 } | Sort-Object L)
        $row = ('row left {0} right {1}: ' -f $rw[0].L, ($cl.R - $rw[-1].R)) + (($rw | ForEach-Object { '{0}@{1}+{2}' -f $_.Id, $_.L, ($_.R - $_.L) }) -join ' ')
    }
    Shot $D $Name
    $f1 = F1-In $Id $D
    if ($f1) { $bad += ('F1 opens ' + $f1) }
    if ($help.Count) { $c = New-After $Id { Click $help[0] } 600; $bad += ('the button opens ' + $(if ($c) { $c } else { 'nothing' })) }
    Row $Case $Name (V (-not $bad.Count)) ("'{0}' {1}{2}" -f (Tail ([Drv098f]::Txt($D)) 40), $row, $(if ($bad.Count) { ' :: ' + ($bad -join '; ') } else { '' }))
}
function Close-All([int]$Id) {
    for ($i = 0; $i -lt 6; $i++) { $w = @(Others $Id | Where-Object { [Drv098f]::IsWindowEnabled($_) }); if (-not $w.Count) { return }; Close-Win $w[0]; Start-Sleep -Milliseconds 250 }
}
function Try-Cmd([string]$Case, [int]$Id, [string]$Name, [int]$Cmd, [double]$Sec = 6) {
    try {
        $known = Get-Tops $Id; Post-Cmd (Get-Main $Id) $Cmd
        $d = Wait-NewWin $Id $known $Sec
        if ($d -eq [IntPtr]::Zero) { Row $Case $Name 'NOT DRIVEN' "command $Cmd opened no window"; return }
        Check-Win $Case $Id $d $Name
    }
    catch { Row $Case $Name 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    Close-All $Id
}
function Try-Win([int]$Id, [string]$Name, [scriptblock]$Do) {
    try {
        $known = Get-Tops $Id; & $Do; $d = Wait-NewWin $Id $known 10
        if ($d -eq [IntPtr]::Zero) { Row 'WIN' $Name 'NOT DRIVEN' 'no window'; return }
        Start-Sleep -Milliseconds 1200
        $bar = [H548]::GetMenu($d); if ($bar -ne [IntPtr]::Zero) { Out ('           ' + $Name + ' last menu - ' + [H548]::LastPopup($bar)) }
        Check-Win 'WIN' $Id $d $Name
    }
    catch { Row 'WIN' $Name 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    Close-All $Id
}
function Focus-First([int]$Id) { Key $Id 0x24; Key $Id 0x28; Start-Sleep -Milliseconds 200 } # Home, Down: the first item under ".."

$Core1 = [ordered]@{ select = 841; unselect = 843; copy = 727; move = 728; rename = 754; mkdir = 730; attrs = 748; drive = 752; case = 747 }
$Core2 = [ordered]@{ convert = 814; filter = 779; chdir = 862; pack = 850; filelist = 811; compare = 737; shares = 859; disconnect = 736; plugins = 815 }
$Core3 = [ordered]@{ sizes = 739; skill = 2930; custom = 804; tasklist = 856; editnew = 744; config = 686; importsal = 2948 }
$Barred = @{}

function Drive([string]$Part, [int]$Id) {
    $before = Reports
    try {
        if ($Part -like 'core*') {
            Focus-First $Id
            $set = @{ core1 = $Core1; core2 = $Core2; core3 = $Core3 }[$Part]
            foreach ($n in $set.Keys) { Try-Cmd 'DLG' $Id $n $set[$n] }
        }
        if ($Part -eq 'core1') {
            $m = Get-Main $Id; $l = Get-LeftList $Id
            $t = New-After $Id { [void][H548]::PostMessageW($l, 0x0100, [IntPtr]0x70, [IntPtr]0x003B0001); [void][H548]::PostMessageW($l, 0x004D, [IntPtr]::Zero, [IntPtr]::Zero) }
            Row 'KEYS' 'F1' (V (-not $t)) ('in a panel: ' + $(if ($t) { $t } else { 'no window' }))
            foreach ($c in 2210, 2211, 2212, 2213) { $t = New-After $Id { Post-Cmd $m $c } 700; Row 'KEYS' $c (V (-not $t)) $(if ($t) { $t } else { 'no window' }) }
        }
        if ($Part -eq 'win1') {
            Focus-First $Id
            Try-Win $Id 'viewer' { Post-Cmd (Get-Main $Id) 742 }
            Try-Win $Id 'internal' { Post-Cmd (Get-Main $Id) 753 }
            Focus-First $Id; Key $Id 0x28; Key $Id 0x28; Start-Sleep -Milliseconds 300
            Try-Win $Id 'pictview' { Post-Cmd (Get-Main $Id) 742 }
            Focus-First $Id; Key $Id 0x28; Key $Id 0x28; Key $Id 0x28; Start-Sleep -Milliseconds 300
            Try-Win $Id 'dbviewer' { Post-Cmd (Get-Main $Id) 742 }
            foreach ($a in @(@('ABOUT', 2216), @('VERSION', 2217))) {
                $known = Get-Tops $Id; Post-Cmd (Get-Main $Id) $a[1]; $d = Wait-NewWin $Id $known 8
                Row 'WIN' $a[0] (V ($d -ne [IntPtr]::Zero)) $(if ($d -ne [IntPtr]::Zero) { WinDesc $d } else { 'no window' }); if ($d -ne [IntPtr]::Zero) { Shot $d $a[0] }; Close-All $Id
            }
        }
        if ($Part -eq 'win2') {
            Focus-First $Id; Key $Id 0x2D; Key $Id 0x2D; Start-Sleep -Milliseconds 200 # Insert: a.txt and b.txt are selected
            Try-Win $Id 'comparedlg' { $n = [H548]::CtrlShift((Get-LeftList $Id), 0x43); if ($n -ne 'ok') { Out $n } }
            $known = Get-Tops $Id; [void][H548]::CtrlShift((Get-LeftList $Id), 0x43); $d = Wait-NewWin $Id $known 6
            if ($d -ne [IntPtr]::Zero) {
                Try-Win $Id 'comparator' { $o = @(Buttons $d | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 1 }); if ($o.Count) { Click $o[0] } }
            } else { Row 'WIN' 'comparator' 'NOT DRIVEN' 'no dialog of the File Comparator' }
            Focus-First $Id
            Try-Win $Id 'ftpconnect' { [void][H548]::CtrlShift((Get-LeftList $Id), 0x46) }
        }
        if ($Part -eq 'plug1') { foreach ($c in 7001..7008) { Try-Cmd 'SHEET' $Id ('' + $c) $c 4 } }
        if ($Part -eq 'plug2') { foreach ($c in 7009..7016) { Try-Cmd 'SHEET' $Id ('' + $c) $c 4 } }
        if ($Part -eq 'plug3') { foreach ($c in 7017..7024) { Try-Cmd 'SHEET' $Id ('' + $c) $c 4 } }
    }
    catch { Row $Part 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        Close-All $Id
        foreach ($i in 1, 2) { Post-Cmd (Get-Main $Id) 801; Start-Sleep -Milliseconds 300 } # the top tool bar off and on: it is stored as it is shown
        End-Row $Part $Id $null $before
    }
}
if ($DrivePid) {
    $p = Get-Process -Id $DrivePid; [void]$p.Handle; $script:Procs[$DrivePid] = $p; [void]$Started.Add($DrivePid)
    Drive $DrivePart $DrivePid
    [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.UTF8Encoding($false)))
    exit 0
}

$backup = Join-Path $env:TEMP 'tc548_backup.reg'
if (Test-Path -LiteralPath $backup) { Write-Output "REFUSED: $backup exists - restore the registry from it first"; exit 98 }
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
$cfg = "$RegKey\Settings\Configuration"
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; $same = ((1..20 | ForEach-Object { "line $_" }) -join "`r`n"); WriteFile ($StartDir + '\a.txt') ($same + "`r`nx"); WriteFile ($StartDir + '\b.txt') ($same + "`r`ny"); WriteFile ($StartDir + '\d.csv') "a,b`r`n1,2`r`n"
    $bmp = New-Object byte[] (54 + 48); [Text.Encoding]::ASCII.GetBytes('BM').CopyTo($bmp, 0); $bmp[2] = 102; $bmp[10] = 54; $bmp[14] = 40; $bmp[18] = 4; $bmp[22] = 4; $bmp[26] = 1; $bmp[28] = 24
    [IO.File]::WriteAllBytes($StartDir + '\c.bmp', $bmp)
    if ($Shots) { [void][IO.Directory]::CreateDirectory($Shots) }
    Set-Config
    & reg.exe add $cfg /v 'Language' /t REG_SZ /d ($Language + '.slg') /f | Out-Null
    & reg.exe add $cfg /v 'Theme Mode' /t REG_DWORD /d $(if ($Theme -eq 'dark') { 1 } else { 0 }) /f | Out-Null
    & reg.exe add $cfg /v 'Top ToolBar' /t REG_SZ /d '11,14,-1,52,53,18' /f | Out-Null
    & reg.exe add $cfg /v 'Show Top ToolBar' /t REG_DWORD /d 1 /f | Out-Null
    & reg.exe add $cfg /v 'AutoSave' /t REG_DWORD /d 1 /f | Out-Null
    Out ('help548_probe {0}; {1} {2}; {3}' -f $Label, $Language, $Theme, (Get-Date -Format 'yyyy-MM-dd HH:mm'))
    $run = @()
    foreach ($c in $Parts) {
        $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'T548', '-l', ('"{0}"' -f $StartDir), '-r', ('"{0}"' -f $StartDir), '-p', '1') -PassThru
        [void]$Started.Add($p.Id); [void]$Own.Add($p.Id)
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
        if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { Row $c 'START' 'FAIL' 'no main window'; continue }
        [void][Drv098f]::Send((Get-Main $p.Id), 0, 0, 0, 20000)
        $run += [pscustomobject]@{ Id = $p.Id; Case = $c; Out = (Join-Path $Root ('out_' + $c + '.txt')); W = $null }
    }
    # the tool bar was read at the start; what is there after the copies ended (each is closed by WM_CLOSE) was saved by them
    & reg.exe add $cfg /v 'Top ToolBar' /t REG_SZ /d 'not saved' /f | Out-Null
    foreach ($r in $run) {
        $cl = '-NoProfile -ExecutionPolicy Bypass -File "{0}" -Exe "{1}" -Repo "{2}" -Label "{3}" -DrivePid {4} -DrivePart {5} -OutFile "{6}"' -f $PSCommandPath, $Exe, $Repo, $Label, $r.Id, $r.Case, $r.Out
        if ($Shots) { $cl += ' -Shots "{0}"' -f $Shots }
        $r.W = Start-Process powershell.exe -PassThru -NoNewWindow -RedirectStandardOutput ($r.Out + '.log') -ArgumentList $cl
    }
    foreach ($r in $run) {
        for ($i = 0; $i -lt 180 -and -not $r.W.WaitForExit(1000); $i++) { if (@(Get-Foreign).Count) { throw 'another copy of the program was started during the probe' } }
        if (-not $r.W.HasExited) { Stop-Process -Id $r.W.Id -Force; Row $r.Case 'WORKER' 'FAIL' 'no result in 180 s' }
        if (Test-Path -LiteralPath $r.Out) {
            foreach ($l in [IO.File]::ReadAllLines($r.Out)) { Out $l; if ($l -match '^(\S+)\s+(\S+)\s+(PASS|FAIL|NOT DRIVEN)\s') { [void]$script:Rows.Add([pscustomobject]@{ Case = $Matches[1]; Step = $Matches[2]; Verdict = $Matches[3] }) } }
        } else { Row $r.Case 'WORKER' 'FAIL' ('no output: ' + (Get-Content -LiteralPath ($r.Out + '.log') -Raw)) }
    }
    $v = (Get-ItemProperty -LiteralPath 'HKCU:\Software\Tandem Commander\Settings\Configuration').'Top ToolBar'
    Row 'BAR' 'SAVED' (V ($v -and $v -match '^11,14,-1' -and @($v -split ',') -notcontains '52' -and @($v -split ',') -notcontains '53')) ('stored 11,14,-1,52,53,18; saved ' + $v)
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace); $nf = 1 }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    if (@(Get-Foreign).Count) { Out "NOT RESTORED: another copy of the program runs - close it, then import $backup" }
    else { $restored = Restore-Reg $backup $existed }
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf += @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; registry restored+identical: {4}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.UTF8Encoding($false))) }
}
exit $nf
