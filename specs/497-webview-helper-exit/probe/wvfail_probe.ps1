<#
.SYNOPSIS
    Probe of the WebView2 process-failure handling of the Code Viewer and the Markdown Viewer
    (backlog item a-webview2-helper-process-exit-closes-the-web-viewers-and).

.DESCRIPTION
    Starts ONE instance of the given tandemcommander.exe, opens a viewer by a posted F3 and kills
    one kind of process of THAT instance's WebView2 tree (never another program's: the tree is
    found by the parent chain from the instance's pid). Then it reads what happened from outside:
    the viewer window, a message box, the keeper's hidden window (class TandemCvKeeperWnd /
    TandemMdKeeperWnd - it exists exactly while the keeper is armed) and the engine processes (a
    renderer in the tree after a renderer kill = the page was loaded again; a PrintWindow capture
    cannot tell it - it returns the last composed frame, measured on the build before the change).

    Scenarios (-Scenario):
      gpu-code        kill the GPU process under an open Code Viewer
      gpu-md          the same under the Markdown Viewer
      utility-code    kill every utility process (network, storage, ...) under the Code Viewer
      renderer-code   kill the renderer processes once under the Code Viewer
      renderer-md     the same under the Markdown Viewer
      renderer-limit  kill the renderers three times within a minute under the Code Viewer
      browser-code    kill the browser process under the Code Viewer (the control: the engine is gone)
      all             every scenario above, in that order

    Every check prints "CHECK <name>: PASS|FAIL <detail>"; the exit code is 1 when one failed.
    The instance is always ended by Stop-Process (it never saves its configuration), and the
    product's registry key is exported before and compared after (it must be unchanged).

.NOTES
    Windows PowerShell 5.1. Run through run_wvfail.cmd on the hidden desktop
    (tools\run_on_hidden_desktop.ps1); that file gives the instance its own engine data folder.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Work,
    [ValidateSet('gpu-code', 'gpu-md', 'utility-code', 'renderer-code', 'renderer-md', 'renderer-limit', 'browser-code', 'all')]
    [string]$Scenario = 'all'
)

