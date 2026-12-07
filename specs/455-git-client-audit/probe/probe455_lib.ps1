<#
.SYNOPSIS
    Feature 455 probe library: the fixtures root, the global Git configuration fixture, the
    marker programs, the slow-git wrapper and the window helpers shared by probe455_a / _b / _c.

.DESCRIPTION
    Dot-source after specs\098-long-path-overruns\probe\fix_probe_lib.ps1 and
    specs\449-git-client-plugin\probe\gc_probe_lib.ps1 (with $Repo and $ShotDir set).

    Fixtures live under C:\tc455_probe (the probe removes only the folders it made there).
    The program and the probe's own git run with GIT_CONFIG_GLOBAL = $GlobalCfg and
    GIT_CONFIG_NOSYSTEM=1.

    Marker programs (C:\tc455_probe\bin\m_<name>.exe, one copy per use): each run writes
    C:\tc455_probe\markers\m_<name>.hit (its arguments and the time). A copy whose name contains
    "filter" passes its standard input to its standard output (a clean / smudge filter). The plan
    names a .cmd; an .exe is used because Git starts some of these programs without a shell
    (fsmonitor hook, ext:: transport, filters) where a .cmd is not run the same way.

    The slow-git wrapper (C:\tc455_probe\bin\git.exe) is the plug-in's Git path override: it runs
    the real Git (TC455_REAL_GIT) with its own command line and inherited standard handles. Each
    call reads the control file TC455_CTL; lines:
        slow <ms> <regex>          sleep <ms> first when the arguments match <regex>
        lock <regex> <file>        create <file> while a matching call runs (an index.lock held)
    and appends to TC455_SLOW_LOG: "<time> start <pid> <args>" / "<time> end <pid> <code>".
    Pure ASCII.
#>

$FxBase = 'C:\tc455_probe'
$BinDir = $FxBase + '\bin'
$MarkDir = $FxBase + '\markers'
$GlobalCfg = $FxBase + '\global.gitconfig'
$CtlFile = $FxBase + '\slow.ctl'
$SlowLog = $FxBase + '\slow.log'
$RealGit = 'C:\Program Files\Git\cmd\git.exe'
$Enc = New-Object Text.UTF8Encoding($false)

