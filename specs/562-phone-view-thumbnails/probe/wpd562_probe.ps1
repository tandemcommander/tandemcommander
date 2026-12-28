<#
.SYNOPSIS
    Feature 562 probe: large folders, F3, Enter and thumbnails of the Portable Devices panel on the simulated
    device (specs/562-phone-view-thumbnails/contracts/fake-device.md). No real device is listed or opened: the
    variable TC_WPD_FAKE_DEVICE is set for every start of the program.

.DESCRIPTION
    Everything is in %TEMP%\tc562\probe (also the program's own TEMP) and is removed at the end; the program is a copy of
    the PORTABLE Debug edition with its own settings. MUST run through tools\run_on_hidden_desktop.ps1.
    "gap" = the longest time the main window did not answer WM_NULL; "hung" = IsHungAppWindow said so.
      LIST-SLOW        Enter on a folder of -Files files, 20 ms per request: answers all the time, all files shown
      LIST-NOBULK      the same without the bulk interface (300 files)
      LIST-GAP         the bulk answer leaves objects out: they are asked one by one, all files shown
      LIST-BULKHANG    the bulk request never answers: after a while one by one, all files shown
      CANCEL-*         a listing is cancelled (slow answers, and a request that never returns in open, enum, props, bulk;
                       -C = the driver obeys Cancel): free within 5 s, the panel as before, then a folder and a disk open
      REFRESH-CANCEL   a cancelled refresh keeps the complete listing; the next refresh reads
      PATH-CANCEL      the path typed in Change Directory, cancelled
      GONE-LIST        the device is lost during a listing: a message, the panel is usable
      ROOT-HANG        the device does not answer while the list of devices is read
      VIEW-*           F3: whole read-only copy of the right name; changed file; cancel; broken transfers; odd names
      OPEN-*           Enter and a double-click start the program of the type with a read-only copy; nothing changes on the device
      THUMB-*          the Thumbnails view: previews drawn, icons elsewhere, no request for a picture's content; slow, endless and
                       broken previews; TILES asks for none
      EXIT-HUNG        the program ends while a request does not return
      COPY-HANG        a copy from and to the device with a request that never returns, cancelled
      BOTH             a slow thumbnail in one panel, a listing in the other
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Exe, [string]$Label, [string[]]$Only, [int]$Files = 3000, [int]$Limit = 600, [string]$Pictures, [switch]$Portable, [string]$RowsFile, [string]$Part)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like $_ }).Count -gt 0) }
if ((Split-Path -Leaf (Split-Path -Parent $Exe)) -notlike '*_portable') { Write-Output 'REFUSED: needs the portable edition (a *_portable build folder)'; exit 97 }
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path -like ($env:TEMP + '\tc562\probe' + $Part + '\*') }).Count) { Write-Output 'REFUSED: a copy of this probe already runs'; exit 99 }
. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $PSScriptRoot '..\..\..\tools\probe_capture.ps1')
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices; using System.Threading;
public static class W562
{
    [DllImport("user32.dll")] static extern bool IsHungAppWindow(IntPtr h);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint t, out IntPtr r);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern uint RegisterWindowMessageW(string s);
    static Thread thread; static volatile bool stop; static long gap; static int hung;
    // how long the window leaves a message unanswered; an unanswered one is counted until it is answered
    public static void Start(IntPtr h)
    {
        stop = false; gap = 0; hung = 0;
        thread = new Thread(delegate() {
            var since = System.Diagnostics.Stopwatch.StartNew();
            while (!stop)
            {
                IntPtr r;
                if (IsHungAppWindow(h)) hung++;
                if (SendMessageTimeoutW(h, 0, IntPtr.Zero, IntPtr.Zero, 0, 500, out r) != IntPtr.Zero) { if (since.ElapsedMilliseconds > gap) gap = since.ElapsedMilliseconds; since.Restart(); }
                else if (since.ElapsedMilliseconds > gap) { gap = since.ElapsedMilliseconds; if (gap > 1500) Stacks(h); }
                Thread.Sleep(50);
            }
        });
        thread.IsBackground = true; thread.Start();
    }
    // diagnostics only (TC562_GAPSTACKS = the file): what the threads do while the window does not answer; once per program
    static uint looked; static uint seen;
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
    static void Stacks(IntPtr h)
    {
        string f = Environment.GetEnvironmentVariable("TC562_GAPSTACKS"); GetWindowThreadProcessId(h, out seen);
        if (string.IsNullOrEmpty(f) || seen == looked) return;
        looked = seen;
        var i = new System.Diagnostics.ProcessStartInfo(@"C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\cdb.exe", "-pv -p " + seen + " -logo \"" + f + "." + seen + ".txt\" -c \"~*kn 40; qd\"");
        i.UseShellExecute = false; i.CreateNoWindow = true;
        try { System.Diagnostics.Process.Start(i); } catch { }
    }
    public static long Stop() { stop = true; thread.Join(2000); return gap; }
    public static long Gap() { return gap; }
    public static int Hung() { return hung; }
    [StructLayout(LayoutKind.Sequential)] struct R { public int l, t, r, b; }
    [StructLayout(LayoutKind.Sequential)] struct P { public int x, y; }
    [StructLayout(LayoutKind.Sequential)] struct M { public IntPtr h; public uint m; public IntPtr w, l; public uint t; public P p; }
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out R r);
    [DllImport("user32.dll")] static extern bool PeekMessageW(out M m, IntPtr h, uint a, uint b, uint f);
    [DllImport("user32.dll")] static extern bool PostThreadMessageW(uint t, uint m, IntPtr w, IntPtr l);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int v, uint f);
    [DllImport("user32.dll")] static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern IntPtr SetThreadDpiAwarenessContext(IntPtr c);
    static int tried = 0;
    // the wait window asks where the mouse is when it is clicked (559): its Close button is moved under the mouse
    public static bool Close(IntPtr h)
    {
        SetThreadDpiAwarenessContext((IntPtr)(-4));
        M m; PeekMessageW(out m, IntPtr.Zero, 0x8000, 0x8000, 1); PostThreadMessageW(GetCurrentThreadId(), 0x8000, IntPtr.Zero, IntPtr.Zero);
        R r; if (!PeekMessageW(out m, IntPtr.Zero, 0x8000, 0x8000, 1) || !GetWindowRect(h, out r)) return false;
        int dx = new int[] { 30, 20, 12, 45 }[tried % 4], dy = new int[] { 32, 14, 22, 8 }[tried / 4 % 4]; tried++;
        SetWindowPos(h, IntPtr.Zero, m.p.x - (r.r - r.l - dx), m.p.y - dy, 0, 0, 0x15);
        return PostMessageW(h, 0xA1, (IntPtr)20, (IntPtr)((m.p.y << 16) | (m.p.x & 0xFFFF)));
    }
}
'@
$Root = $TempRoot + '\tc562\probe' + $Part # -Part: rows that share nothing can run at the same time, each part in a folder of its own
$WaitClass = 'SalamanderSaveBits'
$Storage = 'pd:\TC Fake Device\Internal storage'
$Cls = 'HKCU:\Software\Classes'
$Rng = New-Object Random 562

