# Feature 454 test phase G4, A2: awkward names with an identity oracle.
#
# Corpus %TEMP%\tc454g4a\root (made through \\?\ paths): twins that Win32 path normalization folds
# ("trail " / "trail", "dot." / "dot"), a leading space, "...", "a..b", non-BMP (emoji), NFC / NFD twins,
# combining marks, RTL text and U+202E, a lone surrogate (WTF-8), '#', '%', ';', '&', ']', '[', a leading
# '-', "$(PortableDir)", reserved-looking names ("con.txt", "nul", "COM1", "aux.c"), names of 255 UTF-16
# units (ASCII, CJK = 765 UTF-8 bytes, emoji), a chain of 22 folders of 40 characters (the relative
# name passes the panel's 780-byte name limit at level 18: "too deep below the root"), a junction with
# an odd name, a folder "ci" (case-insensitive) holding whichever of the case-rule variants the file
# system keeps apart (Turkish i, German sharp s, Greek sigma, the titlecase DZ, Kelvin sign, a ligature)
# and a case-sensitive folder "cs" holding all of them. Every folder holds "m.txt" (a twin name).
#
# Rows:
#   L    every corpus folder expanded (key Right via the seam): the rows equal the disk listing
#        (FindFirstFileExW, ordinal; names decoded as WTF-8) - no cut name, no folded twin, no extra row
#   R    Alt+Shift+Right on deep: expanded down to the naming limit, the folder below the limit [U] with
#        "too deep" on the information line; every row's name whole
#   V.*  F3 on X\m.txt: the viewer's title names exactly root\X\m.txt and that path is the same file
#   C.*  reveal (seam 7, ChangePathToDisk as Alt+F12) of root\X with m.txt: the root stays, the focus is
#        X\m.txt and it is the same file (identity)
#   K.*  reveal of ci\<variant> and cs\<variant> for every case-rule variant (also the ones the file
#        system folds): the focused row is the same file as the path asked, never a twin
#   B.*  Set as Root on X, then Backspace: the root is back and the focus is on X (exact spelling)
#   N.*  F2 (Rename dialog) on X\m.txt -> m_ren.txt: the renamed file is the one with X\m.txt's file id;
#        the twins keep their names
#   F    files with odd names created from outside in expanded folders: after a refresh the rows equal
#        the disk again
#   NEG  negative controls: the oracle must fail a dump whose one name was folded (trailing space cut)
#        and a dump with one row removed; the identity check must fail for a twin
#
# MUST run through tools\run_on_hidden_desktop.ps1. Registry backed up and restored + verified. ASCII.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$OutDir = '',
    [string]$Only = 'L,R,V,C,K,B,N,F,NEG',
    [string]$BList = ''     # B only: 'cs' = the case-sensitive Greek sigma and Turkish i variants (sigmas twice, both orders)
)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$MyOut = $OutDir
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\454-panel-tree-view\probe\tree454_lib.ps1')
$OutDir = $MyOut
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'tc454g4a_out' }
if (-not [IO.Directory]::Exists($OutDir)) { [void][IO.Directory]::CreateDirectory($OutDir) }

