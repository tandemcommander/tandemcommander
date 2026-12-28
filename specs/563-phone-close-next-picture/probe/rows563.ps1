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
    [DllImport("user32.dll")] static extern IntPtr GetWindowLongPtrW(IntPtr h, int i);
    [DllImport("user32.dll")] static extern IntPtr GetWindow(IntPtr h, uint c);
    public static bool IsTopmost(IntPtr h) { return ((long)GetWindowLongPtrW(h, -20) & 8) != 0; }
    public static void Topmost(IntPtr h, bool on) { SetWindowPos(h, (IntPtr)(on ? -1 : -2), 0, 0, 0, 0, 0x13); }
    public static bool Above(IntPtr a, IntPtr b) { for (IntPtr h = GetWindow(b, 3); h != IntPtr.Zero; h = GetWindow(h, 3)) if (h == a) return true; return false; }
    public static string Info = ""; public static bool Moved; // the mouse of the person at the computer moved: the press can have missed the button
    [DllImport("user32.dll")] static extern bool SendNotifyMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    public static bool Close(IntPtr h, IntPtr main, int ms, int storm)
    {
        SetThreadDpiAwarenessContext((IntPtr)(-4));
        M m; PeekMessageW(out m, IntPtr.Zero, 0x8000, 0x8000, 1); PostThreadMessageW(GetCurrentThreadId(), 0x8000, IntPtr.Zero, IntPtr.Zero);
        R r; if (!PeekMessageW(out m, IntPtr.Zero, 0x8000, 0x8000, 1) || !GetWindowRect(h, out r)) return false; P aim = m.p;
        var cp = new CreateParams(); cp.Caption = "x"; cp.ExStyle = 0x81; cp.Style = 0x880000; cp.X = 200; cp.Y = 200; cp.Width = r.r - r.l; cp.Height = r.b - r.t;
        var n = new NativeWindow(); n.CreateHandle(cp); R q; GetWindowRect(n.Handle, out q);
        int x1 = -1, x2 = -1, y1 = -1, y2 = -1;
        for (int y = 0; y < 60; y++) for (int x = 1; x < 90; x++)
            if ((int)SendMessageW(n.Handle, 0x84, IntPtr.Zero, (IntPtr)(((q.t + y) << 16) | ((q.r - x) & 0xFFFF))) == 20) { if (x1 < 0 || x < x1) x1 = x; if (x > x2) x2 = x; if (y1 < 0) y1 = y; y2 = y; }
        n.DestroyHandle(); Info = "Close is " + x1 + "-" + x2 + " px from the right, " + y1 + "-" + y2 + " px from the top";
        if (x1 < 0) return false;
        SetWindowPos(h, IntPtr.Zero, m.p.x - (r.r - r.l - (x1 + x2) / 2), m.p.y - (y1 + y2) / 2, 0, 0, 0x15);
        System.Threading.Thread.Sleep(30 + ms);
        // The click takes the activation from the main window and the wait window gives it back. Measured in the old program: the press is
        // stored and asked for only 0.3-0.5 ms later, and "active again" (caption, then WM_ACTIVATE) handled in between cleared it. One such message hits
        // that moment once in many clicks, so they are sent all the time around the press ('storm' ms); nobody waits for the answers, as with Windows
        if (main != IntPtr.Zero) { SendNotifyMessageW(main, 0x86, IntPtr.Zero, IntPtr.Zero); SendNotifyMessageW(main, 6, IntPtr.Zero, IntPtr.Zero); }
        bool ok = PostMessageW(h, 0xA1, (IntPtr)20, (IntPtr)((m.p.y << 16) | (m.p.x & 0xFFFF)));
        var sw = System.Diagnostics.Stopwatch.StartNew();
        while (main != IntPtr.Zero && sw.ElapsedMilliseconds < storm) { SendNotifyMessageW(main, 6, (IntPtr)1, IntPtr.Zero); System.Threading.Thread.SpinWait(2000); }
        PostThreadMessageW(GetCurrentThreadId(), 0x8000, IntPtr.Zero, IntPtr.Zero); PeekMessageW(out m, IntPtr.Zero, 0x8000, 0x8000, 1);
        Moved = m.p.x != aim.x || m.p.y != aim.y; if (Moved) Info += "; THE MOUSE MOVED by " + (m.p.x - aim.x) + "," + (m.p.y - aim.y);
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
    Start-Sleep -Milliseconds $AfterMs
    # one press - unless the mouse of the person at the computer moved meanwhile and the press did not hit the button
    for ($k = 0; $k -lt 8; $k++) {
        $ok = [W563]::Close($w[0], $(if ($Order -like 'click*') { Get-Main $Id } else { [IntPtr]::Zero }), [int](($Order -split '-')[1]), [int](($Order -split '-')[2])); if (-not $ok -or -not [W563]::Moved) { return $ok }
        Start-Sleep -Milliseconds 500; if (-not [Drv098f]::IsWindow($w[0]) -or -not [Drv098f]::IsWindowVisible($w[0])) { return $ok }
    }
    return $false
}
foreach ($order in 'plain', 'click-2-40', 'click-9-40', 'click-16-40', 'click-23-40', 'click-30-40') { # click-<ms before the press>-<ms of activations>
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
function Cmd([IntPtr]$h, [int]$c) { [void][Drv098f]::PostMessageW($h, 0x0111, [IntPtr]$c, [IntPtr]::Zero) }
function Title-Is([IntPtr]$h, [string]$want, [double]$Sec = 6) { $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt $Sec) { if ([Drv098f]::Txt($h).Contains($want)) { return $true }; Start-Sleep -Milliseconds 60 }; return $false }
function Open-P([int]$id, [string]$name, [int]$down) { Down $id $down; Post-Cmd (Get-Main $id) 742; $v = Viewer-Win $id $name; if ($v -eq [IntPtr]::Zero) { throw "no viewer of $name" }; Start-Sleep -Milliseconds 1200; return $v }
function Shut([int]$id, [IntPtr]$v) { [void][Drv098f]::PostMessageW($v, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); return (Settle $id 15) }
# as Settle, with the viewer open
function Settle-But([int]$id, [IntPtr]$v, [double]$Sec) { $sw = [Diagnostics.Stopwatch]::StartNew(); $q = 0; while ($sw.Elapsed.TotalSeconds -lt $Sec) { if (-not @(Others $id | Where-Object { $_ -ne $v }).Count -and [Drv098f]::IsWindowEnabled((Get-Main $id)) -and [Drv098f]::Send((Get-Main $id), 0, 0, 0, 100)) { $q++; if ($q -ge 15) { return $true } } else { $q = 0 }; Start-Sleep -Milliseconds 60 }; return $false }
function Streams { return (Requests 'stream').Count }
# the copy of the next picture never comes; Esc goes to the viewer while it waits, then one press of Close
foreach ($who in 'main', 'viewer') {
    Run562 "NEXT-CANCEL-$who" { param($d) Pics "$d\P" 4 } {
        param($id) $v = Open-P $id 'p02.png' 2; Control 'hang=read'; $m = Get-Main $id; [W562]::Start($(if ($who -eq 'main') { $m } else { $v })); Cmd $v 147
        Start-Sleep -Milliseconds 6000; [void][Drv098f]::PostMessageW($v, 0x0100, [IntPtr]0x1B, [IntPtr]1); [void][Drv098f]::PostMessageW($v, 0x0101, [IntPtr]0x1B, [IntPtr]0xC0000001)
        $did = Press-Once $id 200 'plain-5-0'; $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.ElapsedMilliseconds -lt 8000 -and @(WaitWins $id).Count) { Start-Sleep -Milliseconds 40 }; Free-Ask $id; while ($sw.ElapsedMilliseconds -lt 8000 -and -not (Free-Answered)) { Start-Sleep -Milliseconds 40 }; $free = $sw.ElapsedMilliseconds
        Start-Sleep -Milliseconds 1500; $g = [W562]::Stop(); $kept = [Drv098f]::IsWindow($v) -and [Drv098f]::Txt($v).Contains('p02.png'); Control ''; Cmd $v 147; $next = Title-Is $v 'p03.png' 12; $s = Shut $id $v
        @{ Ok = ($did -and $free -le 5000 -and $kept -and $next -and $g -le 1000 -and [W562]::Hung() -eq 0 -and -not $s.Boxes.Count); Facts = "pressed once $did; free after $free ms; the viewer keeps p02 $kept, afterwards goes to p03 $next; the $who window: gap $g ms, hung $([W562]::Hung()); boxes: $(Bx $s)" }
    } "$Storage\P"
}
Run562 'NEXT-FAIL' { param($d) Pics "$d\P" 3; Picture "$d\P\~failread.png" 'Gold' } {
    param($id) $i = @(Items $id); $k = [Array]::IndexOf($i, '~failread.png'); $first = $k -eq 1; $n = $(if ($first) { 'p01.png' } else { 'p03.png' }); $v = Open-P $id $n ([Array]::IndexOf($i, $n)); $c = $(if ($first) { 146, 147 } else { 147, 146 })
    Cmd $v $c[0]; $box = $null; $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.ElapsedMilliseconds -lt 8000 -and -not $box) { Start-Sleep -Milliseconds 80; $box = @(Others $id | Where-Object { $_ -ne $v -and [Drv098f]::Cls($_) -ne $WaitClass -and (Buttons $_).Count })[0] }
    $text = $(if ($box) { WinDesc $box } else { '<none>' }); if ($box) { Click (Buttons $box)[0] }; Start-Sleep -Milliseconds 700; $kept = [Drv098f]::Txt($v).Contains($n); Cmd $v $c[1]; $ok = Title-Is $v 'p02.png'; $s = Shut $id $v
    @{ Ok = ($text -like '*cannot be read from the device*' -and $kept -and $ok -and -not $s.Boxes.Count); Facts = "box '$text'; the viewer keeps $n $kept; the other way p02 $ok; boxes after: $(Bx $s)" }
} "$Storage\P"
Run562 'NEXT-ENDS' { param($d) Pics "$d\P" 6; PutText "$d\P\a.txt" 'a'; PutBytes "$d\P\con.png" ([IO.File]::ReadAllBytes("$LP$d\P\p01.png")) } {
    param($id) $i = @(Items $id | Where-Object { $_ -like '*.png' }); $v = Open-P $id 'p02.png' 4; $r = @(); Cmd $v 183; $r += Title-Is $v 'p06.png'; Start-Sleep -Milliseconds 300; $n = Streams; Cmd $v 147; Start-Sleep -Milliseconds 700; $r += [Drv098f]::Txt($v).Contains('p06.png'); $r += ((Streams) -eq $n)
    Cmd $v 182; $r += Title-Is $v 'con'; Start-Sleep -Milliseconds 300; Cmd $v 146; Start-Sleep -Milliseconds 700; $r += [Drv098f]::Txt($v).Contains('con'); Cmd $v 147; $r += Title-Is $v 'p01.png'; $n = Streams; Cmd $v 147; $r += Title-Is $v 'p02.png'; $r += ((Streams) -eq $n); $s = Shut $id $v
    @{ Ok = ($i.Count -eq 7 -and $i[0] -eq 'con.png' -and -not @($r | Where-Object { -not $_ }).Count -and -not $s.Boxes.Count); Facts = "last, stays at the end, nothing read there, first (con.png), stays, next p01, next p02, not read twice: $($r -join ' '); boxes: $(Bx $s)" }
} "$Storage\P"
Run562 'NEXT-SELECTED' { param($d) Pics "$d\P" 6 } {
    param($id) Down $id 1; Key $id 0x2D; Down $id 5; Key $id 0x2D; Start-Sleep -Milliseconds 300; $v = Open-P $id 'p03.png' 3; $r = @(); $n0 = Streams
    Cmd $v 192; $r += Title-Is $v 'p05.png'; Start-Sleep -Milliseconds 400; Cmd $v 192; Start-Sleep -Milliseconds 700; $r += [Drv098f]::Txt($v).Contains('p05.png'); Cmd $v 191; $r += Title-Is $v 'p01.png'; Start-Sleep -Milliseconds 400; Cmd $v 190; Start-Sleep -Milliseconds 700; Cmd $v 147; $r += Title-Is $v 'p02.png'
    Start-Sleep -Milliseconds 400; Cmd $v 191; Start-Sleep -Milliseconds 700; $r += [Drv098f]::Txt($v).Contains('p02.png'); $n = (Streams) - $n0; $s = Shut $id $v # (p01 is not selected any more)
    @{ Ok = (-not @($r | Where-Object { -not $_ }).Count -and $n -eq 3 -and -not $s.Boxes.Count); Facts = "next selected p05, no other, previous selected p01, unselected from the viewer, next p02, no selected before it: $($r -join ' '); read $n files (3 = only the shown ones); boxes: $(Bx $s)" }
} "$Storage\P"
Run562 'NEXT-LEFT' { param($d) Pics "$d\P" 4; Pics "$d\Q" 4 } {
    param($id) $v = Open-P $id 'p02.png' 2; [void](Do-ChangeDir $id "$Storage\Q"); [void](Settle-But $id $v 15); $n = Streams; Cmd $v 147; Start-Sleep -Milliseconds 1500; $kept = [Drv098f]::Txt($v).Contains('p02.png'); $same = (Streams) -eq $n
    [void](Do-ChangeDir $id $Disk); [void](Settle-But $id $v 15); Cmd $v 147; Start-Sleep -Milliseconds 1500; $kept2 = [Drv098f]::Txt($v).Contains('p02.png'); $s = Shut $id $v
    @{ Ok = ($kept -and $same -and $kept2 -and -not $s.Boxes.Count); Facts = "another folder with files of the same names: stays at p02 $kept, nothing read $same; a disk: stays $kept2; boxes: $(Bx $s)" }
} "$Storage\P"
Run562 'NEXT-REFRESH' { param($d) Pics "$d\P" 4 } {
    param($id) $v = Open-P $id 'p02.png' 2; Picture "$Dev\P\p01a.png" 'Gold'; Post-Cmd (Get-Main $id) 724; [void](Settle-But $id $v 15); Start-Sleep -Milliseconds 500; Cmd $v 147; $a = Title-Is $v 'p03.png'; Start-Sleep -Milliseconds 400; Cmd $v 146; $b = Title-Is $v 'p02.png'; Start-Sleep -Milliseconds 400; Cmd $v 146; $c = Title-Is $v 'p01a.png'; $s = Shut $id $v
    @{ Ok = ($a -and $b -and $c -and -not $s.Boxes.Count); Facts = "a file added before the shown one, the panel refreshed: next p03 $a, previous p02 $b, p01a $c; boxes: $(Bx $s)" }
} "$Storage\P"
Run562 'NEXT-BUSY' { param($d) Pics "$d\P" 4 } {
    param($id) $v = Open-P $id 'p02.png' 2; $dlg = Open-ByCmd $id 862; $n = Streams; [W562]::Start($v); Cmd $v 147; Start-Sleep -Milliseconds 3500; $g = [W562]::Stop(); $kept = [Drv098f]::Txt($v).Contains('p02.png') -and (Streams) -eq $n
    [void][Drv098f]::PostMessageW($dlg, 0x0111, [IntPtr]2, [IntPtr]::Zero); Start-Sleep -Milliseconds 1500; $late = -not [Drv098f]::Txt($v).Contains('p02.png'); Cmd $v 147; $a = Title-Is $v 'p03.png'; $s = Shut $id $v
    @{ Ok = ($kept -and -not $late -and $a -and $g -le 1200 -and -not $s.Boxes.Count); Facts = "a dialog of the main window is open: stays $kept, does not jump later $(-not $late); the viewer's gap $g ms; closed: next p03 $a; boxes: $(Bx $s)" }
} "$Storage\P"
Run562 'NEXT-TEXT' { param($d) NewDir "$d\P"; foreach ($k in 1..4) { PutText "$d\P\n$k.zz1" ("text $k`r`n" * 50) } } {
    param($id) $i = @(Items $id); $r = @(); $v = Open-P $id 'n2.zz1' ([Array]::IndexOf($i, 'n2.zz1')); $cls = [Drv098f]::Cls($v); $n0 = Streams; [void][Drv098f]::PostMessageW($v, 0x0116, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 500; $r += ((Streams) -eq $n0)
    Cmd $v 6086; $r += Title-Is $v 'n3.zz1'; Start-Sleep -Milliseconds 300; Cmd $v 6090; $r += Title-Is $v 'n4.zz1'; Start-Sleep -Milliseconds 300; Cmd $v 6085; $r += Title-Is $v 'n3.zz1'; $n = (Streams) - $n0; $s = Shut $id $v
    @{ Ok = (-not @($r | Where-Object { -not $_ }).Count -and $n -eq 2 -and -not $s.Boxes.Count); Facts = "built-in viewer ($cls): its menu reads nothing, next n3, last n4, previous n3: $($r -join ' '); read $n files; boxes: $(Bx $s)" }
} "$Storage\P"
Run562 'NEXT-CODE' { param($d) NewDir "$d\P"; foreach ($k in 1..4) { PutText "$d\P\n$k.txt" ("text $k`r`n" * 50) } } {
    param($id) $i = @(Items $id); $r = @(); $v = Open-P $id 'n2.txt' ([Array]::IndexOf($i, 'n2.txt')); $cls = [Drv098f]::Cls($v); $n0 = Streams; [void][Drv098f]::PostMessageW($v, 0x0116, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 500; $r += ((Streams) -eq $n0)
    Cmd $v 117; $r += Title-Is $v 'n3.txt'; Start-Sleep -Milliseconds 300; Cmd $v 117; $r += Title-Is $v 'n4.txt'; Start-Sleep -Milliseconds 300; Cmd $v 118; $r += Title-Is $v 'n3.txt'; $n = (Streams) - $n0; $s = Shut $id $v
    @{ Ok = (-not @($r | Where-Object { -not $_ }).Count -and $n -eq 2 -and -not $s.Boxes.Count); Facts = "Code Viewer ($cls): nothing read before, next n3, next n4, previous n3: $($r -join ' '); read $n files; boxes: $(Bx $s)" }
} "$Storage\P"
Run562 'NEXT-DB' { param($d) NewDir "$d\P"; foreach ($k in 1..4) { PutText "$d\P\n$k.csv" ("a;b$k`r`n1;2`r`n") } } {
    param($id) $i = @(Items $id); $r = @(); $v = Open-P $id 'n2.csv' ([Array]::IndexOf($i, 'n2.csv')); $cls = [Drv098f]::Cls($v); $n0 = Streams; [void][Drv098f]::PostMessageW($v, 0x0116, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 500; $r += ((Streams) -eq $n0)
    Cmd $v 10037; $r += Title-Is $v 'n3.csv'; Start-Sleep -Milliseconds 300; Cmd $v 10037; $r += Title-Is $v 'n4.csv'; Start-Sleep -Milliseconds 300; Cmd $v 10036; $r += Title-Is $v 'n3.csv'; $n = (Streams) - $n0; $s = Shut $id $v
    @{ Ok = (-not @($r | Where-Object { -not $_ }).Count -and $n -eq 2 -and -not $s.Boxes.Count); Facts = "Database Viewer ($cls): nothing read before, next n3, next n4, previous n3: $($r -join ' '); read $n files; boxes: $(Bx $s)" }
} "$Storage\P"
Run562 'NEXT-TWO' { param($d) Pics "$d\P" 6 } {
    param($id) $a = Open-P $id 'p01.png' 1; $b = Open-P $id 'p04.png' 4; $n = Streams; Cmd $a 147; Cmd $b 147; $x = Title-Is $a 'p02.png'; $y = Title-Is $b 'p05.png'; $k = (Streams) - $n; [void][Drv098f]::PostMessageW($a, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 800; Cmd $b 147; $z = Title-Is $b 'p06.png'; $s = Shut $id $b
    @{ Ok = ($x -and $y -and $z -and $k -eq 2 -and -not $s.Boxes.Count); Facts = "two viewers at once: p02 $x, p05 $y (read $k), one closed, the other p06 $z; boxes: $(Bx $s)" }
} "$Storage\P"
Run562 'NEXT-DISK' { param($d) PutText "$d\r.txt" 'r'; Pics $script:Disk 4 } {
    param($id) [void](Do-ChangeDir $id $Disk); [void](Settle $id 10); $v = Open-P $id 'p02.png' 2; Cmd $v 147; $a = Title-Is $v 'p03.png'; Start-Sleep -Milliseconds 300; Cmd $v 146; $b = Title-Is $v 'p02.png'; $s = Shut $id $v
    @{ Ok = ($a -and $b -and -not $s.Boxes.Count); Facts = "on a disk as before: next p03 $a, previous p02 $b; boxes: $(Bx $s)" }
}
Run562 'NEXT-EXIT' { param($d) Pics "$d\P" 4 } { # the program is closed while a viewer stands on a copy it was given by "next"
    param($id) $v = Open-P $id 'p02.png' 2; Cmd $v 147; $a = Title-Is $v 'p03.png'; Start-Sleep -Milliseconds 300; [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); $sw = [Diagnostics.Stopwatch]::StartNew(); $box = ''
    while ($sw.Elapsed.TotalSeconds -lt 25 -and (Test-Alive $id)) { foreach ($h in (Others $id)) { $b = @(Buttons $h); if ($b.Count -and $h -ne $v) { $box += (WinDesc $h); Click $b[0]; Start-Sleep -Milliseconds 400 } }; Start-Sleep -Milliseconds 100 }
    $gone = -not (Test-Alive $id); $code = $(if ($gone) { $script:Procs[$id].ExitCode } else { 'runs' }); $left = @(Get-ChildItem -LiteralPath $script:Tmp -Recurse -File -Filter '*.png' -ErrorAction SilentlyContinue).Count; if (-not $gone) { Kill-Mine $id }
    @{ Id0 = $true; Ok = ($a -and $gone -and $code -eq 0 -and -not $left); Facts = "closed with the viewer open: ended $gone, code $code, after $([int]$sw.ElapsedMilliseconds) ms; copies left $left; boxes: '$box'" }
} "$Storage\P"
# review 1: while the message about a file that cannot be read waits, the main window cannot be used (M1: the plug-in could be unloaded under its own code)
Run562 'NEXT-FAIL-LOCKED' { param($d) Pics "$d\P" 3; Picture "$d\P\~failread.png" 'Gold' } {
    param($id) $i = @(Items $id); $first = [Array]::IndexOf($i, '~failread.png') -eq 1; $n = $(if ($first) { 'p01.png' } else { 'p03.png' }); $v = Open-P $id $n ([Array]::IndexOf($i, $n)); $m = Get-Main $id; $was = [Drv098f]::IsWindowEnabled($m)
    Cmd $v $(if ($first) { 146 } else { 147 }); $box = $null; $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.ElapsedMilliseconds -lt 8000 -and -not $box) { Start-Sleep -Milliseconds 80; $box = @(Others $id | Where-Object { $_ -ne $v -and [Drv098f]::Cls($_) -ne $WaitClass -and (Buttons $_).Count })[0] }
    $locked = $box -and -not [Drv098f]::IsWindowEnabled($m); if ($box) { Click (Buttons $box)[0] }; Start-Sleep -Milliseconds 700; $back = [Drv098f]::IsWindowEnabled($m); $s = Shut $id $v
    @{ Ok = ($was -and $locked -and $back -and -not $s.Boxes.Count); Facts = "the main window: usable before $was, not while the message waits $locked, usable after $back; boxes after: $(Bx $s)" }
} "$Storage\P"
# review 1, M2: the wait window lies over a viewer that is topmost (full screen, always on top)
Run562 'NEXT-TOPMOST' { param($d) Pics "$d\P" 3 } {
    param($id) $v = Open-P $id 'p02.png' 2; Control 'hang=read'; [W563]::Topmost($v, $true); $top = [W563]::IsTopmost($v); Cmd $v 147; $sw = [Diagnostics.Stopwatch]::StartNew(); $w = @(); while ($sw.ElapsedMilliseconds -lt 6000 -and -not $w.Count) { Start-Sleep -Milliseconds 60; $w = @(WaitWins $id | Where-Object { [Drv098f]::IsWindowVisible($_) }) }
    $over = $w.Count -and [W563]::IsTopmost($w[0]) -and [W563]::Above($w[0], $v); [W563]::Topmost($v, $false); $did = Press-Once $id 100 'plain-5-0'; Start-Sleep -Milliseconds 2500; Control ''; $s = Shut $id $v
    @{ Ok = ($top -and $over -and $did -and -not $s.Boxes.Count); Facts = "viewer topmost $top; the wait window is shown over it $over; pressed $did; boxes: $(Bx $s)" }
} "$Storage\P"
# review 1, S2: several commands typed ahead, then the end of the program
foreach ($later in 0, 100, 400) { # ms from the commands to the end: before the first copy starts, while it runs, later
Run562 "NEXT-EXIT-QUEUED-$later" { param($d) Pics "$d\P" 8 } {
    param($id) $v = Open-P $id 'p02.png' 2; Control 'delay.read=300'; foreach ($k in 1..5) { Cmd $v 147 }; if ($later) { Start-Sleep -Milliseconds $later }; [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); $sw = [Diagnostics.Stopwatch]::StartNew(); $box = @()
    while ($sw.Elapsed.TotalSeconds -lt 25 -and (Test-Alive $id)) { foreach ($h in (Others $id)) { $b = @(Buttons $h); if ($b.Count -and $h -ne $v -and [Drv098f]::Cls($h) -ne $WaitClass) { $box += (WinDesc $h); Click $b[0]; Start-Sleep -Milliseconds 400 } }; Start-Sleep -Milliseconds 100 }
    $gone = -not (Test-Alive $id); $code = $(if ($gone) { $script:Procs[$id].ExitCode } else { 'runs' }); if (-not $gone) { Kill-Mine $id }; $bad = @($box | Where-Object { $_ -notlike '*Do you want to close them*' })
    @{ Id0 = $true; Ok = ($gone -and $code -eq 0 -and -not $bad.Count); Facts = "ended $gone, code $code, after $([int]$sw.ElapsedMilliseconds) ms; boxes besides the question of the viewer: $($bad.Count) $($bad -join ' || ')" }
} "$Storage\P"
}
