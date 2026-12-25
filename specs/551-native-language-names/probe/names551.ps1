<#
.SYNOPSIS
    Feature 551: the names in the language list and on the Language page of the configuration.
.DESCRIPTION
    Runs on the hidden desktop on a portable copy (lib550.ps1 refuses anything else). One language and one theme a run:
      NAMES   every row of the list has the language's own name (expected551.tsv), in the order of the files
      FIT     no name and no path is wider than its column, no horizontal scroll bar
      SELECT  the row of the program's language is selected
      FIELD   the field of the page equals the row, before and after another language was chosen
      REFRESH the same after the button Refresh
      PLUGIN  the list for a plug-in without the program's language (ZIP) - only with -Plugin
    Exit code = number of FAIL rows.
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir, [string]$Lang = 'english', [string]$Theme = 'default', [switch]$Plugin)
. (Join-Path $PSScriptRoot '..\..\550-dark-calmer-panel\probe\lib550.ps1')
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class N551
{
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint ms, out IntPtr r);
    [DllImport("user32.dll")] static extern int GetWindowLongW(IntPtr h, int i);
    [DllImport("kernel32.dll")] static extern IntPtr OpenProcess(uint a, bool i, int pid);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll")] static extern IntPtr VirtualAllocEx(IntPtr p, IntPtr a, IntPtr n, uint t, uint pr);
    [DllImport("kernel32.dll")] static extern bool VirtualFreeEx(IntPtr p, IntPtr a, IntPtr n, uint t);
    [DllImport("kernel32.dll")] static extern bool WriteProcessMemory(IntPtr p, IntPtr a, byte[] b, IntPtr n, IntPtr w);
    [DllImport("kernel32.dll")] static extern bool ReadProcessMemory(IntPtr p, IntPtr a, byte[] b, IntPtr n, IntPtr r);
    public static long Msg(IntPtr h, uint m, long w, long l)
    {
        IntPtr r;
        if (SendMessageTimeoutW(h, m, (IntPtr)w, (IntPtr)l, 0, 10000, out r) == IntPtr.Zero) throw new Exception("message " + m + " not answered");
        return r.ToInt64();
    }
    public static bool HScroll(IntPtr h) { return (GetWindowLongW(h, -16) & 0x00100000) != 0; }
    // the text of a cell and its width in pixels as the list draws it
    public static string Cell(int pid, IntPtr list, int row, int col, out int width)
    {
        IntPtr p = OpenProcess(0x38, false, pid);
        if (p == IntPtr.Zero) throw new Exception("process not opened");
        IntPtr m = VirtualAllocEx(p, IntPtr.Zero, (IntPtr)4096, 0x3000, 4);
        try
        {
            byte[] item = new byte[88];
            BitConverter.GetBytes(1).CopyTo(item, 0);
            BitConverter.GetBytes(row).CopyTo(item, 4);
            BitConverter.GetBytes(col).CopyTo(item, 8);
            BitConverter.GetBytes(m.ToInt64() + 256).CopyTo(item, 24);
            BitConverter.GetBytes(1000).CopyTo(item, 32);
            WriteProcessMemory(p, m, item, (IntPtr)item.Length, IntPtr.Zero);
            int n = (int)Msg(list, 0x1073, row, m.ToInt64()); // LVM_GETITEMTEXTW
            width = (int)Msg(list, 0x1057, 0, m.ToInt64() + 256); // LVM_GETSTRINGWIDTHW
            byte[] t = new byte[n * 2];
            if (n > 0) ReadProcessMemory(p, (IntPtr)(m.ToInt64() + 256), t, (IntPtr)t.Length, IntPtr.Zero);
            return Encoding.Unicode.GetString(t);
        }
        finally { VirtualFreeEx(p, m, IntPtr.Zero, 0x8000); CloseHandle(p); }
    }
}
'@
$Want = @([IO.File]::ReadAllLines((Join-Path $PSScriptRoot 'expected551.tsv'), [Text.Encoding]::UTF8) | Where-Object { $_ } | ForEach-Object { , $_.Split("`t") })
$Shot = ($Lang + '_' + $Theme)
$StartDir = Join-Path (Split-Path -Parent $Exe) 'start551'
[void][IO.Directory]::CreateDirectory($StartDir)