function Fx-Reset([string[]]$Names) {
    [void][IO.Directory]::CreateDirectory($FxBase)
    foreach ($n in $Names) {
        $p = Join-Path $FxBase $n
        if (Test-Path -LiteralPath $p) { cmd.exe /c "rmdir /s /q `"$p`"" | Out-Null }
    }
    foreach ($d in @($BinDir, $MarkDir)) { [void][IO.Directory]::CreateDirectory($d) }
    Get-ChildItem -LiteralPath $MarkDir -File -ErrorAction SilentlyContinue | Remove-Item -Force
    [IO.File]::WriteAllText($GlobalCfg, "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n[protocol `"file`"]`n`tallow = always`n[core]`n`tautocrlf = false`n", $Enc)
    [IO.File]::WriteAllText($CtlFile, '', $Enc)
    if (Test-Path -LiteralPath $SlowLog) { Remove-Item -LiteralPath $SlowLog -Force }
}

# ---- the helper programs (compiled once per run) ------------------------------------------------
$MarkerSrc = @'
using System;
using System.IO;
public static class Marker455
{
    public static int Main(string[] args)
    {
        string exe = System.Diagnostics.Process.GetCurrentProcess().MainModule.FileName;
        string name = Path.GetFileNameWithoutExtension(exe);
        string dir = Path.Combine(Path.GetDirectoryName(Path.GetDirectoryName(exe)), "markers");
        try { File.AppendAllText(Path.Combine(dir, name + ".hit"), DateTime.Now.ToString("HH:mm:ss.fff") + " " + string.Join(" ", args) + Environment.NewLine); } catch { }
        if (name.IndexOf("filter", StringComparison.OrdinalIgnoreCase) >= 0)
        {
            var i = Console.OpenStandardInput(); var o = Console.OpenStandardOutput();
            i.CopyTo(o); o.Flush();
            return 0;
        }
        return 1;
    }
}
'@
$SlowGitSrc = @'
using System;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Runtime.InteropServices;
public static class SlowGit455
{
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct STARTUPINFO
    {
        public int cb; public string lpReserved; public string lpDesktop; public string lpTitle;
        public int dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags;
        public short wShowWindow, cbReserved2; public IntPtr lpReserved2, hStdInput, hStdOutput, hStdError;
    }
    [StructLayout(LayoutKind.Sequential)] struct PROCESS_INFORMATION { public IntPtr hProcess, hThread; public int dwProcessId, dwThreadId; }
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool CreateProcessW(string app, StringBuilder cmd, IntPtr pa, IntPtr ta, bool inherit, uint flags, IntPtr env, string dir, ref STARTUPINFO si, out PROCESS_INFORMATION pi);
    [DllImport("kernel32.dll")] static extern IntPtr GetStdHandle(int n);
    [DllImport("kernel32.dll")] static extern uint WaitForSingleObject(IntPtr h, uint ms);
    [DllImport("kernel32.dll")] static extern bool GetExitCodeProcess(IntPtr h, out uint code);
    [DllImport("kernel32.dll")] static extern IntPtr GetCommandLineW();

    static void Log(string line)
    {
        string log = Environment.GetEnvironmentVariable("TC455_SLOW_LOG");
        if (string.IsNullOrEmpty(log)) return;
        for (int i = 0; i < 20; i++)
        {
            try { File.AppendAllText(log, DateTime.Now.ToString("HH:mm:ss.fff") + " " + line + Environment.NewLine); return; }
            catch (IOException) { System.Threading.Thread.Sleep(15); }
        }
    }
    // the command line after the program's own name (as Windows passed it)
    static string Rest(string cl)
    {
        int i = 0;
        while (i < cl.Length && cl[i] == ' ') i++;
        if (i < cl.Length && cl[i] == '"') { int e = cl.IndexOf('"', i + 1); i = e < 0 ? cl.Length : e + 1; }
        else { while (i < cl.Length && cl[i] != ' ' && cl[i] != '\t') i++; }
        while (i < cl.Length && (cl[i] == ' ' || cl[i] == '\t')) i++;
        return cl.Substring(i);
    }
    public static int Main(string[] args)
    {
        string real = Environment.GetEnvironmentVariable("TC455_REAL_GIT");
        if (string.IsNullOrEmpty(real)) real = @"C:\Program Files\Git\cmd\git.exe";
        string rest = Rest(Marshal.PtrToStringUni(GetCommandLineW()));
        int pid = System.Diagnostics.Process.GetCurrentProcess().Id;
        Log("start " + pid + " [" + Environment.CurrentDirectory + "] " + rest);
        string lockFile = null;
        string ctl = Environment.GetEnvironmentVariable("TC455_CTL");
        if (!string.IsNullOrEmpty(ctl) && File.Exists(ctl))
        {
            string[] lines = new string[0];
            try { lines = File.ReadAllLines(ctl); } catch { }
            foreach (string l in lines)
            {
                string[] p = l.Trim().Split(new char[] { ' ' }, 3);
                if (p.Length == 3 && p[0] == "slow")
                {
                    int ms; if (int.TryParse(p[1], out ms) && Regex.IsMatch(rest, p[2])) { Log("sleep " + pid + " " + ms); System.Threading.Thread.Sleep(ms); }
                }
            }
            // lock lines: "lock <regex> <file>" - the regex has no spaces
            foreach (string l in lines)
            {
                string t = l.Trim();
                if (!t.StartsWith("lock ")) continue;
                string r = t.Substring(5);
                int sp = r.IndexOf(' ');
                if (sp <= 0) continue;
                string rx = r.Substring(0, sp), file = r.Substring(sp + 1);
                if (Regex.IsMatch(rest, rx))
                {
                    try { using (File.Create(file)) { } lockFile = file; Log("lock " + pid + " " + file); } catch (Exception e) { Log("lockfail " + pid + " " + e.Message); }
                }
            }
        }
        var si = new STARTUPINFO();
        si.cb = Marshal.SizeOf(typeof(STARTUPINFO));
        si.dwFlags = 0x100; // STARTF_USESTDHANDLES
        si.hStdInput = GetStdHandle(-10); si.hStdOutput = GetStdHandle(-11); si.hStdError = GetStdHandle(-12);
        PROCESS_INFORMATION pi;
        var cmd = new StringBuilder("\"" + real + "\" " + rest);
        uint code = 1;
        if (CreateProcessW(real, cmd, IntPtr.Zero, IntPtr.Zero, true, 0x08000000 /*CREATE_NO_WINDOW*/, IntPtr.Zero, null, ref si, out pi))
        {
            WaitForSingleObject(pi.hProcess, 0xFFFFFFFF);
            GetExitCodeProcess(pi.hProcess, out code);
        }
        else Log("startfail " + pid + " " + Marshal.GetLastWin32Error());
        if (lockFile != null) { try { File.Delete(lockFile); } catch { } }
        Log("end " + pid + " " + code);
        return (int)code;
    }
}
'@
function Build-Helpers {
    $m = Join-Path $BinDir 'marker_base.exe'
    $g = Join-Path $BinDir 'git.exe'
    if (-not (Test-Path -LiteralPath $m)) { Add-Type -TypeDefinition $MarkerSrc -OutputAssembly $m -OutputType ConsoleApplication }
    if (-not (Test-Path -LiteralPath $g)) { Add-Type -TypeDefinition $SlowGitSrc -OutputAssembly $g -OutputType ConsoleApplication }
    return @($m, $g)
}
# a marker program of its own for one use; returns its path in Git form (forward slashes)
function New-Marker([string]$Name) {
    $p = Join-Path $BinDir ("m_{0}.exe" -f $Name)
    Copy-Item -LiteralPath (Join-Path $BinDir 'marker_base.exe') -Destination $p -Force
    return ($p -replace '\\', '/')
}
function Marker-Hit([string]$Name) { $f = Join-Path $MarkDir ("m_{0}.hit" -f $Name); if (Test-Path -LiteralPath $f) { return ([IO.File]::ReadAllText($f)).Trim() }; return '' }
function Set-Ctl([string[]]$Lines) { [IO.File]::WriteAllText($CtlFile, (($Lines -join "`n") + "`n"), $Enc) }
function Read-Shared([string]$File) {
    if (-not (Test-Path -LiteralPath $File)) { return '' }
    $fs = [IO.File]::Open($File, 'Open', 'Read', 'ReadWrite')
    try { $sr = New-Object IO.StreamReader($fs); return $sr.ReadToEnd() } finally { $fs.Close() }
}
function SlowLog-Lines { return @((Read-Shared $SlowLog) -split "`r?`n" | Where-Object { $_ }) }

# ---- git of the probe ---------------------------------------------------------------------------
function G([string]$Dir, [string[]]$a, [string]$In) {
    $ErrorActionPreference = 'Continue'
    if ($PSBoundParameters.ContainsKey('In')) { $out = $In | & $RealGit -C $Dir @a 2>&1 } else { $out = & $RealGit -C $Dir @a 2>&1 }
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " in $Dir failed: " + (($out | ForEach-Object { "$_" }) -join ' ')) }
    return (($out | ForEach-Object { "$_" }) -join "`n")
}
function GQ([string]$Dir, [string[]]$a) { $ErrorActionPreference = 'Continue'; $o = & $RealGit -C $Dir @a 2>$null; if ($LASTEXITCODE -ne 0) { return '' }; return (($o | ForEach-Object { "$_" }) -join "`n").Trim() }
function Rev([string]$Dir, [string]$Ref) { return (GQ $Dir @('rev-parse', '--verify', '--quiet', $Ref)) }
function WriteF([string]$Path, [string]$Text) { [void][IO.Directory]::CreateDirectory((Split-Path $Path)); [IO.File]::WriteAllText($Path, $Text, $Enc) }
function Commit([string]$Dir, [string]$Msg) { G $Dir @('add', '-A') | Out-Null; G $Dir @('commit', '-q', '-m', $Msg) | Out-Null }
function New-Repo([string]$Dir) { G $FxBase @('init', '-q', $Dir) | Out-Null; WriteF "$Dir\a.txt" "a`n"; Commit $Dir 'Base' }

