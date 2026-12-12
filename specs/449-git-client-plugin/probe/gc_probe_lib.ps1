<#
.SYNOPSIS
    Feature 449: shared helpers of the Git Client probes (probe_i1..i4). Dot-source it after
    specs\098-long-path-overruns\probe\fix_probe_lib.ps1, with $Repo (the repository root) and
    $ShotDir (screenshots) set.

.DESCRIPTION
    Tc449: keys with modifiers in the shared key state (feature 444's technique), PrintWindow
    screenshots, window resize, the window-property seam of the Git window ("TcGit.*"), the
    strings of a list box. Tc449Dbg: the program's OutputDebugString (DBWIN), where the debug
    heap reports leaks. $CmdIds: the command / widget ids of src\plugins\gitclient\gccmds.h.
    Helpers: Get-GitFrame, Kid, SendKey, Pump, Snap, GitProcs, Dialog-Row, Read-CommandLog,
    Patch-Runs, Open-GitFromPanel, Set-GcProbeEnv (466), Free-DriveLetter. Pure ASCII.
#>
if (-not ('Tc449' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Text;

public static class Tc449
{
    [StructLayout(LayoutKind.Sequential)] public struct MSG { public IntPtr hwnd; public uint message; public IntPtr wParam, lParam; public uint time; public int x, y; }
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint a, uint b, bool attach);
    [DllImport("user32.dll")] public static extern bool GetKeyboardState(byte[] s);
    [DllImport("user32.dll")] public static extern bool SetKeyboardState(byte[] s);
    [DllImport("user32.dll")] public static extern bool PeekMessageW(out MSG m, IntPtr h, uint a, uint b, uint remove);
    [DllImport("user32.dll", SetLastError = true)] public static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
    [DllImport("user32.dll")] public static extern bool RedrawWindow(IntPtr h, IntPtr rc, IntPtr rgn, uint flags);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
    [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);

    public static string KeyMods(IntPtr h, int vk, bool ctrl, bool shift, bool alt, uint timeout)
    {
        uint pid; uint tid = GetWindowThreadProcessId(h, out pid); uint me = GetCurrentThreadId();
        MSG m; PeekMessageW(out m, IntPtr.Zero, 0, 0, 0);
        if (!AttachThreadInput(me, tid, true)) return "AttachThreadInput failed";
        string err = "";
        try
        {
            var old = new byte[256];
            GetKeyboardState(old);
            var st = (byte[])old.Clone();
            foreach (int k in new int[] { 0x10, 0x11, 0x12, 0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5 }) st[k] = 0;
            var clean = (byte[])st.Clone();
            if (ctrl) { st[0x11] = 0x80; st[0xA2] = 0x80; }
            if (shift) { st[0x10] = 0x80; st[0xA0] = 0x80; }
            if (alt) { st[0x12] = 0x80; st[0xA4] = 0x80; }
            if (!SetKeyboardState(st)) err = "SetKeyboardState failed";
            else
            {
                IntPtr res;
                uint down = alt ? 0x0104u : 0x0100u, up = alt ? 0x0105u : 0x0101u;
                long lp = alt ? 0x20000001L : 1L;
                if (SendMessageTimeoutW(h, down, (IntPtr)vk, (IntPtr)lp, 0, timeout, out res) == IntPtr.Zero) err = "key-down not answered within the timeout";
                SendMessageTimeoutW(h, up, (IntPtr)vk, (IntPtr)unchecked((int)0xC0000001 | (int)(lp & 0x20000000L)), 0, timeout, out res);
            }
            SetKeyboardState(clean);
        }
        finally { AttachThreadInput(me, tid, false); }
        return err;
    }

    public static string Shot(IntPtr h, string file)
    {
        RECT r;
        if (!GetWindowRect(h, out r)) return "GetWindowRect failed";
        int w = r.Right - r.Left, hh = r.Bottom - r.Top;
        if (w <= 0 || hh <= 0) return "empty window";
        using (var bmp = new Bitmap(w, hh, PixelFormat.Format32bppArgb))
        {
            bool ok;
            using (var g = Graphics.FromImage(bmp)) { IntPtr dc = g.GetHdc(); ok = PrintWindow(h, dc, 2); g.ReleaseHdc(dc); }
            if (!ok) return "PrintWindow failed";
            bmp.Save(file, ImageFormat.Png);
        }
        return "";
    }
    // the window as the screen shows it (the hidden desktop's screen), for a window PrintWindow renders badly
    public static string ScreenShot(IntPtr h, string file)
    {
        RECT r;
        if (!GetWindowRect(h, out r)) return "GetWindowRect failed";
        int w = r.Right - r.Left, hh = r.Bottom - r.Top;
        if (w <= 0 || hh <= 0) return "empty window";
        using (var bmp = new Bitmap(w, hh, PixelFormat.Format32bppArgb))
        {
            using (var g = Graphics.FromImage(bmp)) { IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 0); g.ReleaseHdc(dc); }
            bmp.Save(file, ImageFormat.Png);
        }
        return "";
    }
    public static string Geom(IntPtr dlg, IntPtr[] kids)
    {
        RECT d;
        if (!GetWindowRect(dlg, out d)) return "";
        var sb = new StringBuilder();
        sb.AppendFormat("win {0}x{1}", d.Right - d.Left, d.Bottom - d.Top);
        foreach (IntPtr k in kids)
        {
            RECT r;
            if (!IsWindowVisible(k) || !GetWindowRect(k, out r)) continue;
            sb.AppendFormat(" | {0}:{1},{2},{3}x{4}", GetDlgCtrlID(k), r.Left - d.Left, r.Top - d.Top, r.Right - r.Left, r.Bottom - r.Top);
        }
        return sb.ToString();
    }
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern int GetDlgCtrlID(IntPtr h);
    public static void Size(IntPtr h, int w, int hh) { SetWindowPos(h, IntPtr.Zero, 0, 0, w, hh, 0x0002 | 0x0004 | 0x0010 | 0x4000); }

    // the probe seam of the Git window (window properties "TcGit.*"); an absent property reads 0
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr GetPropW(IntPtr h, string name);
    public static long Prop(IntPtr h, string name) { return GetPropW(h, name).ToInt64(); }
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, StringBuilder l);
    [DllImport("user32.dll")] static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    // the strings of a list box (LB_GETTEXT is marshalled between processes for a plain list box)
    public static string[] ListItems(IntPtr lb)
    {
        int n = (int)SendMessageW(lb, 0x018B, IntPtr.Zero, IntPtr.Zero);
        var r = new string[n < 0 ? 0 : n];
        for (int i = 0; i < r.Length; i++)
        {
            int len = (int)SendMessageW(lb, 0x018A, (IntPtr)i, IntPtr.Zero);
            var sb = new StringBuilder(len < 0 ? 1 : len + 1);
            SendMessageW(lb, 0x0189, (IntPtr)i, sb);
            r[i] = sb.ToString();
        }
        return r;
    }
}

