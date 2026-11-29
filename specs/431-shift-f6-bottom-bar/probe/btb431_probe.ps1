<#
.SYNOPSIS
    Feature 431 probe: with Shift held, the bottom toolbar's F6 button is Rename in Place
    (CM_QUICKRENAMEINPLACE, enabler EnablerQuickRename); without Shift the bar is unchanged.

.DESCRIPTION
    Fixture %TEMP%\tc431\R holds the folder Dir1, the file a.txt and the archive arch.zip
    (inner.txt). Left panel order: .., Dir1, a.txt, arch.zip.

    The bottom toolbar is the lowest visible 'WinLib Universal Window2' child of the main window.
    Its layer follows GetKeyState in the main message loop (CMainWindow::UpdateBottomToolBar,
    called for every queued key message): the probe attaches its thread to the program's input
    queue, sets Shift down (or clears it) in the shared key state and POSTS WM_KEYDOWN / WM_KEYUP
    VK_SHIFT to the panel list, then restores the key state. No SendInput: no real keyboard.

    Button rectangles: a WM_LBUTTONDOWN posted at x draws that button pressed (a grayed button
    draws nothing and keeps no capture); the capture (PrintWindow, full content) differs from the
    one before in the button's columns; a WM_LBUTTONUP far outside the bar ends the press without
    a command. The same press test tells an enabled button (pressed frame drawn) from a grayed one.
    Text of a button: pixels right of the F-key glyph that differ from the bar's background.

    Rows (one program start):
      MAP        12 button rectangles found in the Normal layer
      LAYER      the Shift layer is shown: F3 draws differently from the Normal layer
      NORMAL-F6  the Normal layer's F6 (Move) draws text and is enabled
      S-F6-TEXT  Shift layer, a.txt focused: F6 draws a label
      S-F6-ON    Shift layer, a.txt focused: F6 is enabled (pressed frame drawn)
      S-F6-CLICK clicking F6 in the Shift layer opens the in-place edit over a.txt; Esc
      S-F6-UPDIR '..' focused: F6 grayed in the Shift layer, a click opens no edit
      S-F6-ARC   inside arch.zip (inner.txt focused): F6 grayed, a click opens no edit
      S-F2       the Shift layer's F2 stays empty (no text) - the item leaves Shift+F2 alone
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string]$Lib,
    [string]$CapLib,
    [string]$PngDir,
    [string]$Language   # e.g. czech.slg: the program's language for this run (default english.slg)
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

