# A window with the core's menu bar (Database Viewer, PictView, Renamer, the core's Find dialog) is
# closed while its thread is inside the menu: the program must stay alive, write no crash report, the
# window and its thread must end, and the program must exit with 0 afterwards. Pure ASCII.
#
# Backlog item db-viewer-a-click-on-its-menu-bar-while-the-program-closes.
# MUST run through tools\run_on_hidden_desktop.ps1. Fixture only under %TEMP%\tcmenuclose.
# Registry exported, restored and verified; refuses / stops when a copy the probe did not start runs.
#
# Row id = <window>-<where>-<how>:
#   window  DB, PV, RN, FI
#   where   POP  a popup of the menu bar is open (posted click on the bar)
#           SUB  the same with a submenu open (DB only)
#           BAR  the bar's own loop without a popup (its popup closed by Esc)
#           CTX  the context menu of the grid / image / found files (the menu key; DB, PV, FI)
#           TB   the drop-down menu of a toolbar button (Zoom; PV)
#   how     post   WM_CLOSE posted (what CWindowQueue::CloseAllWindows and Task Manager do)
#           sys    WM_SYSCOMMAND SC_CLOSE posted (the taskbar's Close window)
#           send   WM_CLOSE sent from another process (arrives inside PeekMessage)
#           exit   the program's main window is closed, the plug-in's question answered Yes
# Controls: <window>-USE: the menu opens, Esc closes it, it opens again, then WM_CLOSE with no menu open.
#           MW-POP-post / -sys / -send: the main window's own menu is open and the main window is closed.
#           XT-MENUS: menus of two threads are open, a cancel in one thread closes both.
#           DB-CMD: a command chosen from the menu by the keyboard is carried out.
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Exe, [string]$Repo = 'D:\Projects\tandemcommander',
      [string]$Only = '', [int]$Repeat = 1, [switch]$RestoreOnly)
$ErrorActionPreference = 'Stop'
$Exe = [IO.Path]::GetFullPath($Exe)
. (Join-Path $Repo 'specs\512-dark-program-wide\probe\tc512_foreign.ps1')
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Threading;
public static class Mc540
{
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool attach);
    [DllImport("user32.dll")] static extern bool GetKeyboardState(byte[] s);
    [DllImport("user32.dll")] static extern bool SetKeyboardState(byte[] s);
    [DllImport("user32.dll")] static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint t, out IntPtr r);
    [DllImport("kernel32.dll")] static extern IntPtr OpenThread(uint access, bool inherit, uint id);
    [DllImport("kernel32.dll")] static extern uint WaitForSingleObject(IntPtr h, uint ms);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    public static uint Tid(IntPtr h) { uint p; return GetWindowThreadProcessId(h, out p); }
    public static IntPtr Thread_(uint tid) { return OpenThread(0x00100000, false, tid); }
    public static bool Ended(IntPtr t, uint ms) { return WaitForSingleObject(t, ms) == 0; }
    public static long Ask(IntPtr h, uint m) { IntPtr r; return SendMessageTimeoutW(h, m, IntPtr.Zero, IntPtr.Zero, 0, 3000, out r) == IntPtr.Zero ? -1 : r.ToInt64(); }
    public static void Free(IntPtr t) { CloseHandle(t); }
    public static string ModKey(IntPtr target, int vk, int mods)
    {
        uint pid; uint tid = GetWindowThreadProcessId(target, out pid); uint me = GetCurrentThreadId();
        if (!AttachThreadInput(me, tid, true)) return "AttachThreadInput failed";
        var saved = new byte[256]; GetKeyboardState(saved);
        try
        {
            var k = (byte[])saved.Clone();
            if ((mods & 2) != 0) { k[0x10] = k[0xA0] = 0x80; }
            if ((mods & 1) != 0) { k[0x11] = k[0xA2] = 0x80; }
            if (!SetKeyboardState(k)) return "SetKeyboardState failed";
            PostMessageW(target, 0x0100, (IntPtr)vk, (IntPtr)1);
            IntPtr r; SendMessageTimeoutW(target, 0, IntPtr.Zero, IntPtr.Zero, 0, 3000, out r);
            Thread.Sleep(300); return "ok";
        }
        finally { SetKeyboardState(saved); PostMessageW(target, 0x0101, (IntPtr)vk, unchecked((IntPtr)0xC0000001)); AttachThreadInput(me, tid, false); }
    }
}
'@
$Root = $TempRoot + '\tcmenuclose'
$StartDir = $Root + '\right'
$backup = Join-Path $env:TEMP 'tcmenuclose_backup.reg'
$marker = $backup + '.existed'
$PopupClass = 'PopupMenuClass'
$script:Foreign = $false
$script:Fails = 0; $script:Passes = 0; $clock = [Diagnostics.Stopwatch]::StartNew()

