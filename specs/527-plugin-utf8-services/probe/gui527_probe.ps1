<#
.SYNOPSIS
    Feature 527: the windows of the shipped plug-ins show the texts of the new services (interface 112)
    with letters outside the code page.

.DESCRIPTION
    -Tree is a COPY of the portable edition below %TEMP% (private configuration; the registry key of the
    installed program is not touched) whose english.slg of the program and of every plug-in went through
    patch_slg.py: every e is U+0436, every o U+4E2D. Rows:
      DB       DB Viewer: file information and field lengths
      REN      Batch Rename: the count of files and folders
      FC       File Comparator: the settings with the encoding names
      CV       Code Viewer: the encoding menu (the name of a table holds U+010D)
      STORED   a conversion table saved by an older version ("Kamenicti - CP1250" with its letters) is found by the
               File Comparator and the Code Viewer, and kept in the configuration; DB Viewer paints its
               cells itself: a picture only (LONGTXT starts with the letters of the table, not of the code page)
      REG      Registry Editor: the context menu of the panel (picture only, the menu paints itself)
      REGLEN   Registry Editor: a key exported to a file in a folder of 100 Chinese letters (about 160 UTF-16
               units, over 300 bytes of UTF-8), the folder remembered and shown whole by the next start
      UND      Undelete: sizes in the list of volumes (NOT DRIVEN when the list needs an administrator)
      FTP      the wait window of a slow listing and the operation window of a slow download
    PASS = the wanted text is there with its letters; no text of the window holds U+FFFD or UTF-8 read in
    the code page. Every text is written to the output. A picture of every window goes to -Shots.
    MUST run through tools\run_on_hidden_desktop.ps1. Exit code = number of FAIL rows.
