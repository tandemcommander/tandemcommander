<#
.SYNOPSIS
    Generator (a verifikator) testovacich dat pro Unicode a dlouhe cesty – srovnani forku Open Salamanderu.

.DESCRIPTION
    Vytvori pod zadanym korenem strukturu souboru a adresaru vyhradne pres Win32 W API s prefixem \\?\
    (CreateDirectoryW / CreateFileW pres P/Invoke), takze jde vytvorit i jmena, ktera .NET/Explorer
    normalizuje (koncova tecka/mezera, CON, NUL ...) a cesty az ~32 000 znaku.

    Kazdy soubor ma rozpoznatelny obsah (ID, kategorie, relativni cesta, delka cesty, unikatni MARKER)
    a do <Root>\_manifest.csv (UTF-8 s BOM) se zapise ID, kategorie, typ, relativni cesta, delka cesty
    v UTF-16 jednotkach i v UTF-8 bajtech, delka posledni komponenty, velikost a SHA256.

    Rezimy:
      (vychozi)  vytvoreni dat            .\make_testdata.ps1 -Root C:\T
      -Verify    overeni stromu proti manifestu (napr. po kopirovani do jineho korene)
                 .\make_testdata.ps1 -Verify -Root D:\T -Manifest C:\T\_manifest.csv [-Only u,n] [-ReportCsv out.csv]
                 Hlasi OK / MISSING / TYPE_MISMATCH / SIZE_MISMATCH / HASH_MISMATCH / ERROR a polozky EXTRA
                 (v cili existuji, v manifestu nejsou – typicky poskozena jmena s '?' nebo best-fit nahradou).
      -Clean     smazani stromu (jen pokud koren obsahuje _info.txt vytvoreny timto skriptem)
                 .\make_testdata.ps1 -Clean -Root C:\T

    DULEZITE: delky cest v manifestu (PathLen) plati pro koren, pod kterym byla data vytvorena.
    Pro srovnatelne vysledky pouzivejte vzdy stejne dlouhy koren (doporuceno C:\T – 4 znaky).
    Pri kopirovani do jineho korene se delky posunou o rozdil delek korenu.

    Kategorie (podadresare korene):
      u\    Unicode jmena (cestina, azbuka, rectina, CJK, korejstina, hebrejstina, arabstina, RTL mix,
            emoji/surrogate pary, matematicka fraktura, vlajka+ZWJ sekvence, znaky mimo cp1250 i cp1252, ZWSP)
      w\    "best-fit"/WorstFit znaky (fullwidth \ / : " ? *, division slash, ligatura) + kolizni pary
            (kolize_e.txt vs kolize_<e s hackem>.txt; kolize_a.txt vs kolize_<fullwidth a>.txt) s ruznym obsahem
      n\    NFC vs NFD – dve ruzna jmena, ktera vypadaji stejne (cafe s carkou), ruzny obsah
      s\    specialni jmena: koncova tecka/mezera, uvodni mezera, CON/NUL/AUX/COM1/LPT1, znaky % & ^ ! ' $ ...
      c\    komponenta presne 255 UTF-16 jednotek (ASCII, CJK, emoji = surrogate pary az do konce)
      b\    cesta kratka v UTF-16 (<260), ale > 260 bajtu v UTF-8 (past pro UTF-8 char[MAX_PATH] buffery)
      lf\   jediny adresar, dlouhe jmeno souboru -> plna cesta 250/259/260/261/262
      ld\   ADRESAR s plnou delkou 240/247/248/249/250/259/260/261/300/1000 (+ kratky soubor x.txt uvnitr)
      lp\   SOUBOR s plnou delkou 259/260/261/300/1000/32000 (komponenty po 100 znacich)
      lu\   dlouhe cesty z Unicode komponent (cestina + CJK), soubor 261 a 300 znaku
      dp\   hluboke zanoreni (150 urovni po 2 znacich)
      t\    textove soubory v ruznych kodovanich pro hledani obsahu a viewer (UTF-8 +-BOM, UTF-16LE/BE,
            cp1250, cp1251, cp932) + velky binarni soubor s Unicode jmenem
      z\    ZIP archivy: unicode.zip (UTF-8 jmena), longpath.zip (polozky s cestou > 260), legacy_cp852.zip
            (jmena v OEM 852 bez UTF-8 priznaku); ke kazdemu *.manifest.csv pro overeni po rozbaleni

    Kompatibilita: Windows PowerShell 5.1 i PowerShell 7. Soubor je ulozen jako UTF-8 s BOM, ale vsechny
    testovaci retezce jsou zapsany ASCII escape sekvencemi (\uXXXX), aby je zadny editor nenormalizoval.

.PARAMETER Root
    Koren testovacich dat (absolutni cesta, ne koren disku). Doporuceno kratke, napr. C:\T.
.PARAMETER Force
    Pokud koren existuje a byl vytvoren timto skriptem, nejdriv ho smaze.
.PARAMETER SkipHuge
    Nevytvaret cestu ~32 000 znaku.
.PARAMETER BigFileMB
    Velikost velkeho binarniho souboru v t\ (0 = nevytvaret). Vychozi 4.
.PARAMETER NoZip
    Nevytvaret ZIP archivy.
.PARAMETER Verify
    Rezim overeni. Vyzaduje -Manifest (vychozi <Root>\_manifest.csv).
.PARAMETER Only
    Pri -Verify overovat jen polozky, jejichz RelPath zacina nekterou z hodnot (napr. 'u','lp\L300').
.PARAMETER ReportCsv
    Pri -Verify kam zapsat vysledek (vychozi .\verify_<cas>.csv v aktualnim adresari).
.PARAMETER Clean
    Smaze koren (vcetne cest > 260) – jen pokud obsahuje _info.txt s podpisem OSALTEST.
#>
[CmdletBinding(DefaultParameterSetName = 'Create')]
param(
    [Parameter(Mandatory = $true)][string]$Root,
    [Parameter(ParameterSetName = 'Create')][switch]$Force,
    [Parameter(ParameterSetName = 'Create')][switch]$SkipHuge,
    [Parameter(ParameterSetName = 'Create')][int]$BigFileMB = 4,
    [Parameter(ParameterSetName = 'Create')][switch]$NoZip,
    [Parameter(ParameterSetName = 'Verify', Mandatory = $true)][switch]$Verify,
    [Parameter(ParameterSetName = 'Verify')][string]$Manifest,
    [Parameter(ParameterSetName = 'Verify')][string[]]$Only,
    [Parameter(ParameterSetName = 'Verify')][string]$ReportCsv,
    [Parameter(ParameterSetName = 'Clean', Mandatory = $true)][switch]$Clean
)

Set-StrictMode -Version 2
$ErrorActionPreference = 'Stop'
$ScriptVersion = '1.0 (2026-12-20, A3)'

# ---------------------------------------------------------------------------------------------
# Win32 W API helper (C# 5 syntax kvuli Windows PowerShell 5.1)
# ---------------------------------------------------------------------------------------------
if (-not ('OsTest.LP' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using Microsoft.Win32.SafeHandles;

namespace OsTest {
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    public struct WIN32_FIND_DATAW {
        public uint dwFileAttributes;
        public uint ftCreationLow; public uint ftCreationHigh;
        public uint ftAccessLow; public uint ftAccessHigh;
        public uint ftWriteLow; public uint ftWriteHigh;
        public uint nFileSizeHigh; public uint nFileSizeLow;
        public uint dwReserved0; public uint dwReserved1;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string cFileName;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 14)] public string cAlternateFileName;
    }

    public class HashResult { public string Hash; public long Size; }

    public static class LP {
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        static extern bool CreateDirectoryW(string lpPathName, IntPtr lpSecurityAttributes);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        static extern SafeFileHandle CreateFileW(string lpFileName, uint dwDesiredAccess, uint dwShareMode,
            IntPtr lpSecurityAttributes, uint dwCreationDisposition, uint dwFlagsAndAttributes, IntPtr hTemplateFile);
        [DllImport("kernel32.dll", SetLastError = true)]
        static extern bool WriteFile(SafeFileHandle h, byte[] buf, uint n, out uint written, IntPtr ov);
        [DllImport("kernel32.dll", SetLastError = true)]
        static extern bool ReadFile(SafeFileHandle h, byte[] buf, uint n, out uint read, IntPtr ov);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        static extern uint GetFileAttributesW(string p);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        static extern bool SetFileAttributesW(string p, uint a);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        static extern bool DeleteFileW(string p);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        static extern bool RemoveDirectoryW(string p);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        static extern IntPtr FindFirstFileW(string lpFileName, out WIN32_FIND_DATAW data);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        static extern bool FindNextFileW(IntPtr h, out WIN32_FIND_DATAW data);
        [DllImport("kernel32.dll", SetLastError = true)]
        static extern bool FindClose(IntPtr h);
        [DllImport("kernel32.dll")] public static extern uint GetACP();
        [DllImport("kernel32.dll")] public static extern uint GetOEMCP();

        public static string Ext(string p) {
            if (p.StartsWith(@"\\?\")) return p;
            if (p.StartsWith(@"\\")) return @"\\?\UNC\" + p.Substring(2);
            return @"\\?\" + p;
        }
        static Win32Exception Err(string op, string p) {
            int e = Marshal.GetLastWin32Error();
            return new Win32Exception(e, op + " selhalo (Win32 " + e + "): " + p);
        }
        // -1 = neexistuje, 0 = soubor, 1 = adresar
        public static int Kind(string p) {
            uint a = GetFileAttributesW(Ext(p));
            if (a == 0xFFFFFFFF) return -1;
            return ((a & 0x10) != 0) ? 1 : 0;
        }
        public static void MkDir(string p) {
            if (!CreateDirectoryW(Ext(p), IntPtr.Zero)) {
                int e = Marshal.GetLastWin32Error();
                if (e == 183 && Kind(p) == 1) return;
                throw new Win32Exception(e, "CreateDirectoryW selhalo (Win32 " + e + "): " + p);
            }
        }
        public static void WriteAll(string p, byte[] data) {
            using (SafeFileHandle h = CreateFileW(Ext(p), 0x40000000, 0, IntPtr.Zero, 2 /*CREATE_ALWAYS*/, 0x80, IntPtr.Zero)) {
                if (h.IsInvalid) throw Err("CreateFileW(zapis)", p);
                uint w;
                if (data.Length > 0) {
                    if (!WriteFile(h, data, (uint)data.Length, out w, IntPtr.Zero)) throw Err("WriteFile", p);
                    if (w != (uint)data.Length) throw new Exception("WriteFile zapsal jen " + w + " B: " + p);
                }
            }
        }
        public static HashResult Sha256(string p) {
            using (SafeFileHandle h = CreateFileW(Ext(p), 0x80000000, 1 | 2, IntPtr.Zero, 3 /*OPEN_EXISTING*/, 0x80, IntPtr.Zero)) {
                if (h.IsInvalid) throw Err("CreateFileW(cteni)", p);
                using (SHA256 sha = SHA256.Create()) {
                    byte[] buf = new byte[65536];
                    uint n; long size = 0;
                    while (true) {
                        if (!ReadFile(h, buf, (uint)buf.Length, out n, IntPtr.Zero)) throw Err("ReadFile", p);
                        if (n == 0) break;
                        sha.TransformBlock(buf, 0, (int)n, null, 0);
                        size += n;
                    }
                    sha.TransformFinalBlock(new byte[0], 0, 0);
                    HashResult r = new HashResult();
                    r.Hash = Hex(sha.Hash); r.Size = size;
                    return r;
                }
            }
        }
        public static string Sha256Bytes(byte[] data) {
            using (SHA256 sha = SHA256.Create()) { return Hex(sha.ComputeHash(data)); }
        }
        static string Hex(byte[] b) {
            StringBuilder sb = new StringBuilder(b.Length * 2);
            foreach (byte x in b) sb.Append(x.ToString("X2"));
            return sb.ToString();
        }
        // Vraci polozky "D<TAB>rel" a "F<TAB>rel<TAB>velikost" (rekurzivne, do reparse pointu nevstupuje)
        public static List<string> List(string root) {
            List<string> res = new List<string>();
            Stack<string> st = new Stack<string>();
            st.Push("");
            while (st.Count > 0) {
                string rel = st.Pop();
                string dir = (rel.Length == 0) ? root : root + "\\" + rel;
                WIN32_FIND_DATAW fd;
                IntPtr h = FindFirstFileW(Ext(dir) + "\\*", out fd);
                if (h == new IntPtr(-1)) {
                    int e = Marshal.GetLastWin32Error();
                    res.Add("E\t" + rel + "\tFindFirstFileW Win32 " + e);
                    continue;
                }
                try {
                    do {
                        string n = fd.cFileName;
                        if (n == "." || n == "..") continue;
                        string r = (rel.Length == 0) ? n : rel + "\\" + n;
                        if ((fd.dwFileAttributes & 0x10) != 0) {
                            res.Add("D\t" + r);
                            if ((fd.dwFileAttributes & 0x400) == 0) st.Push(r);
                        } else {
                            long size = ((long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
                            res.Add("F\t" + r + "\t" + size);
                        }
                    } while (FindNextFileW(h, out fd));
                } finally { FindClose(h); }
            }
            return res;
        }
        public static void DeleteTree(string p) {
            WIN32_FIND_DATAW fd;
            IntPtr h = FindFirstFileW(Ext(p) + "\\*", out fd);
            if (h != new IntPtr(-1)) {
                try {
                    do {
                        string n = fd.cFileName;
                        if (n == "." || n == "..") continue;
                        string c = p + "\\" + n;
                        if ((fd.dwFileAttributes & 0x10) != 0) {
                            if ((fd.dwFileAttributes & 0x400) != 0) {
                                if (!RemoveDirectoryW(Ext(c))) throw Err("RemoveDirectoryW(reparse)", c);
                            } else DeleteTree(c);
                        } else {
                            SetFileAttributesW(Ext(c), 0x80);
                            if (!DeleteFileW(Ext(c))) throw Err("DeleteFileW", c);
                        }
                    } while (FindNextFileW(h, out fd));
                } finally { FindClose(h); }
            }
            SetFileAttributesW(Ext(p), 0x10);
            if (!RemoveDirectoryW(Ext(p))) throw Err("RemoveDirectoryW", p);
        }
    }
}
'@
}

function U([string]$s) { return [regex]::Unescape($s) }   # '\u0159' -> r s hackem; surrogate pary jako '\uD83D\uDE00'
function Rep([string]$s, [int]$n) { $sb = New-Object System.Text.StringBuilder; while ($sb.Length -lt $n) { [void]$sb.Append($s) }; return $sb.ToString().Substring(0, $n) }
function LeafHex([string]$leaf) {
    if ($leaf.Length -gt 64) { return '' }
    return (($leaf.ToCharArray() | ForEach-Object { '{0:X4}' -f [int]$_ }) -join ' ')
}

$RootFull = [System.IO.Path]::GetFullPath($Root).TrimEnd('\')
if ($RootFull -match '^[A-Za-z]:$' -or $RootFull -match '^\\\\[^\\]+\\[^\\]+$') { throw "Koren nesmi byt koren disku ani sdileni: $RootFull" }
$Utf8NoBom = New-Object System.Text.UTF8Encoding($false)
$Utf8Bom = New-Object System.Text.UTF8Encoding($true)
$Marker = 'OSALTEST-make_testdata'

function Test-OurRoot {
    $info = Join-Path $RootFull '_info.txt'
    if ([OsTest.LP]::Kind($info) -ne 0) { return $false }
    return ([System.IO.File]::ReadAllText($info) -match [regex]::Escape($Marker))
}

# ---------------------------------------------------------------------------------------------
# CLEAN
# ---------------------------------------------------------------------------------------------
if ($Clean) {
    if ([OsTest.LP]::Kind($RootFull) -eq -1) { Write-Host "Koren $RootFull neexistuje."; return }
    if (-not (Test-OurRoot)) { throw "Koren $RootFull neobsahuje _info.txt s podpisem $Marker – odmitam mazat." }
    [OsTest.LP]::DeleteTree($RootFull)
    Write-Host "Smazano: $RootFull"
    return
}

# ---------------------------------------------------------------------------------------------
# VERIFY
# ---------------------------------------------------------------------------------------------
if ($Verify) {
    if (-not $Manifest) { $Manifest = Join-Path $RootFull '_manifest.csv' }
    $rows = @(Import-Csv -LiteralPath $Manifest -Encoding UTF8)
    # pri volani pres -File prijde pole jako jeden retezec 'u,n' -> rozdelit
    if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
    if ($Only) {
        $rows = @($rows | Where-Object { $r = $_.RelPath; @($Only | Where-Object { $r -eq $_ -or $r.StartsWith($_.TrimEnd('\') + '\') }).Count -gt 0 })
    }
    $expected = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    $out = New-Object System.Collections.Generic.List[object]
    foreach ($r in $rows) {
        [void]$expected.Add($r.RelPath)
        $full = $RootFull + '\' + $r.RelPath
        $status = 'OK'; $detail = ''
        try {
            $k = [OsTest.LP]::Kind($full)
            if ($k -eq -1) { $status = 'MISSING' }
            elseif ($r.Kind -eq 'Dir' -and $k -ne 1) { $status = 'TYPE_MISMATCH'; $detail = 'ocekavan adresar' }
            elseif ($r.Kind -eq 'File' -and $k -ne 0) { $status = 'TYPE_MISMATCH'; $detail = 'ocekavan soubor' }
            elseif ($r.Kind -eq 'File') {
                $h = [OsTest.LP]::Sha256($full)
                if ([string]$h.Size -ne $r.Size) { $status = 'SIZE_MISMATCH'; $detail = "velikost $($h.Size) vs $($r.Size)" }
                elseif ($h.Hash -ne $r.SHA256) { $status = 'HASH_MISMATCH'; $detail = $h.Hash }
            }
        } catch { $status = 'ERROR'; $detail = $_.Exception.Message }
        $out.Add([pscustomobject]@{ Status = $status; Id = $r.Id; Category = $r.Category; Kind = $r.Kind; RelPath = $r.RelPath; PathLen = $r.PathLen; Detail = $detail; LeafHex = '' })
    }
    # EXTRA – polozky v cili, ktere v manifestu nejsou (poskozena jmena)
    $scanRoots = @('')
    if ($Only) { $scanRoots = @($Only | ForEach-Object { $_.TrimEnd('\') }) }
    $ignore = @('_manifest.csv', '_info.txt')
    foreach ($sr in $scanRoots) {
        $base = if ($sr) { $RootFull + '\' + $sr } else { $RootFull }
        if ([OsTest.LP]::Kind($base) -ne 1) { continue }
        foreach ($line in [OsTest.LP]::List($base)) {
            $p = $line.Split("`t")
            $rel = if ($sr) { $sr + '\' + $p[1] } else { $p[1] }
            if ($p[0] -eq 'E') { $out.Add([pscustomobject]@{ Status = 'ENUM_ERROR'; Id = ''; Category = ''; Kind = ''; RelPath = $rel; PathLen = ($RootFull.Length + 1 + $rel.Length); Detail = $p[2]; LeafHex = '' }); continue }
            if ($ignore -contains $rel) { continue }
            if (-not $expected.Contains($rel)) {
                $leaf = Split-Path $rel -Leaf
                $out.Add([pscustomobject]@{ Status = 'EXTRA'; Id = ''; Category = ''; Kind = $(if ($p[0] -eq 'D') { 'Dir' } else { 'File' }); RelPath = $rel; PathLen = ($RootFull.Length + 1 + $rel.Length); Detail = 'neni v manifestu (poskozene/nahrazene jmeno?)'; LeafHex = (LeafHex $leaf) })
            }
        }
    }
    if (-not $ReportCsv) { $ReportCsv = Join-Path (Get-Location).Path ('verify_' + (Get-Date -Format 'yyyyMMdd_HHmmss') + '.csv') }
    if ($out.Count -eq 0) { Write-Warning 'Zadna polozka k overeni (zkontrolujte -Only / -Manifest).'; return }
    $csv = [string[]]($out | ConvertTo-Csv -NoTypeInformation)
    [System.IO.File]::WriteAllText($ReportCsv, (($csv -join "`r`n") + "`r`n"), $Utf8Bom)
    $out | Group-Object Status | Sort-Object Name | ForEach-Object { Write-Host ('{0,-15} {1,6}' -f $_.Name, $_.Count) }
    Write-Host "Report: $ReportCsv"
    return
}

# ---------------------------------------------------------------------------------------------
# CREATE
# ---------------------------------------------------------------------------------------------
if ([OsTest.LP]::Kind($RootFull) -ne -1) {
    $nonEmpty = @([OsTest.LP]::List($RootFull)).Count -gt 0
    if ($nonEmpty) {
        if ($Force -and (Test-OurRoot)) { [OsTest.LP]::DeleteTree($RootFull) }
        else { throw "Koren $RootFull existuje a neni prazdny (pouzijte -Force, pokud ho vytvoril tento skript)." }
    }
}
[OsTest.LP]::MkDir($RootFull)
# podpis hned na zacatku (aby slo -Clean i po preruseni)
[System.IO.File]::WriteAllText((Join-Path $RootFull '_info.txt'), "$Marker`r`n(probiha generovani)`r`n", $Utf8Bom)

$script:Entries = New-Object System.Collections.Generic.List[object]
$script:Known = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
$script:Seq = 0

function Add-Entry($rel, $kind, $cat, $note, $size, $sha) {
    $script:Seq++
    $full = $RootFull + '\' + $rel
    $leaf = $rel.Substring($rel.LastIndexOf('\') + 1)
    $script:Entries.Add([pscustomobject]@{
            Id        = ('E{0:D4}' -f $script:Seq)
            Category  = $cat
            Kind      = $kind
            RelPath   = $rel
            PathLen   = $full.Length
            Utf8Bytes = $Utf8NoBom.GetByteCount($full)
            LeafLen   = $leaf.Length
            Size      = $size
            SHA256    = $sha
            Note      = $note
            LeafHex   = (LeafHex $leaf)
        })
    return ('E{0:D4}' -f $script:Seq)
}

function Add-Dir([string]$rel, [string]$cat, [string]$note = '') {
    if ($script:Known.Contains($rel)) { return }
    $parent = if ($rel.Contains('\')) { $rel.Substring(0, $rel.LastIndexOf('\')) } else { '' }
    if ($parent -and -not $script:Known.Contains($parent)) { Add-Dir $parent $cat '' }
    [OsTest.LP]::MkDir($RootFull + '\' + $rel)
    [void]$script:Known.Add($rel)
    [void](Add-Entry $rel 'Dir' $cat $note '' '')
}

function New-Content([string]$id, [string]$cat, [string]$rel, [int]$len) {
    $s = "OSALTEST v1`r`nid=$id`r`ncategory=$cat`r`nrelpath=$rel`r`npathlen=$len`r`n" +
    "marker=MARKER-$id-" + (U '\u017dLU\u0164OU\u010cK\u00dd-\u65e5\u672c\u8a9e-\uD83D\uDE00') + "`r`nNEEDLE_ASCII_42`r`n"
    return $Utf8NoBom.GetBytes($s)
}

function Add-File([string]$rel, [string]$cat, [string]$note = '', [byte[]]$bytes = $null) {
    $parent = if ($rel.Contains('\')) { $rel.Substring(0, $rel.LastIndexOf('\')) } else { '' }
    if ($parent -and -not $script:Known.Contains($parent)) { Add-Dir $parent $cat '' }
    $full = $RootFull + '\' + $rel
    if ($null -eq $bytes) { $bytes = New-Content ('E{0:D4}' -f ($script:Seq + 1)) $cat $rel $full.Length }
    [OsTest.LP]::WriteAll($full, $bytes)
    [void]$script:Known.Add($rel)
    [void](Add-Entry $rel 'File' $cat $note $bytes.Length ([OsTest.LP]::Sha256Bytes($bytes)))
}

# Vytvori retez adresaru pod $baseRel tak, aby plna cesta posledniho adresare mela presne $target znaku.
# Vraci relativni cestu posledniho adresare. $filler = retezec, z nehoz se skladaji jmena komponent.
function Add-Chain([string]$baseRel, [int]$target, [string]$cat, [string]$filler = 'abcdefghij', [int]$compLen = 100) {
    Add-Dir $baseRel $cat ''
    $rel = $baseRel
    $i = 0
    while ($true) {
        $cur = $RootFull.Length + 1 + $rel.Length
        if ($cur -eq $target) { break }
        if ($cur -gt $target) { throw "Add-Chain: nelze dosahnout delky $target (aktualne $cur) – koren je prilis dlouhy" }
        $rem = $target - $cur - 1
        if ($rem -lt 1) { throw "Add-Chain: zbyva $rem znaku – nelze" }
        $c = [Math]::Min($rem, $compLen)
        if (($rem - $c) -eq 1) { $c-- }
        $i++
        $prefix = 'D{0:D3}_' -f $i
        if ($c -le $prefix.Length) { $name = Rep 'x' $c } else { $name = $prefix + (Rep $filler ($c - $prefix.Length)) }
        $rel = $rel + '\' + $name
        Add-Dir $rel $cat ''
    }
    return $rel
}

function Add-LongFile([string]$baseRel, [int]$target, [string]$cat, [string]$note, [string]$filler = 'abcdefghij', [int]$leafLen = 50) {
    $minDir = $RootFull.Length + 1 + $baseRel.Length
    $dirTarget = $target - 1 - $leafLen
    if ($dirTarget -lt $minDir) { $dirTarget = $minDir; $leafLen = $target - 1 - $dirTarget }
    if ($leafLen -lt 8 -or $leafLen -gt 255) { Write-Warning "Preskakuji $note (leaf $leafLen)"; return }
    $dirRel = Add-Chain $baseRel $dirTarget $cat $filler
    $prefix = "F$target" + '_'
    $leaf = $prefix + (Rep $filler ($leafLen - $prefix.Length - 4)) + '.txt'
    Add-File ($dirRel + '\' + $leaf) $cat $note
}

Write-Host "Generuji testovaci data pod $RootFull ..."

# ---------------- u\  Unicode jmena ----------------
$uNames = @(
    @('cs', 'P\u0159\u00edli\u0161 \u017elu\u0165ou\u010dk\u00fd k\u016f\u0148 \u00fap\u011bl \u010f\u00e1belsk\u00e9 \u00f3dy', 'cestina (v cp1250 ano, v cp1252 ne: r/u/e/d/t/n s hackem)'),
    @('ru', '\u0421\u044a\u0435\u0448\u044c \u0436\u0435 \u0435\u0449\u0451', 'azbuka (mimo cp1250/1252)'),
    @('el', '\u039e\u03b5\u03c3\u03ba\u03b5\u03c0\u03ac\u03b6\u03c9', 'rectina'),
    @('ja', '\u65e5\u672c\u8a9e\u30d5\u30a9\u30eb\u30c0', 'japonstina CJK'),
    @('zh', '\u4e2d\u6587\u6587\u4ef6\u5939', 'cinstina'),
    @('ko', '\ud55c\uad6d\uc5b4 \ud3f4\ub354', 'korejstina'),
    @('he', '\u05e9\u05dc\u05d5\u05dd \u05e2\u05d5\u05dc\u05dd', 'hebrejstina RTL'),
    @('ar', '\u0645\u0631\u062d\u0628\u0627 \u0628\u0627\u0644\u0639\u0627\u0644\u0645', 'arabstina RTL'),
    @('rtlmix', 'abc_\u05e9\u05dc\u05d5\u05dd_123', 'RTL smichane s LTR a cisly'),
    @('emoji', '\uD83D\uDCC1\uD83D\uDE00', 'emoji – surrogate pary (mimo BMP)'),
    @('fraktur', '\uD835\uDD18\uD835\uDD2B\uD835\uDD26\uD835\uDD20\uD835\uDD2C\uD835\uDD21\uD835\uDD22', 'matematicka fraktura U+1D5xx (surrogate pary)'),
    @('zwj', '\uD83C\uDDE8\uD83C\uDDFF_\uD83D\uDC68\u200D\uD83D\uDC69\u200D\uD83D\uDC67', 'vlajka CZ + ZWJ rodina'),
    @('notacp', 'mimoACP_\u03a9\u0416\u01c5\u0131\u0175\u20bf', 'znaky mimo cp1250 i cp1252'),
    @('mix', 'Mix_\u017e\u0444\u03c9\u65e5\uD83D\uDE00', 'smes pisem'),
    @('zwsp', 'zw\u200Bspace', 'neviditelna mezera ZWSP'),
    @('nbsp', 'nbsp\u00A0name', 'NBSP (v cp1252 je)')
)
foreach ($n in $uNames) {
    $name = U $n[1]
    Add-File ("u\$name.txt") 'unicode' $n[2]
    Add-Dir ("u\$name") 'unicode' $n[2]
    Add-File ("u\$name\obsah.txt") 'unicode' "soubor v adresari $($n[0])"
}

# ---------------- w\  best-fit / WorstFit ----------------
$wNames = @(
    @('bf_fw_backslash_a\uFF3Cb.txt', 'fullwidth reverse solidus -> best-fit "\"'),
    @('bf_fw_slash_a\uFF0Fb.txt', 'fullwidth solidus -> "/"'),
    @('bf_divslash_a\u2215b.txt', 'division slash -> "/"'),
    @('bf_fw_colon_a\uFF1Ab.txt', 'fullwidth colon -> ":" (ADS!)'),
    @('bf_fw_quote_a\uFF02b.txt', 'fullwidth quotation mark -> """ (injekce argumentu)'),
    @('bf_fw_question_a\uFF1Fb.txt', 'fullwidth ? -> "?" (wildcard)'),
    @('bf_fw_star_a\uFF0Ab.txt', 'fullwidth * -> "*" (wildcard)'),
    @('bf_fw_dots_a\uFF0E\uFF0E.txt', 'fullwidth full stop'),
    @('bf_lig_\uFB01le.txt', 'ligatura fi -> "fi"'),
    @('bf_yen_\u00A5.txt', 'yen (v cp932 = "\")')
)
foreach ($n in $wNames) { Add-File ('w\' + (U $n[0])) 'bestfit' $n[1] }
# kolizni pary: ANSI aplikace s best-fit prevodem otevre JINY soubor (obsah se lisi -> hash)
Add-File 'w\kolize_e.txt' 'bestfit' 'kolizni par – ASCII e'
Add-File ('w\' + (U 'kolize_\u011b.txt')) 'bestfit' 'kolizni par – e s hackem (cp1252 best-fit -> e)'
Add-File 'w\kolize_a.txt' 'bestfit' 'kolizni par – ASCII a'
Add-File ('w\' + (U 'kolize_\uFF41.txt')) 'bestfit' 'kolizni par – fullwidth a (best-fit -> a)'
Add-File 'w\kolize_z.txt' 'bestfit' 'kolizni par – ASCII z'
Add-File ('w\' + (U 'kolize_\u017e.txt')) 'bestfit' 'kolizni par – z s hackem (v cp1252 0x9E, v cp1250 0x9E – bezztratove)'

# ---------------- n\  NFC vs NFD ----------------
Add-File ('n\' + (U 'caf\u00e9.txt')) 'norm' 'NFC (U+00E9)'
Add-File ('n\' + (U 'cafe\u0301.txt')) 'norm' 'NFD (e + U+0301) – vypada stejne jako NFC, jiny soubor'
Add-Dir ('n\' + (U '\u017elu\u0165ou\u010dk\u00fd')) 'norm' 'adresar NFC'
Add-File ('n\' + (U '\u017elu\u0165ou\u010dk\u00fd') + '\nfc.txt') 'norm' ''
Add-Dir ('n\' + (U 'z\u030clut\u030cou\u030cc\u030cky\u0301')) 'norm' 'adresar NFD – vypada stejne'
Add-File ('n\' + (U 'z\u030clut\u030cou\u030cc\u030cky\u0301') + '\nfd.txt') 'norm' ''
Add-File ('n\' + (U 'nfd_only_e\u0301\u0308.txt')) 'norm' 'kombinace bez predkomponovane formy'

# ---------------- s\  specialni jmena ----------------
$sFiles = @(
    @('tecka.', 'koncova tecka (Win32 bez \\?\ ji orizne)'),
    @('mezera ', 'koncova mezera'),
    @(' uvodni_mezera.txt', 'uvodni mezera'),
    @('CON', 'rezervovane jmeno'),
    @('NUL.txt', 'rezervovane jmeno s priponou'),
    @('aux', 'rezervovane jmeno (mala pismena)'),
    @('COM1.log', 'rezervovane jmeno'),
    @('100% & ^ ; , ! '' $ (x) [y] {z} #.txt', 'znaky vyznamne pro cmd.exe / ShellExecute'),
    @('-pomlcka.txt', 'zacina pomlckou (vypada jako prepinac)'),
    @('.zacina_teckou', 'zacina teckou'),
    @('x..y.txt', 'dve tecky uvnitr'),
    @('abc~1.txt', 'vypada jako 8.3 alias'),
    @('velmi.dlouha.pripona.abcdefghijklmnopqrstuvwxyz', 'dlouha pripona'),
    @('dve  mezery  uvnitr.txt', 'zdvojene mezery')
)
foreach ($n in $sFiles) { Add-File ('s\' + $n[0]) 'special' $n[1] }
Add-Dir 's\adresar.' 'special' 'adresar s koncovou teckou'
Add-File 's\adresar.\uvnitr.txt' 'special' ''
Add-Dir 's\adresar_mezera ' 'special' 'adresar s koncovou mezerou'
Add-File 's\adresar_mezera \uvnitr.txt' 'special' ''
Add-Dir 's\LPT1' 'special' 'adresar s rezervovanym jmenem'
Add-File 's\LPT1\uvnitr.txt' 'special' ''

# ---------------- c\  komponenta 255 ----------------
Add-File ('c\' + 'c255_' + (Rep 'abcdefghij' (255 - 5 - 4)) + '.txt') 'comp255' 'jmeno souboru 255 ASCII'
Add-Dir ('c\' + 'd255_' + (Rep 'abcdefghij' 250)) 'comp255' 'jmeno adresare 255 ASCII'
Add-File ('c\' + 'd255_' + (Rep 'abcdefghij' 250) + '\x.txt') 'comp255' ''
Add-File ('c\' + (Rep (U '\u65e5\u672c\u8a9e') 251) + '.txt') 'comp255' 'jmeno 255 UTF-16 jednotek, CJK (765 B v UTF-8)'
Add-File ('c\' + 'e' + (Rep (U '\uD83D\uDE00') 250) + '.txt') 'comp255' 'jmeno 255 UTF-16 jednotek, 125 emoji (surrogate pary)'
Add-File ('c\' + (Rep (U 'P\u0159\u00edli\u0161\u017elu\u0165ou\u010dk\u00fd') 251) + '.txt') 'comp255' 'jmeno 255 jednotek, cestina'

# ---------------- b\  kratke v UTF-16, dlouhe v UTF-8 ----------------
Add-File ('b\' + (Rep (U '\u65e5\u672c\u8a9e') 120) + '.txt') 'utf8len' 'jmeno 124 znaku, >360 B v UTF-8'
$cz80 = Rep (U '\u017elu\u0165ou\u010dk\u00fd_k\u016f\u0148_') 80
$ja80 = Rep (U '\u65e5\u672c\u8a9e\u30d5\u30a9\u30eb\u30c0') 80
Add-File ("b\$cz80\$ja80.txt") 'utf8len' 'cesta ~170 znaku, ~500 B v UTF-8'

# ---------------- lf\  dlouhe jmeno souboru v kratkem adresari ----------------
Add-Dir 'lf' 'longfile' ''
foreach ($L in @(250, 259, 260, 261, 262)) {
    $leafLen = $L - ($RootFull.Length + 4)   # "\lf\"
    if ($leafLen -gt 255 -or $leafLen -lt 10) { Write-Warning "lf: delku $L nelze s timto korenem vytvorit"; continue }
    $p = "F$L" + '_'
    Add-File ('lf\' + $p + (Rep 'abcdefghij' ($leafLen - $p.Length - 4)) + '.txt') 'longfile' "plna cesta souboru $L znaku, adresar kratky"
}

# ---------------- ld\  adresar s plnou delkou L ----------------
foreach ($L in @(240, 247, 248, 249, 250, 259, 260, 261, 300, 1000)) {
    $d = Add-Chain "ld\L$L" $L 'longdir'
    $script:Entries[$script:Entries.Count - 1].Note = "ADRESAR s plnou cestou $L znaku"
    Add-File "$d\x.txt" 'longdir' ("soubor v adresari delky $L (cesta " + ($L + 6) + ')')
}

# ---------------- lp\  soubor s plnou delkou L ----------------
$lpLens = @(259, 260, 261, 300, 1000)
if (-not $SkipHuge) { $lpLens += 32000 }
foreach ($L in $lpLens) { Add-LongFile "lp\L$L" $L 'longpath' "SOUBOR s plnou cestou $L znaku" }

# ---------------- lu\  dlouhe Unicode cesty ----------------
$uf = U 'P\u0159\u00edli\u0161_\u017elu\u0165ou\u010dk\u00fd_k\u016f\u0148_\u65e5\u672c\u8a9e_'
foreach ($L in @(259, 261, 300)) { Add-LongFile "lu\L$L" $L 'longunicode' "Unicode SOUBOR s plnou cestou $L znaku" $uf 40 }

# ---------------- dp\  hluboke zanoreni ----------------
$rel = 'dp'
for ($i = 1; $i -le 150; $i++) { $rel += '\' + ('{0:D2}' -f ($i % 100)) }
Add-Dir $rel 'deep' '150 urovni'
Add-File "$rel\hluboko.txt" 'deep' '150 urovni zanoreni'

# ---------------- t\  obsah pro hledani a viewer ----------------
$lines = @(
    'NEEDLE_ASCII_42',
    (U 'P\u0159\u00edli\u0161 \u017elu\u0165ou\u010dk\u00fd k\u016f\u0148 \u00fap\u011bl \u010f\u00e1belsk\u00e9 \u00f3dy'),
    (U '\u0421\u044a\u0435\u0448\u044c \u0436\u0435 \u0435\u0449\u0451 \u044d\u0442\u0438\u0445 \u043c\u044f\u0433\u043a\u0438\u0445 \u0444\u0440\u0430\u043d\u0446\u0443\u0437\u0441\u043a\u0438\u0445 \u0431\u0443\u043b\u043e\u043a'),
    (U '\u65e5\u672c\u8a9e\u30c6\u30ad\u30b9\u30c8\u691c\u7d22'),
    (U 'emoji \uD83D\uDE00 \uD835\uDD18\uD835\uDD2B\uD835\uDD26\uD835\uDD20\uD835\uDD2C\uD835\uDD21\uD835\uDD22'),
    (U '\u05e9\u05dc\u05d5\u05dd \u05e2\u05d5\u05dc\u05dd')
)
$txtAll = ($lines -join "`r`n") + "`r`n"
$txtCz = $lines[0] + "`r`n" + $lines[1] + "`r`n"
$txtRu = $lines[0] + "`r`n" + $lines[2] + "`r`n"
$txtJa = $lines[0] + "`r`n" + $lines[3] + "`r`n"
Add-File 't\utf8_bom.txt' 'content' 'UTF-8 s BOM, vsechny jazyky' ($Utf8Bom.GetPreamble() + $Utf8NoBom.GetBytes($txtAll))
Add-File 't\utf8_nobom.txt' 'content' 'UTF-8 bez BOM' ($Utf8NoBom.GetBytes($txtAll))
Add-File 't\utf16le.txt' 'content' 'UTF-16LE s BOM' ([byte[]](0xFF, 0xFE) + [System.Text.Encoding]::Unicode.GetBytes($txtAll))
Add-File 't\utf16be.txt' 'content' 'UTF-16BE s BOM' ([byte[]](0xFE, 0xFF) + [System.Text.Encoding]::BigEndianUnicode.GetBytes($txtAll))
foreach ($cp in @(@(1250, $txtCz, 'cestina'), @(1251, $txtRu, 'rustina'), @(932, $txtJa, 'japonstina Shift-JIS'))) {
    try { $enc = [System.Text.Encoding]::GetEncoding([int]$cp[0]) } catch { Write-Warning "Kodovani $($cp[0]) neni k dispozici"; continue }
    Add-File ("t\cp$($cp[0]).txt") 'content' "kodovani cp$($cp[0]) – $($cp[2])" ($enc.GetBytes($cp[1]))
}
Add-File ('t\' + (U 'hled\u00e1n\u00ed_\u65e5\u672c\u8a9e_\uD83D\uDE00.txt')) 'content' 'Unicode jmeno, obsahuje NEEDLE_ASCII_42' ($Utf8NoBom.GetBytes("NEEDLE_UNICODE_NAME`r`nNEEDLE_ASCII_42`r`n"))
if ($BigFileMB -gt 0) {
    $big = New-Object byte[] ($BigFileMB * 1MB)
    (New-Object System.Random 42).NextBytes($big)
    Add-File ('t\' + (U 'velk\u00fd_\u65e5\u672c\u8a9e_\uD83D\uDE00.bin')) 'content' "binarni $BigFileMB MB (pseudonahodny, seed 42)" $big
}

# ---------------- z\  ZIP archivy ----------------
function Write-ZipAndManifest([string]$zipRel, [object[]]$members, [System.Text.Encoding]$enc, [string]$note) {
    Add-Dir 'z' 'zip' ''
    $ms = New-Object System.IO.MemoryStream
    if ($enc) { $za = New-Object System.IO.Compression.ZipArchive($ms, [System.IO.Compression.ZipArchiveMode]::Create, $true, $enc) }
    else { $za = New-Object System.IO.Compression.ZipArchive($ms, [System.IO.Compression.ZipArchiveMode]::Create, $true) }
    $mrows = New-Object System.Collections.Generic.List[object]
    $k = 0
    foreach ($m in $members) {
        $k++
        $entryName = $m[0]
        $data = $Utf8NoBom.GetBytes("OSALTEST zip-member $zipRel #$k`r`nentry=$entryName`r`nNEEDLE_ASCII_42`r`n")
        $e = $za.CreateEntry($entryName, [System.IO.Compression.CompressionLevel]::Optimal)
        $s = $e.Open(); $s.Write($data, 0, $data.Length); $s.Dispose()
        $mrows.Add([pscustomobject]@{ Id = ('Z{0:D4}' -f $k); Category = 'zipmember'; Kind = 'File'; RelPath = ($entryName -replace '/', '\'); PathLen = $entryName.Length; Utf8Bytes = $Utf8NoBom.GetByteCount($entryName); LeafLen = ($entryName.Split('/')[-1]).Length; Size = $data.Length; SHA256 = [OsTest.LP]::Sha256Bytes($data); Note = $m[1]; LeafHex = (LeafHex ($entryName.Split('/')[-1])) })
        # adresare pro -Verify po rozbaleni
        $parts = $entryName.Split('/'); $acc = ''
        for ($j = 0; $j -lt $parts.Length - 1; $j++) {
            $acc = if ($acc) { $acc + '\' + $parts[$j] } else { $parts[$j] }
            if (-not ($mrows | Where-Object { $_.RelPath -eq $acc })) {
                $mrows.Add([pscustomobject]@{ Id = ('ZD{0:D3}' -f $mrows.Count); Category = 'zipmember'; Kind = 'Dir'; RelPath = $acc; PathLen = $acc.Length; Utf8Bytes = $Utf8NoBom.GetByteCount($acc); LeafLen = $parts[$j].Length; Size = ''; SHA256 = ''; Note = ''; LeafHex = '' })
            }
        }
    }
    $za.Dispose()
    Add-File $zipRel 'zip' $note ($ms.ToArray())
    $mcsv = [string[]]($mrows | ConvertTo-Csv -NoTypeInformation)
    $mbytes = $Utf8Bom.GetBytes((($mcsv -join "`r`n") + "`r`n"))
    Add-File ($zipRel + '.manifest.csv') 'zip' "manifest obsahu $zipRel (pro -Verify po rozbaleni; PathLen = delka relativni cesty)" $mbytes
}
if (-not $NoZip) {
    try {
        Add-Type -AssemblyName System.IO.Compression
        $zm = New-Object System.Collections.Generic.List[object]
        foreach ($n in $uNames) { $zm.Add(@(('unicode/' + (U $n[1]) + '.txt'), $n[2])) }
        $zm.Add(@(('unicode/' + (U 'P\u0159\u00edli\u0161 \u017elu\u0165ou\u010dk\u00fd') + '/' + (U '\u65e5\u672c\u8a9e') + '/vnoreny.txt'), 'vnoreny Unicode adresar'))
        $zm.Add(@(('unicode/' + (U 'caf\u00e9.txt')), 'NFC'))
        $zm.Add(@(('unicode/' + (U 'cafe\u0301.txt')), 'NFD'))
        Write-ZipAndManifest 'z\unicode.zip' $zm.ToArray() $null 'ZIP s UTF-8 jmeny (priznak bit 11)'

        $lz = New-Object System.Collections.Generic.List[object]
        $seg = Rep 'abcdefghij' 95
        $lz.Add(@(("long/$seg/$seg/$seg/" + 'f300.txt'), 'polozka s relativni cestou ~300 znaku'))
        $lz.Add(@(("long/$seg/$seg/$seg/$seg/$seg/$seg/" + 'f600.txt'), 'polozka s relativni cestou ~600 znaku'))
        $lz.Add(@(('long/' + (Rep (U '\u65e5\u672c\u8a9e') 90) + '/' + (Rep (U '\u017elu\u0165ou\u010dk\u00fd') 90) + '/' + (Rep (U '\u65e5\u672c\u8a9e') 90) + '.txt'), 'Unicode polozka ~280 znaku'))
        Write-ZipAndManifest 'z\longpath.zip' $lz.ToArray() $null 'ZIP s cestami > 260 znaku'

        try {
            $enc852 = [System.Text.Encoding]::GetEncoding(852)
            $cz = New-Object System.Collections.Generic.List[object]
            $cz.Add(@(('legacy/' + (U '\u017elu\u0165ou\u010dk\u00fd k\u016f\u0148.txt')), 'jmeno v CP852 bez UTF-8 priznaku'))
            $cz.Add(@(('legacy/' + (U '\u010d\u0159\u0161\u011b\u00fd\u00e1\u00ed\u00e9.txt')), 'jmeno v CP852 bez UTF-8 priznaku'))
            Write-ZipAndManifest 'z\legacy_cp852.zip' $cz.ToArray() $enc852 'ZIP s OEM CP852 jmeny (bez UTF-8 priznaku) – spravne zobrazeni zavisi na OEM CP'
        } catch { Write-Warning "legacy_cp852.zip preskocen: $($_.Exception.Message)" }
    } catch { Write-Warning "ZIP archivy preskoceny: $($_.Exception.Message)" }
}

# ---------------- manifest + info ----------------
$csv = [string[]]($script:Entries | ConvertTo-Csv -NoTypeInformation)
[System.IO.File]::WriteAllText((Join-Path $RootFull '_manifest.csv'), (($csv -join "`r`n") + "`r`n"), $Utf8Bom)

$lpe = $null
try { $lpe = (Get-ItemProperty -Path 'HKLM:\SYSTEM\CurrentControlSet\Control\FileSystem' -Name LongPathsEnabled -ErrorAction Stop).LongPathsEnabled } catch { $lpe = '(nenastaveno)' }
$os = [System.Environment]::OSVersion.VersionString
try { $os = (Get-CimInstance Win32_OperatingSystem -ErrorAction Stop | ForEach-Object { "$($_.Caption) $($_.Version) build $($_.BuildNumber)" }) } catch {}
$stats = $script:Entries | Group-Object Category | ForEach-Object { '  {0,-12} {1,5}' -f $_.Name, $_.Count }
$maxLen = ($script:Entries | Measure-Object -Property PathLen -Maximum).Maximum
$info = @"
$Marker
Skript:            make_testdata.ps1 v$ScriptVersion
Vytvoreno:         $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')
Koren:             $RootFull  (delka $($RootFull.Length))
Pocet polozek:     $($script:Entries.Count)
Nejdelsi cesta:    $maxLen znaku
OS:                $os
PowerShell:        $($PSVersionTable.PSVersion)
ACP / OEMCP:       $([OsTest.LP]::GetACP()) / $([OsTest.LP]::GetOEMCP())
LongPathsEnabled:  $lpe
Kategorie:
$($stats -join "`r`n")
"@
[System.IO.File]::WriteAllText((Join-Path $RootFull '_info.txt'), $info, $Utf8Bom)
Write-Host $info
Write-Host "Manifest: $(Join-Path $RootFull '_manifest.csv')"
