<#
.SYNOPSIS
    Feature 458 GUI probe: the rows of ..\ROWS.md (groups G1-G5) driven in the running program on the
    hidden desktop - the sign-in question, the Sign In dialog, the Passwords page, the progress
    window, the Git window's close, background fetches.

.DESCRIPTION
    Runs only through tools\run_on_hidden_desktop.ps1 (fix_probe_lib.ps1 refuses any other desktop),
    with no tandemcommander.exe running. Prints exactly one line per row:
        ROW <id> PASS|FAIL|NOT DRIVEN <detail>
    and at the end
        TOTAL pass=<n> fail=<n> notdriven=<n>
    Other lines start with '# '.

    Isolation (CLAUDE.md, working method):
    - The probe's own process environment - inherited by every Git run of the fixtures, by the
      servers and by every tandemcommander.exe it starts - is private: HOME, XDG_CONFIG_HOME and
      GIT_CONFIG_GLOBAL in %TEMP%\tc458, GIT_CONFIG_NOSYSTEM=1, GCM_INTERACTIVE=never, no
      GIT_ASKPASS / SSH_ASKPASS / SSH_AUTH_SOCK / GIT_SSH(_COMMAND) / LC_ALL / LANGUAGE. Before
      anything is touched, `git config --list --show-origin` must name only files under %TEMP%\tc458
      and no credential.helper - else the probe refuses to run. The program therefore never reads the
      user's Git configuration and never reaches Git Credential Manager. (457's signin.ps1 set only
      GIT_CONFIG_GLOBAL / GIT_CONFIG_NOSYSTEM: ~/.ssh, the XDG file and HOME stayed the user's.)
      One row (G5-R7-1c) starts the program with GIT_CONFIG_NOSYSTEM unset and GIT_CONFIG_SYSTEM
      naming a pipe that never answers - nothing of the system's configuration is read there either.
    - HKCU\Software\Tandem Commander is exported to %TEMP%\tc458_backup.reg before and imported after
      (verified by a second export, SHA-256 equal); the file is removed only when they are equal.
    - %LOCALAPPDATA%\Tandem Commander\Git Client (credentials.dat and every file beside it, a left
      copy included) is renamed aside for the run and renamed back at the end (file list and SHA-256
      compared); the rows use an empty folder of that name.
    - R4-V3-1 renames <Exe dir>\plugins\gitclient\tcgitaskpass.exe to tcgitaskpass.exe.tc458-aside for
      its first fetch and back in its own finally; the probe's finally renames a left aside file back
      (never over an existing tcgitaskpass.exe). The row refuses to start when the aside name exists.
    - Servers listen on 127.0.0.1 (one on 127.0.0.2) only; fixtures live under %TEMP%\tc458.
    - Only processes this probe started are ended, by pid (and their descendants).
    - No real keyboard, clipboard or wallpaper is used; test secrets are random per run and never
      printed.

    Every wait has a timeout; -MaxMinutes is a global hard deadline (rows not started by then are
    NOT DRIVEN, a running row's waits are cut short).

.PARAMETER Exe          tandemcommander.exe (a Debug build for G2-R7-3)
.PARAMETER Rows         row ids to run (comma or space separated); default: all, in ROWS.md order
.PARAMETER Log          a file that receives a copy of every printed line
.PARAMETER MaxMinutes   the global deadline (default 75)
.PARAMETER PortableExe  the portable edition's tandemcommander.exe (G3-R2-2; else NOT DRIVEN)
.PARAMETER ShotDir      screenshots (default .\shots beside this script)
#>
param([Parameter(Mandatory = $true)][string]$Exe, [string[]]$Rows, [string]$Log, [int]$MaxMinutes = 75, [string]$PortableExe, [string]$ShotDir)

# (fix_probe_lib.ps1 defines $Rows, $Started, $StartDir, $Root ... - the parameters are read first)
$WantRows = @($Rows | ForEach-Object { "$_" -split '[,; ]+' } | Where-Object { $_ })
$ProbeLog = $Log

function Get-Sha256([string]$Path) {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try { $b = [System.IO.File]::ReadAllBytes($Path); return [System.BitConverter]::ToString($sha.ComputeHash($b)) } finally { $sha.Dispose() }
}
if (-not (Get-Command Get-FileHash -ErrorAction SilentlyContinue)) {
    function global:Get-FileHash([string]$LiteralPath) { [pscustomobject]@{ Hash = (Get-Sha256 $LiteralPath) } }
}
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..\..\..')).Path
$Evid = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..\evidence')).Path
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot 'shots' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
Add-Type -AssemblyName System.Security

if (-not ('Win458' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
public static class Win458
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct GUITHREADINFO { public int cbSize; public uint flags; public IntPtr hwndActive, hwndFocus, hwndCapture, hwndMenuOwner, hwndMoveSize, hwndCaret; public RECT rcCaret; }
    [DllImport("user32.dll", EntryPoint = "GetWindowLongPtrW")] public static extern IntPtr GetWindowLongPtr(IntPtr h, int i);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] public static extern bool GetGUIThreadInfo(uint tid, ref GUITHREADINFO info);
    [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr h);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
    [DllImport("user32.dll", SetLastError = true)] public static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] public static extern void OutputDebugStringW(string s);
    public static long Style(IntPtr h) { return GetWindowLongPtr(h, -16).ToInt64(); }
    public static uint Thread(IntPtr h) { uint pid; return GetWindowThreadProcessId(h, out pid); }
    public static uint MenuFlags(IntPtr h)
    {
        var gi = new GUITHREADINFO(); gi.cbSize = Marshal.SizeOf(typeof(GUITHREADINFO));
        if (!GetGUIThreadInfo(Thread(h), ref gi)) return 0xFFFFFFFF;
        return gi.flags;
    }
    // WM_NULL with SMTO_ABORTIFHUNG: TRUE when the window's thread answered within ms
    public static bool Ping(IntPtr h, uint ms) { IntPtr r; return SendMessageTimeoutW(h, 0, IntPtr.Zero, IntPtr.Zero, 2, ms, out r) != IntPtr.Zero; }
    public static string Rect(IntPtr h) { RECT r; if (!GetWindowRect(h, out r)) return ""; return r.Left + "," + r.Top + "," + r.Right + "," + r.Bottom; }

    // the current environment block of another (x64) process: PEB -> ProcessParameters -> Environment
    [DllImport("ntdll.dll")] static extern int NtQueryInformationProcess(IntPtr h, int cls, IntPtr info, int len, out int ret);
    [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool ReadProcessMemory(IntPtr h, IntPtr addr, byte[] buf, IntPtr size, out IntPtr read);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    static IntPtr ReadPtr(IntPtr h, IntPtr a) { var b = new byte[8]; IntPtr n; if (!ReadProcessMemory(h, a, b, (IntPtr)8, out n)) return IntPtr.Zero; return (IntPtr)BitConverter.ToInt64(b, 0); }
    public static string EnvVar(int pid, string name)
    {
        IntPtr h = OpenProcess(0x0410, false, (uint)pid); // QUERY_INFORMATION | VM_READ
        if (h == IntPtr.Zero) return "<no access>";
        try
        {
            IntPtr pbi = Marshal.AllocHGlobal(48); int ret;
            try
            {
                if (NtQueryInformationProcess(h, 0, pbi, 48, out ret) != 0) return "<query failed>";
                IntPtr peb = Marshal.ReadIntPtr(pbi, 8);
                IntPtr pp = ReadPtr(h, peb + 0x20);
                IntPtr env = ReadPtr(h, pp + 0x80);
                var sz = new byte[8]; IntPtr n;
                if (!ReadProcessMemory(h, pp + 0x3F0, sz, (IntPtr)8, out n)) return "<size unreadable>";
                long size = BitConverter.ToInt64(sz, 0); if (size <= 0 || size > 4 * 1024 * 1024) size = 65536;
                var buf = new byte[size];
                if (!ReadProcessMemory(h, env, buf, (IntPtr)size, out n)) return "<environment unreadable>";
                foreach (string v in System.Text.Encoding.Unicode.GetString(buf, 0, (int)n).Split('\0'))
                    if (v.StartsWith(name + "=", StringComparison.OrdinalIgnoreCase)) return v.Substring(name.Length + 1);
                return "<unset>";
            }
            finally { Marshal.FreeHGlobal(pbi); }
        }
        finally { CloseHandle(h); }
    }
}

// OutputDebugString of every process (the DBWIN protocol), kept with its process id
public static class Dbg458
{
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateEventW(IntPtr a, bool manual, bool initial, string name);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateFileMappingW(IntPtr file, IntPtr a, uint protect, uint hi, uint lo, string name);
    [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr MapViewOfFile(IntPtr m, uint access, uint hi, uint lo, UIntPtr size);
    [DllImport("kernel32.dll")] static extern bool SetEvent(IntPtr h);
    [DllImport("kernel32.dll")] static extern uint WaitForSingleObject(IntPtr h, uint ms);
    static List<string> Lines = new List<string>();
    static volatile bool Run;
    static System.Threading.Thread T;
    public static string Start()
    {
        IntPtr ready = CreateEventW(IntPtr.Zero, false, false, "DBWIN_BUFFER_READY");
        IntPtr data = CreateEventW(IntPtr.Zero, false, false, "DBWIN_DATA_READY");
        IntPtr map = CreateFileMappingW(new IntPtr(-1), IntPtr.Zero, 4, 0, 4096, "DBWIN_BUFFER");
        if (ready == IntPtr.Zero || data == IntPtr.Zero || map == IntPtr.Zero) return "DBWIN objects not available";
        IntPtr view = MapViewOfFile(map, 4, 0, 0, new UIntPtr(4096));
        if (view == IntPtr.Zero) return "MapViewOfFile failed";
        lock (Lines) Lines.Clear();
        Run = true;
        T = new System.Threading.Thread(() =>
        {
            SetEvent(ready);
            while (Run)
            {
                if (WaitForSingleObject(data, 200) != 0) continue;
                int p = Marshal.ReadInt32(view);
                string s = Marshal.PtrToStringAnsi(view + 4);
                if (s != null) lock (Lines) Lines.Add(p + "|" + s.TrimEnd('\r', '\n'));
                SetEvent(ready);
            }
        });
        T.IsBackground = true;
        T.Start();
        return "";
    }
    public static string[] Read() { lock (Lines) return Lines.ToArray(); }
    public static void Stop() { Run = false; if (T != null) T.Join(1000); }
}

// review round 6 (1): does a static text control show its whole text? The static paints with
// DrawText(DT_WORDBREAK | DT_EXPANDTABS [| DT_NOPREFIX] [| DT_EDITCONTROL]) in its client rectangle;
// without DT_EDITCONTROL a word wider than the control (a path without spaces) is cut at its right
// edge. The text is measured here with the same flags and the form's font (the message font at the
// window's DPI, CGcFonts::Normal): "fits=<0|1> w=<client> h=<client> needW=<r.right> needH=<r.bottom>
// editcontrol=<0|1>"
public static class Fit458
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] public struct LOGFONTW
    {
        public int lfHeight, lfWidth, lfEscapement, lfOrientation, lfWeight;
        public byte lfItalic, lfUnderline, lfStrikeOut, lfCharSet, lfOutPrecision, lfClipPrecision, lfQuality, lfPitchAndFamily;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string lfFaceName;
    }
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] public struct NONCLIENTMETRICSW
    {
        public int cbSize, iBorderWidth, iScrollWidth, iScrollHeight, iCaptionWidth, iCaptionHeight;
        public LOGFONTW lfCaptionFont; public int iSmCaptionWidth, iSmCaptionHeight; public LOGFONTW lfSmCaptionFont;
        public int iMenuWidth, iMenuHeight; public LOGFONTW lfMenuFont, lfStatusFont, lfMessageFont; public int iPaddedBorderWidth;
    }
    [DllImport("user32.dll")] static extern bool SystemParametersInfoForDpi(uint action, uint param, ref NONCLIENTMETRICSW v, uint winIni, uint dpi);
    [DllImport("user32.dll")] static extern uint GetDpiForWindow(IntPtr h);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll", EntryPoint = "GetWindowLongPtrW")] static extern IntPtr GetWindowLongPtr(IntPtr h, int i);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowTextLengthW(IntPtr h);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowTextW(IntPtr h, System.Text.StringBuilder s, int n);
    [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr h);
    [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h, IntPtr dc);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int DrawTextW(IntPtr dc, string s, int n, ref RECT r, uint f);
    [DllImport("gdi32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateFontIndirectW(ref LOGFONTW lf);
    [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc, IntPtr o);
    [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr o);
    public static string Measure(IntPtr h)
    {
        long style = GetWindowLongPtr(h, -16).ToInt64();
        uint dpi = GetDpiForWindow(h); if (dpi == 0) dpi = 96;
        var ncm = new NONCLIENTMETRICSW(); ncm.cbSize = Marshal.SizeOf(typeof(NONCLIENTMETRICSW));
        LOGFONTW lf;
        if (SystemParametersInfoForDpi(0x29, (uint)ncm.cbSize, ref ncm, 0, dpi)) lf = ncm.lfMessageFont;
        else { lf = new LOGFONTW(); lf.lfHeight = -(int)(9 * dpi / 72); lf.lfFaceName = "Segoe UI"; }
        lf.lfQuality = 5; // CLEARTYPE_QUALITY
        RECT c; GetClientRect(h, out c);
        int n = GetWindowTextLengthW(h); var sb = new System.Text.StringBuilder(n + 1); GetWindowTextW(h, sb, n + 1);
        string s = sb.ToString();
        bool edit = (style & 0x2000) != 0; // SS_EDITCONTROL
        uint flags = 0x400 | 0x10 | 0x40 | ((style & 0x80) != 0 ? 0x800u : 0u) | (edit ? 0x2000u : 0u); // CALCRECT | WORDBREAK | EXPANDTABS | NOPREFIX | EDITCONTROL
        IntPtr dc = GetDC(IntPtr.Zero); IntPtr f = CreateFontIndirectW(ref lf); IntPtr o = SelectObject(dc, f);
        RECT r = new RECT(); r.Right = c.Right - c.Left;
        DrawTextW(dc, s, s.Length, ref r, flags);
        SelectObject(dc, o); DeleteObject(f); ReleaseDC(IntPtr.Zero, dc);
        bool fits = r.Right <= c.Right - c.Left && r.Bottom <= c.Bottom - c.Top;
        return "fits=" + (fits ? 1 : 0) + " w=" + (c.Right - c.Left) + " h=" + (c.Bottom - c.Top) + " needW=" + r.Right + " needH=" + r.Bottom + " editcontrol=" + (edit ? 1 : 0);
    }
}
'@
}

# ======================================================================================================
# constants
# ======================================================================================================
$FxRoot = $TempRoot + '\tc458'
$PrivHome = $FxRoot + '\home'
$GlobalCfg = $FxRoot + '\global.gitconfig'
$RegBackup = Join-Path $env:TEMP 'tc458_backup.reg'
$StoreDir = Join-Path $env:LOCALAPPDATA 'Tandem Commander\Git Client'
$StoreAside = $StoreDir + '.tc458-aside'
$StoreFile = Join-Path $StoreDir 'credentials.dat'
$Enc = New-Object Text.UTF8Encoding($false)
$Entropy = [Text.Encoding]::Unicode.GetBytes('Tandem Commander Git Client credentials 1')
$StoreHdr = [Text.Encoding]::ASCII.GetBytes("TCGITCRED 1`r`n")
$PwOk = 'pw458a-' + [Guid]::NewGuid().ToString('N').Substring(0, 12)
$PwBad = 'pw458b-' + [Guid]::NewGuid().ToString('N').Substring(0, 12)
$PwNew = 'pw458c-' + [Guid]::NewGuid().ToString('N').Substring(0, 12)
$PwFile = $FxRoot + '\pw.txt'
$PortAuth = 18458; $PortNone = 18459; $Port401 = 18460; $PortRedir = 18461; $PortRedirTo = 18462; $PortSlow = 18463; $Port403 = 18464
$SshPort = 22458
$NotRemoteLike = '*is not a server of this repository*'
$WaitBoxLike = '*Waiting for the Git operation to finish*'
$PwId = @{ Heading = 4510; Note = 4516; Output = 4517; BtnOutput = 4540; BtnCancel = 4544; BtnClose = 4545; BtnSignIn = 4546 }
$Py = $null
foreach ($c in @(Get-Command python.exe -All -ErrorAction SilentlyContinue)) { if ($c.Source -notlike '*WindowsApps*') { $Py = $c.Source; break } }
$GitExe = (Get-Command git.exe).Source
$GitRoot = Split-Path $GitExe
for ($i = 0; $i -lt 3 -and -not (Test-Path -LiteralPath (Join-Path $GitRoot 'usr\bin\ssh.exe')); $i++) { $GitRoot = Split-Path $GitRoot }
$KeyScan = Join-Path $GitRoot 'usr\bin\ssh-keyscan.exe'
$EnvKeys = @('HOME', 'GIT_CONFIG_GLOBAL', 'GIT_CONFIG_NOSYSTEM', 'GIT_CONFIG_SYSTEM', 'XDG_CONFIG_HOME', 'GIT_ASKPASS', 'SSH_ASKPASS', 'SSH_ASKPASS_REQUIRE',
    'TC_GITCLIENT_ASKPASS', 'GCM_INTERACTIVE', 'GIT_TERMINAL_PROMPT', 'SSH_AUTH_SOCK', 'GIT_SSH', 'GIT_SSH_COMMAND', 'GIT_SSH_VARIANT', 'LC_ALL', 'LANGUAGE',
    'GIT_TRACE', 'GIT_DIR', 'GIT_WORK_TREE', 'GIT_LFS_SKIP_SMUDGE', 'GC458_LIMITMS', 'DISPLAY', 'GIT_CONFIG_COUNT', 'GIT_CONFIG_PARAMETERS')
$SavedEnv = @{}
foreach ($k in $EnvKeys) { $SavedEnv[$k] = [Environment]::GetEnvironmentVariable($k, 'Process') }
# R4-V3-1: the plug-in's sign-in program (GcAskpassExe: the folder of gitclient.spl) and its aside name
$AskpassFile = Join-Path (Split-Path $Exe) 'plugins\gitclient\tcgitaskpass.exe'
$AskpassAside = $AskpassFile + '.tc458-aside'

$script:Clock = [Diagnostics.Stopwatch]::StartNew()
$script:Results = New-Object System.Collections.ArrayList
$script:Emitted = @{}
$script:Aux = New-Object System.Collections.ArrayList     # servers / pipes (process objects)
$script:Locks = New-Object System.Collections.ArrayList   # files with a denying ACL (reset before delete)
$script:Frames = @{}

# ======================================================================================================
# output
# ======================================================================================================
function Say([string]$s) {
    # (review round 14 N4: the results are committed - the user's profile folder is written as
    # <profile> in every spelling the probe meets: C:\Users\x, C:/Users/x, /c/Users/x, C:\\Users\\x)
    $prof = [string]$env:USERPROFILE
    if ($prof) {
        $fw = $prof -replace '\\', '/'
        $forms = @($prof, $fw, ($prof -replace '\\', '\\'), ('/' + $fw.Substring(0, 1).ToLowerInvariant() + $fw.Substring(2)))
        foreach ($f in $forms) { $s = [regex]::Replace($s, [regex]::Escape($f), '<profile>', 'IgnoreCase') }
    }
    [Console]::Out.WriteLine($s); [Console]::Out.Flush()
    if ($ProbeLog) { [IO.File]::AppendAllText($ProbeLog, $s + "`r`n", $Enc) }
}
function Note([string]$s) { Say ('# ' + (Clean $s 900)) }
function Clean([string]$s, [int]$Max = 700) {
    if ($null -eq $s) { return '' }
    foreach ($pw in @($PwOk, $PwBad, $PwNew)) { $s = $s.Replace($pw, '<PW>') }
    $s = ($s -replace "`r?`n", ' / ') -replace '\s+', ' '
    $s = Esc $s
    if ($s.Length -gt $Max) { $s = $s.Substring(0, $Max) + '...' }
    return $s.Trim()
}
# (the library's registry restore and other helpers print through Out: those lines are notes)
function Out([string]$s) { Note $s }
function Emit([string]$Id, [string]$Verdict, [string]$Detail) {
    if ($script:Emitted.ContainsKey($Id)) { Note ("(second verdict of {0} ignored: {1} {2})" -f $Id, $Verdict, $Detail); return }
    # a row cut short by the global deadline proves nothing either way
    if ($Verdict -eq 'FAIL' -and (Left) -le 0) { $Verdict = 'NOT DRIVEN'; $Detail = 'the global deadline was reached during the row; ' + $Detail }
    $script:Emitted[$Id] = $Verdict
    [void]$script:Results.Add($Verdict)
    Say ("ROW {0} {1} {2}" -f $Id, $Verdict, (Clean $Detail 3000))
}
function V([bool]$ok) { if ($ok) { return 'PASS' } else { return 'FAIL' } }
function B($x) { if ($x) { return 'yes' } else { return 'no' } }

# ======================================================================================================
# deadline and waits
# ======================================================================================================
function Left { return ($MaxMinutes * 60.0) - $script:Clock.Elapsed.TotalSeconds }
# (the condition runs in this function's scope - PowerShell scopes are dynamic and names are
# case-blind: a parameter '$S' here hid a caller's '$s' (its server) inside the condition, so every
# name of this function is prefixed)
function Wait-Until([scriptblock]$wuCond, [double]$wuSeconds = 10, [int]$wuStepMs = 100) {
    $wuLim = [Math]::Min($wuSeconds, [Math]::Max(0.0, (Left)))
    $wuSw = [Diagnostics.Stopwatch]::StartNew()
    while ($wuSw.Elapsed.TotalSeconds -lt $wuLim) { if (& $wuCond) { return $true }; Start-Sleep -Milliseconds $wuStepMs }
    return [bool](& $wuCond)
}
function Pause-For([double]$pfSeconds) { $pfLim = [Math]::Min($pfSeconds, [Math]::Max(0.0, (Left))); if ($pfLim -gt 0) { Start-Sleep -Milliseconds ([int]($pfLim * 1000)) } }

# ======================================================================================================
# private environment
# ======================================================================================================
function Set-PrivEnv {
    foreach ($k in $EnvKeys) { [Environment]::SetEnvironmentVariable($k, $null, 'Process') }
    $env:HOME = $PrivHome
    $env:XDG_CONFIG_HOME = $PrivHome + '\.config'
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    $env:GIT_CONFIG_NOSYSTEM = '1'
    $env:GCM_INTERACTIVE = 'never'
    $env:GIT_TERMINAL_PROMPT = '0'
}
function Restore-Env { foreach ($k in $EnvKeys) { [Environment]::SetEnvironmentVariable($k, $SavedEnv[$k], 'Process') } }
function U([string]$p) { return ($p -replace '\\', '/') }