$ErrorActionPreference = 'Stop'

Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public static class Wvp
{
    public delegate bool EnumProc(IntPtr hWnd, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr parent, EnumProc cb, IntPtr l);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern bool IsWindow(IntPtr h);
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
$script:Failed = $false

function Write-Check([string]$name, [bool]$ok, [string]$detail) {
    if (-not $ok) { $script:Failed = $true }
    Write-Host ("CHECK {0}: {1} {2}" -f $name, ($(if ($ok) { 'PASS' } else { 'FAIL' })), $detail)
}
function Get-Main([int]$TargetPid) {
    foreach ($h in [Wvp]::Top([uint32]$TargetPid)) { if ([Wvp]::Cls($h) -eq $MainClass) { return $h } }
    return [IntPtr]::Zero
}
function Get-Viewers([int]$TargetPid) {
    $out = @()
    foreach ($h in [Wvp]::Top([uint32]$TargetPid)) {
        if (-not [Wvp]::IsWindowVisible($h)) { continue }
        $c = [Wvp]::Cls($h)
        # Windows 11 (build 26300) gives every GUI process two visible 'UAC ... Input Indicator' windows
        if ($c -eq $MainClass -or $c -eq '#32770' -or $c -like 'tooltips*' -or $c -like 'UAC*Input*Indicator*') { continue }
        $out += $h
    }
    return @($out)
}
function Get-Dialogs([int]$TargetPid) {
    $out = @()
    foreach ($h in [Wvp]::Top([uint32]$TargetPid)) {
        if ([Wvp]::IsWindowVisible($h) -and [Wvp]::Cls($h) -eq '#32770') { $out += $h }
    }
    return @($out)
}
# The keeper's hidden window exists exactly while the keeper is armed (webkeeper.cpp: created by
# Arm, destroyed by ReleaseAll).
function Test-KeeperArmed([int]$TargetPid, [string]$cls) {
    foreach ($h in [Wvp]::Top([uint32]$TargetPid)) { if ([Wvp]::Cls($h) -eq $cls) { return $true } }
    return $false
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
function Get-ProcType($p) {
    if ($p.CommandLine -match '--type=([a-z-]+)') { return $Matches[1] }
    return 'browser'
}
function Get-EngineOfType([int]$TargetPid, [string]$type) {
    return @(Get-EngineProcs $TargetPid | Where-Object { (Get-ProcType $_) -eq $type })
}
function Show-Engine([int]$TargetPid, [string]$label) {
    $desc = @(Get-EngineProcs $TargetPid | ForEach-Object { "{0}:{1}" -f $_.ProcessId, (Get-ProcType $_) }) | Sort-Object
    Write-Host ("  [{0}] engine: {1}" -f $label, ($desc -join ', '))
}
# The host's probe seam of Debug builds (TC_WEBHOST_PROBE_LOG, set by run_wvfail.cmd): one line per
# process failure ("<host> failed kind=<n> action=ignore|reload|fail"), reload ("<host> reloading"),
# completed navigation ("<host> completed latest=0|1 ok=0|1") and page message ("<host> message").
# The build before the change writes none of them.
function Get-SeamCount {
    if (-not $env:TC_WEBHOST_PROBE_LOG -or -not (Test-Path -LiteralPath $env:TC_WEBHOST_PROBE_LOG)) { return 0 }
    return @(Get-Content -LiteralPath $env:TC_WEBHOST_PROBE_LOG).Count
}
function Get-SeamSince([int]$from) {
    if (-not $env:TC_WEBHOST_PROBE_LOG -or -not (Test-Path -LiteralPath $env:TC_WEBHOST_PROBE_LOG)) { return @() }
    return @(Get-Content -LiteralPath $env:TC_WEBHOST_PROBE_LOG | Select-Object -Skip $from)
}
function Show-Seam($lines) {
    Write-Host ("  seam: {0}" -f (($lines | Select-Object -First 12) -join ' | '))
}

function New-Fixtures {
    New-Item -ItemType Directory -Force $Fixtures | Out-Null
    Get-ChildItem -LiteralPath $Fixtures -File | Remove-Item -Force
    $utf8 = New-Object System.Text.UTF8Encoding($false)
    $code = "// probe fixture`r`nint main(void)`r`n{`r`n    int x = 1;`r`n    return x;`r`n}`r`n"
    [IO.File]::WriteAllText((Join-Path $Fixtures 'a.cpp'), $code, $utf8)
    [IO.File]::WriteAllText((Join-Path $Fixtures 'b.md'), "# Heading`r`n`r`nSome *text* and a list:`r`n`r`n- one`r`n- two`r`n", $utf8)
}
function Start-App {
    $a = @('-t', 'WVFAILPROBE', '-l', ('"{0}"' -f $Fixtures), '-r', ('"{0}"' -f $Fixtures))
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 30 -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 150 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) {
        Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
        throw 'main window did not appear'
    }
    Start-Sleep -Seconds 2
    return $p.Id
}
# Ends the instance without letting it save its configuration, then its engine.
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
    $lists = @([Wvp]::Kids($m) | Where-Object { [Wvp]::Cls($_) -eq 'SalamanderItemsBox' -and [Wvp]::IsWindowVisible($_) })
    if ($lists.Count -eq 0) { throw 'panel list window not found' }
    $names = @(Get-ChildItem -LiteralPath $Fixtures -File | Sort-Object Name | ForEach-Object { $_.Name })
    $idx = [array]::IndexOf($names, $fileName)
    if ($idx -lt 0) { throw "fixture $fileName missing" }
    foreach ($l in $lists) {
        [void][Wvp]::PostMessageW($l, 0x0100, [IntPtr]0x24, [IntPtr]1)          # Home
        [void][Wvp]::PostMessageW($l, 0x0101, [IntPtr]0x24, [IntPtr]0xC0000001)
    }
    Start-Sleep -Milliseconds 250
    for ($i = 0; $i -le $idx; $i++) {
        foreach ($l in $lists) {
            [void][Wvp]::PostMessageW($l, 0x0100, [IntPtr]0x28, [IntPtr]1)      # Down (the first leaves "..")
            [void][Wvp]::PostMessageW($l, 0x0101, [IntPtr]0x28, [IntPtr]0xC0000001)
        }
        Start-Sleep -Milliseconds 25
    }
    Start-Sleep -Milliseconds 300
}
function Invoke-View([int]$TargetPid, [string]$fileName) {
    Select-Item $TargetPid $fileName
    $before = @(Get-Viewers $TargetPid)
    [void][Wvp]::PostMessageW((Get-Main $TargetPid), 0x0111, [IntPtr]$CM_VIEW, [IntPtr]::Zero)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 25) {
        Start-Sleep -Milliseconds 80
        $now = @(Get-Viewers $TargetPid | Where-Object { $before -notcontains $_ })
        if ($now.Count -gt 0) { return $now[0] }
    }
    return [IntPtr]::Zero
}
# Waits until the page is drawn and the keeper is armed (both are asynchronous after F3).
function Wait-Settled([int]$TargetPid, [IntPtr]$viewer, [string]$keeperCls) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 30) {
        $r = @(Get-EngineOfType $TargetPid 'renderer').Count
        if ((Test-KeeperArmed $TargetPid $keeperCls) -and $r -ge 1) { break }
        Start-Sleep -Milliseconds 200
    }
    Start-Sleep -Seconds 3   # the page paints, the keeper's renderer suspends
}
function Stop-Procs($procs) {
    foreach ($p in $procs) { Stop-Process -Id $p.ProcessId -Force -ErrorAction SilentlyContinue }
}
# What the user would see some seconds after the kill: a message box (read, then answered as the
# user would - the viewer acts on the answer), the viewer window after it, the keeper.
function Read-After([int]$TargetPid, [IntPtr]$viewer, [string]$keeperCls, [int]$waitSec) {
    Start-Sleep -Seconds $waitSec
    $d = @(Get-Dialogs $TargetPid)
    $texts = @($d | ForEach-Object {
            $t = [Wvp]::Txt($_)
            $kids = @([Wvp]::Kids($_) | Where-Object { [Wvp]::Cls($_) -eq 'Static' } | ForEach-Object { [Wvp]::Txt($_) } | Where-Object { $_ })
            "'$t': $($kids -join ' / ')"
        })
    $keeper = Test-KeeperArmed $TargetPid $keeperCls
    if ($d.Count -gt 0) { Close-Dialogs $TargetPid; Start-Sleep -Seconds 2 }
    return [pscustomobject]@{
        ViewerAlive = ([Wvp]::IsWindow($viewer) -and [Wvp]::IsWindowVisible($viewer))
        Dialogs     = $d
        DialogText  = ($texts -join ' | ')
        KeeperArmed = $keeper
    }
}
function Close-Dialogs([int]$TargetPid) {
    foreach ($h in Get-Dialogs $TargetPid) { [void][Wvp]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }
    Start-Sleep -Milliseconds 500
}

