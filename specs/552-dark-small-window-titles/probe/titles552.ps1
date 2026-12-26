<#
.SYNOPSIS
    Feature 552: the title bar of every titled window the program opens - dark in the Dark theme, untouched in the default one.
.DESCRIPTION
    Runs on the hidden desktop with a portable copy (run552.ps1 starts it). A watcher thread looks at the top-level windows of the
    program every few milliseconds and writes down, for each window with a title bar, whether Windows was told to draw it dark
    (DWMWA_USE_IMMERSIVE_DARK_MODE) when the window was first seen visible, and at the end.
    Cases:
      wait    Calculate Occupied Space; the main thread is stopped for a moment, so the wait window comes and stays for the picture
      save    Save Configuration (the wait window made on the main thread)
      import  the stored settings hold the other theme, the pending import (settings\import.reg) holds -Theme
      exec    Pack with an external program that takes some seconds (ping): the colours of the window's frame
      sheet   PictView's configuration (a property sheet) and Find of the Code Viewer (a raw dialog) are open while the theme is switched
      switch  viewers (text, Code, Markdown, DB), Disk Map, Find and Checksum are open while the theme is switched, twice
.EXAMPLE
    powershell -File titles552.ps1 -Exe D:\tc552\after\dark_portable\tandemcommander.exe -OutDir D:\tc552\shots\after -Theme dark -Cases wait,save
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir, [string]$Theme = 'dark',
      [string]$Cases = 'wait,save', [string]$Fixture = (Join-Path $env:TEMP 'tc552_fx'))
