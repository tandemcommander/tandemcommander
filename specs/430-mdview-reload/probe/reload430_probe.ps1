<#
.SYNOPSIS
    Feature 430 probe: the Markdown Viewer reads its file again (View > Refresh, F5, command 116),
    watches it with Automatic refresh (command 117, global, off by default, stored as AutoRefresh),
    and every rebuild of the page keeps the vertical scroll offset.

.DESCRIPTION
    Fixture %TEMP%\tc430\files: a_long.md (300 numbered paragraphs), b_other.md. The page is
    scrolled by posted wheel notches (feature 408 measured that the engine takes them on the hidden
    desktop). Evidence of two kinds:
      - the Debug seam TC_MDVIEW_PROBE_SCROLL_LOG (a file the viewer appends lines to: "read <y>",
        "navigate <v>", "restore <y>", "after <y>" = the offset read back after the restore,
        "reload ok|same|fail ...", "box <err>", "watch on|off|failed|broke", "change");
      - PrintWindow captures of the client area (the right 40 px - the scroll bar, whose thumb
        changes with the document's length - left out): text above the appended end must stay
        pixel for pixel where it was.
    A build without the feature (the "before" run) has no seam and no commands 116/117: its rows
    FAIL, and its SCHEME row shows the page back at the top (the pixel negative control).
    Rows: OPEN SCROLL F5 SCHEME RAPID SOURCE AUTO-OFF AUTO BURST RENAME NEIGHBOUR SAME LOCKED
    GONE RECREATE CLAMP TWO-WIN, END; CFG (the stored value), second start: PERSIST.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
if (-not ('Rl430' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
public static class Rl430
{
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern IntPtr GetMenu(IntPtr h);
    [DllImport("user32.dll")] public static extern uint GetMenuState(IntPtr m, uint id, uint flags);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }

    public static Bitmap Client(IntPtr wnd, string saveAs)
    {
        RECT wr; GetWindowRect(wnd, out wr);
        RECT cr; GetClientRect(wnd, out cr);
        POINT o = new POINT(); ClientToScreen(wnd, ref o);
        int w = wr.Right - wr.Left, h = wr.Bottom - wr.Top;
        using (var bmp = new Bitmap(w, h, PixelFormat.Format32bppArgb))
        {
            using (var g = Graphics.FromImage(bmp)) { IntPtr dc = g.GetHdc(); PrintWindow(wnd, dc, 2); g.ReleaseHdc(dc); }
            var c = bmp.Clone(new Rectangle(o.X - wr.Left, o.Y - wr.Top, cr.Right, cr.Bottom), PixelFormat.Format32bppArgb);
            if (saveAs != null) { try { c.Save(saveAs, ImageFormat.Png); } catch { } }
            return c;
        }
    }
    static int Diff(Color a, Color b) { return Math.Abs(a.R - b.R) + Math.Abs(a.G - b.G) + Math.Abs(a.B - b.B); }
    // pixels that differ between two captures, the right 'skip' px left out
    public static int Changed(Bitmap a, Bitmap b, int skip)
    {
        int n = 0, w = Math.Min(a.Width, b.Width) - skip, h = Math.Min(a.Height, b.Height);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) if (Diff(a.GetPixel(x, y), b.GetPixel(x, y)) > 40) n++;
        return n;
    }
    public static void Wheel(IntPtr h, int sx, int sy, int delta) { PostMessageW(h, 0x020A, (IntPtr)((delta & 0xFFFF) << 16), (IntPtr)((sy << 16) | (sx & 0xFFFF))); }
    public static bool Checked(IntPtr wnd, uint id) { IntPtr m = GetMenu(wnd); if (m == IntPtr.Zero) return false; uint s = GetMenuState(m, id, 0); return s != 0xFFFFFFFF && (s & 8) != 0; }
    public static bool HasItem(IntPtr wnd, uint id) { IntPtr m = GetMenu(wnd); return m != IntPtr.Zero && GetMenuState(m, id, 0) != 0xFFFFFFFF; }
}
'@
}

$Root = $TempRoot + '\tc430'
$Files = $Root + '\files'
$SeamDir = $Root + '\seam'
$Seam = $SeamDir + '\scroll.log'
$Doc = $Files + '\a_long.md'
$Other = $Files + '\b_other.md'
$Utf8NoBom = New-Object Text.UTF8Encoding($false)
$CM_REFRESH = 116; $CM_AUTO = 117; $CM_SOURCE = 101; $CM_NEXT = 210; $CM_PREV = 211

