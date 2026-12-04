# f3common450.ps1 - helpers shared by f3probe450.ps1 and f3pair450.ps1 (feature 450).
# Dot-source it after setting $Work (and $Exe for the default of Start-App).

Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public static class F3p
{
    public delegate bool EnumProc(IntPtr hWnd, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr parent, EnumProc cb, IntPtr l);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint msg, IntPtr w, IntPtr l);
    public static string Cls(IntPtr h) { var s = new StringBuilder(256); GetClassNameW(h, s, 256); return s.ToString(); }
    public static string Txt(IntPtr h) { var s = new StringBuilder(1024); GetWindowTextW(h, s, 1024); return s.ToString(); }
    public static List<IntPtr> Top(uint pid)
    {
        var l = new List<IntPtr>();
        EnumWindows(delegate(IntPtr h, IntPtr p) { uint q; GetWindowThreadProcessId(h, out q); if (q == pid) l.Add(h); return true; }, IntPtr.Zero);
        return l;
    }
    public static List<IntPtr> Kids(IntPtr parent)
    {
        var l = new List<IntPtr>();
        EnumChildWindows(parent, delegate(IntPtr h, IntPtr p) { l.Add(h); return true; }, IntPtr.Zero);
        return l;
    }
}
'@

$MainClass = 'TandemCommanderMainWindowVer01'
$CM_VIEW = 742
$RegKey = 'HKCU\Software\Tandem Commander'
$Fixtures = Join-Path $Work 'fx'
$EventsFile = Join-Path $Work 'f3events.json'
$script:Events = New-Object System.Collections.ArrayList
$script:Failed = $false

