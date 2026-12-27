<#
.SYNOPSIS
    Feature 559 probe: the server with the target folder stops answering during an unpack by an external program.

.DESCRIPTION
    Runs on a hidden desktop (tools\run_on_hidden_desktop.ps1) in one running copy of the program; the helpers come from
    specs\557-mark-without-freeze\probe\mark557_probe.ps1. The target is \\127.0.0.1\<disk>$, reached through smbfreeze.py (a relay on another
    port), which passes nothing on while a flag file exists. "gap" = the longest time the main window did not answer.
      F-<r>-<w>[-P]   <r>: cwd = a command without $(TargetPath), tp = with it, 7z = the predefined 7-Zip. The silence begins <w>: ok = right
                      before OK of the dialog, run = a third of the files is there, mark = the unpacker has ended, move = the move has begun.
                      After 6 s (-Stacks: the stack of the main thread is written then) Cancel is pressed until the program is free; the server
                      answers again after -Silence seconds. PASS = gap <= 1000 ms, a window with a text and Cancel is there, the program is free
                      within 5 s of Cancel, a local unpack works during the silence, and no PACK* folder is left 30 s after the server is back.
                      -P: the other panel shows the target; it is read again after the unpack, which is a wait of its own with its own Cancel: free within 10 s
      B-<r>-<w>       the same silence for 5 s and nobody cancels: all files are there and marked, no message
      Q-<r>           Cancel during the silence and the program is closed: its window is gone within 5 s and the program can be started again, all during the
                      silence; Windows keeps the old process (exit code 259) until its call to the server ends: it must be gone when the server is back
      COPY-<w>        the panel copies the files to the server, <w> = ok, run: "gap" as above for 6 s, then Cancel; whether the main window can be used
                      during the silence and when the window of the copy is gone
      PANEL           the panel shows a folder of the server and is read again during the silence. The main window does not answer then (the panel is not whole);
                      PASS = the window "Reading directory" with its Close button is there and the program is free within 10 s of one click on it, twice in a
                      row; -back: the server answers again after 5 s and nobody cancels: read within 5 s. (Esc is not driven: no keyboard there)
      TREE            the same in the Tree view with five expanded folders: -1, -2 = read again during the silence and its Close button, -open = a folder is
                      opened by the Right key during the silence, -back = nobody cancels and all is there again. "rows" (Debug build only) = of the panel
      WATCH           a panel shows a folder of the server that answers: a new file there makes it read again, and nothing is read while nothing happens
      LIFE            the program ends by itself, no crash report
#>
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label = '',
    [string[]]$Only,
    [int]$Files = 1500,
    [int]$Silence = 20,
    [int]$Port = 44559,
    [int]$Rounds = 1, # of the rows TREE
    [int]$Times = 1,  # the rows F are driven so many times
    [string]$Stacks = '',
    [string]$Cdb = 'C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\cdb.exe',
    [string]$SevenZip = 'C:\Program Files\7-Zip\7z.exe'
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path; $ExFat = ''
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
$t557 = [IO.File]::ReadAllText((Join-Path $PSScriptRoot '..\..\557-mark-without-freeze\probe\mark557_probe.ps1'))
Add-Type -TypeDefinition ([regex]::Match($t557, "(?s)Add-Type -TypeDefinition @'\r?\n(.*?)\r?\n'@").Groups[1].Value)
$from = $t557.IndexOf('$Root = $TempRoot'); $to = $t557.IndexOf('$backup = Join-Path')
. ([scriptblock]::Create($t557.Substring($from, $to - $from).Replace("'\tc557p'", "'\tc559\f'")))
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$Share = '\\127.0.0.1\' + $Root.Substring(0, 1) + '$'; $NetRoot = $Share + $Root.Substring(2)
$env:TC_PROBE_TREE_DUMP = "$Root\tree.txt"; $O = "$Root\o"; $NO = "$NetRoot\o"; $Flag = "$Root\freeze.flag"