function G([string]$Dir, [string[]]$a) {
    $ErrorActionPreference = 'Continue'
    $out = & $GitExe -C $Dir @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " failed: " + (($out | ForEach-Object { "$_" }) -join ' ')) }
    return (($out | ForEach-Object { "$_" }) -join "`n")
}
function GQ([string]$Dir, [string[]]$a) { $ErrorActionPreference = 'Continue'; $o = & $GitExe -C $Dir @a 2>$null; return (($o | ForEach-Object { "$_" }) -join "`n").Trim() }
function GCode([string]$Dir, [string[]]$a) { $ErrorActionPreference = 'Continue'; $null = & $GitExe -C $Dir @a 2>&1; return $LASTEXITCODE }
function WriteF([string]$Path, [string]$Text) { [void][IO.Directory]::CreateDirectory((Split-Path $Path)); [IO.File]::WriteAllText($Path, $Text, $Enc) }
function Remove-Tree([string]$Path) { if (Test-Path -LiteralPath $Path) { & cmd.exe /c "rmdir /s /q `"$Path`"" | Out-Null } }

# ======================================================================================================
# fixtures
# ======================================================================================================
# a bare repository served as <srv>\x.git, a work clone whose origin is $Url, and 'other' that pushes
# upstream commits by file
function New-HttpFixture([string]$Name, [string]$Url) {
    $d = "$FxRoot\$Name"; Remove-Tree $d
    $fx = [pscustomobject]@{ Dir = $d; SrvRoot = "$d\srv"; Bare = "$d\srv\x.git"; Work = "$d\work"; Other = "$d\other" }
    [void](G $FxRoot @('init', '-q', '--bare', $fx.Bare))
    [void](G $FxRoot @('init', '-q', $fx.Work))
    WriteF "$($fx.Work)\a.txt" "a`n"
    [void](G $fx.Work @('add', '-A')); [void](G $fx.Work @('commit', '-q', '-m', 'one'))
    [void](G $fx.Work @('push', '-q', $fx.Bare, 'main'))
    [void](G $fx.Work @('remote', 'add', 'origin', $Url))
    [void](G $fx.Work @('update-ref', 'refs/remotes/origin/main', 'HEAD'))
    [void](G $fx.Work @('config', 'branch.main.remote', 'origin')); [void](G $fx.Work @('config', 'branch.main.merge', 'refs/heads/main'))
    [void](G $FxRoot @('clone', '-q', $fx.Bare, $fx.Other))
    return $fx
}
function New-Upstream($fx, [string]$Msg) {
    WriteF "$($fx.Other)\a.txt" ([Guid]::NewGuid().ToString() + "`n")
    [void](G $fx.Other @('commit', '-qam', $Msg)); [void](G $fx.Other @('push', '-q', 'origin', 'main'))
}
function Behind($fx) { return ((GQ $fx.Work @('rev-parse', 'refs/remotes/origin/main')) -ne (GQ $fx.Bare @('rev-parse', 'main'))) }
# a local repository with one commit and the given remotes (name -> url, set with git config)
function New-PlainRepo([string]$Name, [hashtable]$Remotes) {
    $d = "$FxRoot\$Name"; Remove-Tree $d
    [void](G $FxRoot @('init', '-q', $d))
    WriteF "$d\a.txt" "a`n"
    [void](G $d @('add', '-A')); [void](G $d @('commit', '-q', '-m', 'one'))
    foreach ($k in @($Remotes.Keys)) {
        [void](G $d @('config', "remote.$k.url", $Remotes[$k]))
        [void](G $d @('config', "remote.$k.fetch", "+refs/heads/*:refs/remotes/$k/*"))
    }
    return $d
}
# a blobless clone (G4 t1 / t5): branch 'other' local, its blobs missing; origin = the SSH server
function New-Partial([string]$Name, [string]$OriginUrl) {
    $d = "$FxRoot\$Name"; Remove-Tree $d
    $src = "$d\src"; $pc = "$d\pc"
    [void](G $FxRoot @('init', '-q', $src))
    [void](G $src @('config', 'uploadpack.allowFilter', 'true')); [void](G $src @('config', 'uploadpack.allowAnySHA1InWant', 'true'))
    WriteF "$src\a.txt" "one`n"; [void](G $src @('add', 'a.txt')); [void](G $src @('commit', '-qm', 'one'))
    [void](G $src @('checkout', '-qb', 'other')); WriteF "$src\b.txt" "two`n"; [void](G $src @('add', 'b.txt')); [void](G $src @('commit', '-qm', 'two'))
    [void](G $src @('checkout', '-q', 'main'))
    [void](G $FxRoot @('clone', '-q', '--no-local', '--filter=blob:none', ('file://' + (U $src)), $pc))
    [void](G $pc @('branch', 'other', 'origin/other'))
    [void](G $pc @('remote', 'set-url', 'origin', $OriginUrl))
    return [pscustomobject]@{ Dir = $d; Src = $src; Work = $pc }
}

# ======================================================================================================
# servers
# ======================================================================================================
function Port-Free([int]$Port, [string]$Addr = '127.0.0.1') {
    try { $l = New-Object Net.Sockets.TcpListener([Net.IPAddress]::Parse($Addr), $Port); $l.Start(); $l.Stop(); return $true } catch { return $false }
}
function Port-Open([int]$Port, [string]$Addr = '127.0.0.1') { try { $c = New-Object Net.Sockets.TcpClient($Addr, $Port); $c.Close(); return $true } catch { return $false } }
function Start-Aux([string]$File, [string[]]$ArgList) {
    $p = Start-Process -FilePath $File -ArgumentList $ArgList -PassThru -WindowStyle Hidden
    [void]$p.Handle; [void]$script:Aux.Add($p)
    return $p
}
function Stop-Aux($p) { if ($p) { if (-not $p.HasExited) { Kill-Tree $p.Id }; [void]$script:Aux.Remove($p) } }
# srv458.py; returns @{ Proc; Log; Port }
function Start-Srv([int]$Port, [string]$Mode, [hashtable]$o = @{}) {
    if (-not $Py) { throw 'NOTDRIVEN: no python.exe (the local servers are Python)' }
    $bind = if ($o.Bind) { $o.Bind } else { '127.0.0.1' }
    if (-not (Port-Free $Port $bind)) { throw "NOTDRIVEN: port $bind`:$Port is in use" }
    $log = "$FxRoot\srv_$Port.log"; Remove-Item -LiteralPath $log -Force -ErrorAction SilentlyContinue
    $a = @('-I', ('"{0}"' -f (Join-Path $PSScriptRoot 'srv458.py')), $Port, $Mode, '--log', ('"{0}"' -f $log), '--bind', $bind)
    if ($o.Root) { $a += @('--root', ('"{0}"' -f $o.Root)) }
    if ($Mode -eq 'git') { [IO.File]::WriteAllText($PwFile, $PwOk, $Enc); $a += @('--user', 'probeuser', '--pwfile', ('"{0}"' -f $PwFile)) }
    if ($o.Target) { $a += @('--target', $o.Target) }
    if ($o.Delay) { $a += @('--delay', $o.Delay) }
    $p = Start-Aux $Py $a
    if (-not (Wait-Until { Port-Open $Port $bind } 15)) { throw "the server on $bind`:$Port did not start" }
    return [pscustomobject]@{ Proc = $p; Log = $log; Port = $Port }
}
function Read-Shared([string]$File) {
    if (-not (Test-Path -LiteralPath $File)) { return '' }
    $fs = [IO.File]::Open($File, 'Open', 'Read', 'ReadWrite'); try { return (New-Object IO.StreamReader($fs)).ReadToEnd() } finally { $fs.Close() }
}
function SrvLines($s) { return @((Read-Shared $s.Log) -split "`r?`n" | Where-Object { $_ }) }
function SrvCount($s, [string]$Like) { return @(SrvLines $s | Where-Object { $_ -like $Like }).Count }

# the audit's logging SSH server (evidence\R5\sshsrv.py: refuses every sign-in, logs every attempt)
$script:Ssh = $null
function Start-Ssh {
    if (-not $Py) { throw 'NOTDRIVEN: no python.exe' }
    $ErrorActionPreference = 'Continue'; & $Py -c 'import paramiko' 2>$null | Out-Null; $code = $LASTEXITCODE; $ErrorActionPreference = 'Stop'
    if ($code -ne 0) { throw 'NOTDRIVEN: Python has no paramiko (evidence\R5\sshsrv.py needs it)' }
    if (-not (Port-Free $SshPort)) { throw "NOTDRIVEN: port $SshPort is in use" }
    $log = "$FxRoot\ssh.log"; Remove-Item -LiteralPath $log -Force -ErrorAction SilentlyContinue
    $p = Start-Aux $Py @(('"{0}"' -f (Join-Path $Evid 'R5\sshsrv.py')), $SshPort, ('"{0}"' -f $log), ('"{0}"' -f "$FxRoot\hostkey.pem"))
    if (-not (Wait-Until { Port-Open $SshPort } 30)) { throw 'the SSH server did not start' }
    $script:Ssh = [pscustomobject]@{ Proc = $p; Log = $log }
    Set-KnownHosts $true
    return $script:Ssh
}
function Set-KnownHosts([bool]$Known) {
    $kh = "$PrivHome\.ssh\known_hosts"
    [void][IO.Directory]::CreateDirectory("$PrivHome\.ssh")
    if (-not $Known) { [IO.File]::WriteAllText($kh, '', $Enc); return }
    if (-not (Test-Path -LiteralPath $KeyScan)) { [IO.File]::WriteAllText($kh, '', $Enc); Note 'ssh-keyscan not found: known_hosts left empty (a host key question may come first)'; return }
    $ErrorActionPreference = 'Continue'; $lines = & $KeyScan -t rsa -p $SshPort 127.0.0.1 2>$null; $ErrorActionPreference = 'Stop'
    [IO.File]::WriteAllText($kh, ((@($lines) -join "`n") + "`n"), $Enc)
}
function Stop-Ssh { if ($script:Ssh) { Stop-Aux $script:Ssh.Proc; $script:Ssh = $null } }
function SshEmpty { if (-not $script:Ssh) { return -1 }; return @((Read-Shared $script:Ssh.Log) -split "`r?`n" | Where-Object { $_ -like "*PASSWORD user='alice' password=''*" -or $_ -like "*KBD-INT responses=['']*" }).Count }
function SshConnects { if (-not $script:Ssh) { return -1 }; return @((Read-Shared $script:Ssh.Log) -split "`r?`n" | Where-Object { $_ -like '* connect *' }).Count }
function SshUrl([string]$User = 'alice') { return "ssh://$User@127.0.0.1:$SshPort/repo.git" }

function Start-HangPipe([string]$Name, [string]$AnswerFile = '') {
    $hpArgs = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', ('"{0}"' -f (Join-Path $PSScriptRoot 'hangpipe.ps1')), '-Name', $Name, '-Count', '16', '-Seconds', '600', '-Log', ('"{0}"' -f "$FxRoot\pipe_$Name.txt"))
    if ($AnswerFile) { $hpArgs += @('-AnswerFile', ('"{0}"' -f $AnswerFile)) }
    $p = Start-Aux 'powershell.exe' $hpArgs
    # (listed, never opened: opening would take one of its instances)
    if (-not (Wait-Until { @([IO.Directory]::GetFiles('\\.\pipe\') | Where-Object { $_ -ieq "\\.\pipe\$Name" }).Count -gt 0 } 15)) { throw "the pipe $Name did not start" }
    return $p
}
# sleep.exe processes started since $Since (the helper of G5-R7-1b; counted, never ended here)
function Sleepers([datetime]$Since) { return @(Get-CimInstance Win32_Process -Filter "Name='sleep.exe'" -ErrorAction SilentlyContinue | Where-Object { $_.CreationDate -gt $Since }).Count }

# ======================================================================================================
# processes
# ======================================================================================================
# native tools without PowerShell 5.1's NativeCommandError (stderr under 'Stop' would throw)
function Icacls { $ErrorActionPreference = 'Continue'; $null = & icacls.exe @args 2>&1 }
# a program this probe started (by its process object: a reused pid is never taken for it)
function Alive([int]$Id) { if ($script:Procs.ContainsKey($Id)) { return -not $script:Procs[$Id].HasExited }; return $false }
# the processes started by $Root (transitively); a child must be younger than its parent, so a
# reused parent pid does not adopt older processes
function Descendants([int]$Root) {
    $all = @(Get-CimInstance Win32_Process -ErrorAction SilentlyContinue | Select-Object ProcessId, ParentProcessId, Name, CreationDate)
    $born = @{}; foreach ($c in $all) { $born[[int]$c.ProcessId] = $c.CreationDate }
    $out = @(); $queue = @($Root)
    while ($queue.Count) {
        $p = $queue[0]; $queue = @($queue | Select-Object -Skip 1)
        foreach ($c in $all) {
            if ($c.ParentProcessId -ne $p -or $c.ProcessId -eq $p -or ($out | Where-Object { $_.ProcessId -eq $c.ProcessId })) { continue }
            if ($born.ContainsKey([int]$p) -and $c.CreationDate -lt $born[[int]$p]) { continue }
            $out += $c; $queue += $c.ProcessId
        }
    }
    return $out
}
# ends a process this probe started and its descendants (by pid)
function Kill-Tree([int]$Id) {
    $kids = @(Descendants $Id)
    Stop-Process -Id $Id -Force -ErrorAction SilentlyContinue
    foreach ($c in $kids) { Stop-Process -Id $c.ProcessId -Force -ErrorAction SilentlyContinue }
}

# ======================================================================================================
# the store (DPAPI, CurrentUser, the plug-in's entropy)
# ======================================================================================================
function Store-Protect([string]$Plain) { return [byte[]]($StoreHdr + [Security.Cryptography.ProtectedData]::Protect($Enc.GetBytes($Plain), $Entropy, 'CurrentUser')) }
function Store-Write([string]$File, [string]$Plain) { [void][IO.Directory]::CreateDirectory((Split-Path $File)); [IO.File]::WriteAllBytes($File, (Store-Protect $Plain)) }
function Store-WriteJunk([string]$File) { $junk = [byte[]](1..200 | ForEach-Object { Get-Random -Maximum 256 }); [void][IO.Directory]::CreateDirectory((Split-Path $File)); [IO.File]::WriteAllBytes($File, [byte[]]($StoreHdr + $junk)) }
function Store-Read([string]$File = $StoreFile) {
    if (-not (Test-Path -LiteralPath $File)) { return $null }
    $b = [IO.File]::ReadAllBytes($File)
    if ($b.Length -lt $StoreHdr.Length) { return 'BAD' }
    if ($b.Length -eq $StoreHdr.Length) { return 'BAD' }
    for ($i = 0; $i -lt $StoreHdr.Length; $i++) { if ($b[$i] -ne $StoreHdr[$i]) { return 'BAD' } }
    $body = New-Object byte[] ($b.Length - $StoreHdr.Length); [Array]::Copy($b, $StoreHdr.Length, $body, 0, $body.Length)
    try { $p = [Security.Cryptography.ProtectedData]::Unprotect($body, $Entropy, 'CurrentUser') } catch { return 'BAD' }
    return $Enc.GetString($p)
}
function Store-Records([string]$File = $StoreFile) {
    $t = Store-Read $File
    if ($null -eq $t -or $t -eq 'BAD') { return @() }
    $recs = @(); $cur = $null
    foreach ($l in ($t -split "`n")) {
        if ($l -eq '') { if ($cur) { $recs += $cur; $cur = $null }; continue }
        if ($l -like 'version=*' -and -not $cur) { continue }
        if (-not $cur) { $cur = @{ extra = @() } }
        $eq = $l.IndexOf('='); if ($eq -lt 0) { continue }
        $k = $l.Substring(0, $eq); $v = $l.Substring($eq + 1)
        if (@('protocol', 'host', 'path', 'username', 'secret', 'created', 'lastused', 'refused') -contains $k) { $cur[$k] = $v } else { $cur.extra += $l }
    }
    if ($cur) { $recs += $cur }
    return $recs
}
function SecretName([string]$s) { if ($s -eq $PwOk) { return 'PWOK' }; if ($s -eq $PwBad) { return 'PWBAD' }; if ($s -eq $PwNew) { return 'PWNEW' }; return 'other' }
function Store-Desc([string]$File = $StoreFile) {
    $t = Store-Read $File
    if ($null -eq $t) { return 'no file' }
    if ($t -eq 'BAD') { return 'unreadable' }
    $d = @(Store-Records $File | ForEach-Object { "{0}://{1}{2} {3} refused={4} secret={5} extra={6}" -f $_.protocol, $_.host, $(if ($_.path) { '/' + $_.path } else { '' }), $_.username, $_.refused, (SecretName $_.secret), ($_.extra -join '+') })
    return ("{0} record(s): {1}" -f $d.Count, ($d -join '; '))
}
function Rec([string]$Proto, [string]$HostName, [string]$User, [string]$Secret, [int]$Refused = 0, [string]$Path = '', [string[]]$Extra = @(), [double]$DaysAgo = 3) {
    $ft = [DateTime]::UtcNow.AddDays(-$DaysAgo).ToFileTimeUtc()
    $r = "`nprotocol=$Proto`nhost=$HostName`n"
    if ($Path) { $r += "path=$Path`n" }
    $r += "username=$User`nsecret=$Secret`ncreated=$($ft - 864000000000)`nlastused=$ft`nrefused=$Refused`n"
    foreach ($x in $Extra) { $r += "$x`n" }
    return $r
}
# the store folder of the run: emptied (every file is the probe's: the user's folder is set aside)
function Reset-Store {
    if (Test-Path -LiteralPath $StoreDir) { Icacls $StoreDir /reset /T /C /Q; Get-ChildItem -LiteralPath $StoreDir -Force | Remove-Item -Recurse -Force -ErrorAction SilentlyContinue }
    [void][IO.Directory]::CreateDirectory($StoreDir)
}
# credentials.dat.lock that this account cannot open (only SYSTEM: S5 of store458) - the owner may still reset it
function Deny-Lock {
    $f = $StoreFile + '.lock'
    [IO.File]::WriteAllText($f, '', $Enc)
    [void]$script:Locks.Add($f)
    Icacls $f /inheritance:r /grant:r '*S-1-5-18:F'
    $denied = $false
    try { $s = [IO.File]::Open($f, 'Open', 'ReadWrite', 'None'); $s.Close() } catch { $denied = $true }
    return $denied
}
function Free-Locks {
    foreach ($f in @($script:Locks)) {
        if (Test-Path -LiteralPath $f) { Icacls $f /reset /C /Q; Remove-Item -LiteralPath $f -Force -ErrorAction SilentlyContinue }
        [void]$script:Locks.Remove($f)
    }
}

# ======================================================================================================
# the program
# ======================================================================================================
function Find-Btn([IntPtr]$W, [string]$Like) { foreach ($c in [Drv098f]::Kids($W)) { if ([Drv098f]::Cls($c) -eq 'Button' -and ([Drv098f]::Txt($c) -replace '&', '') -like $Like) { return $c } }; return [IntPtr]::Zero }
function Kid-ById([IntPtr]$W, [int]$CtlId) { foreach ($c in [Drv098f]::Kids($W)) { if ([Drv098f]::GetDlgCtrlID($c) -eq $CtlId) { return $c } }; return [IntPtr]::Zero }
function Busy([IntPtr]$F) { return [Tc449]::Prop($F, 'TcGit.Busy') -ne 0 }
function Idle([IntPtr]$F, [double]$S = 30) { Start-Sleep -Milliseconds 300; [void](Wait-Until { -not [Drv098f]::IsWindow($F) -or -not (Busy $F) } $S); Start-Sleep -Milliseconds 400 }
function PwHwnd([IntPtr]$F) { return [IntPtr][Tc449]::Prop($F, 'TcGit.ProgressHwnd') }
function OneLine([string]$s) { if ($null -eq $s) { return '' }; return ($s -replace "`r?`n", ' ') }
function PwText([IntPtr]$W, [int]$CtlId) { $c = Kid $W $CtlId; if ($c -eq [IntPtr]::Zero) { return '' }; return (OneLine ([Drv098f]::GetText($c, 3000))) }
function Press([IntPtr]$W, [int]$B) { Post-Cmd $W $B; [void](Wait-Until { -not [Drv098f]::IsWindow($W) -or -not [Drv098f]::IsWindowVisible($W) } 5) }
function Edits([IntPtr]$W) { return @([Drv098f]::Kids($W) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) }) }
function AllText([IntPtr]$W) { return (OneLine ((@([Drv098f]::Kids($W) | ForEach-Object { [Drv098f]::Txt($_) }) -join ' | '))) }
# the window's texts and the rows of its list boxes
function AllTextL([IntPtr]$W) {
    $t = @(); foreach ($c in [Drv098f]::Kids($W)) { $t += [Drv098f]::Txt($c); if ([Drv098f]::Cls($c) -eq 'ListBox') { $t += @([Tc449]::ListItems($c)) } }
    return (OneLine ($t -join ' | '))
}
function Has-Remember([IntPtr]$W) { return (Find-Btn $W '*Remember it in*') -ne [IntPtr]::Zero }
function Check-Remember([IntPtr]$W) { $b = Find-Btn $W '*Remember it in*'; if ($b -ne [IntPtr]::Zero) { [void][Drv098f]::Send($b, 0x00F1, 1, 0, 5000) } }
function Fill-Question([IntPtr]$W, [string]$User, [string]$Pw) {
    $e = @(Edits $W)
    if ($e.Count -ge 2 -and $User) { [void][Drv098f]::SetText($e[0], $User, 5000) }
    if ($e.Count) { [void][Drv098f]::SetText($e[$e.Count - 1], $Pw, 5000) }
}
function Press-Yes([IntPtr]$W) { foreach ($id in @(6, 1)) { if ((Kid-ById $W $id) -ne [IntPtr]::Zero) { Press $W $id; return } } ; Press $W 1 }
function SignInWins([int]$Id) { return @(Get-Tops $Id | Where-Object { [Drv098f]::IsWindowVisible($_) -and (([Drv098f]::Txt($_) -like 'Sign In to*') -or ([Drv098f]::Txt($_) -eq 'Sign In') -or ([Drv098f]::Txt($_) -eq 'Unknown SSH Host') -or ([Drv098f]::Txt($_) -eq 'SSH Key Passphrase')) }) }
function Wait-SignIn([int]$Id, [double]$S = 20) { $script:SiW = [IntPtr]::Zero; [void](Wait-Until { $x = @(SignInWins $Id); if ($x.Count) { $script:SiW = $x[0]; return $true }; return $false } $S); if ($script:SiW -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 400 }; return $script:SiW }
# review round 6 (2): a sign-in question that names no server reads naturally - title 'Sign In' (not 'Sign In to
# The server'), lead 'The server asks:' (not 'The server The server asks:'); '' = good, else the reasons
function QWordingBad([string]$Title, [string]$Text) {
    $qwr = @()
    if ($Title -like '*to The server*') { $qwr += "title '$Title'" }
    if ($Text -like '*The server The server*') { $qwr += "the lead doubles 'The server'" }
    if ($Text -like '*for The server*' -or $Text -like '*of The server*' -or $Text -like '*Warning: The server*') { $qwr += "'The server' inside a sentence" }
    return ($qwr -join ', ')
}
function WinsLike([int]$Id, [string]$Like) { return @(Get-Tops $Id | Where-Object { [Drv098f]::IsWindowVisible($_) -and @($MainClass, $GitFrameClass) -notcontains [Drv098f]::Cls($_) -and ((AllText $_) -like $Like) }) }
# every question of the program for up to $S s (or until & $Until): each new one is described and & $On'ed
function Watch-Q([int]$wqId, [double]$wqSeconds, [scriptblock]$wqOn, [scriptblock]$wqUntil) {
    $wqSeen = @{}; $wqList = New-Object System.Collections.ArrayList
    $wqSw = [Diagnostics.Stopwatch]::StartNew()
    $wqLim = [Math]::Min($wqSeconds, [Math]::Max(0.0, (Left)))
    while ($wqSw.Elapsed.TotalSeconds -lt $wqLim) {
        foreach ($wqW in @(SignInWins $wqId)) {
            $wqK = $wqW.ToInt64(); if ($wqSeen.ContainsKey($wqK)) { continue }
            $wqSeen[$wqK] = 1; Start-Sleep -Milliseconds 400
            $wqD = [pscustomobject]@{ Hwnd = $wqW; Title = [Drv098f]::Txt($wqW); Text = (AllText $wqW); Remember = (Has-Remember $wqW); At = $wqSw.ElapsedMilliseconds }
            [void]$wqList.Add($wqD)
            if ($wqOn) { & $wqOn $wqD }
        }
        if ($wqUntil -and (& $wqUntil $wqList $wqSw)) { break }
        Start-Sleep -Milliseconds 100
    }
    return , $wqList
}
function QDesc($q) { return ("[{0}] {1}" -f $q.Title, $q.Text) }

function Set-GcOpt([hashtable]$Over) {
    $o = @{ RestoreTabs = 0; BackgroundFetch = 0; BackgroundFetchMinutes = 1; ConfirmHarmless = 0; CredentialMode = 0; QuickSync = 1; ShowProgressWindow = 1 }
    foreach ($k in @($Over.Keys)) { $o[$k] = $Over[$k] }
    $k = "$RegKey\Settings\Plugins Configuration\GITCLIENT\Options"
    & reg.exe add $k /f | Out-Null
    foreach ($n in $o.Keys) { & reg.exe add $k /v $n /t REG_DWORD /d $o[$n] /f | Out-Null }
    & cmd.exe /c "reg delete `"$RegKey\Settings\Plugins Configuration\GITCLIENT`" /v OpenTabs /f >nul 2>&1"
    # the Git found on PATH, never a "Git program" override of the saved configuration (a probe of 455 left
    # C:\tc455_probe\bin\git.exe there - a wrapper outside Git for Windows' folder: the plug-in then finds
    # no Git's own ssh (GcGitOwnSsh) and every run goes through the wrapper). Restored with the registry.
    & cmd.exe /c "reg delete `"$k`" /v GitPath /f >nul 2>&1"
}
# the program on $Dir with its Git window: @{ Id; Frame }
function Open-Program([string]$Dir, [hashtable]$Opt = @{}) {
    Set-GcOpt $Opt
    $script:StartDir = $Dir
    $id = Start-Tc $Dir
    Start-Sleep -Milliseconds 1200
    [void](Open-GitFromPanel $id (Get-LeftList $id))
    $frame = [IntPtr]::Zero
    $leaf = Split-Path $Dir -Leaf
    [void](Wait-Until {
            foreach ($h in @(Get-Tops $id)) { if ((Find-Btn $h 'Trust and Open') -ne [IntPtr]::Zero) { Press $h 100 } }
            $script:OpFrame = Get-GitFrame $id
            $script:OpFrame -ne [IntPtr]::Zero -and ([Drv098f]::Txt($script:OpFrame) -like ($leaf + ' *'))
        } 25 200)
    $frame = Get-GitFrame $id
    if ($frame -eq [IntPtr]::Zero) { throw ('no Git window; windows: ' + ((@(Get-Tops $id | ForEach-Object { WinDesc $_ })) -join ' || ')) }
    [void][Tc449]::ShowWindow($frame, 9); [Tc449]::Size($frame, 1280, 800)
    [void](Wait-Until { [Tc449]::Prop($frame, 'TcGit.HistoryRows') -gt 0 } 15)
    Idle $frame; Start-Sleep -Milliseconds 800
    return [pscustomobject]@{ Id = $id; Frame = $frame }
}
# closes the Git window and the program; a program that does not end is ended by pid (and said)
function Close-Program($p) {
    if (-not $p -or -not (Alive $p.Id)) { return 'not running' }
    foreach ($h in @(SignInWins $p.Id)) { Post-Cmd $h 2 }
    $f = Get-GitFrame $p.Id
    if ($f -ne [IntPtr]::Zero) {
        [void][Drv098f]::PostMessageW($f, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        [void](Wait-Until { foreach ($b in @(Get-Tops $p.Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' })) { Press $b 6 }; -not [Drv098f]::IsWindow($f) } 10)
    }
    [void][Drv098f]::PostMessageW((Get-Main $p.Id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not (Alive $p.Id) } 20)
    if (Alive $p.Id) { $d = ((@(Get-Tops $p.Id | ForEach-Object { WinDesc $_ })) -join ' || '); Kill-Tree $p.Id; return ('ended by the probe: ' + $d) }
    return 'ended'
}
function Failure-View([IntPtr]$Frame) {
    $pw = PwHwnd $Frame
    if ($pw -eq [IntPtr]::Zero) { return $null }
    $btn = Kid $pw $PwId.BtnSignIn
    return [pscustomobject]@{ Hwnd = $pw; Heading = (PwText $pw $PwId.Heading); Note = (PwText $pw $PwId.Note); SignIn = ($btn -ne [IntPtr]::Zero) }
}
function Close-Failure([IntPtr]$Frame) { $pw = PwHwnd $Frame; if ($pw -ne [IntPtr]::Zero -and (Kid $pw $PwId.BtnClose) -ne [IntPtr]::Zero) { Press $pw $PwId.BtnClose; Start-Sleep -Milliseconds 300 } }
function Fetch([IntPtr]$Frame) { Post-Cmd $Frame (Cid 'CM_FETCH') }
function Pull([int]$Id, [IntPtr]$Frame) {
    $known = Get-Tops $Id
    Post-Cmd $Frame (Cid 'CM_PULL')
    $w = Wait-NewWin $Id $known 3
    if ($w -ne [IntPtr]::Zero -and [Drv098f]::Txt($w) -eq 'Pull') { Press $w 1 }
}
# the command log: every entry's command line and output
function Read-LogAll([int]$Id, [IntPtr]$Frame) {
    $known = Get-Tops $Id
    Post-Cmd $Frame (Cid 'CM_COMMANDLOG')
    $lw = Wait-NewWin $Id $known 6
    if ($lw -eq [IntPtr]::Zero) { return [pscustomobject]@{ Count = -1; Text = '' } }
    Start-Sleep -Milliseconds 500
    $lb = [IntPtr]::Zero; foreach ($c in [Drv098f]::Kids($lw)) { if ([Drv098f]::Cls($c) -eq 'ListBox') { $lb = $c; break } }
    $items = @(); if ($lb -ne [IntPtr]::Zero) { $items = @([Tc449]::ListItems($lb) | ForEach-Object { $_ }) }
    $ed = @(Edits $lw | Where-Object { $_ -ne $lb })
    $text = ($items -join "`n")
    $lbId = [Drv098f]::GetDlgCtrlID($lb)
    for ($i = 0; $i -lt $items.Count; $i++) {
        [void][Drv098f]::Send($lb, 0x0186, $i, 0, 5000)
        [void][Drv098f]::Send($lw, 0x0111, ((1 -shl 16) -bor $lbId), $lb.ToInt64(), 5000)
        foreach ($e in $ed) { $text += "`n" + [Drv098f]::GetText($e, 3000) }
    }
    Press $lw 1
    return [pscustomobject]@{ Count = $items.Count; Text = $text }
}
function Open-SignInDialog([int]$Id, [IntPtr]$Frame, [double]$S = 15) {
    $known = Get-Tops $Id
    Post-Cmd $Frame (Cid 'CM_SIGNIN')
    $w = Wait-NewWin $Id $known $S
    if ($w -eq [IntPtr]::Zero) { return $null }
    Start-Sleep -Milliseconds 700
    return [pscustomobject]@{ Hwnd = $w; Details = (SiDetails $w) }
}
function SiDetails([IntPtr]$W) { $e = @(Edits $W); if ($e.Count) { return (OneLine ([Drv098f]::GetText($e[0], 3000))) }; return '' }
function Open-Options([int]$Id, [IntPtr]$Frame) {
    $known = Get-Tops $Id
    Post-Cmd $Frame (Cid 'CM_OPTIONS')
    $o = Wait-NewWin $Id $known 15
    if ($o -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 600 }
    return $o
}
function Show-PasswordsPage([IntPtr]$W) {
    $b = Kid-ById $W 110
    if ($b -eq [IntPtr]::Zero) { return $false }
    $tab = @([Drv098f]::Kids($W) | Where-Object { [Drv098f]::Cls($_) -eq 'SysTabControl32' })
    if (-not $tab.Count) { return [Drv098f]::IsWindowVisible($b) }
    for ($i = 0; $i -lt 8 -and -not [Drv098f]::IsWindowVisible($b); $i++) { [void][Drv098f]::Send($tab[0], 0x1330, $i, 0, 3000); Start-Sleep -Milliseconds 200 }
    return [Drv098f]::IsWindowVisible($b)
}
# the Passwords page's list (the list box under the store section): @{ Lb; Items }
function Page-List([IntPtr]$W, [string]$Like) {
    foreach ($c in [Drv098f]::Kids($W)) {
        if ([Drv098f]::Cls($c) -ne 'ListBox') { continue }
        $it = @([Tc449]::ListItems($c) | ForEach-Object { $_ })
        if (($it -join "`n") -like $Like) { return [pscustomobject]@{ Lb = $c; Items = $it } }
    }
    return $null
}
function Select-ListRow([IntPtr]$W, [IntPtr]$Lb, [int]$Row) {
    [void][Drv098f]::Send($Lb, 0x0186, $Row, 0, 5000)
    [void][Drv098f]::Send($W, 0x0111, ((1 -shl 16) -bor [Drv098f]::GetDlgCtrlID($Lb)), $Lb.ToInt64(), 5000)
}
# Options > Passwords > Edit of the first row like $Like: the edit form's window, or zero
function Open-EntryEdit([int]$Id, [IntPtr]$O, [string]$Like) {
    [void](Show-PasswordsPage $O)
    $l = Page-List $O $Like
    if (-not $l) { return [IntPtr]::Zero }
    $row = -1; for ($i = 0; $i -lt $l.Items.Count; $i++) { if ($l.Items[$i] -like $Like) { $row = $i; break } }
    Select-ListRow $O $l.Lb $row
    $known = Get-Tops $Id
    Post-Cmd $O 111
    $e = Wait-NewWin $Id $known 8
    if ($e -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 400 }
    return $e
}
function Select-Row([IntPtr]$Frame, [string]$ListName, [int]$K) {
    $l = Kid $Frame (Cid $ListName); if ($l -eq [IntPtr]::Zero) { return $false }
    SendKey $l 0x24; for ($i = 0; $i -lt $K; $i++) { SendKey $l 0x28 }
    Start-Sleep -Milliseconds 250; return $true
}
function Start-Clone([int]$Id, [IntPtr]$Frame, [string]$Url, [string]$Parent, [string]$Name) {
    $known = Get-Tops $Id
    Post-Cmd $Frame (Cid 'CM_CLONE')
    $w = Wait-NewWin $Id $known 8
    if ($w -eq [IntPtr]::Zero) { return 'no clone form' }
    Start-Sleep -Milliseconds 400
    $e = @(Edits $w)
    if ($e.Count -lt 3) { $d = WinDesc $w; Press $w 2; return ('clone form has {0} fields: {1}' -f $e.Count, $d) }
    [void][Drv098f]::SetText($e[0], $Url, 5000); Start-Sleep -Milliseconds 200
    [void][Drv098f]::SetText($e[1], $Parent, 5000)
    [void][Drv098f]::SetText($e[2], $Name, 5000)
    Press $w 1
    if ([Drv098f]::IsWindow($w) -and [Drv098f]::IsWindowVisible($w)) { $d = WinDesc $w; Press $w 2; return ('the clone form stayed: ' + $d) }
    return ''
}

# ======================================================================================================
# the rows
# ======================================================================================================

# ---- G1 ---------------------------------------------------------------------------------------------
function Row-G1-R3-1 {
    if (-not (Port-Free 80)) { Emit 'G1-R3-1' 'NOT DRIVEN' 'port 80 of 127.0.0.1 is in use: the row needs the default http port written explicitly'; return }
    $fx = New-HttpFixture 'r31' 'http://127.0.0.1:80/x.git'
    $s = Start-Srv 80 'git' @{ Root = $fx.SrvRoot }
    New-Upstream $fx 'r31a'
    $p = Open-Program $fx.Work @{ CredentialMode = 1 }
    Fetch $p.Frame
    $w = Wait-SignIn $p.Id 25
    $q = ''; $warn = $false; $rem = $false
    if ($w -ne [IntPtr]::Zero) { $q = AllText $w; $warn = $q -like $NotRemoteLike; $rem = Has-Remember $w; Fill-Question $w 'probeuser' $PwOk; Check-Remember $w; Press $w 1 }
    Idle $p.Frame 30
    $f1 = -not (Behind $fx); Close-Failure $p.Frame
    $store = Store-Desc
    New-Upstream $fx 'r31b'
    Fetch $p.Frame
    $w2 = Wait-SignIn $p.Id 8
    if ($w2 -ne [IntPtr]::Zero) { Press $w2 2 }
    Idle $p.Frame 30
    $f2 = -not (Behind $fx)
    $ok = $w -ne [IntPtr]::Zero -and -not $warn -and $store -like '*http://127.0.0.1:80 probeuser refused=0 secret=PWOK*' -and $w2 -eq [IntPtr]::Zero -and $f1 -and $f2
    Emit 'G1-R3-1' (V $ok) ("question: not-a-remote warning={0}, Remember box={1} ({2}); fetched={3}; store: {4}; next fetch asked={5}, fetched={6}; server: {7} denied, {8} ok" -f (B $warn), (B $rem), $q, (B $f1), $store, (B ($w2 -ne [IntPtr]::Zero)), (B $f2), (SrvCount $s '*-> 401'), (SrvCount $s '*auth=ok*'))
    [void](Close-Program $p)
}

function Row-G1-R3-2 {
    $d = New-PlainRepo 'r32' @{ origin = "https://User%40Corp.com@127.0.0.1:$PortNone/x.git" }
    $p = Open-Program $d @{ CredentialMode = 1 }
    $si = Open-SignInDialog $p.Id $p.Frame
    if (-not $si) { Emit 'G1-R3-2' 'FAIL' 'no Sign In dialog'; [void](Close-Program $p); return }
    $det1 = $si.Details
    $known = Get-Tops $p.Id
    Post-Cmd $si.Hwnd 101
    $e = Wait-NewWin $p.Id $known 8
    $formUser = ''
    if ($e -ne [IntPtr]::Zero) { $ed = @(Edits $e); if ($ed.Count) { $formUser = [Drv098f]::GetText($ed[0], 3000) }; if ($ed.Count -ge 2) { [void][Drv098f]::SetText($ed[$ed.Count - 1], $PwOk, 5000) }; Press $e 1 }
    Start-Sleep -Milliseconds 1500
    $store1 = Store-Desc
    $det2 = SiDetails $si.Hwnd
    $known = Get-Tops $p.Id
    Post-Cmd $si.Hwnd 102
    $c = Wait-NewWin $p.Id $known 8
    $cdesc = if ($c -ne [IntPtr]::Zero) { WinDesc $c } else { '<no confirmation>' }
    if ($c -ne [IntPtr]::Zero) { Press-Yes $c }
    Start-Sleep -Milliseconds 1500
    $store2 = Store-Desc
    Press $si.Hwnd 1
    $ok = ($det1 -like '*User@Corp.com*') -and ($det1 -notlike '*User%40Corp.com*') -and $formUser -eq 'User@Corp.com' -and $store1 -like "1 record(s): https://127.0.0.1:$PortNone User@Corp.com refused=0 secret=PWOK*" -and $store2 -like '0 record*'
    Emit 'G1-R3-2' (V $ok) ("details: {0}; Enter Password user field '{1}'; store after Enter: {2}; after Remove ({3}): {4}" -f $det1, $formUser, $store1, $cdesc, $store2)
    [void](Close-Program $p)
}

function Row-G1-R4-10 {
    $d = New-PlainRepo 'r410' @{ bad = 'https://example.com/a%0Ab.git' }
    $p = Open-Program $d @{ CredentialMode = 0 }
    $si = Open-SignInDialog $p.Id $p.Frame
    if (-not $si) { Emit 'G1-R4-10' 'FAIL' 'no Sign In dialog'; [void](Close-Program $p); return }
    $b1 = Kid-ById $si.Hwnd 101; $b2 = Kid-ById $si.Hwnd 102
    $en1 = $b1 -ne [IntPtr]::Zero -and [Drv098f]::IsWindowEnabled($b1); $en2 = $b2 -ne [IntPtr]::Zero -and [Drv098f]::IsWindowEnabled($b2)
    $items = ''; $lb = @([Drv098f]::Kids($si.Hwnd) | Where-Object { [Drv098f]::Cls($_) -eq 'ListBox' }); if ($lb.Count) { $items = (@([Tc449]::ListItems($lb[0])) -join ' / ') }
    Press $si.Hwnd 1
    $ok = $si.Details -like '*address contains a line break or another control character*' -and -not $en1 -and -not $en2
    Emit 'G1-R4-10' (V $ok) ("remotes listed: {0}; details: {1}; Enter enabled={2}, Remove enabled={3}" -f $items, $si.Details, (B $en1), (B $en2))
    [void](Close-Program $p)
}

function Row-G1-R5-5 {
    [void](Start-Ssh)
    Set-KnownHosts $false
    $d = New-PlainRepo 'r55' @{ origin = (SshUrl 'git') }
    $p = Open-Program $d @{ CredentialMode = 0 }
    Fetch $p.Frame
    $qs = Watch-Q $p.Id 25 { param($q) Post-Cmd $q.Hwnd 2 } { param($l, $sw) $l.Count -ge 1 }
    Idle $p.Frame 20
    Set-KnownHosts $true
    $hk = @($qs | Where-Object { $_.Title -eq 'Unknown SSH Host' })
    $ok = $hk.Count -ge 1 -and ($hk[0].Text -notlike $NotRemoteLike)
    Emit 'G1-R5-5' (V $ok) ("questions: {0}" -f ((@($qs | ForEach-Object { QDesc $_ })) -join ' || '))
    Close-Failure $p.Frame
    [void](Close-Program $p)
}

# ---- G4 ---------------------------------------------------------------------------------------------
function Row-G4-R8-2 {
    $ErrorActionPreference = 'Continue'; $null = & $GitExe lfs version 2>&1; $lfs = $LASTEXITCODE; $ErrorActionPreference = 'Stop'
    if ($lfs -ne 0) { Emit 'G4-R8-2' 'NOT DRIVEN' 'git lfs is not installed'; return }
    [void](Start-Ssh)
    $d = "$FxRoot\r82"; Remove-Tree $d
    $lsrc = "$d\lsrc"; $lc = "$d\lc"
    [void](G $FxRoot @('init', '-q', $lsrc))
    [void](G $lsrc @('lfs', 'track', '*.bin')); [void](G $lsrc @('add', '.gitattributes')); [void](G $lsrc @('commit', '-qm', 'attrs'))
    [void](G $FxRoot @('clone', '-q', ('file://' + (U $lsrc)), $lc))
    [void](G $lc @('config', 'lfs.url', (SshUrl)))
    foreach ($i in 1..3) { WriteF "$lsrc\p$i.txt" "plain $i`n" }
    $bytes = New-Object byte[] 2000; (New-Object Random).NextBytes($bytes); [IO.File]::WriteAllBytes("$lsrc\big.bin", $bytes)
    [void](G $lsrc @('add', '.')); [void](G $lsrc @('commit', '-qm', 'lfs'))
    $p = Open-Program $lc @{ CredentialMode = 0 }
    $e0 = SshEmpty
    $t0 = [Diagnostics.Stopwatch]::StartNew()
    Pull $p.Id $p.Frame
    $qs = Watch-Q $p.Id 90 { param($q) Post-Cmd $q.Hwnd 2 } { param($l, $sw) $l.Count -ge 1 -and -not (Busy $p.Frame) -and ($sw.ElapsedMilliseconds - $l[$l.Count - 1].At) -gt 4000 }
    # the job must have ended before index.lock is judged (a merge still smudging holds it legitimately)
    $ended = Wait-Until { -not (Busy $p.Frame) } 120 250
    $endMs = $t0.ElapsedMilliseconds
    Start-Sleep -Milliseconds 700
    $kids = @(Descendants $p.Id | ForEach-Object { $_.Name })
    $lock = Test-Path -LiteralPath "$lc\.git\index.lock"
    $lockInfo = if ($lock) { $li = Get-Item -LiteralPath "$lc\.git\index.lock" -Force; "made {0:HH:mm:ss.fff}, written {1:HH:mm:ss.fff}, {2} bytes" -f $li.CreationTime, $li.LastWriteTime, $li.Length } else { '-' }
    $fv = Failure-View $p.Frame
    $note = if ($fv) { $fv.Note } else { '-' }
    $head = if ($fv) { $fv.Heading } else { '-' }
    $cmds = @(Read-CommandLog $p.Id $p.Frame | ForEach-Object { $_ } | Where-Object { $_ -match 'git (merge|fetch|pull|lfs|rebase)( |$)' })
    $mergeOut = ''
    try { $all = @(((Read-LogAll $p.Id $p.Frame).Text -split "`r?`n") | Where-Object { $_.Trim() }); $mi = -1; for ($i = 0; $i -lt $all.Count; $i++) { if ($all[$i] -match 'git merge') { $mi = $i } }; if ($mi -ge 0) { $mergeOut = ($all[$mi..([Math]::Min($all.Count - 1, $mi + 8))] -join ' / ') } } catch { $mergeOut = "<$($_.Exception.Message)>" }
    Close-Failure $p.Frame
    [void](Close-Program $p)
    $lockAfterClose = Test-Path -LiteralPath "$lc\.git\index.lock"
    $ErrorActionPreference = 'Continue'; $st = @(& $GitExe -C $lc status --porcelain 2>&1 | ForEach-Object { "$_" }); $stCode = $LASTEXITCODE; $ErrorActionPreference = 'Stop'
    # (a "switch -c" with no start point never touches the index - Git's fast path - so it worked even with
    # the lock left, measured; "reset -q" writes the index and needs the lock)
    $ErrorActionPreference = 'Continue'; $rsOut = @(& $GitExe -C $lc reset -q 2>&1 | ForEach-Object { "$_" }); $rsCode = $LASTEXITCODE
    $swOut = @(& $GitExe -C $lc switch -c next458 2>&1 | ForEach-Object { "$_" }); $sw = $LASTEXITCODE; $ErrorActionPreference = 'Stop'
    if ($rsCode -ne 0) { $sw = $rsCode; $swOut = @("reset -q exit $rsCode") + $rsOut + $swOut }
    $lockAfterSwitch = Test-Path -LiteralPath "$lc\.git\index.lock"
    $lockInfo += " (plain Git's merge whose LFS smudge fails ends with exit 128 and removes its lock - measured outside the program; exit 1 is the code GcRefuse's TerminateJobObject(job, 1) gives)"
    $lockInfo += "; git status: exit $stCode, " + (($st | Select-Object -First 6) -join ' | ') + "; switch said: " + ($swOut -join ' | ') + "; index.lock after the switch=" + (B $lockAfterSwitch) + "; HEAD " + (GQ $lc @('log', '--oneline', '-1')) + "; big.bin " + $(if (Test-Path -LiteralPath "$lc\big.bin") { "{0} bytes" -f (Get-Item -LiteralPath "$lc\big.bin").Length } else { 'missing' }) + "; the merge in the Git window's log: " + $mergeOut
    $empty = (SshEmpty) - $e0
    $ok = $qs.Count -eq 1 -and $ended -and -not $lock -and $sw -eq 0 -and $empty -eq 0
    Emit 'G4-R8-2' (V $ok) ("questions {0} ({1}); the pull's job ended={2} at {3} ms; processes of the program then: {4}; index.lock left={5} (after the program closed={6}); next switch exit {7}; empty passwords at the server {8}, connections {9}; heading '{10}', note '{11}'; index.lock: {13}; command log: {12}" -f $qs.Count, ((@($qs | ForEach-Object { QDesc $_ })) -join ' || '), (B $ended), $endMs, ($kids -join ','), (B $lock), (B $lockAfterClose), $sw, $empty, (SshConnects), $head, $note, ($cmds -join ' / '), $lockInfo)
}

function Row-G4-R5-1 {
    [void](Start-Ssh)
    $pc = New-Partial 'r51' (SshUrl)
    $p = Open-Program $pc.Work @{ CredentialMode = 0 }
    $e0 = SshEmpty
    $known = Get-Tops $p.Id
    Post-Cmd $p.Frame (Cid 'CM_CHECKOUT')
    $f = Wait-NewWin $p.Id $known 8
    if ($f -eq [IntPtr]::Zero) { Emit 'G4-R5-1' 'FAIL' 'no Check Out form'; [void](Close-Program $p); return }
    $cb = @([Drv098f]::Kids($f) | Where-Object { [Drv098f]::Cls($_) -eq 'ComboBox' })
    if ($cb.Count) { [void][Drv098f]::SetText($cb[0], 'other', 5000) }
    Press $f 1
    $qs = Watch-Q $p.Id 60 { param($q) Post-Cmd $q.Hwnd 2 } { param($l, $sw) $l.Count -ge 1 -and -not (Busy $p.Frame) -and ($sw.ElapsedMilliseconds - $l[$l.Count - 1].At) -gt 4000 }
    Idle $p.Frame 30
    $lock = Test-Path -LiteralPath "$($pc.Work)\.git\index.lock"
    $empty = (SshEmpty) - $e0
    $warned = @($qs | Where-Object { $_.Text -like $NotRemoteLike }).Count
    Close-Failure $p.Frame
    [void](Close-Program $p)
    $ok = $qs.Count -eq 1 -and $warned -eq 0 -and $empty -eq 0 -and -not $lock
    Emit 'G4-R5-1' (V $ok) ("questions {0} ({1}); with the not-a-remote warning {2}; empty passwords {3}; index.lock left={4}" -f $qs.Count, ((@($qs | ForEach-Object { QDesc $_ })) -join ' || '), $warned, $empty, (B $lock))
}

function Row-G4-R5-2 {
    [void](Start-Ssh)
    $pc = New-Partial 'r52' (SshUrl)
    [void](G $pc.Work @('config', 'core.sshCommand', 'ssh'))
    $c0 = SshConnects; $e0 = SshEmpty
    $p = Open-Program $pc.Work @{ CredentialMode = 0; BackgroundFetch = 1; BackgroundFetchMinutes = 1 }
    $script:BgAsked = 0
    $got = Wait-Until { if (@(SignInWins $p.Id).Count) { $script:BgAsked++ }; (SshConnects) -gt $c0 } 150 500
    $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt 10) { if (@(SignInWins $p.Id).Count) { $script:BgAsked++ }; Start-Sleep -Milliseconds 300 }
    $shot = Snap $p.Frame 'g4_r5_2_band'
    $log = Read-LogAll $p.Id $p.Frame
    $bg = $log.Text -match 'fetch --all --quiet'
    $empty = (SshEmpty) - $e0
    [void](Close-Program $p)
    $ok = $got -and $empty -eq 0 -and $script:BgAsked -eq 0
    Emit 'G4-R5-2' (V $ok) ("a background fetch reached the server={0} ({1} connection(s)); empty passwords {2}; questions shown {3}; the background fetch in the command log={4}; band: {5} (the band's note is read on the shot)" -f (B $got), ((SshConnects) - $c0), $empty, $script:BgAsked, (B $bg), $shot)
}

function Row-G4-R5-5 {
    [void](Start-Ssh)
    $pc = New-Partial 'r55a' 'g4alias:repo.git'
    # (a Match exec line that never matches logs every ssh that reads this file - the fetch's ssh and the
    # plug-in's "ssh -G" alike - with its command line: whether the plug-in asked ssh about the alias)
    $mlog = "$FxRoot\r55a_sshcfg.log"; Remove-Item -LiteralPath $mlog -Force -ErrorAction SilentlyContinue
    # (absolute /usr/bin/cat: the plug-in's "ssh -G" runs with the program's PATH, which need not name
    # Git's usr\bin)
    WriteF "$PrivHome\.ssh\config" (("Match exec `"/usr/bin/cat /proc/`$PPID/cmdline >> '{1}'; echo ' HOME='`$HOME >> '{1}'; exit 1`"`nHost g4alias`n`tHostName 127.0.0.1`n`tPort {0}`n`tUser alice`n") -f $SshPort, (U $mlog))
    $gssh = ''; $tcHome = ''; $cmds = @(); $qs = @()
    try {
        # what Git's own ssh says for the alias in this environment (the plug-in asks the same, 2 s limit)
        $sshExe = Join-Path $GitRoot 'usr\bin\ssh.exe'
        $gsw = [Diagnostics.Stopwatch]::StartNew()
        $ErrorActionPreference = 'Continue'; $g = @(& $sshExe -G -- g4alias 2>&1 | ForEach-Object { "$_" }); $gcode = $LASTEXITCODE; $ErrorActionPreference = 'Stop'
        $gssh = "ssh -G g4alias: exit $gcode in $($gsw.ElapsedMilliseconds) ms, " + ((@($g | Where-Object { $_ -match '^(hostname|port|user) ' })) -join ', ') + "; it logged: " + (((Read-Shared $mlog) -replace "`0", ' ').Trim())
        Remove-Item -LiteralPath $mlog -Force -ErrorAction SilentlyContinue # (from here on: the program's ssh processes only)
        $p = Open-Program $pc.Work @{ CredentialMode = 0 }
        # the git.exe the plug-in finds first on the program's PATH (GcDetectGit) and the ssh.exe GcGitOwnSsh derives from it
        $tcPath = [Win458]::EnvVar($p.Id, 'PATH')
        $tcGit = ''; foreach ($dd in ($tcPath -split ';')) { $dd = $dd.Trim(' ', '"').TrimEnd('\'); if ($dd -match '^[A-Za-z]:\\' -and (Test-Path -LiteralPath "$dd\git.exe")) { $tcGit = "$dd\git.exe"; break } }
        $tcSsh = ''; $up = $tcGit; for ($i = 0; $i -lt 3 -and $up; $i++) { $up = Split-Path $up; if ($up -and (Test-Path -LiteralPath "$up\usr\bin\ssh.exe")) { $tcSsh = "$up\usr\bin\ssh.exe"; break } }
        $tcHome = "the program's HOME '{0}', GIT_SSH '{1}', GIT_SSH_COMMAND '{2}', first git.exe on its PATH '{3}' -> Git's own ssh '{4}'" -f [Win458]::EnvVar($p.Id, 'HOME'), [Win458]::EnvVar($p.Id, 'GIT_SSH'), [Win458]::EnvVar($p.Id, 'GIT_SSH_COMMAND'), $tcGit, $tcSsh
        Fetch $p.Frame
        $qs = Watch-Q $p.Id 30 { param($q) Post-Cmd $q.Hwnd 2 } { param($l, $sw) $l.Count -ge 1 }
        Idle $p.Frame 20
        $cmds = @(Read-CommandLog $p.Id $p.Frame | ForEach-Object { $_ } | Where-Object { $_ -match 'fetch|remote|config' } | Select-Object -Last 8)
        Close-Failure $p.Frame
        [void](Close-Program $p)
    }
    finally { Remove-Item -LiteralPath "$PrivHome\.ssh\config" -Force -ErrorAction SilentlyContinue }
    $readers = @(((Read-Shared $mlog) -replace "`0", ' ') -split "`r?`n" | Where-Object { $_.Trim() } | ForEach-Object { $_.Trim() })
    $ok = $qs.Count -ge 1 -and ($qs[0].Text -notlike $NotRemoteLike) -and ($qs[0].Title -like 'Sign In to*')
    Emit 'G4-R5-5' (V $ok) ("questions: {0}; {1}; origin {2}; core.sshCommand '{3}'; {6}; the program's ssh processes that read ~/.ssh/config: {5}; command log: {4}" -f ((@($qs | ForEach-Object { QDesc $_ })) -join ' || '), $gssh, (GQ $pc.Work @('remote', 'get-url', 'origin')), (GQ $pc.Work @('config', 'core.sshCommand')), ($cmds -join ' / '), ($readers -join ' || '), $tcHome)
}

function Row-G4-R5-6 {
    $d = "$FxRoot\r56"; Remove-Tree $d
    [void](G $FxRoot @('init', '-q', $d))
    WriteF "$d\a.txt" "base`n"; [void](G $d @('add', '-A')); [void](G $d @('commit', '-qm', 'base'))
    [void](G $d @('switch', '-q', '-c', 'theirs')); WriteF "$d\a.txt" "theirs`n"; [void](G $d @('commit', '-qam', 'theirs'))
    [void](G $d @('switch', '-q', 'main')); WriteF "$d\a.txt" "mine`n"; [void](G $d @('commit', '-qam', 'mine'))
    $ErrorActionPreference = 'Continue'; $null = & $GitExe -C $d merge theirs 2>&1; $ErrorActionPreference = 'Stop'
    $envFile = "$FxRoot\r56_env.txt"; Remove-Item -LiteralPath $envFile -Force -ErrorAction SilentlyContinue
    [void](G $d @('config', 'merge.tool', 'probe458'))
    [void](G $d @('config', 'mergetool.probe458.cmd', ("env > '{0}'; cp `"`$REMOTE`" `"`$MERGED`"" -f (U $envFile))))
    [void](G $d @('config', 'mergetool.probe458.trustExitCode', 'true'))
    $p = Open-Program $d @{ CredentialMode = 0 }
    Post-Cmd $p.Frame (Cid 'CM_FILESTATUS'); Start-Sleep -Milliseconds 800
    [void](Select-Row $p.Frame 'IDW_UNSTAGED' 0)
    $known = Get-Tops $p.Id
    Post-Cmd $p.Frame (Cid 'CM_MERGETOOL')
    $ran = Wait-Until { Test-Path -LiteralPath $envFile } 25
    $other = @(Get-Tops $p.Id | Where-Object { $known -notcontains $_ } | ForEach-Object { WinDesc $_ })
    Idle $p.Frame 20
    [void](Close-Program $p)
    if (-not $ran) { Emit 'G4-R5-6' 'FAIL' ("the merge tool did not run (no environment file); new windows: {0}" -f ($other -join ' || ')); return }
    Start-Sleep -Milliseconds 500
    $lines = @([IO.File]::ReadAllLines($envFile))
    $forced = @($lines | Where-Object { $_ -eq 'SSH_ASKPASS_REQUIRE=force' -or $_ -eq 'LC_ALL=C' -or $_ -eq 'LANGUAGE=C' })
    $askpass = @($lines | Where-Object { $_ -like 'SSH_ASKPASS=*' -or $_ -like 'TC_GITCLIENT_ASKPASS=*' } | ForEach-Object { ($_ -split '=')[0] })
    Emit 'G4-R5-6' (V ($forced.Count -eq 0)) ("the tool's environment ({0} variables): forced values {1}; askpass variables present: {2}" -f $lines.Count, $(if ($forced.Count) { $forced -join ', ' } else { 'none' }), $(if ($askpass.Count) { $askpass -join ', ' } else { 'none' }))
}

function Row-G4-https-bg {
    $d = New-PlainRepo 'rhbg' @{ origin = "http://127.0.0.1:$Port401/x.git" }
    $s = Start-Srv $Port401 '401'
    $p = Open-Program $d @{ CredentialMode = 0; BackgroundFetch = 1; BackgroundFetchMinutes = 1 }
    $script:BgAsked = 0
    $got = Wait-Until { if (@(SignInWins $p.Id).Count) { $script:BgAsked++ }; (SrvLines $s).Count -gt 0 } 150 500
    $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt 8) { if (@(SignInWins $p.Id).Count) { $script:BgAsked++ }; Start-Sleep -Milliseconds 300 }
    $shot = Snap $p.Frame 'g4_https_bg_band'
    $log = Read-LogAll $p.Id $p.Frame
    $msg = $log.Text -like ("*could not read Username for 'http://127.0.0.1:{0}*" -f $Port401)
    [void](Close-Program $p)
    $ok = $got -and $msg -and $script:BgAsked -eq 0
    Emit 'G4-https-bg' (V $ok) ("background fetch reached the server={0} ({1} request(s)); Git's 'could not read Username for ...' in the command log={2}; questions shown {3}; band: {4} (the note naming the server is read on the shot)" -f (B $got), (SrvLines $s).Count, (B $msg), $script:BgAsked, $shot)
}

# ---- G2 ---------------------------------------------------------------------------------------------
function Row-G2-R5-4 {
    $fx = New-HttpFixture 'r54' (SshUrl)
    New-Upstream $fx 'r54'
    $mk = "$FxRoot\r54_mark"; Remove-Tree $mk; [void][IO.Directory]::CreateDirectory($mk)
    $script_ = "$FxRoot\r54_fido.sh"
    $sh = "#!/bin/sh`n" +
    "d='$(U $mk)'`n" +
    "if [ -z `"`$SSH_ASKPASS`" ]; then echo none > `"`$d/noaskpass`"; fi`n" +
    "`"`$SSH_ASKPASS`" 'Confirm user presence for key ED25519-SK SHA256:probe' </dev/null >/dev/null 2>&1 &`n" +
    "ap=`$!`n" +
    "wp=`$(cat /proc/`$ap/winpid 2>/dev/null)`n" +
    "echo `"`$wp`" > `"`$d/asked`"`n" +
    "sleep 3`n" +
    "kill -9 `$ap 2>/dev/null`n" +
    "if [ -n `"`$wp`" ]; then taskkill //F //PID `$wp >/dev/null 2>&1; fi`n" +
    "echo killed > `"`$d/killed`"`n" +
    "sleep 2`n" +
    "echo exec > `"`$d/exec`"`n" +
    "exec git upload-pack '$(U $fx.Bare)'`n"
    [IO.File]::WriteAllText($script_, $sh, $Enc)
    [void](G $fx.Work @('config', 'core.sshCommand', ("sh '{0}'" -f (U $script_))))
    [void](G $fx.Work @('config', 'ssh.variant', 'ssh'))
    $p = Open-Program $fx.Work @{ CredentialMode = 0 }
    Fetch $p.Frame
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $tQ = -1; $tKill = -1; $tGone = -1; $tExec = -1; $qw = [IntPtr]::Zero; $qText = ''; $qTitle = ''
    while ($sw.Elapsed.TotalSeconds -lt 40 -and (Left) -gt 0) {
        $ms = $sw.ElapsedMilliseconds
        if ($qw -eq [IntPtr]::Zero) { $x = @(SignInWins $p.Id); if ($x.Count) { $qw = $x[0]; $tQ = $ms; $qText = AllText $qw; $qTitle = [Drv098f]::Txt($qw) } }
        elseif ($tGone -lt 0 -and -not ([Drv098f]::IsWindow($qw) -and [Drv098f]::IsWindowVisible($qw))) { $tGone = $ms }
        if ($tKill -lt 0 -and (Test-Path -LiteralPath "$mk\killed")) { $tKill = $ms }
        if ($tExec -lt 0 -and (Test-Path -LiteralPath "$mk\exec")) { $tExec = $ms }
        if ($tExec -ge 0 -and $tGone -ge 0 -and -not (Busy $p.Frame)) { break }
        Start-Sleep -Milliseconds 40
    }
    Idle $p.Frame 20
    $fetched = -not (Behind $fx)
    $fv = Failure-View $p.Frame
    $failed = $fv -and ($fv.Heading -like '*fail*')
    $noAsk = Test-Path -LiteralPath "$mk\noaskpass"
    if ($qw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($qw)) { Post-Cmd $qw 2 }
    Close-Failure $p.Frame
    [void](Close-Program $p)
    $lag = if ($tGone -ge 0 -and $tKill -ge 0) { $tGone - $tKill } else { -1 }
    # review round 6 (2): the notice names no server - 'Sign In' / 'The server asks:'
    $wBad = QWordingBad $qTitle $qText
    $wOk = $wBad -eq '' -and $qTitle -eq 'Sign In' -and $qText -like '*The server asks:*'
    $ok = -not $noAsk -and $tQ -ge 0 -and $tKill -ge 0 -and $tGone -ge 0 -and $lag -ge -100 -and $lag -le 1000 -and ($tExec -lt 0 -or $tGone -le $tExec) -and $fetched -and -not $failed -and $wOk
    Emit 'G2-R5-4' (V $ok) ("SSH_ASKPASS given to the user's ssh command={0}; question at {1} ms ([{9}]{2}); wording natural={10}{11}; askpass ended at {3} ms; the question closed at {4} ms (lag {5} ms); the ssh command went on at {6} ms; fetched={7}; failure view={8}" -f (B (-not $noAsk)), $tQ, $qText, $tKill, $tGone, $lag, $tExec, (B $fetched), $(if ($fv) { $fv.Heading } else { 'none' }), $qTitle, (B $wOk), $(if ($wBad) { " ($wBad)" } else { '' }))
}

function Row-G2-R1-2 { Emit 'G2-R1-2' 'NOT DRIVEN' 'NEEDS PERSON: Tandem Commander started as administrator (the probe cannot elevate); then r1.exe squat / stall from a normal shell (evidence\R1\r1.cpp) - expected: extra instance REFUSED, error 5' }

function Row-G2-R7-3 {
    if ((Split-Path (Split-Path $Exe) -Leaf) -notlike '*Debug*') { Emit 'G2-R7-3' 'NOT DRIVEN' ("needs a Debug build (the unload line is _DEBUG only); -Exe is in '{0}'" -f (Split-Path (Split-Path $Exe) -Leaf)); return }
    $e = [Dbg458]::Start()
    if ($e) { Emit 'G2-R7-3' 'NOT DRIVEN' ("debug output not capturable: {0}" -f $e); return }
    try {
        $tag = 'tc458 dbwin self-test ' + [Guid]::NewGuid().ToString('N')
        [Win458]::OutputDebugStringW($tag)
        if (-not (Wait-Until { @([Dbg458]::Read() | Where-Object { $_ -like "*$tag*" }).Count -gt 0 } 3)) { Emit 'G2-R7-3' 'NOT DRIVEN' 'the DBWIN capture saw not even its own test line (another debugger or DebugView holds DBWIN?)'; return }
        $fx = New-HttpFixture 'r73' "http://probeuser@127.0.0.1:$PortAuth/x.git"
        $s = Start-Srv $PortAuth 'git' @{ Root = $fx.SrvRoot }
        # one program: the Git window's menu open (SC_KEYMENU), a fetch posted into the menu's loop, its
        # question queued (rule 143: never shown inside the menu)
        $setup = {
            param([string]$Msg)
            New-Upstream $fx $Msg
            $pp = Open-Program $fx.Work @{ CredentialMode = 0 }
            $n0 = SrvCount $s '*-> 401'
            [void][Drv098f]::PostMessageW($pp.Frame, 0x0112, [IntPtr]0xF100, [IntPtr]0)
            $m = Wait-Until { (([Win458]::MenuFlags($pp.Frame)) -band 0x14) -ne 0 } 4
            Fetch $pp.Frame
            $a = Wait-Until { (SrvCount $s '*-> 401') -gt $n0 } 10
            Start-Sleep -Milliseconds 2500
            return [pscustomobject]@{ P = $pp; InMenu = $m; Asked = $a; Shown = @(SignInWins $pp.Id).Count; StillMenu = ((([Win458]::MenuFlags($pp.Frame)) -band 0x14) -ne 0); Progress = (PwHwnd $pp.Frame) }
        }
        # (the boxes a close brings - never the run's progress window, never the question)
        $isBox = { param($h, $prog) [Drv098f]::Cls($h) -eq '#32770' -and $h -ne $prog -and [Drv098f]::IsWindowVisible($h) -and ([Drv098f]::Txt($h) -notlike 'Sign In to*') }
        $unload = {
            param([int]$Id)
            $lines = @([Dbg458]::Read() | Where-Object { $_ -like "$Id|*" })
            # (the Debug heap's leak report - heap.cpp, "Detected memory leaks!" - is dumped as debug lines)
            $leak = @($lines | ForEach-Object { ($_ -split '\|', 2)[1] } | Where-Object { $_ -match 'block at|bytes long|leak|Data:|\.cpp\(|Total allocations|Largest number' } | Select-Object -First 40)
            return [pscustomobject]@{ All = $lines.Count; Alive = @($lines | Where-Object { $_ -like '*sign-in requests still alive at unload*' }).Count; Leak = ($leak -join ' / ') }
        }

        # part A - the taskbar's close while the menu is open. A posted SC_CLOSE inside the menu's loop is
        # dropped by the system (measured: no WM_CLOSE, nothing after the menu ended), so the close is
        # WM_CLOSE itself; 458 R7-4: a running operation makes the close ask (IDS_Q_CLOSEBUSY) and wait -
        # answered Yes; the menu ends, the question shows and is cancelled, the window closes after the
        # fetch; then the program exits (the plug-in unloads)
        $a = & $setup 'r73a'
        $pidA = $a.P.Id
        [void][Drv098f]::PostMessageW($a.P.Frame, 0x0112, [IntPtr]0xF060, [IntPtr]0)
        Start-Sleep -Milliseconds 1500
        $scBoxes = @(Get-Tops $pidA | Where-Object { & $isBox $_ $a.Progress }).Count
        [void][Drv098f]::PostMessageW($a.P.Frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        Start-Sleep -Milliseconds 1500
        $boxesA = @()
        foreach ($b in @(Get-Tops $pidA | Where-Object { & $isBox $_ $a.Progress })) { $boxesA += (WinDesc $b); Press $b 6 }
        $menuA = (([Win458]::MenuFlags($a.P.Frame)) -band 0x14) -ne 0
        [void][Drv098f]::Send($a.P.Frame, 0x001F, 0, 0, 3000)
        $script:R73Box = @(); $script:R73Q = 0
        $closedA = Wait-Until { foreach ($b in @(Get-Tops $pidA | Where-Object { & $isBox $_ $a.Progress })) { $script:R73Box += (WinDesc $b); Press $b 6 }; foreach ($q in @(SignInWins $pidA)) { $script:R73Q++; Post-Cmd $q 2 }; -not [Drv098f]::IsWindow($a.P.Frame) } 25
        $stateA = if ($closedA) { 'closed' } else { "busy={0}; windows: {1}" -f (B (Busy $a.P.Frame)), ((@(Get-Tops $pidA | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ })) -join ' || ') }
        [void][Drv098f]::PostMessageW((Get-Main $pidA), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        # (the Debug heap's "Detected memory leaks!" box at the exit is answered OK and counted)
        $script:HeapBox = @{}
        $heapOk = { param([int]$Id) foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Txt($_) -eq 'Heap Message' })) { $script:HeapBox[$Id] = 1; Post-Cmd $h 1; Post-Cmd $h 2 } }
        $endedA = Wait-Until { & $heapOk $pidA; -not (Alive $pidA) } 30
        if (-not $endedA) { $stateA += '; at exit: ' + ((@(Get-Tops $pidA | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ })) -join ' || '); Kill-Tree $pidA }
        Start-Sleep -Milliseconds 500
        $uA = & $unload $pidA

        # part B - the program exits while the menu is open and the question is queued: the plug-in
        # refuses the unload inside a menu (rule 143) and the program offers to force it - Yes; the
        # forced close (WM_GC_CLOSEALL, ClosingAll) answers the queued question "no" and the window goes
        $b_ = & $setup 'r73b'
        $pidB = $b_.P.Id
        [void][Drv098f]::PostMessageW((Get-Main $pidB), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        $script:R73BoxB = @()
        $endedB = Wait-Until { & $heapOk $pidB; foreach ($b in @(Get-Tops $pidB | Where-Object { (& $isBox $_ $b_.Progress) -and [Drv098f]::Txt($_) -ne 'Heap Message' })) { $script:R73BoxB += (WinDesc $b); Press $b 6 }; -not (Alive $pidB) } 40
        $stateB = if ($endedB) { 'ended' } else { 'windows: ' + ((@(Get-Tops $pidB | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ })) -join ' || ') }
        if (-not $endedB) { Kill-Tree $pidB }
        Start-Sleep -Milliseconds 500
        $uB = & $unload $pidB
        # (the capture's control at the end: the program writes no debug line of its own once nothing leaks -
        # review round 3, E -, so "lines of the program > 0" is no control; a second test line written after
        # both exits must be read, as the first was before them: the capture ran through both unloads)
        $tag2 = 'tc458 dbwin end-test ' + [Guid]::NewGuid().ToString('N')
        [Win458]::OutputDebugStringW($tag2)
        $capEnd = Wait-Until { @([Dbg458]::Read() | Where-Object { $_ -like "*$tag2*" }).Count -gt 0 } 3

        $made = $a.InMenu -and $a.Asked -and $a.Shown -eq 0 -and $b_.InMenu -and $b_.Asked -and $b_.Shown -eq 0
        $ok = $made -and $closedA -and $endedA -and $endedB -and $uA.Alive -eq 0 -and $uB.Alive -eq 0 -and $capEnd
        $verdict = V $ok
        if (-not ($a.InMenu -and $b_.InMenu) -and $uA.Alive -eq 0 -and $uB.Alive -eq 0) { $verdict = 'NOT DRIVEN' } # (the menu's loop never ran: the row's condition was not made)
        Emit 'G2-R7-3' $verdict (("A (taskbar close in the menu): menu open={0}, the server asked={1}, questions shown inside the menu {2}; a posted SC_CLOSE brought boxes {3}; WM_CLOSE inside the menu (menu still open={4}): {5}; after the menu ended: boxes {6}, questions cancelled {7}; the Git window closed={8} ({9}); the program ended={10}; debug lines {11}, 'still alive at unload' {12}" -f (B $a.InMenu), (B $a.Asked), $a.Shown, $scBoxes, (B $menuA), $(if ($boxesA.Count) { $boxesA -join ' || ' } else { 'none' }), $(if ($script:R73Box.Count) { $script:R73Box -join ' || ' } else { 'none' }), $script:R73Q, (B $closedA), $stateA, (B $endedA), $uA.All, $uA.Alive) +
            (" || B (exit in the menu, question queued): menu open={0}, the server asked={1}, questions shown {2}; boxes: {3}; the program ended={4} ({5}); debug lines {6}, 'still alive at unload' {7}" -f (B $b_.InMenu), (B $b_.Asked), $b_.Shown, $(if ($script:R73BoxB.Count) { $script:R73BoxB -join ' || ' } else { 'none' }), (B $endedB), $stateB, $uB.All, $uB.Alive) + (" || the Debug heap's leak box at the exit: A={0}, B={1}; leak report lines A: {2} || B: {3}; the capture's test line after both exits read={4}" -f (B $script:HeapBox.ContainsKey($pidA)), (B $script:HeapBox.ContainsKey($pidB)), $uA.Leak, $uB.Leak, (B $capEnd)))
    }
    finally { [Dbg458]::Stop() }
}

# ---- G3 ---------------------------------------------------------------------------------------------
function Row-G3-R2-5a {
    $fx = New-HttpFixture 'r25a' "http://probeuser@127.0.0.1:$PortAuth/x.git"
    $s = Start-Srv $PortAuth 'git' @{ Root = $fx.SrvRoot }
    New-Upstream $fx 'r25a'
    Store-WriteJunk $StoreFile
    $h0 = Get-Sha256 $StoreFile
    $p = Open-Program $fx.Work @{ CredentialMode = 0 }
    Fetch $p.Frame
    $w = Wait-SignIn $p.Id 25
    $t = ''; $rem = $false
    if ($w -ne [IntPtr]::Zero) { $t = AllText $w; $rem = Has-Remember $w; Press $w 2 }
    Idle $p.Frame 20
    Close-Failure $p.Frame
    [void](Close-Program $p)
    $same = (Get-Sha256 $StoreFile) -eq $h0
    $ok = $w -ne [IntPtr]::Zero -and -not $rem -and $t -like '*Not remembered:*' -and $same
    Emit 'G3-R2-5a' (V $ok) ("Remember box={0}; question: {1}; the store file unchanged={2}" -f (B $rem), $t, (B $same))
}

function Row-G3-R2-5b {
    $fx = New-HttpFixture 'r25b' "http://probeuser@127.0.0.1:$PortAuth/x.git"
    # (each request answered after 1.5 s: a run of two requests lasts past SALGIT_WINDOW_DELAY_MS, so
    # the progress window is shown - a quick failure while the Git window is not in front shows only the
    # band, by design (SalGitWindowWanted), and the note line read here is the window's)
    $s = Start-Srv $PortAuth 'git' @{ Root = $fx.SrvRoot; Delay = '1.5' }
    New-Upstream $fx 'r25b1'
    $p = Open-Program $fx.Work @{ CredentialMode = 1 }
    # every heading / note / band state the progress window and the Git window show meanwhile
    $script:PwSeen = New-Object System.Collections.ArrayList
    $track = {
        $pw = PwHwnd $p.Frame
        $k = if ($pw -ne [IntPtr]::Zero) { "window visible={0}: '{1}' / '{2}'" -f (B ([Drv098f]::IsWindowVisible($pw))), (PwText $pw $PwId.Heading), (PwText $pw $PwId.Note) } else { 'no window' }
        $k += " (band kind {0})" -f [Tc449]::Prop($p.Frame, 'TcGit.StripKind')
        if ($script:PwSeen.Count -eq 0 -or $script:PwSeen[$script:PwSeen.Count - 1] -ne $k) { [void]$script:PwSeen.Add($k) }
        if ($pw -ne [IntPtr]::Zero) { $n = PwText $pw $PwId.Note; if ($n -like '*Not remembered*') { $script:Nr = $n } }
    }
    # part 1: the store turns unwritable while the question shows; the answer works
    Fetch $p.Frame
    $w = Wait-SignIn $p.Id 25
    $denied1 = $false; $t1 = ''
    if ($w -ne [IntPtr]::Zero) { $t1 = AllText $w; $denied1 = Deny-Lock; Fill-Question $w '' $PwOk; Press $w 1 }
    $script:Nr = ''
    [void](Wait-Until { & $track; $script:Nr -ne '' -or -not (Busy $p.Frame) } 30 50)
    [void](Wait-Until { & $track; $script:Nr -ne '' } 6 50)
    $note1 = $script:Nr
    $seen1 = @($script:PwSeen) -join ' -> '
    $shot1 = Snap $p.Frame 'g3_r2_5b_part1'
    Idle $p.Frame 20
    $fetched = -not (Behind $fx)
    Close-Failure $p.Frame
    Free-Locks
    $store1 = Store-Desc
    # part 2: a stored password the server refuses while the store cannot be written
    Store-Write $StoreFile ("version=1`n" + (Rec 'http' "127.0.0.1:$PortAuth" 'probeuser' $PwBad))
    New-Upstream $fx 'r25b2'
    $denied2 = Deny-Lock
    $script:PwSeen.Clear()
    Fetch $p.Frame
    $script:Nr = ''; $script:Qs = 0
    [void](Wait-Until { foreach ($q in @(SignInWins $p.Id)) { $script:Qs++; Post-Cmd $q 2 }; & $track; $script:Nr -ne '' } 30 100)
    $note2 = $script:Nr
    $seen2 = @($script:PwSeen) -join ' -> '
    $shot2 = Snap $p.Frame 'g3_r2_5b_part2'
    Idle $p.Frame 20
    Close-Failure $p.Frame
    Free-Locks
    $store2 = Store-Desc
    [void](Close-Program $p)
    $ok1 = $w -ne [IntPtr]::Zero -and $denied1 -and $fetched -and $note1 -like '*Not remembered:*.lock*'
    $ok2 = $denied2 -and $note2.IndexOf('Not remembered:') -gt 0 # (the failure's own text first, then the line)
    Emit 'G3-R2-5b' (V ($ok1 -and $ok2)) ("part 1 (answered, store unwritable): lock denied={0}; fetched={1}; note '{2}'; store {3}; seen: {8}; {9} || part 2 (refused stored password, store unwritable): lock denied={4}; questions {5}; note '{6}'; store {7}; seen: {10}; {11}; server: {12}" -f (B $denied1), (B $fetched), $note1, $store1, (B $denied2), $script:Qs, $note2, $store2, $seen1, $shot1, $seen2, $shot2, ((SrvLines $s) -join ' | '))
}

function Row-G3-R2-6a {
    $d = New-PlainRepo 'r26a' @{}
    Store-Write $StoreFile ("version=1`n" + (Rec 'https' 'git458.example' 'bob' $PwOk 1 '' @('futurekey458=kept') 3))
    $r0 = @(Store-Records)[0]
    $p = Open-Program $d @{ CredentialMode = 1 }
    $o = Open-Options $p.Id $p.Frame
    if ($o -eq [IntPtr]::Zero) { Emit 'G3-R2-6a' 'FAIL' 'no Options window'; [void](Close-Program $p); return }
    $item0 = (Page-List $o '*git458.example*'); $item0 = if ($item0) { $item0.Items -join ' / ' } else { '<not listed>' }
    $e = Open-EntryEdit $p.Id $o '*git458.example*'
    if ($e -eq [IntPtr]::Zero) { Emit 'G3-R2-6a' 'FAIL' ("no edit form; page: {0}" -f $item0); Press $o 2; [void](Close-Program $p); return }
    $ed = @(Edits $e)
    [void][Drv098f]::SetText($ed[1], 'robert', 5000)
    Press $e 1
    $item1 = (Page-List $o '*git458.example*'); $item1 = if ($item1) { $item1.Items -join ' / ' } else { '<not listed>' }
    Press $o 1
    Start-Sleep -Milliseconds 1200
    $r1 = @(Store-Records)
    $a = if ($r1.Count) { $r1[0] } else { @{} }
    $ok1 = $r1.Count -eq 1 -and $a.username -eq 'robert' -and $a.lastused -eq $r0.lastused -and $a.created -eq $r0.created -and $a.refused -eq '1' -and ($a.extra -contains 'futurekey458=kept') -and $a.secret -eq $PwOk
    $desc1 = Store-Desc
    # Edit again with a new password: the refused mark goes
    $o = Open-Options $p.Id $p.Frame
    $e = if ($o -ne [IntPtr]::Zero) { Open-EntryEdit $p.Id $o '*git458.example*' } else { [IntPtr]::Zero }
    if ($e -ne [IntPtr]::Zero) { $ed = @(Edits $e); [void][Drv098f]::SetText($ed[$ed.Count - 1], $PwNew, 5000); Press $e 1; Press $o 1; Start-Sleep -Milliseconds 1200 }
    elseif ($o -ne [IntPtr]::Zero) { Press $o 2 }
    $r2 = @(Store-Records); $b = if ($r2.Count) { $r2[0] } else { @{} }
    $ok2 = $r2.Count -eq 1 -and $b.refused -eq '0' -and $b.secret -eq $PwNew -and $b.username -eq 'robert'
    [void](Close-Program $p)
    Emit 'G3-R2-6a' (V ($ok1 -and $ok2)) ("page before: {0}; after the edit: {1}; store after the user-name edit: {2} (last used kept={3}, created kept={4}); after a new password: {5}" -f $item0, $item1, $desc1, (B ($a.lastused -eq $r0.lastused)), (B ($a.created -eq $r0.created)), (Store-Desc))
}

function Row-G3-R2-6b {
    $d = New-PlainRepo 'r26b' @{}
    Store-Write $StoreFile ("version=1`n" + (Rec 'https' 'git458.example' 'bob' $PwOk 0 'org/repo.git'))
    $p = Open-Program $d @{ CredentialMode = 1 }
    $o = Open-Options $p.Id $p.Frame
    if ($o -eq [IntPtr]::Zero) { Emit 'G3-R2-6b' 'FAIL' 'no Options window'; [void](Close-Program $p); return }
    $e = Open-EntryEdit $p.Id $o '*git458.example*'
    if ($e -eq [IntPtr]::Zero) { Emit 'G3-R2-6b' 'FAIL' 'no edit form'; Press $o 2; [void](Close-Program $p); return }
    $ed = @(Edits $e)
    $server = [Drv098f]::GetText($ed[0], 3000)
    $ro = ([Win458]::Style($ed[0]) -band 0x0800) -ne 0
    [void][Drv098f]::SetText($ed[1], 'carol', 5000)
    Press $e 1
    Press $o 1
    Start-Sleep -Milliseconds 1200
    $r = @(Store-Records); $a = if ($r.Count) { $r[0] } else { @{} }
    [void](Close-Program $p)
    $ok = $server -eq 'https://git458.example/org/repo.git' -and $ro -and $r.Count -eq 1 -and $a.username -eq 'carol' -and $a.path -eq 'org/repo.git' -and $a.host -eq 'git458.example'
    Emit 'G3-R2-6b' (V $ok) ("Server field '{0}', read-only={1}; store after the user-name edit: {2}" -f $server, (B $ro), (Store-Desc))
}

function Row-G3-R3-7 {
    $fx = New-HttpFixture 'r37' "http://probeuser@127.0.0.1:$PortAuth/x.git"
    [void](G $fx.Work @('config', 'credential.useHttpPath', 'true'))
    $s = Start-Srv $PortAuth 'git' @{ Root = $fx.SrvRoot }
    New-Upstream $fx 'r37'
    Store-Write $StoreFile ("version=1`n" + (Rec 'http' "127.0.0.1:$PortAuth" 'probeuser' $PwBad 0 'x.git'))
    $p = Open-Program $fx.Work @{ CredentialMode = 1 }
    Fetch $p.Frame
    $q1 = Watch-Q $p.Id 20 { param($q) Post-Cmd $q.Hwnd 2 } { param($l, $sw) -not (Busy $p.Frame) -and $sw.ElapsedMilliseconds -gt 3000 }
    Idle $p.Frame 20
    $fv = Failure-View $p.Frame; $n1 = if ($fv) { $fv.Note } else { '-' }
    Close-Failure $p.Frame
    $mid = Store-Desc
    Fetch $p.Frame
    $q2 = Watch-Q $p.Id 25 { param($q) Post-Cmd $q.Hwnd 2 } { param($l, $sw) $l.Count -ge 1 }
    Idle $p.Frame 20
    Close-Failure $p.Frame
    [void](Close-Program $p)
    $all = @($q1) + @($q2)
    $warned = @($all | Where-Object { $_.Text -like '*was refused by the server*' }).Count
    $ok = $warned -ge 1 -and $mid -like '*/x.git probeuser refused=1*'
    Emit 'G3-R3-7' (V $ok) ("first fetch: questions {0}, note '{1}'; store then: {2}; questions with the refused line {3} of {4}: {5}" -f $q1.Count, $n1, $mid, $warned, $all.Count, ((@($all | ForEach-Object { QDesc $_ })) -join ' || '))
}

function Row-G3-R2-2 {
    if (-not $PortableExe) { Emit 'G3-R2-2' 'NOT DRIVEN' 'NEEDS the portable build: pass -PortableExe <...Debug_x64_portable\tandemcommander.exe> (build.cmd portable)'; return }
    $src = Split-Path (Resolve-Path -LiteralPath $PortableExe).Path
    $pd = "$FxRoot\portable"; Remove-Tree $pd
    & robocopy.exe $src $pd /E /XD settings /NFL /NDL /NJH /NJS /NP | Out-Null
    $pexe = Join-Path $pd (Split-Path $PortableExe -Leaf)
    $gc = "$pd\settings\Git Client"; [void][IO.Directory]::CreateDirectory($gc)
    $sid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
    $old = "$gc\credentials-$sid.dat"
    $d = New-PlainRepo 'r22' @{}
    $runOne = {
        param([string]$Label)
        $script:StartDir = $d
        $saveExe = $Exe; $script:Exe = $pexe
        try {
            $id = Start-Tc $d
            Start-Sleep -Milliseconds 1500
            Note ("portable {0}: windows after the start: {1}" -f $Label, ((@(Get-Tops $id | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ })) -join ' || '))
            foreach ($b in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' })) { Note ("portable {0}: start box {1}" -f $Label, (WinDesc $b)); Press $b 1 }
            [void](Open-GitFromPanel $id (Get-LeftList $id))
            [void](Wait-Until { foreach ($h in @(Get-Tops $id)) { if ((Find-Btn $h 'Trust and Open') -ne [IntPtr]::Zero) { Press $h 100 } }; (Get-GitFrame $id) -ne [IntPtr]::Zero } 25 200)
            $f = Get-GitFrame $id
            $txt = ''; $items = @(); $fit = 'no such line'; $fitText = ''
            if ($f -eq [IntPtr]::Zero) { Note ("portable {0}: no Git window; windows: {1}" -f $Label, ((@(Get-Tops $id | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ })) -join ' || ')); Note ("portable {0}: {1}" -f $Label, (Snap (Get-Main $id) ("g3_r2_2_{0}_main" -f $Label))) }
            if ($f -ne [IntPtr]::Zero) {
                Idle $f
                $o = Open-Options $id $f
                if ($o -eq [IntPtr]::Zero) { Note ("portable {0}: no Options window; windows: {1}" -f $Label, ((@(Get-Tops $id | Where-Object { [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ })) -join ' || ')); Note ("portable {0}: {1}" -f $Label, (Snap $f ("g3_r2_2_{0}_frame" -f $Label))) }
                if ($o -ne [IntPtr]::Zero) {
                    $shown = Show-PasswordsPage $o; $txt = AllText $o; $l = Page-List $o '*'; if ($l) { $items = $l.Items }
                    # review round 6 (1): the store file's line shows the whole path (not cut at the control's edge)
                    foreach ($c in [Drv098f]::Kids($o)) { if ([Drv098f]::Cls($c) -eq 'Static' -and [Drv098f]::IsWindowVisible($c) -and ([Drv098f]::Txt($c) -like '*credentials-*')) { $fit = [Fit458]::Measure($c); $fitText = [Drv098f]::Txt($c); break } }
                    Note ("portable {0}: Options '{1}', Passwords page shown={2}: {3}" -f $Label, [Drv098f]::Txt($o), (B $shown), $txt)
                    Note ("portable {0}: the store file's line '{1}': {2}" -f $Label, $fitText, $fit)
                    Note ("portable {0}: {1}" -f $Label, (Snap $o ("g3_r2_2_{0}_page" -f $Label)))
                    Press $o 2
                }
            }
            [void](Close-Program ([pscustomobject]@{ Id = $id; Frame = $f }))
            return [pscustomobject]@{ Text = $txt; Items = $items; Fit = $fit }
        }
        finally { $script:Exe = $saveExe }
    }
    # part 1: the 457 build's SID-only file of this computer is adopted
    Store-Write $old ("version=1`n" + (Rec 'https' 'git458.example' 'portableuser' $PwOk))
    $a = & $runOne 'adopt'
    $oldGone1 = -not (Test-Path -LiteralPath $old)
    Note ("G3-R2-2 after part 1: files in the portable Git Client folder: {0}" -f ((@(Get-ChildItem -LiteralPath $gc -Force | ForEach-Object { $_.Name })) -join ', '))
    $newFiles = @(Get-ChildItem -LiteralPath $gc -Filter "credentials-$sid-*.dat" -ErrorAction SilentlyContinue)
    $named = $a.Text -match ("credentials-{0}-[0-9a-f]{{16}}\.dat" -f [regex]::Escape($sid))
    $ok1 = $named -and $newFiles.Count -eq 1 -and $oldGone1 -and (($a.Items -join ' ') -like '*portableuser*') -and ((Store-Desc $newFiles[0].FullName) -like '*portableuser*') -and ($a.Fit -like 'fits=1 *')
    # part 2: a SID-only file another computer wrote (not decryptable here) stays as it is
    foreach ($f in $newFiles) { Remove-Item -LiteralPath $f.FullName -Force }
    Store-WriteJunk $old; $h = Get-Sha256 $old
    $b = & $runOne 'foreign'
    $kept = (Test-Path -LiteralPath $old) -and (Get-Sha256 $old) -eq $h
    $ok2 = $kept -and -not (($b.Items -join ' ') -like '*git458.example*') -and ($b.Fit -like 'fits=1 *')
    Emit 'G3-R2-2' (V ($ok1 -and $ok2)) ("adopt: the page names the per-computer file={0}, new files {1}, old file gone={2}, page rows '{3}', the file's line shown whole: {6} || foreign: old file kept byte for byte={4}, page rows '{5}', the file's line: {7}" -f (B $named), $newFiles.Count, (B $oldGone1), ($a.Items -join ' / '), (B $kept), ($b.Items -join ' / '), $a.Fit, $b.Fit)
}

# ---- G5 ---------------------------------------------------------------------------------------------
function Row-G5-R7-1a {
    [void](Start-HangPipe 'tc458hang')
    $d = New-PlainRepo 'r71a' @{ origin = "http://probeuser@127.0.0.1:$PortNone/x.git" }
    [void](G $d @('config', 'credential.helper', 'store --file=//./pipe/tc458hang'))
    $p = Open-Program $d @{ CredentialMode = 0 }
    $known = Get-Tops $p.Id
    Post-Cmd $p.Frame (Cid 'CM_SIGNIN')
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $pings = 0; $answered = 0; $boxAt = -1; $boxGone = -1; $si = [IntPtr]::Zero; $next = 0
    while ($sw.Elapsed.TotalSeconds -lt 50 -and (Left) -gt 0) {
        $ms = $sw.ElapsedMilliseconds
        if ($ms -ge $next) { $pings++; if ([Win458]::Ping($p.Frame, 1000)) { $answered++ }; $next = $ms + 1000 }
        $box = @(WinsLike $p.Id $WaitBoxLike)
        if ($box.Count -and $boxAt -lt 0) { $boxAt = $sw.ElapsedMilliseconds }
        if (-not $box.Count -and $boxAt -ge 0 -and $boxGone -lt 0) { $boxGone = $sw.ElapsedMilliseconds }
        if ($si -eq [IntPtr]::Zero) { foreach ($h in @(Get-Tops $p.Id)) { if ($known -notcontains $h -and [Drv098f]::Txt($h) -like 'Sign In - *') { $si = $h } } }
        if ($boxGone -ge 0 -and $si -ne [IntPtr]::Zero -and $sw.ElapsedMilliseconds - $boxGone -gt 1500) { break }
        Start-Sleep -Milliseconds 100
    }
    $det = if ($si -ne [IntPtr]::Zero) { SiDetails $si } else { '<no Sign In dialog>' }
    if ($si -ne [IntPtr]::Zero) { Press $si 1 }
    [void](Close-Program $p)
    $ok = $pings -gt 0 -and $answered -eq $pings -and $boxAt -ge 0 -and $boxAt -le 3000 -and $boxGone -ge 25000 -and $boxGone -le 40000 -and $det -like '*did not answer within 30 seconds*'
    Emit 'G5-R7-1a' (V $ok) ("WM_NULL answered {0} of {1} (1 s limit each); waiting box at {2} ms, gone at {3} ms; details: {4}" -f $answered, $pings, $boxAt, $boxGone, $det)
}

function Row-G5-R7-1b {
    $d = New-PlainRepo 'r71b' @{ origin = "http://probeuser@127.0.0.1:$PortNone/x.git" }
    [void](G $d @('config', 'credential.helper', "!sh -c 'sleep 60'"))
    $p = Open-Program $d @{ CredentialMode = 0 }
    $si = Open-SignInDialog $p.Id $p.Frame
    if (-not $si) { Emit 'G5-R7-1b' 'FAIL' 'no Sign In dialog'; [void](Close-Program $p); return }
    $known = Get-Tops $p.Id
    Post-Cmd $si.Hwnd 101
    $e = Wait-NewWin $p.Id $known 8
    if ($e -eq [IntPtr]::Zero) { Emit 'G5-R7-1b' 'FAIL' ("no Enter Password form; details: {0}" -f $si.Details); Press $si.Hwnd 1; [void](Close-Program $p); return }
    Fill-Question $e 'probeuser' $PwOk
    $since = (Get-Date).AddSeconds(-1)
    Post-Cmd $e 1
    $sw = [Diagnostics.Stopwatch]::StartNew(); $pings = 0; $answered = 0; $boxAt = -1; $next = 0
    while ($sw.Elapsed.TotalSeconds -lt 10 -and (Left) -gt 0) {
        $ms = $sw.ElapsedMilliseconds
        if ($ms -ge $next) { $pings++; if ([Win458]::Ping($p.Frame, 1000)) { $answered++ }; $next = $ms + 1000 }
        if ($boxAt -lt 0 -and @(WinsLike $p.Id $WaitBoxLike).Count) { $boxAt = $sw.ElapsedMilliseconds }
        Start-Sleep -Milliseconds 100
    }
    $box = @(WinsLike $p.Id $WaitBoxLike)
    $stillAt10 = $box.Count -gt 0
    $sleeps0 = Sleepers $since
    $known2 = Get-Tops $p.Id
    $gone = -1
    if ($box.Count) { $sw2 = [Diagnostics.Stopwatch]::StartNew(); Post-Cmd $box[0] 2; [void](Wait-Until { -not [Drv098f]::IsWindow($box[0]) -or -not [Drv098f]::IsWindowVisible($box[0]) } 5 50); $gone = $sw2.ElapsedMilliseconds }
    Start-Sleep -Milliseconds 3000
    $errs = @(Get-Tops $p.Id | Where-Object { $known2 -notcontains $_ -and [Drv098f]::IsWindowVisible($_) } | ForEach-Object { WinDesc $_ })
    $sleeps1 = Sleepers $since
    foreach ($w in @(Get-Tops $p.Id | Where-Object { $known2 -notcontains $_ })) { Press $w 1 }
    if ([Drv098f]::IsWindow($e)) { Press $e 2 }
    Press $si.Hwnd 1
    [void](Close-Program $p)
    $ok = $pings -gt 0 -and $answered -eq $pings -and $boxAt -ge 0 -and $stillAt10 -and $gone -ge 0 -and $gone -le 3000 -and $errs.Count -eq 0 -and $sleeps1 -eq 0
    Emit 'G5-R7-1b' (V $ok) ("WM_NULL answered {0} of {1}; waiting box at {2} ms, still there after 10 s={3}; Cancel closed it in {4} ms; windows after: {5}; the helper's sleep running before / after Cancel: {6} / {7}" -f $answered, $pings, $boxAt, (B $stillAt10), $gone, $(if ($errs.Count) { $errs -join ' || ' } else { 'none' }), $sleeps0, $sleeps1)
}

function Row-G5-R7-1c {
    # the Git Client's index among the program's plug-ins (CM_PLUGINCFG_MIN 7001 + index, resource.rh2)
    $idx = -1
    foreach ($k in @(Get-ChildItem -LiteralPath "Registry::$RegKey\Settings\Plugins" -ErrorAction SilentlyContinue)) {
        $dll = (Get-ItemProperty -LiteralPath $k.PSPath -ErrorAction SilentlyContinue).DLL
        if ($dll -like '*gitclient.spl' -and $k.PSChildName -match '^\d+$') { $idx = [int]$k.PSChildName - 1 }
    }
    if ($idx -lt 0) { Emit 'G5-R7-1c' 'NOT DRIVEN' 'the Git Client is not in the program''s plug-in list (Plugins key)'; return }
    # (a plain folder, no repository: nothing of the Git Client runs Git before the command)
    $d = "$FxRoot\r71c"; Remove-Tree $d; [void][IO.Directory]::CreateDirectory($d)
    Set-GcOpt @{ CredentialMode = 0 }
    $script:StartDir = $d
    # control: GIT_CONFIG_SYSTEM naming an ordinary file reaches the page (the variable gets through)
    $sysFile = "$FxRoot\sys458.gitconfig"
    WriteF $sysFile "[credential]`n`thelper = probe458sys`n"
    $env:GIT_CONFIG_NOSYSTEM = $null; $env:GIT_CONFIG_SYSTEM = $sysFile
    $direct = GQ $d @('config', '--system', '--show-scope', '--get-regexp', '^credential\..*helper$')
    try { $id = Start-Tc $d } finally { Set-PrivEnv }
    $envTc = "the program's GIT_CONFIG_SYSTEM '{0}', GIT_CONFIG_NOSYSTEM '{1}', HOME '{2}'" -f [Win458]::EnvVar($id, 'GIT_CONFIG_SYSTEM'), [Win458]::EnvVar($id, 'GIT_CONFIG_NOSYSTEM'), [Win458]::EnvVar($id, 'HOME')
    $known = Get-Tops $id
    [void][Drv098f]::PostMessageW((Get-Main $id), 0x0111, [IntPtr](7001 + $idx), [IntPtr]::Zero)
    $w0 = Wait-NewWin $id $known 30
    $w1 = [IntPtr]::Zero
    $ctl = ''; $ctl2 = ''; $gitLine = ''
    if ($w0 -ne [IntPtr]::Zero) {
        Start-Sleep -Milliseconds 800
        $gitLine = ((@([Drv098f]::Kids($w0) | ForEach-Object { [Drv098f]::Txt($_) } | Where-Object { $_ -like '*git.exe*' -or $_ -like 'Git was not found*' })) -join ' | ')
        [void](Show-PasswordsPage $w0); $ctl = AllTextL $w0
        # Detect Again (101, GcDetectGit(true)) - then the page is opened once more
        Post-Cmd $w0 101; Start-Sleep -Milliseconds 2500
        $gitLine += ' -> after Detect Again: ' + ((@([Drv098f]::Kids($w0) | ForEach-Object { [Drv098f]::Txt($_) } | Where-Object { $_ -like '*git.exe*' -or $_ -like 'Git was not found*' })) -join ' | ')
        Press $w0 2
        $known = Get-Tops $id
        [void][Drv098f]::PostMessageW((Get-Main $id), 0x0111, [IntPtr](7001 + $idx), [IntPtr]::Zero)
        $w1 = Wait-NewWin $id $known 30
        if ($w1 -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 800; [void](Show-PasswordsPage $w1); $ctl2 = AllTextL $w1; Press $w1 2 }
    }
    [void](Close-Program ([pscustomobject]@{ Id = $id; Frame = [IntPtr]::Zero }))
    $gsec = { param($t) $gs = $t.IndexOf("Git's setup"); if ($gs -ge 0) { return $t.Substring($gs, [Math]::Min(160, $t.Length - $gs)) } else { return '<no Git''s setup section>' } }
    $script:CtlFirst = $ctl -like '*probe458sys*'; $script:CtlSecond = $ctl2 -like '*probe458sys*'
    $control = "control (GIT_CONFIG_SYSTEM = a file with helper probe458sys; no Git window opened): git config --system from the probe: '{1}'; {2}; Options' Git line: {4}; the page named it at the first opening={0} (page: {3}); after Detect Again, at the second opening={5} (page: {6})" -f (B $script:CtlFirst), $direct, $envTc, (& $gsec $ctl), $gitLine, (B $script:CtlSecond), (& $gsec $ctl2)
    # the hang run: the pipe answers (an empty configuration) while the Git Client detects its Git, then hangs
    $answer = "$FxRoot\pipe_answer.flag"; WriteF $answer 'x'
    [void](Start-HangPipe 'tc458sys' $answer)
    $env:GIT_CONFIG_NOSYSTEM = $null; $env:GIT_CONFIG_SYSTEM = '//./pipe/tc458sys'
    try { $id = Start-Tc $d } finally { Set-PrivEnv }
    $control += "; hang run: the program's GIT_CONFIG_SYSTEM '{0}'" -f [Win458]::EnvVar($id, 'GIT_CONFIG_SYSTEM')
    $main = Get-Main $id
    # (the Git Client knows its git.exe only after a detection - a Git window, or Options' Detect Again:
    # without it the page's reads never start. Detected first here, so that the timed opening below
    # reads Git's setup)
    if ($env:TC458_NODETECT -ne '1') {
        $known = Get-Tops $id
        [void][Drv098f]::PostMessageW($main, 0x0111, [IntPtr](7001 + $idx), [IntPtr]::Zero)
        $wd = Wait-NewWin $id $known 40
        if ($wd -ne [IntPtr]::Zero) {
            Start-Sleep -Milliseconds 800; Post-Cmd $wd 101; Start-Sleep -Milliseconds 2500
            $control += "; detected first: " + ((@([Drv098f]::Kids($wd) | ForEach-Object { [Drv098f]::Txt($_) } | Where-Object { $_ -like '*git.exe*' -or $_ -like 'Git was not found*' })) -join ' | ')
            Press $wd 2; Start-Sleep -Milliseconds 500
        }
        else { $control += "; detected first: the Options window did not show within 40 s" }
    }
    $control += "; the pipe after the detection: " + (Read-Shared "$FxRoot\pipe_tc458sys.txt")
    Remove-Item -LiteralPath $answer -Force -ErrorAction SilentlyContinue # (from here on the pipe hangs)
    Start-Sleep -Milliseconds 300
    $known = Get-Tops $id
    # the program's processes (a Git that already waits on the pipe holds one of its instances)
    $procs = { $ids = @(Descendants $id | ForEach-Object { [int]$_.ProcessId }); return @(Get-CimInstance Win32_Process -ErrorAction SilentlyContinue | Where-Object { $ids -contains [int]$_.ProcessId } | ForEach-Object { "{0}[{1}]" -f $_.Name, (Tail ("" + $_.CommandLine) 90) }) }
    $before = @(& $procs)
    # review round 13 probe run: one ping was answered before the program took the posted command
    # (answered 1 of 34, the row passed twice on its own). Only the first ping, answered in the first 1.5 s
    # and before any Git connected to the hanging pipe is excused; any later one is pumping (143 / 421)
    function EverOf([string]$t) { if ($t -match 'ever=(\d+)') { return [int]$Matches[1] } return 0 }
    $ever0 = EverOf (Read-Shared "$FxRoot\pipe_tc458sys.txt")
    [void][Drv098f]::PostMessageW($main, 0x0111, [IntPtr](7001 + $idx), [IntPtr]::Zero)
    Start-Sleep -Milliseconds 500 # (a WM_NULL sent at once would be answered before the posted command is taken)
    $sw = [Diagnostics.Stopwatch]::StartNew(); $pingsBefore = 0; $answeredBefore = 0; $w = [IntPtr]::Zero; $at = -1; $answeredLate = 0
    while ($sw.Elapsed.TotalSeconds -lt 40 -and (Left) -gt 0) {
        foreach ($h in @(Get-Tops $id)) { if ($known -notcontains $h -and [Drv098f]::IsWindowVisible($h)) { $w = $h } }
        if ($w -ne [IntPtr]::Zero) { $at = $sw.ElapsedMilliseconds; break }
        $pingsBefore++; if ([Win458]::Ping($main, 300)) { $answeredBefore++; if ($answeredBefore -gt 1 -or $sw.ElapsedMilliseconds -gt 1500 -or (EverOf (Read-Shared "$FxRoot\pipe_tc458sys.txt")) -gt $ever0) { $answeredLate++ } }
        Start-Sleep -Milliseconds 200
    }
    $during = @(& $procs)
    $pipeAt = Read-Shared "$FxRoot\pipe_tc458sys.txt"
    $txt = ''; $title = ''
    if ($w -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 800; [void](Show-PasswordsPage $w); $title = [Drv098f]::Txt($w); $txt = AllTextL $w; Press $w 2 }
    [void](Close-Program ([pscustomobject]@{ Id = $id; Frame = [IntPtr]::Zero }))
    # review round 3: (C) the first opening - no Git window, no Detect Again before - names the system's
    # helper (the page detects Git itself); (F) the limit is said once although both levels hang
    $limitSaid = ([regex]::Matches($txt, 'did not answer within 10 seconds')).Count
    $ok = $w -ne [IntPtr]::Zero -and ($at + 500) -le 16000 -and $answeredLate -eq 0 -and $limitSaid -eq 1 -and $script:CtlFirst
    Emit 'G5-R7-1c' (V $ok) ($control + "; plug-in index {0}; the window '{1}' after {2} ms (+500); WM_NULL to the main window answered {3} of {4} before it showed (counted: $answeredLate - only the first ping, answered in the first 1.5 s before any Git connected to the pipe, is excused - review rounds 13 and 14); the page says the limit={5} ($limitSaid time(s)); the program's processes before the command: {6}; when the window showed: {7}; the pipe when it showed: {8}, at the end: {9}; page text: {10}" -f $idx, $title, $at, $answeredBefore, $pingsBefore, (B ($txt -like '*did not answer within 10 seconds*')), ($before -join ', '), ($during -join ', '), $pipeAt, (Read-Shared "$FxRoot\pipe_tc458sys.txt"), (Tail $txt 1800))
}

function Row-G5-R7-2 {
    $fx = New-HttpFixture 'r72' "http://probeuser@127.0.0.1:$PortAuth/x.git"
    $s = Start-Srv $PortAuth 'git' @{ Root = $fx.SrvRoot }
    New-Upstream $fx 'r72'
    # a local change: its diff window is a second top-level window of the Git window's thread (owned by
    # the Git window, not disabled by the question's own DialogBox)
    WriteF "$($fx.Work)\a.txt" "changed`n"
    $p = Open-Program $fx.Work @{ CredentialMode = 0 }
    Post-Cmd $p.Frame (Cid 'CM_FILESTATUS'); Start-Sleep -Milliseconds 800
    [void](Select-Row $p.Frame 'IDW_UNSTAGED' 0)
    $known = Get-Tops $p.Id
    Post-Cmd $p.Frame (Cid 'CM_SHOWDIFF')
    $script:Dw = [IntPtr]::Zero
    [void](Wait-Until { foreach ($h in @(Get-Tops $p.Id)) { if ($known -notcontains $h -and [Drv098f]::Cls($h) -eq 'TandemGitClientDiff' -and [Drv098f]::IsWindowVisible($h)) { $script:Dw = $h } }; $script:Dw -ne [IntPtr]::Zero } 10)
    $dw = $script:Dw
    # part 1: a box of the thread is open (Options): the question waits until it closes (rule 143,
    # GcSiPump) - it is never shown inside it, so "a nested Options held the answer" cannot happen this way
    $o = Open-Options $p.Id $p.Frame
    if ($o -eq [IntPtr]::Zero) { Emit 'G5-R7-2' 'FAIL' 'no Options window'; [void](Close-Program $p); return }
    Fetch $p.Frame
    $askedInside = Wait-Until { (SrvCount $s '*-> 401') -gt 0 } 10
    $shownInside = (Wait-SignIn $p.Id 4) -ne [IntPtr]::Zero
    Press $o 2
    $w = Wait-SignIn $p.Id 15
    $refetched = $false
    if ($w -eq [IntPtr]::Zero -and -not $askedInside) { Idle $p.Frame 10; Fetch $p.Frame; $refetched = $true; $w = Wait-SignIn $p.Id 25 }
    if ($w -eq [IntPtr]::Zero) { Emit 'G5-R7-2' 'FAIL' ("no question (the server asked while Options was open={0}, a question shown inside Options={1}, fetched again={2})" -f (B $askedInside), (B $shownInside), (B $refetched)); Idle $p.Frame 20; [void](Close-Program $p); return }
    # part 2: while the question shows, every other visible window of the Git window's thread is disabled
    $tid = [Win458]::Thread($p.Frame)
    $states = @(); $enabled = 0; $diffSeen = $false
    foreach ($h in @(Get-Tops $p.Id)) {
        if ($h -eq $w -or [Win458]::Thread($h) -ne $tid -or -not [Drv098f]::IsWindowVisible($h)) { continue }
        $en = [Drv098f]::IsWindowEnabled($h); if ($en) { $enabled++ }
        if ($h -eq $dw) { $diffSeen = $true }
        $states += ("[{0}] '{1}'={2}" -f [Drv098f]::Cls($h), (Tail ([Drv098f]::Txt($h)) 40), (B $en))
    }
    Press $w 2
    Idle $p.Frame 20
    Start-Sleep -Milliseconds 500
    $fBack = [Drv098f]::IsWindowEnabled($p.Frame)
    $dBack = $dw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($dw) -and [Drv098f]::IsWindowEnabled($dw)
    Close-Failure $p.Frame
    if ($dw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($dw)) { [void][Drv098f]::PostMessageW($dw, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }
    [void](Close-Program $p)
    $ok = -not $shownInside -and $diffSeen -and $states.Count -ge 2 -and $enabled -eq 0 -and $fBack -and $dBack
    Emit 'G5-R7-2' (V $ok) ("Options open: the server asked={0}, a question shown inside Options={1}; after Options closed the question came={2} (fetched again={3}); while it showed, the thread's other visible windows (enabled?): {4}; the diff window among them={5}; after Cancel the Git window enabled={6}, the diff window enabled={7}" -f (B $askedInside), (B $shownInside), (B ($w -ne [IntPtr]::Zero)), (B $refetched), ($states -join ', '), (B $diffSeen), (B $fBack), (B $dBack))
}

function Row-G5-R7-4 {
    [void](Start-Ssh)
    $d = New-PlainRepo 'r74' @{}
    $parent = "$FxRoot\r74_clones"; Remove-Tree $parent; [void][IO.Directory]::CreateDirectory($parent)
    $p = Open-Program $d @{ CredentialMode = 0 }
    $err = Start-Clone $p.Id $p.Frame (SshUrl) $parent 'c74'
    if ($err) { Emit 'G5-R7-4' 'FAIL' $err; [void](Close-Program $p); return }
    $q = Wait-SignIn $p.Id 25
    if ($q -eq [IntPtr]::Zero) { Emit 'G5-R7-4' 'FAIL' 'no question of the clone'; [void](Close-Program $p); return }
    $made = Test-Path -LiteralPath "$parent\c74"
    $known = Get-Tops $p.Id
    [void][Drv098f]::PostMessageW($p.Frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    $script:Box = [IntPtr]::Zero
    [void](Wait-Until { foreach ($h in @(Get-Tops $p.Id)) { if ($known -notcontains $h -and [Drv098f]::Cls($h) -eq '#32770') { $script:Box = $h } }; $script:Box -ne [IntPtr]::Zero -or -not [Drv098f]::IsWindow($p.Frame) } 5)
    $closedAtOnce = -not [Drv098f]::IsWindow($p.Frame)
    $boxText = ''
    if ($script:Box -ne [IntPtr]::Zero) { $boxText = AllText $script:Box; Press $script:Box 6 }
    Start-Sleep -Milliseconds 1500
    $openAfterYes = [Drv098f]::IsWindow($p.Frame)
    # the clone cancelled meanwhile: its question answered Cancel
    if ([Drv098f]::IsWindow($q)) { Post-Cmd $q 2 }
    $closed = Wait-Until { foreach ($h in @(SignInWins $p.Id)) { Post-Cmd $h 2 }; -not [Drv098f]::IsWindow($p.Frame) } 30
    $left = Test-Path -LiteralPath "$parent\c74"
    [void](Close-Program $p)
    $ok = -not $closedAtOnce -and $boxText -like '*An operation is running*' -and $openAfterYes -and $closed -and -not $left
    Emit 'G5-R7-4' (V $ok) ("folder made by the clone={0}; the window closed at once={1}; box: {2}; open after Yes while the clone waits={3}; closed after the cancelled clone ended={4}; folder left={5}" -f (B $made), (B $closedAtOnce), $boxText, (B $openAfterYes), (B $closed), (B $left))
}

function Row-G5-R8-1 {
    [void](Start-Ssh)
    $d = New-PlainRepo 'r81' @{}
    $parent = "$FxRoot\r81_clones"; Remove-Tree $parent; [void][IO.Directory]::CreateDirectory($parent)
    $p = Open-Program $d @{ CredentialMode = 0 }
    $err = Start-Clone $p.Id $p.Frame (SshUrl) $parent 'c81'
    if ($err) { Emit 'G5-R8-1' 'FAIL' $err; [void](Close-Program $p); return }
    $q = Wait-SignIn $p.Id 25
    if ($q -eq [IntPtr]::Zero) { Emit 'G5-R8-1' 'FAIL' 'no question of the clone'; [void](Close-Program $p); return }
    $made = Test-Path -LiteralPath "$parent\c81"
    Press $q 2
    $script:Out81 = ''
    $script:Seen81 = New-Object System.Collections.ArrayList
    $track = {
        $pw = PwHwnd $p.Frame
        $k = if ($pw -ne [IntPtr]::Zero) { "window visible={0}: '{1}' / '{2}'" -f (B ([Drv098f]::IsWindowVisible($pw))), (PwText $pw $PwId.Heading), (PwText $pw $PwId.Note) } else { 'no window' }
        if ($script:Seen81.Count -eq 0 -or $script:Seen81[$script:Seen81.Count - 1] -ne $k) { [void]$script:Seen81.Add($k) }
        if ($pw -ne [IntPtr]::Zero) { $n = PwText $pw $PwId.Note; if ($n -like '*was removed*') { $script:Out81 = $n } }
    }
    [void](Wait-Until { foreach ($h in @(SignInWins $p.Id)) { Post-Cmd $h 2 }; & $track; $script:Out81 -ne '' -or -not (Busy $p.Frame) } 25 50)
    # (review round 3: a quick run never makes its window - the band's Details opens it, as a user does)
    if ($script:Out81 -eq '' -and (PwHwnd $p.Frame) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 500; Post-Cmd $p.Frame (Cid 'CM_B_DETAILS'); [void]$script:Seen81.Add('the band''s Details') }
    [void](Wait-Until { & $track; $script:Out81 -ne '' } 5 50)
    $shot = Snap $p.Frame 'g5_r8_1_end'
    Start-Sleep -Milliseconds 800
    $left = Test-Path -LiteralPath "$parent\c81"
    $items = if ($left) { @(Get-ChildItem -LiteralPath "$parent\c81" -Force -ErrorAction SilentlyContinue).Count } else { 0 }
    Close-Failure $p.Frame
    [void](Close-Program $p)
    $ok = -not $left -and $script:Out81 -like '*c81*was removed*'
    Emit 'G5-R8-1' (V $ok) ("folder made by the clone={0}; folder left after Cancel={1} ({2} items); outcome '{3}'; the progress window meanwhile: {4}; {5}" -f (B $made), (B $left), $items, $script:Out81, (@($script:Seen81) -join ' -> '), $shot)
}

function Row-G5-R8-6 {
    $fx = New-HttpFixture 'r86' "http://probeuser@127.0.0.1:$PortAuth/x.git"
    # (each request answered after 1.5 s: the run lasts past SALGIT_WINDOW_DELAY_MS and its window is
    # shown - a quick failure while the Git window is not in front opens no window, only the band)
    $s = Start-Srv $PortAuth 'git' @{ Root = $fx.SrvRoot; Delay = '1.5' }
    New-Upstream $fx 'r86'
    Store-Write $StoreFile ("version=1`n" + (Rec 'http' "127.0.0.1:$PortAuth" 'probeuser' $PwBad))
    $p = Open-Program $fx.Work @{ CredentialMode = 1 }
    Fetch $p.Frame
    [void](Wait-Until { foreach ($q in @(SignInWins $p.Id)) { Post-Cmd $q 2 }; $fv = Failure-View $p.Frame; $fv -and $fv.SignIn } 30)
    Idle $p.Frame 20
    $pw = PwHwnd $p.Frame
    if ($pw -eq [IntPtr]::Zero -or (Kid $pw $PwId.BtnSignIn) -eq [IntPtr]::Zero) {
        $fv = Failure-View $p.Frame
        $d = if ($fv) { "window: heading '{0}', note '{1}', Sign In... button={2}; buttons: {3}" -f $fv.Heading, $fv.Note, (B $fv.SignIn), ((@(Buttons $pw | ForEach-Object { [Drv098f]::Txt($_) })) -join ', ') } else { 'no progress window' }
        $shot = Snap $p.Frame 'g5_r8_6_nofailure'
        Emit 'G5-R8-6' 'FAIL' ("no failure view with Sign In... ({0}; band kind {1}; {2}; server: {3}; store: {4})" -f $d, [Tc449]::Prop($p.Frame, 'TcGit.StripKind'), $shot, ((SrvLines $s) -join ' | '), (Store-Desc)); [void](Close-Program $p); return
    }
    $ob = Kid-ById $pw $PwId.BtnOutput
    if ($ob -ne [IntPtr]::Zero -and ([Drv098f]::Txt($ob) -replace '&', '') -like 'Show*') { Post-Cmd $pw $PwId.BtnOutput; Start-Sleep -Milliseconds 800 }
    $pos = {
        $wr = New-Object Win458+RECT; [void][Win458]::GetWindowRect($pw, [ref]$wr)
        $a = New-Object Win458+RECT; [void][Win458]::GetWindowRect((Kid-ById $pw $PwId.BtnSignIn), [ref]$a)
        $c = New-Object Win458+RECT; [void][Win458]::GetWindowRect((Kid-ById $pw $PwId.BtnClose), [ref]$c)
        return [pscustomobject]@{ H = $wr.Bottom - $wr.Top; SignIn = $a.Top - $wr.Top; Close = $c.Top - $wr.Top }
    }
    $r1 = & $pos
    $wr = New-Object Win458+RECT; [void][Win458]::GetWindowRect($pw, [ref]$wr)
    [void][Win458]::SetWindowPos($pw, [IntPtr]::Zero, 0, 0, ($wr.Right - $wr.Left), ($wr.Bottom - $wr.Top + 200), 0x0002 -bor 0x0004 -bor 0x0010)
    Start-Sleep -Milliseconds 800
    $r2 = & $pos
    $dS = $r2.SignIn - $r1.SignIn; $dC = $r2.Close - $r1.Close
    Close-Failure $p.Frame
    [void](Close-Program $p)
    $ok = ($r2.H - $r1.H) -ge 150 -and $dC -ge 150 -and [Math]::Abs($dS - $dC) -le 3
    Emit 'G5-R8-6' (V $ok) ("window height {0} -> {1}; Sign In... moved {2} px, Close moved {3} px" -f $r1.H, $r2.H, $dS, $dC)
}

function Row-G5-R3-8 {
    $fx = New-HttpFixture 'r38' "http://127.0.0.1:$PortRedir/x.git"
    if (-not (Port-Free $PortRedirTo '127.0.0.2')) { Emit 'G5-R3-8' 'NOT DRIVEN' ("127.0.0.2:{0} cannot be bound" -f $PortRedirTo); return }
    $b = Start-Srv $PortRedirTo '401' @{ Bind = '127.0.0.2' }
    $a = Start-Srv $PortRedir 'redir' @{ Target = "http://127.0.0.2:$PortRedirTo" }
    $res = @()
    foreach ($mode in @(0, 1)) {
        $p = Open-Program $fx.Work @{ CredentialMode = $mode }
        Fetch $p.Frame
        $qs = Watch-Q $p.Id 25 { param($q) Post-Cmd $q.Hwnd 2 } { param($l, $sw) $l.Count -ge 1 }
        Idle $p.Frame 20
        Close-Failure $p.Frame
        [void](Close-Program $p)
        $q = if ($qs.Count) { $qs[0] } else { $null }
        $res += [pscustomobject]@{ Mode = $mode; Q = $q; Ok = ($q -and $q.Text -like $NotRemoteLike -and -not $q.Remember -and $q.Text -notlike '*The Git Client will keep it*' -and $q.Text -like '*127.0.0.2*') }
    }
    $ok = @($res | Where-Object { -not $_.Ok }).Count -eq 0
    Emit 'G5-R3-8' (V $ok) ((@($res | ForEach-Object { "mode {0} (0 Git's setup, 1 the store): {1}" -f $_.Mode, $(if ($_.Q) { "Remember box=" + (B $_.Q.Remember) + '; ' + (QDesc $_.Q) } else { 'no question' }) })) -join ' || ')
}

function Row-G5-R3-4 {
    $fx = New-HttpFixture 'r34' "http://probeuser@127.0.0.1:$Port403/x.git"
    $s = Start-Srv $Port403 '401then403'
    Store-Write $StoreFile ("version=1`n" + (Rec 'http' "127.0.0.1:$Port403" 'probeuser' $PwOk))
    $opt = @{ CredentialMode = 1; BackgroundFetch = 1; BackgroundFetchMinutes = 1 }
    $p = Open-Program $fx.Work $opt
    $first = Wait-Until { (SrvCount $s '*auth=given*') -ge 1 } 150 500
    $c1 = SrvCount $s '*auth=given*'
    Pause-For 160
    $c2 = SrvCount $s '*auth=given*'
    $asked = @(SignInWins $p.Id).Count
    [void](Close-Program $p)
    # a restart ends the pause
    $p = Open-Program $fx.Work $opt
    $again = Wait-Until { (SrvCount $s '*auth=given*') -gt $c2 } 150 500
    $c3 = SrvCount $s '*auth=given*'
    [void](Close-Program $p)
    $ok = $first -and $c1 -eq 1 -and $c2 -eq 1 -and $again
    Emit 'G5-R3-4' (V $ok) ("refused requests with the stored password: after the first background fetch {0}, about 2.7 minutes later {1} (background fetch every minute); after a restart {2} (the pause ended={3}); questions shown {4}; store: {5}" -f $c1, $c2, $c3, (B $again), $asked, (Store-Desc))
}

# review round 3: the rows of review rounds 1 and 2 (ROWS.md R1-V1-4, R1-N1, R2-ASYNC)
# (the Debug seam GC458_FAILASYNCFILE: the count in that file of GcAsync calls whose worker cannot be made)
function Set-FailAsync([string]$File, [int]$N) { [IO.File]::WriteAllText($File, "$N", [Text.Encoding]::ASCII) }
function Get-FailAsync([string]$File) { if (Test-Path -LiteralPath $File) { return ([IO.File]::ReadAllText($File)).Trim() }; return '<none>' }
# the texts of the windows of the program that are not its main or Git window (boxes, forms)
function Box-Texts([int]$Id, $Known) { return @(Get-Tops $Id | Where-Object { $Known -notcontains $_ -and [Drv098f]::IsWindowVisible($_) -and @($MainClass, $GitFrameClass) -notcontains [Drv098f]::Cls($_) }) }

function Row-R1-V1-4 {
    $d = New-PlainRepo 'rv14' @{}
    WriteF "$d\new1.txt" "new`n"
    $ff = "$FxRoot\failasync_v14.txt"
    $env:GC458_FAILASYNCFILE = $ff
    try { $p = Open-Program $d @{} } finally { Set-PrivEnv; $env:GC458_FAILASYNCFILE = $null }
    $sysText = (New-Object ComponentModel.Win32Exception 8).Message
    Set-FailAsync $ff 1
    Post-Cmd $p.Frame (Cid 'CM_STAGEALL')
    $notBusy = Wait-Until { -not (Busy $p.Frame) } 5
    Start-Sleep -Milliseconds 600
    $left = Get-FailAsync $ff
    # what the window says: the run's view (the band's Details)
    $known = Get-Tops $p.Id
    Post-Cmd $p.Frame (Cid 'CM_B_DETAILS'); Start-Sleep -Milliseconds 1200
    $pw = PwHwnd $p.Frame
    $said = if ($pw -ne [IntPtr]::Zero) { AllTextL $pw } else { '' }
    foreach ($h in @(Box-Texts $p.Id $known)) { $said += ' || ' + (AllTextL $h) }
    Close-Failure $p.Frame
    foreach ($h in @(Box-Texts $p.Id $known)) { Press $h 2 }
    # Refresh and History work again (no fault armed)
    Post-Cmd $p.Frame (Cid 'CM_REFRESH'); $refreshed = Wait-Until { -not (Busy $p.Frame) } 10
    Post-Cmd $p.Frame (Cid 'CM_HISTORY'); Start-Sleep -Milliseconds 800
    # (after review round 14's full run: rows -1 once at 800 ms - the history's first page was not read
    # yet; the row now waits up to 5 s for it, the product's behaviour is unchanged)
    [void](Wait-Until { [Tc449]::Prop($p.Frame, 'TcGit.HistoryRows') -gt 0 } 5)
    $rows = [Tc449]::Prop($p.Frame, 'TcGit.HistoryRows')
    # the window closes at once (no "operation is running" wait)
    $known = Get-Tops $p.Id
    [void][Drv098f]::PostMessageW($p.Frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    $closed = Wait-Until { -not [Drv098f]::IsWindow($p.Frame) } 5
    $boxes = @(Box-Texts $p.Id $known | ForEach-Object { AllText $_ })
    [void](Close-Program $p)
    $ok = $left -eq '0' -and $notBusy -and $said -like ('*' + $sysText + '*') -and $refreshed -and $rows -gt 0 -and $closed
    Emit 'R1-V1-4' (V $ok) ("fault left={0}; not busy after the failed Stage All={1}; the system's text '{2}' said={3} (window: {4}); Refresh ended={5}; history rows {6}; the window closed at once={7}; boxes at the close: {8}" -f $left, (B $notBusy), $sysText, (B ($said -like ('*' + $sysText + '*'))), (Tail $said 700), (B $refreshed), $rows, (B $closed), ($boxes -join ' || '))
}

function Row-R2-ASYNC {
    $d = New-PlainRepo 'rasync' @{}
    WriteF "$d\b.txt" "b`n"; [void](G $d @('add', 'b.txt')); [void](G $d @('commit', '-q', '-m', 'second'))
    $ff = "$FxRoot\failasync_r2.txt"
    $env:GC458_FAILASYNCFILE = $ff
    try { $p = Open-Program $d @{} } finally { Set-PrivEnv; $env:GC458_FAILASYNCFILE = $null }
    $sysText = (New-Object ComponentModel.Win32Exception 8).Message
    # Reset to a commit: the older commit selected (its changed files load first), the reset's form answered
    [void](Select-Row $p.Frame 'IDW_HISTORY' 1); Idle $p.Frame 5
    $known = Get-Tops $p.Id
    Set-FailAsync $ff 1
    Post-Cmd $p.Frame (Cid 'CM_RESETTO')
    $form = Wait-NewWin $p.Id $known 5
    $formText = if ($form -ne [IntPtr]::Zero) { AllText $form } else { '<no reset form>' }
    if ($form -ne [IntPtr]::Zero) { Press $form 1 }
    Start-Sleep -Milliseconds 1500
    $left = Get-FailAsync $ff
    $after = @(Box-Texts $p.Id $known | ForEach-Object { AllTextL $_ })
    foreach ($h in @(Box-Texts $p.Id $known)) { Press $h 2 }
    # the error band's Details (ErrorShown: a form with the error's text)
    $known2 = Get-Tops $p.Id
    Post-Cmd $p.Frame (Cid 'CM_B_DETAILS')
    $det = Wait-NewWin $p.Id $known2 5
    $detText = if ($det -ne [IntPtr]::Zero) { AllTextL $det } else { '<no Details window>' }
    if ($det -ne [IntPtr]::Zero) { Press $det 2; Press $det 1 }
    $alive = [Win458]::Ping($p.Frame, 2000) -and -not (Busy $p.Frame)
    [void](Close-Program $p)
    $ok = $left -eq '0' -and $after.Count -eq 0 -and $detText -like ('*' + $sysText + '*') -and $alive
    Emit 'R2-ASYNC' (V $ok) ("Reset to a commit (form: {0}): fault left={1}; a question or box after the form: {2}; the error band's Details: {3}; the window answers and is not busy={4}. (View a file of a commit and Jump To are not driven: the same GcAsyncSay with ShowInfo - the seam g4/async.cpp mode 2 covers it)" -f (Tail $formText 200), $left, $(if ($after.Count) { $after -join ' || ' } else { 'none' }), (Tail $detText 500), (B $alive))
}

function Row-R1-N1 {
    # every Git run of the program reads a system configuration that answers (an empty one) until the
    # Sign In dialog is asked for, then never answers: the dialog's remote reads wait (pumped, Debug limit
    # GC458_LIMITMS 8 s) while the tab is closed by a posted command
    $answer = "$FxRoot\pipe_answer_n1.flag"; WriteF $answer 'x'
    [void](Start-HangPipe 'tc458n1' $answer)
    $d = New-PlainRepo 'rn1' @{ origin = "http://probeuser@127.0.0.1:$PortNone/x.git" }
    $env:GIT_CONFIG_NOSYSTEM = $null; $env:GIT_CONFIG_SYSTEM = '//./pipe/tc458n1'; $env:GC458_LIMITMS = '8000'
    try { $p = Open-Program $d @{ CredentialMode = 0 } } finally { Set-PrivEnv; $env:GC458_LIMITMS = $null }
    $tabs0 = [Tc449]::Prop($p.Frame, 'TcGit.Tabs')
    Remove-Item -LiteralPath $answer -Force -ErrorAction SilentlyContinue
    Start-Sleep -Milliseconds 300
    $known = Get-Tops $p.Id
    Post-Cmd $p.Frame (Cid 'CM_SIGNIN')
    Start-Sleep -Milliseconds 1500
    Post-Cmd $p.Frame (Cid 'CM_CLOSETAB')
    $sw = [Diagnostics.Stopwatch]::StartNew(); $pings = 0; $answered = 0; $si = [IntPtr]::Zero
    while ($sw.Elapsed.TotalSeconds -lt 25 -and (Left) -gt 0) {
        $pings++; if ([Win458]::Ping($p.Frame, 1000)) { $answered++ }
        foreach ($h in @(Get-Tops $p.Id)) { if ($known -notcontains $h -and [Drv098f]::Txt($h) -like 'Sign In - *') { $si = $h } }
        if ($si -ne [IntPtr]::Zero) { break }
        Start-Sleep -Milliseconds 500
    }
    $tabs1 = [Tc449]::Prop($p.Frame, 'TcGit.Tabs')
    $alive = [Drv098f]::IsWindow($p.Frame) -and [Win458]::Ping($p.Frame, 2000)
    $others = @(Box-Texts $p.Id $known | ForEach-Object { AllText $_ })
    if ($si -ne [IntPtr]::Zero) { Press $si 1 }
    foreach ($h in @(Box-Texts $p.Id $known)) { Press $h 2 }
    [void](Close-Program $p)
    $ok = $si -eq [IntPtr]::Zero -and $tabs1 -lt $tabs0 -and $alive -and $answered -ge $pings - 1
    Emit 'R1-N1' (V $ok) ("tabs {0} -> {1}; a Sign In dialog opened={2}; the window answered {3} of {4} pings meanwhile and after={5}; other windows: {6}; the pipe: {7}" -f $tabs0, $tabs1, (B ($si -ne [IntPtr]::Zero)), $answered, $pings, (B $alive), $(if ($others.Count) { $others -join ' || ' } else { 'none' }), (Read-Shared "$FxRoot\pipe_tc458n1.txt"))
}

# review round 4: the GUI rows of V3-1 and V3-3 (ROWS.md R4-V3-1, R4-V3-3; seams probe\r4\fixture.sh
# v31fg / v31bg and v33)
# every child's text through WM_GETTEXT (GetWindowText does not read an edit of another process) and the
# rows of its list boxes; '' for no window
function R4Texts([IntPtr]$W) {
    if ($W -eq [IntPtr]::Zero -or -not [Drv098f]::IsWindow($W)) { return '' }
    $r4t = @([Drv098f]::Txt($W))
    foreach ($r4c in [Drv098f]::Kids($W)) { $r4t += [Drv098f]::GetText($r4c, 3000); if ([Drv098f]::Cls($r4c) -eq 'ListBox') { $r4t += @([Tc449]::ListItems($r4c)) } }
    return (OneLine ($r4t -join ' | '))
}
# the progress window's note line ('' without the window)
function R4Note([IntPtr]$Frame) { $r4h = PwHwnd $Frame; if ($r4h -eq [IntPtr]::Zero) { return '' }; return (PwText $r4h $PwId.Note) }
# tcgitaskpass.exe back from its aside name - never over an existing file; retried briefly (a scanner may
# hold it); runs past the global deadline too (the probe's finally)
function Askpass-Back {
    if (-not (Test-Path -LiteralPath $AskpassAside)) { if (Test-Path -LiteralPath $AskpassFile) { return 'in place' }; return ('MISSING: neither {0} nor its aside copy exists' -f $AskpassFile) }
    if (Test-Path -LiteralPath $AskpassFile) { return ('NOT renamed back: both {0} and {1} exist - left as they are' -f $AskpassFile, $AskpassAside) }
    $abErr = ''
    for ($abI = 0; $abI -lt 10; $abI++) {
        try { Rename-Item -LiteralPath $AskpassAside -NewName (Split-Path $AskpassFile -Leaf) -ErrorAction Stop; return 'renamed back' }
        catch { $abErr = $_.Exception.Message; Start-Sleep -Milliseconds 300 }
    }
    return ('NOT renamed back ({0}): it is KEPT at {1}' -f $abErr, $AskpassAside)
}

function Row-R4-V3-1 {
    if (-not (Test-Path -LiteralPath $AskpassFile)) { Emit 'R4-V3-1' 'NOT DRIVEN' ("no {0}: the plug-in has no sign-in program to set aside" -f $AskpassFile); return }
    if (Test-Path -LiteralPath $AskpassAside) { Emit 'R4-V3-1' 'NOT DRIVEN' ("REFUSED: {0} exists (a run that did not restore? rename it back by hand) - nothing touched" -f $AskpassAside); return }
    [void](Start-Ssh)
    $v1d = New-PlainRepo 'rv31' @{ origin = (SshUrl) }
    [void](G $v1d @('config', 'core.sshCommand', 'ssh'))
    $v1hash = Get-Sha256 $AskpassFile
    $v1back = 'not moved'; $v1fin = ''; $v1wBad = 'not reached'
    try {
        Rename-Item -LiteralPath $AskpassFile -NewName (Split-Path $AskpassAside -Leaf) -ErrorAction Stop
        $v1p = Open-Program $v1d @{ CredentialMode = 0 }
        # part 1: no tcgitaskpass.exe - the run with the user's ssh command is not started
        $v1c0 = SshConnects; $v1e0 = SshEmpty
        Fetch $v1p.Frame
        $v1q1 = Watch-Q $v1p.Id 15 { param($q) Post-Cmd $q.Hwnd 2 } { param($l, $sw) $sw.ElapsedMilliseconds -gt 2500 -and -not (Busy $v1p.Frame) }
        Idle $v1p.Frame 20
        Pause-For 1
        $v1c1 = (SshConnects) - $v1c0; $v1e1 = (SshEmpty) - $v1e0
        $v1kind = [Tc449]::Prop($v1p.Frame, 'TcGit.StripKind')
        $v1said = R4Texts (PwHwnd $v1p.Frame)
        $v1src = if ($v1said) { 'progress window' } else { 'no progress window' }
        if ($v1said -notlike '*tcgitaskpass.exe is missing*') {
            # (a quick failure may show only the band: its Details opens the run's window or the error's form)
            $v1known = Get-Tops $v1p.Id
            Post-Cmd $v1p.Frame (Cid 'CM_B_DETAILS')
            [void](Wait-Until { (PwHwnd $v1p.Frame) -ne [IntPtr]::Zero -or @(Box-Texts $v1p.Id $v1known).Count -gt 0 } 5)
            Pause-For 0.6
            $v1src += ', then the band''s Details'
            $v1said += ' || Details: ' + (R4Texts (PwHwnd $v1p.Frame))
            foreach ($v1h in @(Box-Texts $v1p.Id $v1known)) { if ($v1h -ne (PwHwnd $v1p.Frame)) { $v1said += ' || ' + (R4Texts $v1h) } }
            Close-Failure $v1p.Frame
            foreach ($v1h in @(Box-Texts $v1p.Id $v1known)) { Press $v1h 2 }
        }
        else { Close-Failure $v1p.Frame }
        $v1shot1 = Snap $v1p.Frame 'r4_v3_1_noaskpass'
        # part 2: tcgitaskpass.exe back - the next fetch asks in the sign-in question
        $v1back = Askpass-Back
        $v1same = (Test-Path -LiteralPath $AskpassFile) -and ((Get-Sha256 $AskpassFile) -eq $v1hash)
        $v1c2 = SshConnects; $v1e2 = SshEmpty
        Fetch $v1p.Frame
        $v1w = Wait-SignIn $v1p.Id 25
        $v1qt = if ($v1w -ne [IntPtr]::Zero) { "[{0}] {1}" -f [Drv098f]::Txt($v1w), (AllText $v1w) } else { '<no question>' }
        # review round 6 (2): the server's keyboard-interactive question names no server - natural wording
        $v1wBad = if ($v1w -ne [IntPtr]::Zero) { QWordingBad ([Drv098f]::Txt($v1w)) (AllText $v1w) } else { 'no question' }
        if ($v1w -ne [IntPtr]::Zero) { Post-Cmd $v1w 2 }
        [void](Wait-Until { foreach ($v1h in @(SignInWins $v1p.Id)) { Post-Cmd $v1h 2 }; -not (Busy $v1p.Frame) } 30 200)
        Idle $v1p.Frame 20
        $v1c3 = (SshConnects) - $v1c2; $v1e3 = (SshEmpty) - $v1e2
        Close-Failure $v1p.Frame
        [void](Close-Program $v1p)
    }
    finally { $v1fin = Askpass-Back }
    $v1ok = $v1q1.Count -eq 0 -and $v1c1 -eq 0 -and $v1e1 -eq 0 -and $v1said -like '*tcgitaskpass.exe is missing*' -and $v1back -eq 'renamed back' -and $v1same -and $v1w -ne [IntPtr]::Zero -and $v1wBad -eq ''
    Emit 'R4-V3-1' (V $v1ok) ("without tcgitaskpass.exe: questions {0}; server connections {1}, empty passwords {2}; 'tcgitaskpass.exe is missing' said={3} ({4}; band kind {5}): {6}; {7} || tcgitaskpass.exe {8} (SHA-256 the same={9}; at the row's end: {10}); the next fetch's question: {11} (wording natural={14}); server connections {12}, empty passwords {13}" -f $v1q1.Count, $v1c1, $v1e1, (B ($v1said -like '*tcgitaskpass.exe is missing*')), $v1src, $v1kind, (Tail $v1said 900), $v1shot1, $v1back, (B $v1same), $v1fin, $v1qt, $v1c3, $v1e3, $(if ($v1wBad) { "no: $v1wBad" } else { 'yes' }))
}

# the sleep.exe processes started since $Since (the merge tool of R4-V3-3) with their parent chains
# ('sleep.exe<-sh.exe<-...'): Git for Windows' sh may start it outside the program's process tree
function V3Sleeps([datetime]$Since) {
    $v3all = @(Get-CimInstance Win32_Process -ErrorAction SilentlyContinue | Select-Object ProcessId, ParentProcessId, Name, CreationDate)
    $v3by = @{}; foreach ($v3c in $v3all) { $v3by[[int]$v3c.ProcessId] = $v3c }
    $v3out = @()
    foreach ($v3c in @($v3all | Where-Object { $_.Name -eq 'sleep.exe' -and $_.CreationDate -gt $Since })) {
        $v3chain = @($v3c.Name); $v3cur = $v3c
        for ($v3i = 0; $v3i -lt 8 -and $v3by.ContainsKey([int]$v3cur.ParentProcessId); $v3i++) {
            $v3par = $v3by[[int]$v3cur.ParentProcessId]
            if ($v3par.CreationDate -gt $v3cur.CreationDate) { break } # (a reused pid)
            $v3chain += ("{0}:{1}" -f $v3par.Name, $v3par.ProcessId); $v3cur = $v3par
        }
        $v3out += ($v3chain -join '<-')
    }
    return $v3out
}

function Row-R4-V3-3 {
    $v3d = "$FxRoot\rv33"; Remove-Tree $v3d
    [void](G $FxRoot @('init', '-q', $v3d))
    WriteF "$v3d\f.txt" "a`n"; [void](G $v3d @('add', 'f.txt')); [void](G $v3d @('commit', '-qm', 'base'))
    [void](G $v3d @('switch', '-q', '-c', 'other')); WriteF "$v3d\f.txt" "b`n"; [void](G $v3d @('commit', '-qam', 'other'))
    [void](G $v3d @('switch', '-q', 'main')); WriteF "$v3d\f.txt" "c`n"; [void](G $v3d @('commit', '-qam', 'main'))
    $ErrorActionPreference = 'Continue'; $null = & $GitExe -C $v3d merge -q other 2>&1; $ErrorActionPreference = 'Stop'
    # (as fixture.sh v33: a tool that sleeps - Git's sh runs it, sleep.exe of Git's usr\bin)
    [void](G $v3d @('config', 'merge.tool', 'slow'))
    [void](G $v3d @('config', 'mergetool.slow.cmd', 'sleep 30'))
    [void](G $v3d @('config', 'mergetool.slow.trustExitCode', 'true'))
    [void](G $v3d @('config', 'mergetool.prompt', 'false'))
    $v3st0 = GQ $v3d @('status', '--porcelain')
    if ($v3st0 -notmatch '(?m)^UU f\.txt$') { Emit 'R4-V3-3' 'FAIL' ("the fixture made no conflict: git status '{0}'" -f $v3st0); return }
    # the negative control: an untracked file of Git's temporary pattern that was there before
    $v3ctl = "$v3d\f_BASE_99999.txt"; WriteF $v3ctl "mine`n"; $v3ctlHash = Get-Sha256 $v3ctl
    $v3temps = { @(Get-ChildItem -LiteralPath $v3d -File -Force -ErrorAction SilentlyContinue | Where-Object { $_.Name -match '^f_(BASE|LOCAL|REMOTE|BACKUP)_\d+\.txt$' -and $_.Name -ne 'f_BASE_99999.txt' } | ForEach-Object { $_.Name }) }
    $v3p = Open-Program $v3d @{ CredentialMode = 0 }
    Post-Cmd $v3p.Frame (Cid 'CM_FILESTATUS'); Pause-For 0.8
    $v3rows = [Tc449]::Prop($v3p.Frame, 'TcGit.Unstaged')
    # the conflicted f.txt is selected: row 0 by name order; row 1 tried when row 0 started nothing (the
    # command takes only the selected conflicts)
    $v3row = -1; $v3sw = $null; $v3tried = @()
    for ($v3k = 0; $v3k -lt [Math]::Max(1, [Math]::Min(2, [int]$v3rows)) -and $v3row -lt 0; $v3k++) {
        [void](Select-Row $v3p.Frame 'IDW_UNSTAGED' $v3k)
        $v3sw = [Diagnostics.Stopwatch]::StartNew(); $v3since = (Get-Date).AddSeconds(-1)
        Post-Cmd $v3p.Frame (Cid 'CM_MERGETOOL')
        [void](Wait-Until { (& $v3temps).Count -gt 0 -or ($v3sw.Elapsed.TotalSeconds -gt 3 -and -not (Busy $v3p.Frame)) } 12 100)
        $v3n = @(& $v3temps).Count
        $v3tried += ("row {0}: temporary files {1}, busy={2}" -f $v3k, $v3n, (B (Busy $v3p.Frame)))
        if ($v3n -gt 0) { $v3row = $v3k }
        elseif (Busy $v3p.Frame) { break }
    }
    if ($v3row -lt 0) {
        $v3f = R4Texts (PwHwnd $v3p.Frame)
        Idle $v3p.Frame 40; Close-Failure $v3p.Frame; [void](Close-Program $v3p)
        Emit 'R4-V3-3' 'FAIL' ("the merge tool did not start ({0}; unstaged rows {1}); progress window: {2}" -f ($v3tried -join '; '), $v3rows, (Tail $v3f 600))
        return
    }
    # Cancel once the tool itself runs (its sleep.exe under the program: Git has made all its temporary
    # files then) and not before about 4 s after the command - a Cancel while git mergetool still
    # prepares would not test the stopped tool
    [void](Wait-Until { @(V3Sleeps $v3since).Count -gt 0 } 20 300)
    Pause-For (4.0 - $v3sw.Elapsed.TotalSeconds)
    $v3during = @(& $v3temps)
    [void](Wait-Until { (PwHwnd $v3p.Frame) -ne [IntPtr]::Zero } 5)
    $v3how = 'progress window'
    if ((PwHwnd $v3p.Frame) -eq [IntPtr]::Zero) { Post-Cmd $v3p.Frame (Cid 'CM_B_DETAILS'); [void](Wait-Until { (PwHwnd $v3p.Frame) -ne [IntPtr]::Zero } 5); $v3how = 'progress window opened by the band''s Details' }
    $v3pw = PwHwnd $v3p.Frame
    if ($v3pw -eq [IntPtr]::Zero) { Idle $v3p.Frame 40; [void](Close-Program $v3p); Emit 'R4-V3-3' 'FAIL' ("no progress window to cancel in (temporary files {0})" -f ($v3during -join ', ')); return }
    $v3at = $v3sw.ElapsedMilliseconds
    $v3busy = Busy $v3p.Frame
    $v3sl = @(V3Sleeps $v3since); $v3sleepers = $v3sl.Count; $v3under = @(Descendants $v3p.Id | Where-Object { $_.Name -eq 'sleep.exe' }).Count
    $v3cs = [Diagnostics.Stopwatch]::StartNew()
    Post-Cmd $v3pw $PwId.BtnCancel
    $v3ended = Wait-Until { -not (Busy $v3p.Frame) } 20 100
    $v3endMs = $v3cs.ElapsedMilliseconds
    $script:V3Note = ''
    [void](Wait-Until { $script:V3Note = R4Note $v3p.Frame; $script:V3Note -like "*merge tool's run was stopped*" } 6 200)
    $v3note = $script:V3Note
    $v3head = if ((PwHwnd $v3p.Frame) -ne [IntPtr]::Zero) { PwText (PwHwnd $v3p.Frame) $PwId.Heading } else { '<no window>' }
    $v3all = R4Texts (PwHwnd $v3p.Frame)
    $v3shot = if ((PwHwnd $v3p.Frame) -ne [IntPtr]::Zero) { Snap (PwHwnd $v3p.Frame) 'r4_v3_3_cancelled' } else { 'no shot' }
    $v3sleepLeft = @(V3Sleeps $v3since).Count
    Pause-For 1
    $v3left = @(& $v3temps)
    Close-Failure $v3p.Frame
    [void](Close-Program $v3p)
    $v3st = GQ $v3d @('status', '--porcelain')
    $v3uu = $v3st -match '(?m)^UU f\.txt$'
    $v3unmerged = (GQ $v3d @('diff', '--name-only', '--diff-filter=U')) -eq 'f.txt'
    $v3kept = (Test-Path -LiteralPath $v3ctl) -and ((Get-Sha256 $v3ctl) -eq $v3ctlHash)
    $v3ok = $v3busy -and $v3sleepers -gt 0 -and $v3during.Count -ge 3 -and $v3ended -and $v3sleepLeft -eq 0 -and $v3endMs -le 15000 -and $v3note -like "*The merge tool's run was stopped (a tool window may still be open). The files are still in conflict.*" -and $v3left.Count -eq 0 -and $v3kept -and $v3uu -and $v3unmerged
    Emit 'R4-V3-3' (V $v3ok) ("selected unstaged row {0} of {1} ({2}); temporary files at Cancel: {3}; Cancel in the {4} at {5} ms (busy={6}, the tool's sleep.exe running {7}: {19}; of them under the program's process tree {20}); the run ended={8} {9} ms after Cancel (the tool sleeps 30 s; the tool's sleep.exe still running {10}); heading '{11}', note '{12}'; temporary files left: {13}; f_BASE_99999.txt kept byte for byte={14}; git status: {15}; f.txt unmerged={16}; {17}; window: {18}" -f $v3row, $v3rows, ($v3tried -join '; '), ($v3during -join ', '), $v3how, $v3at, (B $v3busy), $v3sleepers, (B $v3ended), $v3endMs, $v3sleepLeft, $v3head, $v3note, $(if ($v3left.Count) { $v3left -join ', ' } else { 'none' }), (B $v3kept), ($v3st -replace "`n", '; '), (B $v3unmerged), $v3shot, (Tail $v3all 600), ($v3sl -join ' / '), $v3under)
}

# ======================================================================================================
# main
# ======================================================================================================
$Order = @('G1-R3-1', 'G1-R3-2', 'G1-R4-10', 'G1-R5-5', 'G4-R8-2', 'G4-R5-1', 'G4-R5-2', 'G4-R5-5', 'G4-R5-6', 'G4-https-bg', 'G2-R5-4', 'G2-R1-2', 'G2-R7-3',
    'G3-R2-5a', 'G3-R2-5b', 'G3-R2-6a', 'G3-R2-6b', 'G3-R3-7', 'G3-R2-2', 'G5-R7-1a', 'G5-R7-1b', 'G5-R7-1c', 'G5-R7-2', 'G5-R7-4', 'G5-R8-1', 'G5-R8-6', 'G5-R3-8', 'G5-R3-4',
    'R1-V1-4', 'R1-N1', 'R2-ASYNC', 'R4-V3-1', 'R4-V3-3')
foreach ($r in $WantRows) { if ($Order -notcontains $r) { Write-Output "REFUSED: unknown row id '$r' (known: $($Order -join ', '))"; exit 98 } }
$Run = if ($WantRows.Count) { @($Order | Where-Object { $WantRows -contains $_ }) } else { $Order }
if ($ProbeLog) { [IO.File]::WriteAllText($ProbeLog, '', $Enc) }

# isolation first: the private Git environment must read nothing of the user's
if (Test-Path -LiteralPath $FxRoot) { Remove-Tree $FxRoot }
[void][IO.Directory]::CreateDirectory("$PrivHome\.ssh")
[void][IO.Directory]::CreateDirectory("$PrivHome\.config")
[IO.File]::WriteAllText($GlobalCfg, "[user]`n`tname = Probe 458`n`temail = probe458@example.invalid`n[init]`n`tdefaultBranch = main`n[pull]`n`trebase = false`n[protocol `"file`"]`n`tallow = always`n[advice]`n`tdetachedHead = false`n", $Enc)
Set-PrivEnv
$ErrorActionPreference = 'Continue'
$null = & $GitExe -C $FxRoot lfs install --skip-repo 2>&1
$origins = @(& $GitExe -C $FxRoot config --list --show-origin 2>$null | ForEach-Object { "$_" })
$helpers = @(& $GitExe -C $FxRoot config --get-all credential.helper 2>$null | ForEach-Object { "$_" })
$ErrorActionPreference = 'Stop'
$foreign = @($origins | Where-Object { $_ -notlike 'command line:*' } | ForEach-Object { $o = (($_ -split "`t")[0]) -replace '^file:', ''; if ($o.Length -ge 2 -and $o.StartsWith('"') -and $o.EndsWith('"')) { $o = $o.Substring(1, $o.Length - 2).Replace('\\', '\') }; $o } | Where-Object { ([IO.Path]::GetFullPath($_)) -notlike ($FxRoot + '\*') } | Select-Object -Unique)
if ($foreign.Count -or $helpers.Count) {
    Restore-Env
    Write-Output ("REFUSED: the private Git environment is not isolated: other files {0}; credential helpers {1}" -f ($foreign -join ', '), ($helpers -join ', '))
    exit 97
}
if (Test-Path -LiteralPath $RegBackup) { Restore-Env; Write-Output "REFUSED: $RegBackup exists (a run that did not restore? import it by hand, then delete it)"; exit 96 }
if (Test-Path -LiteralPath $StoreAside) { Restore-Env; Write-Output "REFUSED: $StoreAside exists (a run that did not restore? rename it back to '$StoreDir' by hand)"; exit 95 }

$existed = $false
$regSaved = $false     # Restore-Reg deletes the key before it imports: only after a backup was made
$storeExisted = Test-Path -LiteralPath $StoreDir
$storeMoved = $false
$storeBefore = @()
try {
    $existed = Backup-Reg $RegBackup
    $regSaved = $true
    Note ("registry: {0} exported to {1} (existed={2})" -f $RegKey, $RegBackup, $existed)
    if ($storeExisted) {
        $storeBefore = @(Get-ChildItem -LiteralPath $StoreDir -Recurse -Force -File | ForEach-Object { "{0}={1}" -f $_.FullName.Substring($StoreDir.Length), (Get-Sha256 $_.FullName) })
        Rename-Item -LiteralPath $StoreDir -NewName (Split-Path $StoreAside -Leaf)
        $storeMoved = $true
    }
    Note ("the user's Git Client folder: {0} file(s), set aside={1}" -f $storeBefore.Count, (B $storeMoved))
    $gpo = (Get-ItemProperty -LiteralPath "Registry::$RegKey\Settings\Plugins Configuration\GITCLIENT\Options" -ErrorAction SilentlyContinue).GitPath
    if ($gpo) { Note ("the saved configuration names a Git program override '{0}': left out of the probe's runs (Set-GcOpt), restored at the end" -f $(if ($gpo -is [byte[]]) { [Text.Encoding]::UTF8.GetString($gpo) } else { "$gpo" })) }
    Set-Config
    Note ("program {0}; git {1}; python {2}; ssh-keyscan {3}; rows {4}; deadline {5} min" -f $Exe, (& $GitExe --version), $(if ($Py) { $Py } else { 'none' }), (B (Test-Path -LiteralPath $KeyScan)), $Run.Count, $MaxMinutes)

    foreach ($rid in $Run) {
        if ((Left) -le 0) { Emit $rid 'NOT DRIVEN' 'the global deadline was reached before the row'; continue }
        Reset-Store
        try { & ("Row-" + $rid) }
        catch {
            $m = $_.Exception.Message
            if ($m -like 'NOTDRIVEN:*') { Emit $rid 'NOT DRIVEN' ($m.Substring(10).Trim()) }
            else { Emit $rid 'FAIL' ("probe error: " + $m + ' @ ' + ($_.InvocationInfo.PositionMessage -replace '\s+', ' ')) }
        }
        finally {
            if (-not $script:Emitted.ContainsKey($rid)) { Emit $rid 'FAIL' 'the row gave no verdict' }
            foreach ($tc in @($Started)) { if (Alive $tc) { Note ("{0}: the program was still running - ended ({1})" -f $rid, (Close-Program ([pscustomobject]@{ Id = $tc; Frame = [IntPtr]::Zero }))) } }
            Free-Locks
            Stop-Ssh
            foreach ($a in @($script:Aux)) { Stop-Aux $a }
            Set-PrivEnv
        }
    }
}
catch { Note ("PROBE ERROR: " + (Clean $_.Exception.Message) + ' @ ' + ($_.InvocationInfo.PositionMessage -replace '\s+', ' ')) }
finally {
    foreach ($tc in @($Started)) { if (Alive $tc) { Kill-Tree $tc } }
    foreach ($a in @($script:Aux)) { if (-not $a.HasExited) { Kill-Tree $a.Id } }
    Free-Locks
    # (R4-V3-1) the plug-in's tcgitaskpass.exe back when its aside name is left (never over an existing one)
    if (Test-Path -LiteralPath $AskpassAside) { Note ("tcgitaskpass.exe at the end: {0}" -f (Askpass-Back)) }
    Restore-Env
    # the user's Git Client folder back, file for file
    # (the folder of the run is the probe's own: the user's was renamed aside, or there was none)
    if ($storeMoved -or -not $storeExisted) {
        if (Test-Path -LiteralPath $StoreDir) { Icacls $StoreDir /reset /T /C /Q; Remove-Item -LiteralPath $StoreDir -Recurse -Force -ErrorAction SilentlyContinue }
    }
    if ($storeMoved) {
        if (Test-Path -LiteralPath $StoreDir) { Note "the user's Git Client folder: NOT restored - the probe's folder could not be removed; the user's is KEPT at $StoreAside" }
        else {
            Rename-Item -LiteralPath $StoreAside -NewName (Split-Path $StoreDir -Leaf)
            $after = @(Get-ChildItem -LiteralPath $StoreDir -Recurse -Force -File | ForEach-Object { "{0}={1}" -f $_.FullName.Substring($StoreDir.Length), (Get-Sha256 $_.FullName) })
            Note ("the user's Git Client folder: restored, identical={0}" -f (B ((($storeBefore | Sort-Object) -join '|') -eq (($after | Sort-Object) -join '|'))))
        }
    }
    elseif ($storeExisted) { Note "the user's Git Client folder: never set aside (the run stopped before) - untouched" }
    else { Note ("the user's Git Client folder: none before, none after={0}" -f (B (-not (Test-Path -LiteralPath $StoreDir)))) }
    if ($regSaved) {
        $same = Restore-Reg $RegBackup $existed
        if ($same -or -not $existed) { Remove-Item -LiteralPath $RegBackup -Force -ErrorAction SilentlyContinue } else { Note "registry backup KEPT: $RegBackup" }
    }
    else { Note 'registry: no backup was made - the key was not touched' }
    # the fixtures (the server's password file, the probe's store copies, the private HOME)
    Icacls $FxRoot /reset /T /C /Q
    Remove-Tree $FxRoot
    if (Test-Path -LiteralPath $FxRoot) { Note "fixtures left (could not be removed): $FxRoot" }
    foreach ($rid in $Run) { if (-not $script:Emitted.ContainsKey($rid)) { Emit $rid 'NOT DRIVEN' 'the probe ended before the row' } }
    $np = @($script:Results | Where-Object { $_ -eq 'PASS' }).Count
    $nf = @($script:Results | Where-Object { $_ -eq 'FAIL' }).Count
    $nn = @($script:Results | Where-Object { $_ -eq 'NOT DRIVEN' }).Count
    Say ("TOTAL pass={0} fail={1} notdriven={2}" -f $np, $nf, $nn)
}
