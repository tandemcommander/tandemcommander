<#
    Feature 457 (review fixes, packaging P3): can Restart Manager - what an installer started from
    outside the program uses - close tcgitaskpass.exe while it waits on an open sign-in question?

    The probe is the channel's server itself: it creates a pipe named as the Git Client names its
    own (TandemGitClient-<this process id>-<32 hex>), starts tcgitaskpass.exe in askpass mode with
    TC_GITCLIENT_ASKPASS naming it, reads the question and never answers (the program now waits as
    it does behind an open dialog). Then a Restart Manager session registers the program file and
    reads how it sees the process (RmGetList: its application type), and asks it to close without
    force (RmShutdown, flags 0). Expected: a type with a window (1 main window / 2 other window),
    the shutdown succeeds and the process ends; without the hidden window it is an unknown
    application (0) that Restart Manager cannot close and the installer fails.

    Negative control, first: the same program as a credential helper ("credential get", which keeps
    no window - it never waits behind a dialog) waiting on the same kind of pipe must NOT be closed:
    it shows the check tells the two apart.

    Nothing is typed, no window is shown, no registry or file of the product is touched.

    Run (from the repository root, on the hidden desktop):
      powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\457-git-sign-in-credentials\probe\result_rm_askpass.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\457-git-sign-in-credentials\probe\rm_askpass.ps1 -Askpass build\tandemcommander\Debug_x64\plugins\gitclient\tcgitaskpass.exe"
#>
param([Parameter(Mandatory = $true)][string]$Askpass)
$ErrorActionPreference = 'Stop'
$Askpass = (Resolve-Path -LiteralPath $Askpass).Path

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class Rm457
{
    [StructLayout(LayoutKind.Sequential)]
    public struct RM_UNIQUE_PROCESS { public int dwProcessId; public System.Runtime.InteropServices.ComTypes.FILETIME ProcessStartTime; }
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    public struct RM_PROCESS_INFO
    {
        public RM_UNIQUE_PROCESS Process;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 256)] public string strAppName;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 64)] public string strServiceShortName;
        public int ApplicationType;
        public uint AppStatus;
        public uint TSSessionId;
        [MarshalAs(UnmanagedType.Bool)] public bool bRestartable;
    }
    [DllImport("rstrtmgr.dll", CharSet = CharSet.Unicode)] public static extern int RmStartSession(out uint h, int flags, StringBuilder key);
    [DllImport("rstrtmgr.dll", CharSet = CharSet.Unicode)] public static extern int RmRegisterResources(uint h, uint nFiles, string[] files, uint nApps, IntPtr apps, uint nSvc, string[] svcs);
    [DllImport("rstrtmgr.dll")] public static extern int RmGetList(uint h, out uint needed, ref uint n, [In, Out] RM_PROCESS_INFO[] info, ref uint reasons);
    [DllImport("rstrtmgr.dll")] public static extern int RmShutdown(uint h, uint flags, IntPtr cb);
    [DllImport("rstrtmgr.dll")] public static extern int RmEndSession(uint h);
}
'@