# ---- program and window helpers -----------------------------------------------------------------
function Wait-Until([scriptblock]$Cond, [double]$Seconds = 10) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (& $Cond) { return $true }; Start-Sleep -Milliseconds 150 }
    return [bool](& $Cond)
}
function P([IntPtr]$F, [string]$Name) { return [int][Tc449]::Prop($F, 'TcGit.' + $Name) }
function Idle([IntPtr]$Frame, [double]$Seconds = 20) { Start-Sleep -Milliseconds 300; [void](Wait-Until { (P $Frame 'Busy') -eq 0 } $Seconds); Start-Sleep -Milliseconds 400 }
function Refresh-Wait([IntPtr]$Frame) { Post-Cmd $Frame (Cid 'CM_REFRESH'); Idle $Frame; Start-Sleep -Milliseconds 400 }
function Press([IntPtr]$W, [int]$Button) { Post-Cmd $W $Button; [void](Wait-Until { -not [Drv098f]::IsWindow($W) } 5) }
function First-Kid([IntPtr]$W, [string]$Class) {
    $k = @([Drv098f]::Kids($W) | Where-Object { [Drv098f]::Cls($_) -eq $Class -and [Drv098f]::IsWindowVisible($_) })
    if ($k.Count) { return $k[0] }; return [IntPtr]::Zero
}
function Kids-Of([IntPtr]$W, [string]$Class) { return @([Drv098f]::Kids($W) | Where-Object { [Drv098f]::Cls($_) -eq $Class -and [Drv098f]::IsWindowVisible($_) }) }
function Find-Button([IntPtr]$W, [string]$Like) {
    foreach ($c in [Drv098f]::Kids($W)) { if ([Drv098f]::Cls($c) -eq 'Button' -and ([Drv098f]::Txt($c) -replace '&', '') -like $Like) { return $c } }
    return [IntPtr]::Zero
}
function Set-Edit([IntPtr]$W, [string]$Text) { $e = First-Kid $W 'Edit'; if ($e -eq [IntPtr]::Zero) { return $false }; [void][Drv098f]::SetText($e, $Text, 5000); return $true }
function Set-Combo([IntPtr]$W, [string]$Text, [int]$Index = 0) {
    $c = @(Kids-Of $W 'ComboBox'); if ($c.Count -le $Index) { return $false }
    [void][Drv098f]::SetText($c[$Index], $Text, 5000); return $true
}
# a window with the items of its list boxes (the trust question lists its findings there)
function WinDescL([IntPtr]$H) {
    $d = WinDesc $H
    foreach ($c in [Drv098f]::Kids($H)) { if ([Drv098f]::Cls($c) -eq 'ListBox') { $d += ' {list: ' + (Esc ((@([Tc449]::ListItems($c)) -join ' ; '))) + '}' } }
    return $d
}
function J([object[]]$Seen) { return (Tail (($Seen | ForEach-Object { "$_" }) -join ' || ') 900) }
# a window's answer: a message box's "yes" is IDYES when it has no IDOK
function Answer-Id([IntPtr]$W, [int]$Button) {
    if ($Button -eq 1 -and -not @([Drv098f]::Kids($W) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 1 }).Count -and @([Drv098f]::Kids($W) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 6 }).Count) { return 6 }
    return $Button
}
# posts a command and answers the windows it opens, in turn; returns the descriptions seen
function Drive([int]$Id, [IntPtr]$Frame, [scriptblock]$Start, [int[]]$Answers, [double]$Seconds = 6, [scriptblock]$Fill) {
    $seen = @()
    $known = @(Get-Tops $Id)
    & $Start
    for ($i = 0; $i -lt $Answers.Count; $i++) {
        $w = Wait-NewWin $Id $known $Seconds
        if ($w -eq [IntPtr]::Zero) { $seen += '<no window>'; break }
        $known += $w
        Start-Sleep -Milliseconds 250
        if ($i -eq 0 -and $Fill) { & $Fill $w }
        $seen += (WinDescL $w)
        Press $w (Answer-Id $w $Answers[$i])
    }
    if ($Frame -ne [IntPtr]::Zero) { Idle $Frame }
    return , $seen
}
# the windows that open within $Seconds, each answered with $Button (an information box: OK)
function Collect([int]$Id, $Known, [double]$Seconds = 3, [int]$Button = 1) {
    $seen = @()
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        $w = Wait-NewWin $Id $Known 0.5
        if ($w -ne [IntPtr]::Zero) { $Known += $w; $seen += (WinDescL $w); Press $w (Answer-Id $w $Button) }
    }
    return , $seen
}
function Ping([IntPtr]$H, [uint32]$Ms = 1000) {
    $r = [IntPtr]::Zero
    return ([Tc449]::SendMessageTimeoutW($H, 0, [IntPtr]::Zero, [IntPtr]::Zero, 2, $Ms, [ref]$r) -ne [IntPtr]::Zero) # SMTO_ABORTIFHUNG
}
function Select-Row([IntPtr]$Frame, [string]$ListName, [int]$K) {
    $l = Kid $Frame (Cid $ListName); if ($l -eq [IntPtr]::Zero) { return $false }
    SendKey $l 0x24; for ($i = 0; $i -lt $K; $i++) { SendKey $l 0x28 }
    Start-Sleep -Milliseconds 250; return $true
}
function Select-HistRow([IntPtr]$Frame, [int]$N) {
    Post-Cmd $Frame (Cid 'CM_HISTORY'); Start-Sleep -Milliseconds 400
    [void](Select-Row $Frame 'IDW_HISTORY' $N)
}
# opens the diff window of the selected row of a File Status list
function Open-Diff([int]$Id, [IntPtr]$Frame, [string]$ListName, [int]$K) {
    Post-Cmd $Frame (Cid 'CM_FILESTATUS'); Start-Sleep -Milliseconds 300
    if (-not (Select-Row $Frame $ListName $K)) { return [IntPtr]::Zero }
    $known = Get-Tops $Id
    Post-Cmd $Frame (Cid 'CM_SHOWDIFF')
    $dw = Wait-NewWin $Id $known 8
    if ($dw -ne [IntPtr]::Zero) { [void](Wait-Until { [Tc449]::Prop($dw, 'TcGit.Rows') -gt 0 } 8) }
    return $dw
}
function Diff-Body([IntPtr]$Dw) {
    $best = [IntPtr]::Zero; $bestH = 0
    foreach ($c in [Drv098f]::Kids($Dw)) {
        if (-not [Drv098f]::IsWindowVisible($c)) { continue }
        $r = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($c, [ref]$r)
        if (($r.Bottom - $r.Top) -gt $bestH) { $best = $c; $bestH = $r.Bottom - $r.Top }
    }
    return $best
}
function Click-Row([IntPtr]$Dw, [int]$Row) {
    $body = Diff-Body $Dw
    $rh = [int][Tc449]::Prop($Dw, 'TcGit.RowH'); if ($rh -le 0) { $rh = 20 }
    $lp = (($Row * $rh + [int]($rh / 2)) -shl 16) -bor 300
    [void][Drv098f]::Send($body, 0x0201, 1, $lp, 5000); [void][Drv098f]::Send($body, 0x0202, 0, $lp, 5000)
    return [int][Tc449]::Prop($Dw, 'TcGit.Sel')
}
# selects the first changed line of a diff window (rows 0..40 tried)
function Select-Changed([IntPtr]$Dw) { for ($r = 0; $r -lt 40; $r++) { if ((Click-Row $Dw $r) -gt 0) { return $r } }; return -1 }
function Close-Top([IntPtr]$W) { if ([Drv098f]::IsWindow($W)) { [void][Drv098f]::PostMessageW($W, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); [void](Wait-Until { -not [Drv098f]::IsWindow($W) } 5) } }
function Frame-Title([IntPtr]$F) { return [Drv098f]::Txt($F) }
# opens 'Dir' in the Git window: the panel goes there (Change Directory), then Ctrl+Shift+G; the
# windows that open (a trust question, ...) are answered with $Answers; returns the frame and what
# was seen. $Leaf = the expected tab title start.
function Open-Repo([int]$Id, [string]$Dir, [int[]]$Answers = @(), [double]$Seconds = 8) {
    [void](Do-ChangeDir $Id $Dir)
    Start-Sleep -Milliseconds 500
    $known = @(Get-Tops $Id)
    $seen = @()
    [void](Open-GitFromPanel $Id (Get-LeftList $Id))
    $leaf = Split-Path $Dir -Leaf
    $sw = [Diagnostics.Stopwatch]::StartNew(); $ai = 0
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        $f = Get-GitFrame $Id
        foreach ($h in (Get-Tops $Id)) {
            if ($known -contains $h -or $h -eq $f -or -not [Drv098f]::IsWindowVisible($h)) { continue }
            $known += $h; Start-Sleep -Milliseconds 300
            $seen += (WinDescL $h)
            $b = if ($ai -lt $Answers.Count) { $Answers[$ai] } else { 2 }; $ai++
            Press $h (Answer-Id $h $b)
        }
        if ($f -ne [IntPtr]::Zero -and (Frame-Title $f) -like ($leaf + ' *') -and $ai -ge $Answers.Count) { break }
        Start-Sleep -Milliseconds 200
    }
    $f = Get-GitFrame $Id
    if ($f -ne [IntPtr]::Zero -and (Frame-Title $f) -like ($leaf + ' *')) {
        # loaded: the tab's history, refs and status are read (the commands' state depends on them)
        [void][Tc449]::ShowWindow($f, 9)
        Start-Sleep -Milliseconds 1200; Idle $f
        Refresh-Wait $f
        [void](Wait-Until { (P $f 'HistoryRows') -gt 0 } 10)
        Start-Sleep -Milliseconds 600
    }
    return @($f, $seen)
}
# descendants of a process (by parent id), deepest first
function Descendants([int]$Root) {
    $all = @(Get-CimInstance Win32_Process -ErrorAction SilentlyContinue)
    $res = New-Object Collections.ArrayList
    $q = New-Object Collections.Queue; $q.Enqueue($Root)
    while ($q.Count) { $p = $q.Dequeue(); foreach ($c in $all) { if ($c.ParentProcessId -eq $p -and $c.ProcessId -ne $Root) { [void]$res.Add($c); $q.Enqueue($c.ProcessId) } } }
    return @($res)
}
function Kill-Children([int]$Root) { foreach ($c in @(Descendants $Root)) { Stop-Process -Id $c.ProcessId -Force -ErrorAction SilentlyContinue } }
function Set-GcOptions([hashtable]$Dw, [hashtable]$Bin) {
    $k = "$RegKey\Settings\Plugins Configuration\GITCLIENT\Options"
    & reg.exe add $k /f | Out-Null
    if ($Dw) { foreach ($n in $Dw.Keys) { & reg.exe add $k /v $n /t REG_DWORD /d $Dw[$n] /f | Out-Null } }
    if ($Bin) { foreach ($n in $Bin.Keys) { $hex = -join ($Enc.GetBytes($Bin[$n]) | ForEach-Object { $_.ToString('X2') }); & reg.exe add $k /v $n /t REG_BINARY /d $hex /f | Out-Null } }
    & cmd.exe /c "reg delete `"$RegKey\Settings\Plugins Configuration\GITCLIENT`" /v OpenTabs /f >nul 2>&1"
}
# the end of one program run: the Git window and the main window closed; LEAKS and EXIT rows
function End-Program([int]$Id, [string]$Tag) {
    $f = Get-GitFrame $Id
    if ($f -ne [IntPtr]::Zero) {
        [void][Drv098f]::PostMessageW($f, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        $known = @(Get-Tops $Id | Where-Object { $_ -ne $f })
        [void](Wait-Until { -not [Drv098f]::IsWindow($f) } 10)
        if ([Drv098f]::IsWindow($f)) { foreach ($w in (Get-Tops $Id)) { if ($known -notcontains $w -and $w -ne $f) { Out ('close window: ' + (WinDesc $w)); Press $w (Answer-Id $w 1) } } }
    }
    $dbgErr = [Tc449Dbg]::Start($Id)
    [void][Drv098f]::PostMessageW((Get-Main $Id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not (Test-Alive $Id) } 25)
    $leakWin = $false
    if (Test-Alive $Id) { $tops = @(Get-Tops $Id | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ }); $leakWin = ($tops -join ' ') -match 'Detected memory leaks'; Out ("STILL RUNNING: " + ($tops -join ' || ')) }
    Stop-Tc $Id
    $dbg = @([Tc449Dbg]::Stop())
    [IO.File]::WriteAllLines((Join-Path $ShotDir ("debug_output_{0}.txt" -f $Tag)), [string[]]$dbg)
    $leakLines = @($dbg | Where-Object { $_ -match 'Detected memory leaks|normal block at' }).Count
    Row ("LEAKS-" + $Tag) 'debug heap at the exit' (V (-not $leakWin -and $leakLines -eq 0)) ("leak box={0}; leak lines {1}; {2} debug lines {3}" -f $leakWin, $leakLines, $dbg.Count, $dbgErr)
    $code = ExitCodeOf $Id
    Row ("EXIT-" + $Tag) 'program exit' (V ($code -eq '0x00000000')) ("exit code {0}" -f $code)
}
function Row-ND([string]$Case, [string]$Step, [string]$Why) { Row $Case $Step 'NOT DRIVEN' $Why }