if (@(Get-Tc512KeyCopies).Count) { Out 'REFUSED: a tandemcommander.exe that shares the registry key runs'; exit 99 }
if ($RestoreOnly) {
    if (Test-Path -LiteralPath $marker) { $ok = Restore-Reg $backup ((Get-Content -LiteralPath $marker) -eq '1'); if ($ok) { Remove-Item -LiteralPath $backup, $marker -Force }; Out "restored: $ok" } else { Out 'no backup left' }
    exit 0
}
if (Test-Path -LiteralPath $marker) { Out 'REFUSED: a backup of an interrupted run is left - run with -RestoreOnly first'; exit 96 }

function Guard { foreach ($p in @(Get-Tc512KeyCopies)) { if ($Started -notcontains $p.Id) { $script:Foreign = $true; throw 'FOREIGN' } } }
function Rec([string]$Id, [bool]$Ok, [string]$Facts) { if ($Ok) { $script:Passes++ } else { $script:Fails++ }; Out ('{0,-12} {1,-4} {2}' -f $Id, (V $Ok), $Facts) }
function Skip([string]$Id, [string]$Why) { $script:Fails++; Out ('{0,-12} {1,-4} {2}' -f $Id, 'N/D', $Why) }
function Until([scriptblock]$C, [double]$S = 5) { $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt $S) { if (& $C) { return $true }; Start-Sleep -Milliseconds 50 }; return [bool](& $C) }
function Pops([int]$Id) { return @([Drv098f]::Top([uint32]$Id) | Where-Object { [Drv098f]::Cls($_) -eq $PopupClass }) }
function Post([IntPtr]$H, [int]$M, [long]$W, [long]$L) { [void][Drv098f]::PostMessageW($H, [uint32]$M, [IntPtr]$W, [IntPtr]$L) }
function Rect([IntPtr]$H) { $r = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($H, [ref]$r); return $r }
function Find-Bar([IntPtr]$W) {
    $rb = @([Drv098f]::Kids($W) | Where-Object { [Drv098f]::Cls($_) -eq 'ReBarWindow32' }) | Select-Object -First 1
    $base = if ($rb) { $rb } else { $W }
    $top = (Rect $W).Top
    $c = @([Drv098f]::Kids($base) | Where-Object { $q = Rect $_; [Drv098f]::Cls($_) -eq $LineClass -and [Drv098f]::IsWindowVisible($_) -and ($q.Bottom - $q.Top) -lt 48 -and ($q.Bottom - $q.Top) -gt 8 -and ($q.Right - $q.Left) -gt 60 } | Sort-Object { (Rect $_).Top })
    if ($c.Count) { return $c[0] }
    return [IntPtr]::Zero
}
function Open-Win([int]$Id, [string]$Kind) {
    $list = Get-LeftList $Id
    if ($Kind -eq 'FI') { return (Open-ByCmd $Id 741 15) }
    if ($Kind -eq 'RN') {
        Post-Cmd (Get-Main $Id) 842; Start-Sleep -Milliseconds 600
        $known = Get-Tops $Id
        [void][Mc540]::ModKey($list, 0x52, 3)
        return (Wait-NewWin $Id $known 15)
    }
    Key $Id 0x24; Key $Id 0x28
    return (Open-ByCmd $Id 742 30)
}
function Open-Popup([int]$Id, [IntPtr]$Bar, [int]$X = 20) {
    $r = Rect $Bar; $y = [int](($r.Bottom - $r.Top) / 2); $lp = ($y -shl 16) -bor $X
    Post $Bar 0x0201 1 $lp; Post $Bar 0x0202 0 $lp
    return (Until { @(Pops $Id).Count -ge 1 } 5)
}
# one instance serves the rows of a window kind until a row fails or closes the program (a start costs seconds)
$script:Inst = 0; $script:InstKind = ''
function Use-Tc([string]$Kind) {
    if ($script:Inst -and $script:InstKind -eq $Kind -and (Test-Alive $script:Inst) -and -not (Fatal-Win $script:Inst)) { return $script:Inst }
    End-Tc
    $a = @('-t', 'TMC', '-l', ('"{0}"' -f ($Root + '\' + $Kind)), '-r', ('"{0}"' -f $StartDir), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    if (-not (Until { (Get-Main $p.Id) -ne [IntPtr]::Zero } 40)) { throw 'the program did not show its main window' }
    try { [void]$p.WaitForInputIdle(20000) } catch { }
    [void][Drv098f]::Send((Get-Main $p.Id), 0, 0, 0, 20000); Start-Sleep -Milliseconds 700
    if (@(Get-Tops $p.Id).Count -gt 1) { [void](Serve $p.Id 5) }
    $script:Inst = $p.Id; $script:InstKind = $Kind
    return $p.Id
}
# closes the shared instance; its exit code must be 0 (a lost thread or a leaked handle shows up here)
function End-Tc {
    $id = $script:Inst; $kind = $script:InstKind; $script:Inst = 0
    if (-not $id -or -not (Test-Alive $id)) { return }
    $before = Reports
    Post (Get-Main $id) 0x0010 0 0
    [void](Until { -not (Test-Alive $id) } 15)
    if (Test-Alive $id) { $ec = 'still running: ' + ((Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass } | ForEach-Object { Tail (WinDesc $_) 160 }) -join ' || '); Kill-Mine $id } else { $ec = ExitCodeOf $id }
    $rep = Take-Reports $before
    Rec "$kind-END" ($ec -eq '0x00000000' -and $rep.Count -eq 0) ("the program that served the rows before exits: {0}; reports {1}" -f $ec, $rep.Count)
}
function Drop-Tc { if ($script:Inst) { Kill-Mine $script:Inst; $script:Inst = 0 } }
function Row-Run([string]$Kind, [string]$Where, [string]$How) {
    $rid = "$Kind-$Where-$How"
    if ($Only -and -not (@($Only.Split(',')) | Where-Object { $rid -like $_ })) { return }
    Guard
    $before = Reports
    $id = Use-Tc $Kind
    $w = Open-Win $id $Kind
    if ($w -eq [IntPtr]::Zero) { Drop-Tc; Skip $rid 'the window did not open'; return }
    Start-Sleep -Milliseconds 500
    $cls = [Drv098f]::Cls($w); $tid = [Mc540]::Tid($w); $th = [Mc540]::Thread_($tid)
    $bar = Find-Bar $w
    if ($bar -eq [IntPtr]::Zero) { Drop-Tc; Skip $rid ("no menu bar found in " + (WinDesc $w)); return }
    $ready = $true; $state = ''
    if ($Where -eq 'POP') { $ready = Open-Popup $id $bar; $state = "popups $(@(Pops $id).Count)" }
    elseif ($Where -eq 'SUB') {
        # DB Viewer: File > Other Files opens a submenu: Down k times, then Right (on another row Right goes to the bar's next popup)
        $ready = $false
        for ($k = 2; $k -le 7 -and -not $ready; $k++) {
            if (-not (Open-Popup $id $bar)) { break }
            for ($i = 0; $i -lt $k; $i++) { Post $bar 0x0100 0x28 1 }
            Post $bar 0x0100 0x27 1
            $ready = Until { @(Pops $id).Count -ge 2 } 0.5
            if (-not $ready) { Post $bar 0x0100 0x1B 1; Post $bar 0x0100 0x1B 1; [void](Until { @(Pops $id).Count -eq 0 } 2); Start-Sleep -Milliseconds 150 }
        }
        $state = "popups $(@(Pops $id).Count)"
    }
    elseif ($Where -eq 'BAR') {
        # Esc closes the popup, the bar's own loop goes on; proof: Down opens the hot item's popup again, Esc closes it
        $ready = Open-Popup $id $bar
        foreach ($k in 0x1B, 0x28, 0x1B) { if ($ready) { Post $bar 0x0100 $k 1; $want = $(if ($k -eq 0x28) { 1 } else { 0 }); $ready = Until { @(Pops $id).Count -eq $want } 3; Start-Sleep -Milliseconds 100 } }
        $state = 'bar loop'
    }
    elseif ($Where -eq 'CTX') {
        if ($Kind -eq 'FI') {
            # Find Now, wait for the two files, Select All: the results list has its context menu then
            Click (@(Buttons $w | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 1 }) | Select-Object -First 1)
            $grid = @([Drv098f]::Kids($w) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2510 }) | Select-Object -First 1
            [void](Until { [Mc540]::Ask($grid, 0x1004) -ge 2 } 8)   # LVM_GETITEMCOUNT
            Post $w 0x0111 2231 0; [void](Until { [Mc540]::Ask($grid, 0x1032) -ge 2 } 4)   # LVM_GETSELECTEDCOUNT
            $state0 = "found $([Mc540]::Ask($grid, 0x1004)), selected $([Mc540]::Ask($grid, 0x1032)); "
        }
        else {
            $grid = @([Drv098f]::Kids($w) | Where-Object { $q = Rect $_; [Drv098f]::Cls($_) -like "*$LineClass" -and ($q.Bottom - $q.Top) -gt 100 }) | Select-Object -First 1
            $state0 = ''
        }
        # the menu key; again when it came before the window was ready (a file still being loaded)
        $ready = $false
        for ($k = 0; $k -lt 4 -and -not $ready; $k++) { Post $grid 0x0100 0x5D 1; $ready = Until { @(Pops $id).Count -ge 1 } $(if ($Kind -eq 'FI') { 5 } else { 1.5 }) }
        $state = $state0 + "popups $(@(Pops $id).Count)"
        if (-not $ready) { $state += "; target " + (WinDesc $grid) + "; kids " + ((@([Drv098f]::Kids($w)) | ForEach-Object { $q = Rect $_; [Drv098f]::Cls($_) + " " + ($q.Right - $q.Left) + "x" + ($q.Bottom - $q.Top) }) -join ", ") }
    }
    elseif ($Where -eq 'TB') {
        # the drop-down button of the toolbar: found by asking the window for the menu of each button, then really clicked
        $ready = $false; $bx = -1
        foreach ($tb in @([Drv098f]::Kids($w) | Where-Object { [Drv098f]::Cls($_) -eq $LineClass -and $_ -ne $bar })) {
            for ($i = 0; $i -lt 40 -and $bx -lt 0; $i++) {
                Post $w 0x80DC $tb.ToInt64() $i   # WM_USER_TBDROPDOWN
                if (Until { @(Pops $id).Count -ge 1 } 0.15) {
                    $bx = (Rect (Pops $id)[0]).Left - (Rect $tb).Left + 6
                    Post $w 0x0100 0x1B 1; $shut = Until { @(Pops $id).Count -eq 0 } 2; Start-Sleep -Milliseconds 300
                    $lp = ([int](((Rect $tb).Bottom - (Rect $tb).Top) / 2) -shl 16) -bor $bx
                    Post $tb 0x0201 1 $lp; Post $tb 0x0202 0 $lp
                    $ready = $shut -and (Until { @(Pops $id).Count -ge 1 } 3)
                }
            }
            if ($bx -ge 0) { break }
        }
        $state = "toolbar button at $bx, popups $(@(Pops $id).Count)"
    }
    if (-not $ready) { $d = Fatal-Win $id; Drop-Tc; [void](Take-Reports $before); Skip $rid "the menu state was not reached ($state) $d"; return }
    $q = ''
    if ($How -eq 'post') { Post $w 0x0010 0 0 }
    elseif ($How -eq 'sys') { Post $w 0x0112 0xF060 0 }
    elseif ($How -eq 'send') { [void][Drv098f]::Send($w, 0x0010, 0, 0, 3000) }
    elseif ($How -eq 'exit') {
        Post (Get-Main $id) 0x0010 0 0
        # the plug-in's question "close all windows?" - Yes; "force?" is answered No and reported
        $sw = [Diagnostics.Stopwatch]::StartNew(); $answered = @{}
        while ($sw.Elapsed.TotalSeconds -lt 15 -and (Test-Alive $id)) {
            foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and $_ -ne $w })) {
                $d = WinDesc $h; if ($d -match $FatalRx) { break }
                if (-not $answered.ContainsKey($h.ToInt64())) { $answered[$h.ToInt64()] = 1; $q += ' Q:' + (Tail $d 120); $b = Buttons $h | Where-Object { @(6, 1) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1; if ($b) { Click $b } }
            }
            if (Fatal-Win $id) { break }
            if (@(Reports | Where-Object { $before -notcontains $_ }).Count) { break }
            Start-Sleep -Milliseconds 100
        }
    }
    # a crash report or the crash box ends the waiting at once
    $crashed = { @(Reports | Where-Object { $before -notcontains $_ }).Count -gt 0 }
    [void](Until { -not [Drv098f]::IsWindow($w) -or (& $crashed) } 6); $gone = -not [Drv098f]::IsWindow($w)
    $ended = $true; if ($th -ne [IntPtr]::Zero) { [void](Until { [Mc540]::Ended($th, 0) -or (& $crashed) } 3); $ended = [Mc540]::Ended($th, 0); [Mc540]::Free($th) }
    if ($gone -and -not $ended) { Start-Sleep -Milliseconds 700 }
    $fatal = Fatal-Win $id
    $alive = Test-Alive $id
    $leftPops = @(Pops $id).Count
    $ec = '-'; $resp = $true
    if ($How -eq 'exit') { [void](Until { -not (Test-Alive $id) } 15) }
    elseif ($alive -and -not $fatal) {
        $resp = [Drv098f]::Send((Get-Main $id), 0, 0, 0, 3000)
    }
    # alive and answering: the next row of the same kind uses this instance (it opens the same window again)
    $bad = $fatal -or -not $gone -or -not $ended -or -not $resp
    if ($How -ne 'exit' -and $alive -and -not $bad) { $ec = 'in use' }
    elseif (Test-Alive $id) { $ec = 'still running: ' + ((Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass } | ForEach-Object { Tail (WinDesc $_) 160 }) -join ' || '); Drop-Tc }
    else { $ec = ExitCodeOf $id; $script:Inst = 0 }
    $rep = Take-Reports $before
    $ok = $gone -and $ended -and $resp -and -not $fatal -and $rep.Count -eq 0 -and $leftPops -eq 0 -and $ec -eq $(if ($How -eq 'exit') { '0x00000000' } else { 'in use' })
    Rec $rid $ok ("{0}; window gone {1}; its thread ended {2}; popups left {3}; answers {4}; program {5}; reports {6}{7}{8}{9}" -f $state, $gone, $ended, $leftPops, $resp, $ec, $rep.Count, $(if ($rep.Count) { ' [' + ($rep -join ' ;; ') + ']' } else { '' }), $(if ($fatal) { '; FATAL ' + (Tail $fatal 200) } else { '' }), $q)
}
function Row-Use([string]$Kind) {
    $rid = "$Kind-USE"
    if ($Only -and -not (@($Only.Split(',')) | Where-Object { $rid -like $_ })) { return }
    Guard
    $before = Reports
    $id = Use-Tc $Kind
    $w = Open-Win $id $Kind
    if ($w -eq [IntPtr]::Zero) { Drop-Tc; Skip $rid 'the window did not open'; return }
    Start-Sleep -Milliseconds 500
    $bar = Find-Bar $w; $facts = @()
    for ($i = 0; $i -lt 3; $i++) {
        $o = Open-Popup $id $bar (20 + 40 * $i)
        Post $bar 0x0100 0x27 1; Start-Sleep -Milliseconds 300   # Right: the next popup of the bar
        $n = @(Pops $id).Count
        Post $bar 0x0100 0x1B 1; Post $bar 0x0100 0x1B 1
        $c = Until { @(Pops $id).Count -eq 0 } 3
        $facts += "$o/$n/$c"; Start-Sleep -Milliseconds 300
    }
    $still = [Drv098f]::IsWindow($w)
    Post $w 0x0010 0 0
    $gone = Until { -not [Drv098f]::IsWindow($w) } 5
    $f = Fatal-Win $id
    if (-not $f -and (Test-Alive $id)) { $ec = 'in use' } else { $ec = 'failed'; Drop-Tc }
    $rep = Take-Reports $before
    $ok = $still -and $gone -and -not $f -and $rep.Count -eq 0 -and $ec -eq 'in use' -and @($facts | Where-Object { $_ -ne 'True/1/True' }).Count -eq 0
    Rec $rid $ok ("opened/popups after Right/closed by Esc: {0}; window stays {1}; closed {2}; program {3}; reports {4}" -f ($facts -join ' '), $still, $gone, $ec, $rep.Count)
}
function Row-Cmd {
    # File > Close (the last item of the first popup): Up selects the last item, Enter carries it out
    $rid = 'DB-CMD'
    if ($Only -and -not (@($Only.Split(',')) | Where-Object { $rid -like $_ })) { return }
    Guard
    $before = Reports
    $id = Use-Tc 'DB'
    $w = Open-Win $id 'DB'; Start-Sleep -Milliseconds 500
    $o = Open-Popup $id (Find-Bar $w)
    $bar = Find-Bar $w
    Post $bar 0x0100 0x26 1; Start-Sleep -Milliseconds 200; Post $bar 0x0100 0x0D 1
    $gone = Until { -not [Drv098f]::IsWindow($w) } 5
    $f = Fatal-Win $id
    if (-not $f -and (Test-Alive $id)) { $ec = 'in use' } else { $ec = 'failed'; Drop-Tc }
    $rep = Take-Reports $before
    Rec $rid ($o -and $gone -and -not $f -and $rep.Count -eq 0 -and $ec -eq 'in use') ("popup {0}; the last command of the first menu closed the viewer {1}; exit {2}; reports {3}" -f $o, $gone, $ec, $rep.Count)
}