if (-not $Lib) { $Lib = Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
if (-not $CapLib) { $CapLib = Join-Path $PSScriptRoot '..\..\416-fluent-icon-set\probe\capture416_lib.ps1' }
. $Lib
. $CapLib

if (-not ('Tc431' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Drawing;
using System.Runtime.InteropServices;

public static class Tc431
{
    [StructLayout(LayoutKind.Sequential)] public struct MSG { public IntPtr hwnd; public uint message; public IntPtr wParam, lParam; public uint time; public int x, y; }
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint a, uint b, bool attach);
    [DllImport("user32.dll")] public static extern bool GetKeyboardState(byte[] s);
    [DllImport("user32.dll")] public static extern bool SetKeyboardState(byte[] s);
    [DllImport("user32.dll")] public static extern bool PeekMessageW(out MSG m, IntPtr h, uint a, uint b, uint remove);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll", SetLastError = true)] public static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] public static extern bool RedrawWindow(IntPtr h, IntPtr rc, IntPtr rgn, uint flags);
    public static bool Repaint(IntPtr h) { return RedrawWindow(h, IntPtr.Zero, IntPtr.Zero, 0x0001 | 0x0004 | 0x0100 | 0x0080); }

    // Shift "held": the program re-reads GetKeyState at idle (UpdateBottomToolBar in the idle part
    // of mainwnd1.cpp), so Shift stays down in the shared key state until Release - like a held key.
    static uint heldMe, heldTid; static byte[] heldClean;
    static void Serve(IntPtr main)
    {
        IntPtr res;
        for (int i = 0; i < 3; i++)
        {
            System.Threading.Thread.Sleep(300);
            SendMessageTimeoutW(main, 0, IntPtr.Zero, IntPtr.Zero, 0, 10000, out res);
        }
    }
    public static string HoldShift(IntPtr target, IntPtr main)
    {
        if (heldClean != null) return "already held";
        uint pid; uint tid = GetWindowThreadProcessId(target, out pid); uint me = GetCurrentThreadId();
        MSG m; PeekMessageW(out m, IntPtr.Zero, 0, 0, 0);
        if (!AttachThreadInput(me, tid, true)) return "AttachThreadInput failed";
        var st = new byte[256];
        GetKeyboardState(st);
        foreach (int k in new int[] { 0x10, 0x11, 0x12, 0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5 }) st[k] = 0;
        heldClean = (byte[])st.Clone(); heldMe = me; heldTid = tid;
        st[0x10] = 0x80; st[0xA0] = 0x80;
        if (!SetKeyboardState(st)) { Release(target, main); return "SetKeyboardState failed"; }
        PostMessageW(target, 0x0100, (IntPtr)0x10, (IntPtr)0x002A0001); // WM_KEYDOWN VK_SHIFT: the main loop updates the bar
        Serve(main);
        return "";
    }
    public static string Release(IntPtr target, IntPtr main)
    {
        if (heldClean == null) return "";
        string err = GetCurrentThreadId() != heldMe ? "released on another thread" : "";
        SetKeyboardState(heldClean);
        AttachThreadInput(heldMe, heldTid, false);
        heldClean = null;
        PostMessageW(target, 0x0101, (IntPtr)0x10, (IntPtr)unchecked((int)0xC02A0001)); // WM_KEYUP VK_SHIFT
        Serve(main);
        return err;
    }

    public static int[] Pixels(Bitmap b)
    {
        var d = b.LockBits(new Rectangle(0, 0, b.Width, b.Height), System.Drawing.Imaging.ImageLockMode.ReadOnly, System.Drawing.Imaging.PixelFormat.Format32bppRgb);
        int[] px = new int[b.Width * b.Height];
        for (int y = 0; y < b.Height; y++)
            Marshal.Copy(IntPtr.Add(d.Scan0, y * d.Stride), px, y * b.Width, b.Width);
        b.UnlockBits(d);
        for (int i = 0; i < px.Length; i++) px[i] &= 0xFFFFFF;
        return px;
    }

    // columns where two captures differ: [first, last] or null
    public static int[] DiffCols(Bitmap a, Bitmap b)
    {
        if (a.Width != b.Width || a.Height != b.Height) return null;
        int[] pa = Pixels(a), pb = Pixels(b);
        int l = -1, r = -1;
        for (int x = 0; x < a.Width; x++)
            for (int y = 0; y < a.Height; y++)
                if (pa[y * a.Width + x] != pb[y * a.Width + x]) { if (l < 0) l = x; r = x; break; }
        if (l < 0) return null;
        return new int[] { l, r };
    }

    // pixels in columns x0..x1 (rows 2..h-3) that differ from the colour at (bgX, h/2)
    public static int Ink(Bitmap b, int x0, int x1, int bgX)
    {
        int[] p = Pixels(b);
        int w = b.Width, h = b.Height;
        int bg = p[(h / 2) * w + bgX];
        int n = 0;
        for (int x = Math.Max(0, x0); x <= Math.Min(w - 1, x1); x++)
            for (int y = 2; y < h - 2; y++)
                if (p[y * w + x] != bg) n++;
        return n;
    }

    // the pixels of columns x0..x1 as one string (to compare two captures of one button)
    public static string Cols(Bitmap b, int x0, int x1)
    {
        int[] p = Pixels(b);
        var sb = new System.Text.StringBuilder();
        for (int y = 0; y < b.Height; y++)
            for (int x = Math.Max(0, x0); x <= Math.Min(b.Width - 1, x1); x++)
                sb.Append(p[y * b.Width + x].ToString("X6"));
        return sb.ToString();
    }
}
'@
}

$Root = $TempRoot + '\tc431'
$R = $Root + '\R'
$StartDir = $Root + '\start'
$GlyphCx = 17   # BOTTOMBAR_CX (src/consts.h)
$VK_HOME = 0x24; $VK_DOWN = 0x28; $VK_RETURN = 0x0D

function List([int]$Id) { return (Get-LeftList $Id) }
function FocusItem([int]$Id, [int]$Downs) {
    Key $Id $VK_HOME
    for ($i = 0; $i -lt $Downs; $i++) { Key $Id $VK_DOWN }
    Start-Sleep -Milliseconds 400
}
function RenEdit([int]$Id) {
    $e = @([Drv098f]::Kids((List $Id)) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
    if ($e) { return $e }; return [IntPtr]::Zero
}
function EdChar([IntPtr]$E, [int]$Ch) { [void][Drv098f]::Send($E, 0x0102, $Ch, 1, 30000); Start-Sleep -Milliseconds 400 }
function EdDesc([IntPtr]$E) { if ($E -eq [IntPtr]::Zero) { return 'no edit' }; return ("edit '{0}'" -f (Esc ([Drv098f]::GetText($E, 5000)))) }
function Get-Bar([int]$Id) {
    $main = Get-Main $Id
    $best = [IntPtr]::Zero; $bestBottom = -1
    foreach ($h in [Cap416]::Kids($main)) {
        if (-not [Cap416]::IsWindowVisible($h) -or [Cap416]::Cls($h) -ne $LineClass) { continue }
        if ([Cap416]::GetParent($h) -ne $main) { continue }
        $r = New-Object Cap416+RECT; [void][Cap416]::GetWindowRect($h, [ref]$r)
        if (($r.bottom - $r.top) -gt 60 -or ($r.right - $r.left) -lt 200) { continue }
        if ($r.bottom -gt $bestBottom) { $bestBottom = $r.bottom; $best = $h }
    }
    if ($best -eq [IntPtr]::Zero) { throw 'bottom toolbar not found' }
    return $best
}
function Sync([int]$Id) { [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000); Start-Sleep -Milliseconds 250; [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000) }
function Snap([IntPtr]$Bar) { return [Cap416]::Capture($Bar, $true) }
function Set-Layer([int]$Id, [bool]$Shift) {
    # the hidden desktop activates no window: the layer follows the keys only while the caption
    # is active (CaptionIsActive, WM_NCACTIVATE in mainwnd3.cpp), so the probe says it is
    [void][Drv098f]::Send((Get-Main $Id), 0x0086, 1, 0, 20000)
    if ($Shift) { $e = [Tc431]::HoldShift((List $Id), (Get-Main $Id)) } else { $e = [Tc431]::Release((List $Id), (Get-Main $Id)) }
    if ($e) { throw "layer not driven: $e" }
    Sync $Id
}
function MkL([int]$X, [int]$Y) { return [IntPtr](($Y -shl 16) -bor ($X -band 0xFFFF)) }
# press at x (no command): the columns the press redrew, or $null (grayed: nothing drawn)
function Press-Cols([int]$Id, [IntPtr]$Bar, [int]$X) {
    $cr = New-Object Cap416+RECT; [void][Cap416]::GetClientRect($Bar, [ref]$cr)
    $y = [int]($cr.bottom / 2)
    [void][Tc431]::Repaint($Bar)
    Sync $Id
    $before = Snap $Bar
    [void][Tc431]::PostMessageW($Bar, 0x0201, [IntPtr]1, (MkL $X $y))
    Sync $Id
    $after = Snap $Bar
    [void][Tc431]::PostMessageW($Bar, 0x0202, [IntPtr]::Zero, (MkL $X (-3000)))   # up far outside: no command
    Sync $Id
    [void][Tc431]::Repaint($Bar)   # the release outside does not redraw the button (CToolBar WM_LBUTTONUP)
    Sync $Id
    $cols = [Tc431]::DiffCols($before, $after)
    $before.Dispose(); $after.Dispose()
    return $cols
}
function Map-Buttons([int]$Id, [IntPtr]$Bar) {
    $cr = New-Object Cap416+RECT; [void][Cap416]::GetClientRect($Bar, [ref]$cr)
    $rects = New-Object System.Collections.ArrayList
    $x = 1
    while ($rects.Count -lt 12 -and $x -lt $cr.right) {
        $c = Press-Cols $Id $Bar $x
        if ($c -ne $null -and $c[1] -ge $x) { [void]$rects.Add(@($c[0], $c[1])); $x = $c[1] + 2 }
        else { $x += 3 }
    }
    # F1 is empty in the Normal layer (help removed, 019) and draws no press: it is the space
    # before F2 when exactly the other 11 were found
    if ($rects.Count -eq 11 -and $rects[0][0] -gt 20) { $rects.Insert(0, @(0, ($rects[0][0] - 1))) }
    return $rects
}
function Text-Ink([Drawing.Bitmap]$B, $Rect) { return [Tc431]::Ink($B, $Rect[0] + 3 + $GlyphCx + 2, $Rect[1] - 2, $Rect[0] + 1) }
function Click-Btn([IntPtr]$Bar, $Rect) {
    $cr = New-Object Cap416+RECT; [void][Cap416]::GetClientRect($Bar, [ref]$cr)
    Post-Click $Bar ([int](($Rect[0] + $Rect[1]) / 2)) ([int]($cr.bottom / 2))
}
function End-Run([int]$Id) {
    if ($Id -and (Test-Alive $Id)) {
        $f = Fatal-Win $Id
        if ($f) { Row 'RUN' 'FATAL' 'FAIL' $f }
        Kill-Mine $Id
    }
}
function Save-Snap([IntPtr]$Bar, [string]$Name) {
    if (-not $PngDir) { return }
    $b = Snap $Bar; Save-Png $b (Join-Path $PngDir ("btb431_{0}_{1}.png" -f $Label, $Name)); $b.Dispose()
}

function Run-Bar {
    $id = 0
    try {
        $id = Start-Tc $R
        $bar = Get-Bar $id
        $br = New-Object Cap416+RECT; [void][Cap416]::GetClientRect($bar, [ref]$br)
        $s0 = Snap $bar
        Row 'BAR' 'START' (V ($br.right -gt 200)) ("bottom toolbar {0}x{1}, capture {2}" -f $br.right, $br.bottom, ([Cap416]::Stats($s0)))
        $s0.Dispose()

        FocusItem $id 2
        Set-Layer $id $false
        $rects = Map-Buttons $id $bar
        $desc = (@($rects | ForEach-Object { '{0}-{1}' -f $_[0], $_[1] }) -join ' ')
        Row 'BAR' 'MAP' (V ($rects.Count -eq 12)) ("buttons F1..F12 (Normal layer): " + $desc)
        if ($rects.Count -ne 12) { throw 'button map incomplete' }
        $f2 = $rects[1]; $f3 = $rects[2]; $f6 = $rects[5]
        Save-Snap $bar 'normal'
        $n = Snap $bar
        $nF3 = [Tc431]::Cols($n, $f3[0], $f3[1]); $nInk6 = Text-Ink $n $f6
        $n.Dispose()
        $nOn6 = $null -ne (Press-Cols $id $bar ([int](($f6[0] + $f6[1]) / 2)))
        Row 'BAR' 'NORMAL-F6' (V ($nInk6 -gt 0 -and $nOn6)) ("Normal layer F6: text pixels {0}, enabled (pressed frame drawn) {1}" -f $nInk6, $nOn6)

        # Shift held: the layer is proven by F3 (Normal "View", Shift "ActFolder") before any click -
        # a click in the Normal layer would be F6 Move
        Set-Layer $id $true
        Save-Snap $bar 'shift_atxt'
        $s = Snap $bar
        $sF3 = [Tc431]::Cols($s, $f3[0], $f3[1]); $sInk6 = Text-Ink $s $f6; $sInk2 = Text-Ink $s $f2
        $s.Dispose()
        $layerOk = $sF3 -ne $nF3
        Row 'BAR' 'LAYER' (V $layerOk) ("Shift held: F3 draws differently from the Normal layer: {0}" -f $layerOk)
        Row 'BAR' 'S-F6-TEXT' (V ($sInk6 -gt 0)) ("Shift layer, a.txt focused: F6 text pixels {0}" -f $sInk6)
        Row 'BAR' 'S-F2' (V ($sInk2 -eq 0)) ("Shift layer F2 text pixels {0} (stays empty)" -f $sInk2)
        $sOn6 = $null -ne (Press-Cols $id $bar ([int](($f6[0] + $f6[1]) / 2)))
        Row 'BAR' 'S-F6-ON' (V $sOn6) ("Shift layer, a.txt focused: F6 enabled (pressed frame drawn) {0}" -f $sOn6)
        if ($layerOk) {
            Click-Btn $bar $f6
            [void](Serve $id 5)
            $e = RenEdit $id
            $d = EdDesc $e
            Row 'BAR' 'S-F6-CLICK' (V ($e -ne [IntPtr]::Zero -and ([Drv098f]::GetText($e, 5000)) -ceq 'a.txt')) ("click on F6 in the Shift layer: " + $d)
            if ($e -ne [IntPtr]::Zero) { EdChar $e 27 }
        }
        else { Row 'BAR' 'S-F6-CLICK' 'FAIL' 'not clicked: the Shift layer is not shown' }
        Set-Layer $id $false
        $aOk = [IO.File]::Exists($LP + $R + '\a.txt')

        FocusItem $id 0
        Set-Layer $id $true
        Save-Snap $bar 'shift_updir'
        $s = Snap $bar; $lay = ([Tc431]::Cols($s, $f3[0], $f3[1])) -ne $nF3; $s.Dispose()
        $uOn6 = $null -ne (Press-Cols $id $bar ([int](($f6[0] + $f6[1]) / 2)))
        $d = 'not clicked: the Shift layer is not shown'
        if ($lay) {
            Click-Btn $bar $f6
            [void](Serve $id 5)
            $e = RenEdit $id
            $d = EdDesc $e; if ($e -ne [IntPtr]::Zero) { EdChar $e 27 }
        }
        Set-Layer $id $false
        Row 'BAR' 'S-F6-UPDIR' (V ($lay -and (-not $uOn6) -and $d -eq 'no edit')) ("'..' focused, Shift layer {0}: F6 enabled {1}; click: {2}; a.txt still there {3}" -f $lay, $uOn6, $d, $aOk)

        FocusItem $id 3
        Key $id $VK_RETURN
        [void](Serve $id 10)
        Start-Sleep -Milliseconds 800
        $loc = Get-Loc $id
        FocusItem $id 1
        Set-Layer $id $true
        Save-Snap $bar 'shift_archive'
        $s = Snap $bar; $lay = ([Tc431]::Cols($s, $f3[0], $f3[1])) -ne $nF3; $s.Dispose()
        $zOn6 = $null -ne (Press-Cols $id $bar ([int](($f6[0] + $f6[1]) / 2)))
        $d = 'not clicked: the Shift layer is not shown'
        if ($lay) {
            Click-Btn $bar $f6
            [void](Serve $id 5)
            $e = RenEdit $id
            $d = EdDesc $e; if ($e -ne [IntPtr]::Zero) { EdChar $e 27 }
        }
        Set-Layer $id $false
        Row 'BAR' 'S-F6-ARC' (V ($loc -match 'arch\.zip' -and $lay -and (-not $zOn6) -and $d -eq 'no edit')) ("panel in '{0}', inner.txt focused, Shift layer {1}: F6 enabled {2}; click: {3}" -f (Esc $loc), $lay, $zOn6, $d)

        $n2 = Snap $bar; $back = ([Tc431]::Cols($n2, $f3[0], $f3[1])) -eq $nF3; $n2.Dispose()
        Row 'BAR' 'RELEASED' (V $back) ("Shift released: the Normal layer is back (F3 as before): {0}" -f $back)
    }
    catch { Row 'BAR' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { try { [void][Tc431]::Release([IntPtr]::Zero, [IntPtr]::Zero) } catch { }; End-Run $id }
}

# ---------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc431_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    NewDir ($R + '\Dir1')
    NewDir ($Root + '\zsrc')
    [IO.File]::WriteAllText($LP + $R + '\a.txt', 'A')
    [IO.File]::WriteAllText($LP + $Root + '\zsrc\inner.txt', 'I')
    Compress-Archive -LiteralPath ($Root + '\zsrc\inner.txt') -DestinationPath ($R + '\arch.zip')
    Set-Config
    if ($Language) { & reg.exe add "$RegKey\Settings\Configuration" /v 'Language' /t REG_SZ /d $Language /f | Out-Null }
    Out ("btb431_probe (feature 431) {0}; language {1}" -f $Label, $(if ($Language) { $Language } else { 'english.slg' }))
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; fixture {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, (Esc $R))
    Out ''
    Run-Bar
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
