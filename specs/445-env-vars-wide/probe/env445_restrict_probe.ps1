<#
.NOTES
    RestrictRun variant of env445_probe.ps1 (written by review 4 of feature 445): the POLICY rows set
    "Run only specified Windows applications" (RestrictRun=1) instead of DisallowRun. Listed names
    (r-caron, its upper case, CJK, entry 10, the 279-byte name, a name typed with spaces around it)
    must run (a shell starts, no Restrictions box); entry 12 = cmd.exe (the shell itself must be
    allowed); unlisted names (a CJK name, the copy-nul control) are refused with the Restrictions box.
    The rows before POLICY are the same as in env445_probe.ps1.

.SYNOPSIS
    Feature 445 probe: environment variables the launcher passes to tandemcommander.exe keep their
    exact value (and name) when letters outside the ANSI code page are in them - at start and after
    the "Environment" change notification.

.DESCRIPTION
    The probe sets the variables below in its own process, starts the program (it inherits them),
    waits until the start-up is done and reads the program's environment block from its PEB
    (ReadProcessMemory, nothing in the program is changed). With "Reload Environment Variables" on
    (the default) the program regenerates its environment at start (CEnvVariables, salamdr7.cpp)
    and re-adds the variables the regeneration dropped.
      ASCII    TC445_ASCII=plain-value-445              the control: exact before and after the fix
      CJK      TC445_CJK=C:\tc445\ + 90 CJK letters     exact (before the fix: 90 '?')
      MIXED    TC445_MIXED=voila(a-grave) euro r-caron Omega emoji CJK   exact
      NAME     a name with Czech and CJK letters        present under its exact name, exact value
      KEEP     TC445_BOTH in HKCU\Environment ("registry") and from the launcher ("launcher"):
               the regenerated (registry) value wins, as it did before - behaviour kept
      Then HKCU\Environment gets TC445_REG = "reg-" + CJK letters and the program's main window
      is sent WM_SETTINGCHANGE "Environment" (only to it - nothing is broadcast):
      REGEN-*  CJK, MIXED and NAME still exact after the refresh
      REGNEW   TC445_REG arrived with its exact value (the refresh still works)
      LATE     TC445_LATE passed by the launcher only, then added to HKCU\Environment as "registry"
               before the refresh: the refreshed (registry) value is kept, not overwritten by the
               remembered launcher value (the lookup found every present name only after 445)
      REGDEL   the probe-owned registry value of KEEP removed before the refresh - TC445_BOTH is
               then absent: a variable deleted from the user's environment leaves the program, and
               the launcher's value (replaced by the registry one at start) does not come back
               (behaviour kept)
      POLICY-* (a second start) the Explorer DisallowRun list holds a name with r-caron (1), one
               with CJK letters (2), unused names (3..9), an ASCII name (10) and a name of 90 CJK
               letters (11, 279 bytes of UTF-8 - names of 260+ bytes skipped the list); typing a listed batch
               file into the command line is refused (no flag file, a message), the unlisted control
               runs. A standard user cannot write the real policy key: the Debug seam
               TC_PROBE_POLICIES_KEY points the program at HKCU\Software\TC445Probe\Explorer (created
               only when absent, removed afterwards).
    The probe's own values in HKCU\Environment are removed in finally (they must not exist before:
    REFUSED otherwise). The product key is exported, restored and verified.
    MUST run through tools\run_on_hidden_desktop.ps1. Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string]$Lib,
    [string[]]$Only
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$script:PolicyKeyCreated = $false
if (-not $Lib) { $Lib = Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

. $Lib
if (-not ('Env445' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class Env445
{
    [StructLayout(LayoutKind.Sequential)] struct PBI { public IntPtr ExitStatus; public IntPtr PebBaseAddress; public IntPtr Affinity; public IntPtr BasePriority; public IntPtr UniqueProcessId; public IntPtr InheritedFrom; }
    [StructLayout(LayoutKind.Sequential)] struct MBI { public IntPtr BaseAddress; public IntPtr AllocationBase; public uint AllocationProtect; public uint Align1; public IntPtr RegionSize; public uint State; public uint Protect; public uint Type; public uint Align2; }
    [DllImport("ntdll.dll")] static extern int NtQueryInformationProcess(IntPtr h, int cls, ref PBI pbi, int len, out int ret);
    [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool ReadProcessMemory(IntPtr h, IntPtr addr, byte[] buf, IntPtr size, out IntPtr read);
    [DllImport("kernel32.dll")] static extern IntPtr VirtualQueryEx(IntPtr h, IntPtr addr, out MBI mbi, IntPtr len);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, string l, uint flags, uint timeout, out IntPtr result);

    static IntPtr ReadPtr(IntPtr h, long addr)
    {
        byte[] b = new byte[8]; IntPtr r;
        if (!ReadProcessMemory(h, new IntPtr(addr), b, new IntPtr(8), out r)) throw new Exception("ReadProcessMemory " + Marshal.GetLastWin32Error());
        return new IntPtr(BitConverter.ToInt64(b, 0));
    }

    // the environment block of a 64-bit process (PEB->ProcessParameters->Environment), up to and
    // including its terminating empty string, as one string with NUL separators
    public static string ReadBlock(int pid)
    {
        IntPtr h = OpenProcess(0x0410, false, (uint)pid); // PROCESS_QUERY_INFORMATION | PROCESS_VM_READ
        if (h == IntPtr.Zero) throw new Exception("OpenProcess " + Marshal.GetLastWin32Error());
        try
        {
            PBI pbi = new PBI(); int ret;
            int st = NtQueryInformationProcess(h, 0, ref pbi, Marshal.SizeOf(typeof(PBI)), out ret);
            if (st != 0) throw new Exception("NtQueryInformationProcess 0x" + st.ToString("X"));
            IntPtr pp = ReadPtr(h, pbi.PebBaseAddress.ToInt64() + 0x20);
            IntPtr env = ReadPtr(h, pp.ToInt64() + 0x80);
            MBI m;
            if (VirtualQueryEx(h, env, out m, new IntPtr(Marshal.SizeOf(typeof(MBI)))) == IntPtr.Zero) throw new Exception("VirtualQueryEx " + Marshal.GetLastWin32Error());
            long avail = m.BaseAddress.ToInt64() + m.RegionSize.ToInt64() - env.ToInt64();
            if (avail > 8 * 1024 * 1024) avail = 8 * 1024 * 1024;
            byte[] buf = new byte[avail]; IntPtr rd;
            if (!ReadProcessMemory(h, env, buf, new IntPtr(avail), out rd)) throw new Exception("ReadProcessMemory env " + Marshal.GetLastWin32Error());
            int n = (int)rd.ToInt64();
            for (int i = 0; i + 3 < n; i += 2)
                if (buf[i] == 0 && buf[i + 1] == 0 && buf[i + 2] == 0 && buf[i + 3] == 0)
                    return Encoding.Unicode.GetString(buf, 0, i + 2);
            throw new Exception("the block has no end within " + n + " bytes");
        }
        finally { CloseHandle(h); }
    }
}
'@
}

$Root = $TempRoot + '\tc445'
$StartDir = $Root + '\start'
$Cjk = -join (1..90 | ForEach-Object { [char](0x4E00 + $_) })
$Emoji = [char]::ConvertFromUtf32(0x1F600)
$Vars = [ordered]@{
    'TC445_ASCII' = 'plain-value-445'
    'TC445_CJK'   = 'C:\tc445\' + $Cjk
    'TC445_MIXED' = 'voil' + [char]0x00E0 + ' ' + [char]0x20AC + ' ' + [char]0x0159 + ' ' + [char]0x03A9 + ' ' + $Emoji + ' ' + [char]0x4E2D
}
$NameRowName = 'TC445_' + [char]0x0158 + [char]0x00CD + 'ZEN' + [char]0x00CD + '_' + [char]0x4E2D + [char]0x6587
$NameRowValue = 'name-row-' + [char]0x6587
$EnvKeyPath = 'Environment'
$RegVal = 'reg-' + $Cjk.Substring(0, 20)

function Hex([string]$s, [int]$n = 12) {
    if ($null -eq $s) { return '<absent>' }
    $u = @($s.ToCharArray() | Select-Object -First $n | ForEach-Object { '{0:X4}' -f [int]$_ }) -join ' '
    return ("{0} units, '?' x{1}: {2}{3}" -f $s.Length, @($s.ToCharArray() | Where-Object { $_ -eq '?' }).Count, $u, $(if ($s.Length -gt $n) { ' ...' } else { '' }))
}
# the program's environment as a list of [name, value] pairs (names as stored, '=X:' entries kept)
function Read-ProgramEnv([int]$Id) {
    $block = [Env445]::ReadBlock($Id)
    $list = New-Object System.Collections.ArrayList
    foreach ($e in $block.Split([char]0)) {
        if ($e.Length -eq 0) { continue }
        $eq = $e.IndexOf('=', 1)
        if ($eq -lt 0) { [void]$list.Add(@($e, '')) } else { [void]$list.Add(@($e.Substring(0, $eq), $e.Substring($eq + 1))) }
    }
    return , $list
}
function Get-Var($List, [string]$Name, [switch]$ExactCase) {
    foreach ($p in $List) {
        if ($ExactCase) { if ([string]::Equals($p[0], $Name, [StringComparison]::Ordinal)) { return $p[1] } }
        elseif ([string]::Equals($p[0], $Name, [StringComparison]::OrdinalIgnoreCase)) { return $p[1] }
    }
    return $null
}
function Check-Var([string]$Case, $List, [string]$Name, [string]$Want) {
    $got = Get-Var $List $Name -ExactCase
    $ok = ($null -ne $got) -and [string]::Equals($got, $Want, [StringComparison]::Ordinal)
    $facts = 'got ' + (Hex $got)
    if (-not $ok) {
        $ci = Get-Var $List $Name
        $qname = @($List | Where-Object { $_[0] -like 'TC445_*' } | ForEach-Object { $_[0] }) -join ', '
        $facts += ("; want {0}; TC445_* names present: {1}" -f (Hex $Want), (Esc $qname))
        if ($null -eq $got -and $null -ne $ci) { $facts += '; present only under another case' }
    }
    Row $Case 'READ' (V $ok) $facts
}

$backup = Join-Path $env:TEMP 'tc445_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0; $id = 0
$envKey = $null
$probeRegNames = @('TC445_REG', 'TC445_BOTH', 'TC445_LATE')
try {
    $envKey = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($EnvKeyPath, $true)
    foreach ($n in $probeRegNames) { if ($null -ne $envKey.GetValue($n)) { $probeRegNames = @(); throw "REFUSED: HKCU\Environment already holds $n - not the probe's value, left alone" } }
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Reload Environment Variables' /t REG_DWORD /d 1 /f | Out-Null
    $envKey.SetValue('TC445_BOTH', 'registry', [Microsoft.Win32.RegistryValueKind]::String)
    Out ("env445_probe (feature 445) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; ACP {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, [Drv098f]::GetACP())
    Out ''

    foreach ($k in $Vars.Keys) { [Environment]::SetEnvironmentVariable($k, $Vars[$k], 'Process') }
    [Environment]::SetEnvironmentVariable($NameRowName, $NameRowValue, 'Process')
    [Environment]::SetEnvironmentVariable('TC445_BOTH', 'launcher', 'Process')
    [Environment]::SetEnvironmentVariable('TC445_LATE', 'launcher', 'Process')
    try {
        $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'T445', '-l', ('"{0}"' -f $StartDir), '-r', ('"{0}"' -f $StartDir), '-p', '1') -PassThru
    }
    finally {
        foreach ($k in $Vars.Keys) { [Environment]::SetEnvironmentVariable($k, $null, 'Process') }
        [Environment]::SetEnvironmentVariable($NameRowName, $null, 'Process')
        [Environment]::SetEnvironmentVariable('TC445_BOTH', $null, 'Process')
        [Environment]::SetEnvironmentVariable('TC445_LATE', $null, 'Process')
    }
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p; $id = $p.Id
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $id) -and (Get-Main $id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    [void][Drv098f]::Send((Get-Main $id), 0, 0, 0, 20000)
    Start-Sleep -Milliseconds 2500
    $fatal = Fatal-Win $id
    if ($fatal) { Row 'START' 'FATAL' 'FAIL' $fatal }

    $list = Read-ProgramEnv $id
    foreach ($k in $Vars.Keys) { Check-Var ($k.Substring(6)) $list $k $Vars[$k] }
    Check-Var 'NAME' $list $NameRowName $NameRowValue
    $both = Get-Var $list 'TC445_BOTH'
    Row 'KEEP' 'READ' (V ($both -ceq 'registry')) ("TC445_BOTH = '{0}' (registry 'registry', launcher 'launcher')" -f $both)

    # the refresh: a new registry value, the probe-owned TC445_BOTH removed from the registry
    $envKey.SetValue('TC445_REG', $RegVal, [Microsoft.Win32.RegistryValueKind]::String)
    $envKey.DeleteValue('TC445_BOTH', $false)
    $envKey.SetValue('TC445_LATE', 'registry', [Microsoft.Win32.RegistryValueKind]::String)
    $r = [IntPtr]::Zero
    $sent = [Env445]::SendMessageTimeoutW((Get-Main $id), 0x001A, [IntPtr]::Zero, 'Environment', 2, 15000, [ref]$r)
    Start-Sleep -Milliseconds 1500
    $list2 = Read-ProgramEnv $id
    foreach ($k in @('TC445_CJK', 'TC445_MIXED')) { Check-Var ('REGEN-' + $k.Substring(6)) $list2 $k $Vars[$k] }
    Check-Var 'REGEN-NAME' $list2 $NameRowName $NameRowValue
    Check-Var 'REGNEW' $list2 'TC445_REG' $RegVal
    $both2 = Get-Var $list2 'TC445_BOTH'
    Row 'REGDEL' 'READ' (V ($null -eq $both2)) ("TC445_BOTH after the refresh = {0} (SendMessageTimeout {1})" -f $(if ($null -eq $both2) { '<absent>' } else { "'" + $both2 + "'" }), $sent)
    $late = Get-Var $list2 'TC445_LATE'
    Row 'LATE' 'READ' (V ($late -ceq 'registry')) ("TC445_LATE (launcher 'launcher', added to the registry as 'registry' before the refresh) = '{0}'" -f $late)
    $fatal = Fatal-Win $id
    if ($fatal) { Row 'END' 'FATAL' 'FAIL' $fatal }
    Kill-Mine $id; $id = 0

    # POLICY (review 2 SHOULD 2, found on the way): the "Don't run specified Windows applications"
    # list (HKCU ...\Policies\Explorer\DisallowRun) is checked for a command typed into the command
    # line with its UTF-8 name. Entries: 1 = a name with r-caron (in ACP 1250), 2 = a name with CJK
    # letters, 3..9 = unused names, 10 = an ASCII name (before 445 the list loader read only the
    # entries with a one-character value name). Each listed batch file must be refused (no flag file,
    # a message); the control (an unlisted name) must run. A standard user cannot write the real
    # Policies key (access denied, measured): the Debug seam TC_PROBE_POLICIES_KEY (salamdr5.cpp,
    # LoadFromRegistry) points the program at the probe's own key HKCU\Software\TC445Probe\Explorer,
    # created only when absent and removed afterwards (NOT DRIVEN otherwise).
    if (Want 'POLICY') {
        $polPath = 'Software\TC445Probe\Explorer'
        $existingPol = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey('Software\TC445Probe', $false)
        if ($null -ne $existingPol) { $existingPol.Close(); Row 'POLICY' 'SETUP' 'NOT DRIVEN' 'HKCU\Software\TC445Probe exists - not the probe''s key, left alone' }
        else {
            $script:PolicyKeyCreated = $true
            $pk = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($polPath)
            $pk.SetValue('RestrictRun', 1, [Microsoft.Win32.RegistryValueKind]::DWord)
            $dk = $pk.CreateSubKey('RestrictRun')
            $polNames = [ordered]@{
                'OK'  = 'copy nul "pol-OK.flag"'
                'CZ'  = 'tc445' + [char]0x0159 + '.cmd'
                'CZUP' = 'TC445' + [char]0x0158 + '.CMD'
                'CJK' = 'tc445' + [char]0x4E2D + [char]0x6587 + '.cmd'
                'TEN' = 'tc445ten.cmd'
                'LONG' = 'tc445' + $Cjk + '.cmd'
                'NOLIST' = 'tc445nolist' + [char]0x4E2D + '.cmd'
                'SPACES' = '  tc445ten.cmd   '
            }
            $dk.SetValue('1', $polNames['CZ'], [Microsoft.Win32.RegistryValueKind]::String)
            $dk.SetValue('2', $polNames['CJK'], [Microsoft.Win32.RegistryValueKind]::String)
            foreach ($n in 3..9) { $dk.SetValue([string]$n, ('tc445unused' + $n + '.cmd'), [Microsoft.Win32.RegistryValueKind]::String) }
            $dk.SetValue('10', $polNames['TEN'], [Microsoft.Win32.RegistryValueKind]::String)
            $dk.SetValue('11', $polNames['LONG'], [Microsoft.Win32.RegistryValueKind]::String)
            $dk.SetValue('12', 'cmd.exe', [Microsoft.Win32.RegistryValueKind]::String)
            $dk.Close(); $pk.Close()
            foreach ($k in @($polNames.Keys | Where-Object { $_ -ne 'OK' -and $_ -ne 'CZUP' -and $_ -ne 'SPACES' })) {
                [IO.File]::WriteAllText($LP + $StartDir + '\' + $polNames[$k], ("@type nul > pol-{0}.flag`r`n" -f $k), (New-Object Text.ASCIIEncoding))
            }
            & reg.exe add "$RegKey\Settings\Configuration" /v 'Command Line' /t REG_DWORD /d 1 /f | Out-Null
            [Environment]::SetEnvironmentVariable('TC_PROBE_POLICIES_KEY', $polPath, 'Process')
            try { $p3 = Start-Process -FilePath $Exe -ArgumentList @('-t', 'T445', '-l', ('"{0}"' -f $StartDir), '-r', ('"{0}"' -f $StartDir), '-p', '1') -PassThru }
            finally { [Environment]::SetEnvironmentVariable('TC_PROBE_POLICIES_KEY', $null, 'Process') }
            [void]$Started.Add($p3.Id); [void]$p3.Handle; $script:Procs[$p3.Id] = $p3; $id = $p3.Id
            $sw = [Diagnostics.Stopwatch]::StartNew()
            while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $id) -and (Get-Main $id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
            if ((Get-Main $id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window (POLICY rows)' }
            try { [void]$p3.WaitForInputIdle(30000) } catch { }
            [void][Drv098f]::Send((Get-Main $id), 0, 0, 0, 20000)
            Start-Sleep -Milliseconds 2500
            $main = Get-Main $id
            $findCombo = { @([Drv098f]::Kids($main) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 955 -and [Drv098f]::Cls($_) -eq 'ComboBox' }) | Select-Object -First 1 }
            $cb = & $findCombo
            if (-not $cb) { Post-Cmd $main 745; Start-Sleep -Milliseconds 800; $cb = & $findCombo }
            $ed = $null
            if ($cb) { $ed = @([Drv098f]::Kids($cb) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' }) | Select-Object -First 1 }
            if (-not $ed) { Row 'POLICY' 'RUN' 'NOT DRIVEN' 'the command line (ComboBox id 955 and its edit) was not found' }
            else {
                foreach ($k in $polNames.Keys) {
                    $flag = $StartDir + '\pol-' + $k + '.flag'
                    $r = [IntPtr]::Zero
                    [void][Env445]::SendMessageTimeoutW($ed, 0x000C, [IntPtr]::Zero, $polNames[$k], 0, 5000, [ref]$r)
                    [void][Drv098f]::PostMessageW($ed, 0x0102, [IntPtr]13, [IntPtr]1)   # Enter
                    $sw = [Diagnostics.Stopwatch]::StartNew()
                    while ($sw.Elapsed.TotalSeconds -lt 10 -and -not [IO.File]::Exists($LP + $flag)) { Start-Sleep -Milliseconds 200 }
                    $made = [IO.File]::Exists($LP + $flag)
                    $wins = @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })
                    $descs = @($wins | ForEach-Object { WinDesc $_ })
                    $refusal = @($wins | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::Txt($_) -eq 'Restrictions' }).Count -gt 0
                    foreach ($w in $wins) { Close-Win $w }
                    $shells = @()
                    foreach ($c in @(Get-CimInstance Win32_Process -Filter "ParentProcessId=$id" -ErrorAction SilentlyContinue)) {
                        $shells += ($c.Name + ' ' + $c.CommandLine)
                        if ($c.Name -ieq 'cmd.exe' -or $c.Name -ieq 'conhost.exe') { try { Stop-Process -Id $c.ProcessId -Force -ErrorAction Stop } catch { } }
                    }
                    if ($shells.Count) { $descs += ('child processes: ' + (Esc ($shells -join ' ; '))) }
                    if ($k -eq 'OK' -and -not $made) { $descs += ('flag files in the fixture: ' + (@([IO.Directory]::GetFiles($LP + $Root, '*.flag', 'AllDirectories')) -join ', ')) }
                    Start-Sleep -Milliseconds 500
                    if ($k -eq 'OK' -or $k -eq 'NOLIST') { $ok = (-not $made) -and $refusal -and ($shells.Count -eq 0) } else { $ok = (-not $refusal) -and ($shells.Count -gt 0) }
                    $facts = ("typed {0}; flag created: {1}; windows: {2}" -f (Esc $polNames[$k]), $made, $(if ($descs.Count) { $descs -join ' || ' } else { 'none' }))
                    Row ('POLICY-' + $k) 'RUN' (V $ok) $facts
                }
            }
            Kill-Mine $id; $id = 0
        }
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace); $nf = 1 }
finally {
    foreach ($q in @($Started)) {
        foreach ($c in @(Get-CimInstance Win32_Process -Filter "ParentProcessId=$q" -ErrorAction SilentlyContinue)) {
            if ($c.Name -ieq 'cmd.exe' -or $c.Name -ieq 'conhost.exe') { try { Stop-Process -Id $c.ProcessId -Force -ErrorAction Stop } catch { } }
        }
        if (Test-Alive $q) { Stop-Process -Id $q -Force }
    }
    if ($script:PolicyKeyCreated) {
        [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKeyTree('Software\TC445Probe', $false)
        $gone = $null -eq [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey('Software\TC445Probe', $false)
        Out ("HKCU\Software\TC445Probe (created by the probe) removed: {0}" -f $gone)
    }
    Start-Sleep -Milliseconds 600
    if ($null -ne $envKey) {
        foreach ($n in $probeRegNames) { $envKey.DeleteValue($n, $false) }
        $left = @($probeRegNames | Where-Object { $null -ne $envKey.GetValue($_) })
        Out ("HKCU\Environment: probe values left {0}" -f $left.Count)
        $envKey.Close()
    }
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf += @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