// OutputDebugString of the program (the debug heap's leak report goes there): the DBWIN protocol
public static class Tc449Dbg
{
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateEventW(IntPtr a, bool manual, bool initial, string name);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateFileMappingW(IntPtr file, IntPtr a, uint protect, uint hi, uint lo, string name);
    [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr MapViewOfFile(IntPtr m, uint access, uint hi, uint lo, UIntPtr size);
    [DllImport("kernel32.dll")] static extern bool SetEvent(IntPtr h);
    [DllImport("kernel32.dll")] static extern uint WaitForSingleObject(IntPtr h, uint ms);
    static System.Collections.Generic.List<string> Lines = new System.Collections.Generic.List<string>();
    static volatile bool Run;
    static System.Threading.Thread T;
    public static string Start(int pid)
    {
        IntPtr ready = CreateEventW(IntPtr.Zero, false, false, "DBWIN_BUFFER_READY");
        IntPtr data = CreateEventW(IntPtr.Zero, false, false, "DBWIN_DATA_READY");
        IntPtr map = CreateFileMappingW(new IntPtr(-1), IntPtr.Zero, 4, 0, 4096, "DBWIN_BUFFER");
        if (ready == IntPtr.Zero || data == IntPtr.Zero || map == IntPtr.Zero) return "DBWIN objects not available";
        IntPtr view = MapViewOfFile(map, 4, 0, 0, new UIntPtr(4096));
        if (view == IntPtr.Zero) return "MapViewOfFile failed";
        Run = true;
        T = new System.Threading.Thread(() =>
        {
            SetEvent(ready);
            while (Run)
            {
                if (WaitForSingleObject(data, 200) != 0) continue;
                int p = Marshal.ReadInt32(view);
                string s = Marshal.PtrToStringAnsi(view + 4);
                if (p == pid && s != null) lock (Lines) Lines.Add(s.TrimEnd('\r', '\n'));
                SetEvent(ready);
            }
        });
        T.IsBackground = true;
        T.Start();
        return "";
    }
    public static string[] Stop() { Run = false; if (T != null) T.Join(1000); lock (Lines) return Lines.ToArray(); }
}
'@
}