. (Join-Path $PSScriptRoot '..\..\550-dark-calmer-panel\probe\lib550.ps1')
if (-not ('T552' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
public class Seen552
{
    public IntPtr H; public string Cls, Title; public int Style, ExStyle;
    public bool WasVisible; public int DarkFirst = -1, DarkLast = -1; // -1 = never read
}
public static class T552
{
    delegate bool EnumProc(IntPtr h, IntPtr l);
    [StructLayout(LayoutKind.Sequential)] struct RECT { public int l, t, r, b; }
    [StructLayout(LayoutKind.Sequential)] struct POINT { public int x, y; }
    [DllImport("user32.dll")] static extern bool EnumDesktopWindows(IntPtr d, EnumProc cb, IntPtr l);
    [DllImport("user32.dll")] static extern IntPtr GetThreadDesktop(uint id);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern bool SetThreadDesktop(IntPtr d);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] static extern int GetWindowLongW(IntPtr h, int i);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern bool IsWindow(IntPtr h);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr h, ref POINT p);
    [DllImport("user32.dll")] static extern bool ShowWindowAsync(IntPtr h, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool f);
    [DllImport("user32.dll")] static extern bool GetKeyboardState(byte[] k);
    [DllImport("user32.dll")] static extern bool SetKeyboardState(byte[] k);
    [DllImport("user32.dll")] static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint ms, out IntPtr r);
    [DllImport("kernel32.dll")] static extern IntPtr OpenThread(uint a, bool i, uint id);
    [DllImport("kernel32.dll")] static extern int SuspendThread(IntPtr h);
    [DllImport("kernel32.dll")] static extern int ResumeThread(IntPtr h);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("dwmapi.dll")] static extern int DwmGetWindowAttribute(IntPtr h, int a, out int v, int cb);
    static readonly Dictionary<IntPtr, Seen552> seen = new Dictionary<IntPtr, Seen552>();
    static volatile bool stop;
    static Thread thread;

    public static int Dark(IntPtr h) { int v; return DwmGetWindowAttribute(h, 20, out v, 4) == 0 ? (v != 0 ? 1 : 0) : -1; }
    // a title bar: WS_CAPTION, or an overlapped window (neither child nor popup) - Windows gives it one
    public static bool Titled(IntPtr h)
    {
        int s = GetWindowLongW(h, -16);
        return (s & 0x40000000) == 0 && ((s & 0x00C00000) == 0x00C00000 || (s & unchecked((int)0x80000000)) == 0);
    }
    static void Look(uint pid)
    {
        EnumDesktopWindows(IntPtr.Zero, delegate(IntPtr h, IntPtr l)
        {
            uint p; GetWindowThreadProcessId(h, out p);
            if (p != pid || !Titled(h)) return true;
            Seen552 s;
            lock (seen)
            {
                if (!seen.TryGetValue(h, out s))
                {
                    s = new Seen552(); s.H = h;
                    var c = new StringBuilder(128); GetClassNameW(h, c, 128); s.Cls = c.ToString();
                    s.Style = GetWindowLongW(h, -16); s.ExStyle = GetWindowLongW(h, -20);
                    seen[h] = s;
                }
            }
            bool vis = IsWindowVisible(h);
            int d = Dark(h);
            if (d < 0 || !IsWindow(h)) return true;
            if (vis && !s.WasVisible) { s.DarkFirst = d; s.WasVisible = true; }
            if (string.IsNullOrEmpty(s.Title)) { var t = new StringBuilder(200); GetWindowTextW(h, t, 200); s.Title = t.ToString(); }
            s.DarkLast = d;
            return true;
        }, IntPtr.Zero);
    }
    public static void Watch(int pid)
    {
        stop = false;
        IntPtr desk = GetThreadDesktop(GetCurrentThreadId());
        thread = new Thread(delegate() { SetThreadDesktop(desk); while (!stop) { Look((uint)pid); Thread.Sleep(1); } });
        thread.IsBackground = true; thread.Start();
    }
    public static void End() { stop = true; if (thread != null) thread.Join(3000); }
    public static Seen552[] Take() { lock (seen) { var a = new Seen552[seen.Count]; seen.Values.CopyTo(a, 0); seen.Clear(); return a; } }
    public static IntPtr Find(int pid, string cls)   // also a hidden window
    {
        IntPtr f = IntPtr.Zero;
        EnumDesktopWindows(IntPtr.Zero, delegate(IntPtr h, IntPtr l)
        {
            uint p; GetWindowThreadProcessId(h, out p);
            if (p != (uint)pid) return true;
            var c = new StringBuilder(128); GetClassNameW(h, c, 128);
            if (c.ToString() == cls) { f = h; return false; }
            return true;
        }, IntPtr.Zero);
        return f;
    }
    // Ctrl+Shift+key to a window of the program (feature 104)
    public static void HotKey(IntPtr target, int vk)
    {
        uint pid, tid = GetWindowThreadProcessId(target, out pid), me = GetCurrentThreadId();
        if (!AttachThreadInput(me, tid, true)) return;
        var saved = new byte[256]; GetKeyboardState(saved);
        try
        {
            var k = (byte[])saved.Clone(); k[0x10] = k[0xA0] = k[0x11] = k[0xA2] = 0x80; SetKeyboardState(k);
            PostMessageW(target, 0x0100, (IntPtr)vk, (IntPtr)1);
            IntPtr r; SendMessageTimeoutW(target, 0, IntPtr.Zero, IntPtr.Zero, 0, 3000, out r);
            Thread.Sleep(300);
        }
        finally { SetKeyboardState(saved); PostMessageW(target, 0x0101, (IntPtr)vk, unchecked((IntPtr)0xC0000001)); AttachThreadInput(me, tid, false); }
    }
    // stops / starts the thread of a window (only the copy the probe started)
    public static void Stop(IntPtr h, bool on)
    {
        uint pid; IntPtr t = OpenThread(2, false, GetWindowThreadProcessId(h, out pid));
        if (t == IntPtr.Zero) return;
        if (on) SuspendThread(t); else ResumeThread(t);
        CloseHandle(t);
    }
    public static int Style(IntPtr h, bool ex) { return GetWindowLongW(h, ex ? -20 : -16); }
    public static void Show(IntPtr h) { ShowWindowAsync(h, 8 /*SW_SHOWNA*/); }
    // the most frequent colour of the title bar in a picture of the whole window; -1 = no title bar
    public static int TitleColour(IntPtr h, Bitmap b)
    {
        RECT w; GetWindowRect(h, out w); var p = new POINT(); ClientToScreen(h, ref p);
        int bottom = p.y - w.t - 1;
        if (bottom < 6) return -1;
        var n = new Dictionary<int, int>(); int best = -1, bn = 0;
        for (int y = 2; y < bottom && y < b.Height; y++)
            for (int x = 10; x < b.Width - 10; x++)
            {
                int c = b.GetPixel(x, y).ToArgb() & 0xFFFFFF, k; n.TryGetValue(c, out k); n[c] = ++k;
                if (k > bn) { bn = k; best = c; }
            }
        return best;
    }
}
'@
}
$dark = $Theme -eq 'dark'
$StartDir = Join-Path $Fixture 'start'
[void][IO.Directory]::CreateDirectory($StartDir)