function Add-Unpackers559 {
    $k = $RKey + '\Packers & Unpackers\Custom Unpackers'; if (-not (Test-Path $k)) { throw 'no list of unpackers in the registry' }
    foreach ($c in @(@('cwd', $Tar, '-xf "$(ArchiveFullName)"'), @('tp', $Tar, '-xf "$(ArchiveFullName)" -C "$(TargetPath)"'))) {
        $i = 1; while (Test-Path "$k\$i") { $i++ }; [void](New-Item "$k\$i"); $v = "$k\$i"
        foreach ($p in @(@('Type', 0), @('Support Long Names', 1), @('Need ANSI List', 0))) { Set-ItemProperty -LiteralPath $v -Name $p[0] -Value $p[1] -Type DWord }
        foreach ($p in @(@('Title', ('T557 ' + $c[0] + ' .')), @('Ext', '*.cwd'), @('Extract Command', $c[1]), @('Extract Arguments', $c[2]))) { Set-ItemProperty -LiteralPath $v -Name $p[0] -Value $p[1] -Type String }
    }
    foreach ($b in @('\Configuration\Packers & Unpackers\Predefined Packers', '\Packers & Unpackers\Predefined Packers')) {
        foreach ($q in (Get-ChildItem ($RKey + $b) -ErrorAction SilentlyContinue)) { if ((Get-ItemProperty -LiteralPath $q.PSPath -Name 'Packer UID' -ErrorAction SilentlyContinue).'Packer UID' -eq 13) { Set-ItemProperty -LiteralPath $q.PSPath -Name 'Packer Executable' -Value $SevenZip } }
    }
}
function Freeze { [IO.File]::WriteAllText($Flag, 'x'); $script:Since = [Diagnostics.Stopwatch]::StartNew() }
function Thaw { if ([IO.File]::Exists($Flag)) { $script:Ran = Unpackers; $script:At = [DateTime]::UtcNow; [IO.File]::Delete($Flag) } }
# what is left of a temporary folder; the times in seconds from the return of the server
function Left-There([string]$d) {
    $n = 0; $s = @()
    foreach ($t in [IO.Directory]::GetDirectories($d, 'PACK*')) {
        $all = @([IO.Directory]::GetFiles($t, '*', 'AllDirectories')); $n += $all.Count; $all = @($all | ForEach-Object { "$([IO.Path]::GetFileName($_)): $([W559]::Times($_, $script:At.ToFileTimeUtc()))" })
        $s += @([IO.Directory]::GetDirectories($t, '*', 'AllDirectories') | ForEach-Object { "folder $([IO.Path]::GetFileName($_)): $([W559]::Times($_, $script:At.ToFileTimeUtc()))" })
        $s += @($all | Sort-Object { [double](($_ -split 'changed ')[1] -replace ',', '.') } -Descending | Select-Object -First 4) # changed last
    }
    return "$($script:Ran) unpackers ran when the server came back; $n files, $($s -join ' / ')"
}
function Unpackers { return @(Get-Process tar, 7z -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $Tar -or $_.Path -eq $SevenZip }).Count }
function Wait-Unpacker([int]$ms = 60000) { $w = [Diagnostics.Stopwatch]::StartNew(); while ((Unpackers) -and $w.ElapsedMilliseconds -lt $ms) { Start-Sleep -Milliseconds 5 } }
function Temps([string]$d) { if ([IO.Directory]::Exists($d)) { return @([IO.Directory]::GetDirectories($d, 'PACK*')).Count } else { return 0 } }
function Wait-Temps([string]$d, [int]$s) { $w = [Diagnostics.Stopwatch]::StartNew(); while ((Temps $d) -and $w.Elapsed.TotalSeconds -lt $s) { Start-Sleep -Milliseconds 100 }; return $w.ElapsedMilliseconds }
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
public static class W559
{
    [StructLayout(LayoutKind.Sequential)] public struct R { public int l, t, r, b; }
    [StructLayout(LayoutKind.Sequential)] public struct P { public int x, y; }
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern uint RegisterWindowMessageW(string s);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out R r);
    [StructLayout(LayoutKind.Sequential)] struct M { public IntPtr h; public uint m; public IntPtr w, l; public uint t; public P p; }
    [DllImport("user32.dll")] static extern bool PeekMessageW(out M m, IntPtr h, uint a, uint b, uint f);
    [DllImport("user32.dll")] static extern bool PostThreadMessageW(uint t, uint m, IntPtr w, IntPtr l);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    // GetCursorPos is refused on the hidden desktop; a posted message carries the place
    static bool Mouse(out P p)
    {
        M m; PeekMessageW(out m, IntPtr.Zero, 0x8000, 0x8000, 1); PostThreadMessageW(GetCurrentThreadId(), 0x8000, IntPtr.Zero, IntPtr.Zero);
        bool ok = PeekMessageW(out m, IntPtr.Zero, 0x8000, 0x8000, 1); p = m.p; return ok;
    }
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int v, uint f);
    [DllImport("user32.dll")] static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("kernel32.dll")] static extern IntPtr OpenProcess(uint a, bool i, int id);
    [DllImport("kernel32.dll")] static extern bool GetExitCodeProcess(IntPtr h, out uint c);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [StructLayout(LayoutKind.Sequential)] struct IO { public ulong r, w, o, rb, wb, ob; }
    [DllImport("kernel32.dll")] static extern bool GetProcessIoCounters(IntPtr h, out IO c);
    public static long Calls(int id) // reads, writes and all other calls to disks up to now
    {
        IntPtr h = OpenProcess(0x1000, false, id); IO c; if (h == IntPtr.Zero) return -1;
        GetProcessIoCounters(h, out c); CloseHandle(h); return (long)(c.r + c.w + c.o);
    }
    [StructLayout(LayoutKind.Sequential)] struct B { public long c, a, w, h; public uint at; }
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateFileW(string n, uint a, uint s, IntPtr x, uint c, uint f, IntPtr t);
    [DllImport("kernel32.dll")] static extern bool GetFileInformationByHandleEx(IntPtr h, int k, out B b, int n);
    public static string Times(string p, long from)
    {
        IntPtr h = CreateFileW(p, 0x80, 7, IntPtr.Zero, 3, 0x02000000, IntPtr.Zero); B b; if (h == (IntPtr)(-1)) return "cannot be opened";
        bool ok = GetFileInformationByHandleEx(h, 0, out b, Marshal.SizeOf(typeof(B))); CloseHandle(h); if (!ok) return "?";
        return (System.IO.File.Exists(p) ? new System.IO.FileInfo(p).Length : 0) + " B, created " + ((b.c - from) / 1e7).ToString("F2") + ", written " + ((b.w - from) / 1e7).ToString("F2") + ", changed " + ((b.h - from) / 1e7).ToString("F2");
    }
    public static long ExitCode(int id) // 259 = it runs, -1 = there is none
    {
        IntPtr h = OpenProcess(0x1000, false, id); if (h == IntPtr.Zero) return -1;
        uint c; bool ok = GetExitCodeProcess(h, out c); CloseHandle(h); return ok ? (long)c : -1L;
    }
    [DllImport("user32.dll")] static extern IntPtr SetThreadDpiAwarenessContext(IntPtr c);
    static int tried = 0;
    public static string Last = "";
    // the window "Reading directory..." asks where the mouse is when it is clicked: its Close button is moved under the mouse, the mouse stays where it is
    public static bool Close(IntPtr h)
    {
        SetThreadDpiAwarenessContext((IntPtr)(-4)); // real pixels
        R r; P p; if (!GetWindowRect(h, out r) || !Mouse(out p)) { Last = "the place of the mouse is not known"; return false; }
        int dx = new int[] { 30, 20, 12, 45 }[tried % 4], dy = new int[] { 32, 14, 22, 8 }[tried / 4 % 4]; tried++; // where in the title the button is
        SetWindowPos(h, IntPtr.Zero, p.x - (r.r - r.l - dx), p.y - dy, 0, 0, 0x15);
        R n; GetWindowRect(h, out n); Last = "mouse " + p.x + "," + p.y + ", window " + n.l + "," + n.t + "-" + n.r + "," + n.b;
        return PostMessageW(h, 0xA1, (IntPtr)20, (IntPtr)((p.y << 16) | (p.x & 0xFFFF)));
    }
}
'@
function Extra { return @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass }) }
function Stack([string]$row) {
    if (-not $Stacks) { return }
    $s = & $Cdb -pv -p $id -y (Split-Path $Exe) -c '~0kc 60;qd' 2>&1 | Where-Object { $_ -match '!' -and $_ -notmatch '^(ntdll!Nt|\s*$)' } | ForEach-Object { ($_ -replace '^\s*[0-9a-f]+\s+', '').Trim() }
    [IO.File]::AppendAllText($Stacks, "== $row, $([int]$script:Since.Elapsed.TotalSeconds) s of silence`r`n" + (($s | Select-Object -First 45) -join "`r`n") + "`r`n")
}
# all threads
function Stacks-All([string]$row) {
    if (-not $Stacks) { return }
    $s = & $Cdb -pv -p $id -y (Split-Path $Exe) -c '~*kc 40;qd' 2>&1 | Where-Object { $_ -match '!|^\s*[.#]?\s*\d+\s+Id:' } | ForEach-Object { ($_ -replace '^\s*[0-9a-f]+\s+(?=\S+!)', '').Trim() }
    [IO.File]::AppendAllText($Stacks, "== all threads: $row`r`n" + ($s -join "`r`n") + "`r`n")
}
$open098 = ${function:Open-ByCmd}
function Open-ByCmd([int]$Id, [int]$C, [double]$Seconds = 10) {
    $h = & $open098 $Id $C $Seconds
    if ($h -eq [IntPtr]::Zero) { Stacks-All "command $C opened no window; the windows: $(@(Get-Tops $Id | ForEach-Object { WinDesc $_ }) -join ' | ')" }
    elseif ($C -eq 862 -and (Find-Ctl $h 210) -eq [IntPtr]::Zero) { Stacks-All "another window came instead of Change Directory: $(WinDesc $h) '$(FullText $h)'" }
    return $h
}
# until nothing but the main window is there and it answers, for 1.5 s (a window that says what is waited for comes after 1 s); presses Cancel, or the first button of a message
function Free-Program([int]$s) {
    $w = [Diagnostics.Stopwatch]::StartNew(); $quiet = $null; $said = @(); $script:Waits = 0; $wins = @{}
    while ($w.Elapsed.TotalSeconds -lt $s) {
        $e = Extra
        if (-not $e.Count -and [P557]::MonNow() -lt 100) { if ($null -eq $quiet) { $quiet = $w.ElapsedMilliseconds } elseif ($w.ElapsedMilliseconds - $quiet -gt 1500) { $script:Said = $said -join ' || '; return $quiet } }
        else {
            $quiet = $null
            foreach ($h in $e) {
                $b = Buttons $h; if (-not $b.Count) { $t = [Drv098f]::Txt($h); if ($t) { $script:Shown[$t] = 1; if (-not $wins.ContainsKey($h)) { $wins[$h] = 1; $script:Waits++; if ($script:Waits -gt 1) { Stack "WAIT $($script:Waits)" } }; [void][W559]::Close($h); $script:Closed++; Start-Sleep -Milliseconds 200 }; continue }
                if ($b.Count -eq 1 -and @([Drv098f]::Kids($h) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2477 }).Count) { $said += (FullText $h) }
                $c = @($b | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2 })[0]; if (-not $c) { $c = $b[0] }; if ([Drv098f]::IsWindowEnabled($c)) { Click $c }
            }
        }
        Start-Sleep -Milliseconds 40
    }
    Stacks-All 'NOT FREE'; $script:Said = $said -join ' || '; return -1
}
# rows of the left panel in the Tree view (the dump of feature 454; -1 = not a Debug build)
function Tree-Rows {
    $f = $env:TC_PROBE_TREE_DUMP; if ([IO.File]::Exists($f)) { [IO.File]::Delete($f) }
    [void][Drv098f]::PostMessageW([Drv098f]::GetParent((Get-LeftList $id)), [W559]::RegisterWindowMessageW('TandemCommander.TreeProbe454'), [IntPtr]10, [IntPtr]::Zero)
    for ($i = 0; $i -lt 40; $i++) { Start-Sleep -Milliseconds 50; if ([IO.File]::Exists($f)) { Start-Sleep -Milliseconds 100; return @([IO.File]::ReadAllLines($f) | Where-Object { $_.StartsWith("R`t") }).Count } }
    return -1
}
function Try-Row2([string]$c, [scriptblock]$b) { try { Try-Row $c $b } finally { Thaw } }
function Start-Row([string]$c, [string]$r, [string]$w) {
    $a = $(if ($r -eq '7z') { @("$Root\many.7z", 'arj', '*7-Zip*', '*Plugin*') } else { @("$Root\many.tar", 'cwd', "T557 $r .*", '') })
    $d = Case-Dir $c $a[0] $a[1] $Mark; $script:P = "$O\$c"; NewDir $P
    if ($w -eq 'ok') {
        # the same as Begin-Unpack, the silence begins between the dialog and its OK
        $real = ${function:Click-Ok}; function Click-Ok($dlg) { Freeze; & $real $dlg }
        Begin-Unpack $id $d "$NO\$c" $a[2] $a[3]; return
    }
    Begin-Unpack $id $d "$NO\$c" $a[2] $a[3]
    switch ($w) {
        'run' { [void][P557]::WaitFiles($P, [int]($Files / 3), 60000) }
        'mark' { [void][P557]::WaitFiles($P, $Files, 60000); Wait-Unpacker }
        'move' { $x = [Diagnostics.Stopwatch]::StartNew(); while (-not [IO.Directory]::Exists("$P\d0") -and $x.ElapsedMilliseconds -lt 60000) { [Threading.Thread]::Sleep(1) } }
    }
    Freeze
}