function PutBytes([string]$p, [byte[]]$b) { [IO.File]::WriteAllBytes($LP + $p, $b) }
function PutText([string]$p, [string]$t) { [IO.File]::WriteAllText($LP + $p, $t, (New-Object Text.ASCIIEncoding)) }
function RandBytes([int]$n) { $b = New-Object byte[] $n; $Rng.NextBytes($b); return , $b }
function Hash([string]$p) { if (-not [IO.File]::Exists($LP + $p)) { return '<missing>' }; return [BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash([IO.File]::ReadAllBytes($LP + $p))) }
function Picture([string]$p, [string]$Color, [int]$w = 320, [int]$h = 240) {
    $b = New-Object Drawing.Bitmap $w, $h; $g = [Drawing.Graphics]::FromImage($b); $g.Clear([Drawing.Color]::FromName($Color)); $g.Dispose()
    $m = New-Object IO.MemoryStream; $b.Save($m, [Drawing.Imaging.ImageFormat]::Png); $b.Dispose(); PutBytes $p $m.ToArray()
}
# how the device behaves from now on; '' = quick and healthy
function Control([string]$t) { [IO.File]::WriteAllText($Ctl, ($t -replace ';', "`r`n") + "`r`n# " + [Guid]::NewGuid()); Start-Sleep -Milliseconds 60 }
function Requests([string]$what) { if (-not [IO.File]::Exists($LogF)) { return @() }; $fs = [IO.File]::Open($LogF, 'Open', 'Read', 'ReadWrite'); $r = New-Object IO.StreamReader $fs; $t = $r.ReadToEnd(); $r.Dispose(); return @($t -split "`r`n" | Where-Object { $_ -and ($_ -split ' ', 4)[2] -eq $what }) }
function Tree-Hash([string]$d) { return ((@(Get-ChildItem -LiteralPath ($LP + $d) -Recurse -File -Force | Sort-Object FullName | ForEach-Object { $_.Name + '=' + $_.Length + '=' + $_.LastWriteTimeUtc.Ticks }) -join ';').GetHashCode()) }
# the names of the left (or right) panel, '' when the program does not say
function Items([int]$Id, [int]$Side = 0) {
    if ([IO.File]::Exists($DumpF)) { [IO.File]::Delete($DumpF) }
    $lists = @([Drv098f]::Kids((Get-Main $Id)) | Where-Object { [Drv098f]::Cls($_) -eq 'SalamanderItemsBox' -and [Drv098f]::IsWindowVisible($_) })
    [void][Drv098f]::PostMessageW([Drv098f]::GetParent($lists[$Side]), [W562]::RegisterWindowMessageW('TandemCommander.TreeProbe454'), [IntPtr]10, [IntPtr]::Zero)
    for ($i = 0; $i -lt 100; $i++) {
        Start-Sleep -Milliseconds 50
        if ([IO.File]::Exists($DumpF)) {
            $t = ''; try { $t = [IO.File]::ReadAllText($DumpF) } catch { continue }
            if ($t -match "END\r\n$") {
                $script:HeapOk = ($t -match "(?m)^Q\t1\t")
                return @($t -split "`r`n" | Where-Object { $_.StartsWith("R`t") } | ForEach-Object { $h = ($_ -split "`t")[5]; $b = New-Object byte[] ($h.Length / 2); for ($k = 0; $k -lt $b.Length; $k++) { $b[$k] = [Convert]::ToByte($h.Substring(2 * $k, 2), 16) }; $Utf8.GetString($b) })
            }
        }
    }
    return @('<no answer>')
}
function Others([int]$Id) { return @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass }) }
function WaitWins([int]$Id) { return @(Others $Id | Where-Object { [Drv098f]::Cls($_) -eq $WaitClass }) }
function PostKey([int]$Id, [int]$Vk, [int]$Side = 0) {
    $lists = @([Drv098f]::Kids((Get-Main $Id)) | Where-Object { [Drv098f]::Cls($_) -eq 'SalamanderItemsBox' -and [Drv098f]::IsWindowVisible($_) }); $l = $lists[$Side]
    [void][Drv098f]::PostMessageW($l, 0x0100, [IntPtr]$Vk, [IntPtr]1); [void][Drv098f]::PostMessageW($l, 0x0101, [IntPtr]$Vk, [IntPtr]0xC0000001)
}
function Down([int]$Id, [int]$n) { Key $Id 0x24; for ($i = 0; $i -lt $n; $i++) { Key $Id 0x28 } }
# TRUE = the main thread takes posted messages again (sent ones it answers also while it waits for the device). 563: the wait
# window goes away at the press, so that it is gone does not mean that the program is free
function Free-Ask([int]$Id) {
    if ([IO.File]::Exists($DumpF)) { [IO.File]::Delete($DumpF) }
    $lists = @([Drv098f]::Kids((Get-Main $Id)) | Where-Object { [Drv098f]::Cls($_) -eq 'SalamanderItemsBox' -and [Drv098f]::IsWindowVisible($_) })
    if ($lists.Count) { [void][Drv098f]::PostMessageW([Drv098f]::GetParent($lists[0]), [W562]::RegisterWindowMessageW('TandemCommander.TreeProbe454'), [IntPtr]10, [IntPtr]::Zero) }
}
function Free-Answered { if (-not [IO.File]::Exists($DumpF)) { return $false }; try { return [IO.File]::ReadAllText($DumpF) -match "END\r\n$" } catch { return $false } }
# waits until the program has no wait window, no box and answers for 1.2 s; -Cancel presses Close of the wait window
# after so many ms; boxes are answered by OK and recorded. Returns Ms (from the start or from the first press), Waits, Boxes
function Settle([int]$Id, [double]$Seconds, [int]$Cancel = -1, [string]$Until = '') {
    $r = @{ Ms = -1; FirstWait = -1; Shown = @{}; Boxes = @(); Pressed = 0 }; $sw = [Diagnostics.Stopwatch]::StartNew(); $quiet = $null; $zero = 0; $asked = $false; $free = $false
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        if (-not (Test-Alive $Id)) { $r.Boxes += 'THE PROGRAM ENDED'; return $r }
        $w = Others $Id; $main = Get-Main $Id
        if (-not $w.Count -and [Drv098f]::IsWindowEnabled($main) -and [Drv098f]::Send($main, 0, 0, 0, 100)) {
            if (-not $asked) { Free-Ask $Id; $asked = $true }
            if (-not $free) { $free = Free-Answered; if (-not $free) { Start-Sleep -Milliseconds 40; continue } }
            if ($null -eq $quiet) { $quiet = $sw.ElapsedMilliseconds }
            if ($sw.ElapsedMilliseconds - $quiet -ge 1200) { $r.Ms = $quiet - $zero; return $r }
        }
        else {
            $quiet = $null; if ($free) { $asked = $free = $false }
            foreach ($h in $w) {
                if ([Drv098f]::Cls($h) -eq $WaitClass) {
                    if ($r.FirstWait -lt 0) { $r.FirstWait = $sw.ElapsedMilliseconds }
                    $r.Shown[[Drv098f]::Txt($h)] = 1
                    if ($Cancel -ge 0 -and $sw.ElapsedMilliseconds -ge $Cancel) { if (-not $r.Pressed) { $zero = $sw.ElapsedMilliseconds }; $r.Pressed++; [void][W562]::Close($h); Start-Sleep -Milliseconds 150 }
                    continue
                }
                $d = WinDesc $h; if ($d -match $FatalRx) { $r.Boxes += ('FATAL ' + $d); return $r }
                $b = Buttons $h; if (-not $b.Count) { continue }
                if (-not [Drv098f]::IsWindowEnabled($h)) { continue }
                Start-Sleep -Milliseconds 300; if (-not [Drv098f]::IsWindow($h)) { continue }
                $only = ($b.Count -eq 1 -and [Drv098f]::GetDlgCtrlID($b[0]) -eq 2)
                if ($only) { if ($Cancel -ge 0 -and $sw.ElapsedMilliseconds -ge $Cancel) { if (-not $r.Pressed) { $zero = $sw.ElapsedMilliseconds }; $r.Pressed++; Click $b[0]; Start-Sleep -Milliseconds 300 }; continue }
                $r.Boxes += (WinDesc $h)
                $ok = @($b | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) })[0]; if (-not $ok) { $ok = $b[0] }; Click $ok; Start-Sleep -Milliseconds 300
            }
        }
        Start-Sleep -Milliseconds 40
    }
    return $r
}
function Start-562([string]$Left, [string]$Right) {
    $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'T562', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $Right), '-p', '1') -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    Start-Sleep -Milliseconds 1500; $script:AtStart = Settle $p.Id 60
    if ($AtStart.Boxes.Count -or $AtStart.Shown.Count) { Out ("at the start of the program: $($AtStart.Boxes -join ' || ') $($AtStart.Shown.Keys -join ' / ')") }
    return $p.Id
}
# TC562_REPEAT = how many times each wanted row runs (it stops at the first FAIL, or when the file 'stop' lies beside the folder of the probe):
# to look for what happens rarely
function Run562([string]$Case, [scriptblock]$Setup, [scriptblock]$Act, [string]$DevPath = $Storage) {
    if (-not (Want $Case)) { return }
    # (the blocks of a row see the variables of this function: its names must not be those of a row - '$n' once made every listing one file long)
    $rep562Times = [Math]::Max(1, [int]$env:TC562_REPEAT); $rep562Rows = $Rows.Count
    for ($rep562 = 0; $rep562 -lt $rep562Times -and -not [IO.File]::Exists("$Root.stop") -and -not @($Rows | Select-Object -Skip $rep562Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count; $rep562++) { Run562One $Case $Setup $Act $DevPath }
}
function Run562One([string]$Case, [scriptblock]$Setup, [scriptblock]$Act, [string]$DevPath) {
    if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path -notlike ($Root + '\*') }).Count) { Out 'note: another copy of the program runs on this computer (not touched)' }
    $script:Dev = "$Root\$Case\dev"; $script:Disk = "$Root\$Case\disk"; $script:Ctl = "$Root\$Case\control.txt"; $script:LogF = "$Root\$Case\log.txt"; $script:DumpF = "$Root\$Case\dump.txt"; $tmp = "$Root\$Case\temp"; $script:Tmp = $tmp
    NewDir $Dev; NewDir $Disk; NewDir $tmp; $oldTemp = $env:TEMP; $oldTmp = $env:TMP
    $id = 0; $before = Reports
    try {
        Control ''; & $Setup $Dev
        $env:TC_WPD_FAKE_DEVICE = $Dev; $env:TC_WPD_FAKE_CONTROL = $Ctl; $env:TC_WPD_FAKE_LOG = $LogF; $env:TC_PROBE_TREE_DUMP = $DumpF; $env:TEMP = $tmp; $env:TMP = $tmp
        [IO.File]::WriteAllBytes("$Root\TC\settings\tandemcommander.reg", $script:Base) # each row starts from the same settings (the view of the panels is saved)
        $id = Start-562 $DevPath $Disk
        if ($DevPath -like '*Internal storage*' -and [Drv098f]::Txt((Get-Main $id)) -notlike '*Internal storage*') { Out "${Case}: the panel did not open the device at the start: '$([Drv098f]::Txt((Get-Main $id)))'; its requests: $(([IO.File]::ReadAllText($LogF) -replace '\s+', ' '))" }
        $env:TEMP = $oldTemp; $env:TMP = $oldTmp
        $r = & $Act $id
        if ($r.Id0) { $id = 0 }
        Row $Case 'RUN' (V $r.Ok) $r.Facts
        if ($id) { $h = $null; $h = Items $id; if (-not $script:HeapOk) { Row $Case 'HEAP' 'FAIL' 'the debug heap is damaged or the panel did not answer' }; Control ''; End-Row $Case $id $null $before; $id = 0 }
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        $env:TEMP = $oldTemp; $env:TMP = $oldTmp
        if ($id) { if (Test-Alive $id) { Kill-Mine $id } }
        try { [IO.Directory]::Delete("$LP$Root\$Case", $true) } catch { Get-ChildItem -LiteralPath "$Root\$Case" -Recurse -File -Force -ErrorAction SilentlyContinue | ForEach-Object { $_.Attributes = 'Normal' }; try { [IO.Directory]::Delete("$LP$Root\$Case", $true) } catch { Out ("fixture of ${Case}: " + $_.Exception.Message) } }
    }
}
function Many([string]$d, [int]$n) { NewDir $d; for ($i = 1; $i -le $n; $i++) { [IO.File]::WriteAllBytes(("{0}{1}\IMG_{2:0000}.jpg" -f $LP, $d, $i), [byte[]](1, 2, 3)) } }
function Txt($s) { return ($s.Shown.Keys -join ' / ') }
function Bx($s) { if ($s.Boxes.Count) { return ($s.Boxes -join ' || ') }; return 'none' }

