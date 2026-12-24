<#
.SYNOPSIS
    Feature 546: every window of the core and of the 21 shipped plug-ins that the probe can open keeps the
    letters of its texts, whatever the system code page is.

.DESCRIPTION
    -Tree is a COPY of the portable edition below %TEMP% (private configuration; the registry key of the
    installed program is not touched). Two ways of use:
      patched   english.slg of the program and of every plug-in went through patch_slg.py (feature 527):
                every e is U+0436, every o U+4E2D - no code page of Windows holds both
      language  -Language czech.slg on a system with a code page that lacks its letters (Windows Sandbox)
    -Words is the file written by mkfix546.py: the words as they look when their letters are lost.
    -Data is the folder made by "mkfix546.py data" (it is copied; the names hold U+0159, U+65E5, ...).
    The probe opens a window, reads everything it can (title, controls, menu, list columns and cells, tabs,
    trees, status bars), writes the texts to the output and judges them:
      PASS        no text lost a letter and at least one text holds a letter the code page lacks
      NO LETTER   no text lost a letter, but no text of the window could have lost one either
      FAIL        a word of -Words is there, or UTF-8 read in the code page, or a wanted text is missing
      NOT DRIVEN  the window did not appear
    A picture of every window goes to -Shots, only through tools\probe_capture.ps1 (feature 543).
    What a window paints itself (panels, painted menus) is judged on the pictures.
    MUST run through tools\run_on_hidden_desktop.ps1. Exit code = number of FAIL rows.
