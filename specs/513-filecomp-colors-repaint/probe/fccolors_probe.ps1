# Feature 513 probe (backlog item file-comparator-settings-the-colors-page-blocks-a-repaint-in):
# File Comparator's settings sheet, every page, in Dark and in Default. The Colors page crashed the
# program in Dark while it was created (measured at b3ce291a: a WM_NOTIFY sent during the Dark
# theming of the page's controls fell through into the colour refresh with no item selected).
# MUST run through tools\run_on_hidden_desktop.ps1. The registry key is exported first, restored
# afterwards and verified (fix_probe_lib Backup-Reg / Restore-Reg); the fixture lives under %TEMP%.
# The sheet is always cancelled: nothing the probe does on the pages is stored.
#
# Rows, per theme and page <p> (0 General, 1 Colors, 2 the page after it):
#   FC-IDLE-<p>     the program's CPU time in 3 s without any probe action: PASS below 300 ms
#   FC-PAINTS-<p>   children of the sheet with a pending update region (40 samples): INFO
#   FC-CONTENT-<p>  the page's visible controls (class, id, text) - PASS when the page has controls
#                   and, on the Colors page, the item list holds 3 items, the description and colour
#                   buttons of the selected item are visible and both previews are painted (more
#                   than 3 colours each in the sheet's capture)
#   FC-REPAINT-<p>  RedrawWindow(INVALIDATE | ERASE | ALLCHILDREN | UPDATENOW | FRAME) of the sheet
#                   from the probe, 7 times, each limited to 15 s: PASS when every one returns within
#                   2 s; the median is recorded
#   FC-STACK-<p>    when a repaint does not return: the main thread's stack (cdb, non-invasive,
#                   local symbols only)
#   FC-ITEMS        (Colors page) every item of the list selected (CB_SETCURSEL + CBN_SELCHANGE):
#                   the visible descriptions and colour buttons per item; PASS when the descriptions
#                   are 2 / 4 / 4 and the program answers
#   FC-SYSCOLOR     (Colors page) WM_SYSCOLORCHANGE posted to the page: the program answers and the
#                   page repaints within 2 s
#   FC-DEFAULTBTN   (Colors page) Restore Defaults pressed: the program answers and the page
#                   repaints within 2 s (the sheet is cancelled later)
#   FC-ALIVE        after the pages: the main window answers WM_NULL and Change Directory opens
#   FC-CRASH        no crash report written during the theme's run
#   FC-INV-SAME-<p> the page's control inventory is the same in Dark and in Default
#   FC-SAME-<p>     (Default) the capture equals the -BeforeLabel run's capture
#   FC-SPEED-<p>    the repaint median is at most max(before x 1.2, before + 5 ms) of the
#                   -BeforeLabel run; for a page the before run could not measure (Dark Colors) the
#                   same bound against this run's Default median of that page
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$Repo,
      [string]$Label = 'run', [string]$BeforeLabel = '', [string]$Themes = '1,0',
      [string]$Cdb = 'C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\cdb.exe')
$ErrorActionPreference = 'Stop'
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Repo = [IO.Path]::GetFullPath($Repo)
$Exe = [IO.Path]::GetFullPath($Exe)
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\416-fluent-icon-set\probe\capture416_lib.ps1')
# (fix_probe_lib defines $OutDir and $Root of its own - this probe uses its own names)
$ProbeDir = Join-Path $Repo 'specs\513-filecomp-colors-repaint\probe'
$CapDir = Join-Path $ProbeDir ("captures_{0}" -f $Label)
$BeforeDir = Join-Path $ProbeDir ("captures_{0}" -f $BeforeLabel)
$OutFile = Join-Path $ProbeDir ("result_{0}_rows.txt" -f $Label)
$NumFile = Join-Path $ProbeDir ("result_{0}_numbers.txt" -f $Label)
$BeforeNum = Join-Path $ProbeDir ("result_{0}_numbers.txt" -f $BeforeLabel)
$FxRoot = $TempRoot + '\tc513probe'
$StartDir = $FxRoot + '\start'
$Left = $FxRoot + '\left'
$CfgKey = "$RegKey\Settings\Configuration"
if ([IO.Directory]::Exists($CapDir)) { Get-ChildItem -LiteralPath $CapDir -Filter '*.png' | Remove-Item -Force }
[void][IO.Directory]::CreateDirectory($CapDir)