# ---- the program of the test type ".tc562": writes down what it was given and stays for a moment
function Reg-Type {
    $script:OpenF = "$Root\opened.txt"; if ([IO.File]::Exists($OpenF)) { [IO.File]::Delete($OpenF) }
    PutText "$Root\open562.ps1" 'param($p,$o) $i=New-Object IO.FileInfo $p; $h=[BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash([IO.File]::ReadAllBytes($p))); [IO.File]::WriteAllText("$o.t", (@($i.Name,$i.IsReadOnly,$h,$p) -join "|"), [Text.Encoding]::UTF8); [IO.File]::Move("$o.t",$o)'
    [void](New-Item -Path "$Cls\.tc562" -Force -Value 'tc562file'); [void](New-Item -Path "$Cls\tc562file\shell\open\command" -Force -Value ('powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "{0}" "%1" "{1}"' -f "$Root\open562.ps1", $OpenF))
}
function Opened([int]$s) {
    $w = [Diagnostics.Stopwatch]::StartNew(); while ($w.Elapsed.TotalSeconds -lt $s -and -not [IO.File]::Exists($OpenF)) { Start-Sleep -Milliseconds 100 }
    if (-not [IO.File]::Exists($OpenF)) { return @{ Name = '<nothing started>'; ReadOnly = ''; Hash = ''; Path = '' } }
    Start-Sleep -Milliseconds 100; $f = [IO.File]::ReadAllText($OpenF) -split '\|'; [IO.File]::Delete($OpenF); return @{ Name = $f[0]; ReadOnly = $f[1]; Hash = $f[2]; Path = $f[3] }
}
# how many separate areas of the color the left panel shows (runs along the rows of the picture, joined where they touch)
function Colored([int]$Id, [string]$Color, [string]$Save = '') {
    $b = [TcProbeCapture]::Client((Get-LeftList $Id)); if ($null -eq $b) { return -1 }
    $c = [Drawing.Color]::FromName($Color); $n = 0; $prev = @()
    for ($y = 0; $y -lt $b.Height; $y += 4) {
        $runs = @(); $start = -1
        for ($x = 0; $x -le $b.Width; $x += 4) {
            $hit = $false; if ($x -lt $b.Width) { $q = $b.GetPixel($x, $y); $hit = ([Math]::Abs($q.R - $c.R) + [Math]::Abs($q.G - $c.G) + [Math]::Abs($q.B - $c.B)) -lt 60 }
            if ($hit -and $start -lt 0) { $start = $x } elseif (-not $hit -and $start -ge 0) { if ($x - $start -ge 16) { $runs += , @($start, $x) }; $start = -1 }
        }
        foreach ($r in $runs) { if (-not @($prev | Where-Object { $_[0] -lt $r[1] -and $_[1] -gt $r[0] }).Count) { $n++ } }
        $prev = $runs
    }
    if ($Pictures -and $Save) { NewDir $Pictures; $b.Save("$Pictures\$Save.png", [Drawing.Imaging.ImageFormat]::Png) }
    $b.Dispose(); return $n
}