#>
param(
    [Parameter(Mandatory = $true)][string]$Tree,
    [Parameter(Mandatory = $true)][string]$Data,
    [Parameter(Mandatory = $true)][string]$Words,
    [string]$Tag = 'a',
    [string]$Language = 'english.slg',
    [string]$HasRx = '[\u0436\u4E2D]',
    [string]$OutFile,
    [string[]]$Only,
    [string]$Shots,
    [int]$Port = 21546,
    [string]$Python = 'python',
    [switch]$Dark,       # feature 549: the Dark theme
    [switch]$Clip,       # feature 549: a CLIP line for every text that does not fit its control (never a FAIL)
    [int]$ClipPoints = 8 # the font size of the dialogs in the tree (12 = the layout of 150 %)
)
$ErrorActionPreference = 'Stop'
$Specs = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..')).Path
$Tree = (Resolve-Path -LiteralPath $Tree).Path
if (-not $Tree.StartsWith([IO.Path]::GetFullPath($env:TEMP).TrimEnd('\') + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'the tree must be a copy below %TEMP%' }
$Exe = Join-Path $Tree 'tandemcommander.exe'
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' }) }
. (Join-Path $Specs '098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $PSScriptRoot '..\..\..\tools\probe_capture.ps1')
if ($Clip) { . (Join-Path $Specs '549-chinese-russian-ukrainian-on\probe\clip549.ps1') }
$src = [IO.File]::ReadAllText((Join-Path $Specs '522-plugin-encoding-strict\probe\enc522_probe.ps1'))
Add-Type -TypeDefinition ([regex]::Match($src, "(?s)-TypeDefinition @'\r?\n(.*?)\r?\n'@").Groups[1].Value)
Add-Type -TypeDefinition @'
using System; using System.Collections.Generic; using System.Runtime.InteropServices; using System.Text;
public static class Drv546
{
    [DllImport("user32.dll")] public static extern IntPtr GetMenu(IntPtr h);
    [DllImport("user32.dll")] static extern IntPtr GetSubMenu(IntPtr m, int i);
    [DllImport("user32.dll")] static extern int GetMenuItemCount(IntPtr m);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetMenuStringW(IntPtr m, uint i, StringBuilder s, int n, uint f);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint t, out IntPtr r);
    [DllImport("user32.dll", CharSet = CharSet.Unicode, EntryPoint = "SendMessageTimeoutW")] static extern IntPtr SendBuf(IntPtr h, uint m, IntPtr w, StringBuilder l, uint f, uint t, out IntPtr r);
    [DllImport("kernel32.dll")] static extern IntPtr OpenProcess(uint a, bool i, uint pid);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll")] static extern IntPtr VirtualAllocEx(IntPtr p, IntPtr a, UIntPtr n, uint t, uint x);
    [DllImport("kernel32.dll")] static extern bool VirtualFreeEx(IntPtr p, IntPtr a, UIntPtr n, uint t);
    [DllImport("kernel32.dll")] static extern bool WriteProcessMemory(IntPtr p, IntPtr a, byte[] b, int n, out IntPtr w);
    [DllImport("kernel32.dll")] static extern bool ReadProcessMemory(IntPtr p, IntPtr a, byte[] b, int n, out IntPtr r);
    static long S(IntPtr h, uint m, long w, long l) { IntPtr r; return SendMessageTimeoutW(h, m, (IntPtr)w, (IntPtr)l, 0, 4000, out r) == IntPtr.Zero ? 0 : r.ToInt64(); }
    public static long Send(IntPtr h, uint m, long w, long l) { return S(h, m, w, l); }
    static void Menu(IntPtr m, List<string> o, int depth)
    {
        int n = GetMenuItemCount(m);
        for (int i = 0; i < n && i < 100; i++)
        {
            var s = new StringBuilder(2000); GetMenuStringW(m, (uint)i, s, 2000, 0x400);
            if (s.Length > 0) o.Add("menu: " + s);
            IntPtr k = GetSubMenu(m, i); if (k != IntPtr.Zero && depth < 4) Menu(k, o, depth + 1);
        }
    }
    const int Head = 128, Cch = 4096;
    // sends 'msg' with a structure of the control's process; the text buffer lies behind the structure
    static string Item(IntPtr p, IntPtr mem, IntPtr h, uint msg, long w, byte[] st, int ptrAt)
    {
        IntPtr x; long text = mem.ToInt64() + Head;
        BitConverter.GetBytes(text).CopyTo(st, ptrAt);
        WriteProcessMemory(p, mem, st, Head, out x);
        WriteProcessMemory(p, (IntPtr)text, new byte[2], 2, out x);
        S(h, msg, w, mem.ToInt64());
        return Read(p, (IntPtr)text);
    }
    static string Read(IntPtr p, IntPtr at)
    {
        IntPtr x; var b = new byte[Cch * 2]; if (!ReadProcessMemory(p, at, b, b.Length, out x)) return "";
        var c = new char[Cch]; Buffer.BlockCopy(b, 0, c, 0, b.Length); int n = Array.IndexOf(c, '\0'); if (n < 0) n = Cch;
        return new string(c, 0, n);
    }
    static byte[] St(params int[] atValue) { var b = new byte[Head]; for (int i = 0; i < atValue.Length; i += 2) BitConverter.GetBytes(atValue[i + 1]).CopyTo(b, atValue[i]); return b; }
    static void Tree(IntPtr p, IntPtr mem, IntPtr h, long item, List<string> o)
    {
        for (int g = 0; item != 0 && g < 300; g++)
        {
            var st = St(0, 0x11, 32, Cch); BitConverter.GetBytes(item).CopyTo(st, 8);
            string t = Item(p, mem, h, 0x113E, 0, st, 24); if (t != "") o.Add("tree: " + t);
            Tree(p, mem, h, S(h, 0x110A, 4, item), o);
            item = S(h, 0x110A, 1, item);
        }
    }
    static void List(IntPtr h, uint count, uint get, uint len, string tag, List<string> o)
    {
        long n = Math.Min(80, S(h, count, 0, 0));
        for (long i = 0; i < n; i++)
        {
            long l = S(h, len, i, 0); if (l <= 0 || l > 8000) continue;
            var s = new StringBuilder((int)l + 10); IntPtr r; SendBuf(h, get, (IntPtr)i, s, 0, 4000, out r); if (s.Length > 0) o.Add(tag + s);
        }
    }
    // the parts of a control WM_GETTEXT does not give
    public static List<string> Parts(IntPtr h)
    {
        var o = new List<string>(); var c = new StringBuilder(256); GetClassNameW(h, c, 256); string cls = c.ToString();
        if (cls == "ComboBox") { List(h, 0x0146, 0x0148, 0x0149, "combo: ", o); return o; }
        if (cls == "ListBox") { List(h, 0x018B, 0x0189, 0x018A, "listbox: ", o); return o; }
        if (cls != "SysListView32" && cls != "SysHeader32" && cls != "SysTabControl32" && cls != "SysTreeView32" && cls != "msctls_statusbar32") return o;
        uint pid; GetWindowThreadProcessId(h, out pid);
        IntPtr p = OpenProcess(0x0008 | 0x0010 | 0x0020 | 0x0400, false, pid); if (p == IntPtr.Zero) return o;
        IntPtr mem = VirtualAllocEx(p, IntPtr.Zero, (UIntPtr)(uint)(Head + Cch * 2), 0x3000, 4);
        try
        {
            if (cls == "SysHeader32") { long n = S(h, 0x1200, 0, 0); for (long i = 0; i < n && i < 50; i++) o.Add("column: " + Item(p, mem, h, 0x120B, i, St(0, 2, 24, Cch), 8)); }
            if (cls == "SysTabControl32") { long n = S(h, 0x1304, 0, 0); for (long i = 0; i < n && i < 50; i++) o.Add("tab: " + Item(p, mem, h, 0x133C, i, St(0, 1, 24, Cch), 16)); }
            if (cls == "SysTreeView32") Tree(p, mem, h, S(h, 0x110A, 0, 0), o);
            if (cls == "msctls_statusbar32") { long n = S(h, 0x0406, 0, 0); for (long i = 0; i < n && i < 20; i++) { IntPtr x; WriteProcessMemory(p, mem, new byte[Head * 2], Head * 2, out x); if ((S(h, 0x040C, i, 0) >> 16 & 0x1000) != 0) { o.Add("status: <painted by the program>"); continue; } S(h, 0x040D, i, mem.ToInt64()); string t = Read(p, mem); if (t != "") o.Add("status: " + t); } }
            if (cls == "SysListView32")
            {
                IntPtr hd = (IntPtr)S(h, 0x101F, 0, 0); long cols = hd == IntPtr.Zero ? 1 : Math.Max(1, S(hd, 0x1200, 0, 0)); long n = Math.Min(40, S(h, 0x1004, 0, 0));
                for (long i = 0; i < n; i++) for (int j = 0; j < cols && j < 12; j++) { string t = Item(p, mem, h, 0x1073, i, St(0, 1, 8, j, 32, Cch), 24); if (t != "") o.Add("cell: " + t); }
            }
        }
        finally { VirtualFreeEx(p, mem, UIntPtr.Zero, 0x8000); CloseHandle(p); }
        return o;
    }
    public static List<string> MenuOf(IntPtr h)
    {
        var o = new List<string>(); IntPtr m = GetMenu(h); var c = new StringBuilder(256); GetClassNameW(h, c, 256);
        if (c.ToString() == "#32768") m = (IntPtr)S(h, 0x01E1, 0, 0);
        if (m != IntPtr.Zero) Menu(m, o, 0);
        return o;
    }
}
'@
$Root = $TempRoot + '\tc546p_' + $Tag
$StartDir = $Root + '\start'
$Name = 'p' + [char]0x0159 + [char]0x00ED + 'li' + [char]0x0161 + ' ' + [char]0x65E5 + [char]0x672C
$NameRx = 'p\u0159\u00EDli\u0161 \u65E5\u672C'
$NameLost = 'p[\u0159r?].li[\u0161s\u009A?] \?\?'
# UTF-8 read in the code page 1250 or 1252: first letters C3-C5, D0, D1, E4-E6 with a following 80-BF
$Moji = '\uFFFD|[\u0110\u00D0]\u00B6|\u00E4\u00B8|[\u0102\u00C3][\u00A0-\u00BF\u02C7-\u02DD\u0104\u0141\u013D\u201A-\u203A\u0160-\u0179]|\u00C4[\u0164\u0165\u0179\u0164\u2039-\u203A\u203A\u008D\u0152\u0178\u2122]|[\u0139\u00C5][\u02C7\u2122\u02DC\u2018\u2019\u0141\u013E\u00A1\u00A5\u00AF\u017B\u017D\u017E\u0104\u00BE]'
$Lost = New-Object 'Collections.Generic.HashSet[string]'
foreach ($w in [IO.File]::ReadAllLines((Resolve-Path -LiteralPath $Words).Path)) { if ($w) { [void]$Lost.Add($w) } }
$Reg = Join-Path $Tree 'settings\tandemcommander.reg'
$Master = $null
$UU = New-Object Text.UnicodeEncoding($false, $true)
function Remove-Root {   # the objects of a Git repository are read-only
    try {
        if (-not [IO.Directory]::Exists($LP + $Root)) { return }
        foreach ($f in [IO.Directory]::GetFiles($LP + $Root, '*', [IO.SearchOption]::AllDirectories)) { [IO.File]::SetAttributes($f, 'Normal') }
        [IO.Directory]::Delete($LP + $Root, $true)
    } catch { Out ('Fixture: ' + $_.Exception.Message) }
}
function Want([string]$n) { return (-not $Only) -or ($Only -contains $n) }

# the bug reports of the portable edition; each one is a FAIL row and is kept next to the output
function Take-Bug-Reports([string]$Case = 'REPORT') {
    $d = Join-Path (Split-Path -Parent $Reg) 'BugReports'
    if (-not [IO.Directory]::Exists($d)) { return }
    foreach ($f in [IO.Directory]::GetFiles($d)) {
        Row $Case 'CRASH' 'FAIL' ('bug report ' + [IO.Path]::GetFileName($f))
        if ($OutFile) { [IO.File]::Copy($f, ($OutFile + '.' + [IO.Path]::GetFileName($f)), $true) }
        [IO.File]::Delete($f)
    }
}
function Set-Settings([string]$Extra) {
    $dir = Split-Path -Parent $Reg
    if ([IO.Directory]::Exists($dir)) { Take-Bug-Reports; [IO.Directory]::Delete($dir, $true) }
    [void][IO.Directory]::CreateDirectory($dir)
    if ($script:Master) { [IO.File]::WriteAllText($Reg, $script:Master + $Extra, $UU); return }
    $k = 'HKEY_CURRENT_USER\Software\Tandem Commander\Settings'
    $theme = if ($Dark) { '"Theme Mode"=dword:00000001' + "`r`n" } else { '' }
    [IO.File]::WriteAllText($Reg, ("Windows Registry Editor Version 5.00`r`n`r`n[$k]`r`n`r`n[$k\Configuration]`r`n`"Language`"=`"$Language`"`r`n$theme`r`n[$k\Configuration\Confirmation]`r`n`"Close Salamander`"=dword:00000000`r`n`r`n[$k\Version]`r`n`"Configuration`"=dword:0000006a`r`n`r`n"), $UU)
}
# Ctrl+Shift+<letter> for menu items of the plug-ins, stored as the user's own choice
$Keys = @('checksum 1 D', 'diskmap 1 E', '7zip 1 J', 'ftp 7 H', 'ftp 5 I', 'gitclient 3 K', 'regedt 1 M', 'regedt 2 N', 'regedt 3 O', 'regedt 4 P', 'sftp 2 Q', 'sftp 3 X', 'sftp 4 7', 'zip 1 Y', 'zip 3 Z', 'zip 4 A')
$script:KeyOf = @{}
function Make-Master {
    Set-Settings ''
    $id = Start-Tc $StartDir
    [void](Look 'START' 'first start' (Get-Main $id))
    Close-New $id @()
    Stop-Tc $id
    $parts = [regex]::Split([IO.File]::ReadAllText($Reg), '(?m)^(?=\[)')
    foreach ($k in $Keys) {
        $dll, $item, $letter = $k -split ' '
        if ($letter -match '\d') { continue }
        $plug = @($parts | Where-Object { $_ -match ('(?m)^"DLL"="' + $dll + '\\\\') } | ForEach-Object { [regex]::Match($_, '^\[(.*)\]').Groups[1].Value }) | Select-Object -First 1
        for ($i = 0; $plug -and $i -lt $parts.Count; $i++) {
            if ($parts[$i].StartsWith('[' + $plug + '\Menu\') -and $parts[$i] -match ('"ID"=dword:{0:x8}' -f [int]$item)) {
                $parts[$i] = [regex]::Replace($parts[$i], '(?m)^"HotKey"=.*\r?\n', '').TrimEnd() + ("`r`n`"HotKey`"=dword:000103{0:x2}`r`n`r`n" -f [int][char]$letter)
                $script:KeyOf[$dll + $item] = $letter
            }
        }
    }
    $script:Master = ($parts -join '').TrimEnd() + "`r`n`r`n"
    Out ('settings prepared; hot keys: ' + (($script:KeyOf.Keys | Sort-Object) -join ' '))
}

function Texts([IntPtr]$H) {
    $r = New-Object Collections.Generic.List[string]
    $t = [Drv098f]::Txt($H); if ($t) { $r.Add('title: ' + $t) }
    foreach ($x in [Drv546]::MenuOf($H)) { $r.Add($x) }
    foreach ($c in [Drv098f]::Kids($H)) {
        $cls = [Drv098f]::Cls($c)
        if ($cls -match 'Chrome|WebView|Intermediate') { continue }
        # the name of a page is its stored title: WM_GETTEXT to a code-page dialog answers through the code page
        $t = if ($cls -eq '#32770') { [Drv098f]::Txt($c) } else { [Drv098f]::GetText($c, 3000) }
        if ($t) { $r.Add($cls + $(if ([Drv098f]::IsWindowVisible($c)) { '' } else { ' hidden' }) + ': ' + $t) }
        foreach ($x in [Drv546]::Parts($c)) { $r.Add($x) }
    }
    return @($r | Select-Object -Unique)
}
$script:Shot = 0
$script:Seen = @{}
function Judge([string]$Case, [string]$What, $Texts, [string[]]$Rx, [string]$Pic) {
    $wrong = @(); $has = 0
    foreach ($t in $Texts) {
        Out ('      ' + $What + ' | ' + (Esc $t))
        if ($t -cmatch $HasRx) { $has++ }
        $bad = ($t -cmatch $Moji) -or ($t -cmatch $NameLost)
        if (-not $bad) {
            foreach ($m in [regex]::Matches($t.Replace('&', ''), '(?:[^\W\d_]|\?)+')) {
                $w = $m.Value
                if ($Lost.Contains($w) -or ($w.EndsWith('?') -and $Lost.Contains($w.Substring(0, $w.Length - 1)))) { $bad = $true; break }
            }
        }
        if ($bad) { $wrong += $t }
    }
    $miss = @($Rx | Where-Object { $q = $_; $q -and -not @($Texts | Where-Object { $_ -cmatch $q }).Count })
    $v = if ($wrong.Count -or $miss.Count) { 'FAIL' } elseif ($has) { 'PASS' } else { 'NO LETTER' }
    Row $Case $What $v ('texts {0}, with such letters {1}; picture {2}; lost: {3}; missing: {4}' -f @($Texts).Count, $has, $Pic, $(if ($wrong.Count) { '' + $wrong.Count + ' ' + ((@($wrong | Select-Object -First 4 | ForEach-Object { (Esc $_).Substring(0, [Math]::Min(90, (Esc $_).Length)) })) -join ' ; ') } else { '0' }), (($miss | ForEach-Object { Esc $_ }) -join ' ; '))
}
function Picture([IntPtr]$H, [string]$Label) {
    if (-not $Shots) { return '-' }
    $script:Shot++
    $n = '{0:000}_{1}.png' -f $script:Shot, ($Label -replace '[^A-Za-z0-9]+', '_')
    try { if (Save-ProbeCapture -Hwnd $H -Path (Join-Path $Shots $n)) { return $n } else { return 'refused' } } catch { return 'error' }
}
function Look([string]$Case, [string]$What, [IntPtr]$H, [string[]]$Rx) {
    $pic = Picture $H ($Case + '_' + $What)
    if ($Clip) {
        foreach ($c in [Drv098f]::Kids($H)) {
            if (-not [Drv098f]::IsWindowVisible($c)) { continue }
            $t = [Drv098f]::GetText($c, 3000); $q = [Clip549]::Check($c, [Drv098f]::Cls($c), $t, $ClipPoints)
            if ($q) { Out ('      CLIP ' + $Case + ' ' + $What + ' #' + [Drv098f]::GetDlgCtrlID($c) + ' ' + $q + ' | ' + (Esc $t)) }
        }
    }
    Judge $Case $What (Texts $H) $Rx $pic
}
function New-Tops([int]$Id, $Known, [double]$Seconds) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        $w = @(Get-Tops $Id | Where-Object { $Known -notcontains $_ -and [Drv098f]::Cls($_) -notmatch 'tooltips|IME|SysShadow' }) | Select-Object -First 1
        if ($w) { return $w }
        if (-not (Test-Alive $Id)) { throw 'the program ended' }
        Start-Sleep -Milliseconds 80
    }
    return [IntPtr]::Zero
}
# closes a window without agreeing to anything: Cancel, No, then the only button, then WM_CLOSE
function Dismiss([IntPtr]$H) {
    if (-not [Drv098f]::IsWindow($H)) { return }
    if ([Drv098f]::Cls($H) -match '32768|Menu|Popup') {   # a menu: Esc, until it is gone (a submenu goes first)
        for ($k = 0; $k -lt 4 -and [Drv098f]::IsWindow($H) -and [Drv098f]::IsWindowVisible($H); $k++) { [void][Drv098f]::PostMessageW($H, 0x0100, [IntPtr]0x1B, [IntPtr]1); Start-Sleep -Milliseconds 150 }
        return
    }
    $b = @(Buttons $H)
    # WM_GETDLGCODE: a push button is DLGC_DEFPUSHBUTTON or DLGC_UNDEFPUSHBUTTON; OK is pressed only when it is the only one
    $push = @($b | Where-Object { ([long][Drv546]::Send($_, 0x0087, 0, 0) -band 0x30) -and [Drv098f]::IsWindowVisible($_) })
    foreach ($want in $(if ($push.Count -eq 1) { 2, 7, 1 } else { 2, 7 })) {
        $x = $b | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $want -and [Drv098f]::IsWindowEnabled($_) } | Select-Object -First 1
        if ($x) { Click $x; break }
    }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 1.2 -and [Drv098f]::IsWindow($H) -and [Drv098f]::IsWindowVisible($H) -and [Drv098f]::IsWindowEnabled($H)) { Start-Sleep -Milliseconds 60 }
    if ([Drv098f]::IsWindow($H) -and [Drv098f]::IsWindowVisible($H) -and [Drv098f]::IsWindowEnabled($H)) {
        [void][Drv098f]::PostMessageW($H, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        Start-Sleep -Milliseconds 400
    }
}
# every other window that is there, looked at once and closed
function Close-New([int]$Id, $Known, [string]$Case = '', [string]$What = '') {
    for ($k = 0; $k -lt 10; $k++) {
        $w = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and $Known -notcontains $_ -and [Drv098f]::Cls($_) -notmatch 'tooltips|IME' })
        if (-not $w.Count) { return }
        foreach ($h in $w) {
            if ($Case -and -not $script:Seen.ContainsKey($h) -and [Drv098f]::IsWindowEnabled($h)) { $script:Seen[$h] = 1; Look $Case ($What + ' +') $h }
            Dismiss $h
        }
    }
}
# does something, looks at the window that appears; $Then drives it further (it gets the window), then all is closed
function Act([string]$Case, [string]$What, [int]$Id, [scriptblock]$Do, [double]$Wait = 6, [string[]]$Rx, [scriptblock]$Then, [int]$Settle = 350) {
    $known = Get-Tops $Id
    try {
        & $Do
        $w = New-Tops $Id $known $Wait
        if ($w -eq [IntPtr]::Zero) { Row $Case $What 'NOT DRIVEN' 'no window'; return }
        Start-Sleep -Milliseconds $Settle
        if (-not [Drv098f]::IsWindow($w)) { $w = New-Tops $Id $known 3; if ($w -eq [IntPtr]::Zero) { Row $Case $What 'NOT DRIVEN' 'the window was gone at once'; return } }
        $script:Seen[$w] = 1
        Look $Case $What $w $Rx
        if ($Then) { & $Then $w }
        Dismiss $w
    }
    catch { Row $Case $What 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace); if (-not (Test-Alive $Id)) { throw } }
    Close-New $Id $known $Case $What
}
# all pages of a property sheet or of a settings window with a tree
function Pages([string]$Case, [string]$What, [IntPtr]$H) {
    $kids = [Drv098f]::Kids($H)
    $tree = $kids | Where-Object { [Drv098f]::Cls($_) -eq 'SysTreeView32' -and [Drv098f]::IsWindowVisible($_) } | Select-Object -First 1
    $tab = $kids | Where-Object { [Drv098f]::Cls($_) -eq 'SysTabControl32' -and [Drv098f]::IsWindowVisible($_) } | Select-Object -First 1
    if ($tree) {
        $item = [Drv546]::Send($tree, 0x110A, 9, 0)
        for ($p = 1; $p -lt 60; $p++) {
            [void][Drv546]::Send($tree, 0x0100, 0x28, 1); [void][Drv546]::Send($tree, 0x0101, 0x28, 1)
            Start-Sleep -Milliseconds 120
            $now = [Drv546]::Send($tree, 0x110A, 9, 0)
            if ($now -eq $item) { break }
            $item = $now
            Look $Case ($What + ' page ' + $p) $H
        }
    }
    elseif ($tab) {
        $n = [Drv546]::Send($tab, 0x1304, 0, 0)
        for ($p = 1; $p -lt $n; $p++) {
            [void][Drv546]::Send($H, 0x0465, $p, 0); Start-Sleep -Milliseconds 200
            Look $Case ($What + ' page ' + $p) $H
        }
    }
}
function Hot([int]$Id, [string]$Item) {
    $l = $script:KeyOf[$Item]; if (-not $l) { throw ('no hot key for ' + $Item) }
    [void][Drv522]::ModKey((Get-LeftList $Id), [int][char]$l, 3)
}
function Main-Text([string]$Case, [string]$What, [int]$Id) { Look $Case $What (Get-Main $Id) }
function Run-Case([string]$Case, [string]$Dir, [scriptblock]$Body, [string]$Extra, [switch]$NoEnd) {
    if (-not (Want $Case)) { return }
    $id = 0; $fatal = $null; $before = Reports; $sw = [Diagnostics.Stopwatch]::StartNew(); $script:Seen = @{}
    try {
        Set-Settings $Extra
        $id = Start-Tc ($Root + '\' + $Dir)
        Key $id 0x24; Key $id 0x23
        & $Body $id
        $fatal = Fatal-Win $id
        if (-not $fatal) { Close-New $id @() $Case 'left over' }
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($NoEnd) { if ($id) { Kill-Mine $id; Row $Case 'END' 'NOT DRIVEN' 'it needs a key of a real keyboard' } } elseif ($id) { End-Row $Case $id $fatal $before }; Take-Bug-Reports $Case; Out ('{0}: {1:0} s' -f $Case, $sw.Elapsed.TotalSeconds) }
}
# opens the archive (or image) in the panel, the panel's picture, and what a broken one says
function Archive([string]$Case, [string]$Ext, [scriptblock]$Good) {
    Run-Case $Case ('arc\' + $Ext) {
        param($id)
        Key $id 0x0D; Start-Sleep -Milliseconds 700
        Close-New $id @() $Case 'open'
        Main-Text $Case 'panel in the archive' $id
        Key $id 0x23
        Act $Case 'view a member' $id { Post-Cmd (Get-Main $id) 742 } 4
        Act $Case 'copy from the archive' $id { Post-Cmd (Get-Main $id) 727 }
        Key $id 0x24; Key $id 0x0D; Start-Sleep -Milliseconds 400; Key $id 0x23
        Act $Case 'unpack' $id { Post-Cmd (Get-Main $id) 851 }
        if ($Good) { & $Good $id }
        [void](Do-ChangeDir $id ($Root + '\arcbad\' + $Ext)); Start-Sleep -Milliseconds 400; Key $id 0x24; Key $id 0x23
        Act $Case 'a broken archive' $id { [void][Drv098f]::PostMessageW((Get-LeftList $id), 0x0100, [IntPtr]0x0D, [IntPtr]1) } 6
    }
}

$srv = $null
try {
    Remove-Root
    & robocopy.exe (Resolve-Path -LiteralPath $Data).Path $Root /E /NFL /NDL /NJH /NJS | Out-Null
    if ($Shots) { [void][IO.Directory]::CreateDirectory($Shots); $Shots = (Resolve-Path -LiteralPath $Shots).Path }
    Out ('ui546_probe: {0}, {1}, ANSI code page {2}, language {3}' -f $Exe, (Get-Date -Format 'yyyy-MM-dd HH:mm'), [Drv098f]::GetACP(), $Language)
    if (-not (Test-Path -LiteralPath ($Root + '\arc\iso'))) {
        NewDir ($Root + '\arc\iso')
        try {
            $fs = New-Object -ComObject IMAPI2FS.MsftFileSystemImage; $fs.FileSystemsToCreate = 3; $fs.VolumeName = 'T546'
            $fs.Root.AddTree($Root + '\core', $false)
            [Drv098f]::SaveStream($fs.CreateResultImage().ImageStream, ($Root + '\arc\iso\' + $Name + '.iso'))
        } catch { Out ('iso fixture: ' + $_.Exception.Message) }
    }
    # the same image, its volume name with a byte of an 8-bit code page (sector 16, offset 40)
    if (-not (Test-Path -LiteralPath ($Root + '\isoraw')) -and (Test-Path -LiteralPath ($Root + '\arc\iso\' + $Name + '.iso'))) {
        NewDir ($Root + '\isoraw')
        $b = [IO.File]::ReadAllBytes($Root + '\arc\iso\' + $Name + '.iso'); $b[16 * 2048 + 41] = 0xC1
        [IO.File]::WriteAllBytes(($Root + '\isoraw\raw.iso'), $b)
    }
    Make-Master

    # ---------------------------------------------------------------- core
    Run-Case 'ABOUT' 'empty' {
        param($id)
        Act 'ABOUT' 'the program' $id { Post-Cmd (Get-Main $id) 2216 }
        for ($i = 0; $i -lt 21; $i++) { Act 'ABOUT' ('plug-in ' + $i) $id { Post-Cmd (Get-Main $id) (5001 + $i) } }
    }
    Run-Case 'CFG' 'empty' {
        param($id)
        for ($i = 0; $i -lt 21; $i++) { Act 'CFG' ('plug-in ' + $i) $id { Post-Cmd (Get-Main $id) (7001 + $i) } 2.5 @() { param($w) Pages 'CFG' ('plug-in ' + $i) $w } }
    }
    Run-Case 'CORECFG' 'core' { param($id) Act 'CORECFG' 'settings' $id { Post-Cmd (Get-Main $id) 686 } 8 @() { param($w) Pages 'CORECFG' 'settings' $w } }
    Run-Case 'CORE' 'core' {
        param($id)
        Main-Text 'CORE' 'main window' $id
        foreach ($c in @(@(727, 'copy'), @(728, 'move'), @(730, 'create folder'), @(747, 'change case'), @(748, 'attributes'),
                @(814, 'convert'), @(815, 'plugins manager'), @(850, 'pack'), @(752, 'drive information'), @(739, 'occupied space'), @(779, 'filter'),
                @(841, 'select'), @(811, 'file list'), @(862, 'change directory'), @(856, 'task list'), @(804, 'customize toolbar'),
                @(744, 'edit new file'), @(934, 'import settings'), @(737, 'compare folders'), @(741, 'find'), @(751, 'user menu'), @(707, 'change drive menu'),
                @(780, 'hot paths menu'), @(819, 'folder history'))) {
            Key $id 0x23
            $rx = if ('copy', 'move' -contains $c[1]) { @($NameRx) } else { @() }
            Act 'CORE' $c[1] $id { Post-Cmd (Get-Main $id) $c[0] } 2.5 $rx
        }
        Main-Text 'CORE' 'main window at the end' $id
    }
    Run-Case 'CORE2' 'core' {
        param($id)
        foreach ($c in @(@(816, 'view with menu'), @(749, 'compress'), @(928, 'encrypt'), @(737, 'compare folders'))) { Key $id 0x23; Act 'CORE2' $c[1] $id { Post-Cmd (Get-Main $id) $c[0] } 4 }
    }
    Run-Case 'COREMSG' 'core' {
        param($id)
        # a copy over a file of the same name, the names in the question
        Act 'COREMSG' 'overwrite' $id {
            $d = Open-ByCmd $id 727
            $e = @([Drv098f]::Kids($d) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' }) | Select-Object -First 1
            [void][Drv098f]::SetText($e, ($Root + '\core2\'), 5000); Click-Ok $d
            Start-Sleep -Milliseconds 1200
        } 8 @($NameRx)
        Act 'COREMSG' 'folder not found' $id { [void](Do-ChangeDir $id ($Root + '\none ' + $Name + '\x')) } 8 @($NameRx)
        Act 'COREMSG' 'bad folder name' $id {
            $d = Open-ByCmd $id 730
            $e = @([Drv098f]::Kids($d) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' }) | Select-Object -First 1
            [void][Drv098f]::SetText($e, ('a<b ' + $Name), 5000); Click-Ok $d
            Start-Sleep -Milliseconds 700
        } 8
        Act 'COREMSG' 'find' $id { Post-Cmd (Get-Main $id) 741 } 8 @() {
            param($w)
            Start-Sleep -Milliseconds 400
            $e = @([Drv098f]::Kids($w) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' })
            foreach ($x in $e) { if ([Drv098f]::GetText($x, 1000) -like '*\core*') { [void][Drv098f]::SetText($x, ($Root + '\none ' + $Name), 1000) } }
            Post-Cmd $w 1; Start-Sleep -Milliseconds 1500
            Look 'COREMSG' 'find results' $w
        }
    }
    Run-Case 'VIEW' 'core' {
        param($id)
        Act 'VIEW' 'internal viewer' $id { Post-Cmd (Get-Main $id) 742 } 10 @() {
            param($v)
            if ([Drv098f]::Cls($v) -eq '#32770') { return }
            foreach ($c in 0x46, 0x47) {   # Ctrl+F, Ctrl+G
                $known = Get-Tops $id
                [void][Drv522]::ModKey($v, $c, 1)
                $d = New-Tops $id $known 3
                if ($d -eq [IntPtr]::Zero) { Row 'VIEW' ('dialog ' + [char]$c) 'NOT DRIVEN' 'no window' } else { $script:Seen[$d] = 1; Start-Sleep -Milliseconds 300; Look 'VIEW' ('dialog ' + [char]$c) $d; Dismiss $d }
            }
        }
    }
    # ---------------------------------------------------------------- plug-ins
    Archive 'ZIP' 'zip' {
        param($id)
        [void](Do-ChangeDir $id ($Root + '\arc\zip')); Start-Sleep -Milliseconds 400; Key $id 0x24; Key $id 0x23; Key $id 0x0D; Start-Sleep -Milliseconds 600; Key $id 0x23
        Act 'ZIP' 'delete from the archive' $id { Post-Cmd (Get-Main $id) 729 } 5
        Key $id 0x24; Key $id 0x0D; Start-Sleep -Milliseconds 400; Key $id 0x23
        Act 'ZIP' 'test' $id { Hot $id 'zip3' } 8
        Act 'ZIP' 'comment' $id { Hot $id 'zip4' } 8
        Act 'ZIP' 'self-extractor' $id { Hot $id 'zip1' } 8
    }
    Archive '7ZIP' '7z' { param($id) Act '7ZIP' 'test' $id { Hot $id '7zip1' } 8 }
    Archive 'TAR' 'tar'
    Archive 'UNCAB' 'cab'
    Archive 'UNISO' 'iso' {
        param($id)
        # the information file of an image whose name has a byte that is not UTF-8: the whole file must be UTF-8,
        # or the viewer reads the sentences of the program in the code page
        [void](Do-ChangeDir $id ($Root + '\isoraw')); Start-Sleep -Milliseconds 400; Key $id 0x24; Key $id 0x23
        $t0 = (Get-Date).AddSeconds(-1)
        Act 'UNISO' 'information of an image with a raw name' $id { Post-Cmd (Get-Main $id) 742 } 8 @() {
            param($v)
            $f = Get-ChildItem -LiteralPath ([IO.Path]::GetTempPath()) -Filter 'iso_dump*.txt' -Recurse -Depth 2 -File -ErrorAction SilentlyContinue |
                Where-Object { $_.LastWriteTime -ge $t0 } | Sort-Object LastWriteTime | Select-Object -Last 1
            if (-not $f) { Row 'UNISO' 'the information file' 'NOT DRIVEN' 'the file was not found'; return }
            $fs = New-Object IO.FileStream($f.FullName, 'Open', 'Read', 'ReadWrite, Delete')
            try { $b = New-Object byte[] $fs.Length; [void]$fs.Read($b, 0, $b.Length) } finally { $fs.Dispose() }
            $strict = New-Object Text.UTF8Encoding($false, $true); $txt = $null
            try { $txt = $strict.GetString($b) } catch { }
            if ($txt) { $line = @($txt -split "`n" | Where-Object { $_ -match 'Volume: ' })[0]; Row 'UNISO' 'the information file' 'PASS' ('UTF-8; ' + ('' + $line).Trim()) }
            else { Row 'UNISO' 'the information file' 'FAIL' ('not UTF-8, ' + $b.Length + ' bytes') }
        }
    }
    Run-Case 'CHECKSUM' 'sum' {
        param($id)
        Act 'CHECKSUM' 'calculate' $id { Hot $id 'checksum1' } 8 @($NameRx) $null 1500
        [void](Do-ChangeDir $id ($Root + '\sumv')); Start-Sleep -Milliseconds 400; Key $id 0x23
        Act 'CHECKSUM' 'verify' $id { [void][Drv522]::ModKey((Get-LeftList $id), 0x56, 3) } 8 @($NameRx) $null 2000
    }
    Run-Case 'DISKMAP' 'core' { param($id) Act 'DISKMAP' 'window' $id { Hot $id 'diskmap1' } 10 @() $null 2000 }
    Run-Case 'FILECOMP' 'fc' {
        param($id)
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 300
        Act 'FILECOMP' 'files' $id { [void][Drv522]::ModKey((Get-LeftList $id), 0x43, 3) } 10 @() {
            param($w)
            if ([Drv098f]::Cls($w) -ne '#32770') { return }
            $known = Get-Tops $id
            $adv = Buttons $w | Where-Object { [Drv098f]::GetDlgCtrlID($_) -notin 1, 2, 9 -and [Drv098f]::Txt($_) -match '\.\.\.|&Adv' } | Select-Object -First 1
            Click-Ok $w
            $c = New-Tops $id $known 12
            if ($c -eq [IntPtr]::Zero) { Row 'FILECOMP' 'comparison' 'NOT DRIVEN' 'no window'; return }
            $script:Seen[$c] = 1; Start-Sleep -Milliseconds 1200; Look 'FILECOMP' 'comparison' $c @($NameRx)
            $known = Get-Tops $id; Post-Cmd $c 619
            $d = New-Tops $id $known 8
            if ($d -ne [IntPtr]::Zero) { $script:Seen[$d] = 1; Start-Sleep -Milliseconds 400; Look 'FILECOMP' 'settings' $d; Pages 'FILECOMP' 'settings' $d; Dismiss $d }
            Dismiss $c
        } 800
    }
    Run-Case 'RENAMER' 'ren' {
        param($id)
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 300
        Act 'RENAMER' 'window' $id { [void][Drv522]::ModKey((Get-LeftList $id), 0x52, 3) } 10 @($NameRx) $null 2500
    }
    Run-Case 'CODEVIEW' 'cv' { param($id) Act 'CODEVIEW' 'viewer' $id { Post-Cmd (Get-Main $id) 742 } 20 @() {
            param($v)
            if ([Drv098f]::Cls($v) -eq '#32770') { $known = Get-Tops $id; Click-Ok $v; $v = New-Tops $id $known 20; if ($v -eq [IntPtr]::Zero) { return }; $script:Seen[$v] = 1; Start-Sleep -Milliseconds 1500; Look 'CODEVIEW' 'viewer window' $v @($NameRx) }
        } 1500 }
    Run-Case 'MDVIEW' 'md' { param($id) Act 'MDVIEW' 'viewer' $id { Post-Cmd (Get-Main $id) 742 } 20 @($NameRx) $null 2500 }
    Run-Case 'DBVIEWER' 'db' {
        param($id)
        Act 'DBVIEWER' 'viewer' $id { Post-Cmd (Get-Main $id) 742 } 15 @() {
            param($v)
            foreach ($c in 10003, 10002, 10004, 10005, 10006, 10007) {
                $known = Get-Tops $id; Post-Cmd $v $c
                $d = New-Tops $id $known 2
                if ($d -ne [IntPtr]::Zero) { $script:Seen[$d] = 1; Start-Sleep -Milliseconds 300; Look 'DBVIEWER' ('command ' + $c) $d; Dismiss $d }
            }
        } 1200
    }
    Run-Case 'PEVIEWER' 'pe' {
        param($id)
        Act 'PEVIEWER' 'viewer' $id { Post-Cmd (Get-Main $id) 742 } 20 @() $null 1500
        [void](Do-ChangeDir $id ($Root + '\pebad')); Start-Sleep -Milliseconds 400; Key $id 0x23
        Act 'PEVIEWER' 'broken file' $id { Post-Cmd (Get-Main $id) 742 } 8 @() $null 800
    }
    Run-Case 'PICTVIEW' 'img' {
        param($id)
        Act 'PICTVIEW' 'viewer' $id { Post-Cmd (Get-Main $id) 742 } 15 @($NameRx) {
            param($v)
            foreach ($c in @(@(114, 'properties'), @(189, 'histogram'), @(134, 'page'), @(101, 'zoom to'), @(112, 'settings'), @(106, 'about'), @(185, 'rename'), @(186, 'delete'), @(194, 'copy to'), @(148, 'capture'), @(154, 'print'), @(124, 'save as'))) {
                $known = Get-Tops $id; Post-Cmd $v $c[0]
                $d = New-Tops $id $known 3
                if ($d -eq [IntPtr]::Zero) { Row 'PICTVIEW' $c[1] 'NOT DRIVEN' 'no window'; continue }
                $script:Seen[$d] = 1; Start-Sleep -Milliseconds 500; Look 'PICTVIEW' $c[1] $d
                if ($c[1] -eq 'settings') { Pages 'PICTVIEW' 'settings' $d }
                Dismiss $d
            }
        } 1200
        [void](Do-ChangeDir $id ($Root + '\imgbad')); Start-Sleep -Milliseconds 400; Key $id 0x23
        Act 'PICTVIEW' 'broken picture' $id { Post-Cmd (Get-Main $id) 742 } 10 @($NameRx) $null 1500
    }
    Run-Case 'REGEDT' 'empty' {
        param($id)
        [void](Do-ChangeDir $id 'reg:\HKEY_CURRENT_USER\Console'); Start-Sleep -Milliseconds 1000; Key $id 0x24; Key $id 0x23
        Main-Text 'REGEDT' 'panel' $id
        Act 'REGEDT' 'find' $id { Hot $id 'regedt1' } 6
        Act 'REGEDT' 'new key' $id { Hot $id 'regedt2' } 6
        Act 'REGEDT' 'new value' $id { Hot $id 'regedt3' } 6
        Act 'REGEDT' 'export' $id { Hot $id 'regedt4' } 6
        Act 'REGEDT' 'edit value' $id { Post-Cmd (Get-Main $id) 743 } 5
        Act 'REGEDT' 'copy' $id { Post-Cmd (Get-Main $id) 727 } 5
        Act 'REGEDT' 'delete' $id { Post-Cmd (Get-Main $id) 729 } 5
        Act 'REGEDT' 'properties' $id { Post-Cmd (Get-Main $id) 812 } 3
        Act 'REGEDT' 'menu' $id { [void][Drv522]::ModKey((Get-LeftList $id), 0x79, 2) } 5 @() $null 1200
        Act 'REGEDT' 'no such key' $id { [void](Do-ChangeDir $id ('reg:\HKEY_CURRENT_USER\none ' + $Name)) } 6
    }
    Run-Case 'UNDELETE' 'empty' { param($id) Act 'UNDELETE' 'volumes' $id { [void][Drv522]::ModKey((Get-LeftList $id), 0x55, 3) } 12 @() $null 1500 }
    Run-Case 'GITCLIENT' 'core' {
        param($id)
        Act 'GITCLIENT' 'clone' $id { Hot $id 'gitclient3' } 10 @() $null 800
        Act 'GITCLIENT' 'not a repository' $id { [void][Drv522]::ModKey((Get-LeftList $id), 0x47, 3) } 12 @() $null 1500
        if ([IO.Directory]::Exists($Root + '\git')) {
            [void](Do-ChangeDir $id ($Root + '\git')); Start-Sleep -Milliseconds 500
            Act 'GITCLIENT' 'repository' $id { [void][Drv522]::ModKey((Get-LeftList $id), 0x47, 3) } 15 @() $null 4000
        }
    }
    Run-Case 'FOLDERS' 'empty' {
        param($id)
        foreach ($p in 'fldr:', 'fldr:\none ' + $Name) {
            $known = Get-Tops $id
            [void](Do-ChangeDir $id $p); Start-Sleep -Milliseconds 1000
            Close-New $id $known 'FOLDERS' 'message'
            Main-Text 'FOLDERS' 'panel' $id
        }
    }
    Run-Case 'PORTABLES' 'empty' {
        param($id)
        foreach ($p in 'port:\', 'port:\none ' + $Name) {
            $known = Get-Tops $id
            [void](Do-ChangeDir $id $p); Start-Sleep -Milliseconds 1500
            Close-New $id $known 'PORTABLES' 'message'
            Main-Text 'PORTABLES' 'panel' $id
        }
    }
    Run-Case 'SFTP' 'empty' {
        param($id)
        Act 'SFTP' 'connect' $id { [void][Drv522]::ModKey((Get-LeftList $id), 0x53, 3) } 8
        Act 'SFTP' 'bookmarks' $id { Hot $id 'sftp2' } 8
        Act 'SFTP' 'logs' $id { Hot $id 'sftp3' } 8
        Act 'SFTP' 'refused connection' $id { [void](Do-ChangeDir $id 'sftp://u:p@127.0.0.1:1/x') } 15 @() $null 3000
    }
    if ((Want 'FTP') -and (Get-Command $Python -ErrorAction SilentlyContinue)) {
        NewDir ($Root + '\srv'); NewDir ($Root + '\dl')
        [IO.File]::WriteAllBytes($Root + '\srv\big.bin', (New-Object byte[] 1200000))
        $srv = Start-Process -FilePath $Python -PassThru -WindowStyle Hidden -ArgumentList ('"{0}"' -f (Join-Path $Specs '527-plugin-utf8-services\probe\ftpslow527.py')), ('"{0}\srv"' -f $Root), $Port, ('"{0}\ftp.log"' -f $Root), 60000
        [void]$srv.Handle
        Start-Sleep -Milliseconds 1500
    }
    # passive mode: the program must never listen (a firewall question on the real desktop)
    $k = '[HKEY_CURRENT_USER\Software\Tandem Commander\Settings\Plugins Configuration'
    Run-Case 'FTP' 'empty' -Extra "$k\FTP]`r`n`"Passive Mode`"=dword:00000001`r`n`r`n" {
        param($id)
        Act 'FTP' 'connect' $id { [void][Drv522]::ModKey((Get-LeftList $id), 0x46, 3) } 8 @() {
            param($w)
            foreach ($b in @(Buttons $w | Where-Object { [Drv098f]::Txt($_) -match '\.\.\.$' -and [Drv098f]::IsWindowEnabled($_) })) {
                $known = Get-Tops $id; Click $b
                $d = New-Tops $id $known 3
                if ($d -ne [IntPtr]::Zero) { $script:Seen[$d] = 1; Start-Sleep -Milliseconds 400; Look 'FTP' ('connect button ' + [Drv098f]::GetDlgCtrlID($b)) $d; Pages 'FTP' ('connect button ' + [Drv098f]::GetDlgCtrlID($b)) $d; Dismiss $d }
            }
        }
        Act 'FTP' 'bookmarks' $id { Hot $id 'ftp7' } 8
        if ($srv) {
            [void](Do-ChangeDir $id ('ftp://u:p@127.0.0.1:' + $Port + '/'))
            $sw = [Diagnostics.Stopwatch]::StartNew(); $quiet = [Diagnostics.Stopwatch]::StartNew(); $n = 0; $shown = @()
            while ($sw.Elapsed.TotalSeconds -lt 40 -and $quiet.Elapsed.TotalSeconds -lt 4) {
                foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) {
                    $key = '' + $h + ' ' + [Drv098f]::Txt($h)
                    if ($shown -notcontains $key) { $shown += $key; $n++; Start-Sleep -Milliseconds 200; Look 'FTP' ('connecting ' + $n) $h }
                    $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
                    if ($b) { Click $b }
                    $quiet.Restart()
                }
                Start-Sleep -Milliseconds 200
            }
            Main-Text 'FTP' 'panel' $id
            Act 'FTP' 'logs' $id { Hot $id 'ftp5' } 8
            Key $id 0x24; Key $id 0x23
            Close-New $id @() 'FTP' 'left open'
            $known = Get-Tops $id; Post-Cmd (Get-Main $id) 727
            $dlg = New-Tops $id $known 10
            if ($dlg -eq [IntPtr]::Zero) { Row 'FTP' 'download' 'NOT DRIVEN' 'no copy dialog' }
            else {
                Start-Sleep -Milliseconds 400; Look 'FTP' 'copy dialog' $dlg
                $ed = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' }) | Select-Object -First 1
                if (-not $ed) { Row 'FTP' 'download' 'NOT DRIVEN' ('no edit in ' + (Esc ([Drv098f]::Txt($dlg)))) }
                else {
                    [void][Drv098f]::SetText([IntPtr]$ed, ($Root + '\dl'), 5000); $known = @($known) + @($dlg)
                    Act 'FTP' 'download' $id { Click-Ok $dlg } 15 @() { param($w) for ($k = 0; $k -lt 60 -and [Drv098f]::IsWindow($w); $k++) { Start-Sleep -Milliseconds 500 } } 5000   # it ends by itself in 20 s
                }
            }
            Close-New $id @() 'FTP' 'left open'
        }
    }
    # a server that refuses: the program tries again and again and only the key ESC of a real keyboard stops it
    Run-Case 'FTP' 'empty' -NoEnd -Extra "$k\FTP]`r`n`"Passive Mode`"=dword:00000001`r`n`r`n" {
        param($id)
        Act 'FTP' 'refused connection' $id { [void](Do-ChangeDir $id 'ftp://u:p@127.0.0.1:1/x') } 15 @() $null 2500
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace); [void]$script:Rows.Add([pscustomobject]@{ Verdict = 'FAIL' }) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    if ($srv -and -not $srv.HasExited) { Stop-Process -Id $srv.Id -Force }
    Start-Sleep -Milliseconds 500
    Remove-Root
    $g = $script:Rows | Group-Object Verdict | ForEach-Object { $_.Name + ' ' + $_.Count }
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ('Rows: ' + ($g -join ', '))
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