function Ctl([IntPtr]$Dlg, [int]$Id) { foreach ($k in [Drv098f]::Kids($Dlg)) { if ([Drv098f]::GetDlgCtrlID($k) -eq $Id -and [Drv098f]::IsWindowVisible($k)) { return $k } }; return [IntPtr]::Zero }
# the list window of the program: waited for, other boxes met on the way are answered with OK
function Wait-List([int]$Id, [double]$Seconds = 15) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        foreach ($h in (Get-Tops $Id)) {
            if ((Ctl $h 1031) -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 500; return $h }
            if ($Plugin -and [Drv098f]::Cls($h) -eq '#32770') { $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1; if ($b) { Out ('  box: ' + (WinDesc $h)); Click $b; Start-Sleep -Milliseconds 500 } }
        }
        Start-Sleep -Milliseconds 100
    }
    return [IntPtr]::Zero
}
function Read-List([int]$Id, [IntPtr]$Dlg, [string]$Case) {
    $l = Ctl $Dlg 1031
    $n = [N551]::Msg($l, 0x1004, 0, 0)
    $c0 = [N551]::Msg($l, 0x101D, 0, 0); $c1 = [N551]::Msg($l, 0x101D, 1, 0)
    $rows = @(); $bad = @(); $cut = @(); $max0 = 0; $max1 = 0
    for ($i = 0; $i -lt $n; $i++) {
        $w0 = 0; $w1 = 0
        $name = [N551]::Cell($Id, $l, $i, 0, [ref]$w0); $path = [N551]::Cell($Id, $l, $i, 1, [ref]$w1)
        $rows += , @($name, $path)
        $max0 = [Math]::Max($max0, $w0); $max1 = [Math]::Max($max1, $w1)
        $e = @($Want | Where-Object { ('lang\' + $_[0]) -eq $path })
        if ($e.Count -ne 1 -or $e[0][1] -cne $name) { $bad += ('{0}={1}' -f $path, (Esc $name)) }
        # a list draws a text with 6 pixels on each side (the first column 2 and 6 at least)
        if ($w0 + 8 -gt $c0) { $cut += $path + ' name' }
        if ($w1 + 12 -gt $c1) { $cut += $path + ' path' }
    }
    $order = ($rows | ForEach-Object { $_[1] }) -join ','
    $sorted = $order -eq ((Get-ChildItem -LiteralPath $script:SlgDir -Filter '*.slg' | ForEach-Object { 'lang\' + $_.Name }) -join ',')
    Row $Case 'NAMES' (V ($n -eq $script:SlgCount -and -not $bad.Count -and $sorted)) ("{0} rows, order of the files {1}, not the own name: {2} {3}" -f $n, $sorted, $bad.Count, ($bad -join '; '))
    $hs = [N551]::HScroll($l)
    Row $Case 'FIT' (V (-not $cut.Count -and -not $hs)) ("columns {0} + {1}, widest name {2}, widest path {3}, horizontal bar {4}, cut: {5}" -f $c0, $c1, $max0, $max1, $hs, ($cut -join '; '))
    $sel = [N551]::Msg($l, 0x100C, -1, 2)
    return [pscustomobject]@{ Rows = $rows; Sel = $sel; List = $l }
}
$nf = 1
try {
    Out ("names551 {0} {1}; Windows display language {2}" -f $Lang, $Theme, (Get-UICulture).Name)
    $script:SlgDir = Join-Path (Split-Path -Parent $Exe) 'lang'
    $script:SlgCount = @(Get-ChildItem -LiteralPath $script:SlgDir -Filter '*.slg').Count
    Make-Master
    $cfg = @{ 'Language' = '"' + $Lang + '.slg"'; 'Theme Mode' = $(if ($Theme -eq 'dark') { 'dword:00000001' } else { 'dword:00000000' }) }
    $id = Start-With $cfg $StartDir
    try {
        if ($Plugin) {
            $zipLang = Join-Path (Split-Path -Parent $Exe) 'plugins\zip\lang'
            $script:SlgDir = $zipLang; $script:SlgCount = @(Get-ChildItem -LiteralPath $zipLang -Filter '*.slg').Count
            Add-Type -AssemblyName System.IO.Compression.FileSystem
            $zip = $StartDir + '\a.zip'; if ([IO.File]::Exists($zip)) { [IO.File]::Delete($zip) }
            $z = [IO.Compression.ZipFile]::Open($zip, 'Create'); [void]$z.CreateEntry('a.txt'); $z.Dispose()
            [void](Do-ChangeDir $id $zip)
            $dlg = Wait-List $id 20
            if ($dlg -eq [IntPtr]::Zero) { Row 'PLUGIN' 'OPEN' 'FAIL' ('no list; windows: ' + ((Get-Tops $id | ForEach-Object { WinDesc $_ }) -join ' || ')) }
            else { [void](Read-List $id $dlg 'PLUGIN'); Shoot $dlg ($Shot + '_plugin') 'Window'; Post-Cmd $dlg 1; Start-Sleep -Milliseconds 800 }
            return
        }
        $cfgDlg = Open-ByCmd $id 686
        $tree = [Drv098f]::Kids($cfgDlg) | Where-Object { [Drv098f]::Cls($_) -eq 'SysTreeView32' } | Select-Object -First 1
        # walk the pages until the one with the field shows
        $todo = New-Object System.Collections.Stack; $root = [N551]::Msg($tree, 0x110A, 0, 0); $todo.Push($root)
        $field = [IntPtr]::Zero
        while ($todo.Count -and $field -eq [IntPtr]::Zero) {
            $it = $todo.Pop()
            [void][N551]::Msg($tree, 0x110B, 9, $it); Start-Sleep -Milliseconds 60
            $field = Ctl $cfgDlg 388
            $nx = [N551]::Msg($tree, 0x110A, 1, $it); if ($nx) { $todo.Push($nx) }
            $ch = [N551]::Msg($tree, 0x110A, 4, $it); if ($ch) { $todo.Push($ch) }
        }
        if ($field -eq [IntPtr]::Zero) { throw 'the Language page was not found' }
        $before = [Drv098f]::GetText($field, 5000)
        Shoot $cfgDlg ($Shot + '_page') 'Window'
        Click (Ctl $cfgDlg 387)
        $dlg = Wait-List $id
        if ($dlg -eq [IntPtr]::Zero) { throw 'the language list did not open' }
        $r = Read-List $id $dlg 'LIST'
        $selName = if ($r.Sel -ge 0) { $r.Rows[$r.Sel][0] } else { '-' }
        Row 'LIST' 'SELECT' (V ($r.Sel -ge 0 -and $r.Rows[$r.Sel][1] -eq ('lang\' + $Lang + '.slg'))) ('row {0}: {1}' -f $r.Sel, (Esc $selName))
        Row 'PAGE' 'FIELD' (V ($before -ceq $selName)) ('field {0}' -f (Esc $before))
        Shoot $dlg ($Shot + '_list') 'Window'
        Click (Ctl $dlg 1028); Start-Sleep -Milliseconds 1200
        [void](Read-List $id $dlg 'REFRESH')
        [void][N551]::Msg($r.List, 0x0100, $(if ($r.Sel -gt 0) { 0x26 } else { 0x28 }), 1); Start-Sleep -Milliseconds 200
        $sel2 = [N551]::Msg($r.List, 0x100C, -1, 2)
        Shoot $dlg ($Shot + '_list2') 'Window'
        Post-Cmd $dlg 1; Start-Sleep -Milliseconds 900
        $after = [Drv098f]::GetText($field, 5000)
        Row 'PAGE' 'CHOSEN' (V ($sel2 -ne $r.Sel -and $after -ceq $r.Rows[$sel2][0])) ('row {0}, field {1}' -f $sel2, (Esc $after))
        Post-Cmd $cfgDlg 2; Start-Sleep -Milliseconds 500
    }
    finally { Stop-P $id }
}
catch { Row 'PROBE' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Kill-Mine $p } }
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ("Rows: PASS {0}, FAIL {1}" -f @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count, $nf)
}
exit $nf