function Hex([int]$Bytes) { $b = New-Object byte[] $Bytes; [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($b); return (($b | ForEach-Object { $_.ToString('x2') }) -join '') }

function Say([string]$T) { [Console]::Out.WriteLine($T) }
function Probe-One([bool]$Helper) {
$name = "TandemGitClient-$PID-" + (Hex 16)
$token = Hex 32
$srv = New-Object IO.Pipes.NamedPipeServerStream($name, [IO.Pipes.PipeDirection]::InOut, 1, [IO.Pipes.PipeTransmissionMode]::Byte, [IO.Pipes.PipeOptions]::Asynchronous)
$psi = New-Object Diagnostics.ProcessStartInfo($Askpass, $(if ($Helper) { 'credential get' } else { '"Password for probe: "' }))
$psi.UseShellExecute = $false
$psi.RedirectStandardOutput = $true
$psi.RedirectStandardInput = $Helper
$psi.EnvironmentVariables['TC_GITCLIENT_ASKPASS'] = "\\.\pipe\$name|$token"
$p = [Diagnostics.Process]::Start($psi)
if ($Helper) { $p.StandardInput.Write("protocol=https`nhost=probe.example`n`n"); $p.StandardInput.Close() }
$session = [uint32]0
try {
    $wait = $srv.BeginWaitForConnection($null, $null)
    if (-not $wait.AsyncWaitHandle.WaitOne(10000)) { Say 'the program did not connect within 10 s'; return $null }
    $srv.EndWaitForConnection($wait)
    $len = New-Object byte[] 4
    [void]$srv.Read($len, 0, 4)
    $n = [BitConverter]::ToUInt32($len, 0)
    $buf = New-Object byte[] $n
    $got = 0; while ($got -lt $n) { $r = $srv.Read($buf, $got, $n - $got); if ($r -le 0) { break }; $got += $r }
    $isAskpass = [Text.Encoding]::UTF8.GetString($buf, 0, $got) -like $(if ($Helper) { '*op=get*' } else { '*op=askpass*' })
    Start-Sleep -Milliseconds 800 # (its window thread)
    Say ("question received: {0} bytes, askpass request={1}; the program waits={2}" -f $got, $isAskpass, (-not $p.HasExited))

    $key = New-Object Text.StringBuilder 64
    $e = [Rm457]::RmStartSession([ref]$session, 0, $key)
    if ($e -ne 0) { Say "RmStartSession $e"; return $null }
    $e = [Rm457]::RmRegisterResources($session, 1, [string[]]@($Askpass), 0, [IntPtr]::Zero, 0, $null)
    if ($e -ne 0) { Say "RmRegisterResources $e"; return $null }
    $needed = [uint32]0; $count = [uint32]8; $reasons = [uint32]0
    $info = New-Object 'Rm457+RM_PROCESS_INFO[]' 8
    $e = [Rm457]::RmGetList($session, [ref]$needed, [ref]$count, $info, [ref]$reasons)
    $mine = @($info[0..([Math]::Max(0, [int]$count - 1))] | Where-Object { $_.Process.dwProcessId -eq $p.Id })
    $type = if ($mine.Count) { $mine[0].ApplicationType } else { -1 }
    Say ("RmGetList: result {0}, {1} process(es), this program listed={2}, application type {3} (0 unknown, 1 main window, 2 other window, 5 console)" -f $e, $count, ($mine.Count -gt 0), $type)
    $e = [Rm457]::RmShutdown($session, 0, [IntPtr]::Zero)
    $ended = $p.WaitForExit(10000)
    $code = if ($ended) { $p.ExitCode } else { 'running' }
    Say ("RmShutdown (no force): result {0}; the program ended={1}, exit code {2}" -f $e, $ended, $code)
    return [pscustomobject]@{ Asked = $isAskpass; Type = $type; Shutdown = $e; Ended = $ended }
}
finally {
    if ($session -ne 0) { [void][Rm457]::RmEndSession($session) }
    if (-not $p.HasExited) { $p.Kill() }
    $srv.Dispose()
}
}

Write-Output '--- control: credential get (no window) ---'
$c = Probe-One $true
Write-Output '--- askpass waiting on a question ---'
$a = Probe-One $false
$controlOk = $null -ne $c -and $c.Asked -and -not ($c.Type -eq 1 -or $c.Type -eq 2) -and -not ($c.Shutdown -eq 0 -and $c.Ended)
$askOk = $null -ne $a -and $a.Asked -and ($a.Type -eq 1 -or $a.Type -eq 2) -and $a.Shutdown -eq 0 -and $a.Ended
Write-Output ("control not closed={0}; askpass closed={1}" -f $controlOk, $askOk)
Write-Output ("RM-ASKPASS {0}" -f ($(if ($controlOk -and $askOk) { 'PASS' } else { 'FAIL' })))
