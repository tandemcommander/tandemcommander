# File Comparator settings sheet, every page, in Dark and in Default: is the Colors page (and the
# page after it) busy painting by itself, and does a synchronous repaint return?
# MUST run through tools\run_on_hidden_desktop.ps1. The registry key is exported first, restored
# afterwards and verified (fix_probe_lib Backup-Reg / Restore-Reg); the fixture lives under %TEMP%.
#
# Rows, per theme and page:
#   FC-IDLE-<p>     the program's CPU time in 3 s without any probe action while the page shows
#                   (a self-sustaining repaint loop is visible to a user as a busy CPU / flicker):
#                   PASS when below 300 ms
#   FC-PAINTS-<p>   WM_PAINT messages the page's children got in 2 s of idle (counted by a
#                   window hook would need code in the process - instead the update region of
#                   every child is sampled 40 times: a child that has an update region again and
#                   again is being invalidated continuously): INFO
#   FC-REPAINT-<p>  RedrawWindow(RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW |
#                   RDW_FRAME) of the sheet from the probe, timed (15 s at most): PASS when it
#                   returns within 2 s
#   FC-STACK-<p>    when the repaint does not return: the main thread's stack (cdb, non-invasive)
#   FC-ALIVE        after the pages: the main window answers WM_NULL and Change Directory opens
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$Repo,
      [Parameter(Mandatory = $true)][string]$OutDir, [string]$Label = 'run', [string]$Themes = '1,0',
      [string]$Cdb = 'C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\cdb.exe')
$ErrorActionPreference = 'Stop'
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Repo = [IO.Path]::GetFullPath($Repo)
$Exe = [IO.Path]::GetFullPath($Exe)
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\416-fluent-icon-set\probe\capture416_lib.ps1')
[void][IO.Directory]::CreateDirectory($OutDir)
$OutFile = Join-Path $OutDir ("result_{0}_rows.txt" -f $Label)
$Root = $TempRoot + '\tcfcprobe_fixture'
$StartDir = $Root + '\start'
$Left = $Root + '\left'
$CfgKey = "$RegKey\Settings\Configuration"

if (-not ('Fc513' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Fc513
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int left, top, right, bottom; }
    [DllImport("user32.dll")] static extern bool RedrawWindow(IntPtr h, IntPtr r, IntPtr g, uint f);
    [DllImport("user32.dll")] public static extern bool GetUpdateRect(IntPtr h, out RECT r, bool erase);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    public static bool Repaint(IntPtr h) { return RedrawWindow(h, IntPtr.Zero, IntPtr.Zero, 0x0001 | 0x0004 | 0x0400 | 0x0080 | 0x0100); }
    // the repaint on a worker thread; returns the milliseconds it took, or -1 when it did not
    // return within ms (the worker is left waiting; the process is ended by the probe at its end)
    public static long RepaintTimed(IntPtr h, int ms)
    {
        var sw = System.Diagnostics.Stopwatch.StartNew();
        var t = System.Threading.Tasks.Task.Run(() => Repaint(h));
        return t.Wait(ms) ? sw.ElapsedMilliseconds : -1;
    }
    public static bool HasUpdate(IntPtr h) { RECT r; return GetUpdateRect(h, out r, false); }
}
'@
}

function Guard-Mine {
    foreach ($p in @(Get-Process tandemcommander -ErrorAction SilentlyContinue)) {
        if ($Started -notcontains $p.Id) {
            $path = '' + $p.Path
            # the maintainer's portable copy keeps its own hive and never touches HKCU (428)
            if ($path -and (Test-Path -LiteralPath (Join-Path (Split-Path $path) 'README-portable.txt'))) { continue }
            throw ("another tandemcommander.exe (pid {0}, {1}) runs - the probe stops" -f $p.Id, $path)
        }
    }
}
function Cpu-Ms([int]$Id) { $p = Get-Process -Id $Id; return $p.TotalProcessorTime.TotalMilliseconds }
function Main-Stack([int]$Id, [string]$Tag) {
    if (-not (Test-Path -LiteralPath $Cdb)) { return 'cdb not found' }
    $log = Join-Path $OutDir ("stack_{0}_{1}.txt" -f $Label, $Tag)
    # local symbols only (nothing leaves the machine): the program's and the plug-in's PDBs
    $sym = (Split-Path $Exe) + ';' + (Join-Path (Split-Path $Exe) 'plugins\filecomp')
    # non-invasive (-pv): the threads are suspended while cdb reads them, then it detaches (qd)
    $p = Start-Process -FilePath $Cdb -ArgumentList @('-pv', '-p', $Id, '-y', ('"{0}"' -f $sym), '-logo', ('"{0}"' -f $log), '-c', '".symopt+0x10;~0 kn 80;~* kn 12;qd"') -PassThru -WindowStyle Hidden
    if (-not $p.WaitForExit(180000)) { try { $p.Kill() } catch { }; return "cdb did not finish in 180 s ($log)" }
    return $log
}

