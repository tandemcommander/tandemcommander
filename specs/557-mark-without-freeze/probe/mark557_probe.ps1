<#
.SYNOPSIS
    Feature 557 probe: the main window answers while unpacked files get the Mark of the Web, and the right files get it.

.DESCRIPTION
    Runs on a hidden desktop (tools\run_on_hidden_desktop.ps1), in one running copy of the program. A monitor thread asks the main
    window (WM_NULL) all the time; "gap" is the longest time it did not answer. -Net is a folder reached over the network (a loopback
    share of the fixture root). Rows, <L> = L local, N network:
      GAP-cwd-<L>   <Files> small files by an added tar command that does not name its target (555)
      GAP-tp-<L>    the same by a command with $(TargetPath) (554)
      GAP-7z-<L>    the same by the predefined external 7-Zip
      GAP-zip-<L>   the same by the ZIP plug-in; PASS of the four: gap <= 500 ms, every file marked, no message
      PLAIN-cwd     the archive without a mark: no file marked, nothing said
      OTHER-cwd / OTHER-7zc / OTHER-py   while the unpacker runs, this script (another program) saves a document the way Word does, edits
                    a script, appends to a log and writes a new program in the target. PASS = every unpacked file is marked and, when
                    one of the four gets the mark as well (nothing tells who wrote it), the wait window says so
      JUNC          the target holds a junction: what is unpacked beside it is marked, what goes through it is not (feature 558: only the target)
      CASE          the script unpacks and changes the case of a letter of a folder's name: marked (ReFS tells such a rename only by half)
      EXFAT-cwd/tp/zip  -ExFat: a disk that holds no marks: the files are there, no message
      POLICY-cwd/tp/7z  -Policy: Windows is set not to keep where files came from: the files are there, no mark, no message
      ARCPATH       the command unpacks to $(ArchivePath), another target is chosen: no mark (this and the four next rows: feature 558, marked before it)
      FIXED         the command names a folder of its own; FIXEDNET: a network folder: no mark, no message
      FIXEDBAT      only a batch file knows the folder: the files are there, without the mark, no message
      RENAME        the command names a folder below D, its batch file renames D, makes a new one and unpacks there: works as without the mark, no mark
      DENY-cwd/tp/7z/zip   files whose permissions deny writing a stream: one message, with the number of files
      ABOVE         the archive lies in the folder above the target and the files deny writing a stream: the message has their number, not twice
      ASIDE         a script given $(TargetPath) unpacks there, beside the archive and into the folder it runs in: only the file beside the archive has no mark
      ROSHARE       the archive on a share where the user may only read, with files of others: all marked, nothing said, no search of the share
      CANCEL        Cancel while files get the mark: the window answers, and it is said that files are left without it
      DROP          Cancel in the same moment with $(TargetPath) in the command: nothing reaches the target, the temporary folder goes
      QUITDROP      the same and the program is closed at once: it ends only when the temporary folder is gone
      STUCK         one file does not open (another program holds an oplock and does not answer, as a dead server): the window answers,
                    Cancel ends the wait, it is said
      CLOSE         WM_CLOSE and Alt+F4 for the main window while files get the mark: it stays, every file is marked
      TIMES         folder times stored in the archive are on the disk; an unpacker that cannot be started does to the target what it does without a mark
      GROUP         the security group of the unpacked files is the one a file made by this user has
      LIFE          the program ends by itself, no crash report
