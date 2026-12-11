<#
Probe of feature 464 (GitHub #40) on the host - MUST run through tools\run_on_hidden_desktop.ps1.

Builds copies of the given tandemcommander.exe whose manifest sets the process ANSI code page
(<activeCodePage>: UTF-8, ja-JP = 932, en-US = 1252) next to it, starts the plain exe and each copy
with a language module on a test folder (a file with a Czech name), and captures with PrintWindow:
the main window, the panel context menu of a file (CM_CONTEXTMENU), the folder menu (CM_DIRMENU) and
every main-menu popup. It reads the text of the About box (CM_HELP_ABOUT) and of every plug-in's
About box (CM_PLUGINABOUT_MIN + n), and - unless -NoViewers - captures CodeView's and MDView's menu
bar and first popup in the Dark theme (their own dark menus).

Oracles:
  EQ   a copy's capture equals the plain exe's capture of the same surface, pixel for pixel
       (the menus, the main window with the panel header and the bottom bar, the viewers' menus);
  ABT  every About text that holds "Copyright" holds U+00A9 and no U+FFFD.
Variants: plain-cz / u8-cz (Czech module) and plain-en / u8-en / ja-en / en-en (English module: the
program's own texts are ASCII, so code pages 932 and 1252 are compared on the shell's own labels).
The product's registry key is backed up and restored; the copies are deleted at the end.
Result rows: "ROW <case> <PASS|FAIL> <facts>"; last line "SUMMARY pass=<n> fail=<n>".
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$OutDir,
    [string]$Variants = 'plain-cz,u8-cz,plain-en,u8-en,ja-en,en-en',
    [switch]$NoViewers,
    [switch]$NoPluginAbouts,
    [string]$WaitFile,
    [string]$ReadyFile,
    [string]$Mt = 'C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\mt.exe'
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
[void][IO.Directory]::CreateDirectory($OutDir)
$ProbeOut = (Resolve-Path -LiteralPath $OutDir).Path   # the probe library sets a variable of the same name
$PlainExe = $Exe
$others = @(Get-Process | Where-Object { $_.ProcessName -like 'tandemcommander*' -or $_.ProcessName -like 'tc464_*' })
if ($others.Count) { Write-Output 'REFUSED: the program already runs'; exit 99 }
$repo = $(if ($env:TC40_REPO) { $env:TC40_REPO } else { 'D:\Projects\tandemcommander' })
. (Join-Path $repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $repo 'specs\124-regedt-key-text\probe\shotocr_lib.ps1')
if (-not ('Cmp464' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.IO;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
public static class Cmp464
{
    // differing pixels; -1 a file is missing, -2 the sizes differ
    public static long Diff(string a, string b)
    {
        if (!File.Exists(a) || !File.Exists(b)) return -1;
        using (var x = new Bitmap(a))
        using (var y = new Bitmap(b))
        {
            if (x.Width != y.Width || x.Height != y.Height) return -2;
            var r = new Rectangle(0, 0, x.Width, x.Height);
            var dx = x.LockBits(r, ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            var dy = y.LockBits(r, ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            int n = x.Width * x.Height;
            int[] px = new int[n], py = new int[n];
            Marshal.Copy(dx.Scan0, px, 0, n);
            Marshal.Copy(dy.Scan0, py, 0, n);
            x.UnlockBits(dx); y.UnlockBits(dy);
            long d = 0;
            for (int i = 0; i < n; i++) if (px[i] != py[i]) d++;
            return d;
        }
    }
    // differing pixels inside the rectangles (x, y, w, h in window coordinates, 4 ints each)
    public static long DiffIn(string a, string b, int[] rects)
    {
        if (!File.Exists(a) || !File.Exists(b)) return -1;
        using (var x = new Bitmap(a))
        using (var y = new Bitmap(b))
        {
            if (x.Width != y.Width || x.Height != y.Height) return -2;
            long d = 0;
            for (int k = 0; k + 3 < rects.Length; k += 4)
                for (int j = Math.Max(0, rects[k + 1]); j < Math.Min(x.Height, rects[k + 1] + rects[k + 3]); j++)
                    for (int i = Math.Max(0, rects[k]); i < Math.Min(x.Width, rects[k] + rects[k + 2]); i++)
                        if (x.GetPixel(i, j).ToArgb() != y.GetPixel(i, j).ToArgb()) d++;
            return d;
        }
    }
    [StructLayout(LayoutKind.Sequential)] struct RECT { public int L, T, R, B; }
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr h, EnumProc p, IntPtr l);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint t, out IntPtr r);
    [DllImport("user32.dll")] public static extern uint GetClipboardSequenceNumber();
    // true once the window's thread takes messages again (a shell submenu fills itself synchronously)
    public static bool Idle(IntPtr h)
    {
        IntPtr r;
        return SendMessageTimeoutW(h, 0, IntPtr.Zero, IntPtr.Zero, 2 /* SMTO_ABORTIFHUNG */, 30000, out r) != IntPtr.Zero;
    }
    // the parts of the main window whose text the code page decides: the menu bar (the topmost row of
    // children) and the file lists (the innermost children taller than 200 px); the toolbars and the
    // directory lines (the free space, the Paste button that follows the user's clipboard) are left out
    public static int[] TextRegions(IntPtr main)
    {
        RECT w; GetWindowRect(main, out w);
        var all = new System.Collections.Generic.List<RECT>();
        EnumChildWindows(main, (h, l) => { RECT r; if (IsWindowVisible(h) && GetWindowRect(h, out r)) all.Add(r); return true; }, IntPtr.Zero);
        var res = new System.Collections.Generic.List<int>();
        int minTop = int.MaxValue;
        foreach (var r in all) if (r.B - r.T <= 40 && r.R - r.L > 100 && r.T < minTop) minTop = r.T;
        foreach (var r in all)
        {
            bool add = false;
            if (r.T == minTop && r.B - r.T <= 40 && r.R - r.L > 100) add = true;
            if (r.B - r.T > 200 && r.R - r.L > 200) // the scroll bars are tall too: width as well
            {
                add = true;
                foreach (var q in all)
                    if (!(q.L == r.L && q.T == r.T && q.R == r.R && q.B == r.B) && q.B - q.T > 200 && q.R - q.L > 200 && q.L >= r.L && q.T >= r.T && q.R <= r.R && q.B <= r.B) { add = false; break; }
            }
            if (add) { res.Add(r.L - w.L); res.Add(r.T - w.T); res.Add(r.R - r.L); res.Add(r.B - r.T); }
        }
        return res.ToArray();
    }
    public static string Size(string a)
    {
        if (!File.Exists(a)) return "missing";
        using (var x = new Bitmap(a)) return x.Width + "x" + x.Height;
    }
}
'@
}

$Root = $TempRoot + '\tc464p'
$StartDir = $Root + '\start'
$PopupClass = 'PopupMenuClass'
$ShotDir = Join-Path $ProbeOut 'shots'
[void][IO.Directory]::CreateDirectory($ShotDir)
$script:Pass = 0; $script:Fail = 0
function Add-Row([string]$Case, [bool]$Ok, [string]$Facts) {
    if ($Ok) { $script:Pass++ } else { $script:Fail++ }
    Out ("ROW {0} {1} {2}" -f $Case, (V $Ok), $Facts)
}
function Popups([int]$Id, [string]$Cls = $PopupClass) { return @([Drv098f]::Top([uint32]$Id) | Where-Object { [Drv098f]::Cls($_) -eq $Cls -and [Drv098f]::IsWindowVisible($_) }) }
function Wait-Popups([int]$Id, [int]$N = 1, [double]$Seconds = 6, [string]$Cls = $PopupClass) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { $p = Popups $Id $Cls; if ($p.Count -ge $N) { Start-Sleep -Milliseconds 800; return (Popups $Id $Cls) }; Start-Sleep -Milliseconds 100 }
    return @()
}
# captured again every 600 ms until two captures in a row are equal (menus fill and icons load
# asynchronously), at most 12 s
# the window's thread is waited for (it may be inside a shell extension) before every capture;
# the clipboard's sequence number is kept: the Paste items follow the user's clipboard
$script:Clip = @{}
$script:Regions = @{}
function Shot([IntPtr]$H, [string]$Name) {
    $f = Join-Path $ShotDir ($Name + '.png')
    $prev = Join-Path $ShotDir ($Name + '.prev.png')
    [void][Cmp464]::Idle($H)
    $ok = [Shot124]::Capture($H, $prev)
    $stable = $false
    for ($i = 0; $i -lt 20 -and -not $stable; $i++) {
        Start-Sleep -Milliseconds 600
        [void][Cmp464]::Idle($H)
        $ok = [Shot124]::Capture($H, $f)
        $stable = ([Cmp464]::Diff($prev, $f) -eq 0)
        if (-not $stable) { Copy-Item -LiteralPath $f -Destination $prev -Force }
    }
    Remove-Item -LiteralPath $prev -Force -ErrorAction SilentlyContinue
    $script:Clip[$Name] = [Cmp464]::GetClipboardSequenceNumber()
    if ($Name -match '_main$') {
        $script:Regions[$Name] = [Cmp464]::TextRegions($H)
        [IO.File]::WriteAllText((Join-Path $ShotDir ($Name + '.regions.txt')), (($script:Regions[$Name] | ForEach-Object { [string]$_ }) -join ','))
    }
    Out ("shot {0} ok={1} stable={2} size={3}" -f $Name, $ok, $stable, [Cmp464]::Size($f))
}
function Close-Popups([int]$Id, [string]$Cls = $PopupClass) {
    for ($i = 0; $i -lt 5; $i++) {
        $p = Popups $Id $Cls; if (-not $p.Count) { return }
        [void][Drv098f]::PostMessageW($p[-1], 0x0100, [IntPtr]0x1B, [IntPtr]1); Start-Sleep -Milliseconds 400
    }
}
function All-Texts([IntPtr]$W) {
    $t = New-Object System.Collections.ArrayList
    [void]$t.Add([Drv098f]::Txt($W))
    foreach ($k in [Drv098f]::Kids($W)) { $s = [Drv098f]::Txt($k); if ($s) { [void]$t.Add($s) } }
    return ($t -join ' | ')
}
function Copyright-Ok([string]$Text) {
    # every "Copyright" is followed by the sign; no replacement character anywhere
    if ($Text.IndexOf([char]0xFFFD) -ge 0) { return $false }
    $i = $Text.IndexOf('Copyright')
    while ($i -ge 0) {
        $rest = $Text.Substring($i + 9).TrimStart()
        # the sign, or the "(c)" a third party writes (7-Zip's Igor Pavlov line)
        if (-not $rest.StartsWith([string][char]0x00A9) -and -not $rest.StartsWith('(c)')) { return $false }
        $i = $Text.IndexOf('Copyright', $i + 9)
    }
    return $true
}

# --- manifest copies -------------------------------------------------------------------------
$Copies = New-Object System.Collections.ArrayList
function Make-Copy([string]$Code, [string]$Acp) {
    $dir = Split-Path -Parent $PlainExe
    $dst = Join-Path $dir ('tc464_' + $Code + '.exe')
    $man = Join-Path $ProbeOut ('manifest_' + $Code + '.xml')
    $orig = Join-Path $ProbeOut 'manifest_orig.xml'
    if (-not (Test-Path -LiteralPath $orig)) {
        & $Mt -nologo ('-inputresource:' + $PlainExe + ';#1') ('-out:' + $orig) | Out-Null
        if (-not (Test-Path -LiteralPath $orig)) { throw 'mt could not read the manifest' }
    }
    $x = [IO.File]::ReadAllText($orig)
    $block = '<asmv3:windowsSettings xmlns="http://schemas.microsoft.com/SMI/2019/WindowsSettings"><activeCodePage>' + $Acp + '</activeCodePage></asmv3:windowsSettings>'
    if ($x -match '</asmv3:application>') { $x = $x -replace '</asmv3:application>', ($block + '</asmv3:application>') }
    else { $x = $x -replace '</assembly>', ('<asmv3:application xmlns:asmv3="urn:schemas-microsoft-com:asm.v3">' + $block + '</asmv3:application></assembly>') }
    [IO.File]::WriteAllText($man, $x, (New-Object Text.UTF8Encoding $false))
    Copy-Item -LiteralPath $PlainExe -Destination $dst -Force
    [void]$Copies.Add($dst)
    for ($t = 0; $t -lt 3; $t++) {
        & $Mt -nologo -manifest $man ('-outputresource:' + $dst + ';#1') | Out-Null
        if ($LASTEXITCODE -eq 0) { break }
        Start-Sleep -Milliseconds 800
    }
    if ($LASTEXITCODE -ne 0) { throw "mt could not write the manifest of $dst" }
    $chk = Join-Path $ProbeOut ('manifest_check_' + $Code + '.xml')
    & $Mt -nologo ('-inputresource:' + $dst + ';#1') ('-out:' + $chk) | Out-Null
    $has = ([IO.File]::ReadAllText($chk)) -match ('<activeCodePage>' + [regex]::Escape($Acp) + '</activeCodePage>')
    Out ("copy {0}: activeCodePage {1} in the manifest: {2}" -f $dst, $Acp, $has)
    if (-not $has) { throw "the manifest of $dst lacks activeCodePage" }
    return $dst
}

# --- one run of one variant --------------------------------------------------------------------
function Capture-All([int]$id, [string]$Name, [bool]$PluginAbouts) {
    $main = Get-Main $id
    Shot $main ($Name + '_main')
    # context menu of the file (the caret moved down from '..'; the list is sorted: the file first)
    Key $id 0x28
    # review 1 (SHOULD): the shell adds some items (OneDrive, Notepad) only once its extensions are loaded, so
    # the first opening may be shorter; it is opened once unshot, and the second opening is captured
    Post-Cmd $main 858
    [void](Wait-Popups $id 1)
    Close-Popups $id
    [void](Serve $id 3)
    Post-Cmd $main 858
    $p = Wait-Popups $id 1
    Out ("{0} context popups: {1}" -f $Name, $p.Count)
    if ($p.Count) { Shot $p[0] ($Name + '_ctx') }
    Close-Popups $id
    [void](Serve $id 3)
    Post-Cmd $main 924
    $p = Wait-Popups $id 1
    Out ("{0} folder-menu popups: {1}" -f $Name, $p.Count)
    if ($p.Count) { Shot $p[0] ($Name + '_dirmenu') }
    Close-Popups $id
    [void](Serve $id 3)
    Post-Cmd $main 857
    Start-Sleep -Milliseconds 800
    [void][Drv098f]::PostMessageW($main, 0x0100, [IntPtr]0x28, [IntPtr]1)
    for ($m = 1; $m -le 9; $m++) {
        $p = Wait-Popups $id 1 4
        if (-not $p.Count) { Out ("{0} main menu {1}: no popup" -f $Name, $m); break }
        Shot $p[0] ($Name + '_menu' + $m)
        [void][Drv098f]::PostMessageW($p[0], 0x0100, [IntPtr]0x27, [IntPtr]1)
        Start-Sleep -Milliseconds 700
    }
    Close-Popups $id
    [void][Drv098f]::PostMessageW($main, 0x0100, [IntPtr]0x1B, [IntPtr]1)
    Start-Sleep -Milliseconds 600
    [void](Serve $id 3)
    # About box of the program
    $w = Open-ByCmd $id 2216 10
    if ($w -ne [IntPtr]::Zero) {
        Start-Sleep -Milliseconds 800
        $t = All-Texts $w
        Add-Row ($Name + '.about') (Copyright-Ok $t) ('text: ' + (Tail $t 160))
        Shot $w ($Name + '_about')
        Close-Win $w
        [void](Serve $id 3)
    }
    else { Add-Row ($Name + '.about') $false 'no About window' }
    if ($PluginAbouts) {
        $seen = 0; $bad = 0; $miss = 0
        for ($n = 0; $n -lt 40 -and $miss -lt 8; $n++) {
            $w = Open-ByCmd $id (5001 + $n) 4
            if ($w -eq [IntPtr]::Zero) { $miss++; continue }
            $miss = 0
            Start-Sleep -Milliseconds 600
            $t = All-Texts $w
            if ($t -match 'Copyright') {
                $seen++
                if (-not (Copyright-Ok $t)) { $bad++; Out ("{0} plug-in About {1} WRONG: {2}" -f $Name, $n, (Tail $t 200)) }
            }
            Close-Win $w
            [void](Serve $id 2)
        }
        Add-Row ($Name + '.plugin-abouts') ($seen -gt 0 -and $bad -eq 0) ("{0} About boxes with Copyright, {1} wrong" -f $seen, $bad)
    }
}

function Run-Variant([string]$Name, [string]$VExe, [string]$Lang, [bool]$Viewers, [bool]$PluginAbouts) {
    $script:Exe = $VExe
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Language' /t REG_SZ /d $Lang /f | Out-Null
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    $id = Start-Tc $StartDir
    [void](Serve $id 10)
    Capture-All $id $Name $PluginAbouts
    if ($WaitFile) {
        # the sandbox's switched states: the same process after the code page was switched in the
        # registry (m1), then the program started again without a Windows restart (m2)
        [IO.File]::WriteAllText($ReadyFile, 'ready')
        Out ("waiting for {0}" -f $WaitFile)
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 1200 -and -not (Test-Path -LiteralPath $WaitFile)) { Start-Sleep -Milliseconds 500 }
        Out ("signal seen: {0}" -f (Test-Path -LiteralPath $WaitFile))
        Capture-All $id ($Name + '-m1') $PluginAbouts
        Stop-Tc $id
        $id = Start-Tc $StartDir
        [void](Serve $id 10)
        Capture-All $id ($Name + '-m2') $PluginAbouts
    }
    Stop-Tc $id
    if ($Viewers) {
        & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 1 /f | Out-Null
        $id = Start-Tc $StartDir
        [void](Serve $id 10)
        foreach ($v in @(@('codeview', 1), @('mdview', 2))) {
            # the caret: '..' (0), view.c (1), view.md (2), then the Czech file - sorted by name
            Key $id 0x24
            for ($k = 0; $k -lt $v[1]; $k++) { Key $id 0x28 }
            $known = Get-Tops $id
            Post-Cmd (Get-Main $id) 742
            $vw = Wait-NewWin $id $known 20
            if ($vw -eq [IntPtr]::Zero) { Add-Row ($Name + '.' + $v[0]) $false 'no viewer window'; continue }
            Start-Sleep -Milliseconds 4000
            Shot $vw ($Name + '_' + $v[0] + '_bar')
            # Alt (menu mode) + Down: the first popup of the viewer's own (owner-drawn) menu
            [void][Drv098f]::PostMessageW($vw, 0x0112, [IntPtr]0xF100, [IntPtr]0)   # WM_SYSCOMMAND SC_KEYMENU
            Start-Sleep -Milliseconds 700
            [void][Drv098f]::PostMessageW($vw, 0x0100, [IntPtr]0x28, [IntPtr]1)
            $p = Wait-Popups $id 1 4 '#32768'
            Out ("{0} {1} popups: {2}" -f $Name, $v[0], $p.Count)
            if ($p.Count) { Shot $p[0] ($Name + '_' + $v[0] + '_popup1') }
            Close-Popups $id '#32768'
            [void][Drv098f]::PostMessageW($vw, 0x0100, [IntPtr]0x1B, [IntPtr]1)
            Start-Sleep -Milliseconds 500
            [void][Drv098f]::PostMessageW($vw, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
            Start-Sleep -Milliseconds 1500
        }
        Stop-Tc $id
    }
}

$backup = Join-Path $env:TEMP 'tc464p_backup.reg'
$existed = Backup-Reg $backup
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    [IO.File]::WriteAllText($LP + $StartDir + '\' + [string][char]0x017D + 'lu' + [string][char]0x0165 + 'ou' + [string][char]0x010D + 'k' + [string][char]0x00FD + '.txt', 'x')
    WriteFile ($StartDir + '\view.c') "int main(void) { return 0; }`r`n"
    WriteFile ($StartDir + '\view.md') "# Title`r`n`r`ntext`r`n"
    Set-Config
    Out ("probe464 exe {0}; probe ACP {1}" -f $PlainExe, [Drv098f]::GetACP())
    $list = $Variants.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ }
    $acpOf = @{ 'u8' = 'UTF-8'; 'ja' = 'ja-JP'; 'en' = 'en-US' }
    foreach ($v in $list) {
        $kind, $lang = $v.Split('-')
        $vexe = $(if ($kind -eq 'plain') { $PlainExe } else { Make-Copy $kind $acpOf[$kind] })
        $slg = $(if ($lang -eq 'cz') { 'czech.slg' } else { 'english.slg' })
        $view = (-not $NoViewers) -and $lang -eq 'cz'
        $abouts = (-not $NoPluginAbouts) -and $lang -eq 'cz'
        Out ("=== variant {0}: {1} {2}" -f $v, $vexe, $slg)
        try { Run-Variant $v $vexe $slg $view $abouts }
        catch { Add-Row ($v + '.run') $false ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
        foreach ($q in @($Started)) { if (Test-Alive $q) { Stop-Process -Id $q -Force } }
        Start-Sleep -Milliseconds 800
    }
    # EQ rows: each copy against the plain exe with the same language module
    $surfaces = @('main', 'ctx', 'dirmenu', 'menu1', 'menu2', 'menu3', 'menu4', 'menu5', 'menu6', 'menu7', 'menu8', 'menu9',
                  'codeview_bar', 'codeview_popup1', 'mdview_bar', 'mdview_popup1')
    foreach ($v in $list) {
        $kind, $lang = $v.Split('-')
        if ($kind -eq 'plain' -or $list -notcontains ('plain-' + $lang)) { continue }
        foreach ($s in $surfaces) {
            $a = Join-Path $ShotDir ('plain-' + $lang + '_' + $s + '.png')
            $b = Join-Path $ShotDir ($v + '_' + $s + '.png')
            if (-not (Test-Path -LiteralPath $a) -and -not (Test-Path -LiteralPath $b)) { continue }
            $na = 'plain-' + $lang + '_' + $s; $nb = $v + '_' + $s
            if ($s -eq 'main' -and $script:Regions.ContainsKey($na)) {
                $rg = $script:Regions[$na]
                $d = [Cmp464]::DiffIn($a, $b, $rg)
                Add-Row ("{0}.eq.{1}" -f $v, $s) ($d -eq 0) ("diff={0} in the menu bar and the file lists ({1} regions); whole window {2}" -f $d, ($rg.Count / 4), [Cmp464]::Diff($a, $b))
                continue
            }
            $d = [Cmp464]::Diff($a, $b)
            if ($d -gt 0 -and $script:Clip[$na] -ne $script:Clip[$nb]) {
                Out ("ROW {0}.eq.{1} SKIP diff={2}: the clipboard changed between the captures ({3} -> {4})" -f $v, $s, $d, $script:Clip[$na], $script:Clip[$nb])
                continue
            }
            Add-Row ("{0}.eq.{1}" -f $v, $s) ($d -eq 0) ("diff={0} plain={1} copy={2}" -f $d, [Cmp464]::Size($a), [Cmp464]::Size($b))
        }
    }
}
catch { Add-Row 'probe' $false ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($q in @($Started)) { if (Test-Alive $q) { Stop-Process -Id $q -Force } }
    Start-Sleep -Milliseconds 800
    $restored = Restore-Reg $backup $existed
    Out ("registry restored: {0}" -f $restored)
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    foreach ($c in $Copies) {
        for ($t = 0; $t -lt 10 -and (Test-Path -LiteralPath $c); $t++) { try { Remove-Item -LiteralPath $c -Force } catch { Start-Sleep -Milliseconds 1000 } }
        if (Test-Path -LiteralPath $c) { Out ('copy left: ' + $c) }
    }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    Out ("SUMMARY pass={0} fail={1}" -f $script:Pass, $script:Fail)
    [IO.File]::WriteAllLines((Join-Path $ProbeOut 'result.txt'), [string[]]$script:Lines, (New-Object Text.UTF8Encoding $false))
}