function Run-Theme([int]$Theme) {
    $t = if ($Theme -eq 1) { 'DARK' } else { 'DEFAULT' }
    & reg.exe add $CfgKey /v 'Theme Mode' /t REG_DWORD /d $Theme /f | Out-Null
    Guard-Mine
    $id = Start-Tc $Left
    [void](Serve $id 6)
    try {
        $pm = Open-ByCmd $id 815
        if ($pm -eq [IntPtr]::Zero) { Row $t 'FC-OPEN' 'FAIL' 'the Plugins Manager did not open'; return }
        Start-Sleep -Milliseconds 800
        $lv = @([Cap416]::Kids($pm) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2601 }) | Select-Object -First 1
        $desc = @([Cap416]::Kids($pm) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2610 }) | Select-Object -First 1
        [void][Cap416]::Send($lv, 0x0100, [IntPtr]0x24, [IntPtr]1); [void][Cap416]::Send($lv, 0x0101, [IntPtr]0x24, [IntPtr]0xC0000001)
        $found = $false
        for ($i = 0; $i -lt 30; $i++) {
            Start-Sleep -Milliseconds 150
            $dt = [Drv098f]::Txt($desc)
            if ($dt -like '*comparison of two*' -or $dt -like '*porovn*dvou*') { $found = $true; break }
            [void][Cap416]::Send($lv, 0x0100, [IntPtr]0x28, [IntPtr]1); [void][Cap416]::Send($lv, 0x0101, [IntPtr]0x28, [IntPtr]0xC0000001)
        }
        if (-not $found) { Row $t 'FC-OPEN' 'FAIL' 'File Comparator not found in the list'; return }
        $known = Get-Tops $id
        Post-Cmd $pm 2606
        $sh = Wait-NewWin $id $known 15
        if ($sh -eq [IntPtr]::Zero) { Row $t 'FC-OPEN' 'FAIL' 'the configuration did not open'; return }
        Start-Sleep -Milliseconds 1500
        Out ("  sheet: {0}" -f (Tail ([Drv098f]::Txt($sh)) 60))
        $tab = @([Cap416]::Kids($sh) | Where-Object { [Cap416]::Cls($_) -eq 'SysTabControl32' }) | Select-Object -First 1
        $n = if ($tab) { ([Cap416]::Send($tab, 0x1304, [IntPtr]::Zero, [IntPtr]::Zero)).ToInt32() } else { 3 }
        $blockedAny = $false
        for ($page = 0; $page -lt $n; $page++) {
            Guard-Mine
            [void][Cap416]::Send($sh, 0x0465, [IntPtr]$page, [IntPtr]::Zero); Start-Sleep -Milliseconds 1000
            # idle: no probe action
            $c0 = Cpu-Ms $id; Start-Sleep -Seconds 3; $c1 = Cpu-Ms $id
            Row $t ("FC-IDLE-{0}" -f $page) (V (($c1 - $c0) -lt 300)) ("program CPU {0:0} ms in 3 s without any probe action" -f ($c1 - $c0))
            # update regions of the page's children, sampled
            $kids = @([Cap416]::Kids($sh) | Where-Object { [Cap416]::IsWindowVisible($_) })
            $hits = @{}
            for ($s = 0; $s -lt 40; $s++) {
                foreach ($k in $kids) { if ([Fc513]::HasUpdate($k)) { $key = "{0}#{1}" -f [Cap416]::Cls($k), [Drv098f]::GetDlgCtrlID($k); $hits[$key] = 1 + $(if ($hits.ContainsKey($key)) { $hits[$key] } else { 0 }) } }
                Start-Sleep -Milliseconds 50
            }
            Row $t ("FC-PAINTS-{0}" -f $page) 'INFO' ("children with a pending update region (samples of 40): {0}" -f $(if ($hits.Count) { ($hits.Keys | ForEach-Object { "{0}x{1}" -f $_, $hits[$_] }) -join ' ' } else { 'none' }))
            $ms = [Fc513]::RepaintTimed($sh, 15000)
            if ($ms -ge 0) {
                Row $t ("FC-REPAINT-{0}" -f $page) (V ($ms -le 2000)) ("a synchronous repaint of the sheet returned in {0} ms" -f $ms)
            }
            else {
                $c2 = Cpu-Ms $id; Start-Sleep -Seconds 3; $c3 = Cpu-Ms $id
                Row $t ("FC-REPAINT-{0}" -f $page) 'FAIL' ("a synchronous repaint of the sheet did not return in 15 s; program CPU {0:0} ms in 3 s meanwhile" -f ($c3 - $c2))
                $st = Main-Stack $id ("{0}{1}" -f $t, $page)
                Row $t ("FC-STACK-{0}" -f $page) 'INFO' $st
                $blockedAny = $true
                break
            }
        }
        $resp = [Drv098f]::Send((Get-Main $id), 0, 0, 0, 10000)
        $cd = Open-ByCmd $id 862 8
        Row $t 'FC-ALIVE' (V ($resp -and $cd -ne [IntPtr]::Zero)) ("main window answers WM_NULL {0}; Change Directory opened {1}; a repaint blocked {2}" -f $resp, ($cd -ne [IntPtr]::Zero), $blockedAny)
        if ($cd -ne [IntPtr]::Zero) { Close-Win $cd }
        if ([Drv098f]::IsWindow($sh)) { Post-Cmd $sh 2; Start-Sleep -Milliseconds 800 }
        if ([Drv098f]::IsWindow($pm)) { Close-Win $pm }
    }
    finally { Kill-Mine $id }
}

$backup = Join-Path $env:TEMP 'tcfc_backup.reg'
$existed = Backup-Reg $backup
$restored = $false
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir $Left
    WriteFile ($Left + '\a.txt') "a`r`n"
    Set-Config
    Out ("fccolors_probe {0} on {1}; OS {2}" -f $Label, $Exe, [Environment]::OSVersion.Version)
    foreach ($th in $Themes.Split(',')) {
        try { Run-Theme ([int]$th) } catch { Row 'THEME' ('RUN-' + $th) 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    }
}
catch { Row 'PROBE' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { }
    Out ("registry restored+identical: {0}" -f $restored)
    $fails = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ("ROWS: {0} FAIL" -f $fails)
    [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding))
}