#>
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Lib,
    [string]$Label = '',
    [string]$OutFile,
    [string[]]$Only,
    [int]$Files = 8000,
    [switch]$Policy, # the Windows setting "Do not preserve zone information" is on, inside Windows Sandbox only
    [string]$ExFat, # a disk without streams (X:), inside Windows Sandbox only
    [string]$SevenZip = 'C:\Program Files\7-Zip\7z.exe'
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
if (-not $Lib) { $Lib = Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
. $Lib
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using Microsoft.Win32.SafeHandles;
public static class P557
{
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    public static long SendR(IntPtr h, uint msg, long w, long l, uint timeout) { IntPtr r; SendMessageTimeoutW(h, msg, (IntPtr)w, (IntPtr)l, 2, timeout, out r); return r.ToInt64(); }
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] public static extern SafeFileHandle CreateFileW(string n, uint a, uint s, IntPtr sa, uint c, uint f, IntPtr t);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool ReadFile(SafeFileHandle h, byte[] b, int n, out int got, IntPtr o);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool DeviceIoControl(SafeFileHandle h, uint code, IntPtr i, int il, IntPtr o, int ol, IntPtr got, IntPtr ov);
    // ---- the monitor of the main window
    static Thread mon; static volatile bool stop; static long maxGap; static IntPtr win; static long started;
    static void Mon()
    {
        while (!stop)
        {
            long t = Stopwatch.GetTimestamp(); Interlocked.Exchange(ref started, t); IntPtr r;
            SendMessageTimeoutW(win, 0, IntPtr.Zero, IntPtr.Zero, 0, 600000, out r);
            long d = (Stopwatch.GetTimestamp() - t) * 1000 / Stopwatch.Frequency; if (d > maxGap) maxGap = d;
            Interlocked.Exchange(ref started, 0); Thread.Sleep(5);
        }
    }
    public static void MonStart(IntPtr w) { win = w; maxGap = 0; stop = false; mon = new Thread(Mon); mon.IsBackground = true; mon.Start(); }
    public static long MonStop() { stop = true; mon.Join(300000); return maxGap; }
    // how long the window has not been answering right now
    public static long MonNow() { long s = Interlocked.Read(ref started); return s == 0 ? 0 : (Stopwatch.GetTimestamp() - s) * 1000 / Stopwatch.Frequency; }
    // ---- marks
    public static string Mark(string p)
    {
        using (SafeFileHandle h = CreateFileW(@"\\?\" + (p.StartsWith(@"\\") ? "UNC" + p.Substring(1) : p) + ":Zone.Identifier", 0x80000000, 7, IntPtr.Zero, 3, 0, IntPtr.Zero))
        {
            if (h.IsInvalid) return null; byte[] b = new byte[4096]; int n; if (!ReadFile(h, b, 4096, out n, IntPtr.Zero)) return null; return Encoding.ASCII.GetString(b, 0, n);
        }
    }
    // files, with the mark, with any mark
    public static int[] Count(string dir, string mark)
    {
        int all = 0, m = 0, any = 0; if (!Directory.Exists(dir)) return new int[3];
        Parallel.ForEach(Directory.GetFiles(dir, "*", SearchOption.AllDirectories), f => { Interlocked.Increment(ref all); string s = Mark(f); if (s != null) Interlocked.Increment(ref any); if (s == mark) Interlocked.Increment(ref m); });
        return new int[] { all, m, any };
    }
    // ---- a file whose stream does not open for writing until Release: a batch oplock nobody answers
    static SafeFileHandle held; static IntPtr ov;
    public static bool Hold(string stream)
    {
        held = CreateFileW(stream, 0xC0000000, 7, IntPtr.Zero, 4, 0x40000000, IntPtr.Zero); if (held.IsInvalid) return false;
        ov = Marshal.AllocHGlobal(64); for (int i = 0; i < 64; i++) Marshal.WriteByte(ov, i, 0);
        bool ok = DeviceIoControl(held, 0x00090008 /* FSCTL_REQUEST_BATCH_OPLOCK */, IntPtr.Zero, 0, IntPtr.Zero, 0, IntPtr.Zero, ov);
        return !ok && Marshal.GetLastWin32Error() == 997;
    }
    public static void Release() { if (held != null) { held.Dispose(); held = null; } }
    // files below a folder
    public static int Files(string d) { try { return Directory.Exists(d) ? Directory.GetFiles(d, "f*.txt", SearchOption.AllDirectories).Length : 0; } catch { return 0; } }
    public static bool WaitFiles(string d, int n, int wait) { Stopwatch w = Stopwatch.StartNew(); while (w.ElapsedMilliseconds < wait) { if (Files(d) >= n) return true; Thread.Sleep(10); } return false; }
    // waits for the first file of a name in a folder (a tight loop: 'wait' milliseconds at most)
    public static bool WaitFile(string p, int wait) { Stopwatch w = Stopwatch.StartNew(); while (w.ElapsedMilliseconds < wait) { if (File.Exists(p)) return true; Thread.Sleep(1); } return false; }
}
'@
$Root = $TempRoot + '\tc557p'
$StartDir = $Root + '\start'
$NetRoot = '\\localhost\' + $Root.Substring(0, 1) + '$' + $Root.Substring(2)
$RKey = 'HKCU:\Software\Tandem Commander\Settings'
$Mark = "[ZoneTransfer]`r`nZoneId=3`r`nReferrerUrl=https://example.invalid/page`r`nHostUrl=https://example.invalid/file?id=1`r`n"
$Tar = "$env:SystemRoot\System32\tar.exe"; $Cmd = "$env:SystemRoot\System32\cmd.exe"
$Python = [string](Get-Command python.exe -ErrorAction SilentlyContinue | Where-Object { $_.Source -notlike '*WindowsApps*' } | Select-Object -First 1).Source

function Set-Mark([string]$p, [string]$text) { if ($text) { [IO.File]::WriteAllText($p + '.t', $text); & cmd.exe /c "type `"$p.t`" > `"${p}:Zone.Identifier`""; [IO.File]::Delete($p + '.t') } else { Remove-Item -LiteralPath $p -Stream 'Zone.Identifier' -ErrorAction SilentlyContinue } }
function Drop([string]$d) { if ([IO.Directory]::Exists($d) -and $d.StartsWith($Root)) { & cmd.exe /c "rd /s /q `"$d`"" 2>&1 | Out-Null } }
function Pick-Combo([IntPtr]$Dlg, [string]$Like, [string]$NotLike) {
    $cb = @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 511 -and [Drv098f]::Cls($_) -eq 'ComboBox' }) | Select-Object -First 1
    $n = [P557]::SendR($cb, 0x0146, 0, 0, 5000)
    for ($i = 0; $i -lt $n; $i++) {
        $buf = New-Object char[] 1024; $r = [IntPtr]::Zero; [void][Drv098f]::SendGetText($cb, 0x0148, [IntPtr]$i, $buf, 2, 5000, [ref]$r)
        $t = (New-Object string($buf, 0, [Math]::Max(0, [int]$r.ToInt64())))
        if ($t -like $Like -and -not ($NotLike -and $t -like $NotLike)) { [void][P557]::SendR($cb, 0x014E, $i, 0, 5000); [void][P557]::SendR($Dlg, 0x0111, ((1 -shl 16) -bor 511), $cb.ToInt64(), 5000); return }
    }
    throw ('no unpacker ' + $Like)
}
function Add-Unpackers {
    $k = $RKey + '\Packers & Unpackers\Custom Unpackers'
    if (-not (Test-Path $k)) { throw 'no list of unpackers in the registry' }
    [IO.File]::WriteAllText("$Root\ren.cmd", "@echo off`r`nren `"$Root\ren\app`" app_old`r`nif errorlevel 1 exit /b 7`r`nmd `"$Root\ren\app`" `"$Root\ren\app\logs`"`r`n$Tar -xf %1 -C `"$Root\ren\app\logs`"`r`n")
    [IO.File]::WriteAllText("$Root\own.cmd", "@$Tar -xf %1 -C `"$Root\own`"`r`n")
    [IO.File]::WriteAllText("$Root\case.cmd", "@$Tar -xf %1`r`n@ren Pkg pkg`r`n")
    [IO.File]::WriteAllText("$Root\aside.cmd", "@$Tar -xf %1 -C %2`r`n@copy /y `"$Root\src\few\one.txt`" `"%~dp1beside.txt`" >nul`r`n@copy /y `"$Root\src\few\one.txt`" here.txt >nul`r`n")
    [IO.File]::WriteAllText("$Root\un.py", "import sys,tarfile`ntarfile.open(sys.argv[1]).extractall('.')`n")
    foreach ($c in @(
            @('cwd', $Tar, '-xf "$(ArchiveFullName)"'), @('tp', $Tar, '-xf "$(ArchiveFullName)" -C "$(TargetPath)"'), @('7zc', $SevenZip, 'x -y "$(ArchiveFullName)"'), @('7ztp', $SevenZip, 'x -y -o"$(TargetPath)" "$(ArchiveFullName)"'),
            @('py', $Python, ('"' + $Root + '\un.py" "$(ArchiveFullName)"')), @('arcpath', $SevenZip, 'x -y -o"$(ArchivePath)." "$(ArchiveFullName)"'),
            @('ren', $Cmd, ('/c ' + $Root + '\ren.cmd "$(ArchiveFullName)" "' + $Root + '\ren\app\logs"')),
            @('fixed', $Tar, ('-xf "$(ArchiveFullName)" -C "' + $Root + '\fixed"')), @('fixedbat', $Cmd, ('/c ' + $Root + '\own.cmd "$(ArchiveFullName)"')),
            @('fixednet', $SevenZip, ('x -y "-o' + $NetRoot.Replace('$', '$$') + '\fixednet" "$(ArchiveFullName)"')), @('aside', $Cmd, ('/c ' + $Root + '\aside.cmd "$(ArchiveFullName)" "$(TargetPath)"')), @('case', $Cmd, ('/c ' + $Root + '\case.cmd "$(ArchiveFullName)"')), @('none', "$Root\nothing.exe", '"$(ArchiveFullName)"'))) {
        if (-not $c[1]) { continue }
        $i = 1; while (Test-Path "$k\$i") { $i++ }; [void](New-Item "$k\$i"); $v = "$k\$i"
        foreach ($p in @(@('Type', 0), @('Support Long Names', 1), @('Need ANSI List', 0))) { Set-ItemProperty -LiteralPath $v -Name $p[0] -Value $p[1] -Type DWord }
        foreach ($p in @(@('Title', ('T557 ' + $c[0] + ' .')), @('Ext', '*.cwd'), @('Extract Command', $c[1]), @('Extract Arguments', $c[2]))) { Set-ItemProperty -LiteralPath $v -Name $p[0] -Value $p[1] -Type String }
    }
    foreach ($b in @('\Configuration\Packers & Unpackers\Predefined Packers', '\Packers & Unpackers\Predefined Packers')) {
        foreach ($q in (Get-ChildItem ($RKey + $b) -ErrorAction SilentlyContinue)) { if ((Get-ItemProperty -LiteralPath $q.PSPath -Name 'Packer UID' -ErrorAction SilentlyContinue).'Packer UID' -eq 13) { Set-ItemProperty -LiteralPath $q.PSPath -Name 'Packer Executable' -Value $SevenZip } }
    }
}
# Alt+F9 of the only file of $Dir into $Tgt by the unpacker $Like; returns when the dialog is closed
function Begin-Unpack([int]$Id, [string]$Dir, [string]$Tgt, [string]$Like, [string]$NotLike = '') {
    if (-not $Tgt.StartsWith($Root + '\') -and -not $Tgt.StartsWith($NetRoot + '\') -and -not ($ExFat -and $Tgt.StartsWith($ExFat + '\'))) { throw ('path outside the fixture: ' + $Tgt) }
    [void](Do-ChangeDir $Id $Dir); Key $Id 0x24; Key $Id 0x23; Start-Sleep -Milliseconds 150
    $dlg = Open-ByCmd $Id 851 15; if ($dlg -eq [IntPtr]::Zero) { throw 'Unpack (851) opened no window' }
    if ($Like) { Pick-Combo $dlg $Like $NotLike }
    $cb = Find-Ctl $dlg 210; [void][P557]::SendR($cb, 0x014E, -1, 0, 5000); [void][Drv098f]::SetText($cb, $Tgt, 5000)
    [P557]::MonStart((Get-Main $Id)); $script:Op = [Diagnostics.Stopwatch]::StartNew(); $script:Shown = @{}
    Click-Ok $dlg
    $n = 0; while ([Drv098f]::IsWindow($dlg) -and $n++ -lt 400) { Start-Sleep -Milliseconds 5 }
}
# to the end of the operation: the messages (their first button is pressed); $script:Gap, $script:Ms, $script:Shown (the texts of the wait window)
function End-Unpack([int]$Id, [double]$Seconds = 240) {
    $msg = @(); $quiet = $null; $seen = @{}
    while ($true) {
        if ($script:Op.Elapsed.TotalSeconds -gt $Seconds) { $msg += 'TIMED OUT'; break }
        if (-not (Test-Alive $Id)) { $msg += 'DIED'; break }
        $w = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })
        if (-not $w.Count) { if ([P557]::MonNow() -gt 100) { $quiet = $null } elseif ($null -eq $quiet) { $quiet = $script:Op.ElapsedMilliseconds } elseif ($script:Op.ElapsedMilliseconds - $quiet -gt 600) { break }; Start-Sleep -Milliseconds 20; continue }
        $quiet = $null
        foreach ($h in $w) {
            $btn = Buttons $h; $ids = @($btn | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) })
            $t = [Drv098f]::Txt($h); if ($t) { $script:Shown[$t] = 1 }
            if (-not $btn.Count -or ($ids.Count -eq 1 -and $ids[0] -eq 2 -and [Drv098f]::Cls($h) -ne '#32770')) { continue }   # the wait window
            if ($ids.Count -eq 1 -and $ids[0] -eq 2 -and -not @([Drv098f]::Kids($h) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2477 }).Count) { continue }   # a progress window
            if (-not @([Drv098f]::Kids($h) | Where-Object { [Drv098f]::Cls($_) -eq 'Static' }).Count) { continue }
            if (@([Drv098f]::Kids($h) | Where-Object { [Drv098f]::Cls($_) -match 'progress' }).Count -or ($ids -notcontains 1 -and $ids -notcontains 6 -and $ids.Count -gt 1)) { continue }   # a progress window
            if (-not $seen[$h.ToInt64()]) { $seen[$h.ToInt64()] = $script:Op.ElapsedMilliseconds; continue }
            if ($script:Op.ElapsedMilliseconds - $seen[$h.ToInt64()] -lt 300) { continue }
            if (@($ids | Where-Object { $_ -eq 1 -or $_ -eq 6 }).Count -or ($ids.Count -eq 1)) {
                $msg += (FullText $h); $b = @($btn | Where-Object { @(1, 6, 2) -contains [Drv098f]::GetDlgCtrlID($_) })[0]; Click $b
                $n = 0; while ([Drv098f]::IsWindow($h) -and $n++ -lt 50) { Start-Sleep -Milliseconds 20 }
            }
        }
        Start-Sleep -Milliseconds 20
    }
    $script:Ms = $script:Op.ElapsedMilliseconds - 600; $script:Gap = [P557]::MonStop()
    return ($msg -join ' || ')
}
function Cancel-Wait([int]$Id) { foreach ($h in (Get-Tops $Id)) { if ([Drv098f]::Cls($h) -ne $MainClass) { $b = Buttons $h | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2 } | Select-Object -First 1; if ($b -and [Drv098f]::IsWindowEnabled($b)) { Click $b; return $true } } }; return $false }
function Case-Dir([string]$name, [string]$archive, [string]$ext, [string]$mark) { $d = "$Root\c\$name"; Drop $d; NewDir $d; [IO.File]::Copy($archive, "$d\a.$ext", $true); Set-Mark "$d\a.$ext" $mark; return $d }
function Say([string]$m) { if ($m) { return (Tail $m 420) } else { return 'none' } }
function Try-Row([string]$c, [scriptblock]$b) { if (-not (Want $c)) { return }; try { & $b } catch { Row $c 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace); try { [void][P557]::MonStop() } catch { } ; [void](Serve $id 5 @(2, 1)) } }

$backup = Join-Path $env:TEMP 'tc557_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $id = 0; $before = Reports; $t = [Diagnostics.Stopwatch]::StartNew()
try {
    Drop $Root; NewDir $StartDir; Set-Config
    Out ('mark557_probe {0}: {1}, {2} files' -f $Label, $Exe, $Files)
    # --- archives: many files in 8 folders; a few files; both as .tar (named .cwd), .7z (named .arj) and .zip
    $src = "$Root\src"; for ($d = 0; $d -lt 8; $d++) { NewDir "$src\many\d$d" }; $x = [byte[]](1..200)
    for ($i = 0; $i -lt $Files; $i++) { [IO.File]::WriteAllBytes("$src\many\d$($i % 8)\f$i.txt", $x) }
    NewDir "$src\few\Pkg\in"; foreach ($f in 'one.txt', 'Pkg\two.txt', 'Pkg\in\three.txt') { WriteFile "$src\few\$f" 'FEW' }
    NewDir "$src\junc\J"; foreach ($f in 'o.txt', 'J\a.txt', 'J\b.txt') { WriteFile "$src\junc\$f" 'JUNC' }
    foreach ($d in "$src\few\Pkg\in", "$src\few\Pkg") { [IO.Directory]::SetLastWriteTimeUtc($d, [DateTime]'2021-03-04T05:06:08Z') }
    foreach ($s in 'many', 'few', 'junc') { & $Tar -cf "$Root\$s.tar" -C "$src\$s" . }
    Push-Location "$src\many"; & $SevenZip a -t7z -mx0 "$Root\many.7z" '*' | Out-Null; & $SevenZip a -tzip -mx0 "$Root\many.zip" '*' | Out-Null; Pop-Location
    Push-Location "$src\few"; & $SevenZip a -t7z "$Root\few.7z" '*' | Out-Null; & $SevenZip a -tzip "$Root\few.zip" '*' | Out-Null; Pop-Location
    Out ('fixture {0:N0} s' -f $t.Elapsed.TotalSeconds)
    if (-not (Test-Path ($RKey + '\Packers & Unpackers'))) { $id = Start-Tc $StartDir; Stop-Tc $id; $id = 0 }
    Add-Unpackers
    $id = Start-Tc $StartDir

    foreach ($loc in 'L', 'N') {
        foreach ($r in 'cwd', 'tp', '7z', 'zip') {
            $c = "GAP-$r-$loc"
            Try-Row $c {
                $a = $(switch ($r) { '7z' { @("$Root\many.7z", 'arj', '*7-Zip*', '*Plugin*') } 'zip' { @("$Root\many.zip", 'zip', '', '') } default { @("$Root\many.tar", 'cwd', "T557 $r .*", '') } })
                $d = Case-Dir $c $a[0] $a[1] $Mark; $o = "$Root\o\$c"; NewDir $o; $tg = $(if ($loc -eq 'N') { $NetRoot + "\o\$c" } else { $o })
                Begin-Unpack $id $d $tg $a[2] $a[3]; $m = End-Unpack $id; $again = ''
                if ($ExFat -and $m -match 'tar' -and $m -match ' 1\.') { $again = '; the second try, the first one: ' + (Say $m); Drop $o; NewDir $o; Begin-Unpack $id $d $tg $a[2] $a[3]; $m = End-Unpack $id } # tar on ReFS, see FIX
                $n = [P557]::Count($o, $Mark)
                Row $c 'RUN' (V (($n[0] -eq $Files) -and ($n[1] -eq $Files) -and ($script:Gap -le 500) -and -not $m)) "files $($n[0]), marked $($n[1]); longest time without an answer $($script:Gap) ms; whole $($script:Ms) ms; messages: $(Say $m)$again; shown: $(Say (@($script:Shown.Keys) -join ' / '))"
                Drop $d; Drop $o
            }
        }
    }
    Try-Row 'PLAIN-cwd' {
        $d = Case-Dir 'PLAIN' "$Root\many.tar" 'cwd' ''; $o = "$Root\o\plain"; NewDir $o
        Begin-Unpack $id $d $o 'T557 cwd .*'; $m = End-Unpack $id; $n = [P557]::Count($o, $Mark)
        Row 'PLAIN-cwd' 'RUN' (V (($n[0] -eq $Files) -and ($n[2] -eq 0) -and -not $m)) "files $($n[0]), with any mark $($n[2]); whole $($script:Ms) ms; messages: $(Say $m); shown: $(Say (@($script:Shown.Keys) -join ' / '))"; Drop $d; Drop $o
    }
    foreach ($r in 'cwd', '7zc', 'py') {
        $c = "OTHER-$r"
        Try-Row $c {
            $d = Case-Dir $c $(if ($r -eq '7zc') { "$Root\many.7z" } else { "$Root\many.tar" }) 'cwd' $Mark; $o = "$Root\o\$c"; NewDir $o
            WriteFile "$o\letter.docx" 'OLD LETTER'; WriteFile "$o\edit.ps1" 'old'; WriteFile "$o\run.log" "start`r`n"
            Begin-Unpack $id $d ($NetRoot + "\o\$c") "T557 $r .*"
            if (-not [P557]::WaitFiles($o, 1, 20000)) { throw 'the unpacker made no file' }
            WriteFile "$o\~WRD0001.tmp" 'NEW LETTER'; [IO.File]::Move("$o\letter.docx", "$o\~WRL0002.tmp"); [IO.File]::Move("$o\~WRD0001.tmp", "$o\letter.docx"); [IO.File]::Delete("$o\~WRL0002.tmp")
            WriteFile "$o\edit.ps1" 'new text'; [IO.File]::AppendAllText("$o\run.log", "line`r`n"); WriteFile "$o\tool.exe" 'MZ new program'
            $busy = [P557]::Files($o) -lt $Files
            $m = End-Unpack $id; $n = [P557]::Count($o, $Mark); $mine = @('letter.docx', 'edit.ps1', 'run.log', 'tool.exe' | Where-Object { $null -ne [P557]::Mark("$o\$_") })
            $ok = ($n[0] -eq $Files + 4) -and ($n[1] -eq $Files + $mine.Count) -and (($mine.Count -eq 0) -or (@($script:Shown.Keys) -match 'other programs').Count)
            Row $c 'RUN' (V $ok) "files $($n[0]), marked $($n[1]); written while it ran $busy; marked of the user's four: $($mine.Count) $($mine -join ','); messages: $(Say $m); shown: $(Say (@($script:Shown.Keys) -join ' / '))"; Drop $d; Drop $o
        }
    }
    Try-Row 'JUNC' {
        $d = Case-Dir 'JUNC' "$Root\junc.tar" 'cwd' $Mark; $o = "$Root\o\junc"; NewDir $o; NewDir "$Root\real"; & cmd.exe /c "mklink /J `"$o\J`" `"$Root\real`"" | Out-Null; WriteFile "$Root\real\mine.txt" 'MINE'
        Begin-Unpack $id $d $o 'T557 cwd .*'; $m = End-Unpack $id; $again = ''
        if ($ExFat -and $m -match 'tar' -and $m -match ' 1\.') { $again = '; the second try, the first one: ' + (Say $m); $d = Case-Dir 'JUNC2' "$Root\junc.tar" 'cwd' $Mark; Begin-Unpack $id $d $o 'T557 cwd .*'; $m = End-Unpack $id } # tar on ReFS, see FIXED below
        $f = @("$Root\real\a.txt", "$Root\real\b.txt"); $k = @($f | Where-Object { [IO.File]::Exists($_) }).Count; $z = @($f | Where-Object { $null -ne [P557]::Mark($_) }).Count; $in = [P557]::Mark("$o\o.txt") -ceq $Mark; $link = ([IO.File]::GetAttributes("$o\J") -band 1024) -ne 0
        Row 'JUNC' 'RUN' (V (($k -eq 2) -and ($z -eq 0) -and $in -and $link -and ($null -eq [P557]::Mark("$Root\real\mine.txt")) -and -not $m)) "in the target marked $in; through the junction files $k, marked $z; the junction stayed $link; messages: $(Say $m)$again"; & cmd.exe /c "rd `"$o\J`"" | Out-Null; Drop $o
    }
    Try-Row 'CASE' {
        $d = Case-Dir 'CASE' "$Root\few.tar" 'cwd' $Mark; $o = "$Root\o\case"; NewDir $o; Begin-Unpack $id $d $o 'T557 case .*'; $m = End-Unpack $id
        $n = [P557]::Count($o, $Mark); $e = [string](@([IO.Directory]::GetDirectories($o) | ForEach-Object { Split-Path $_ -Leaf }) -join ',')
        Row 'CASE' 'RUN' (V (($n[0] -eq 3) -and ($n[1] -eq 3) -and ($e -ceq 'pkg') -and -not $m)) "files $($n[0]), marked $($n[1]); the folder is now '$e'; messages: $(Say $m)"; Drop $o
    }
    if ($ExFat) {
        foreach ($r in 'cwd', 'tp', 'zip') {
            Try-Row "EXFAT-$r" {
                $d = Case-Dir "EXFAT-$r" $(if ($r -eq 'zip') { "$Root\few.zip" } else { "$Root\few.tar" }) $(if ($r -eq 'zip') { 'zip' } else { 'cwd' }) $Mark; $o = "$ExFat\o_$r"; NewDir $o
                Begin-Unpack $id $d $o $(if ($r -eq 'zip') { '' } else { "T557 $r .*" }); $m = End-Unpack $id; $e = @([IO.Directory]::GetFiles($o, '*', [IO.SearchOption]::AllDirectories))
                Row "EXFAT-$r" 'RUN' (V (($e.Count -eq 3) -and -not $m)) "files $($e.Count); messages: $(Say $m)"
            }
        }
    }
    if ($Policy) {
        foreach ($r in 'cwd', 'tp', '7z') {
            Try-Row "POLICY-$r" {
                $d = Case-Dir "POLICY-$r" $(if ($r -eq '7z') { "$Root\few.7z" } else { "$Root\few.tar" }) $(if ($r -eq '7z') { 'arj' } else { 'cwd' }) $Mark; $o = "$Root\o\policy_$r"; NewDir $o
                Begin-Unpack $id $d $o $(if ($r -eq '7z') { '*7-Zip*' } else { "T557 $r .*" }) $(if ($r -eq '7z') { '*Plugin*' }); $m = End-Unpack $id; $again = ''
                if ($ExFat -and $r -ne '7z' -and $m -match 'tar' -and $m -match ' 1\.') { $again = '; the second try, the first one: ' + (Say $m); Drop $o; NewDir $o; Begin-Unpack $id $d $o "T557 $r .*"; $m = End-Unpack $id } # tar on ReFS, see FIX
                $n = [P557]::Count($o, $Mark)
                Row "POLICY-$r" 'RUN' (V (($n[0] -eq 3) -and ($n[2] -eq 0) -and -not $m)) "files $($n[0]), with any mark $($n[2]); messages: $(Say $m)$again"; Drop $o
            }
        }
    }
    foreach ($q in @(@('ARCPATH', 'arcpath', ''), @('FIXED', 'fixed', "$Root\fixed"), @('FIXEDBAT', 'fixedbat', "$Root\own"), @('FIXEDNET', 'fixednet', "$Root\fixednet"))) {
        if ($q[0] -eq 'FIXEDNET' -and -not [IO.Directory]::Exists($NetRoot)) { Row 'FIXEDNET' 'RUN' 'NOT DRIVEN' 'no network path to the test folder'; continue }
        Try-Row $q[0] {
            $d = Case-Dir $q[0] $(if ('ARCPATH', 'FIXEDNET' -contains $q[0]) { "$Root\few.7z" } else { "$Root\few.tar" }) 'cwd' $Mark; $o = "$Root\o\$($q[0])"; NewDir $o; $w = $(if ($q[2]) { NewDir $q[2]; $q[2] } else { $d }); WriteFile "$w\0mine.txt" 'MINE'
            Begin-Unpack $id $d $o "T557 $($q[1]) .*"; $m = End-Unpack $id; $again = ''
            # tar on a ReFS disk of the Sandbox sometimes takes a folder for its own archive and ends with 1 with all files there, with the old build too (fix-log)
            if ($ExFat -and $m -match 'tar|cmd' -and $m -match ' 1\.') { $again = '; the second try, the first one: ' + (Say $m); Drop $w; NewDir $w; WriteFile "$w\0mine.txt" 'MINE'; Begin-Unpack $id $d $o "T557 $($q[1]) .*"; $m = End-Unpack $id }
            $f = @('one.txt', 'Pkg\two.txt', 'Pkg\in\three.txt'); $k = @($f | Where-Object { [IO.File]::Exists("$w\$_") }).Count; $z = @($f | Where-Object { $null -ne [P557]::Mark("$w\$_") }).Count
            Row $q[0] 'RUN' (V (($k -eq 3) -and ($z -eq 0) -and ($null -eq [P557]::Mark("$w\0mine.txt")) -and -not $m)) "files $k, marked $z of 3; messages: $(Say $m)$again"; Drop $o
        }
    }
    Try-Row 'RENAME' {
        $r = "$Root\ren"; NewDir "$r\app\logs"; WriteFile "$r\app\logs\0mine.txt" 'MINE'
        $d = Case-Dir 'RENAME' "$Root\few.tar" 'cwd' $Mark; $o = "$Root\o\rename"; NewDir $o; Begin-Unpack $id $d $o 'T557 ren .*'; $m = End-Unpack $id
        $n = [P557]::Count("$r\app\logs", $Mark); $old = [IO.File]::Exists("$r\app_old\logs\0mine.txt") -and ($null -eq [P557]::Mark("$r\app_old\logs\0mine.txt"))
        Row 'RENAME' 'RUN' (V (($n[0] -eq 3) -and ($n[2] -eq 0) -and $old -and -not $m)) "files $($n[0]), with any mark $($n[2]); the old folder kept, without the mark $old; messages: $(Say $m)"; Drop $o
    }
    foreach ($q in @(@('cwd', 'few.7z', 'cwd', 'T557 7zc .*', ''), @('tp', 'few.7z', 'cwd', 'T557 7ztp .*', ''), @('7z', 'few.7z', 'arj', '*7-Zip*', '*Plugin*'), @('zip', 'few.zip', 'zip', '', ''))) {
        $c = "DENY-$($q[0])"
        Try-Row $c {
            $d = Case-Dir $c "$Root\$($q[1])" $q[2] $Mark; $o = "$Root\o\$c"; NewDir $o
            & icacls.exe $o /deny "$($env:USERNAME):(OI)(IO)(WD)" | Out-Null   # what is made in it can be written by its maker only while it is open
            Begin-Unpack $id $d $o $q[3] $q[4]; $m = End-Unpack $id; & icacls.exe $o /remove:d $env:USERNAME /T /C | Out-Null
            $n = [P557]::Count($o, $Mark); $one = @($m -split ' \|\| ' | Where-Object { $_ }).Count
            Row $c 'RUN' (V (($n[0] -eq 3) -and ($n[1] -eq 0) -and ($one -eq 1) -and ($m -match '3'))) "files $($n[0]), marked $($n[1]); messages $one`: $(Say $m)"; Drop $o
        }
    }
    Try-Row 'ABOVE' {
        $d = Case-Dir 'ABOVE' "$Root\few.7z" 'cwd' $Mark; $o = "$d\a"; NewDir $o; & icacls.exe $o /deny "$($env:USERNAME):(OI)(IO)(WD)" | Out-Null
        Begin-Unpack $id $d $o 'T557 7zc .*'; $m = End-Unpack $id; & icacls.exe $o /remove:d $env:USERNAME /T /C | Out-Null; $n = [P557]::Count($o, $Mark); $one = @($m -split ' \|\| ' | Where-Object { $_ }).Count
        Row 'ABOVE' 'RUN' (V (($n[0] -eq 3) -and ($n[1] -eq 0) -and ($one -eq 1) -and ($m -match '\b3\b') -and ($m -notmatch '\b6\b'))) "files $($n[0]), marked $($n[1]); messages $one`: $(Say $m)"; Drop $d
    }
    Try-Row 'ASIDE' {
        $d = Case-Dir 'ASIDE' "$Root\few.tar" 'cwd' $Mark; $o = "$Root\o\aside"; NewDir $o; Begin-Unpack $id $d $o 'T557 aside .*'; $m = End-Unpack $id
        $f = @("$o\one.txt", "$o\Pkg\two.txt", "$o\Pkg\in\three.txt", "$o\here.txt", "$d\beside.txt"); $k = @($f | Where-Object { [IO.File]::Exists($_) }).Count; $z = @($f | Where-Object { [P557]::Mark($_) -ceq $Mark }).Count
        Row 'ASIDE' 'RUN' (V (($k -eq 5) -and ($z -eq 4) -and ($null -eq [P557]::Mark("$d\beside.txt")) -and -not $m)) "files $k of 5, marked $z; messages: $(Say $m)"; Drop $o
    }
    if (-not [IO.Directory]::Exists($NetRoot)) { if (Want 'ROSHARE') { Row 'ROSHARE' 'RUN' 'NOT DRIVEN' 'no network path to the test folder' } }
    else {
        Try-Row 'ROSHARE' {
            $d = Case-Dir 'ROSHARE' "$Root\few.tar" 'cwd' $Mark; $o = "$Root\o\ro"; NewDir $o; NewDir "$d\sub"; foreach ($f in 1..3) { WriteFile "$d\sub\theirs$f.txt" 'THEIRS' }
            & icacls.exe $d /deny "$($env:USERNAME):(OI)(CI)(WD,AD,WA,WEA)" | Out-Null
            Begin-Unpack $id ($NetRoot + '\c\ROSHARE') $o 'T557 cwd .*'; $m = End-Unpack $id; & icacls.exe $d /remove:d $env:USERNAME /T /C | Out-Null; $n = [P557]::Count($o, $Mark)
            $t3 = @(1..3 | Where-Object { $null -ne [P557]::Mark("$d\sub\theirs$_.txt") }).Count
            Row 'ROSHARE' 'RUN' (V (($n[0] -eq 3) -and ($n[1] -eq 3) -and ($t3 -eq 0) -and -not $m)) "files $($n[0]), marked $($n[1]); files of others marked $t3; whole $($script:Ms) ms; messages: $(Say $m)"; Drop $o; Drop $d
        }
    }
    Try-Row 'CANCEL' {
        $d = Case-Dir 'CANCEL' "$Root\many.tar" 'cwd' $Mark; $o = "$Root\o\cancel"; NewDir $o
        Begin-Unpack $id $d ($NetRoot + '\o\cancel') 'T557 cwd .*'
        [void][P557]::WaitFiles($o, $Files, 120000)
        while (@(Get-Process tar -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $Tar }).Count) { Start-Sleep -Milliseconds 10 }
        Start-Sleep -Milliseconds 300; $hit = Cancel-Wait $id; $sw = [Diagnostics.Stopwatch]::StartNew(); $m = End-Unpack $id; $n = [P557]::Count($o, $Mark)
        Row 'CANCEL' 'RUN' (V ($hit -and ($n[0] -eq $Files) -and ($n[1] -lt $Files) -and $m -and ($script:Gap -le 500))) "Cancel pressed $hit; files $($n[0]), marked $($n[1]); longest time without an answer $($script:Gap) ms; ended $($sw.ElapsedMilliseconds - 600) ms after it; messages: $(Say $m)"; Drop $o
    }
    Try-Row 'DROP' {
        $d = Case-Dir 'DROP' "$Root\many.tar" 'cwd' $Mark; $o = "$Root\o\drop"; NewDir $o
        Begin-Unpack $id $d ($NetRoot + '\o\drop') 'T557 tp .*'
        [void][P557]::WaitFiles($o, $Files, 120000)
        while (@(Get-Process tar -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $Tar }).Count) { Start-Sleep -Milliseconds 10 }
        Start-Sleep -Milliseconds 300; $hit = Cancel-Wait $id; $m = End-Unpack $id; $sw = [Diagnostics.Stopwatch]::StartNew()
        while (@([IO.Directory]::GetFileSystemEntries($o)).Count -and $sw.Elapsed.TotalSeconds -lt 60) { Start-Sleep -Milliseconds 50 }
        $e = @([IO.Directory]::GetFileSystemEntries($o)).Count
        Row 'DROP' 'RUN' (V ($hit -and ($e -eq 0) -and -not $m -and ($script:Gap -le 500))) "Cancel pressed $hit; left in the target $e, the temporary folder gone $($sw.ElapsedMilliseconds) ms after the end; longest time without an answer $($script:Gap) ms; messages: $(Say $m)"; Drop $o
    }
    Try-Row 'QUITDROP' {
        $d = Case-Dir 'DROP' "$Root\many.tar" 'cwd' $Mark; $o = "$Root\o\qdrop"; NewDir $o
        Begin-Unpack $id $d ($NetRoot + '\o\qdrop') 'T557 tp .*'
        [void][P557]::WaitFiles($o, $Files, 300000)
        while (@(Get-Process tar -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $Tar }).Count) { Start-Sleep -Milliseconds 10 }
        Start-Sleep -Milliseconds 300; $hit = Cancel-Wait $id; $m = End-Unpack $id; $sw = [Diagnostics.Stopwatch]::StartNew()
        [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        while ((Test-Alive $id) -and $sw.Elapsed.TotalSeconds -lt 180) { Start-Sleep -Milliseconds 50 }
        $ended = $sw.ElapsedMilliseconds; $alive = Test-Alive $id; Start-Sleep -Milliseconds 1000; $n = [P557]::Count($o, $Mark); $e = @([IO.Directory]::GetFileSystemEntries($o)).Count
        Row 'QUITDROP' 'RUN' (V ($hit -and -not $alive -and ($e -eq 0))) "Cancel pressed $hit; the program ended $ended ms after WM_CLOSE; left in the target $e, files $($n[0]), marked $($n[1]); messages: $(Say $m)"; Drop $o
        if (-not (Test-Alive $id)) { $script:id = Start-Tc $StartDir }
    }
    Try-Row 'STUCK' {
        $d = Case-Dir 'STUCK' "$Root\many.tar" 'cwd' $Mark; $o = "$Root\o\stuck"; NewDir $o
        Begin-Unpack $id $d $o 'T557 cwd .*'; [void][P557]::WaitFile("$o\d0\f0.txt", 20000); Start-Sleep -Milliseconds 50
        $h = [P557]::Hold("\\?\$o\d0\f0.txt:Zone.Identifier"); $sw = [Diagnostics.Stopwatch]::StartNew()
        Start-Sleep -Milliseconds 6000; $now = [P557]::MonNow(); $hit = $false; if ($now -lt 500) { $hit = Cancel-Wait $id }
        if (-not $hit) { [P557]::Release() }   # the old build waits for it on the main thread
        $m = End-Unpack $id 60; $end = $sw.ElapsedMilliseconds - 6600; [P557]::Release(); $n = [P557]::Count($o, $Mark)
        Row 'STUCK' 'RUN' (V ($h -and $hit -and $m -and ($m -notmatch 'TIMED') -and ($script:Gap -le 500))) "a file held $h; Cancel pressed $hit; files $($n[0]), marked $($n[1]); longest time without an answer $($script:Gap) ms; ended $end ms after Cancel; messages: $(Say $m)"; Start-Sleep -Milliseconds 500; Drop $o
    }
    Try-Row 'CLOSE' {
        $d = Case-Dir 'CLOSE' "$Root\many.tar" 'cwd' $Mark; $o = "$Root\o\close"; NewDir $o
        Begin-Unpack $id $d $o 'T557 cwd .*'; [void][P557]::WaitFiles($o, $Files, 60000)
        for ($i = 0; $i -lt 8; $i++) { [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); [void][Drv098f]::PostMessageW((Get-Main $id), 0x0112, [IntPtr]0xF060, [IntPtr]::Zero); Start-Sleep -Milliseconds 40 }
        $m = End-Unpack $id; $alive = Test-Alive $id; $n = [P557]::Count($o, $Mark)
        Row 'CLOSE' 'RUN' (V ($n[1] -eq $Files)) "files $($n[0]), marked $($n[1]); the program runs on $alive; messages: $(Say $m)"; Drop $o
        if (-not (Test-Alive $id)) { $script:id = Start-Tc $StartDir }
    }
    Try-Row 'TIMES' {
        $w = 0; $v = @(); $m = ''
        $places = @("$Root\o\times"); if ([IO.Directory]::Exists($NetRoot)) { $places += "$NetRoot\o\timesn" }
        foreach ($g in $places) {
            $o = $Root + '\o\' + (Split-Path $g -Leaf); $d = Case-Dir 'TIMES' "$Root\few.tar" 'cwd' $Mark; NewDir $o; Begin-Unpack $id $d $g 'T557 cwd .*'; $m += End-Unpack $id
            $w += @("$o\Pkg", "$o\Pkg\in" | Where-Object { [Math]::Abs(([IO.Directory]::GetLastWriteTimeUtc($_) - [DateTime]::Parse('2021-03-04T05:06:08Z').ToUniversalTime()).TotalSeconds) -lt 3 }).Count
        }
        # the program always makes and removes its own temporary folder in the target, so the time of the target moves also without a mark: both must do the same
        foreach ($k in $Mark, '') {
            $p = "$Root\o\times2"; Drop $p; NewDir $p; [IO.Directory]::SetLastWriteTimeUtc($p, [DateTime]'2020-01-02T03:04:06Z'); $d2 = Case-Dir 'TIMES2' "$Root\few.tar" 'cwd' $k
            Begin-Unpack $id $d2 $p 'T557 none .*'; $m2 = End-Unpack $id; $v += "$([IO.Directory]::GetLastWriteTimeUtc($p).ToString('s') -eq '2020-01-02T03:04:06')/$(@([IO.Directory]::GetFileSystemEntries($p)).Count)/$([bool]$m2)"
        }
        Row 'TIMES' 'RUN' (V (($w -eq 2 * $places.Count) -and ($v[0] -eq $v[1]) -and ($v[0] -like '*/0/True') -and -not $m)) "stored folder times $w of $(2 * $places.Count) (local$(if ($places.Count -eq 2) { ', network' })); the program could not be started (time kept/entries/message): with the mark $($v[0]), without $($v[1]); messages: $(Say $m)"
    }
    Try-Row 'GROUP' {
        $d = Case-Dir 'GROUP' "$Root\few.tar" 'cwd' $Mark; $o = "$Root\o\group"; NewDir $o; Begin-Unpack $id $d $o 'T557 cwd .*'; $m = End-Unpack $id
        $g = (Get-Acl -LiteralPath $Root).GetGroup([Security.Principal.SecurityIdentifier]).Value; $e = @([IO.Directory]::GetFileSystemEntries($o, '*', [IO.SearchOption]::AllDirectories)); $k = @($e | Where-Object { (Get-Acl -LiteralPath $_).GetGroup([Security.Principal.SecurityIdentifier]).Value -eq $g }).Count
        Row 'GROUP' 'RUN' (V (($e.Count -eq 5) -and ($k -eq 5))) "entries $($e.Count), with the usual group $k"
    }
    [void](Do-ChangeDir $id $StartDir)
}
catch { Row 'PROBE' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    if ($id) { End-Row 'LIFE' $id (Fatal-Win $id) $before }
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 300
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    Drop $Root
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count; $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ('Rows: PASS {0}, FAIL {1}; {2:N0} s; fixture removed: {3}; registry restored+identical: {4}' -f $np, $nf, $t.Elapsed.TotalSeconds, (-not [IO.Directory]::Exists($Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