# --- scenarios ------------------------------------------------------------------------------

# A helper process exits: the viewer and the keeper must not notice.
function Test-HelperExit([string]$label, [string]$file, [string]$keeperCls, [string]$type, [string]$hostName) {
    Write-Host "`n--- ${label}: kill the '$type' process(es) under an open viewer ---"
    $procId = Start-App
    try {
        $v = Invoke-View $procId $file
        if ($v -eq [IntPtr]::Zero) { Write-Check "$label/open" $false 'no viewer window'; return }
        Wait-Settled $procId $v $keeperCls
        Show-Engine $procId 'before'
        $targets = @(Get-EngineOfType $procId $type)
        if ($targets.Count -eq 0) { Write-Check "$label/target" $false "no '$type' process in the tree"; return }
        $keeper0 = Test-KeeperArmed $procId $keeperCls
        Write-Check "$label/setup" $keeper0 ("keeper armed before the kill: {0}; killing {1} process(es): {2}" -f $keeper0, $targets.Count, (($targets | ForEach-Object { $_.ProcessId }) -join ','))
        $seam0 = Get-SeamCount
        Stop-Procs $targets
        $a = Read-After $procId $v $keeperCls 6
        Show-Engine $procId 'after'
        $seam = @(Get-SeamSince $seam0)
        Show-Seam $seam
        $failed = @($seam | Where-Object { $_ -like "$hostName failed *" })
        $ignored = @($failed | Where-Object { $_ -like '* action=ignore' })
        Write-Check "$label/decided-ignore" ($failed.Count -ge 1 -and $ignored.Count -eq $failed.Count) ("{0} failure report(s) to the viewer, {1} ignored: {2}" -f $failed.Count, $ignored.Count, ($failed -join '; '))
        Write-Check "$label/no-dialog" ($a.Dialogs.Count -eq 0) $a.DialogText
        Write-Check "$label/viewer-stays" $a.ViewerAlive "viewer window alive: $($a.ViewerAlive)"
        Write-Check "$label/keeper-stays" $a.KeeperArmed "keeper armed after the kill: $($a.KeeperArmed)"
    }
    finally { Stop-App $procId }
}