function Row-Main([string]$How) {
    # the main window's own menu is open and its close is posted: the menu ends, the program exits with 0
    $rid = "MW-POP-$How"
    if ($Only -and -not (@($Only.Split(',')) | Where-Object { $rid -like $_ })) { return }
    Guard
    $before = Reports
    $id = Use-Tc 'MW'
    $m = Get-Main $id
    $o = Open-Popup $id (Find-Bar $m)
    if (-not $o) { Drop-Tc; Skip $rid 'the main menu did not open'; return }
    if ($How -eq 'post') { Post $m 0x0010 0 0 } elseif ($How -eq 'sys') { Post $m 0x0112 0xF060 0 } else { [void][Drv098f]::Send($m, 0x0010, 0, 0, 3000) }
    [void](Until { -not (Test-Alive $id) -or (Fatal-Win $id) } 15)
    if (Test-Alive $id) { $ec = 'still running: ' + ((Get-Tops $id | ForEach-Object { Tail (WinDesc $_) 160 }) -join ' || '); Drop-Tc } else { $ec = ExitCodeOf $id; $script:Inst = 0 }
    $rep = Take-Reports $before
    Rec $rid ($ec -eq '0x00000000' -and $rep.Count -eq 0) ("main menu open; program {0}; reports {1}" -f $ec, $rep.Count)
}

