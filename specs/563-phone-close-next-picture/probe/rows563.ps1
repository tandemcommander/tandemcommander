# the rows of feature 563, run by ..\..\562-phone-view-thumbnails\probe\wpd562_probe.ps1 -RowsFile (dot-sourced by it)
# ---- one press of Close
# where the Close button of the wait window is: a window of the same styles and size is asked (the wait window itself answers
# "client" everywhere), so that the one press of these rows surely hits it
Add-Type -ReferencedAssemblies System.Windows.Forms -TypeDefinition @'
using System; using System.Runtime.InteropServices; using System.Windows.Forms;
public static class W563
{
    [StructLayout(LayoutKind.Sequential)] struct R { public int l, t, r, b; }
    [StructLayout(LayoutKind.Sequential)] struct P { public int x, y; }
    [StructLayout(LayoutKind.Sequential)] struct M { public IntPtr h; public uint m; public IntPtr w, l; public uint t; public P p; }
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out R r);
    [DllImport("user32.dll")] static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern bool PeekMessageW(out M m, IntPtr h, uint a, uint b, uint f);
    [DllImport("user32.dll")] static extern bool PostThreadMessageW(uint t, uint m, IntPtr w, IntPtr l);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int v, uint f);
    [DllImport("user32.dll")] static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern IntPtr SetThreadDpiAwarenessContext(IntPtr c);
    public static string Info = "";
    [DllImport("user32.dll")] static extern bool SendNotifyMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    public static bool Close(IntPtr h, IntPtr main, int ms)
    {
        SetThreadDpiAwarenessContext((IntPtr)(-4));
        M m; PeekMessageW(out m, IntPtr.Zero, 0x8000, 0x8000, 1); PostThreadMessageW(GetCurrentThreadId(), 0x8000, IntPtr.Zero, IntPtr.Zero);
        R r; if (!PeekMessageW(out m, IntPtr.Zero, 0x8000, 0x8000, 1) || !GetWindowRect(h, out r)) return false;
        var cp = new CreateParams(); cp.Caption = "x"; cp.ExStyle = 0x81; cp.Style = 0x880000; cp.X = 200; cp.Y = 200; cp.Width = r.r - r.l; cp.Height = r.b - r.t;
        var n = new NativeWindow(); n.CreateHandle(cp); R q; GetWindowRect(n.Handle, out q);
        int x1 = -1, x2 = -1, y1 = -1, y2 = -1;
        for (int y = 0; y < 60; y++) for (int x = 1; x < 90; x++)
            if ((int)SendMessageW(n.Handle, 0x84, IntPtr.Zero, (IntPtr)(((q.t + y) << 16) | ((q.r - x) & 0xFFFF))) == 20) { if (x1 < 0 || x < x1) x1 = x; if (x > x2) x2 = x; if (y1 < 0) y1 = y; y2 = y; }
        n.DestroyHandle(); Info = "Close is " + x1 + "-" + x2 + " px from the right, " + y1 + "-" + y2 + " px from the top";
        if (x1 < 0) return false;
        SetWindowPos(h, IntPtr.Zero, m.p.x - (r.r - r.l - (x1 + x2) / 2), m.p.y - (y1 + y2) / 2, 0, 0, 0x15);
        System.Threading.Thread.Sleep(30 + ms);
        // Windows sends the change of the active window without waiting for the answers: caption, then WM_ACTIVATE; the click
        // takes it from the main window, the wait window gives it back when it handles the press
        if (main != IntPtr.Zero) { SendNotifyMessageW(main, 0x86, IntPtr.Zero, IntPtr.Zero); SendNotifyMessageW(main, 6, IntPtr.Zero, IntPtr.Zero); }
        bool ok = PostMessageW(h, 0xA1, (IntPtr)20, (IntPtr)((m.p.y << 16) | (m.p.x & 0xFFFF)));
        if (main != IntPtr.Zero) { SendNotifyMessageW(main, 0x86, (IntPtr)1, IntPtr.Zero); SendNotifyMessageW(main, 6, (IntPtr)1, IntPtr.Zero); }
        return ok;
    }
}
'@
# A real click of the user deactivates the main window (the wait window is clicked) and activates it again (the wait window
# gives it back) at the very moment of the press; a desktop without input does not do it by itself, so the row 'click' tells
# the main window so. 'plain': the press alone
function Press-Once([int]$Id, [int]$AfterMs, [string]$Order) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); $w = @(); while ($sw.ElapsedMilliseconds -lt 15000 -and -not $w.Count) { Start-Sleep -Milliseconds 50; $w = @(WaitWins $Id | Where-Object { [Drv098f]::IsWindowVisible($_) }) }
    if (-not $w.Count) { return $false }
    Start-Sleep -Milliseconds $AfterMs; return [W563]::Close($w[0], $(if ($Order -like 'click*') { Get-Main $Id } else { [IntPtr]::Zero }), [int](($Order -split '-')[1]))
}
foreach ($order in 'plain', 'click-2', 'click-8', 'click-15', 'click-25', 'click-40') {
    Run562 "CLOSE-ONCE-$order" { param($d) Many "$d\F" 1500; PutText "$d\root.txt" 'r' } {
        param($id) $before = (Items $id) -join '|'; Down $id 1; Control 'delay.enum=400;delay.props=400;delay.bulk=400'; PostKey $id 0x0D
        $did = Press-Once $id 700 $order; $s = Settle $id 6; $after = (Items $id) -join '|'; $n = (Requests 'enum').Count + (Requests 'bulk').Count; Control ''; $s2 = Settle $id 60
        @{ Ok = ($did -and $s.Ms -ge 0 -and $s.Ms -le 5000 -and $after -eq $before); Facts = "pressed once $did ($([W563]::Info)); free after $($s.Ms) ms (-1 = still reading after 6 s); the panel as before $($after -eq $before); boxes: $(Bx $s), $(Bx $s2)" }
    }
}
# ---- the next picture
function Viewer-Win([int]$Id, [string]$Name, [double]$Sec = 12) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Sec) { foreach ($h in (Get-Tops $Id)) { if ([Drv098f]::Cls($h) -ne $WaitClass -and [Drv098f]::Cls($h) -ne $MainClass -and [Drv098f]::Txt($h).Contains($Name)) { return $h } }; Start-Sleep -Milliseconds 60 }
    return [IntPtr]::Zero
}
function Pics([string]$d, [int]$n) { NewDir $d; foreach ($k in 1..$n) { Picture ("$d\p{0:00}.png" -f $k) @('OrangeRed', 'DodgerBlue', 'Gold', 'SeaGreen')[$k % 4] (300 + $k) 200 } }
function Titles([IntPtr]$h, [string[]]$Keys, [double]$Sec = 6) { # each entry: 'key hex=expected name'
    $r = @(); foreach ($e in $Keys) { $vk, $want = $e -split '='; [void][Drv098f]::PostMessageW($h, 0x0100, [IntPtr][Convert]::ToInt32($vk, 16), [IntPtr]1); [void][Drv098f]::PostMessageW($h, 0x0101, [IntPtr][Convert]::ToInt32($vk, 16), [IntPtr]0xC0000001)
        $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt $Sec -and -not [Drv098f]::Txt($h).Contains($want)) { Start-Sleep -Milliseconds 60 }; Start-Sleep -Milliseconds 400
        $r += $(if ([Drv098f]::Txt($h).Contains($want)) { "$want" } else { "WRONG($want): " + [Drv098f]::Txt($h) }) }; return $r
}
Run562 'NEXT-PICTURE' { param($d) Pics "$d\P" 5; PutText "$d\P\t.txt" 't' } {
    param($id) Down $id 2; Post-Cmd (Get-Main $id) 742; $v = Viewer-Win $id 'p02.png'; Start-Sleep -Milliseconds 1500; $at0 = (Requests 'stream').Count
    $t = Titles $v @('20=p03.png', '20=p04.png', '08=p03.png', '08=p02.png', '08=p01.png', '20=p02.png'); $n = (Requests 'stream').Count
    [void][Drv098f]::PostMessageW($v, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); $s = Settle $id 15
    @{ Ok = ($v -ne [IntPtr]::Zero -and -not @($t | Where-Object { $_ -like 'WRONG*' }).Count -and $at0 -eq 1 -and $n -eq 4); Facts = "Space, Space, Backspace x3, Space from p02: $($t -join ', '); read from the device after F3 $at0, at the end $n; boxes: $(Bx $s)" }
} "$Storage\P"
