<#
.SYNOPSIS
    Feature 534 - the installer refuses to replace a newer installation with an older one.
    Per user only, never elevated. MUST run through tools\run_on_hidden_desktop.ps1.
.DESCRIPTION
    Generates probe installers "TC534 Probe" of the versions 0.9.0 and 0.10.0 from the real
    setup\tandemcommander.iss: only the identity, the version, the output and the payload are
    replaced, [Languages], [CustomMessages] and [Code] are the real ones.
      D1 fresh 0.9.0            D2 update to 0.10.0 (numbers, not text)
      D3 silent downgrade       D4 the same without /SUPPRESSMSGBOXES: no window waits
      D5 same version again     D6 interactive downgrade, every language: a message, then exit
      D7 program file gone: the older version installs (nothing to downgrade)
      D8 after an uninstall the older version installs
      N1 NOT DRIVEN: the same for all users (needs elevation)
.PARAMETER Iss     the installer script to test
.PARAMETER Result  the result file
#>
param([Parameter(Mandatory = $true)][string]$Iss, [Parameter(Mandatory = $true)][string]$Result)
$ErrorActionPreference = 'Stop'
$Iss = (Resolve-Path -LiteralPath $Iss).Path
$Iscc = Join-Path $env:ProgramFiles 'Inno Setup 7\ISCC.exe'
if (-not (Test-Path -LiteralPath $Iscc)) { Write-Host 'NOT RUN: ISCC.exe not found'; exit 99 }
$Work = Join-Path ([IO.Path]::GetFullPath($env:TEMP)) 'tc534probe'
$Guid = '{7A1D4F0E-534B-4C5A-9E21-3C0FFEE53400}'
$Key = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\' + $Guid + '_is1'
$App = Join-Path $env:LOCALAPPDATA 'Programs\TC534 Probe'
$Utf8 = New-Object System.Text.UTF8Encoding($true)
$Lines = New-Object System.Collections.Generic.List[string]
$script:Fails = 0
function Out([string]$s) { Write-Host $s; [void]$Lines.Add($s) }
function Row([string]$c, [bool]$ok, [string]$f) { if (-not $ok) { $script:Fails++ }; Out ('{0,-10} {1,-5} {2}' -f $c, $(if ($ok) { 'PASS' } else { 'FAIL' }), $f) }
Add-Type -TypeDefinition @'
using System; using System.Collections.Generic; using System.Runtime.InteropServices; using System.Text;
public static class W534 {
    delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc cb, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr p, EnumProc cb, IntPtr l);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    static string T(IntPtr h) { var s = new StringBuilder(2000); GetWindowTextW(h, s, 2000); return s.ToString(); }
    public static IntPtr Find(uint[] pids, out string text) {
        IntPtr found = IntPtr.Zero; string all = "";
        EnumWindows((h, x) => { uint p; GetWindowThreadProcessId(h, out p);
            var c = new StringBuilder(100); GetClassNameW(h, c, 100);
            if (Array.IndexOf(pids, p) >= 0 && IsWindowVisible(h) && c.ToString() != "TApplication" && !c.ToString().StartsWith("UAC_") && found == IntPtr.Zero) {
                found = h; all = c + "|" + T(h);
                EnumChildWindows(h, (k, y) => { var t = T(k); if (t != "") all += "|" + t; return true; }, IntPtr.Zero); }
            return true; }, IntPtr.Zero);
        text = all; return found; }
}
'@
function Compile([string]$Version) {
    $dir = Join-Path $Work $Version
    [void](New-Item -ItemType Directory -Force -Path $dir)
    [IO.File]::WriteAllText((Join-Path $dir 'payload.txt'), $Version)
    $out = New-Object System.Collections.Generic.List[string]; $sec = ''
    foreach ($l in ([IO.File]::ReadAllText($Iss) -split "`r?`n")) {
        if ($l -match '^\[([A-Za-z]+)\]') { $sec = $Matches[1]; if ($sec -eq 'Files') { $out.Add('[Files]'); $out.Add('Source: "' + $dir + '\payload.txt"; DestDir: "{app}"; Flags: ignoreversion') } }
        if ($sec -in 'Files', 'Icons', 'Run') { continue }
        if ($l -match '^#define MyAppName ') { $l = '#define MyAppName "TC534 Probe"' }
        elseif ($l -match '^#define MyAppVersion ') { $l = '#define MyAppVersion "' + $Version + '"' }
        elseif ($l -match '^#define MyAppExeName ') { $l = '#define MyAppExeName "payload.txt"' }
        elseif ($l -match '^AppId=') { $l = 'AppId={' + $Guid }
        elseif ($l -match '^SetupIconFile=') { $l = 'SetupIconFile=' + (Join-Path (Split-Path $Iss) 'setup.ico'); if (-not (Test-Path (Join-Path (Split-Path $Iss) 'setup.ico'))) { continue } }
        elseif ($l -match '^OutputDir=') { $l = 'OutputDir=' + $dir }
        elseif ($l -match '^OutputBaseFilename=') { $l = 'OutputBaseFilename=tc534probe-setup' }
        $out.Add($l)
    }
    [IO.File]::WriteAllLines((Join-Path $dir 'p.iss'), $out, $Utf8)
    return Start-Process -FilePath $Iscc -ArgumentList ('/Q "' + $dir + '\p.iss"') -PassThru -WindowStyle Hidden -RedirectStandardOutput "$dir\iscc.txt" -RedirectStandardError "$dir\iscc_err.txt"
}
# runs a setup; a window that appears is recorded and closed; returns the exit code and its text
function Run([string]$Version, [string]$Switches, [int]$Seconds = 40) {
    $log = Join-Path $Work 'run.log'; Remove-Item $log -ErrorAction SilentlyContinue
    $p = Start-Process -FilePath (Join-Path $Work "$Version\tc534probe-setup.exe") -ArgumentList ($Switches + ' /CURRENTUSER /LOG="' + $log + '"') -PassThru
    [void]$p.Handle; $win = ''; $sw = [Diagnostics.Stopwatch]::StartNew()
    while (-not $p.HasExited -and $sw.Elapsed.TotalSeconds -lt $Seconds) {
        $ids = [uint32[]]@(@($p.Id) + @(Get-CimInstance Win32_Process -Filter "ParentProcessId=$($p.Id)" | ForEach-Object { $_.ProcessId }))
        $t = ''; $h = [W534]::Find($ids, [ref]$t)
        if ($h -ne [IntPtr]::Zero) { if (-not $win) { Start-Sleep -Milliseconds 200; [void][W534]::Find($ids, [ref]$t); $win = $t }; [void][W534]::PostMessageW($h, 0x10, [IntPtr]::Zero, [IntPtr]::Zero) }
        Start-Sleep -Milliseconds 80
    }
    $code = if ($p.HasExited) { $p.ExitCode } else { & taskkill.exe /T /F /PID $p.Id | Out-Null; 'TIMEOUT' }
    $why = if (Test-Path $log) { (Select-String -LiteralPath $log -Pattern 'Feature 534' | ForEach-Object { $_.Line.Substring(26) }) -join '; ' } else { '' }
    return [pscustomobject]@{ Code = $code; Win = $win; Why = $why }
}
function Installed { $k = Get-ItemProperty -LiteralPath $Key -ErrorAction SilentlyContinue; $f = Join-Path $App 'payload.txt'
    return ('{0}/{1}' -f $(if ($k) { $k.DisplayVersion } else { '-' }), $(if (Test-Path $f) { [IO.File]::ReadAllText($f) } else { '-' })) }