if (-not ('G4W' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using Microsoft.Win32.SafeHandles;
public static class G4W
{
    // WTF-8 (feature 066): a surrogate code point encoded as 3 bytes decodes to that lone surrogate
    public static string Dec(string hex)
    {
        var b = new byte[hex.Length / 2];
        for (int i = 0; i < b.Length; i++) b[i] = Convert.ToByte(hex.Substring(2 * i, 2), 16);
        var sb = new StringBuilder();
        int k = 0;
        while (k < b.Length)
        {
            int c = b[k];
            if (c < 0x80) { sb.Append((char)c); k++; continue; }
            int n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
            int cp = n == 4 ? c & 7 : n == 3 ? c & 15 : c & 31;
            for (int j = 1; j < n && k + j < b.Length; j++) cp = (cp << 6) | (b[k + j] & 63);
            k += n;
            if (cp >= 0x10000) { cp -= 0x10000; sb.Append((char)(0xD800 + (cp >> 10))); sb.Append((char)(0xDC00 + (cp & 0x3FF))); }
            else sb.Append((char)cp);
        }
        return sb.ToString();
    }
    public static byte[] Enc(string s)
    {
        var l = new List<byte>();
        for (int i = 0; i < s.Length; i++)
        {
            int cp = s[i];
            if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < s.Length && s[i + 1] >= 0xDC00 && s[i + 1] <= 0xDFFF) { cp = 0x10000 + ((cp - 0xD800) << 10) + (s[i + 1] - 0xDC00); i++; }
            if (cp < 0x80) l.Add((byte)cp);
            else if (cp < 0x800) { l.Add((byte)(0xC0 | (cp >> 6))); l.Add((byte)(0x80 | (cp & 63))); }
            else if (cp < 0x10000) { l.Add((byte)(0xE0 | (cp >> 12))); l.Add((byte)(0x80 | ((cp >> 6) & 63))); l.Add((byte)(0x80 | (cp & 63))); }
            else { l.Add((byte)(0xF0 | (cp >> 18))); l.Add((byte)(0x80 | ((cp >> 12) & 63))); l.Add((byte)(0x80 | ((cp >> 6) & 63))); l.Add((byte)(0x80 | (cp & 63))); }
        }
        return l.ToArray();
    }
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    struct BHFI { public uint Attr; public long C, A, W; public uint Serial, SizeHigh, SizeLow, Links, IdxHigh, IdxLow; }
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool GetFileInformationByHandle(SafeFileHandle h, out BHFI i);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern SafeFileHandle CreateFileW(string name, uint access, uint share, IntPtr sa, uint disp, uint flags, IntPtr tmpl);
    public static string Id(string p)
    {
        string lp = p.StartsWith(@"\\?\") ? p : @"\\?\" + p;
        using (var h = CreateFileW(lp, 0x80, 7, IntPtr.Zero, 3, 0x02000000 | 0x00200000, IntPtr.Zero))
        {
            if (h.IsInvalid) return "";
            BHFI i; if (!GetFileInformationByHandle(h, out i)) return "";
            return i.Serial.ToString("X8") + ":" + i.IdxHigh.ToString("X8") + i.IdxLow.ToString("X8");
        }
    }
}
'@
}

$Base = $TempRoot + '\tc454g4a'
$Root = $Base + '\root'
$StartDir = $Base + '\right'
$JTarget = $Base + '\jt'
$CfgKey = "$RegKey\Settings\Configuration"
$CM_REFRESH = 740; $CM_LEFTTREE = 2980; $CM_SETROOT = 2955; $CM_VIEW = 742; $CM_RENAMEFILE = 754
$VK_RIGHT = 0x27; $VK_LEFT = 0x25; $VK_BACK = 0x08
$M_ALTSHIFT = 5
$Opts = New-Object T454+Opts
$Opts.Masks = [string[]]@()
$Opts.StrictUnreadable = $false
$Opts.HideHidden = $true
$Results = New-Object System.Collections.ArrayList
$swAll = [Diagnostics.Stopwatch]::StartNew()
function U32([int]$cp) { return [char]::ConvertFromUtf32($cp) }

function Rec([string]$Case, [string]$Verdict, [string]$Facts, [double]$Sec = -1) {
    if ($Sec -ge 0) { $Facts = ("{0} [{1:N1} s]" -f $Facts, $Sec) }
    Row $Case '' $Verdict $Facts
    [void]$Results.Add([pscustomobject]@{ Case = $Case; Verdict = $Verdict; Sec = $Sec })
}
function Reset-Reg {
    & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
    if ($existed) { & cmd.exe /c "reg import `"$backup`" >nul 2>&1" }
    & cmd.exe /c "reg query `"$RegKey\Settings\Configuration`" >nul 2>&1 || (reg query `"$RegKey\0.1\Configuration`" >nul 2>&1 && reg copy `"$RegKey\0.1`" `"$RegKey\Settings`" /s /f >nul 2>&1)"
    Set-Config
    foreach ($v in @(@('Use Recycle Bin', 0), @('Tree Remember Expansion', 1), @('Panel Tabs', 1), @('Hide Hidden and System Files and Directories', 1),
            @('Tree Show Excluded', 0), @('Save History', 1), @('Tree Expand Limit', 5000))) { & reg.exe add "$CfgKey" /v $v[0] /t REG_DWORD /d $v[1] /f | Out-Null }
    & cmd.exe /c "reg add `"$CfgKey`" /v `"Tree Exclude Masks`" /t REG_SZ /d `"`" /f >nul 2>&1 <nul"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Left Panel`" /f >nul 2>&1"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Right Panel`" /f >nul 2>&1"
}

# ---- the corpus --------------------------------------------------------------------------------------
$Odd = New-Object System.Collections.ArrayList   # top-level odd folders (each with m.txt)
$Deep = 'deep'
$DeepComp = 'p' * 40
$TooDeepLevel = 18
$CaseVariants = @((U32 0x3A3), (U32 0x3C3), (U32 0x3C2), (U32 0x130), 'i', 'I', (U32 0x131), (U32 0xDF), (U32 0x1E9E), (U32 0x1C4), (U32 0x1C5), (U32 0x1C6), 'k', 'K', (U32 0x212A), (U32 0xFB00), 'ff')
$CiMade = New-Object System.Collections.ArrayList
$CiFolded = New-Object 'System.Collections.Generic.Dictionary[string,string]' ([StringComparer]::Ordinal)    # variant -> the folder that holds it in ci (ordinal keys: PowerShell's @{} folds case and NFC/NFD)
$Notes = New-Object System.Collections.ArrayList
function TryDir([string]$p) { try { [void][IO.Directory]::CreateDirectory($LP + $p); return $true } catch { [void]$Notes.Add('cannot create ' + (Esc $p) + ': ' + $_.Exception.Message); return $false } }
function TryFile([string]$p, [string]$t) { try { [IO.File]::WriteAllText($LP + $p, $t, (New-Object Text.ASCIIEncoding)); return $true } catch { [void]$Notes.Add('cannot create ' + (Esc $p) + ': ' + $_.Exception.Message); return $false } }
function Make-Corpus {
    Remove-Corpus
    NewDir $StartDir; NewDir $Root; NewDir $JTarget; WriteFile ($JTarget + '\m.txt') 'jt'
    $names = @('trail ', 'trail', 'dot.', 'dot', ' lead', '...', 'a..b', ((U32 0x1F600) + ' smile'), ('caf' + (U32 0xE9)), ('cafe' + (U32 0x301)),
        ('z' + (U32 0x335) + (U32 0x336) + (U32 0x337)), ((U32 0x5E9) + (U32 0x5DC) + (U32 0x5D5) + (U32 0x5DD)), ('lone' + [char]0xD800), '#hash', '%20pct',
        'semi;colon', 'amp&er', 'brack]et', '[x]', '-dash', '$(PortableDir)', 'nul', 'COM1', 'con ', ('L' * 255), ((U32 0x4E2D) * 255),
        (((U32 0x1F4C1) * 127) + 'e'))
    foreach ($n in $names) {
        if (TryDir ($Root + '\' + $n)) { [void]$Odd.Add($n); $null = TryFile ($Root + '\' + $n + '\m.txt') $n }
    }
    # a folder whose content would pass the 780-byte relative-name limit (254 CJK + 'A' = 763 bytes)
    $cjk2 = ((U32 0x4E2D) * 254) + 'A'
    if (TryDir ($Root + '\' + $cjk2)) { $null = TryFile ($Root + '\' + $cjk2 + '\abcdefghijklmnop.txt') 'x' }
    $null = TryFile ($Root + '\con.txt') 'con'; $null = TryFile ($Root + '\aux.c') 'aux'; $null = TryFile ($Root + '\abc' + (U32 0x202E) + 'txt.exe') 'rlo'
    $null = TryFile ($Root + '\m.txt') 'root'
    # the deep chain
    $p = $Root + '\' + $Deep
    for ($i = 1; $i -le 22; $i++) { $p += '\' + $DeepComp; NewDir $p }
    WriteFile ($p + '\f.txt') 'deep'
    # a junction with an odd name
    $jn = 'j' + (U32 0xFC) + 'nc ' + (U32 0x2603) + ' #;[1]'
    & cmd.exe /c "mklink /J `"$Root\$jn`" `"$JTarget`" >nul 2>&1"
    if ([IO.Directory]::Exists($LP + $Root + '\' + $jn)) { $script:Junc = $jn } else { $script:Junc = $null; [void]$Notes.Add('junction with a non-ASCII name not created by mklink') }
    # case-rule variants: ci (the file system's rule) and cs (case-sensitive)
    NewDir ($Root + '\ci'); NewDir ($Root + '\cs')
    & fsutil.exe file setCaseSensitiveInfo ($Root + '\cs') enable | Out-Null
    foreach ($v in $CaseVariants) {
        $existing = @([IO.Directory]::GetDirectories($LP + $Root + '\ci') | ForEach-Object { [IO.Path]::GetFileName($_) })
        $hit = $existing | Where-Object { [IO.Directory]::Exists($LP + $Root + '\ci\' + $v) -and $_ -ceq $v }
        if ([IO.Directory]::Exists($LP + $Root + '\ci\' + $v)) {
            # folded onto a folder already there
            $holder = $null; foreach ($e in $existing) { if ([T454]::SameFile(($Root + '\ci\' + $e), ($Root + '\ci\' + $v)) -eq 1) { $holder = $e } }
            $CiFolded[$v] = $holder
        }
        else { NewDir ($Root + '\ci\' + $v); WriteFile ($Root + '\ci\' + $v + '\m.txt') $v; [void]$CiMade.Add($v); $CiFolded[$v] = $v }
        NewDir ($Root + '\cs\' + $v); WriteFile ($Root + '\cs\' + $v + '\m.txt') $v
    }
}
function Remove-Corpus {
    if ($script:Junc -and [IO.Directory]::Exists($LP + $Root + '\' + $script:Junc)) { [IO.Directory]::Delete($LP + $Root + '\' + $script:Junc) }
    if ([IO.Directory]::Exists($LP + $Root)) {
        foreach ($d in [IO.Directory]::GetDirectories($LP + $Root)) { $a = [IO.File]::GetAttributes($d); if ($a -band [IO.FileAttributes]::ReparsePoint) { [IO.Directory]::Delete($d) } }
    }
    if ([IO.Directory]::Exists($LP + $Base)) { [IO.Directory]::Delete($LP + $Base, $true) }
}

# ---- the program ---------------------------------------------------------------------------------------
# a dump whose names are decoded as WTF-8 (the lib decodes UTF-8 with U+FFFD for a lone surrogate)
function Dump-W([int]$Id) {
    $d = Tl-Dump $Id
    $i = 0
    $d.E.Clear(); $d.U.Clear()
    foreach ($l in @($d.Raw)) {
        $f = $l.Split("`t")
        if ($f[0] -eq 'R') { $d.Rows[$i].Name = [G4W]::Dec($f[5]); $i++ }
        elseif ($f[0] -eq 'E') { [void]$d.E.Add([G4W]::Dec($f[1])) }
        elseif ($f[0] -eq 'U') { [void]$d.U.Add([G4W]::Dec($f[1])) }
        elseif ($f[0] -eq 'H') { $d.Path = [G4W]::Dec($f[1]); if ($f.Count -gt 13) { $d.Root = [G4W]::Dec($f[13]) } }
    }
    return $d
}
function Focus([int]$Id, [string]$name) { $d = Dump-W $Id; return (Tl-FocusRow $Id $d $name) }
function Expand([int]$Id, [string]$name, [int]$Mods = 0) {
    $d = Dump-W $Id
    $r = $d.Find($name)
    if (-not $r) { return $false }
    if ($r.E -and $Mods -eq 0) { return $true }
    [void](Tl-SendOp $Id 2 $r.Index)
    Tl-SeamKey $Id $VK_RIGHT $Mods
    $null = Tl-Settle $Id 2
    return $true
}
function Start-Tree {
    Reset-Reg
    $id = Start-Tc $Root
    $null = Serve $id 2
    Tl-PostCmd $id $CM_LEFTTREE
    $null = Tl-Settle $id 3
    $d = Dump-W $id
    if ($d.Tree -ne 1) { throw 'the left panel did not switch to the Tree view' }
    return $id
}
function Ensure([int]$Id) {
    if ($Id -and (Test-Alive $Id) -and -not (Fatal-Win $Id)) { return $Id }
    if ($Id -and (Test-Alive $Id)) { Out ('FATAL window: ' + (Fatal-Win $Id)); Kill-Mine $Id }
    return (Start-Tree)
}
function InfoLine([int]$Id) {
    try { if ([IO.File]::Exists($TlDump)) { [IO.File]::Delete($TlDump) } } catch { }
    [void](Tl-SendOp $Id 0 0)
    $t = ''
    try { foreach ($l in [IO.File]::ReadAllLines($TlDump, $Utf8)) { if ($l.StartsWith('   info=')) { $t = $l.Substring(8) } } } catch { }
    return $t
}
function Focus-Abs($d) { $f = $d.Focused; if (-not $f -or $f -eq '..' -or $f -eq '<none>') { return '' }; return $d.Path.TrimEnd('\') + '\' + $f }
function Write-FocusW([string]$folder, [string]$name) { [IO.File]::WriteAllBytes($TlFocus, [G4W]::Enc($folder + '|' + $name)) }
function Reveal([int]$Id, [string]$folder, [string]$name) {
    Write-FocusW $folder $name
    Tl-Post $Id 7 0
    $null = Tl-Settle $Id 3
    Start-Sleep -Milliseconds 300
    $null = Tl-Settle $Id 2
}
function Collapse-All([int]$Id) {
    $d = Dump-W $Id
    $top = @($d.Rows | Where-Object { -not $_.Up -and $_.Depth -eq 0 } | Select-Object -First 1)
    if ($top.Count -eq 0) { return }
    [void](Tl-SendOp $Id 2 $top[0].Index)
    Tl-SeamKey $Id $VK_LEFT $M_ALTSHIFT
    $null = Tl-Settle $Id 2
}
function Inv($d) { return @([T454]::Check($d, $Opts) | Where-Object { $_ -notmatch '^(MEMCOUNT|ELISTFAIL)' }) }
# F3 on the focused row: the viewer's title (and any box)
function View-Focused([int]$Id) {
    $known = Get-Tops $Id
    Tl-PostCmd $Id $CM_VIEW
    $w = Wait-NewWin $Id $known 12
    if ($w -eq [IntPtr]::Zero) { return [pscustomobject]@{ Title = '<no window>'; Box = '' } }
    Start-Sleep -Milliseconds 600
    $cls = [Drv098f]::Cls($w); $t = [Drv098f]::Txt($w)
    $box = ''
    if ($cls -eq '#32770') { $box = WinDesc $w; Click-Ok $w }
    else { [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 600 }
    return [pscustomobject]@{ Title = $t; Box = $box }
}

$backup = Join-Path $env:TEMP 'tc454g4a_reg_backup.reg'
$existed = Backup-Reg $backup
Tl-Init
if ([IO.File]::Exists($TlRefuse)) { [IO.File]::Delete($TlRefuse) }
$want = { param($c) (($Only -split ',') -contains $c) }
$id = 0
try {
    Out ("Feature 454 G4 A2 (awkward names); exe {0}; {1}" -f $Exe, (Get-Date -Format s))
    Make-Corpus
    Out ("corpus: {0} odd folders; ci kept apart: {1}; folded in ci: {2}; notes: {3}" -f $Odd.Count, (Esc ($CiMade -join ' ')),
        (Esc ((@($CiFolded.Keys | Where-Object { -not ($CiFolded[$_] -ceq $_) } | ForEach-Object { $_ + '->' + $CiFolded[$_] })) -join ' ')), ($Notes -join '; '))
    $before = Reports
    $id = Start-Tree

    # ---- L: every corpus folder expanded --------------------------------------------------------------
    if (& $want 'L') {
        $sw = [Diagnostics.Stopwatch]::StartNew()
        foreach ($n in @($Odd) + @('ci', 'cs')) { [void](Expand $id $n) }
        foreach ($v in $CiMade) { [void](Expand $id ('ci\' + $v)) }
        foreach ($v in $CaseVariants) { [void](Expand $id ('cs\' + $v)) }
        if ($script:Junc) { [void](Expand $id $script:Junc) }
        $d = Dump-W $id
        $v = Inv $d
        $miss = @(); foreach ($n in $Odd) { $r = $d.Find($n); if (-not $r -or -not $r.E) { $miss += (Esc $n) + '(' + $(if ($r) { $r.Flags } else { 'no row' }) + ')' } }
        foreach ($x in $CaseVariants) { $r = $d.Find('cs\' + $x); if (-not $r -or -not $r.E) { $miss += 'cs\' + (Esc $x) } }
        $script:LDump = $d
        $ok = $v.Count -eq 0 -and $miss.Count -eq 0
        Rec 'A2.L' (V $ok) ("{0} rows, {1} expanded; not expanded: [{2}]{3}" -f $d.Rows.Count, $d.E.Count, ($miss -join ', '), $(if ($v.Count) { '; ' + ($v -join '; ') } else { '' })) $sw.Elapsed.TotalSeconds
    }

    # ---- R: recursive expansion of the deep chain --------------------------------------------------------
    if (& $want 'R') {
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $id = Ensure $id
        [void](Expand $id $Deep $M_ALTSHIFT)
        $null = Tl-Settle $id 2
        $d = Dump-W $id
        $v = @(Inv $d)
        $rel = $Deep; $levels = 0
        for ($i = 1; $i -le 22; $i++) { $rel += '\' + $DeepComp; $r = $d.Find($rel); if ($r) { $levels = $i; $last = $r } }
        $tooRel = $Deep + ('\' + $DeepComp) * $TooDeepLevel
        $tr = $d.Find($tooRel)
        $info = ''
        if ($tr) { [void](Tl-SendOp $id 2 $tr.Index); $info = InfoLine $id }
        $okU = $tr -and $tr.U -and -not $tr.E
        $okLevels = $levels -eq $TooDeepLevel
        $cut = @($d.Rows | Where-Object { $_.Name.StartsWith($Deep + '\') -and ($_.Name.Split('\') | Where-Object { $_ -ne $Deep -and $_ -ne $DeepComp -and $_ -ne 'f.txt' }) })
        $ok = $v.Count -eq 0 -and $okU -and $okLevels -and $cut.Count -eq 0
        Rec 'A2.R' (V $ok) ("levels shown {0} (want {1}); level {1} flags '{2}'; info '{3}'; rows with a cut component {4}{5}" -f $levels, $TooDeepLevel, $(if ($tr) { $tr.Flags } else { 'no row' }), (Esc $info), $cut.Count, $(if ($v.Count) { '; ' + ($v -join '; ') } else { '' })) $sw.Elapsed.TotalSeconds
        # reveal into level 10 (a full path over MAX_PATH): the root stays, level 10 focused
        Collapse-All $id
        $lvl10 = $Deep + ('\' + $DeepComp) * 10
        $sw = [Diagnostics.Stopwatch]::StartNew()
        Reveal $id ($Root + '\' + $lvl10) ''
        $d = Dump-W $id
        $ok = (PEq $d.Path $Root) -and (SEq $d.Focused $lvl10) -and (@(Inv $d).Count -eq 0)
        Rec 'A2.R.reveal10' (V $ok) ("path {0}; focus {1} (full path {2} characters)" -f (Tail $d.Path 40), (Tail $d.Focused 50), ($Root.Length + 1 + $lvl10.Length)) $sw.Elapsed.TotalSeconds
        # reveal into a folder below the naming limit (level 20 without a name, level 22 with its f.txt):
        # the tree cannot show it - re-root there (FR-021) or stay; never a wrong folder, no error box
        foreach ($case in @(@('reveal20', 20, ''), @('reveal22', 22, 'f.txt'))) {
            $lvl = $Deep + ('\' + $DeepComp) * $case[1]
            $sw = [Diagnostics.Stopwatch]::StartNew()
            Reveal $id ($Root + '\' + $lvl) $case[2]
            $boxes = @(Tl-Boxes $id -Close)
            $d = Dump-W $id
            $fa = Focus-Abs $d
            $target = $Root + '\' + $lvl
            $okPlace = ((SEq $d.Path $target) -or (PEq $d.Path $Root))
            $wrong = $fa -and -not $fa.StartsWith($Root + '\' + $Deep, [StringComparison]::Ordinal)
            $okFocus = if ($case[2] -and (SEq $d.Path $target)) { SEq $d.Focused $case[2] } else { $true }
            $ok = $okPlace -and -not $wrong -and $okFocus -and (@(Inv $d).Count -eq 0) -and $boxes.Count -eq 0
            Rec ('A2.R.' + $case[0]) (V $ok) ("path {0} (rooted at the target: {1}); focus {2}; boxes {3}" -f (Tail $d.Path 50), (SEq $d.Path $target), (Tail $d.Focused 40), $(if ($boxes.Count) { ($boxes -join ' || ') -replace ('p' * 40), 'P40' } else { 'none' })) $sw.Elapsed.TotalSeconds
            if (-not (PEq $d.Path $Root)) { Reveal $id $Root ''; $null = Tl-Settle $id 2 }
            $null = Tl-Boxes $id -Close
        }
        Collapse-All $id
    }

    # ---- V: F3 on X\m.txt -------------------------------------------------------------------------------
    if (& $want 'V') {
        $id = Ensure $id
        foreach ($n in $Odd) {
            $sw = [Diagnostics.Stopwatch]::StartNew()
            [void](Expand $id $n)
            if (-not (Focus $id ($n + '\m.txt'))) { Rec ('A2.V.' + (Esc $n)) 'FAIL' 'no row m.txt below it'; continue }
            $want0 = $Root + '\' + $n + '\m.txt'
            $r = View-Focused $id
            $title = $r.Title
            # the caption begins with the file's path: "path - Viewer" (internal viewer, the path cut to
            # MAX_PATH - 1 bytes at a whole character) or "path [Plain Text] - Code Viewer" (Code Viewer)
            $whole = $Utf8.GetByteCount($want0) -le 259
            $okTitle = $title.StartsWith($want0 + ' ', [StringComparison]::Ordinal)
            if (-not $okTitle -and -not $whole) { $k = $title.IndexOf(' - ', [StringComparison]::Ordinal); $okTitle = $k -gt 40 -and $want0.StartsWith($title.Substring(0, $k), [StringComparison]::Ordinal) }
            $idOk = [G4W]::Id($want0) -ne ''
            $ok = $okTitle -and $idOk -and -not $r.Box
            Rec ('A2.V.' + (Tail $n 24)) (V $ok) ("title '{0}'{1}" -f (Tail $title 90), $(if ($r.Box) { '; box ' + $r.Box } else { '' })) $sw.Elapsed.TotalSeconds
            Collapse-All $id
        }
    }

    # ---- C: reveal root\X with m.txt ---------------------------------------------------------------------
    if (& $want 'C') {
        $id = Ensure $id
        foreach ($n in @($Odd)) {
            $sw = [Diagnostics.Stopwatch]::StartNew()
            Collapse-All $id
            Reveal $id ($Root + '\' + $n) 'm.txt'
            $boxes = @(Tl-Boxes $id -Close)
            $d = Dump-W $id
            $fa = Focus-Abs $d
            $asked = $Root + '\' + $n + '\m.txt'
            $same = if ($fa) { [T454]::SameFile($fa, $asked) } else { -1 }
            $ok = (PEq $d.Path $Root) -and (SEq $d.Focused ($n + '\m.txt')) -and $same -eq 1 -and $boxes.Count -eq 0 -and (@(Inv $d).Count -eq 0)
            Rec ('A2.C.' + (Tail $n 24)) (V $ok) ("path {0}; focus {1}; same file {2}{3}" -f (Tail $d.Path 30), (Tail $d.Focused 50), $same, $(if ($boxes.Count) { '; boxes ' + ($boxes -join ' || ') } else { '' })) $sw.Elapsed.TotalSeconds
            if (-not (PEq $d.Path $Root)) { Reveal $id $Root '' }
        }
    }

    # ---- K: case-rule variants -----------------------------------------------------------------------------
    if (& $want 'K') {
        $id = Ensure $id
        foreach ($sub in @('ci', 'cs')) {
            foreach ($x in $CaseVariants) {
                $sw = [Diagnostics.Stopwatch]::StartNew()
                Collapse-All $id
                Reveal $id ($Root + '\' + $sub + '\' + $x) 'm.txt'
                $boxes = @(Tl-Boxes $id -Close)
                $d = Dump-W $id
                $fa = Focus-Abs $d
                $asked = $Root + '\' + $sub + '\' + $x + '\m.txt'
                $same = if ($fa) { [T454]::SameFile($fa, $asked) } else { -1 }
                $holder = if ($sub -eq 'cs') { $x } else { $CiFolded[$x] }
                $okFocus = (SEq $d.Focused ($sub + '\' + $holder + '\m.txt')) -or ((-not (PEq $d.Path $Root)) -and $same -eq 1)
                $ok = $same -eq 1 -and $okFocus -and -not (@($boxes | Where-Object { $_ -match $FatalRx }).Count) -and (@(Inv $d).Count -eq 0)
                Rec ('A2.K.' + $sub + '.' + (Esc $x)) (V $ok) ("path {0}; focus {1}; same file as asked {2}; the file system keeps it as {3}{4}" -f (Tail $d.Path 30), (Esc $d.Focused), $same, (Esc $holder), $(if ($boxes.Count) { '; boxes ' + ($boxes -join ' || ') } else { '' })) $sw.Elapsed.TotalSeconds
                if (-not (PEq $d.Path $Root)) { Reveal $id $Root '' }
            }
        }
    }

    # ---- B: Set as Root on X, then Backspace -------------------------------------------------------------
    if (& $want 'B') {
        $id = Ensure $id
        $bNames = @($Odd) + @(('cs\' + (U32 0x3C2)), ('cs\' + (U32 0x3C3)))
        if ($BList -eq 'cs') { $g = @((U32 0x3A3), (U32 0x3C3), (U32 0x3C2)); $bNames = @(@($g) + @($g[2], $g[1], $g[0]) + @('i', 'I', (U32 0x130), (U32 0x131)) | ForEach-Object { 'cs\' + $_ }) }
        foreach ($n in $bNames) {
            $sw = [Diagnostics.Stopwatch]::StartNew()
            Collapse-All $id
            if ($n.StartsWith('cs\')) { [void](Expand $id 'cs') }
            if (-not (Focus $id $n)) { Rec ('A2.B.' + (Tail $n 24)) 'FAIL' 'no row'; continue }
            Tl-PostCmd $id $CM_SETROOT; $null = Tl-Settle $id 3
            $d1 = Dump-W $id
            $want1 = $Root + '\' + $n
            $ok1 = SEq $d1.Path $want1
            $d0 = Dump-W $id
            $first = @($d0.Rows | Where-Object { -not $_.Up } | Select-Object -First 1)
            if ($first.Count) { [void](Tl-SendOp $id 2 $first[0].Index) }
            Tl-Keys $id $VK_BACK; $null = Tl-Settle $id 3   # (Backspace is the panel's key, not TreeOnKeyDown's: sent to the list as the other probes do)
            $boxes = @(Tl-Boxes $id -Close); $null = Tl-Settle $id 2; $boxes += @(Tl-Boxes $id -Close)
            $d2 = Dump-W $id
            $parent = if ($n.StartsWith('cs\')) { $Root + '\cs' } else { $Root }
            $leaf = if ($n.StartsWith('cs\')) { $n.Substring(3) } else { $n }
            $ok2 = (SEq $d2.Path $parent) -and (SEq $d2.Focused $leaf) -and [T454]::SameFile((Focus-Abs $d2), $want1) -eq 1
            $boxes += @(Tl-Boxes $id -Close)
            $twinNotes = @($boxes | Where-Object { $_ -match 'different Unicode spellings' }).Count
            $boxes = @($boxes | Where-Object { $_ -notmatch 'different Unicode spellings' })   # another feature's note on the root's NFC/NFD twins, shown at its listing
            $ok = $ok1 -and $ok2 -and $boxes.Count -eq 0 -and (@(Inv $d2).Count -eq 0)
            Rec ('A2.B.' + (Tail $n 24)) (V $ok) ("set as root: {0}; Backspace: path {1}, focus {2}; NFC/NFD notes {4}{3}" -f (Tail $d1.Path 40), (Tail $d2.Path 30), (Tail $d2.Focused 40), $(if ($boxes.Count) { '; boxes ' + ($boxes -join ' || ') } else { '' }), $twinNotes) $sw.Elapsed.TotalSeconds
            if (-not (SEq $d2.Path $Root)) { Reveal $id $Root ''; $null = Tl-Boxes $id -Close }
        }
    }

    # ---- N: rename X\m.txt by the Rename dialog ------------------------------------------------------------
    if (& $want 'N') {
        $id = Ensure $id
        foreach ($n in @('trail ', 'dot.', ('cafe' + (U32 0x301)), ('lone' + [char]0xD800), 'con ', ('L' * 255), ((U32 0x4E2D) * 255))) {
            if ($Odd -notcontains $n) { continue }
            $sw = [Diagnostics.Stopwatch]::StartNew()
            Collapse-All $id
            [void](Expand $id $n)
            $src = $Root + '\' + $n + '\m.txt'
            $id0 = [G4W]::Id($src)
            $twinIds = New-Object 'System.Collections.Generic.Dictionary[string,string]' ([StringComparer]::Ordinal); foreach ($t in $Odd) { if ($t -cne $n) { $twinIds[$t] = [G4W]::Id($Root + '\' + $t + '\m.txt') } }
            if (-not (Focus $id ($n + '\m.txt'))) { Rec ('A2.N.' + (Tail $n 24)) 'FAIL' 'no row'; continue }
            $dlg = Open-ByCmd $id $CM_RENAMEFILE
            $shown = '<no dialog>'
            if ($dlg -ne [IntPtr]::Zero) {
                $kids = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::IsWindowVisible($_) })
                $ctl = @($kids | Where-Object { [Drv098f]::Cls($_) -eq 'ComboBox' }) + @($kids | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' }) | Select-Object -First 1
                $shown = if ($ctl) { [Drv098f]::GetText($ctl, 5000) } else { '<no field>' }
                if ($ctl) { [void][Drv098f]::SetText($ctl, 'm_ren.txt', 5000) }
                Click-Ok $dlg
            }
            $s = Serve $id 4
            $s.Messages = @($s.Messages | Where-Object { $_ -notmatch 'different Unicode spellings' })
            $dst = $Root + '\' + $n + '\m_ren.txt'
            $okId = [G4W]::Id($dst) -eq $id0 -and $id0 -ne ''
            $twinsOk = $true; $bad = @()
            foreach ($t in @($twinIds.Keys)) { if ([G4W]::Id($Root + '\' + $t + '\m.txt') -ne $twinIds[$t]) { $twinsOk = $false; $bad += (Esc $t) } }
            $ok = $okId -and $twinsOk -and ($shown -ceq 'm.txt') -and (Msgs $s) -eq 'no window'
            Rec ('A2.N.' + (Tail $n 24)) (V $ok) ("field '{0}'; renamed file is X\m.txt by id: {1}; twins unchanged: {2}{3}; {4}" -f (Esc $shown), $okId, $twinsOk, $(if ($bad.Count) { ' [' + ($bad -join ', ') + ']' } else { '' }), (Msgs $s)) $sw.Elapsed.TotalSeconds
            if ([IO.File]::Exists($LP + $dst)) { [IO.File]::Move($LP + $dst, $LP + $src) }
            $null = Tl-Settle $id 2
        }
    }

    # ---- F: odd files created from outside, then a refresh -------------------------------------------------
    if (& $want 'F') {
        $id = Ensure $id
        $sw = [Diagnostics.Stopwatch]::StartNew()
        Collapse-All $id
        $tgt = @('trail ', 'dot.', ((U32 0x1F600) + ' smile'), 'cs')
        foreach ($n in $tgt) { [void](Expand $id $n) }
        $new = @('new ', 'new.', (U32 0x1F4A9), ('x' + [char]0xDBFF), 'N', 'n')
        foreach ($n in $tgt) { foreach ($f in $new) { $null = TryFile ($Root + '\' + $n + '\' + $f) 'f' } }
        Start-Sleep -Milliseconds 1500
        Tl-PostCmd $id $CM_REFRESH; $null = Tl-Settle $id 3; Start-Sleep -Milliseconds 1200; $null = Tl-Settle $id 2
        $d = Dump-W $id
        $v = @(Inv $d)
        Rec 'A2.F' (V ($v.Count -eq 0)) ("{0} rows after the refresh{1}" -f $d.Rows.Count, $(if ($v.Count) { '; ' + ($v -join '; ') } else { '' })) $sw.Elapsed.TotalSeconds
    }

    # ---- NEG: the oracles fail when they should ------------------------------------------------------------
    if ((& $want 'NEG') -and $script:LDump) {
        $d = $script:LDump
        $r = $d.Find('trail '); $keep = $r.Name
        # a folded name (the trailing space cut) and its rows: the oracle must report LIST
        $frows = @($d.Rows | Where-Object { $_.Name -ceq 'trail ' -or $_.Name.StartsWith('trail \', [StringComparison]::Ordinal) })
        foreach ($x in $frows) { $x.Name = 'trail' + $x.Name.Substring(6) }
        $v1 = @(Inv $d)
        foreach ($x in $frows) { $x.Name = 'trail ' + $x.Name.Substring(5) }
        $gone = $d.Rows[$d.Rows.Count - 1]; [void]$d.Rows.RemoveAt($d.Rows.Count - 1)
        $v2 = @(Inv $d)
        [void]$d.Rows.Add($gone)
        $idTwin = [T454]::SameFile(($Root + '\trail \m.txt'), ($Root + '\trail\m.txt'))
        $idNfd = [T454]::SameFile(($Root + '\caf' + (U32 0xE9) + '\m.txt'), ($Root + '\cafe' + (U32 0x301) + '\m.txt'))
        $ok = $v1.Count -gt 0 -and $v2.Count -gt 0 -and $idTwin -eq 0 -and $idNfd -eq 0
        Rec 'A2.NEG' (V $ok) ("folded name: {0} violation(s) ({1}); one row removed: {2}; identity of the twins trail / 'trail ': {3}, NFC / NFD: {4} (0 = different)" -f $v1.Count, (Tail ($v1 -join '; ') 80), $v2.Count, $idTwin, $idNfd)
    }

    End-Row 'A2' $id (Fatal-Win $id) $before
}
catch { [void]$Results.Add([pscustomobject]@{ Case = 'ERROR'; Verdict = 'FAIL'; Sec = -1 }); Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { try { if ($p -is [int] -and $p -gt 0 -and (Test-Alive $p)) { Stop-Process -Id $p -Force } } catch { } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { Remove-Corpus } catch { Out ('corpus: cannot remove: ' + $_.Exception.Message) }
    $all = @($Results) + @($script:Rows | Where-Object { $_.Step -eq 'END' })
    $pass = @($all | Where-Object { $_.Verdict -eq 'PASS' }).Count; $fail = @($all | Where-Object { $_.Verdict -ne 'PASS' }).Count
    Out ("SUMMARY: G4 A2 {0} PASS, {1} not PASS, {2:N1} min; registry restored+identical: {3}; corpus removed: {4}" -f $pass, $fail, $swAll.Elapsed.TotalMinutes, $restored, -not [IO.Directory]::Exists($LP + $Base))
    [IO.File]::WriteAllLines((Join-Path $OutDir 'out_g4names.txt'), [string[]]$script:Lines, (New-Object Text.UTF8Encoding($false)))
}