function In-Fixture([string]$Path) { if (-not $Path.StartsWith($Root + '\')) { throw "outside the fixture: $Path" } }
function Put-Text([string]$Path, [string]$Text) { In-Fixture $Path; [IO.File]::WriteAllText($LP + $Path, $Text, $Utf8NoBom) }
function Add-Text([string]$Path, [string]$Text) { In-Fixture $Path; [IO.File]::AppendAllText($LP + $Path, $Text, $Utf8NoBom) }
function Seam-Lines {
    if (-not [IO.File]::Exists($Seam)) { return @() }
    for ($i = 0; $i -lt 5; $i++) {
        try {
            $fs = New-Object IO.FileStream($Seam, 'Open', 'Read', 'ReadWrite')
            $sr = New-Object IO.StreamReader($fs, $Utf8NoBom)
            $t = $sr.ReadToEnd(); $sr.Close()
            return @($t -split "`r`n" | Where-Object { $_ -ne '' })
        }
        catch { Start-Sleep -Milliseconds 50 }
    }
    return @()
}
function Mark { return @(Seam-Lines).Count }
function Since([int]$M) { $l = @(Seam-Lines); if ($l.Count -le $M) { return @() }; return @($l[$M..($l.Count - 1)]) }
# waits until a line after mark M matches the pattern; returns the elapsed ms or -1
function Wait-Seam([int]$M, [string]$Rx, [double]$Seconds) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        if (@(Since $M | Where-Object { $_ -match $Rx }).Count) { return [int]$sw.ElapsedMilliseconds }
        Start-Sleep -Milliseconds 25
    }
    return -1
}
function Count([string[]]$L, [string]$Rx) { return @($L | Where-Object { $_ -match $Rx }).Count }
function Num([string[]]$L, [string]$Key) {   # the last number of the last line "<Key> <n>"
    $m = @($L | Where-Object { $_ -match ('^' + $Key + ' ([0-9.]+)$') })
    if (-not $m.Count) { return $null }
    return [double]($m[-1] -replace ('^' + $Key + ' '), '')
}
function Show([string[]]$L) { return (($L | Select-Object -Last 14) -join ' | ') }
function Shot([IntPtr]$W, [string]$Tag) {
    $png = $null; if ($OutFile) { $png = [IO.Path]::Combine([IO.Path]::GetDirectoryName($OutFile), ('shot_{0}_{1}.png' -f $Label, $Tag)) }
    return [Rl430]::Client($W, $png)
}
function Render-Kid([IntPtr]$W) {
    foreach ($k in [Drv098f]::Kids($W)) { if ([Drv098f]::Cls($k) -eq 'Chrome_RenderWidgetHostHWND') { return $k } }
    return [IntPtr]::Zero
}
function Open-Viewer([int]$Id, [int]$Downs) {
    Key $Id 0x24
    for ($i = 0; $i -lt $Downs; $i++) { Key $Id 0x28 }
    Start-Sleep -Milliseconds 400
    $w = Open-ByCmd $Id 742 20
    if ($w -eq [IntPtr]::Zero -or [Drv098f]::Txt($w) -notlike '*Markdown Viewer*') { return [IntPtr]::Zero }
    [void][Rl430]::SetWindowPos($w, [IntPtr]::Zero, 0, 0, 1200, 900, 0x0014)
    Start-Sleep -Milliseconds 5000
    return $w
}
function Scroll-Down([IntPtr]$Rk, [int]$Notches) {
    $o = New-Object Rl430+POINT; [void][Rl430]::ClientToScreen($Rk, [ref]$o)
    for ($i = 0; $i -lt $Notches; $i++) { [Rl430]::Wheel($Rk, $o.X + 400, $o.Y + 300, -120); Start-Sleep -Milliseconds 120 }
    Start-Sleep -Milliseconds 1200
}
# "read y" and "after y" of one rebuild: the offset before and the offset after the restore
function Kept([string[]]$L) {
    $r = Num $L 'read'; $a = Num $L 'after'
    return [pscustomobject]@{ Read = $r; After = $a; Ok = ($null -ne $r) -and ($null -ne $a) -and ($r -gt 0) -and ([Math]::Abs($a - $r) -lt 1.0) }
}
function Msg-Box([int]$Id) {
    foreach ($h in @(Get-Tops $Id)) { if ([Drv098f]::Cls($h) -eq '#32770') { return $h } }
    return [IntPtr]::Zero
}

$para = (1..300 | ForEach-Object { "Paragraph $_ of the long document, with enough words to fill a part of the line." }) -join "`n`n"
$docText = "# Long document`n`n" + $para + "`n"
$backup = Join-Path $env:TEMP 'tc430_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $Files; NewDir $SeamDir
    Set-Config
    # the option's default: the stored value is absent before the first start
    $pre = (& cmd.exe /c "reg query `"$RegKey`" /s /f AutoRefresh /v /e 2>nul") -join ' '
    if ($pre -match 'AutoRefresh\s+REG_DWORD') { throw "a stored AutoRefresh exists before the first start: $pre" }
    Put-Text $Doc $docText
    Put-Text $Other "# Other`n`nThe second file.`n"
    Out ("reload430_probe (feature 430) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; desktop {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, [DeskLib098]::Name())
    Out ''

    $env:TC_MDVIEW_PROBE_SCROLL_LOG = $Seam
    $id = 0; $before = Reports
    try {
        $id = Start-Tc $Files
        [void](Serve $id 10)
        $w = Open-Viewer $id 1
        if ($w -eq [IntPtr]::Zero) { Row 'OPEN' 'RUN' 'FAIL' 'no Markdown Viewer window' }
        else {
            $rk = Render-Kid $w
            $items = [Rl430]::HasItem($w, $CM_REFRESH) -and [Rl430]::HasItem($w, $CM_AUTO)
            $l0 = Seam-Lines
            Row 'OPEN' 'RUN' (V (($rk -ne [IntPtr]::Zero) -and $items)) ("render widget {0}; menu has Refresh and Automatic Refresh {1}; seam so far: {2}" -f $rk, $items, (Show $l0))
            $sTop = Shot $w 'top'
            Scroll-Down $rk 15
            $s0 = Shot $w 'scrolled'
            $moved = [Rl430]::Changed($sTop, $s0, 40)
            Row 'SCROLL' 'RUN' (V ($moved -gt 2000)) ("pixels changed by 15 wheel notches: {0}" -f $moved)

            # ---- F5: append below, refresh: the new text is read, the view stays
            $m = Mark
            Add-Text $Doc "`nAPPENDED BY F5 ROW.`n"
            Post-Cmd $w $CM_REFRESH
            [void](Wait-Seam $m '^after ' 5)
            Start-Sleep -Milliseconds 600
            $L = Since $m
            $k = Kept $L
            $s1 = Shot $w 'f5'
            $px = [Rl430]::Changed($s0, $s1, 40)
            $len = Num $L 'reload ok f5'
            Row 'F5' 'RUN' (V ($k.Ok -and ($px -le 30) -and ($null -ne $len) -and ($len -gt $docText.Length))) ("offset read {0} -> after {1}; decoded length {2} (fixture {3}); pixels changed {4}; seam: {5}" -f $k.Read, $k.After, $len, $docText.Length, $px, (Show $L))

            # ---- PAGEF5 (review 1, SHOULD): the key F5 where the focus usually is - inside the page
            # (the render widget lives in the browser process: the key reaches the viewer only through
            # the engine's AcceleratorKeyPressed and the key map of webglue.cpp); FRAMEF5: the key to
            # the frame (the window's accelerator table)
            # control of PAGEF5 first: F9 (Color Scheme, in the same key map since 021) posted the same
            # way - when it does nothing either, posted keys do not reach the engine's accelerator
            # event on this desktop (measured: they do not) and PAGEF5 is NOT DRIVEN (a person's check)
            $m = Mark
            [void][Rl430]::PostMessageW($rk, 0x0100, [IntPtr]0x78, [IntPtr]0x00430001)
            [void][Rl430]::PostMessageW($rk, 0x0101, [IntPtr]0x78, [IntPtr]([int]0xC0430001))
            [void](Wait-Seam $m '^after ' 4)
            Start-Sleep -Milliseconds 500
            $f9 = Count (Since $m) '^navigate '
            if ($f9 -gt 0) { Post-Cmd $w $CM_PREV; $m = Mark; [void](Wait-Seam $m '^after ' 4); Start-Sleep -Milliseconds 500 }
            foreach ($case in @(@('PAGEF5', $rk), @('FRAMEF5', $w))) {
                $m = Mark
                [void][Rl430]::PostMessageW($case[1], 0x0100, [IntPtr]0x74, [IntPtr]0x003F0001)
                [void][Rl430]::PostMessageW($case[1], 0x0101, [IntPtr]0x74, [IntPtr]([int]0xC03F0001))
                [void](Wait-Seam $m '^after ' 5)
                Start-Sleep -Milliseconds 500
                $L = Since $m
                $k = Kept $L
                $verdict = V (((Count $L '^reload ok f5') -eq 1) -and $k.Ok)
                if ($case[0] -eq 'PAGEF5' -and $verdict -eq 'FAIL' -and $f9 -eq 0) { $verdict = 'NOT DRIVEN' }
                Row $case[0] 'RUN' $verdict ("posted F5 to {0}: reloads {1}; read {2} after {3}{4}" -f $case[1], (Count $L '^reload ok f5'), $k.Read, $k.After, $(if ($case[0] -eq 'PAGEF5') { "; control F9 posted to the page: $f9 rebuilds" } else { '' }))
            }
            $s1 = Shot $w 'f5keys'

            # ---- SCHEME: next and back - both rebuilds keep the offset; the page is where it was
            $m = Mark
            Post-Cmd $w $CM_NEXT
            [void](Wait-Seam $m '^after ' 5)
            Start-Sleep -Milliseconds 400
            $k1 = Kept (Since $m)
            $m2 = Mark
            Post-Cmd $w $CM_PREV
            [void](Wait-Seam $m2 '^after ' 5)
            Start-Sleep -Milliseconds 600
            $k2 = Kept (Since $m2)
            $s2 = Shot $w 'scheme'
            $px = [Rl430]::Changed($s1, $s2, 40)
            Row 'SCHEME' 'RUN' (V ($k1.Ok -and $k2.Ok -and ($px -le 30))) ("scheme next: read {0} after {1}; back: read {2} after {3}; pixels changed against before {4}; seam: {5}" -f $k1.Read, $k1.After, $k2.Read, $k2.After, $px, (Show (Since $m)))

            # ---- RAPID: three rebuilds at once - one read, the offset of before the first
            $m = Mark
            Post-Cmd $w $CM_NEXT; Post-Cmd $w $CM_NEXT; Post-Cmd $w $CM_NEXT
            [void](Wait-Seam $m '^after ' 6)
            Start-Sleep -Milliseconds 800
            $La = Since $m
            $m2 = Mark
            Post-Cmd $w $CM_PREV; Post-Cmd $w $CM_PREV; Post-Cmd $w $CM_PREV
            [void](Wait-Seam $m2 '^after ' 6)
            Start-Sleep -Milliseconds 800
            $Lb = Since $m2
            $ka = Kept $La; $kb = Kept $Lb
            $s3 = Shot $w 'rapid'
            $px = [Rl430]::Changed($s1, $s3, 40)
            Row 'RAPID' 'RUN' (V ((Count $La '^read ') -eq 1) -and ((Count $Lb '^read ') -eq 1) -and $ka.Ok -and $kb.Ok -and ($px -le 30)) ("3 x next: reads {0}, navigations {1}, restores {2}, {3} -> {4}; 3 x back: reads {5}, {6} -> {7}; pixels changed {8}" -f (Count $La '^read '), (Count $La '^navigate '), (Count $La '^restore '), $ka.Read, $ka.After, (Count $Lb '^read '), $kb.Read, $kb.After, $px)

            # ---- SOURCE: View Source and back
            $m = Mark
            Post-Cmd $w $CM_SOURCE
            [void](Wait-Seam $m '^after ' 5)
            Start-Sleep -Milliseconds 600
            $Ls = Since $m
            $ks = Kept $Ls
            $title = [Drv098f]::Txt($w)
            $m2 = Mark
            Post-Cmd $w $CM_SOURCE
            [void](Wait-Seam $m2 '^after ' 5)
            Start-Sleep -Milliseconds 600
            $kr = Kept (Since $m2)
            $clampOk = ($null -ne $ks.After) -and ($ks.After -gt 0) -and ($ks.After -le $ks.Read + 1)
            Row 'SOURCE' 'RUN' (V ($clampOk -and ($title -like '*[Source]*') -and $kr.Ok)) ("source: read {0} after {1} (title '{2}'); back: read {3} after {4}" -f $ks.Read, $ks.After, (Esc $title), $kr.Read, $kr.After)
            $s4 = Shot $w 'afterSource'

            # ---- the other rebuilds (review 1, NOTE): Page Width (Wide 221, back to Normal 220),
            # Follow System Theme (108 twice), Load Remote Images (115 twice) - each there and back
            # keeps the offset (the first step may clamp: a wider page is shorter)
            # the user's stored Page Width may be any level: Normal first (no rebuild when it is one)
            $m = Mark; Post-Cmd $w 220; [void](Wait-Seam $m '^after ' 3); Start-Sleep -Milliseconds 500
            foreach ($case in @(@('WIDTH', 221, 220), @('FOLLOWSYS', 108, 108), @('REMOTEIMG', 115, 115))) {
                $s4 = Shot $w ('before' + $case[0])
                $m = Mark
                Post-Cmd $w $case[1]
                [void](Wait-Seam $m '^after ' 5)
                Start-Sleep -Milliseconds 500
                $ka = Kept (Since $m)
                $m2 = Mark
                Post-Cmd $w $case[2]
                [void](Wait-Seam $m2 '^after ' 5)
                Start-Sleep -Milliseconds 600
                $kb = Kept (Since $m2)
                $sx = Shot $w ('back' + $case[0])
                $px = [Rl430]::Changed($s4, $sx, 40)
                $okA = ($null -ne $ka.Read) -and ($ka.Read -gt 0) -and ($null -ne $ka.After) -and ($ka.After -gt 0) -and ($ka.After -le $ka.Read + 1)
                $back = ($ka.Ok -and $kb.Ok -and ($px -le 30)) -or ((-not $ka.Ok) -and $kb.Ok) # a clamped first step cannot come back pixel-exact
                Row $case[0] 'RUN' (V ($okA -and $back)) ("there: read {0} after {1}; back: read {2} after {3}; pixels against before {4}" -f $ka.Read, $ka.After, $kb.Read, $kb.After, $px)
            }

            # ---- AUTO-OFF: the default - nothing watched, an append does nothing
            $m = Mark
            $chk = [Rl430]::Checked($w, $CM_AUTO)
            Add-Text $Doc "`nAPPENDED WHILE OFF.`n"
            Start-Sleep -Milliseconds 1800
            $L = Since $m
            $all = Seam-Lines
            Row 'AUTO-OFF' 'RUN' (V ((-not $chk) -and ((Count $all '^watch on') -eq 0) -and ((Count $L '^reload|^change') -eq 0))) ("menu checked {0}; 'watch on' since start {1}; after an append: {2}" -f $chk, (Count $all '^watch on'), (Show $L))

            # ---- AUTO: switch on, append: a reload within 1.5 s, the view stays
            $m = Mark
            Post-Cmd $w $CM_AUTO
            [void](Wait-Seam $m '^watch on' 3)
            $chk = [Rl430]::Checked($w, $CM_AUTO)
            $s5 = Shot $w 'autoBefore'
            $m2 = Mark
            Add-Text $Doc "`nAPPENDED AUTOMATICALLY.`n"
            $ms = Wait-Seam $m2 '^reload ok auto' 4
            [void](Wait-Seam $m2 '^after ' 4)
            Start-Sleep -Milliseconds 600
            $L = Since $m2
            $k = Kept $L
            $s6 = Shot $w 'auto'
            $px = [Rl430]::Changed($s5, $s6, 40)
            Row 'AUTO' 'RUN' (V ($chk -and ($ms -ge 250) -and ($ms -le 1500) -and $k.Ok -and ($px -le 30))) ("checked {0}; reload {1} ms after the write; read {2} after {3}; pixels changed {4}; seam: {5}" -f $chk, $ms, $k.Read, $k.After, $px, (Show $L))

            # ---- BURST: 10 appends 100 ms apart -> one reload
            $m = Mark
            for ($i = 1; $i -le 10; $i++) { Add-Text $Doc "`nBurst line $i.`n"; Start-Sleep -Milliseconds 100 }
            Start-Sleep -Milliseconds 2000
            $L = Since $m
            Row 'BURST' 'RUN' (V (((Count $L '^reload ok auto') -eq 1) -and ((Count $L '^change') -ge 2))) ("notifications {0}, reloads {1}: {2}" -f (Count $L '^change'), (Count $L '^reload ok auto'), (Show $L))

            # ---- RENAME: an editor's save by a temporary file renamed over the open file
            $m = Mark
            $tmp = $Files + '\a_long.md.tmp~'
            Put-Text $tmp ([IO.File]::ReadAllText($LP + $Doc, $Utf8NoBom) + "`nSAVED BY RENAME.`n")
            # a real null (PowerShell passes $null as "" to a string parameter: "invalid path")
            [IO.File]::Replace($tmp, $Doc, [NullString]::Value)
            [void](Wait-Seam $m '^reload ok auto' 4)
            Start-Sleep -Milliseconds 800
            $L = Since $m
            Row 'RENAME' 'RUN' (V ((Count $L '^reload ok auto') -eq 1)) ("seam: {0}" -f (Show $L))

            # ---- NEIGHBOUR: another file of the folder changes -> nothing
            $m = Mark
            Put-Text ($Files + '\c_neighbour.txt') 'x'
            Add-Text ($Files + '\c_neighbour.txt') 'y'
            Start-Sleep -Milliseconds 1500
            $L = Since $m
            Row 'NEIGHBOUR' 'RUN' (V ((Count $L '^change|^reload') -eq 0)) ("seam: {0}" -f (Show $L))

            # ---- SAME: only the time stamp changes -> read, no rebuild
            $m = Mark
            [IO.File]::SetLastWriteTime($LP + $Doc, (Get-Date).AddMinutes(-5))
            [void](Wait-Seam $m '^reload ' 4)
            Start-Sleep -Milliseconds 500
            $L = Since $m
            Row 'SAME' 'RUN' (V (((Count $L '^reload same') -eq 1) -and ((Count $L '^navigate') -eq 0))) ("seam: {0}" -f (Show $L))

            # ---- LOCKED: a write, then the file held without sharing for 750 ms -> retried, no box
            $m = Mark
            Add-Text $Doc "`nWRITTEN BEFORE THE LOCK.`n"
            $fs = [IO.File]::Open($LP + $Doc, 'Open', 'ReadWrite', 'None')
            Start-Sleep -Milliseconds 750
            $fs.Close()
            [void](Wait-Seam $m '^reload ok auto' 4)
            Start-Sleep -Milliseconds 800
            $L = Since $m
            $box = Msg-Box $id
            Row 'LOCKED' 'RUN' (V (((Count $L '^reload fail 32 auto') -ge 1) -and ((Count $L '^reload ok auto') -eq 1) -and ((Count $L '^box') -eq 0) -and ($box -eq [IntPtr]::Zero))) ("failed tries {0}, reloads {1}, boxes {2}: {3}" -f (Count $L '^reload fail'), (Count $L '^reload ok auto'), (Count $L '^box'), (Show $L))

            # ---- GONE: deleted -> 1 + 3 tries, then one box; the content stays
            $m = Mark
            $sG0 = Shot $w 'goneBefore'
            [IO.File]::Delete($LP + $Doc)
            $sw = [Diagnostics.Stopwatch]::StartNew(); $box = [IntPtr]::Zero
            while ($sw.Elapsed.TotalSeconds -lt 5 -and $box -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100; $box = Msg-Box $id }
            $boxMs = [int]$sw.ElapsedMilliseconds
            Start-Sleep -Milliseconds 400
            $L = Since $m
            $txt = if ($box -ne [IntPtr]::Zero) { FullText $box } else { '' }
            $sG1 = $null
            if ($box -ne [IntPtr]::Zero) { Click-Ok $box; Start-Sleep -Milliseconds 600 }
            $sG1 = Shot $w 'goneAfter'
            $px = [Rl430]::Changed($sG0, $sG1, 40)
            Row 'GONE' 'RUN' (V (((Count $L '^reload fail 2 auto') -eq 4) -and ((Count $L '^box 2') -eq 1) -and ($txt -like '*could not be read again*') -and ($px -le 30))) ("tries {0}, box after {1} ms: '{2}'; page pixels changed {3}; seam: {4}" -f (Count $L '^reload fail'), $boxMs, (Tail $txt 120), $px, (Show $L))

            # ---- RECREATE: the file comes back -> read again
            $m = Mark
            Put-Text $Doc ($docText + "`nRECREATED.`n")
            [void](Wait-Seam $m '^reload ok auto' 4)
            [void](Wait-Seam $m '^after ' 4)
            Start-Sleep -Milliseconds 600
            $L = Since $m
            $k = Kept $L
            Row 'RECREATE' 'RUN' (V (((Count $L '^reload ok auto') -eq 1) -and $k.Ok)) ("read {0} after {1}; seam: {2}" -f $k.Read, $k.After, (Show $L))

            # ---- CLAMP: the file shortened below the offset -> the page at its new end, not the top
            $m = Mark
            $short = "# Short`n`n" + ((1..60 | ForEach-Object { "Short paragraph $_." }) -join "`n`n") + "`n"
            Put-Text $Doc $short
            [void](Wait-Seam $m '^after ' 4)
            Start-Sleep -Milliseconds 600
            $L = Since $m
            $r = Num $L 'read'; $a = Num $L 'after'
            Row 'CLAMP' 'RUN' (V (($null -ne $r) -and ($null -ne $a) -and ($a -gt 0) -and ($a -lt $r - 1))) ("offset read {0} -> after {1} (clamped by the shorter page); seam: {2}" -f $r, $a, (Show $L))
            Put-Text $Doc $docText
            Start-Sleep -Milliseconds 1500

            # ---- TWO-WIN: a second window; the option switched in one applies to both
            $w2 = Open-Viewer $id 2
            if ($w2 -eq [IntPtr]::Zero) { Row 'TWO-WIN' 'RUN' 'FAIL' 'no second viewer window' }
            else {
                $c1 = [Rl430]::Checked($w, $CM_AUTO); $c2 = [Rl430]::Checked($w2, $CM_AUTO)
                $m = Mark
                Post-Cmd $w2 $CM_AUTO
                Start-Sleep -Milliseconds 1200
                $off1 = [Rl430]::Checked($w, $CM_AUTO); $off2 = [Rl430]::Checked($w2, $CM_AUTO)
                $Loff = Since $m
                $m2 = Mark
                Add-Text $Doc "`nAPPENDED WHILE OFF AGAIN.`n"
                Start-Sleep -Milliseconds 1500
                $Lquiet = Since $m2
                $m3 = Mark
                Post-Cmd $w $CM_AUTO
                Start-Sleep -Milliseconds 1200
                $on1 = [Rl430]::Checked($w, $CM_AUTO); $on2 = [Rl430]::Checked($w2, $CM_AUTO)
                $Lon = Since $m3
                $ok = $c1 -and $c2 -and (-not $off1) -and (-not $off2) -and ((Count $Loff '^watch off') -eq 2) -and ((Count $Lquiet '^reload|^change') -eq 0) -and $on1 -and $on2 -and ((Count $Lon '^watch on') -eq 2)
                Row 'TWO-WIN' 'RUN' (V $ok) ("on at open {0}/{1}; off from window 2: {2}/{3}, 'watch off' {4}, quiet append {5}; on from window 1: {6}/{7}, 'watch on' {8}" -f $c1, $c2, $off1, $off2, (Count $Loff '^watch off'), (Count $Lquiet '^reload|^change'), $on1, $on2, (Count $Lon '^watch on'))
                [void][Drv098f]::PostMessageW($w2, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
                Start-Sleep -Milliseconds 1500
            }

            # ---- LOADRACE (review 1, MUST): a rebuild while the previous page is still loading -
            # post a scheme change, spin d ms, post the change back; the next F5 reads the offset,
            # which must still be the one of before. Statistical: the window is a few ms wide.
            $mb = Mark
            Post-Cmd $w $CM_REFRESH
            [void](Wait-Seam $mb '^after ' 5)
            Start-Sleep -Milliseconds 500
            $base = Num (Since $mb) 'after'
            if ($null -eq $base -or $base -lt 1) { Scroll-Down $rk 15; $mb = Mark; Post-Cmd $w $CM_REFRESH; [void](Wait-Seam $mb '^after ' 5); Start-Sleep -Milliseconds 500; $base = Num (Since $mb) 'after' }
            $fails = 0; $hits = 0; $res = @()
            foreach ($d in @(0, 2, 4, 6, 8, 10, 12, 3, 5, 7, 9, 11, 0, 2, 4, 6, 8, 10, 12, 3, 5, 7, 9, 11, 6, 6, 6, 6, 8, 8, 8, 8, 4, 4, 4, 4, 15, 20, 25, 30)) {
                $m = Mark
                Post-Cmd $w $CM_NEXT
                $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalMilliseconds -lt $d) { }
                Post-Cmd $w $CM_PREV
                Start-Sleep -Milliseconds 1500
                $L1 = Since $m
                if ((Count $L1 '^navigate ') -ge 2 -and (Count $L1 '^read ') -eq 1) { $hits++ } # the second rebuild came while loading
                $m2 = Mark
                Post-Cmd $w $CM_REFRESH
                [void](Wait-Seam $m2 '^read ' 5)
                Start-Sleep -Milliseconds 700
                $now = Num (Since $m2) 'read'
                if ($null -eq $now -or [Math]::Abs($now - $base) -ge 1) {
                    $fails++
                    $res += ('d={0}: {1} [{2}]' -f $d, $now, (($L1 | ForEach-Object { ($_ -split ' ')[0] }) -join ','))
                    $mm = Mark; Post-Cmd $w $CM_REFRESH; [void](Wait-Seam $mm '^after ' 5); Start-Sleep -Milliseconds 500
                    $cur = Num (Since $mm) 'after'
                    if ($null -eq $cur -or $cur -lt 1) { Scroll-Down $rk 15; $mm = Mark; Post-Cmd $w $CM_REFRESH; [void](Wait-Seam $mm '^after ' 5); Start-Sleep -Milliseconds 500; $cur = Num (Since $mm) 'after' }
                    $base = $cur
                }
            }
            Row 'LOADRACE' 'RUN' (V (($fails -eq 0) -and ($null -ne $base))) ("40 pairs of rebuilds; second during the load {0} times; offset lost {1} times (base {2}){3}" -f $hits, $fails, $base, $(if ($res.Count) { ': ' + ($res -join ' ; ') } else { '' }))
            [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
            Start-Sleep -Milliseconds 1500
        }
    }
    catch { Row 'FIRST' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'FIRST' $id $null $before } }

    # ---- CFG: the option was left on - the plug-in stored it at exit
    $q = (& cmd.exe /c "reg query `"$RegKey`" /s /f AutoRefresh /v /e 2>nul") -join ' '
    Row 'CFG' 'RUN' (V ($q -match 'AutoRefresh\s+REG_DWORD\s+0x1')) ("stored: {0}" -f (Tail $q 160))

    # ---- second start: the stored option is in force at once
    $id = 0; $before = Reports
    try {
        $id = Start-Tc $Files
        [void](Serve $id 10)
        $m = Mark
        $w = Open-Viewer $id 1
        if ($w -eq [IntPtr]::Zero) { Row 'PERSIST' 'RUN' 'FAIL' 'no Markdown Viewer window' }
        else {
            $chk = [Rl430]::Checked($w, $CM_AUTO)
            $m2 = Mark
            Add-Text $Doc "`nAPPENDED AFTER A RESTART.`n"
            $ms = Wait-Seam $m2 '^reload ok auto' 4
            $L = Since $m
            Row 'PERSIST' 'RUN' (V ($chk -and ((Count $L '^watch on') -eq 1) -and ($ms -ge 0))) ("checked {0}; reload {1} ms after the write; seam: {2}" -f $chk, $ms, (Show $L))
            [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
            Start-Sleep -Milliseconds 1500
        }
    }
    catch { Row 'SECOND' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'SECOND' $id $null $before } }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    Remove-Item Env:\TC_MDVIEW_PROBE_SCROLL_LOG -ErrorAction SilentlyContinue
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    if ($OutFile -and [IO.File]::Exists($Seam)) { try { Copy-Item -LiteralPath $Seam -Destination ([IO.Path]::Combine([IO.Path]::GetDirectoryName($OutFile), ('seam_{0}.log' -f $Label))) -Force } catch { } }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
