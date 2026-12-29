<#
.SYNOPSIS
    Feature 566: in Dark the whole Configuration window flashed when a page was shown for the first time.
.DESCRIPTION
    The portable edition (settings of its own, lib550.ps1) on the hidden desktop. Every page of Configuration is
    selected twice; right after each switch, before the program paints, the areas Windows holds as "to be painted" are read:
    of the frame, of the tree and of the OK button. A switch may ask only for the page's place, never for the tree, the
    button or the frame beside the page. Then the frame's look (a live switch of the visual style, a picture).
.EXAMPLE
    powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc566\log.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\566-configuration-first-page-flash\probe\flash566_probe.ps1 -Exe %TEMP%\tc566\after_portable\tandemcommander.exe -OutDir %TEMP%\tc566\out_after -Data %TEMP%\tc566\data_after"
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir,
      [Parameter(Mandatory = $true)][string]$Data, [string]$Themes = 'Dark,Default')
. (Join-Path $PSScriptRoot '..\..\550-dark-calmer-panel\probe\lib550.ps1')
$Data = [IO.Path]::GetFullPath($Data); $StartDir = "$Data\other"
if (Test-Path -LiteralPath $Data) { Write-Output 'NOT RUN: -Data must be a new folder'; exit 3 }
if (-not ('P566' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
public static class P566
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int l, t, r, b; }
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint ms, out IntPtr r);
    [DllImport("user32.dll")] static extern bool GetUpdateRect(IntPtr h, out RECT r, bool erase);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    public static IntPtr Send(IntPtr h, uint m, long w, IntPtr l) { IntPtr r; SendMessageTimeoutW(h, m, (IntPtr)w, l, 0, 15000, out r); return r; }
    static string Upd(IntPtr h) { RECT r; return GetUpdateRect(h, out r, false) ? string.Format("{0}x{1}", r.r - r.l, r.b - r.t) : "-"; }
    // the items of the tree in their order, everything expanded
    public static List<IntPtr> Items(IntPtr tree) { var o = new List<IntPtr>(); Walk(tree, Send(tree, 0x110A, 0, IntPtr.Zero), o); return o; }
    static void Walk(IntPtr tree, IntPtr it, List<IntPtr> o)
    {
        for (; it != IntPtr.Zero; it = Send(tree, 0x110A, 1, it)) { o.Add(it); Send(tree, 0x1102, 2, it); Walk(tree, Send(tree, 0x110A, 4, it), o); }
    }
    public static string Sheet(IntPtr sheet, IntPtr ok, int page) { Send(sheet, 0x0465, page, IntPtr.Zero); return Upd(ok); } // PSM_SETCURSEL
    // the switch, and what waits to be painted right after it: frame, tree, OK
    public static string[] Select(IntPtr dlg, IntPtr tree, IntPtr ok, IntPtr item)
    {
        Send(tree, 0x110B, 9, item);
        return new string[] { Upd(dlg), Upd(tree), Upd(ok) };
    }
}
'@
}
$script:passes = 0; $script:fails = 0
function Check([string]$Name, [bool]$Ok, [string]$Facts) { if ($Ok) { $script:passes++ } else { $script:fails++ }; Out ('{0}  {1}: {2}' -f $(if ($Ok) { 'PASS' } else { 'FAIL' }), $Name, $Facts) }
try {
    [void][IO.Directory]::CreateDirectory("$Data\other")
    Make-Master
    foreach ($theme in $Themes.Split(',')) {
        $Id = Start-With @{ 'Theme Mode' = ('dword:0000000' + [int]($theme -eq 'Dark')) } "$Data\other"
        try {
            $known = Get-Tops $Id; Post-Cmd (Get-Main $Id) 686
            $dlg = [IntPtr]::Zero; $sw = [Diagnostics.Stopwatch]::StartNew()
            while ($sw.Elapsed.TotalSeconds -lt 15 -and $dlg -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 200; $n = @(Get-Tops $Id | Where-Object { $known -notcontains $_ -and [Drv098f]::Cls($_) -eq '#32770' }); if ($n.Count) { $dlg = $n[0] } }
            if ($dlg -eq [IntPtr]::Zero) { throw 'Configuration did not open' }
            $tree = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'SysTreeView32' })[0]
            $ok = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::GetDlgCtrlID($_) -eq 5 -and [Drv098f]::GetParent($_) -eq $dlg })[0]
            $items = [P566]::Items($tree); [void][P566]::Send($tree, 0x110B, 9, $items[0]); Start-Sleep -Milliseconds 700
            foreach ($round in 'first', 'second') {
                $pages = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::GetParent($_) -eq $dlg -and [Drv098f]::IsWindowVisible($_) })
                $pr = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($pages[0], [ref]$pr); $page = '{0}x{1}' -f ($pr.Right - $pr.Left), ($pr.Bottom - $pr.Top)
                $frame = 0; $okn = 0; $treeWhole = 0; $list = @()
                $tr = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($tree, [ref]$tr); $th = $tr.Bottom - $tr.Top
                for ($i = 1; $i -lt $items.Count; $i++) {
                    $u = [P566]::Select($dlg, $tree, $ok, $items[$i])
                    if ($u[0] -ne '-' -and $u[0] -ne $page) { $frame++ }; if ($u[2] -ne '-') { $okn++ }
                    if ($u[1] -ne '-' -and [int]$u[1].Split('x')[1] -gt $th - 10) { $treeWhole++ }
                    $list += ($u -join '/'); Start-Sleep -Milliseconds 250
                }
                Check ("{0}, {1} visit of {2} pages" -f $theme, $round, ($items.Count - 1)) ($frame -eq 0 -and $okn -eq 0 -and $treeWhole -eq 0) ("asked to paint again: the frame beside the page ({4}) {0}, the whole tree {1}, OK {2} times; frame/tree/OK of the first three: {3}" -f $frame, $treeWhole, $okn, ($list[0..2] -join ' '), $page)
            }
            Shoot $dlg ("config_$theme") 'Window'
            # the system's visual style is refreshed: the frame themes its own controls again and the program goes on
            [void][Drv098f]::PostMessageW($dlg, 0x031A, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 700
            Check "$theme, WM_THEMECHANGED" ([Drv098f]::Send($dlg, 0, 0, 0, 5000)) 'the window answers'
            Shoot $dlg ("config_${theme}_themechanged") 'Window'
            [void][Drv098f]::PostMessageW($dlg, 0x0111, [IntPtr]2, [IntPtr]::Zero); Start-Sleep -Milliseconds 500
            # a property sheet of a plug-in (its frame is comctl32's) takes the same way: the first one with several pages
            $known = Get-Tops $Id; Post-Cmd (Get-Main $Id) 815; Start-Sleep -Milliseconds 1500
            $pm = @(Get-Tops $Id | Where-Object { $known -notcontains $_ -and [Drv098f]::Cls($_) -eq '#32770' })[0]
            $lv = @([Drv098f]::Kids($pm) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2601 })[0]
            $btn = @([Drv098f]::Kids($pm) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2606 })[0]
            $rows = [int][P566]::Send($lv, 0x1004, 0, [IntPtr]::Zero); $sheets = 0
            for ($r = 0; $r -lt $rows -and $sheets -lt 2; $r++) {
                if ($r) { [void][P566]::Send($lv, 0x0100, 0x28, [IntPtr]1); Start-Sleep -Milliseconds 100 } else { [void][P566]::Send($lv, 0x0100, 0x24, [IntPtr]1) }
                if (-not [Drv098f]::IsWindowEnabled($btn)) { continue }
                $k2 = Get-Tops $Id; Post-Cmd $pm 2606; Start-Sleep -Milliseconds 1500
                $sh = @(Get-Tops $Id | Where-Object { $k2 -notcontains $_ -and [Drv098f]::Cls($_) -eq '#32770' })[0]
                if (-not $sh) { continue }
                $tab = @([Drv098f]::Kids($sh) | Where-Object { [Drv098f]::Cls($_) -eq 'SysTabControl32' -and [Drv098f]::GetParent($_) -eq $sh })[0]
                $cnt = if ($tab) { [int][P566]::Send($tab, 0x1304, 0, [IntPtr]::Zero) } else { 0 }
                if ($cnt -gt 1) {
                    $sheets++; $okb = @([Drv098f]::Kids($sh) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 1 -and [Drv098f]::GetParent($_) -eq $sh })[0]
                    foreach ($round in 'first', 'second') {
                        $asked = @(); $n = 0
                        for ($p = 0; $p -lt $cnt; $p++) {
                            if ($round -eq 'first' -and $p -eq 0) { continue }
                            $u = [P566]::Sheet($sh, $okb, $p); if ($u -ne '-') { $n++ }; $asked += $u; Start-Sleep -Milliseconds 400
                            if ($round -eq 'first') { Shoot $sh ("sheet{0}_{1}_{2}" -f $sheets, $theme, $p) 'Window' }
                        }
                        Check ("{0}, sheet '{1}', {2} visit of its pages" -f $theme, [Drv098f]::Txt($sh), $round) ($n -eq 0) ("OK asked to paint again {0} times ({1})" -f $n, ($asked -join ' '))
                    }
                }
                [void][Drv098f]::PostMessageW($sh, 0x0111, [IntPtr]2, [IntPtr]::Zero); Start-Sleep -Milliseconds 700
            }
            if (-not $sheets) { Out "NOT DRIVEN  $theme, a sheet of a plug-in: none found" }
            [void][Drv098f]::PostMessageW($pm, 0x0111, [IntPtr]2, [IntPtr]::Zero); Start-Sleep -Milliseconds 500
        }
        finally { Stop-P $Id }
    }
}
catch { $script:fails++; Out ('FAIL  the probe itself: ' + $_ + ' ' + $_.ScriptStackTrace) }
finally { Remove-Item -LiteralPath $Data -Recurse -Force -ErrorAction SilentlyContinue }
Out ("== {0} PASS / {1} FAIL" -f $script:passes, $script:fails)
exit [int]($script:fails -gt 0)