if (-not ('Fc513' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
public static class Fc513
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int left, top, right, bottom; }
    [DllImport("user32.dll")] static extern bool RedrawWindow(IntPtr h, IntPtr r, IntPtr g, uint f);
    [DllImport("user32.dll")] public static extern bool GetUpdateRect(IntPtr h, out RECT r, bool erase);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out RECT r);
    public static bool Repaint(IntPtr h) { return RedrawWindow(h, IntPtr.Zero, IntPtr.Zero, 0x0001 | 0x0004 | 0x0400 | 0x0080 | 0x0100); }
    // the repaint on a worker thread: the milliseconds it took, or -1 when it did not return
    // within ms (the worker is left waiting; the probe ends the process at its end)
    public static double RepaintTimed(IntPtr h, int ms)
    {
        var sw = System.Diagnostics.Stopwatch.StartNew();
        var t = System.Threading.Tasks.Task.Run(() => Repaint(h));
        return t.Wait(ms) ? sw.Elapsed.TotalMilliseconds : -1;
    }
    public static bool HasUpdate(IntPtr h) { RECT r; return GetUpdateRect(h, out r, false); }
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
    // the whole window as the program paints it (PW_RENDERFULLCONTENT, as the 511 probe), on a worker
    // thread: null when it did not return within ms. (PW_CLIENTONLY | PW_RENDERFULLCONTENT returned
    // a blank Colors page in Default in the before2 run - a capture artefact)
    static Bitmap Whole(IntPtr h)
    {
        RECT r; GetWindowRect(h, out r);
        var bmp = new Bitmap(Math.Max(1, r.right - r.left), Math.Max(1, r.bottom - r.top), PixelFormat.Format32bppRgb);
        using (var g = Graphics.FromImage(bmp)) { IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 2u); g.ReleaseHdc(dc); }
        return bmp;
    }
    public static Bitmap WholeTimed(IntPtr h, int ms) { var t = System.Threading.Tasks.Task.Run(() => Whole(h)); return t.Wait(ms) ? t.Result : null; }
    // the part of a whole-window capture of 'top' that 'child' covers
    public static Bitmap CropWin(Bitmap src, IntPtr top, IntPtr child)
    {
        RECT o, rc; GetWindowRect(top, out o); GetWindowRect(child, out rc);
        int x = Math.Max(0, rc.left - o.left), y = Math.Max(0, rc.top - o.top);
        int w = Math.Min(src.Width - x, rc.right - rc.left), h = Math.Min(src.Height - y, rc.bottom - rc.top);
        if (w <= 0 || h <= 0) return new Bitmap(1, 1);
        return src.Clone(new Rectangle(x, y, w, h), PixelFormat.Format32bppRgb);
    }
    public static int Colours(Bitmap b)
    {
        var d = b.LockBits(new Rectangle(0, 0, b.Width, b.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb);
        var set = new System.Collections.Generic.HashSet<int>(); int[] row = new int[b.Width];
        for (int y = 0; y < b.Height; y++) { Marshal.Copy(IntPtr.Add(d.Scan0, y * d.Stride), row, 0, b.Width); foreach (int c in row) set.Add(c & 0xFFFFFF); }
        b.UnlockBits(d); return set.Count;
    }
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
    $log = Join-Path $ProbeDir ("stack_{0}_{1}.txt" -f $Label, $Tag)
    # local symbols only (nothing leaves the machine): the program's and the plug-in's PDBs
    $sym = (Split-Path $Exe) + ';' + (Join-Path (Split-Path $Exe) 'plugins\filecomp')
    # non-invasive (-pv): the threads are suspended while cdb reads them, then it detaches (qd)
    $p = Start-Process -FilePath $Cdb -ArgumentList @('-pv', '-p', $Id, '-y', ('"{0}"' -f $sym), '-logo', ('"{0}"' -f $log), '-c', '".symopt+0x10;~0 kn 80;qd"') -PassThru -WindowStyle Hidden
    if (-not $p.WaitForExit(180000)) { try { $p.Kill() } catch { }; return "cdb did not finish in 180 s ($log)" }
    return (Split-Path -Leaf $log)
}
function Kid([IntPtr]$Parent, [int]$CtlId) { return @([Cap416]::Kids($Parent) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId }) | Select-Object -First 1 }
function Visible-Page([IntPtr]$Sheet) { return @([Cap416]::Kids($Sheet) | Where-Object { [Cap416]::GetParent($_) -eq $Sheet -and [Cap416]::Cls($_) -eq '#32770' -and [Cap416]::IsWindowVisible($_) }) | Select-Object -First 1 }
function Inventory([IntPtr]$Page) {
    return ((@([Cap416]::Kids($Page) | Where-Object { [Cap416]::GetParent($_) -eq $Page -and [Cap416]::IsWindowVisible($_) }) | ForEach-Object { "{0}#{1}'{2}'" -f [Cap416]::Cls($_), [Drv098f]::GetDlgCtrlID($_), (Esc ([Cap416]::Txt($_))) }) -join ' ')
}
function Visible-Ids([IntPtr]$Page, [int[]]$Ids) { return @($Ids | Where-Object { $k = Kid $Page $_; $k -and [Cap416]::IsWindowVisible($k) }) }
function Colours-In($Bmp, [IntPtr]$Top, [IntPtr]$Child) { $c = [Fc513]::CropWin($Bmp, $Top, $Child); $n = [Fc513]::Colours($c); $c.Dispose(); return $n }
function Median([double[]]$v) { $s = @($v | Sort-Object); return $s[[int][Math]::Floor($s.Count / 2)] }
function Repaint-Ok([IntPtr]$H) { $ms = [Fc513]::RepaintTimed($H, 15000); return $ms }
$script:Num = @{}
$script:Inv = @{}