# The page's renderer exits: the viewer must stay and show its page again (reloaded).
function Test-RendererExit([string]$label, [string]$file, [string]$keeperCls, [int]$kills, [string]$hostName) {
    Write-Host "`n--- ${label}: kill the renderer process(es) $kills time(s) under an open viewer ---"
    $procId = Start-App
    try {
        $v = Invoke-View $procId $file
        if ($v -eq [IntPtr]::Zero) { Write-Check "$label/open" $false 'no viewer window'; return }
        Wait-Settled $procId $v $keeperCls
        Show-Engine $procId 'before'
        for ($k = 1; $k -le $kills; $k++) {
            $targets = @(Get-EngineOfType $procId 'renderer')
            Write-Host ("  kill {0}: {1} renderer(s): {2}" -f $k, $targets.Count, (($targets | ForEach-Object { $_.ProcessId }) -join ','))
            if ($targets.Count -eq 0) { Write-Check "$label/target-$k" $false 'no renderer in the tree'; return }
            $seam0 = Get-SeamCount
            Stop-Procs $targets
            $a = Read-After $procId $v $keeperCls 6
            Show-Engine $procId "after kill $k"
            $seam = @(Get-SeamSince $seam0)
            Show-Seam $seam
            if ($k -lt $kills -or $kills -eq 1) {
                Write-Check "$label/no-dialog-$k" ($a.Dialogs.Count -eq 0) $a.DialogText
                Write-Check "$label/viewer-stays-$k" $a.ViewerAlive "viewer window alive: $($a.ViewerAlive)"
                $r = @(Get-EngineOfType $procId 'renderer').Count
                Write-Check "$label/renderer-back-$k" ($r -ge 1) "$r renderer(s) after the kill (the page was loaded again)"
                # the reloaded page is the document: a navigation of our own document completed with
                # success after the reload (and the Code Viewer's page script ran: it posted a message)
                $iReload = [array]::IndexOf($seam, "$hostName reloading")
                $after = if ($iReload -ge 0) { @($seam | Select-Object -Skip ($iReload + 1)) } else { @() }
                $done = @($after | Where-Object { $_ -eq "$hostName completed latest=1 ok=1" })
                $ok = ($iReload -ge 0) -and ($done.Count -ge 1)
                if ($hostName -eq 'codeview') { $ok = $ok -and (@($after | Where-Object { $_ -eq "$hostName message" }).Count -ge 1) }
                Write-Check "$label/document-reloaded-$k" $ok ("reload at seam line {0}; completions of the document after it: {1}" -f $iReload, $done.Count)
                Write-Host ("  keeper armed after kill {0}: {1} (its own renderer died too: it may disarm)" -f $k, $a.KeeperArmed)
                if (-not $a.ViewerAlive) { return }
            }
            else {
                # the last kill within the minute: the page cannot be kept - engine unavailable
                Write-Check "$label/gives-up-$k" ((-not $a.ViewerAlive) -or $a.Dialogs.Count -gt 0) ("viewer alive: {0}; dialog: {1}" -f $a.ViewerAlive, $a.DialogText)
                $fail = @($seam | Where-Object { $_ -like "$hostName failed kind=* action=fail" })
                Write-Check "$label/decided-fail-$k" ($fail.Count -ge 1) ($fail -join '; ')
            }
        }
    }
    finally { Stop-App $procId }
}

