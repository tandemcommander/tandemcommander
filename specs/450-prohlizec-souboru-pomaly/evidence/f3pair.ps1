param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Work
)
$ErrorActionPreference = 'Stop'

Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public static class Mdp
{
    public delegate bool EnumProc(IntPtr hWnd, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr parent, EnumProc cb, IntPtr l);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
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
$Fixtures = Join-Path $Work 'fx'

function Get-Main([int]$TargetPid) {
    foreach ($h in [Mdp]::Top([uint32]$TargetPid)) { if ([Mdp]::Cls($h) -eq $MainClass) { return $h } }
    return [IntPtr]::Zero
}
function Get-AnyViewer([int]$TargetPid) {
    $out = @()
    foreach ($h in [Mdp]::Top([uint32]$TargetPid)) {
        if (-not [Mdp]::IsWindowVisible($h)) { continue }
        if ([Mdp]::Cls($h) -eq $MainClass) { continue }
        if ([Mdp]::Cls($h) -eq '#32770') { continue }
        $out += $h
    }
    return @($out)
}
function Get-EngineProcs([int]$TargetPid) {
    $all = @(Get-CimInstance Win32_Process -Filter "Name='msedgewebview2.exe'" -ErrorAction SilentlyContinue)
    if ($all.Count -eq 0) { return @() }
    $ours = @($all | Where-Object { $_.ParentProcessId -eq $TargetPid })
    $ourIds = @($ours | ForEach-Object { $_.ProcessId })
    for ($i = 0; $i -lt 4; $i++) {
        $more = @($all | Where-Object { $ourIds -contains $_.ParentProcessId -and $ourIds -notcontains $_.ProcessId })
        if ($more.Count -eq 0) { break }
        $ours += $more
        $ourIds = @($ours | ForEach-Object { $_.ProcessId })
    }
    return @($ours)
}
function Show-Engine([int]$TargetPid, [string]$label) {
    $p = @(Get-EngineProcs $TargetPid)
    $desc = @($p | ForEach-Object {
        $t = 'browser'
        if ($_.CommandLine -match '--type=([a-z-]+)') { $t = $Matches[1] }
        if ($_.CommandLine -match '--utility-sub-type=([A-Za-z._-]+)') { $t += '/' + ($Matches[1] -replace '^.*\.', '') }
        "{0}:{1}" -f $_.ProcessId, $t
    }) | Sort-Object
    Write-Host ("  [{0}] {1} engine processes: {2}" -f $label, $p.Count, ($desc -join ', '))
    return @($p | ForEach-Object { $_.ProcessId })
}
function Start-App([string]$tag) {
    $a = @('-t', $tag, '-l', ('"{0}"' -f $Fixtures), '-r', ('"{0}"' -f $Fixtures))
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 30 -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 150 }
    Start-Sleep -Seconds 3
    return $p.Id
}
function Stop-App([int]$TargetPid) {
    $m = Get-Main $TargetPid
    if ($m -ne [IntPtr]::Zero) { [void][Mdp]::PostMessageW($m, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }
    for ($i = 0; $i -lt 25; $i++) {
        Start-Sleep -Milliseconds 400
        if (-not (Get-Process -Id $TargetPid -ErrorAction SilentlyContinue)) { return }
    }
    Stop-Process -Id $TargetPid -Force -ErrorAction SilentlyContinue
}
function Open-File([int]$TargetPid, [string]$fileName) {
    $m = Get-Main $TargetPid
    $lists = @([Mdp]::Kids($m) | Where-Object { [Mdp]::Cls($_) -eq 'SalamanderItemsBox' -and [Mdp]::IsWindowVisible($_) })
    if ($lists.Count -eq 0) { throw 'panel list window not found' }
    $names = @(Get-ChildItem -LiteralPath $Fixtures -File | Sort-Object Name | ForEach-Object { $_.Name })
    $idx = [array]::IndexOf($names, $fileName)
    foreach ($l in $lists) {
        [void][Mdp]::PostMessageW($l, 0x0100, [IntPtr]0x24, [IntPtr]1)
        [void][Mdp]::PostMessageW($l, 0x0101, [IntPtr]0x24, [IntPtr]0xC0000001)
    }
    Start-Sleep -Milliseconds 300
    for ($i = 0; $i -le $idx; $i++) {
        foreach ($l in $lists) {
            [void][Mdp]::PostMessageW($l, 0x0100, [IntPtr]0x28, [IntPtr]1)
            [void][Mdp]::PostMessageW($l, 0x0101, [IntPtr]0x28, [IntPtr]0xC0000001)
        }
        Start-Sleep -Milliseconds 25
    }
    Start-Sleep -Milliseconds 400
    $before = @(Get-AnyViewer $TargetPid).Count
    $sw = [Diagnostics.Stopwatch]::StartNew()
    [void][Mdp]::PostMessageW((Get-Main $TargetPid), 0x0111, [IntPtr]$CM_VIEW, [IntPtr]::Zero)
    while ($sw.Elapsed.TotalSeconds -lt 25) {
        Start-Sleep -Milliseconds 50
        $now = @(Get-AnyViewer $TargetPid)
        if ($now.Count -gt $before) {
            Write-Host ("  F3 {0}: window after {1} ms, title '{2}' at {3:HH:mm:ss.fff}" -f $fileName, [int]$sw.Elapsed.TotalMilliseconds, [Mdp]::Txt($now[0]), (Get-Date))
            return $now[0]
        }
    }
    Write-Host "  F3 ${fileName}: NO WINDOW"
    return [IntPtr]::Zero
}
function Close-Viewers([int]$TargetPid) {
    foreach ($h in Get-AnyViewer $TargetPid) { [void][Mdp]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }
    for ($i = 0; $i -lt 15; $i++) { Start-Sleep -Milliseconds 300; if (@(Get-AnyViewer $TargetPid).Count -eq 0) { return } }
}


function Get-Dialogs([int]$TargetPid) {
    $out = @()
    foreach ($h in [Mdp]::Top([uint32]$TargetPid)) { if ([Mdp]::IsWindowVisible($h) -and [Mdp]::Cls($h) -eq '#32770') { $out += [Mdp]::Txt($h) } }
    return @($out)
}
function Check([int]$p, [string]$label) {
    $v = @(Get-AnyViewer $p).Count; $d = @(Get-Dialogs $p)
    Write-Host ("  [{0}] viewers={1} dialogs={2} {3}" -f $label, $v, $d.Count, ($d -join '|'))
}
$base = $env:WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS
$extra = $env:PAIR_EXTRA
Write-Host "pair probe: order=$env:PAIR_ORDER"
$first = if ($env:PAIR_ORDER -eq 'new-first') { $extra } else { '' }
$second = if ($env:PAIR_ORDER -eq 'new-first') { '' } else { $extra }
if ($first) { $env:WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS = $first } else { Remove-Item Env:WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS -ErrorAction SilentlyContinue }
$pa = Start-App 'PAIRA'
[void](Open-File $pa 'a.txt'); Start-Sleep -Seconds 4; Check $pa 'A after F3'
[void](Show-Engine $pa 'A')
if ($second) { $env:WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS = $second } else { Remove-Item Env:WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS -ErrorAction SilentlyContinue }
$pb = Start-App 'PAIRB'
[void](Open-File $pb 'b.txt'); Start-Sleep -Seconds 5; Check $pb 'B after F3'
[void](Show-Engine $pb 'B')
Close-Viewers $pa; Start-Sleep 1
[void](Open-File $pa 'a.txt'); Start-Sleep -Seconds 4; Check $pa 'A second F3'
Stop-App $pb; Stop-App $pa; Start-Sleep 2
Write-Host "done"