function Run-Theme([int]$Theme) {
    $t = if ($Theme -eq 1) { 'DARK' } else { 'DEFAULT' }
    & reg.exe add $CfgKey /v 'Theme Mode' /t REG_DWORD /d $Theme /f | Out-Null
    Guard-Mine
    $reports0 = Reports
    $id = Start-Tc $Left
    [void](Serve $id 6)
    try {
        $pm = Open-ByCmd $id 815
        if ($pm -eq [IntPtr]::Zero) { Row $t 'FC-OPEN' 'FAIL' 'the Plugins Manager did not open'; return }
        Start-Sleep -Milliseconds 800
        $lv = Kid $pm 2601; $desc = Kid $pm 2610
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
        Out ("  {0} sheet: {1}" -f $t, (Tail ([Drv098f]::Txt($sh)) 60))
        $tab = @([Cap416]::Kids($sh) | Where-Object { [Cap416]::Cls($_) -eq 'SysTabControl32' }) | Select-Object -First 1
        $n = if ($tab) { ([Cap416]::Send($tab, 0x1304, [IntPtr]::Zero, [IntPtr]::Zero)).ToInt32() } else { 3 }
        $blocked = $false
        for ($page = 0; $page -lt $n -and -not $blocked; $page++) {
            Guard-Mine
            [void][Cap416]::Send($sh, 0x0465, [IntPtr]$page, [IntPtr]::Zero); Start-Sleep -Milliseconds 1000
            $c0 = Cpu-Ms $id; Start-Sleep -Seconds 3; $c1 = Cpu-Ms $id
            Row $t ("FC-IDLE-{0}" -f $page) (V (($c1 - $c0) -lt 300)) ("program CPU {0:0} ms in 3 s without any probe action" -f ($c1 - $c0))
            $kids = @([Cap416]::Kids($sh) | Where-Object { [Cap416]::IsWindowVisible($_) })
            $hits = @{}
            for ($s = 0; $s -lt 40; $s++) {
                foreach ($k in $kids) { if ([Fc513]::HasUpdate($k)) { $key = "{0}#{1}" -f [Cap416]::Cls($k), [Drv098f]::GetDlgCtrlID($k); $hits[$key] = 1 + $(if ($hits.ContainsKey($key)) { $hits[$key] } else { 0 }) } }
                Start-Sleep -Milliseconds 50
            }
            Row $t ("FC-PAINTS-{0}" -f $page) 'INFO' ("children with a pending update region (samples of 40): {0}" -f $(if ($hits.Count) { ($hits.Keys | ForEach-Object { "{0}x{1}" -f $_, $hits[$_] }) -join ' ' } else { 'none' }))
            # 7 timed repaints
            $times = @()
            for ($r = 0; $r -lt 7; $r++) {
                $ms = Repaint-Ok $sh
                if ($ms -lt 0) { $blocked = $true; break }
                $times += $ms; Start-Sleep -Milliseconds 150
            }
            if ($blocked) {
                $c2 = Cpu-Ms $id; Start-Sleep -Seconds 3; $c3 = Cpu-Ms $id
                Row $t ("FC-REPAINT-{0}" -f $page) 'FAIL' ("a synchronous repaint of the sheet did not return in 15 s (after {0} that did); program CPU {1:0} ms in 3 s meanwhile" -f $times.Count, ($c3 - $c2))
                Row $t ("FC-STACK-{0}" -f $page) 'INFO' (Main-Stack $id ("{0}{1}" -f $t, $page))
                break
            }
            $med = Median $times
            $script:Num["MEDIAN $t $page"] = $med
            Row $t ("FC-REPAINT-{0}" -f $page) (V (($times | Measure-Object -Maximum).Maximum -le 2000)) ("7 synchronous repaints of the sheet returned; median {0:0.0} ms, all: {1}" -f $med, (($times | ForEach-Object { '{0:0.0}' -f $_ }) -join ' '))
            # capture and content
            Start-Sleep -Milliseconds 300
            # a capture whose page area is blank (at most 3 colours) is taken again after a repaint, at
            # most 4 times; every blank one is counted in the row
            $pg = Visible-Page $sh
            $b = $null; $blank = 0
            for ($try = 0; $try -lt 4; $try++) {
                if ($b) { $b.Dispose(); $b = $null }
                if ($try) { [void](Repaint-Ok $sh); Start-Sleep -Milliseconds 400 }
                $b = [Fc513]::WholeTimed($sh, 15000)
                if ($null -eq $b) { break }
                Start-Sleep -Milliseconds 100
                $b2 = [Fc513]::WholeTimed($sh, 15000)
                if ($null -ne $b2) { if ([Cap416]::Diff($b, $b2) -ne 0) { $b.Dispose(); $b = $b2 } else { $b2.Dispose() } }
                if (-not $pg -or (Colours-In $b $sh $pg) -gt 3) { break }
                $blank++
            }
            if ($null -eq $b) { Row $t ("FC-CONTENT-{0}" -f $page) 'FAIL' 'the capture of the sheet did not return in 15 s'; $blocked = $true; break }
            $png = Join-Path $CapDir ("page{0}_{1}.png" -f $page, $t)
            Save-Png $b $png
            $pc = if ($pg) { [Fc513]::CropWin($b, $sh, $pg) } else { New-Object Drawing.Bitmap 1, 1 }
            Save-Png $pc (Join-Path $CapDir ("page{0}_{1}_page.png" -f $page, $t))
            $inv = if ($pg) { Inventory $pg } else { '' }
            $script:Inv["$t $page"] = $inv
            $ok = [bool]$pg -and $inv.Length -gt 0
            $extra = ''
            $combo = if ($pg) { Kid $pg 106 } else { $null }
            if ($combo) {
                $cnt = ([Cap416]::Send($combo, 0x0146, [IntPtr]::Zero, [IntPtr]::Zero)).ToInt32()   # CB_GETCOUNT
                $sel = ([Cap416]::Send($combo, 0x0147, [IntPtr]::Zero, [IntPtr]::Zero)).ToInt32()   # CB_GETCURSEL
                $descs = Visible-Ids $pg @(107, 108, 109, 110)
                $btns = Visible-Ids $pg @(111, 112, 113, 114, 115, 116, 117, 118)
                $p1 = Kid $pg 122; $p2 = Kid $pg 121
                $col1 = if ($p1) { Colours-In $b $sh $p1 } else { 0 }; $col2 = if ($p2) { Colours-In $b $sh $p2 } else { 0 }
                $ok = $ok -and $cnt -eq 3 -and $sel -ge 0 -and $descs.Count -ge 2 -and $btns.Count -ge 2 -and $col1 -gt 3 -and $col2 -gt 3
                $extra = ("; Colors page: list items {0}, selected {1}, visible descriptions {2}, visible colour buttons {3}, preview colours {4} / {5}" -f $cnt, $sel, ($descs -join ','), ($btns -join ','), $col1, $col2)
            }
            Row $t ("FC-CONTENT-{0}" -f $page) (V $ok) ("{0} visible controls{1}; blank captures before this one {2}; {3}" -f @($inv.Split(' ') | Where-Object { $_ -match '#' }).Count, $extra, $blank, (Tail $inv 400))
            if ($t -eq 'DEFAULT' -and $BeforeLabel) {
                # the page's own area (the frame and title bar of the sheet are not this feature's)
                $ref = Join-Path $BeforeDir ("page{0}_{1}_page.png" -f $page, $t)
                if (Test-Path $ref) { $x = New-Object Drawing.Bitmap $ref; $d = [Cap416]::Diff($x, $pc); $x.Dispose(); Row $t ("FC-SAME-{0}" -f $page) (V ($d -eq 0)) ("{0} pixels of the page differ from the {1} run's capture" -f $d, $BeforeLabel) }
                else { Row $t ("FC-SAME-{0}" -f $page) 'FAIL' ("no capture of the {0} run" -f $BeforeLabel) }
            }
            $b.Dispose(); $pc.Dispose()
            if ($combo) {
                # every item of the list
                $per = @()
                for ($k = 0; $k -lt 3; $k++) {
                    [void][Cap416]::Send($combo, 0x014E, [IntPtr]$k, [IntPtr]::Zero)   # CB_SETCURSEL
                    [void][Cap416]::Send($pg, 0x0111, [IntPtr]((1 -shl 16) -bor 106), $combo)   # CBN_SELCHANGE
                    Start-Sleep -Milliseconds 300
                    $per += ("{0}:d{1}/b{2}" -f $k, (Visible-Ids $pg @(107, 108, 109, 110)).Count, ((Visible-Ids $pg @(111, 112, 113, 114, 115, 116, 117, 118)) -join ','))
                }
                [void][Cap416]::Send($combo, 0x014E, [IntPtr]0, [IntPtr]::Zero); [void][Cap416]::Send($pg, 0x0111, [IntPtr]((1 -shl 16) -bor 106), $combo); Start-Sleep -Milliseconds 300
                $resp = [Drv098f]::Send($sh, 0, 0, 0, 10000)
                $script:Inv["$t items"] = ($per -join ' ')
                $okI = $resp -and ($per[0] -like '0:d2/*') -and ($per[1] -like '1:d4/*') -and ($per[2] -like '2:d4/*')
                Row $t 'FC-ITEMS' (V $okI) ("per item (descriptions / visible colour buttons): {0}; sheet answers {1}" -f ($per -join ' '), $resp)
                # a system colour change
                [void][Cap416]::PostMessageW($pg, 0x0015, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 600
                $resp = [Drv098f]::Send($sh, 0, 0, 0, 10000); $ms = Repaint-Ok $sh
                Row $t 'FC-SYSCOLOR' (V ($resp -and $ms -ge 0 -and $ms -le 2000)) ("WM_SYSCOLORCHANGE posted to the page: sheet answers {0}, repaint {1:0.0} ms" -f $resp, $ms)
                if (-not $resp -or $ms -lt 0) { $blocked = $true; break }
                # Restore Defaults
                $db = Kid $pg 120
                if ($db) { [void][Cap416]::PostMessageW($db, 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 800 }
                $resp = [Drv098f]::Send($sh, 0, 0, 0, 10000); $ms = Repaint-Ok $sh
                Row $t 'FC-DEFAULTBTN' (V ([bool]$db -and $resp -and $ms -ge 0 -and $ms -le 2000)) ("Restore Defaults pressed (button found {0}): sheet answers {1}, repaint {2:0.0} ms" -f [bool]$db, $resp, $ms)
                if (-not $resp -or $ms -lt 0) { $blocked = $true; break }
            }
        }
        $resp = [Drv098f]::Send((Get-Main $id), 0, 0, 0, 10000)
        if (-not $blocked) { Post-Cmd $sh 2; Start-Sleep -Milliseconds 800 }   # IDCANCEL: nothing stored
        if ([Drv098f]::IsWindow($pm) -and -not $blocked) { Close-Win $pm }
        $cd = if ($resp) { Open-ByCmd $id 862 8 } else { [IntPtr]::Zero }
        Row $t 'FC-ALIVE' (V ($resp -and $cd -ne [IntPtr]::Zero)) ("main window answers WM_NULL {0}; Change Directory opened {1}; a repaint or capture blocked {2}" -f $resp, ($cd -ne [IntPtr]::Zero), $blocked)
        if ($cd -ne [IntPtr]::Zero) { Close-Win $cd }
    }
    finally {
        Kill-Mine $id
        Start-Sleep -Milliseconds 500
        $new = @((Reports) | Where-Object { $reports0 -notcontains $_ })
        $info = @()
        foreach ($r in $new) {
            $p = Join-Path $ReportDir $r
            $info += ($r + ': ' + ((@(Get-Content -LiteralPath $p -TotalCount 30) | Where-Object { $_ -match 'Exception:|CPropPage|::' } | Select-Object -First 6 | ForEach-Object { $_.Trim() }) -join ' / '))
            # the report is evidence of this run: its head (exception and call stacks) is kept in the
            # probe folder; the whole report (module list, disks) moves to %TEMP%\tc513_reports, out of
            # the user's report folder and out of the repository
            $head = @(Get-Content -LiteralPath $p -TotalCount 23)
            [IO.File]::WriteAllLines((Join-Path $ProbeDir ("crash_{0}_{1}_excerpt.txt" -f $Label, $t)), [string[]](@("Excerpt (lines 1-23) of the crash report $r written by the $Label run", '') + $head), (New-Object Text.ASCIIEncoding))
            $keep = Join-Path $env:TEMP 'tc513_reports'; [void][IO.Directory]::CreateDirectory($keep)
            Move-Item -LiteralPath $p -Destination (Join-Path $keep $r) -Force
        }
        Row $t 'FC-CRASH' (V ($new.Count -eq 0)) ("new crash reports during the run: {0}{1}" -f $new.Count, $(if ($info.Count) { ' [' + ($info -join ' ;; ') + ']' } else { '' }))
    }
}

$backup = Join-Path $env:TEMP 'tc513_backup.reg'
$existed = Backup-Reg $backup
$restored = $false
try {
    if ([IO.Directory]::Exists($LP + $FxRoot)) { [IO.Directory]::Delete($LP + $FxRoot, $true) }
    NewDir $StartDir; NewDir $Left
    WriteFile ($Left + '\a.txt') "a`r`n"
    Set-Config
    Out ("fccolors_probe {0} on {1}; OS {2}" -f $Label, $Exe, [Environment]::OSVersion.Version)
    foreach ($th in $Themes.Split(',')) {
        try { Run-Theme ([int]$th) } catch { Row 'THEME' ('RUN-' + $th) 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    }
    # the control inventory: the same in both themes
    foreach ($page in 0..2) {
        if ($script:Inv.ContainsKey("DARK $page") -and $script:Inv.ContainsKey("DEFAULT $page")) {
            $same = ($script:Inv["DARK $page"] -ceq $script:Inv["DEFAULT $page"])
            Row 'BOTH' ("FC-INV-SAME-{0}" -f $page) (V $same) $(if ($same) { 'the page shows the same controls (class, id, text) in Dark and in Default' } else { 'DARK: ' + $script:Inv["DARK $page"] + ' || DEFAULT: ' + $script:Inv["DEFAULT $page"] })
        }
    }
    if ($script:Inv.ContainsKey('DARK items') -and $script:Inv.ContainsKey('DEFAULT items')) {
        Row 'BOTH' 'FC-ITEMS-SAME' (V ($script:Inv['DARK items'] -ceq $script:Inv['DEFAULT items'])) ("DARK {0} / DEFAULT {1}" -f $script:Inv['DARK items'], $script:Inv['DEFAULT items'])
    }
    # speed against the before run
    $before = @{}
    if ($BeforeLabel -and (Test-Path $BeforeNum)) { foreach ($l in (Get-Content -LiteralPath $BeforeNum)) { if ($l -match '^MEDIAN (\S+) (\d) ([\d.]+)$') { $before["MEDIAN $($Matches[1]) $($Matches[2])"] = [double]::Parse($Matches[3], [Globalization.CultureInfo]::InvariantCulture) } } }
    foreach ($k in @($script:Num.Keys | Sort-Object)) {
        $now = $script:Num[$k]; $parts = $k.Split(' ')
        if ($before.ContainsKey($k)) { $ref = $before[$k]; $what = "the $BeforeLabel run" }
        elseif ($script:Num.ContainsKey("MEDIAN DEFAULT $($parts[2])") -and $parts[1] -eq 'DARK') { $ref = $script:Num["MEDIAN DEFAULT $($parts[2])"]; $what = "this run's Default (no $BeforeLabel value)" }
        else { continue }
        $bound = [Math]::Max($ref * 1.2, $ref + 5)
        Row $parts[1] ("FC-SPEED-{0}" -f $parts[2]) (V ($now -le $bound)) ("repaint median {0:0.0} ms; {1} {2:0.0} ms; bound {3:0.0} ms" -f $now, $what, $ref, $bound)
    }
}
catch { Row 'PROBE' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $FxRoot)) { [IO.Directory]::Delete($LP + $FxRoot, $true) } } catch { }
    Out ("registry restored+identical: {0}" -f $restored)
    [IO.File]::WriteAllLines($NumFile, [string[]]@($script:Num.Keys | Sort-Object | ForEach-Object { [string]::Format([Globalization.CultureInfo]::InvariantCulture, "{0} {1:0.000}", $_, $script:Num[$_]) }), (New-Object Text.ASCIIEncoding))
    $fails = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ("ROWS: {0} FAIL" -f $fails)
    [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding))
}