function Row-Cross {
    # the menus of two threads are open at once (main menu + the grid's context menu); what closes one closes both
    $rid = 'XT-MENUS'
    if ($Only -and -not (@($Only.Split(',')) | Where-Object { $rid -like $_ })) { return }
    Guard
    $before = Reports; $facts = @()
    $id = Use-Tc 'DB'; $m = Get-Main $id
    $w = Open-Win $id 'DB'; Start-Sleep -Milliseconds 700
    $grid = @([Drv098f]::Kids($w) | Where-Object { $q = Rect $_; [Drv098f]::Cls($_) -like "*$LineClass" -and ($q.Bottom - $q.Top) -gt 100 }) | Select-Object -First 1
    # some seconds after the start the system deactivates a window once more and that closes both menus before the
    # test does (the unfixed build too): such a round proves nothing and is repeated, at most twice
    $lost = 0
    for ($i = 0; $i -lt 5; $i++) {
        $o = Open-Popup $id (Find-Bar $m)
        Post $grid 0x0100 0x5D 1; $two = Until { @(Pops $id).Count -eq 2 } 3
        $tids = @(Pops $id | ForEach-Object { [Mc540]::Tid($_) } | Sort-Object -Unique).Count
        [void][Drv098f]::Send($m, 0x001F, 0, 0, 5000)   # WM_CANCELMODE: the hook of the main thread closes all menus
        $none = Until { @(Pops $id).Count -eq 0 } 3
        if ($o -and $none -and $tids -eq 0 -and $lost -lt 2) { $lost++; $i--; Start-Sleep -Milliseconds 300; continue }
        $facts += "$o/$two/$tids/$none"; Start-Sleep -Milliseconds 200
    }
    $again = Open-Popup $id (Find-Bar $w)
    Post $w 0x0010 0 0
    $gone = Until { -not [Drv098f]::IsWindow($w) } 5
    $f = Fatal-Win $id
    if (-not $f -and (Test-Alive $id)) { $ec = 'in use' } else { $ec = 'failed'; Drop-Tc }
    $rep = Take-Reports $before
    $ok = $again -and $gone -and -not $f -and $rep.Count -eq 0 -and $ec -eq 'in use' -and @($facts | Where-Object { $_ -ne 'True/True/2/True' }).Count -eq 0
    Rec $rid $ok ("main menu/both/threads/both closed: {0}; rounds repeated {5}; the viewer's menu opens again {1}; closed {2}; program {3}; reports {4}{6}" -f ($facts -join ' '), $again, $gone, $ec, $rep.Count, $lost, $(if ($rep.Count) { ' [' + ($rep -join ' ;; ') + ']' } else { '' }))
}