function Row552([string]$Case, [string]$Name, [int]$First, [int]$Last, [string]$More) {
    $want = [int]$dark
    $ok = ($First -eq $want -or $First -eq -1) -and $Last -eq $want
    Row $Theme $Case (V $ok) ("{0}: dark title at first sight {1}, at the end {2}{3}" -f $Name, $First, $Last, $More)
}
function Shot-Title([IntPtr]$H, [string]$Name) {
    $b = [TcProbeCapture]::Window($H)
    if ($null -eq $b) { return (', no picture: ' + [TcProbeCapture]::Refusal) }
    try {
        $c = [T552]::TitleColour($H, $b)
        $b.Save((Join-Path $OutDir ("{0}_{1}.png" -f $Theme, $Name)))
        return (', title colour #{0:X6}' -f $c)
    }
    finally { $b.Dispose() }
}
function Rows-Of([string]$Case, $Skip = @()) {
    foreach ($s in [T552]::Take()) {
        if ($Skip -contains $s.H) { continue }
        if (-not $s.WasVisible) { continue }
        Row552 $Case ("[{0}] '{1}'" -f $s.Cls, (Esc $s.Title)) $s.DarkFirst $s.DarkLast ''
    }
}
function Wait-Class([int]$Id, [string]$Cls, [double]$Sec) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Sec) { $h = [T552]::Find($Id, $Cls); if ($h -ne [IntPtr]::Zero) { return $h }; Start-Sleep -Milliseconds 5 }
    return [IntPtr]::Zero
}