function Write-Check([string]$name, [bool]$ok, [string]$detail) {
    if (-not $ok) { $script:Failed = $true }
    Write-Host ("CHECK {0}: {1} {2}" -f $name, ($(if ($ok) { 'PASS' } else { 'FAIL' })), $detail)
}
function Get-Main([int]$TargetPid) {
    foreach ($h in [F3p]::Top([uint32]$TargetPid)) { if ([F3p]::Cls($h) -eq $MainClass) { return $h } }
    return [IntPtr]::Zero
}
function Get-Viewers([int]$TargetPid) {
    $out = @()
    foreach ($h in [F3p]::Top([uint32]$TargetPid)) {
        if (-not [F3p]::IsWindowVisible($h)) { continue }
        $c = [F3p]::Cls($h)
        # Windows 11 (build 26300) gives every GUI process two visible 'UAC ... Input Indicator' windows
        if ($c -eq $MainClass -or $c -eq '#32770' -or $c -like 'tooltips*' -or $c -like 'UAC*Input*Indicator*') { continue }
        $out += $h
    }
    return @($out)
}
function Get-Dialogs([int]$TargetPid) {
    $out = @()
    foreach ($h in [F3p]::Top([uint32]$TargetPid)) {
        if ([F3p]::IsWindowVisible($h) -and [F3p]::Cls($h) -eq '#32770') { $out += $h }
    }
    return @($out)
}
function Get-EngineProcs([int]$TargetPid) {
    $all = @(Get-CimInstance Win32_Process -Filter "Name='msedgewebview2.exe'" -ErrorAction SilentlyContinue)
    if ($all.Count -eq 0) { return @() }
    $ours = @($all | Where-Object { $_.ParentProcessId -eq $TargetPid })
    $ids = @($ours | ForEach-Object { $_.ProcessId })
    for ($i = 0; $i -lt 4; $i++) {
        $more = @($all | Where-Object { $ids -contains $_.ParentProcessId -and $ids -notcontains $_.ProcessId })
        if ($more.Count -eq 0) { break }
        $ours += $more
        $ids = @($ours | ForEach-Object { $_.ProcessId })
    }
    return @($ours)
}
function Show-Engine([int]$TargetPid, [string]$label) {
    $p = @(Get-EngineProcs $TargetPid)
    $desc = @($p | ForEach-Object {
            $t = 'browser'
            if ($_.CommandLine -match '--type=([a-z-]+)') { $t = $Matches[1] }
            "{0}:{1}" -f $_.ProcessId, $t
        }) | Sort-Object
    Write-Host ("  [{0}] {1} engine processes: {2}" -f $label, $p.Count, ($desc -join ', '))
    return , $p
}
function New-Fixtures {
    New-Item -ItemType Directory -Force $Fixtures | Out-Null
    Get-ChildItem -LiteralPath $Fixtures -File | Remove-Item -Force
    $utf8 = New-Object System.Text.UTF8Encoding($false)
    [IO.File]::WriteAllText((Join-Path $Fixtures 'a.txt'), "alpha`r`nline two`r`n", $utf8)
    [IO.File]::WriteAllText((Join-Path $Fixtures 'b.txt'), "beta`r`n", $utf8)
    [IO.File]::WriteAllText((Join-Path $Fixtures 'c.md'), "# Heading`r`n`r`nA [link](https://example.org/).`r`n`r`n``````c`r`nint x = 1;`r`n```````r`n", $utf8)
}
function Start-App([string]$ExePath = $Exe, [string]$Title = 'F3PROBE450') {
    $a = @('-t', $Title, '-l', ('"{0}"' -f $Fixtures), '-r', ('"{0}"' -f $Fixtures))
    $p = Start-Process -FilePath $ExePath -ArgumentList $a -PassThru
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 30 -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 150 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) {
        # e.g. a start-up message box (a stale language module): never leave the instance behind
        Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
        throw 'main window did not appear'
    }
    Start-Sleep -Seconds 2
    return $p.Id
}
# Ends the probe instance without letting it save its configuration (see the description),
# then its engine (the browser process exits with its host; any left is ended too).
function Stop-App([int]$TargetPid) {
    $engine = @(Get-EngineProcs $TargetPid)
    Stop-Process -Id $TargetPid -Force -ErrorAction SilentlyContinue
    for ($i = 0; $i -lt 25; $i++) {
        Start-Sleep -Milliseconds 400
        $left = @($engine | Where-Object { Get-Process -Id $_.ProcessId -ErrorAction SilentlyContinue })
        if ($left.Count -eq 0) { return }
    }
    foreach ($e in $engine) { Stop-Process -Id $e.ProcessId -Force -ErrorAction SilentlyContinue }
}
function Select-Item([int]$TargetPid, [string]$fileName) {
    $m = Get-Main $TargetPid
    $lists = @([F3p]::Kids($m) | Where-Object { [F3p]::Cls($_) -eq 'SalamanderItemsBox' -and [F3p]::IsWindowVisible($_) })
    if ($lists.Count -eq 0) { throw 'panel list window not found' }
    $names = @(Get-ChildItem -LiteralPath $Fixtures -File | Sort-Object Name | ForEach-Object { $_.Name })
    $idx = [array]::IndexOf($names, $fileName)
    if ($idx -lt 0) { throw "fixture $fileName missing" }
    foreach ($l in $lists) {
        [void][F3p]::PostMessageW($l, 0x0100, [IntPtr]0x24, [IntPtr]1)          # Home
        [void][F3p]::PostMessageW($l, 0x0101, [IntPtr]0x24, [IntPtr]0xC0000001)
    }
    Start-Sleep -Milliseconds 250
    for ($i = 0; $i -le $idx; $i++) {
        # the first Down moves from ".." to the first file
        foreach ($l in $lists) {
            [void][F3p]::PostMessageW($l, 0x0100, [IntPtr]0x28, [IntPtr]1)
            [void][F3p]::PostMessageW($l, 0x0101, [IntPtr]0x28, [IntPtr]0xC0000001)
        }
        Start-Sleep -Milliseconds 25
    }
    Start-Sleep -Milliseconds 300
}
# Posts F3 (CM_VIEW) on the file and waits for a new viewer window; records the F3 time.
function Invoke-View([int]$TargetPid, [string]$fileName, [string]$label) {
    Select-Item $TargetPid $fileName
    $before = @(Get-Viewers $TargetPid)
    $kind = if ($fileName -like '*.md') { 'md' } else { 'code' }
    $t = [DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()
    [void][F3p]::PostMessageW((Get-Main $TargetPid), 0x0111, [IntPtr]$CM_VIEW, [IntPtr]::Zero)
    [void]$script:Events.Add([ordered]@{ label = $label; kind = $kind; t_ms = $t })
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 20) {
        Start-Sleep -Milliseconds 40
        $now = @(Get-Viewers $TargetPid | Where-Object { $before -notcontains $_ })
        if ($now.Count -gt 0) {
            Write-Host ("  F3 {0} ({1}): window after {2} ms" -f $fileName, $label, [int]$sw.Elapsed.TotalMilliseconds)
            return $now[0]
        }
    }
    Write-Check "window $label" $false "no viewer window within 20 s"
    return [IntPtr]::Zero
}
function Test-NoDialog([int]$TargetPid, [string]$label) {
    $d = @(Get-Dialogs $TargetPid)
    $texts = @($d | ForEach-Object { [F3p]::Txt($_) })
    Write-Check "no dialog $label" ($d.Count -eq 0) ($texts -join ' | ')
    foreach ($h in $d) { [void][F3p]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }
}
function Close-Viewers([int]$TargetPid) {
    foreach ($h in Get-Viewers $TargetPid) { [void][F3p]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }
    for ($i = 0; $i -lt 20; $i++) { Start-Sleep -Milliseconds 250; if (@(Get-Viewers $TargetPid).Count -eq 0) { return } }
}
$PluginCfg = 'HKCU:\Software\Tandem Commander\Settings\Plugins Configuration'
function Get-KeepReady {
    $r = @{}
    foreach ($p in 'CODEVIEW', 'MDVIEW') {
        $v = Get-ItemProperty -LiteralPath "$PluginCfg\$p" -Name KeepReady -ErrorAction SilentlyContinue
        $r[$p] = if ($v) { [int]$v.KeepReady } else { $null }
    }
    return $r
}
function Set-KeepReady($values) {
    foreach ($p in 'CODEVIEW', 'MDVIEW') {
        if ($null -eq $values[$p]) {
            Remove-ItemProperty -LiteralPath "$PluginCfg\$p" -Name KeepReady -ErrorAction SilentlyContinue
        }
        else {
            # never New-Item -Force here: on an existing registry key it drops the key's values
            if (-not (Test-Path -LiteralPath "$PluginCfg\$p")) { New-Item -Path "$PluginCfg\$p" | Out-Null }
            Set-ItemProperty -LiteralPath "$PluginCfg\$p" -Name KeepReady -Value ([int]$values[$p]) -Type DWord
        }
    }
}
# Without a keeper the engine ends when the last viewer closes, and the next engine overwrites
# the net-log: keep each finished one as netlog.<n>.json (netlog450.py reads them all).
function Save-NetlogIfEngineGone([int]$TargetPid, [int]$n) {
    for ($i = 0; $i -lt 20; $i++) {
        if (@(Get-EngineProcs $TargetPid).Count -eq 0) { break }
        Start-Sleep -Milliseconds 250
    }
    if (@(Get-EngineProcs $TargetPid).Count -gt 0) { return }
    $src = Join-Path $Work 'netlog.json'
    if (Test-Path -LiteralPath $src) { Copy-Item -LiteralPath $src (Join-Path $Work ("netlog.{0}.json" -f $n)) -Force }
}
function Get-RegHash([string]$file) {
    & reg.exe export $RegKey $file /y | Out-Null
    return (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash
}