function Uninstall { $u = Join-Path $App 'unins000.exe'
    if (Test-Path $u) { Start-Process $u '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -Wait
        for ($i = 0; $i -lt 50 -and (Test-Path $Key); $i++) { Start-Sleep -Milliseconds 100 } } }
$S = '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART'
try {
    if (Test-Path $Key) { Uninstall }
    $c = @((Compile '0.9.0'), (Compile '0.10.0')); $c | Wait-Process -Timeout 100
    foreach ($v in '0.9.0', '0.10.0') { if (-not (Test-Path "$Work\$v\tc534probe-setup.exe")) { throw ("ISCC $v`: " + [IO.File]::ReadAllText("$Work\$v\iscc_err.txt") + [IO.File]::ReadAllText("$Work\$v\iscc.txt")) } }
    $r = Run '0.9.0' $S;  $i = Installed; Row 'D1' ($r.Code -eq 0 -and $i -eq '0.9.0/0.9.0') "fresh 0.9.0: exit $($r.Code), installed $i"
    $r = Run '0.10.0' $S; $i = Installed; Row 'D2' ($r.Code -eq 0 -and $i -eq '0.10.0/0.10.0') "update to 0.10.0: exit $($r.Code), installed $i"
    $r = Run '0.9.0' $S;  $i = Installed; Row 'D3' ($r.Code -eq 1 -and $i -eq '0.10.0/0.10.0' -and -not $r.Win) "silent downgrade: exit $($r.Code), installed $i, window '$($r.Win)', log '$($r.Why)'"
    [void](Run '0.10.0' $S)
    $r = Run '0.9.0' '/VERYSILENT /NORESTART' 15; $i = Installed; Row 'D4' ($r.Code -eq 1 -and $i -eq '0.10.0/0.10.0' -and -not $r.Win) "without /SUPPRESSMSGBOXES: exit $($r.Code), installed $i, window '$($r.Win)'"
    $r = Run '0.10.0' $S; $i = Installed; Row 'D5' ($r.Code -eq 0 -and $i -eq '0.10.0/0.10.0') "same version again: exit $($r.Code), installed $i"
    $seen = @{}
    foreach ($lang in 'english', 'czech', 'dutch', 'french', 'german', 'hungarian', 'slovak', 'spanish') {
        $r = Run '0.9.0' "/LANG=$lang" 15; $i = Installed
        $seen[$r.Win] = 1
        Row "D6 $lang" ($r.Code -eq 1 -and $i -eq '0.10.0/0.10.0' -and $r.Win -match '0\.10\.0' -and $r.Win -match '0\.9\.0') "exit $($r.Code), installed $i, '$($r.Win)'"
    }
    Row 'D6 all' ($seen.Count -eq 8) "$($seen.Count) different texts"
    Remove-Item (Join-Path $App 'payload.txt') -ErrorAction SilentlyContinue
    $r = Run '0.9.0' $S;  $i = Installed; Row 'D7' ($r.Code -eq 0 -and $i -eq '0.9.0/0.9.0') "program file gone: exit $($r.Code), installed $i, log '$($r.Why)'"
    [void](Run '0.10.0' $S); Uninstall
    $r = Run '0.9.0' $S;  $i = Installed; Row 'D8' ($r.Code -eq 0 -and $i -eq '0.9.0/0.9.0') "after an uninstall: exit $($r.Code), installed $i"
    Out 'N1         NOT DRIVEN  the same for an installation for all users (needs elevation)'
}
catch { Row 'ERROR' $false ($_.Exception.Message + ' @ ' + $_.InvocationInfo.ScriptLineNumber) }
finally {
    Uninstall
    if (Test-Path $Key) { Row 'CLEAN' $false 'the probe installation is still registered' }
    if (Test-Path -LiteralPath $Work) { Remove-Item -LiteralPath $Work -Recurse -Force -ErrorAction SilentlyContinue }
}
Out ('TOTAL: {0} FAIL' -f $script:Fails)
[IO.File]::WriteAllLines($Result, $Lines, $Utf8)
exit $script:Fails