# ---- command ids from gccmds.h ---------------------------------------------------------------
$CmdIds = @{}
$cur = -1
foreach ($line in Get-Content -LiteralPath (Join-Path $Repo 'src\plugins\gitclient\gccmds.h')) {
    if ($line -match '^\s*(CM_[A-Z0-9_]+|IDW_[A-Z0-9_]+)\s*=\s*(CM_[A-Z0-9_]+|\d+)\s*,') {
        $name = $matches[1]; $v = $matches[2] # (the next -match replaces $matches)
        if ($v -match '^\d+$') { $cur = [int]$v } else { $cur = $CmdIds[$v] }
        $CmdIds[$name] = $cur
    }
    elseif ($line -match '^\s*(CM_[A-Z0-9_]+|IDW_[A-Z0-9_]+)\s*,') { $cur++; $CmdIds[$matches[1]] = $cur }
}
function Cid([string]$n) { if (-not $CmdIds.ContainsKey($n)) { throw "no id $n" }; return $CmdIds[$n] }


# ---- helpers -----------------------------------------------------------------------------------
$GitFrameClass = 'TandemGitClientFrame'
function Get-GitFrame([int]$Id) { foreach ($h in (Get-Tops $Id)) { if ([Drv098f]::Cls($h) -eq $GitFrameClass) { return $h } }; return [IntPtr]::Zero }
function Kid([IntPtr]$Parent, [int]$CtlId) {
    foreach ($c in [Drv098f]::Kids($Parent)) { if ([Drv098f]::GetDlgCtrlID($c) -eq $CtlId -and [Drv098f]::IsWindowVisible($c)) { return $c } }
    return [IntPtr]::Zero
}
function SendKey([IntPtr]$H, [int]$Vk) { [void][Drv098f]::Send($H, 0x0100, $Vk, 1, 10000); [void][Drv098f]::Send($H, 0x0101, $Vk, 0xC0000001, 10000) }
function Pump([IntPtr]$H) { [void][Drv098f]::Send($H, 0, 0, 0, 20000) }
function Snap([IntPtr]$H, [string]$Name) {
    $f = Join-Path $ShotDir ($Name + '.png')
    Pump $H; Start-Sleep -Milliseconds 300
    [void][Tc449]::RedrawWindow($H, [IntPtr]::Zero, [IntPtr]::Zero, 0x0001 -bor 0x0004 -bor 0x0080 -bor 0x0100) # INVALIDATE|ERASE|ALLCHILDREN|UPDATENOW
    Start-Sleep -Milliseconds 400
    $e = [Tc449]::Shot($H, $f)
    if ($e) { return "shot failed: $e" }
    return ('shot ' + (Split-Path $f -Leaf))
}
function GitProcs { return @(Get-CimInstance Win32_Process -Filter "Name='git.exe'" -ErrorAction SilentlyContinue | Where-Object { $_.ParentProcessId -in $Started }) }
function Dialog-Row([int]$Id, [IntPtr]$Frame, [string]$Name, [string]$Cmd, [string]$Theme) {
    $known = Get-Tops $Id
    Post-Cmd $Frame (Cid $Cmd)
    $w = Wait-NewWin $Id $known 6
    if ($w -eq [IntPtr]::Zero) { Row "DIALOG-$Name-$Theme" $Cmd 'FAIL' 'no window opened'; return }
    $d = WinDesc $w
    $s = Snap $w ("dlg_{0}_{1}" -f $Name, $Theme)
    if ($Name -eq 'options') {
        Out ("options geometry: " + [Tc449]::Geom($w, @([Drv098f]::Kids($w))))
        Out ("options screen shot: " + [Tc449]::ScreenShot($w, (Join-Path $ShotDir ("dlg_options_screen_{0}.png" -f $Theme))))
    }
    # Cancel (IDCANCEL) or close
    Post-Cmd $w 2; Start-Sleep -Milliseconds 400
    if ([Drv098f]::IsWindow($w) -and [Drv098f]::IsWindowVisible($w)) { [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 400 }
    $closed = -not ([Drv098f]::IsWindow($w) -and [Drv098f]::IsWindowVisible($w))
    Row "DIALOG-$Name-$Theme" $Cmd (V $closed) ("{0}; {1}; closed={2}" -f $s, (Tail $d 300), $closed)
}

# the entries of the command log (opened and closed again)
function Read-CommandLog([int]$Id, [IntPtr]$Frame) {
    $known = Get-Tops $Id
    Post-Cmd $Frame (Cid 'CM_COMMANDLOG')
    $lw = Wait-NewWin $Id $known 6
    if ($lw -eq [IntPtr]::Zero) { return $null }
    Pump $lw
    $lb = [IntPtr]::Zero
    foreach ($c in [Drv098f]::Kids($lw)) { if ([Drv098f]::Cls($c) -eq 'ListBox') { $lb = $c; break } }
    $items = if ($lb -ne [IntPtr]::Zero) { @([Tc449]::ListItems($lb)) } else { @() }
    Post-Cmd $lw 2; Start-Sleep -Milliseconds 300
    if ([Drv098f]::IsWindow($lw)) { [void][Drv098f]::PostMessageW($lw, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 300 }
    return , $items
}
# a patch (the text of a diff) was read: git diff / show with -U<n>
function Patch-Runs([string[]]$Items) { return @($Items | Where-Object { $_ -match ' git (diff|show) ' -and $_ -match ' -U\d' }) }
function Open-GitFromPanel([int]$Id, [IntPtr]$List) {
    $ke = [Tc449]::KeyMods($List, 0x47, $true, $true, $false, 8000)
    return $ke
}
# feature 466: the probe's own Git Client environment, set after Set-Config (the key is backed up
# before and restored whole after the run). The tester's saved tabs (OpenTabs) are set aside, so
# that no operation of the probe can reach a repository of the tester (461 incident), and the
# tester's Git path is removed; -PinDiff also
# fixes every stored diff option a diff window starts with and removes the saved diff placement, so
# that the row map of probe I2 does not depend on the tester's settings (466: DiffContext 2 made
# LINE-PLUS / LINE-MINUS fail).
function Set-GcProbeEnv([switch]$PinDiff) {
    $gk = "$RegKey\Settings\Plugins Configuration\GITCLIENT"
    foreach ($v in @('OpenTabs', 'OpenTabsActive')) { & cmd.exe /c "reg delete `"$gk`" /v $v /f >nul 2>&1" }
    # (466 review 1: a tester's Git path - once a 455 probe's slow-git wrapper left in a real key -
    # would run every Git call of the probe through it: the Git found on PATH, as by default)
    & cmd.exe /c "reg delete `"$gk\Options`" /v GitPath /f >nul 2>&1"
    $what = 'saved tabs set aside; GitPath removed'
    if ($PinDiff) {
        $pins = [ordered]@{ DiffContext = 3; DiffSideBySide = 0; DiffIgnoreWhitespace = 0; DiffShowWhitespace = 0; DiffTabWidth = 4 }
        foreach ($n in $pins.Keys) { & reg.exe add "$gk\Options" /v $n /t REG_DWORD /d $pins[$n] /f | Out-Null }
        & cmd.exe /c "reg delete `"$gk\Window`" /v DiffPlace /f >nul 2>&1"
        $what += '; diff options ' + (($pins.Keys | ForEach-Object { "{0}={1}" -f $_, $pins[$_] }) -join ' ') + '; DiffPlace removed'
    }
    & cmd.exe /c "reg query `"$gk`" /v OpenTabs >nul 2>&1"
    if ($LASTEXITCODE -eq 0) { throw 'Set-GcProbeEnv: OpenTabs is still there' }
    Out ("Probe environment: " + $what)
}
function Free-DriveLetter { foreach ($l in 'QRSTUVWXYZ'.ToCharArray()) { if (-not (Test-Path ("{0}:\" -f $l))) { return [string]$l } }; return $null }