$existed = $false; $backed = $false; $code = 0
try {
    if (Test-Path -LiteralPath $Root) { Remove-Item -LiteralPath $Root -Recurse -Force }
    foreach ($d in 'right', 'DB', 'PV', 'RN', 'FI', 'MW') { NewDir ($Root + '\' + $d) }
    WriteFile ($Root + '\DB\data.csv') "Id,Name,Value`r`n1,Alpha,10`r`n2,Beta,20`r`n3,Gamma,30`r`n"
    foreach ($f in 'one.txt', 'two.txt') { WriteFile ($Root + '\RN\' + $f) "x`r`n"; WriteFile ($Root + '\FI\' + $f) "x`r`n" }
    Add-Type -AssemblyName System.Drawing
    $img = New-Object Drawing.Bitmap 300, 200; $img.Save($Root + '\PV\image.png', [Drawing.Imaging.ImageFormat]::Png); $img.Dispose()
    $existed = Backup-Reg $backup
    Set-Content -LiteralPath $marker -Value $(if ($existed) { '1' } else { '0' }); $backed = $true
    Out ("menuclose probe on {0} ({1:yyyy-MM-dd HH:mm:ss})" -f $Exe, (Get-Item -LiteralPath $Exe).LastWriteTime)
    Set-Config
    for ($n = 0; $n -lt $Repeat; $n++) {
        foreach ($k in 'DB', 'PV', 'RN', 'FI') {
            Row-Use $k
            if ($k -eq 'DB') { Row-Cmd; Row-Cross }
            foreach ($h in 'post', 'sys', 'send') { Row-Run $k 'POP' $h }
            foreach ($h in 'post', 'send') { Row-Run $k 'BAR' $h }
            if ($k -eq 'DB') { foreach ($h in 'post', 'send') { Row-Run $k 'SUB' $h } }
            if ($k -ne 'RN') { foreach ($h in 'post', 'send') { Row-Run $k 'CTX' $h } }
            if ($k -eq 'PV') { foreach ($h in 'post', 'send') { Row-Run $k 'TB' $h } }
            End-Tc
            Row-Run $k 'POP' 'exit'
            if ($k -eq 'PV') { Row-Run $k 'TB' 'exit' }
            if ($k -eq 'FI') { Row-Run $k 'CTX' 'exit' }
        }
        foreach ($h in 'post', 'sys', 'send') { Row-Main $h }
    }
}
catch { if (-not $script:Foreign) { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace); $code = 1 } }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 700
    if ($script:Foreign -or @(Get-Tc512KeyCopies).Count) { Out "ABORTED: a foreign copy runs - the key was not restored; run with -RestoreOnly later"; $code = 97 }
    elseif ($backed) { $ok = Restore-Reg $backup $existed; Out "registry restored+identical: $ok"; if ($ok) { Remove-Item -LiteralPath $backup, $marker -Force } else { $code = 2 } }
    try { Remove-Item -LiteralPath $Root -Recurse -Force } catch { }
}
Out ("TOTAL: {0} PASS, {1} FAIL / not driven in {2:N0} s" -f $script:Passes, $script:Fails, $clock.Elapsed.TotalSeconds)
if (-not $code -and $script:Fails) { $code = 1 }
exit $code