$backup = Join-Path $env:TEMP 'tc559\f_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $id = 0; $before = Reports; $t = [Diagnostics.Stopwatch]::StartNew(); $relay = $null
try {
    Drop $Root; NewDir $StartDir; NewDir $O; Set-Config
    Out ('freeze559_probe {0}: {1}, {2} files, silence {3} s' -f $Label, $Exe, $Files, $Silence)
    $src = "$Root\src"; for ($d = 0; $d -lt 8; $d++) { NewDir "$src\many\d$d" }; $x = [byte[]](1..200)
    for ($i = 0; $i -lt $Files; $i++) { [IO.File]::WriteAllBytes("$src\many\d$($i % 8)\f$i.txt", $x) }; NewDir "$src\few1"; WriteFile "$src\few1\f1.txt" 'x'
    foreach ($s in 'many', 'few1') { & $Tar -cf "$Root\$s.tar" -C "$src\$s" . }
    Push-Location "$src\many"; & $SevenZip a -t7z -mx0 "$Root\many.7z" '*' | Out-Null; Pop-Location
    $relay = Start-Process python -PassThru -WindowStyle Hidden -ArgumentList ('"{0}" {1} "{2}" 1500' -f (Join-Path $PSScriptRoot 'smbfreeze.py'), $Port, $Flag); Start-Sleep -Milliseconds 1200
    [void](New-SmbMapping -RemotePath $Share -TcpPort $Port -ErrorAction Stop)
    if (-not [IO.Directory]::Exists($NO)) { throw 'the fixture is not there through the relay' }
    if (-not (Test-Path ($RKey + '\Packers & Unpackers'))) { $id = Start-Tc $StartDir; Stop-Tc $id; $id = 0 }
    Add-Unpackers559
    $id = Start-Tc $StartDir
    foreach ($r in @('cwd', 'tp', '7z', 'tp-P') * $Times) {
        foreach ($w in 'ok', 'run', 'mark', 'move') {
            if ($r -eq 'cwd' -and $w -eq 'move') { continue }
            $c = "F-$r-$w"; $side = $r.EndsWith('-P'); $r2 = $r -replace '-P$', ''
            Try-Row2 $c {
                if ($side) { NewDir "$O\$c"; $s = $StartDir; Stop-Tc $id; $script:StartDir = "$NO\$c"; try { $script:id = Start-Tc $s } finally { $script:StartDir = $s }; for ($i = 0; $i -lt 100 -and (Extra).Count; $i++) { Start-Sleep -Milliseconds 200 } }
                Start-Row $c $r2 $w; Start-Sleep -Milliseconds 6000; Stack $c
                $texts = @(Extra | ForEach-Object { [Drv098f]::Txt($_) } | Where-Object { $_ }); $cancel = @(Extra | Where-Object { @(Buttons $_ | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2 }).Count }).Count -gt 0
                $free = Free-Program ([Math]::Max(3, $Silence - 9)); $m = $script:Said; $g = $(if ($free -ge 0) { [P557]::MonStop() } else { [P557]::MonNow() }); $second = '-'
                if ($free -ge 0) { $d2 = Case-Dir "$c-2" "$Root\few1.tar" 'cwd' $Mark; NewDir "$O\$c-2"; Begin-Unpack $id $d2 "$O\$c-2" 'T557 tp .*'; $m2 = End-Unpack $id 15; $second = [IO.File]::Exists("$O\$c-2\f1.txt") -and -not $m2 -and $script:Gap -le 1000 }
                $still = [IO.File]::Exists($Flag) -and $Since.Elapsed.TotalSeconds -lt $Silence; while ($Since.Elapsed.TotalSeconds -lt $Silence) { Start-Sleep -Milliseconds 100 }; Thaw
                if ($free -lt 0) { $g = [Math]::Max($g, [P557]::MonStop()); [P557]::MonStart((Get-Main $id)); $late = Free-Program 60; [void][P557]::MonStop() } else { $late = 0 }
                $ms = Wait-Temps $P 30; $k = Temps $P; $n = [P557]::Count($P, $Mark); if ($k) { $m += " LEFT: $(Left-There $P)" }
                Row $c 'RUN' (V ($g -le 1000 -and $cancel -and $free -ge 0 -and $free -le $(if ($side) { 10000 } else { 5000 }) -and $second -eq $true -and -not $k)) "gap $g ms; shown '$($texts -join ' / ')', Cancel there $cancel; free $free ms after Cancel; a local unpack meanwhile $second (silence still on $still); server back: PACK $k after $ms ms, files $($n[0]), marked $($n[1]); free then after $late ms; messages: $(Say $m)"
                Drop $P; Drop "$O\$c-2"
            }
        }
    }
    foreach ($r in 'cwd', 'tp', '7z') {
        foreach ($w in 'ok', 'run', 'mark', 'move') {
            if ($r -eq 'cwd' -and $w -eq 'move') { continue }
            $c = "B-$r-$w"
            Try-Row2 $c {
                Start-Row $c $r $w; while ($Since.Elapsed.TotalSeconds -lt 5) { Start-Sleep -Milliseconds 50 }; Thaw
                $m = End-Unpack $id 60; $g = $script:Gap; $k = Temps $P; $n = [P557]::Count($P, $Mark)
                Row $c 'RUN' (V ($g -le 1000 -and -not $k -and -not $m -and $n[0] -eq $Files -and $n[1] -eq $Files)) "gap $g ms; files $($n[0]), marked $($n[1]) of $Files; PACK $k; shown: $(Say (@($script:Shown.Keys) -join ' / ')); messages: $(Say $m)"; Drop $P
            }
        }
    }
    foreach ($r in 'cwd', 'tp') {
        $c = "Q-$r"
        Try-Row2 $c {
            Start-Row $c $r 'run'; Start-Sleep -Milliseconds 1500; $free = Free-Program 10; [void][P557]::MonStop(); $sw = [Diagnostics.Stopwatch]::StartNew()
            $win = Get-Main $id; $old = $id; [void][Drv098f]::PostMessageW($win, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); $dbg = $false; $gone = -1; $code = -1
            while ($sw.Elapsed.TotalSeconds -lt 15) {
                Start-Sleep -Milliseconds 50; if (-not (Test-Alive $id) -or -not (Extra).Count -and -not [Drv098f]::IsWindow($win)) { $gone = $sw.ElapsedMilliseconds; break }
                $h = @(Extra | Where-Object { (FullText $_) -match 'monitored handles|memory leaks' })[0]; if ($h) { $dbg = $true; $n7 = @(Buttons $h | Where-Object { @(7, 2, 1) -contains [Drv098f]::GetDlgCtrlID($_) })[0]; if ($n7) { Click $n7 } }
            }
            $froze = [IO.File]::Exists($Flag); $s2 = $false; $script:id = Start-Tc $StartDir; $s2 = (Get-Main $script:id) -ne [IntPtr]::Zero; $s2ms = $sw.ElapsedMilliseconds; $left = Test-Alive $old; $code = [W559]::ExitCode($old)
            Thaw; $w2 = [Diagnostics.Stopwatch]::StartNew(); while ((Test-Alive $old) -and $w2.Elapsed.TotalSeconds -lt 30) { Start-Sleep -Milliseconds 50 }; $end = -not (Test-Alive $old)
            Row $c 'RUN' (V ($free -ge 0 -and $gone -ge 0 -and $gone -le 5000 -and $froze -and $s2 -and $end)) "free $free ms after Cancel; closed during the silence (silence still on $froze): the window is gone after $gone ms, exit code $code; another copy of the program is there after $s2ms ms $s2; what Windows keeps of the old process until its call ends: $left, gone $($w2.ElapsedMilliseconds) ms after the server is back $end; box of the Debug build $dbg"
            if (-not $end) { Stop-Process -Id $old -Force }; Drop $P
        }
    }
    foreach ($w in 'ok', 'run') {
        $c = "COPY-$w"
        Try-Row2 $c {
            $script:P = "$O\$c"; NewDir $P; [void](Do-ChangeDir $id "$src\many"); Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 300
            $dlg = Open-ByCmd $id 727 15; if ($dlg -eq [IntPtr]::Zero) { throw 'Copy (727) opened no window' }
            [void][Drv098f]::SetText((Find-Ctl $dlg 210), "$NO\$c\", 5000); [P557]::MonStart((Get-Main $id)); $script:Shown = @{}
            if ($w -eq 'ok') { Freeze; Click-Ok $dlg } else { Click-Ok $dlg; [void][P557]::WaitFiles($P, [int]($Files / 3), 60000); Freeze }
            Start-Sleep -Milliseconds 6000; Stack $c; $texts = @(Extra | ForEach-Object { [Drv098f]::Txt($_) } | Where-Object { $_ }); $free = Free-Program ([Math]::Max(3, $Silence - 9)); $now = [P557]::MonNow(); $g = [Math]::Max($now, [P557]::MonStop())
            $on = $now -lt 1000 -and [Drv098f]::IsWindowEnabled((Get-Main $id)); while ($Since.Elapsed.TotalSeconds -lt $Silence) { Start-Sleep -Milliseconds 100 }; Thaw
            [P557]::MonStart((Get-Main $id)); $late = $(if ($free -lt 0) { Free-Program 60 } else { 0 }); [void][P557]::MonStop(); $n = [P557]::Count($P, $Mark)
            Row $c 'RUN' (V ($g -le 1000 -and ($free -ge 0 -or $on))) "gap $g ms; shown '$($texts -join ' / ')'; free $free ms after Cancel, the main window can be used $on; free then after $late ms; files $($n[0]); messages: $(Say $script:Said)"; Drop $P
        }
    }
    Try-Row2 'PANEL' {
        $script:P = "$O\PANEL"; NewDir $P; for ($i = 0; $i -lt 50; $i++) { WriteFile "$P\p$i.txt" 'x' }; [void](Do-ChangeDir $id "$NO\PANEL")
        foreach ($n in 1, 2) { # the second time what the first Cancel left behind would show
            [P557]::MonStart((Get-Main $id)); $script:Shown = @{}; $script:Closed = 0
            Freeze; Post-Cmd (Get-Main $id) 740; Start-Sleep -Milliseconds 6000; Stack "PANEL $n"; $texts = @(Extra | ForEach-Object { [Drv098f]::Txt($_) } | Where-Object { $_ })
            $free = Free-Program ([Math]::Max(3, $Silence - 9)); $g = [P557]::MonNow(); Thaw; $g = [Math]::Max($g, [P557]::MonStop()); $late = $(if ($free -lt 0) { Free-Program 60 } else { 0 }); $m = $script:Said
            Row "PANEL-$n" 'RUN' (V (($texts.Count -or $g -le 1000) -and $free -ge 0 -and $free -le 10000 -and $script:Waits -le 1)) "the main window did not answer for $g ms; after 6 s shown '$($texts -join ' / ')'; free $free ms after its Close button was pressed ($($script:Closed) times, $($script:Waits) windows; $([W559]::Last)); free then after $late ms; messages: $(Say $m)"
            Start-Sleep -Milliseconds 1500; [void](Do-ChangeDir $id "$NO\PANEL")
        }
        [P557]::MonStart((Get-Main $id)); $script:Shown = @{}; Freeze; Post-Cmd (Get-Main $id) 740; Start-Sleep -Milliseconds 5000; Thaw; $w = [Diagnostics.Stopwatch]::StartNew()
        while ([P557]::MonNow() -gt 100 -and $w.Elapsed.TotalSeconds -lt 60) { Start-Sleep -Milliseconds 20 }; $e = $w.ElapsedMilliseconds; $g = [P557]::MonStop(); Start-Sleep -Milliseconds 700; $x = @(Extra).Count
        Row 'PANEL-back' 'RUN' (V ($e -le 5000 -and -not $x)) "the server is back after 5 s, nobody cancels: read $e ms later, the main window did not answer for $g ms; windows left $x"
        [void](Do-ChangeDir $id $StartDir); Drop $P
    }
    Try-Row2 'TREE' {
        $script:P = "$O\TREE"; NewDir $P; foreach ($d in 0..5) { NewDir "$P\e$d"; for ($i = 0; $i -lt 30; $i++) { WriteFile "$P\e$d\p$i.txt" 'x' } }
        [void](Do-ChangeDir $id "$NO\TREE"); Post-Cmd (Get-Main $id) 2970; Start-Sleep -Milliseconds 1500; $l = Get-LeftList $id
        function Open-Tree { Key $id 0x24; foreach ($d in 0..4) { Key $id 0x28 }; foreach ($d in 0..4) { Key $id 0x27; Key $id 0x26 }; Start-Sleep -Milliseconds 700 }
        Open-Tree; $all = Tree-Rows
        foreach ($n in @('1', '2', 'open') * $Rounds) {
            if ($n -eq 'open') { Key $id 0x23 } # the last row: the folder e5, closed
            [P557]::MonStart((Get-Main $id)); $script:Shown = @{}; $script:Closed = 0; Freeze
            if ($n -eq 'open') { [void][Drv098f]::PostMessageW($l, 0x0100, [IntPtr]0x27, [IntPtr]1) } else { Post-Cmd (Get-Main $id) 740 }
            Start-Sleep -Milliseconds 6000; Stack "TREE $n"; $texts = @(Extra | ForEach-Object { [Drv098f]::Txt($_) } | Where-Object { $_ })
            $free = Free-Program ([Math]::Max(3, $Silence - 9)); $g = [P557]::MonNow(); Thaw; $g = [Math]::Max($g, [P557]::MonStop()); $late = $(if ($free -lt 0) { Free-Program 60 } else { 0 }); $m = $script:Said; $r1 = Tree-Rows
            Start-Sleep -Milliseconds 1500; [void](Do-ChangeDir $id "$NO\TREE"); Start-Sleep -Milliseconds 1500; Post-Cmd (Get-Main $id) 740; Start-Sleep -Milliseconds 1500; $r2 = Tree-Rows
            Row "TREE-$n" 'RUN' (V (($texts.Count -or $g -le 1000) -and $free -ge 0 -and $free -le 10000 -and $script:Waits -le 1)) "the main window did not answer for $g ms; after 6 s shown '$($texts -join ' / ')'; free $free ms after its Close button was pressed ($($script:Closed) times, $($script:Waits) windows); free then after $late ms; rows: $all at first, $r1 after Cancel, $r2 read again; messages: $(Say $m)"
            Open-Tree
        }
        $r0 = Tree-Rows; [P557]::MonStart((Get-Main $id)); $script:Shown = @{}; Freeze; Post-Cmd (Get-Main $id) 740; Start-Sleep -Milliseconds 5000; Thaw; $w = [Diagnostics.Stopwatch]::StartNew()
        while ([P557]::MonNow() -gt 100 -and $w.Elapsed.TotalSeconds -lt 60) { Start-Sleep -Milliseconds 20 }; $e = $w.ElapsedMilliseconds; $g = [P557]::MonStop(); Start-Sleep -Milliseconds 700; $x = @(Extra).Count; $r1 = Tree-Rows
        Row 'TREE-back' 'RUN' (V ($e -le 5000 -and -not $x -and $r0 -eq $r1)) "the server is back after 5 s, nobody cancels: read $e ms later, the main window did not answer for $g ms; windows left $x; rows $r0 before, $r1 after"
        [void](Do-ChangeDir $id $StartDir); Post-Cmd (Get-Main $id) 2972; Start-Sleep -Milliseconds 500; Drop $P
    }
    Try-Row2 'WATCH' {
        $script:P = "$O\WATCH"; NewDir $P; for ($i = 0; $i -lt 50; $i++) { WriteFile "$P\p$i.txt" 'x' }; $r = @()
        foreach ($d in $P, "$NO\WATCH") {
            [void](Do-ChangeDir $id $d); Start-Sleep -Milliseconds 3000; $a = [W559]::Calls($id); Start-Sleep -Milliseconds 4000; $b = [W559]::Calls($id)
            WriteFile "$P\new$($r.Count).txt" 'x'; Start-Sleep -Milliseconds 4000; $c = [W559]::Calls($id); Start-Sleep -Milliseconds 4000; $r += @(($b - $a), ($c - $b), ([W559]::Calls($id) - $c))
        }
        Row 'WATCH' 'RUN' (V ($r[3] -le $r[0] + 20 -and $r[4] -gt $r[3] + 20 -and $r[5] -le $r[2] + 20)) "calls to disks in 4 s (nothing happens / a file is added / nothing happens): local folder $($r[0]) / $($r[1]) / $($r[2]); folder of the server $($r[3]) / $($r[4]) / $($r[5])"
        [void](Do-ChangeDir $id $StartDir); Drop $P
    }
    [void](Do-ChangeDir $id $StartDir)
}
catch { Row 'PROBE' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    Thaw
    if ($id) { End-Row 'LIFE' $id (Fatal-Win $id) $before }
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 300
    try { Remove-SmbMapping -RemotePath $Share -Force -ErrorAction Stop } catch { Out ('mapping: ' + $_.Exception.Message) }
    if ($relay) { Stop-Process -Id $relay.Id -Force -ErrorAction SilentlyContinue }
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    Drop $Root
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count; $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ('Rows: PASS {0}, FAIL {1}; {2:N0} s; fixture removed: {3}; registry restored+identical: {4}' -f $np, $nf, $t.Elapsed.TotalSeconds, (-not [IO.Directory]::Exists($Root)), $restored)
}
exit $nf