# Ctrl+Shift+letter for the menu items of Disk Map and Checksum (Calculate), stored as the user's own choice
function Hot-Keys([string]$Text) {
    $parts = [regex]::Split($Text, '(?m)^(?=\[)')
    foreach ($k in @(@('diskmap', 1, 'E'), @('checksum', 1, 'D'))) {
        $plug = @($parts | Where-Object { $_ -match ('(?m)^"DLL"="' + $k[0] + '\\\\') } | ForEach-Object { [regex]::Match($_, '^\[(.*)\]').Groups[1].Value }) | Select-Object -First 1
        for ($i = 0; $plug -and $i -lt $parts.Count; $i++) {
            if ($parts[$i].StartsWith('[' + $plug + '\Menu\') -and $parts[$i] -match ('"ID"=dword:{0:x8}' -f $k[1])) {
                $parts[$i] = [regex]::Replace($parts[$i], '(?m)^"HotKey"=.*\r?\n', '').TrimEnd() + ("`r`n`"HotKey`"=dword:000103{0:x2}`r`n`r`n" -f [int][char]$k[2])
            }
        }
    }
    return ($parts -join '')
}
function Files552 {
    $d = Join-Path $Fixture 'files'; [void][IO.Directory]::CreateDirectory($d)
    [IO.File]::WriteAllText("$d\a.cs", "class A { int x; }`r`n"); [IO.File]::WriteAllText("$d\b.md", "# Title`r`n`r`ntext`r`n"); [IO.File]::WriteAllText("$d\d.txt", "plain`r`n")
    $b = New-Object Collections.Generic.List[byte]   # a table of one text column and one record
    $b.AddRange([byte[]](3, 126, 12, 24, 1, 0, 0, 0, 65, 0, 11, 0)); $b.AddRange((New-Object byte[] 20))
    $b.AddRange([Text.Encoding]::ASCII.GetBytes("NAME")); $b.AddRange((New-Object byte[] 7)); $b.Add(67); $b.AddRange((New-Object byte[] 4)); $b.Add(10); $b.AddRange((New-Object byte[] 15)); $b.Add(13)
    $b.AddRange([Text.Encoding]::ASCII.GetBytes(" some text ")); $b.Add(26)
    [IO.File]::WriteAllBytes("$d\c.dbf", $b.ToArray())
    return $d
}
function Titles-Now([int]$Id, [string]$Step, [int]$Want) {
    foreach ($h in @(Get-Tops $Id | Where-Object { [T552]::Titled($_) -and [Drv098f]::IsWindowVisible($_) })) {
        $d = [T552]::Dark($h)
        Row $Theme "switch $Step" (V ($d -eq $Want)) ("[{0}] '{1}': dark title {2}, theme {3}" -f [Drv098f]::Cls($h), (Esc ([Drv098f]::Txt($h))), $d, $Want)
    }
}
function Pictures([int]$Id, [string]$Step) {
    $n = 0
    foreach ($h in @(Get-Tops $Id | Where-Object { [T552]::Titled($_) -and [Drv098f]::IsWindowVisible($_) -and [Drv098f]::Cls($_) -eq '#32770' })) {
        Out ("   picture switch_{0}_{1}: '{2}'{3}" -f $Step, $n, (Esc ([Drv098f]::Txt($h))), (Shot-Title $h ("switch_{0}_{1}" -f $Step, $n))); $n++
    }
}

Make-Master
$script:Master = Hot-Keys $script:Master
$cfg = @{ 'Theme Mode' = ('dword:0000000' + [int]$dark) }
foreach ($case in $Cases.Split(',')) {
    $id = 0
    try {
        $left = $StartDir; $use = $cfg
        if ($case -eq 'wait') { $left = Join-Path $Fixture 'tree' }
        if ($case -eq 'exec' -or $case -eq 'switch') { $left = Files552 }
        if ($case -eq 'sheet') {
            $left = Join-Path $Fixture ('sheet_' + $PID); [void][IO.Directory]::CreateDirectory($left)
            [IO.File]::WriteAllText("$left\a.cs", "class A { int x; }`r`n")
            $bmp = New-Object Drawing.Bitmap 40, 30; $bmp.Save("$left\b.bmp", [Drawing.Imaging.ImageFormat]::Bmp); $bmp.Dispose()
        }
        if ($case -eq 'import') {
            [IO.File]::WriteAllText((Join-Path (Split-Path -Parent $Reg) 'import.reg'), (Edit-Key $script:Master '\\Settings\\Configuration' $cfg), $UU)
            $use = @{ 'Theme Mode' = ('dword:0000000' + [int](-not $dark)) }
        }
        if ($case -eq 'exec') {
            $keep = $script:Master
            $script:Master = Edit-Key $keep '\\Custom Packers\\3' @{ 'Copy Command' = '"' + ($env:SystemRoot + '\System32\ping.exe').Replace('\', '\\') + '"'; 'Copy Arguments' = '"-n 8 127.0.0.1"' }
        }
        $id = Start-With $use $left
        if ($case -eq 'exec') { $script:Master = $keep }
        [T552]::Watch($id)
        $main = Get-Main $id
        switch ($case) {
            'wait' {
                # On the hidden desktop no window is the foreground one, so the program makes its wait window and leaves it
                # hidden: the probe shows it for the picture. The reading itself ends in under a second, before the window comes:
                # its thread is stopped in the middle of it. How long that takes to start differs, so several moments are tried.
                Key $id 0x24; Key $id 0x28   # Home, Down: the first folder
                $h = [IntPtr]::Zero
                foreach ($ms in 60, 120, 200, 300, 30, 90, 160, 250) {
                    Post-Cmd $main 739
                    Start-Sleep -Milliseconds $ms
                    [T552]::Stop($main, $true)
                    try {
                        $h = Wait-Class $id 'SalamanderSaveBits' 1.6
                        if ($h -ne [IntPtr]::Zero) {
                            Start-Sleep -Milliseconds 30
                            $first = [T552]::Dark($h)
                            [T552]::Show($h); Start-Sleep -Milliseconds 300
                            $more = Shot-Title $h 'wait'
                            Row552 'wait' ("[wait window] '{0}', stopped after {1} ms" -f (Esc ([Drv098f]::Txt($h))), $ms) $first ([T552]::Dark($h)) $more
                        }
                    }
                    finally { [T552]::Stop($main, $false) }
                    $sw = [Diagnostics.Stopwatch]::StartNew(); $d = $null   # the result
                    while (-not $d -and $sw.Elapsed.TotalSeconds -lt 10) { $d = @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' }) | Select-Object -First 1; Start-Sleep -Milliseconds 50 }
                    if ($d) { Click-Ok $d; Start-Sleep -Milliseconds 400 }
                    if ($h -ne [IntPtr]::Zero) { break }
                }
                if ($h -eq [IntPtr]::Zero) { Row $Theme 'wait' 'NOT DRIVEN' 'no wait window' }
            }
            'save' {
                Post-Cmd $main 687   # Save Configuration
                Start-Sleep -Milliseconds 1500
                $r = Serve $id 8
            }
            'import' {
                $left = Test-Path (Join-Path (Split-Path -Parent $Reg) 'import.reg')
                Row552 'import' ("[main window] import taken: {0}" -f (-not $left)) ([T552]::Dark($main)) ([T552]::Dark($main)) (Shot-Title $main 'import')
            }
            'exec' {
                Key $id 0x24; Key $id 0x28
                $dlg = Open-ByCmd $id 850
                if ($dlg -eq [IntPtr]::Zero) { Row $Theme 'exec' 'NOT DRIVEN' 'no Pack dialog'; break }
                Click-Ok $dlg
                $h = [IntPtr]::Zero; $sw = [Diagnostics.Stopwatch]::StartNew()
                while ($h -eq [IntPtr]::Zero -and $sw.Elapsed.TotalSeconds -lt 6) {
                    $h = @(Get-Tops $id | Where-Object { ([T552]::Style($_, $false) -band 0xC00000) -eq 0x800000 -and ([T552]::Style($_, $true) -band 1) -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
                    if ($null -eq $h) { $h = [IntPtr]::Zero }; Start-Sleep -Milliseconds 50
                }
                if ($h -eq [IntPtr]::Zero) { Row $Theme 'exec' 'NOT DRIVEN' ('no window of a running archiver; ' + (Msgs (Serve $id 5))); break }
                Start-Sleep -Milliseconds 400
                $b = [TcProbeCapture]::Surface($h)
                if ($null -eq $b) { Row $Theme 'exec' 'NOT DRIVEN' ('no picture: ' + [TcProbeCapture]::Refusal) }
                else {
                    $y = [int]($b.Height / 2); $frame = @(0..3 | ForEach-Object { $b.GetPixel($_, $y) }) + @(0..3 | ForEach-Object { $b.GetPixel([int]($b.Width / 2), $b.Height - 1 - $_) })
                    $light = @($frame | Where-Object { $_.R -gt 160 }).Count
                    $b.Save((Join-Path $OutDir ($Theme + '_exec.png'))); $b.Dispose()
                    Row $Theme 'exec' (V ($(if ($dark) { $light -eq 0 } else { $light -gt 4 }))) ('frame from the edge (left, bottom): ' + (($frame | ForEach-Object { '{0:X2}{1:X2}{2:X2}' -f $_.R, $_.G, $_.B }) -join ' '))
                }
                [void](Serve $id 25 @(1, 2, 6))
            }
            'sheet' {
                Key $id 0x24; Key $id 0x28; Key $id 0x28
                $v = Open-ByCmd $id 742 12; Start-Sleep -Milliseconds 800   # PictView
                $known = Get-Tops $id; Post-Cmd $v 112; $w = Wait-NewWin $id $known 8
                Out ('   sheet: ' + $(if ($w -eq [IntPtr]::Zero) { 'NOT DRIVEN' } else { [Drv098f]::Txt($w) }))
                Key $id 0x24; Key $id 0x28
                $known = Get-Tops $id; Post-Cmd $main 742; $c = Wait-NewWin $id $known 12; Start-Sleep -Milliseconds 1500
                foreach ($h in @(Get-Tops $id)) { if ([Drv098f]::Cls($h) -like 'CodeView*') { $c = $h } elseif ([Drv098f]::Txt($h) -eq 'Code Viewer') { Click-Ok $h } }
                Start-Sleep -Milliseconds 500
                $known = Get-Tops $id; Post-Cmd $c 105; $f = Wait-NewWin $id $known 8
                Out ('   raw dialog: ' + $(if ($f -eq [IntPtr]::Zero) { 'NOT DRIVEN' } else { [Drv098f]::Txt($f) }))
                Titles-Now $id 'open' ([int]$dark); Pictures $id 'sheet_open'
                Post-Cmd $main $(if ($dark) { 2943 } else { 2944 }); Start-Sleep -Milliseconds 3000
                Titles-Now $id 'there' ([int](-not $dark)); Pictures $id 'sheet_there'
                Post-Cmd $main $(if ($dark) { 2944 } else { 2943 }); Start-Sleep -Milliseconds 3000
                Titles-Now $id 'back' ([int]$dark); Pictures $id 'sheet_back'
                foreach ($h in @($f, $w)) { if ($h -ne [IntPtr]::Zero) { Close-Win $h } }
                foreach ($h in @(Get-Tops $id | Where-Object { $_ -ne $main })) { Close-Win $h }
            }
            'switch' {
                foreach ($vk in 1..4) {   # a.cs, b.md, c.dbf, d.txt (the first row is ..)
                    Key $id 0x24; foreach ($i in 1..$vk) { Key $id 0x28 }
                    $w = Open-ByCmd $id 742 7   # View
                    if ($w -eq [IntPtr]::Zero) { Row $Theme 'switch open' 'NOT DRIVEN' ('no viewer for file ' + $vk) }
                    Start-Sleep -Milliseconds 700; Out ('   viewer: ' + (WinDesc $w))
                }
                foreach ($letter in 'E', 'D') {
                    $known = Get-Tops $id; [T552]::HotKey((Get-LeftList $id), [int][char]$letter); $w = Wait-NewWin $id $known 8
                    if ($w -eq [IntPtr]::Zero) { Row $Theme 'switch open' 'NOT DRIVEN' ('no window for Ctrl+Shift+' + $letter) }
                }
                [void](Open-ByCmd $id 741)   # Find
                Start-Sleep -Milliseconds 1200
                Titles-Now $id 'open' ([int]$dark); Pictures $id 'open'
                Post-Cmd $main $(if ($dark) { 2943 } else { 2944 }); Start-Sleep -Milliseconds 2500
                Titles-Now $id 'there' ([int](-not $dark)); Pictures $id 'there'
                Post-Cmd $main $(if ($dark) { 2944 } else { 2943 }); Start-Sleep -Milliseconds 2500
                Titles-Now $id 'back' ([int]$dark); Pictures $id 'back'
                foreach ($h in @(Get-Tops $id | Where-Object { $_ -ne $main })) { Close-Win $h }
            }
        }
        if ($case -eq 'save') { Rows-Of $case }
    }
    catch { Row $Theme $case 'FAIL' ('probe error: ' + $_.Exception.Message + ' ' + $_.InvocationInfo.PositionMessage) }
    finally { [T552]::End(); [void][T552]::Take(); if ($id) { Stop-P $id } }
}