# The browser process exits: the engine is gone - the viewer reports it, the keeper disarms.
function Test-BrowserExit([string]$label, [string]$file, [string]$keeperCls) {
    Write-Host "`n--- ${label}: kill the browser process under an open viewer (control) ---"
    $procId = Start-App
    try {
        $v = Invoke-View $procId $file
        if ($v -eq [IntPtr]::Zero) { Write-Check "$label/open" $false 'no viewer window'; return }
        Wait-Settled $procId $v $keeperCls
        Show-Engine $procId 'before'
        $targets = @(Get-EngineOfType $procId 'browser')
        if ($targets.Count -eq 0) { Write-Check "$label/target" $false 'no browser process in the tree'; return }
        Stop-Procs $targets
        $a = Read-After $procId $v $keeperCls 6
        Write-Check "$label/reported" ($a.Dialogs.Count -gt 0) $a.DialogText
        Write-Check "$label/viewer-closed" (-not $a.ViewerAlive) "viewer window alive after the box: $($a.ViewerAlive)"
        Write-Check "$label/keeper-disarmed" (-not (Test-KeeperArmed $procId $keeperCls)) "keeper armed: $(Test-KeeperArmed $procId $keeperCls)"
        # the next F3 still works (a fresh engine; the keeper arms again)
        $v2 = Invoke-View $procId $file
        Write-Check "$label/next-view" ($v2 -ne [IntPtr]::Zero) 'a new viewer opens after the engine died'
        if ($v2 -ne [IntPtr]::Zero) {
            Wait-Settled $procId $v2 $keeperCls
            Write-Check "$label/rearmed" (Test-KeeperArmed $procId $keeperCls) 'the keeper is armed again'
        }
    }
    finally { Stop-App $procId }
}

# --- main ----------------------------------------------------------------------------------

if (-not (Test-Path -LiteralPath $Exe)) { Write-Host "no such exe: $Exe"; exit 2 }
# The key is put back from an export at the end: an instance the user runs could save into it
# meanwhile and lose that - so the probe refuses while any instance runs.
if (@(Get-Process -Name tandemcommander -ErrorAction SilentlyContinue).Count -gt 0) {
    Write-Host 'refused: tandemcommander.exe already runs (the probe restores the shared registry key at its end)'
    exit 3
}
New-Item -ItemType Directory -Force $Work | Out-Null
New-Fixtures
$regBefore = Join-Path $Work 'reg_before.reg'
$regAfter = Join-Path $Work 'reg_after.reg'
& reg.exe export $RegKey $regBefore /y | Out-Null
$h0 = (Get-FileHash -LiteralPath $regBefore -Algorithm SHA256).Hash

$run = if ($Scenario -eq 'all') { @('gpu-code', 'gpu-md', 'utility-code', 'renderer-code', 'renderer-md', 'renderer-limit', 'browser-code') } else { @($Scenario) }
try {
    foreach ($s in $run) {
        switch ($s) {
            'gpu-code'       { Test-HelperExit 'gpu-code' 'a.cpp' 'TandemCvKeeperWnd' 'gpu-process' 'codeview' }
            'gpu-md'         { Test-HelperExit 'gpu-md' 'b.md' 'TandemMdKeeperWnd' 'gpu-process' 'mdview' }
            'utility-code'   { Test-HelperExit 'utility-code' 'a.cpp' 'TandemCvKeeperWnd' 'utility' 'codeview' }
            'renderer-code'  { Test-RendererExit 'renderer-code' 'a.cpp' 'TandemCvKeeperWnd' 1 'codeview' }
            'renderer-md'    { Test-RendererExit 'renderer-md' 'b.md' 'TandemMdKeeperWnd' 1 'mdview' }
            'renderer-limit' { Test-RendererExit 'renderer-limit' 'a.cpp' 'TandemCvKeeperWnd' 3 'codeview' }
            'browser-code'   { Test-BrowserExit 'browser-code' 'a.cpp' 'TandemCvKeeperWnd' }
        }
    }
}
finally {
    # The probe instance writes into the shared key while it runs (measured on the build before the
    # change: panel paths, the plugins.ver stamp, a plug-in menu name, the update check's times -
    # the same as feature 450 recorded), so the key is always put back from the export and compared.
    & reg.exe export $RegKey $regAfter /y | Out-Null
    $changed = (Get-FileHash -LiteralPath $regAfter -Algorithm SHA256).Hash -ne $h0
    if ($changed) { Copy-Item -LiteralPath $regAfter (Join-Path $Work 'reg_changed.reg') -Force }
    & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
    & cmd.exe /c "reg import `"$regBefore`" >nul 2>&1"
    & reg.exe export $RegKey $regAfter /y | Out-Null
    $h2 = (Get-FileHash -LiteralPath $regAfter -Algorithm SHA256).Hash
    Write-Check 'registry' ($h0 -eq $h2) ("restored from the export (changed during the run: {0}); identical now: {1}" -f $changed, ($h0 -eq $h2))
}
if ($script:Failed) { exit 1 }
exit 0