# ---- the settings of the copy
$keyBefore = 'n/a'
function KeyHash { $f = "$Root\key.reg"; & cmd.exe /c "reg export `"$RegKey`" `"$f`" /y >nul 2>&1"; if ($LASTEXITCODE -ne 0) { return 'absent' }; $h = Hash $f; [IO.File]::Delete($f); return $h }
function Set-Line([string]$File, [string]$Key, [string]$Name, [string]$Line) {
    $l = New-Object Collections.ArrayList; foreach ($x in ([IO.File]::ReadAllText($File, [Text.Encoding]::Unicode) -split "`r`n")) { [void]$l.Add($x) }
    $i = $l.IndexOf('[' + $Key + ']'); if ($i -lt 0) { [void]$l.Add('[' + $Key + ']'); [void]$l.Add($Line); [void]$l.Add('') }
    else { for ($j = $i + 1; $j -lt $l.Count -and $l[$j]; $j++) { if ($l[$j].StartsWith('"' + $Name + '"=')) { $l.RemoveAt($j); break } }; $l.Insert($i + 1, $Line) }
    [IO.File]::WriteAllText($File, ($l -join "`r`n"), [Text.Encoding]::Unicode)
}
$saved = @{}; foreach ($n in 'TC_WPD_FAKE_DEVICE', 'TC_WPD_FAKE_CONTROL', 'TC_WPD_FAKE_LOG', 'TC_PROBE_TREE_DUMP') { $saved[$n] = [Environment]::GetEnvironmentVariable($n) }
$nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir "$Root\TC"; NewDir "$Root\first"; $keyBefore = KeyHash
    & robocopy.exe (Split-Path -Parent $Exe) "$Root\TC" /E /NFL /NDL /NJH /NJS /NP /XD Intermediate saltests settings /XF *.pdb *.ilk *.lib *.exp | Out-Null
    $Exe = "$Root\TC\tandemcommander.exe"
    $ProbeStart = Get-Date
    Out "wpd562_probe $Label, $(Get-Date -Format 'yyyy-MM-dd HH:mm'), files $Files"
    $env:TC_WPD_FAKE_DEVICE = "$Root\first"
    $p = Start-Process -FilePath $Exe -ArgumentList @('-l', ('"{0}"' -f "$Root\first"), '-r', ('"{0}"' -f "$Root\first")) -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p; $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { [void](Serve $p.Id 2 @(1, 7)); Start-Sleep -Milliseconds 200 }
    [void](Serve $p.Id 10 @(1, 7)); [void][Drv098f]::PostMessageW((Get-Main $p.Id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    $sw.Restart(); while ($sw.Elapsed.TotalSeconds -lt 30 -and (Test-Alive $p.Id)) { [void](Serve $p.Id 2 @(1, 6)) }; Stop-Tc $p.Id
    $sf = "$Root\TC\settings\tandemcommander.reg"; $ck = 'HKEY_CURRENT_USER\Software\Tandem Commander\Settings\Configuration'
    Set-Line $sf $ck 'Language' '"Language"="english.slg"'; Set-Line $sf "$ck\Confirmation" 'Close Salamander' '"Close Salamander"=dword:00000000'
    Set-Line $sf $ck 'Reload Environment Variables' '"Reload Environment Variables"=dword:00000000' # else a change elsewhere gives the copy the real %TEMP%

    $script:Base = [IO.File]::ReadAllBytes($sf)
    if (-not $RowsFile) { $RowsFile = Join-Path $PSScriptRoot 'rows562.ps1' }; . $RowsFile # (563 brings rows of its own)
}
catch { Row 'PROBE' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    foreach ($n in $saved.Keys) { [Environment]::SetEnvironmentVariable($n, $saved[$n]) }
    foreach ($k in "$Cls\.tc562", "$Cls\tc562file") { if (Test-Path $k) { Remove-Item -Path $k -Recurse -Force } }
    $keyAfter = KeyHash; Row 'REGISTRY' 'CHECK' (V ($keyAfter -eq $keyBefore)) "the installed edition's key is as before $($keyAfter -eq $keyBefore); test type removed $(-not (Test-Path "$Cls\.tc562"))"
    try { [IO.Directory]::Delete($LP + $Root, $true) } catch { Out ('fixture: ' + $_.Exception.Message) }
    # Windows writes down when a disk of the computer is stuck for more than 30 s (seen: 31 s and 48 s): rows then fail for nothing
    # (the simulated device is a folder of that disk, and the program waits for the disk too)
    foreach ($e in @(Get-WinEvent -FilterHashtable @{ LogName = 'Microsoft-Windows-Ntfs/Operational'; Id = 147; StartTime = $ProbeStart } -ErrorAction SilentlyContinue)) { Out "note: until $($e.TimeCreated.ToString('HH:mm:ss')) a disk of this computer was stuck for more than 30 s (NTFS event 147)" }
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ("Rows: PASS {0}, FAIL {1}. Left running {2}; fixture removed {3}" -f @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count, $nf, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)))
}
exit $nf