#>
param(
    [Parameter(Mandatory = $true)][string]$Tree,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Shots,
    [int]$Port = 21527,
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'
$Specs = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..')).Path
$Tree = (Resolve-Path -LiteralPath $Tree).Path
if (-not $Tree.StartsWith([IO.Path]::GetFullPath($env:TEMP).TrimEnd('\') + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'the tree must be a copy below %TEMP%' }
$Exe = Join-Path $Tree 'tandemcommander.exe'
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' }) }
. (Join-Path $Specs '098-long-path-overruns\probe\fix_probe_lib.ps1')
# the driver class of the probe of 522 (key with modifiers, cell of a list view)
$src = [IO.File]::ReadAllText((Join-Path $Specs '522-plugin-encoding-strict\probe\enc522_probe.ps1'))
$m = [regex]::Match($src, "(?s)-TypeDefinition @'\r?\n(.*?)\r?\n'@")
Add-Type -TypeDefinition $m.Groups[1].Value
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Drawing;
using System.Runtime.InteropServices;
using System.Text;
public static class Drv527
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
    [DllImport("user32.dll")] public static extern IntPtr GetMenu(IntPtr h);
    [DllImport("user32.dll")] public static extern IntPtr GetSubMenu(IntPtr m, int i);
    [DllImport("user32.dll")] public static extern int GetMenuItemCount(IntPtr m);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetMenuStringW(IntPtr m, uint i, StringBuilder s, int n, uint f);
    [DllImport("user32.dll")] static extern uint GetMenuState(IntPtr m, uint i, uint f);
    public static uint MenuState(IntPtr m, int i) { return GetMenuState(m, (uint)i, 0x400); }
    public static string MenuText(IntPtr m, int i) { var s = new StringBuilder(1000); GetMenuStringW(m, (uint)i, s, 1000, 0x400); return s.ToString(); }
    public static void Shot(IntPtr h, string file)
    {
        RECT r; if (!GetWindowRect(h, out r) || r.R <= r.L || r.B <= r.T) return;
        using (var b = new Bitmap(r.R - r.L, r.B - r.T))
        {
            using (var g = Graphics.FromImage(b)) { IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 2); g.ReleaseHdc(dc); }
            b.Save(file, System.Drawing.Imaging.ImageFormat.Png);
        }
    }
}
'@
$Root = $TempRoot + '\tc527gui'
$StartDir = $Root + '\start'
$Zh = [string][char]0x0436; $Chi = [string][char]0x4E2D
$Bad = '[\uFFFD\u0110\u00C2\u00C3]|\u00E4\u00B8'   # UTF-8 of the two letters (D0 B6, E4 B8 AD) read in 1250
function Want([string]$n) { return (-not $Only) -or ($Only -contains $n) }
function X([string]$s) { return $s.Replace('e', $Zh).Replace('o', $Chi) }

function Set-Settings {
    $dir = Join-Path $Tree 'settings'
    if ([IO.Directory]::Exists($dir)) { [IO.Directory]::Delete($dir, $true) }
    [void][IO.Directory]::CreateDirectory($dir)
    $k = 'HKEY_CURRENT_USER\Software\Tandem Commander\Settings'
    $t = "Windows Registry Editor Version 5.00`r`n`r`n[$k]`r`n`r`n[$k\Configuration]`r`n`"Language`"=`"english.slg`"`r`n`r`n[$k\Configuration\Confirmation]`r`n`"Close Salamander`"=dword:00000000`r`n`r`n[$k\Version]`r`n`"Configuration`"=dword:0000006a`r`n`r`n"
    [IO.File]::WriteAllText((Join-Path $dir 'tandemcommander.reg'), $t, (New-Object Text.UnicodeEncoding($false, $true)))
}
$script:Shot = 0
function Shot([IntPtr]$H, [string]$Name) {
    if (-not $Shots) { return }
    $script:Shot++
    try { [Drv527]::Shot($H, (Join-Path $Shots ('{0:00}_{1}.png' -f $script:Shot, $Name))) } catch { Out ('shot: ' + $_.Exception.Message) }
}
# every text of a window: its title, its children, the cells of its lists, its combo boxes
function Texts([IntPtr]$H) {
    $r = New-Object Collections.ArrayList
    [void]$r.Add([Drv098f]::Txt($H))
    foreach ($c in [Drv098f]::Kids($H)) {
        $cls = [Drv098f]::Cls($c)
        $t = [Drv098f]::GetText($c, 3000)
        if ($t) { [void]$r.Add($t) }
        if ($cls -eq 'SysListView32') {
            $n = [Math]::Min(30, [Drv522]::SendR($c, 0x1004, 0, 0))
            for ($i = 0; $i -lt $n; $i++) { for ($j = 0; $j -lt 5; $j++) { $x = [Drv522]::Cell($c, $i, $j); if ($x) { [void]$r.Add($x) } } }
        }
        if ($cls -eq 'ComboBox') {
            $n = [Math]::Min(40, [Drv522]::SendR($c, 0x0146, 0, 0))
            for ($i = 0; $i -lt $n; $i++) { $x = [Cb527]::Get($c, $i); if ($x) { [void]$r.Add($x) } }
        }
    }
    return @($r)
}
Add-Type -TypeDefinition @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class Cb527 {
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, StringBuilder l);
    public static string Get(IntPtr h, int i) { var s = new StringBuilder(2000); SendMessageW(h, 0x0148, (IntPtr)i, s); return s.ToString(); }
}
'@
# the static text of the program answers WM_GETTEXT with its UTF-8 bytes, Windows turns them into UTF-16 by the
# code page (as before this feature for a path); what it paints is on the picture
function Undo-Static([string]$T) {
    try { return (New-Object Text.UTF8Encoding($false, $true)).GetString([Text.Encoding]::GetEncoding(1250, (New-Object Text.EncoderExceptionFallback), (New-Object Text.DecoderExceptionFallback)).GetBytes($T)) } catch { return $T }
}
function Judge([string]$Case, [string]$What, $Texts, [string[]]$Rx, [switch]$Static) {
    $all = @($Texts | Where-Object { $_ })
    if ($Static) { $all = @($all | ForEach-Object { Undo-Static $_ }) }
    foreach ($t in $all) { Out ('      ' + $What + ' | ' + (Esc $t)) }
    $wrong = @($all | Where-Object { $_ -cmatch $Bad })
    $miss = @($Rx | Where-Object { $q = $_; -not @($all | Where-Object { $_ -cmatch $q }).Count })
    Row $Case $What (V (($wrong.Count -eq 0) -and ($miss.Count -eq 0))) ('texts {0}; missing: {1}; wrong: {2}' -f $all.Count, ((@($miss | ForEach-Object { Esc $_ })) -join ' ; '), ((@($wrong | ForEach-Object { Esc $_ })) -join ' ; '))
}
function New-Tops([int]$Id, $Known, [double]$Seconds, [scriptblock]$Is) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        $w = @(Get-Tops $Id | Where-Object { $Known -notcontains $_ -and [Drv098f]::IsWindowVisible($_) -and ((-not $Is) -or (& $Is $_)) }) | Select-Object -First 1
        if ($w) { return $w }
        Start-Sleep -Milliseconds 150
    }
    return [IntPtr]::Zero
}
function Close-All([int]$Id) {
    for ($k = 0; $k -lt 8; $k++) {
        $w = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and [Drv098f]::IsWindowVisible($_) })
        if (-not $w.Count) { return }
        foreach ($h in $w) {
            $yes = Buttons $h | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 6 } | Select-Object -First 1
            if ($yes) { Click $yes; continue }
            [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        }
        Start-Sleep -Milliseconds 700
    }
}
function Run-Case([string]$Case, [string]$Dir, [scriptblock]$Body, [switch]$Keep) {
    if (-not (Want $Case)) { return }
    $id = 0; $fatal = $null; $before = Reports
    try {
        if (-not $Keep) { Set-Settings }
        $id = Start-Tc $Dir
        Key $id 0x24; Key $id 0x23
        Start-Sleep -Milliseconds 400
        & $Body $id
        Close-All $id
        $fatal = Fatal-Win $id
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

$srv = $null
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    foreach ($d in 'start', 'db', 'ren\sub', 'fc', 'cv', 'srv', 'dl') { NewDir ($Root + '\' + $d) }
    if ($Shots) { [void][IO.Directory]::CreateDirectory($Shots) }
    Out ('gui527_probe: {0}, {1}, ANSI code page {2}' -f $Exe, (Get-Date -Format 'yyyy-MM-dd HH:mm'), [Text.Encoding]::Default.CodePage)
    $made = & $Python -I (Join-Path $Specs '522-plugin-encoding-strict\probe\img522.py') dbf ($Root + '\db\f.dbf') 2>&1
    Out ('fixture: ' + "$made")
    # the bytes 91 A9 at the start of LONGTXT: other letters by the stored table than by the code page
    $dbf = [IO.File]::ReadAllBytes($Root + '\db\f.dbf')
    $dbf[$dbf.Length - 1035] = 0x91; $dbf[$dbf.Length - 1034] = 0xA9
    [IO.File]::WriteAllBytes($Root + '\db\f.dbf', $dbf)
    WriteFile ($Root + '\ren\a.txt') 'a'; WriteFile ($Root + '\ren\b.txt') 'b'
    WriteFile ($Root + '\fc\a.txt') "one`r`ntwo`r`n"; WriteFile ($Root + '\fc\b.txt') "one`r`nthree`r`n"
    # a letter that is not UTF-8: only such a file is opened by the remembered table
    [IO.File]::WriteAllBytes($Root + '\cv\a.cpp', [byte[]](@([Text.Encoding]::ASCII.GetBytes("// p")) + @(0x91, 0xA9) + @([Text.Encoding]::ASCII.GetBytes("`r`nint main() { return 0; }`r`n"))))
    [IO.File]::WriteAllBytes($Root + '\srv\big.bin', (New-Object byte[] 1200000))

    Run-Case 'DB' ($Root + '\db') {
        param($id)
        $v = Open-ByCmd $id 742 20
        if ($v -eq [IntPtr]::Zero) { throw 'no viewer' }
        Start-Sleep -Milliseconds 1200; Shot $v 'db'
        foreach ($c in @(@(10003, 'info'), @(10002, 'fields'))) {
            $known = Get-Tops $id
            Post-Cmd $v $c[0]
            $d = New-Tops $id $known 8
            if ($d -eq [IntPtr]::Zero) { Row 'DB' $c[1] 'FAIL' 'no window'; continue }
            Start-Sleep -Milliseconds 700; Shot $d ('db_' + $c[1])
            $want = if ($c[1] -eq 'info') { @((X 'bytes')) } else { @('^1.024 ' + (X 'bytes')) }
            Judge 'DB' $c[1] (Texts $d) $want
            Close-Win $d; Start-Sleep -Milliseconds 400
        }
    }
    Run-Case 'REN' ($Root + '\ren') {
        param($id)
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 500
        $known = Get-Tops $id
        [void][Drv522]::ModKey((Get-LeftList $id), 0x52, 3)
        $d = New-Tops $id $known 15
        if ($d -eq [IntPtr]::Zero) { throw 'Batch Rename did not open' }
        Start-Sleep -Milliseconds 2500; Shot $d 'ren'
        Judge 'REN' 'count' (Texts $d) @((X 'file'))
    }
    Run-Case 'FC' ($Root + '\fc') {
        param($id)
        $known = Get-Tops $id
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 500
        [void][Drv522]::ModKey((Get-LeftList $id), 0x43, 3)
        $w = New-Tops $id $known 15
        if ($w -eq [IntPtr]::Zero) { throw 'File Comparator did not open' }
        Start-Sleep -Milliseconds 1500; Shot $w 'fc'
        Judge 'FC' 'first window' (Texts $w) @()
        if ([Drv098f]::Cls($w) -eq '#32770') {
            $known = Get-Tops $id
            Click-Ok $w; $w = New-Tops $id $known 15; Start-Sleep -Milliseconds 1500
            if ($w -eq [IntPtr]::Zero) { throw 'no comparison window' }
            Shot $w 'fc_main'; Judge 'FC' 'comparison' (Texts $w) @()
        }
        $menu = [Drv527]::GetMenu($w)
        for ($i = 0; $i -lt [Drv527]::GetMenuItemCount($menu); $i++) {
            $s = [Drv527]::GetSubMenu($menu, $i); $t = @()
            for ($j = 0; $j -lt [Drv527]::GetMenuItemCount($s); $j++) { $t += [Drv527]::MenuText($s, $j) }
            Out ('      menu ' + $i + ' | ' + (Esc ($t -join ' / ')))
        }
        $known = Get-Tops $id
        Post-Cmd $w 619
        $d = New-Tops $id $known 10
        if ($d -eq [IntPtr]::Zero) { Row 'FC' 'settings' 'FAIL' 'no window'; return }
        Start-Sleep -Milliseconds 700
        $tree = @([Drv098f]::Kids($d) | Where-Object { [Drv098f]::Cls($_) -eq 'SysTreeView32' }) | Select-Object -First 1
        $all = @()
        for ($p = 0; $p -lt 6; $p++) {
            Shot $d ('fc_settings' + $p); $all += Texts $d
            if ($tree) {
                [void][Drv522]::SendR($tree, 0x0100, 0x28, 1); [void][Drv522]::SendR($tree, 0x0101, 0x28, 1)
            } else {
                $tab = @([Drv098f]::Kids($d) | Where-Object { [Drv098f]::Cls($_) -eq 'SysTabControl32' }) | Select-Object -First 1
                if ($tab) { [void][Drv522]::SendR($d, 0x0471, 0, 0); [void][Drv522]::SendR($d, 0x0465, $p + 1, 0) }
            }
            Start-Sleep -Milliseconds 400
        }
        Judge 'FC' 'settings' ($all | Select-Object -Unique) @()
        Close-Win $d
    }
    # opens the Code Viewer on the focused file; the first one is announced by a box
    function Open-CodeViewer([int]$id) {
        $known = Get-Tops $id
        Post-Cmd (Get-Main $id) 742
        for ($n = 0; $n -lt 4; $n++) {
            $v = New-Tops $id $known 25
            if ($v -eq [IntPtr]::Zero) { throw 'no viewer' }
            if ([Drv098f]::Cls($v) -ne '#32770') { Start-Sleep -Milliseconds 2500; return $v }
            Click-Ok $v; Start-Sleep -Milliseconds 700
        }
        throw 'only boxes'
    }
    # the encoding menu; the checked item starts with '*'
    function Encoding-Menu([IntPtr]$v) {
        $menu = [Drv527]::GetMenu($v)
        for ($i = 0; $i -lt [Drv527]::GetMenuItemCount($menu); $i++) {
            $s = [Drv527]::GetSubMenu($menu, $i)
            for ($j = 0; $j -lt [Drv527]::GetMenuItemCount($s); $j++) {
                $e = [Drv527]::GetSubMenu($s, $j)
                if ($e -ne [IntPtr]::Zero) { for ($n = 0; $n -lt [Drv527]::GetMenuItemCount($e); $n++) { $(if ([Drv527]::MenuState($e, $n) -band 8) { '*' } else { '' }) + [Drv527]::MenuText($e, $n) } }
            }
        }
    }
    Run-Case 'CV' ($Root + '\cv') {
        param($id)
        $v = Open-CodeViewer $id; Shot $v 'cv'
        [void][Drv098f]::Send($v, 0x0116, [Drv527]::GetMenu($v).ToInt64(), 0, 3000)
        Judge 'CV' 'encoding menu' (Encoding-Menu $v) @('UTF-8', '^\*?Kameni\u010Dt\u00ED - CP1250$')
    }
    if (Want 'STORED') {
        # the settings the last row left, with the names an older version stored
        $name = 'Kameni' + [char]0x010D + 't' + [char]0x00ED + ' - CP1250'
        if (-not [IO.File]::Exists((Join-Path $Tree 'settings\tandemcommander.reg'))) { Run-Case 'STORED' ($Root + '\fc') { param($id) } }
        $f = Join-Path $Tree 'settings\tandemcommander.reg'
        $t = [IO.File]::ReadAllText($f)
        $t = $t.Replace('"DefaultConvert"=""', ('"DefaultConvert"="' + $name + '"')).Replace('"Default Coding"=""', ('"Default Coding"="' + $name + '"'))
        $t = $t.Replace('"Auto Select"=dword:00000001', '"Auto Select"=dword:00000000')   # DB Viewer: the default table, not the guess
        $t = [regex]::Replace($t, '"Encoding 0"=dword:\w+', '"Encoding 0"=dword:00000001')
        $t = [regex]::Replace($t, '"InputEnc 0"=dword:\w+', '"InputEnc 0"=dword:00000001')
        $t = [regex]::Replace($t, '"InputEnc Table 0"="[^"]*"', ('"InputEnc Table 0"="' + $name + '"'))
        [IO.File]::WriteAllText($f, $t, (New-Object Text.UnicodeEncoding($false, $true)))
        Out ('      stored names in the settings: ' + [regex]::Matches($t, [regex]::Escape($name) + '"').Count)
        Run-Case 'STORED' ($Root + '\cv') -Keep {
            param($id)
            $v = Open-CodeViewer $id
            [void][Drv098f]::Send($v, 0x0116, [Drv527]::GetMenu($v).ToInt64(), 0, 3000)
            Shot $v 'stored_cv'
            Judge 'STORED' 'code viewer' (Encoding-Menu $v) @('^\*Kameni\u010Dt\u00ED - CP1250$')
        }
        Run-Case 'STORED' ($Root + '\db') -Keep {
            param($id)
            $v = Open-ByCmd $id 742 20; Start-Sleep -Milliseconds 1200; Shot $v 'stored_db'
            Row 'STORED' 'db viewer' 'SHOT' 'see the picture'
        }
        Run-Case 'STORED' ($Root + '\fc') -Keep {
            param($id)
            $known = Get-Tops $id
            Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 500
            [void][Drv522]::ModKey((Get-LeftList $id), 0x43, 3)
            $w = New-Tops $id $known 15
            if ($w -eq [IntPtr]::Zero) { throw 'File Comparator did not open' }
            Start-Sleep -Milliseconds 800
            $known = Get-Tops $id
            Click ((Buttons $w | Where-Object { [Drv098f]::Txt($_) -like '&Adv*' } | Select-Object -First 1))
            $a = New-Tops $id $known 8
            if ($a -eq [IntPtr]::Zero) { throw 'no advanced options' }
            Start-Sleep -Milliseconds 600; Shot $a 'stored_fc'
            Judge 'STORED' 'file comparator' (Texts $a) @('Kameni\u010Dt\u00ED - CP1250')
            Close-Win $a; Start-Sleep -Milliseconds 400
        }
        $n = [regex]::Matches([IO.File]::ReadAllText($f), [regex]::Escape($name) + '"').Count
        Row 'STORED' 'kept' (V ($n -ge 3)) ('names in the settings after three sessions: ' + $n)
    }
    if (Want 'REGLEN') {
        Run-Case 'REGLEN' ($Root + '\cv') { param($id) }   # writes the settings with the menus of the plug-ins
        $f = Join-Path $Tree 'settings\tandemcommander.reg'
        # the hot key Ctrl+Shift+J for the menu item 4 (Export) of the Registry Editor (as the probe of 486)
        $parts = [regex]::Split([IO.File]::ReadAllText($f), '(?m)^(?=\[)')
        $plug = @($parts | Where-Object { $_ -match '"DLL"="regedt' } | ForEach-Object { [regex]::Match($_, '^\[(.*)\]').Groups[1].Value })
        $hit = 0
        for ($i = 0; $i -lt $parts.Count; $i++) {
            if ($plug.Count -and $parts[$i].StartsWith('[' + $plug[0] + '\Menu\') -and $parts[$i] -match '"ID"=dword:00000004') {
                $parts[$i] = [regex]::Replace($parts[$i], '(?m)^"HotKey"=.*\r?\n', '').TrimEnd() + "`r`n`"HotKey`"=dword:0001034a`r`n`r`n"; $hit++
            }
        }
        [IO.File]::WriteAllText($f, ($parts -join ''), (New-Object Text.UnicodeEncoding($false, $true)))
        Out ('      menu items given the hot key: ' + $hit)
        $long = $Root + '\' + ($Chi * 100)
        NewDir $long
        function Open-Export([int]$id) {
            $known = Get-Tops $id
            [void][Drv522]::ModKey((Get-LeftList $id), 0x4A, 3)
            $d = New-Tops $id $known 8 { param($h) (Find-Ctl $h 102) -ne [IntPtr]::Zero }
            if ($d -eq [IntPtr]::Zero) { throw 'the Export dialog did not open' }
            Start-Sleep -Milliseconds 400
            return $d
        }
        function Export-To([int]$id, [IntPtr]$d, [string]$file) {
            [void][Drv098f]::SetText((Find-Ctl $d 101), 'reg:\HKEY_CURRENT_USER\Console', 5000)
            [void][Drv098f]::SetText((Find-Ctl $d 102), $file, 5000)
            $known = Get-Tops $id
            Click (Buttons $d | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 1 } | Select-Object -First 1)
            $sw = [Diagnostics.Stopwatch]::StartNew(); $m = @()
            while ($sw.Elapsed.TotalSeconds -lt 12 -and -not [IO.File]::Exists($LP + $file) -and -not $m.Count) {
                Start-Sleep -Milliseconds 200
                $m = @(Get-Tops $id | Where-Object { $known -notcontains $_ -and [Drv098f]::IsWindowVisible($_) })
            }
            Start-Sleep -Milliseconds 800
            return (@($m | ForEach-Object { (Texts $_) -join ' / ' }) -join ' || ')
        }
        # what the settings hold: the short name, the long name (of the section of the Registry Editor)
        function Stored-Folder {
            $t = @([regex]::Split([IO.File]::ReadAllText($f), '(?m)^(?=\[)') | Where-Object { $_ -match '"TypeDateColFW"' -and $_ -match '"Last Export Directory' }) -join ''
            return @([regex]::Match($t, '"Last Export Directory"="(.*)"').Groups[1].Value, [regex]::Match($t, '"Last Export Directory Long"="(.*)"').Groups[1].Value)
        }
        $short = $Root + '\dl'
        Run-Case 'REGLEN' ($Root + '\cv') -Keep {
            param($id)
            $says = Export-To $id (Open-Export $id) ($long + '\k.reg')
            $there = [IO.File]::Exists($LP + $long + '\k.reg')
            Row 'REGLEN' 'export' (V $there) ('file written: {0}; windows: {1}' -f $there, (Esc $says))
        }
        $v = Stored-Folder
        Row 'REGLEN' 'stored' (V ($v[0] -eq '' -and $v[1] -ceq $long.Replace('\', '\\'))) 'the long folder under its own name, nothing under the old one'
        Run-Case 'REGLEN' ($Root + '\cv') -Keep {
            param($id)
            $d = Open-Export $id
            $have = [Drv098f]::GetText((Find-Ctl $d 102), 3000)
            Row 'REGLEN' 'next start' (V ($have -ceq ($long + '\'))) ('the field: ' + (Esc $have))
            [void](Export-To $id $d ($short + '\k.reg'))
        }
        $v = Stored-Folder
        Row 'REGLEN' 'stored short' (V ($v[1] -eq '' -and $v[0] -ceq $short.Replace('\', '\\'))) 'a short folder afterwards: the long value is gone'
        # an older version that ran in between: it wrote its short value and left the long one
        $t = [IO.File]::ReadAllText($f)
        $line = '"Last Export Directory"="' + $short.Replace('\', '\\') + '"'
        [IO.File]::WriteAllText($f, $t.Replace($line, ($line + "`r`n" + '"Last Export Directory Long"="' + $long.Replace('\', '\\') + '"')), (New-Object Text.UnicodeEncoding($false, $true)))
        Run-Case 'REGLEN' ($Root + '\cv') -Keep {
            param($id)
            $have = [Drv098f]::GetText((Find-Ctl (Open-Export $id) 102), 3000)
            Row 'REGLEN' 'after an older version' (V ($have -ceq ($short + '\'))) ('the field: ' + (Esc $have))
        }
    }
    Run-Case 'REG' ($Root + '\cv') {
        param($id)
        [void](Do-ChangeDir $id 'reg:\HKEY_CURRENT_USER\Software'); Start-Sleep -Milliseconds 1500
        Key $id 0x24; Key $id 0x28; Shot (Get-Main $id) 'reg_panel'
        $known = Get-Tops $id
        [void][Drv522]::ModKey((Get-LeftList $id), 0x79, 2)   # Shift+F10
        $p = New-Tops $id $known 8
        if ($p -eq [IntPtr]::Zero) { Row 'REG' 'menu' 'NOT DRIVEN' 'no menu window appeared'; return }
        Start-Sleep -Milliseconds 2500; Shot $p 'reg_menu'
        Row 'REG' 'menu' 'SHOT' ('see the picture; class ' + [Drv098f]::Cls($p))
        [void][Drv098f]::PostMessageW($p, 0x0100, [IntPtr]0x1B, [IntPtr]1); [void][Drv098f]::PostMessageW((Get-Main $id), 0x0100, [IntPtr]0x1B, [IntPtr]1)
        Start-Sleep -Milliseconds 700
    }
    Run-Case 'UND' ($Root + '\cv') {
        param($id)
        $known = Get-Tops $id
        [void][Drv522]::ModKey((Get-LeftList $id), 0x55, 3)
        $d = New-Tops $id $known 15
        if ($d -eq [IntPtr]::Zero) { Row 'UND' 'volumes' 'NOT DRIVEN' 'no window'; return }
        Start-Sleep -Milliseconds 2000; Shot $d 'und'
        $t = Texts $d
        if (@([Drv098f]::Kids($d) | Where-Object { [Drv098f]::Cls($_) -eq 'SysListView32' }).Count) { Judge 'UND' 'volumes' $t @('\d [KMGT]B') }
        else { Row 'UND' 'volumes' 'NOT DRIVEN' (Esc ($t -join ' / ')) }
    }
    if (Want 'FTP') {
        $srv = Start-Process -FilePath $Python -PassThru -WindowStyle Hidden -ArgumentList ('"{0}"' -f (Join-Path $PSScriptRoot 'ftpslow527.py')), ('"{0}\srv"' -f $Root), $Port, ('"{0}\ftp.log"' -f $Root), 60000
        [void]$srv.Handle
        $sw = [Diagnostics.Stopwatch]::StartNew(); $up = $false
        while ($sw.Elapsed.TotalSeconds -lt 15 -and -not $up) { Start-Sleep -Milliseconds 300; try { $c = New-Object Net.Sockets.TcpClient('127.0.0.1', $Port); $c.Close(); $up = $true } catch { } }
        if (-not $up) { throw 'the FTP server did not start' }
        # passive mode: the program must never listen - Windows asks about a listening program in a firewall window on the
        # real desktop, once for every new path of the exe
        Set-Settings
        $f = Join-Path $Tree 'settings\tandemcommander.reg'
        $k = '[HKEY_CURRENT_USER\Software\Tandem Commander\Settings\Plugins Configuration'
        [IO.File]::AppendAllText($f, "$k]`r`n`r`n$k\FTP]`r`n`"Passive Mode`"=dword:00000001`r`n`r`n", (New-Object Text.UnicodeEncoding($false, $false)))
        $script:Listens = 0
    }
    function Watch-Listen([int]$id) { $script:Listens += @(Get-NetTCPConnection -State Listen -OwningProcess $id -ErrorAction SilentlyContinue).Count }
    Run-Case 'FTP' ($Root + '\dl') -Keep {
        param($id)
        $list = Do-ChangeDir $id ('ftp://u:p@127.0.0.1:' + $Port + '/')
        $sw = [Diagnostics.Stopwatch]::StartNew(); $quiet = [Diagnostics.Stopwatch]::StartNew(); $shown = @()
        while ($sw.Elapsed.TotalSeconds -lt 40 -and $quiet.Elapsed.TotalSeconds -lt 4) {
            foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and [Drv098f]::IsWindowVisible($_) })) {
                $t = (Texts $h) -join ' / '
                if ($shown -notcontains $t) { $shown += $t; Shot $h 'ftp_conn'; Out ('      connect | ' + (Esc $t)) }
                $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
                if ($b) { Click $b }
                $quiet.Restart()
            }
            Watch-Listen $id
            Start-Sleep -Milliseconds 250
        }
        Shot (Get-Main $id) 'ftp_panel'
        Key $id 0x24; Key $id 0x23
        $known = Get-Tops $id
        Post-Cmd (Get-Main $id) 727
        $d = New-Tops $id $known 10
        if ($d -eq [IntPtr]::Zero) { throw 'the copy dialog did not open' }
        Start-Sleep -Milliseconds 500; Shot $d 'ftp_copy'
        $ed = @([Drv098f]::Kids($d) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' }) | Select-Object -First 1
        [void][Drv098f]::SetText($ed, ($Root + '\dl'), 5000)
        $known = @($known) + @($d)
        Click-Ok $d
        $op = New-Tops $id $known 15
        if ($op -eq [IntPtr]::Zero) { throw 'the operation window did not open' }
        Start-Sleep -Milliseconds 5000; Shot $op 'ftp_oper'
        Judge 'FTP' 'operation' (Texts $op) @((X 'KB of'), (X '^\d+ sec'), (X 'total transfer rate')) -Static
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 60 -and [Drv098f]::IsWindow($op)) { Watch-Listen $id; Start-Sleep -Milliseconds 300 }
        $got = if ([IO.File]::Exists($Root + '\dl\big.bin')) { (New-Object IO.FileInfo($Root + '\dl\big.bin')).Length } else { -1 }
        Row 'FTP' 'file' (V ($got -eq 1200000)) ('downloaded bytes ' + $got)
        Row 'FTP' 'passive' (V ($script:Listens -eq 0)) ('listening sockets of the program seen: ' + $script:Listens)
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace); $script:Rows += [pscustomobject]@{ Verdict = 'FAIL' } }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    if ($srv -and -not $srv.HasExited) { Stop-Process -Id $srv.Id -Force }
    Start-Sleep -Milliseconds 500
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ('Rows: PASS {0}, FAIL {1}' -f @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count, $nf)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
