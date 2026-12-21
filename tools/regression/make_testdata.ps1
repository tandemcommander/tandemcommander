<#
.SYNOPSIS
    Test data of the long-path / Unicode regression suite (feature 523): create, verify, clean.

.DESCRIPTION
    Creates under -Root a tree of files and folders through \\?\ paths (CreateDirectoryW / CreateFileW), so
    that names Explorer or .NET would normalise (trailing dot or space, CON, unpaired surrogate) and paths
    up to 32,000 characters can be made. Every file has recognisable content. <Root>\_manifest.csv (UTF-8
    with BOM, ASCII content) lists every item: Id, Category, Kind, RelHex (the relative path as UTF-16 hex -
    an unpaired surrogate cannot be written in UTF-8), RelEsc (readable, \uXXXX for non-ASCII), PathLen
    (UTF-16 units of the full path), Utf8Bytes, Size, SHA256, Note.

    Modes:
      (default)  create          make_testdata.ps1 -Root C:\T
      -Verify    compare a tree with a manifest (after a copy into another root):
                 make_testdata.ps1 -Verify -Root D:\X -Manifest C:\T\_manifest.csv [-Only u,n] [-ReportCsv out.csv]
                 Statuses OK / MISSING / TYPE_MISMATCH / SIZE_MISMATCH / HASH_MISMATCH / ERROR and EXTRA (in the
                 tree, not in the manifest - a mangled name). Returns an object { Ok, Summary, Bad, Rows }.
      -Clean     delete the tree (only when the root holds _info.txt with the signature)

    Path lengths in the manifest hold for the root of generation; use a root of the same length (C:\T).

    Categories (sub-folders of the root):
      u   Unicode names: Czech, Cyrillic, Greek, CJK, Korean, Hebrew, Arabic, RTL mix, emoji, mathematical
          Fraktur, flag + ZWJ, outside cp1250 and cp1252, ZWSP, NBSP
      x   unpaired surrogates: a lone high and a lone low surrogate in a file and a folder name
      w   best-fit characters (fullwidth \ / : " ? *, division slash, ligature) and colliding pairs
      n   NFC vs NFD - two different names that look the same, different content
      s   special names: trailing dot / space, leading space, CON / NUL / AUX / COM1 / LPT1, % & ^ ! ' $
      p   pairs: 'twin.' beside 'twin', 'gap ' beside 'gap' (a plain Win32 path names the other one); 'COM0'
      c   a component of exactly 255 UTF-16 units (ASCII, CJK, emoji, Czech)
      b   short in UTF-16 (< 260) but over 260 bytes in UTF-8
      lf  one short folder, long file name: full paths 250 / 259 / 260 / 261 / 262
      ld  FOLDER with a full path of 240 ... 1,000 characters (+ x.txt inside)
      lp  FILE with a full path of 259 / 260 / 261 / 300 / 1,000 / 32,000 characters (components of 100)
      lu  long paths of Unicode components, files of 259 / 261 / 300 characters
      dp  deep nesting (150 levels of 2 characters)
      t   texts in several encodings for find and view + a binary file with a Unicode name
      z   ZIP archives: unicode.zip (UTF-8 names), longpath.zip (members over 260), legacy_cp852.zip (OEM 852
          names without the UTF-8 flag), legacy_cp1250.tar / .cab / .iso (ANSI 1250 names, no Unicode marker,
          written byte for byte); each with <archive>.manifest.csv for verification after extraction

    Compatible with Windows PowerShell 5.1. Every test string is written with \uXXXX escapes.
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
$ScriptVersion = '2.0 (2026-12-21, feature 523)'
if (-not ('Tc523.LP' -as [type])) {
    Add-Type -AssemblyName System.Drawing
    Add-Type -Path (Join-Path $PSScriptRoot 'native.cs') -ReferencedAssemblies System.Drawing
}

function U([string]$s) { return [regex]::Unescape($s) }   # '\u0159' -> r with caron; pairs as '\uD83D\uDE00'
function Rep([string]$s, [int]$n) { $sb = New-Object System.Text.StringBuilder; while ($sb.Length -lt $n) { [void]$sb.Append($s) }; return $sb.ToString().Substring(0, $n) }

$RootFull = [System.IO.Path]::GetFullPath($Root).TrimEnd('\')
if ($RootFull -match '^[A-Za-z]:$' -or $RootFull -match '^\\\\[^\\]+\\[^\\]+$') { throw "The root must not be a drive or share root: $RootFull" }
$Utf8NoBom = New-Object System.Text.UTF8Encoding($false)
$Utf8Bom = New-Object System.Text.UTF8Encoding($true)
$Marker = 'TCREGRESSION-make_testdata'

function Test-OurRoot {
    $info = Join-Path $RootFull '_info.txt'
    if ([Tc523.LP]::Kind($info) -ne 0) { return $false }
    return ([System.IO.File]::ReadAllText($info) -match [regex]::Escape($Marker))
}
# WTF-8 length (an unpaired surrogate as 3 bytes, as the program stores it)
function Wtf8Len([string]$s) {
    $n = 0
    for ($i = 0; $i -lt $s.Length; $i++) {
        $c = [int]$s[$i]
        if ($c -lt 0x80) { $n += 1 } elseif ($c -lt 0x800) { $n += 2 }
        elseif ($c -ge 0xD800 -and $c -le 0xDBFF -and $i + 1 -lt $s.Length -and [int]$s[$i + 1] -ge 0xDC00 -and [int]$s[$i + 1] -le 0xDFFF) { $n += 4; $i++ }
        else { $n += 3 }
    }
    return $n
}

# ---------------------------------------------------------------------------------------------
if ($Clean) {
    if ([Tc523.LP]::Kind($RootFull) -eq -1) { Write-Host "Root $RootFull does not exist."; return }
    if (-not (Test-OurRoot)) { throw "Root $RootFull holds no _info.txt with the signature $Marker - refusing to delete." }
    [Tc523.LP]::RemoveTree($RootFull)
    Write-Host "Deleted: $RootFull"
    return
}

# ---------------------------------------------------------------------------------------------
if ($Verify) {
    if (-not $Manifest) { $Manifest = Join-Path $RootFull '_manifest.csv' }
    $rows = @(Import-Csv -LiteralPath $Manifest -Encoding UTF8)
    if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
    foreach ($r in $rows) { $r | Add-Member -NotePropertyName Rel -NotePropertyValue ([Tc523.LP]::FromHex($r.RelHex)) -Force }
    if ($Only) { $rows = @($rows | Where-Object { $rel = $_.Rel; @($Only | Where-Object { $rel -ceq $_ -or $rel.StartsWith($_.TrimEnd('\') + '\', [StringComparison]::Ordinal) }).Count -gt 0 }) }
    $expected = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::Ordinal)
    $out = New-Object System.Collections.Generic.List[object]
    foreach ($r in $rows) {
        [void]$expected.Add($r.Rel)
        $full = $RootFull + '\' + $r.Rel
        $status = 'OK'; $detail = ''
        try {
            $k = [Tc523.LP]::Kind($full)
            if ($k -eq -1) { $status = 'MISSING' }
            elseif ($r.Kind -eq 'Dir' -and $k -ne 1) { $status = 'TYPE_MISMATCH'; $detail = 'folder expected' }
            elseif ($r.Kind -eq 'File' -and $k -ne 0) { $status = 'TYPE_MISMATCH'; $detail = 'file expected' }
            elseif ($r.Kind -eq 'File') {
                $b = [Tc523.LP]::ReadBytes($full)
                if ([string]$b.Length -ne $r.Size) { $status = 'SIZE_MISMATCH'; $detail = "size $($b.Length) vs $($r.Size)" }
                elseif ([Tc523.LP]::Sha256Bytes($b) -ne $r.SHA256) { $status = 'HASH_MISMATCH' }
            }
        }
        catch { $status = 'ERROR'; $detail = $_.Exception.Message }
        $out.Add([pscustomobject]@{ Status = $status; Id = $r.Id; Kind = $r.Kind; RelEsc = $r.RelEsc; PathLen = $r.PathLen; Detail = $detail })
    }
    # EXTRA: items in the tree that the manifest does not list (mangled or replaced names)
    $scanRoots = @(''); if ($Only) { $scanRoots = @($Only | ForEach-Object { $_.TrimEnd('\') }) }
    $ignore = @('_manifest.csv', '_info.txt')
    # with -Only, the root's other items too: a stranger beside the checked folders, or a checked folder
    # under another spelling ('U' for 'u' - the file system finds it either way), is EXTRA (review of 523)
    if ($Only -and [Tc523.LP]::Kind($RootFull) -eq 1) {
        $tops = @($Only | ForEach-Object { ($_.TrimEnd('\') -split '\\')[0] })
        foreach ($n in [Tc523.LP]::Names($RootFull)) {
            if ($tops -cnotcontains $n -and $ignore -notcontains $n) {
                $out.Add([pscustomobject]@{ Status = 'EXTRA'; Id = ''; Kind = ''; RelEsc = [Tc523.LP]::Esc($n); PathLen = ($RootFull.Length + 1 + $n.Length); Detail = 'beside the checked folders' })
            }
        }
    }
    foreach ($sr in $scanRoots) {
        $base = if ($sr) { $RootFull + '\' + $sr } else { $RootFull }
        if ([Tc523.LP]::Kind($base) -ne 1) { continue }
        foreach ($it in [Tc523.LP]::Tree($base, $true)) {
            $rel = if ($sr) { $sr + '\' + $it.Rel } else { $it.Rel }
            if ($it.Size -lt 0) { $out.Add([pscustomobject]@{ Status = 'ENUM_ERROR'; Id = ''; Kind = 'Dir'; RelEsc = [Tc523.LP]::Esc($rel); PathLen = $it.FullLen; Detail = "Win32 $(-$it.Size)" }); continue }
            if ($ignore -contains $rel) { continue }
            if (-not $expected.Contains($rel)) {
                $out.Add([pscustomobject]@{ Status = 'EXTRA'; Id = ''; Kind = $(if ($it.Dir) { 'Dir' } else { 'File' }); RelEsc = [Tc523.LP]::Esc($rel); PathLen = $it.FullLen; Detail = 'not in the manifest (mangled or replaced name?)' })
            }
        }
    }
    if ($ReportCsv) {
        $csv = [string[]]($out | ConvertTo-Csv -NoTypeInformation)
        [System.IO.File]::WriteAllText($ReportCsv, (($csv -join "`r`n") + "`r`n"), $Utf8Bom)
    }
    $summary = (($out | Group-Object Status | Sort-Object Name | ForEach-Object { "$($_.Name)=$($_.Count)" }) -join ' ')
    $bad = @($out | Where-Object { $_.Status -ne 'OK' })
    return [pscustomobject]@{ Ok = ($rows.Count -gt 0 -and $bad.Count -eq 0); Summary = $summary; Bad = @($bad | ForEach-Object { "$($_.Status) $($_.RelEsc) $($_.Detail)" }); Rows = $out }
}

# ---------------------------------------------------------------------------------------------
# CREATE
if ([Tc523.LP]::Kind($RootFull) -ne -1) {
    if (@([Tc523.LP]::Names($RootFull)).Count -gt 0) {
        if ($Force -and (Test-OurRoot)) { [Tc523.LP]::RemoveTree($RootFull) }
        else { throw "Root $RootFull exists and is not empty (use -Force when this script made it)." }
    }
}
[Tc523.LP]::MkDirs($RootFull)
[System.IO.File]::WriteAllText((Join-Path $RootFull '_info.txt'), "$Marker`r`n(being generated)`r`n", $Utf8Bom)

$script:Entries = New-Object System.Collections.Generic.List[object]
$script:Known = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::Ordinal)
$script:Seq = 0

function Add-Entry($rel, $kind, $cat, $note, $size, $sha) {
    $script:Seq++
    $full = $RootFull + '\' + $rel
    $script:Entries.Add([pscustomobject]@{
            Id = ('E{0:D4}' -f $script:Seq); Category = $cat; Kind = $kind
            RelHex = [Tc523.LP]::Hex($rel); RelEsc = [Tc523.LP]::Esc($rel)
            PathLen = $full.Length; Utf8Bytes = (Wtf8Len $full); Size = $size; SHA256 = $sha; Note = $note
        })
}
function Add-Dir([string]$rel, [string]$cat, [string]$note = '') {
    if ($script:Known.Contains($rel)) { return }
    $parent = if ($rel.Contains('\')) { $rel.Substring(0, $rel.LastIndexOf('\')) } else { '' }
    if ($parent -and -not $script:Known.Contains($parent)) { Add-Dir $parent $cat '' }
    [Tc523.LP]::MkDir($RootFull + '\' + $rel)
    [void]$script:Known.Add($rel)
    Add-Entry $rel 'Dir' $cat $note '' ''
}
function New-Content([string]$id, [string]$cat, [string]$rel, [int]$len) {
    $s = "TCREGRESSION v1`r`nid=$id`r`ncategory=$cat`r`nrelpath=$([Tc523.LP]::Esc($rel))`r`npathlen=$len`r`n" +
    "marker=MARKER-$id-" + (U '\u017dLU\u0164OU\u010cK\u00dd-\u65e5\u672c\u8a9e-\uD83D\uDE00') + "`r`nNEEDLE_ASCII_42`r`n"
    return $Utf8NoBom.GetBytes($s)
}
function Add-File([string]$rel, [string]$cat, [string]$note = '', [byte[]]$bytes = $null) {
    $parent = if ($rel.Contains('\')) { $rel.Substring(0, $rel.LastIndexOf('\')) } else { '' }
    if ($parent -and -not $script:Known.Contains($parent)) { Add-Dir $parent $cat '' }
    $full = $RootFull + '\' + $rel
    if ($null -eq $bytes) { $bytes = New-Content ('E{0:D4}' -f ($script:Seq + 1)) $cat $rel $full.Length }
    [Tc523.LP]::WriteBytes($full, $bytes)
    [void]$script:Known.Add($rel)
    Add-Entry $rel 'File' $cat $note $bytes.Length ([Tc523.LP]::Sha256Bytes($bytes))
}
# a chain of folders under $baseRel whose last folder has a full path of exactly $target characters
function Add-Chain([string]$baseRel, [int]$target, [string]$cat, [string]$filler = 'abcdefghij', [int]$compLen = 100) {
    Add-Dir $baseRel $cat ''
    $rel = $baseRel; $i = 0
    while ($true) {
        $cur = $RootFull.Length + 1 + $rel.Length
        if ($cur -eq $target) { break }
        if ($cur -gt $target) { throw "Add-Chain: length $target cannot be reached (now $cur) - the root is too long" }
        $rem = $target - $cur - 1
        if ($rem -lt 1) { throw "Add-Chain: $rem characters left" }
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
    if ($leafLen -lt 8 -or $leafLen -gt 255) { Write-Warning "Skipping $note (leaf $leafLen)"; return }
    $dirRel = Add-Chain $baseRel $dirTarget $cat $filler
    $prefix = "F$target" + '_'
    $leaf = $prefix + (Rep $filler ($leafLen - $prefix.Length - 4)) + '.txt'
    Add-File ($dirRel + '\' + $leaf) $cat $note
}

Write-Host "Generating test data under $RootFull ..."

# ---------------- u  Unicode names
$uNames = @(
    @('cs', 'P\u0159\u00edli\u0161 \u017elu\u0165ou\u010dk\u00fd k\u016f\u0148 \u00fap\u011bl \u010f\u00e1belsk\u00e9 \u00f3dy', 'Czech (in cp1250, not in cp1252)'),
    @('ru', '\u0421\u044a\u0435\u0448\u044c \u0436\u0435 \u0435\u0449\u0451', 'Cyrillic'),
    @('el', '\u039e\u03b5\u03c3\u03ba\u03b5\u03c0\u03ac\u03b6\u03c9', 'Greek'),
    @('ja', '\u65e5\u672c\u8a9e\u30d5\u30a9\u30eb\u30c0', 'Japanese'),
    @('zh', '\u4e2d\u6587\u6587\u4ef6\u5939', 'Chinese'),
    @('ko', '\ud55c\uad6d\uc5b4 \ud3f4\ub354', 'Korean'),
    @('he', '\u05e9\u05dc\u05d5\u05dd \u05e2\u05d5\u05dc\u05dd', 'Hebrew RTL'),
    @('ar', '\u0645\u0631\u062d\u0628\u0627 \u0628\u0627\u0644\u0639\u0627\u0644\u0645', 'Arabic RTL'),
    @('rtlmix', 'abc_\u05e9\u05dc\u05d5\u05dd_123', 'RTL mixed with LTR and digits'),
    @('emoji', '\uD83D\uDCC1\uD83D\uDE00', 'emoji - surrogate pairs'),
    @('fraktur', '\uD835\uDD18\uD835\uDD2B\uD835\uDD26\uD835\uDD20\uD835\uDD2C\uD835\uDD21\uD835\uDD22', 'mathematical Fraktur (surrogate pairs)'),
    @('zwj', '\uD83C\uDDE8\uD83C\uDDFF_\uD83D\uDC68\u200D\uD83D\uDC69\u200D\uD83D\uDC67', 'flag CZ + ZWJ family'),
    @('notacp', 'outsideACP_\u03a9\u0416\u01c5\u0131\u0175\u20bf', 'outside cp1250 and cp1252'),
    @('mix', 'Mix_\u017e\u0444\u03c9\u65e5\uD83D\uDE00', 'mixed scripts'),
    @('zwsp', 'zw\u200Bspace', 'zero width space'),
    @('nbsp', 'nbsp\u00A0name', 'no-break space')
)
foreach ($n in $uNames) {
    $name = U $n[1]
    Add-File ("u\$name.txt") 'unicode' $n[2]
    Add-Dir ("u\$name") 'unicode' $n[2]
    Add-File ("u\$name\content.txt") 'unicode' "file in folder $($n[0])"
}

# ---------------- x  unpaired surrogates (valid NTFS names, not valid UTF-16 text)
$hi = [string][char]0xD83D; $lo = [string][char]0xDE00
Add-File ("x\lone_high_$hi.txt") 'surrogate' 'lone high surrogate U+D83D'
Add-File ("x\lone_low_$lo.txt") 'surrogate' 'lone low surrogate U+DE00'
Add-File ("x\reversed_$lo$hi.txt") 'surrogate' 'low before high (two unpaired)'
Add-Dir ("x\dir_$hi") 'surrogate' 'folder with a lone high surrogate'
Add-File ("x\dir_$hi\inside.txt") 'surrogate' ''

# ---------------- w  best-fit / WorstFit
$wNames = @(
    @('bf_fw_backslash_a\uFF3Cb.txt', 'fullwidth reverse solidus -> best-fit "\"'),
    @('bf_fw_slash_a\uFF0Fb.txt', 'fullwidth solidus -> "/"'),
    @('bf_divslash_a\u2215b.txt', 'division slash -> "/"'),
    @('bf_fw_colon_a\uFF1Ab.txt', 'fullwidth colon -> ":" (ADS)'),
    @('bf_fw_quote_a\uFF02b.txt', 'fullwidth quotation mark -> """'),
    @('bf_fw_question_a\uFF1Fb.txt', 'fullwidth ? -> "?" (wildcard)'),
    @('bf_fw_star_a\uFF0Ab.txt', 'fullwidth * -> "*" (wildcard)'),
    @('bf_fw_dots_a\uFF0E\uFF0E.txt', 'fullwidth full stop'),
    @('bf_lig_\uFB01le.txt', 'ligature fi -> "fi"'),
    @('bf_yen_\u00A5.txt', 'yen (in cp932 = "\")')
)
foreach ($n in $wNames) { Add-File ('w\' + (U $n[0])) 'bestfit' $n[1] }
Add-File 'w\collide_e.txt' 'bestfit' 'colliding pair - ASCII e'
Add-File ('w\' + (U 'collide_\u011b.txt')) 'bestfit' 'colliding pair - e with caron (cp1252 best-fit -> e)'
Add-File 'w\collide_a.txt' 'bestfit' 'colliding pair - ASCII a'
Add-File ('w\' + (U 'collide_\uFF41.txt')) 'bestfit' 'colliding pair - fullwidth a (best-fit -> a)'

# ---------------- n  NFC vs NFD
Add-File ('n\' + (U 'caf\u00e9.txt')) 'norm' 'NFC (U+00E9)'
Add-File ('n\' + (U 'cafe\u0301.txt')) 'norm' 'NFD (e + U+0301) - looks the same, another file'
Add-File ('n\' + (U '\u017elu\u0165ou\u010dk\u00fd') + '\nfc.txt') 'norm' 'folder NFC'
Add-File ('n\' + (U 'z\u030clut\u030cou\u030cc\u030cky\u0301') + '\nfd.txt') 'norm' 'folder NFD - looks the same'
Add-File ('n\' + (U 'nfd_only_e\u0301\u0308.txt')) 'norm' 'combination without a precomposed form'

# ---------------- s  special names
$sFiles = @(
    @('dot.', 'trailing dot (Win32 without \\?\ drops it)'), @('space ', 'trailing space'), @(' leading_space.txt', 'leading space'),
    @('CON', 'reserved name'), @('NUL.txt', 'reserved name with extension'), @('aux', 'reserved name (lower case)'), @('COM1.log', 'reserved name'),
    @('100% & ^ ; , ! '' $ (x) [y] {z} #.txt', 'characters meaningful to cmd.exe / ShellExecute'), @('-dash.txt', 'starts with a dash'),
    @('.starts_with_dot', 'starts with a dot'), @('x..y.txt', 'two dots inside'), @('abc~1.txt', 'looks like an 8.3 alias'),
    @('very.long.extension.abcdefghijklmnopqrstuvwxyz', 'long extension'), @('two  spaces  inside.txt', 'double spaces')
)
foreach ($n in $sFiles) { Add-File ('s\' + $n[0]) 'special' $n[1] }
Add-File 's\folder.\inside.txt' 'special' 'folder with a trailing dot'
Add-File 's\folder_space \inside.txt' 'special' 'folder with a trailing space'
Add-File 's\LPT1\inside.txt' 'special' 'folder with a reserved name'

# ---------------- p  pairs a plain Win32 path confuses: 'twin.' beside 'twin', 'gap ' beside 'gap' (other content)
foreach ($n in @(@('twin.', 'trailing dot; its sibling twin exists'), @('twin', 'what Win32 makes of twin.'),
        @('gap ', 'trailing space; its sibling gap exists'), @('gap', 'what Win32 makes of gap '),
        @('COM0', 'an ordinary file on Windows 11 (not a device): its clipboard path stays plain'))) { Add-File ('p\' + $n[0]) 'pair' $n[1] }

# ---------------- c  component of 255
Add-File ('c\' + 'c255_' + (Rep 'abcdefghij' (255 - 5 - 4)) + '.txt') 'comp255' 'file name 255 ASCII'
Add-File ('c\' + 'd255_' + (Rep 'abcdefghij' 250) + '\x.txt') 'comp255' 'folder name 255 ASCII'
Add-File ('c\' + (Rep (U '\u65e5\u672c\u8a9e') 251) + '.txt') 'comp255' 'name 255 UTF-16 units, CJK (765 bytes in UTF-8)'
Add-File ('c\' + 'e' + (Rep (U '\uD83D\uDE00') 250) + '.txt') 'comp255' 'name 255 UTF-16 units, 125 emoji'
Add-File ('c\' + (Rep (U 'P\u0159\u00edli\u0161\u017elu\u0165ou\u010dk\u00fd') 251) + '.txt') 'comp255' 'name 255 units, Czech'

# ---------------- b  short in UTF-16, long in UTF-8
Add-File ('b\' + (Rep (U '\u65e5\u672c\u8a9e') 120) + '.txt') 'utf8len' 'name 124 characters, > 360 bytes in UTF-8'
$cz80 = Rep (U '\u017elu\u0165ou\u010dk\u00fd_k\u016f\u0148_') 80
$ja80 = Rep (U '\u65e5\u672c\u8a9e\u30d5\u30a9\u30eb\u30c0') 80
Add-File ("b\$cz80\$ja80.txt") 'utf8len' 'path ~170 characters, ~500 bytes in UTF-8'

# ---------------- lf  long file name in a short folder
Add-Dir 'lf' 'longfile' ''
foreach ($L in @(250, 259, 260, 261, 262)) {
    $leafLen = $L - ($RootFull.Length + 4)
    if ($leafLen -gt 255 -or $leafLen -lt 10) { Write-Warning "lf: length $L cannot be made with this root"; continue }
    $p = "F$L" + '_'
    Add-File ('lf\' + $p + (Rep 'abcdefghij' ($leafLen - $p.Length - 4)) + '.txt') 'longfile' "file full path $L, short folder"
}

# ---------------- ld  folder with a full path of L
foreach ($L in @(240, 250, 259, 260, 261, 300, 1000)) {
    $d = Add-Chain "ld\L$L" $L 'longdir'
    $script:Entries[$script:Entries.Count - 1].Note = "FOLDER with a full path of $L"
    Add-File "$d\x.txt" 'longdir' ("file in a folder of $L (path " + ($L + 6) + ')')
}

# ---------------- lp  file with a full path of L
$lpLens = @(259, 260, 261, 300, 1000)
if (-not $SkipHuge) { $lpLens += 32000 }
foreach ($L in $lpLens) { Add-LongFile "lp\L$L" $L 'longpath' "FILE with a full path of $L" }

# ---------------- lu  long Unicode paths
$uf = U 'P\u0159\u00edli\u0161_\u017elu\u0165ou\u010dk\u00fd_k\u016f\u0148_\u65e5\u672c\u8a9e_'
foreach ($L in @(259, 261, 300)) { Add-LongFile "lu\L$L" $L 'longunicode' "Unicode FILE with a full path of $L" $uf 40 }

# ---------------- dp  deep nesting
$rel = 'dp'
for ($i = 1; $i -le 150; $i++) { $rel += '\' + ('{0:D2}' -f ($i % 100)) }
Add-File "$rel\deep.txt" 'deep' '150 levels'

# ---------------- t  content for find and view
$lines = @(
    'NEEDLE_ASCII_42',
    (U 'P\u0159\u00edli\u0161 \u017elu\u0165ou\u010dk\u00fd k\u016f\u0148 \u00fap\u011bl \u010f\u00e1belsk\u00e9 \u00f3dy'),
    (U '\u0421\u044a\u0435\u0448\u044c \u0436\u0435 \u0435\u0449\u0451 \u044d\u0442\u0438\u0445 \u043c\u044f\u0433\u043a\u0438\u0445 \u0444\u0440\u0430\u043d\u0446\u0443\u0437\u0441\u043a\u0438\u0445 \u0431\u0443\u043b\u043e\u043a'),
    (U '\u65e5\u672c\u8a9e\u30c6\u30ad\u30b9\u30c8\u691c\u7d22'),
    (U 'emoji \uD83D\uDE00 \uD835\uDD18\uD835\uDD2B\uD835\uDD26\uD835\uDD20\uD835\uDD2C\uD835\uDD21\uD835\uDD22'),
    (U '\u05e9\u05dc\u05d5\u05dd \u05e2\u05d5\u05dc\u05dd')
)
$txtAll = ($lines -join "`r`n") + "`r`n"
Add-File 't\utf8_bom.txt' 'content' 'UTF-8 with BOM, all languages' ($Utf8Bom.GetPreamble() + $Utf8NoBom.GetBytes($txtAll))
Add-File 't\utf8_nobom.txt' 'content' 'UTF-8 without BOM' ($Utf8NoBom.GetBytes($txtAll))
Add-File 't\utf16le.txt' 'content' 'UTF-16LE with BOM' ([byte[]](0xFF, 0xFE) + [System.Text.Encoding]::Unicode.GetBytes($txtAll))
Add-File 't\utf16be.txt' 'content' 'UTF-16BE with BOM' ([byte[]](0xFE, 0xFF) + [System.Text.Encoding]::BigEndianUnicode.GetBytes($txtAll))
foreach ($cp in @(@(1250, ($lines[0] + "`r`n" + $lines[1] + "`r`n"), 'Czech'), @(1251, ($lines[0] + "`r`n" + $lines[2] + "`r`n"), 'Russian'), @(932, ($lines[0] + "`r`n" + $lines[3] + "`r`n"), 'Japanese Shift-JIS'))) {
    try { $enc = [System.Text.Encoding]::GetEncoding([int]$cp[0]) } catch { Write-Warning "Encoding $($cp[0]) not available"; continue }
    Add-File ("t\cp$($cp[0]).txt") 'content' "encoding cp$($cp[0]) - $($cp[2])" ($enc.GetBytes($cp[1]))
}
Add-File ('t\' + (U 'hled\u00e1n\u00ed_\u65e5\u672c\u8a9e_\uD83D\uDE00.txt')) 'content' 'Unicode name, holds NEEDLE_ASCII_42' ($Utf8NoBom.GetBytes("NEEDLE_UNICODE_NAME`r`nNEEDLE_ASCII_42`r`n"))
if ($BigFileMB -gt 0) {
    $big = New-Object byte[] ($BigFileMB * 1MB)
    (New-Object System.Random 42).NextBytes($big)
    Add-File ('t\' + (U 'velk\u00fd_\u65e5\u672c\u8a9e_\uD83D\uDE00.bin')) 'content' "binary $BigFileMB MB (seed 42)" $big
}

# ---------------- z  ZIP archives
function Write-ZipAndManifest([string]$zipRel, [object[]]$members, [System.Text.Encoding]$enc, [string]$note) {
    Add-Dir 'z' 'zip' ''
    $ms = New-Object System.IO.MemoryStream
    if ($enc) { $za = New-Object System.IO.Compression.ZipArchive($ms, [System.IO.Compression.ZipArchiveMode]::Create, $true, $enc) }
    else { $za = New-Object System.IO.Compression.ZipArchive($ms, [System.IO.Compression.ZipArchiveMode]::Create, $true) }
    $mrows = New-Object System.Collections.Generic.List[object]
    $dirs = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::Ordinal)
    $k = 0
    foreach ($m in $members) {
        $k++
        $entryName = $m[0]
        $data = $Utf8NoBom.GetBytes("TCREGRESSION zip-member $zipRel #$k`r`nNEEDLE_ASCII_42`r`n")
        $e = $za.CreateEntry($entryName, [System.IO.Compression.CompressionLevel]::Optimal)
        # a fixed time: the archive's bytes (and its manifest hash) are the same in every run
        $e.LastWriteTime = New-Object DateTimeOffset(2026, 1, 1, 12, 0, 0, [TimeSpan]::Zero)
        $s = $e.Open(); $s.Write($data, 0, $data.Length); $s.Dispose()
        $rel = $entryName -replace '/', '\'
        $mrows.Add([pscustomobject]@{ Id = ('Z{0:D4}' -f $k); Category = 'zipmember'; Kind = 'File'; RelHex = [Tc523.LP]::Hex($rel); RelEsc = [Tc523.LP]::Esc($rel); PathLen = $rel.Length; Utf8Bytes = (Wtf8Len $rel); Size = $data.Length; SHA256 = [Tc523.LP]::Sha256Bytes($data); Note = $m[1] })
        $parts = $rel.Split('\'); $acc = ''
        for ($j = 0; $j -lt $parts.Length - 1; $j++) {
            $acc = if ($acc) { $acc + '\' + $parts[$j] } else { $parts[$j] }
            if ($dirs.Add($acc)) { $mrows.Add([pscustomobject]@{ Id = ('ZD{0:D3}' -f $dirs.Count); Category = 'zipmember'; Kind = 'Dir'; RelHex = [Tc523.LP]::Hex($acc); RelEsc = [Tc523.LP]::Esc($acc); PathLen = $acc.Length; Utf8Bytes = (Wtf8Len $acc); Size = ''; SHA256 = ''; Note = '' }) }
        }
    }
    $za.Dispose()
    Add-File $zipRel 'zip' $note ($ms.ToArray())
    $mcsv = [string[]]($mrows | ConvertTo-Csv -NoTypeInformation)
    Add-File ($zipRel + '.manifest.csv') 'zip' "manifest of $zipRel (for -Verify after extraction; PathLen = relative)" ($Utf8Bom.GetBytes((($mcsv -join "`r`n") + "`r`n")))
}
# ---------------- legacy TAR / CAB / ISO: every member in the folder 'legacy', its name CP1250 bytes
function Put-Ascii([byte[]]$buf, [int]$off, [string]$s) { $b = [System.Text.Encoding]::ASCII.GetBytes($s); [Array]::Copy($b, 0, $buf, $off, $b.Length) }
function Put-Le([byte[]]$buf, [int]$off, [long]$v, [int]$n) { for ($i = 0; $i -lt $n; $i++) { $buf[$off + $i] = [byte](($v -shr (8 * $i)) -band 0xFF) } }
function Put-Be([byte[]]$buf, [int]$off, [long]$v, [int]$n) { for ($i = 0; $i -lt $n; $i++) { $buf[$off + $n - 1 - $i] = [byte](($v -shr (8 * $i)) -band 0xFF) } }
function Put-Both([byte[]]$buf, [int]$off, [long]$v, [int]$n) { Put-Le $buf $off $v $n; Put-Be $buf ($off + $n) $v $n }
function Join-Bytes([object[]]$parts) {
    $ms = New-Object System.IO.MemoryStream
    foreach ($p in $parts) { $b = [byte[]]$p; $ms.Write($b, 0, $b.Length) }
    return , $ms.ToArray()
}
# ustar: a 512-byte header per entry, the data padded to 512, two zero blocks at the end
function New-TarHeader([byte[]]$name, [long]$size, [char]$type) {
    $h = New-Object byte[] 512
    [Array]::Copy($name, 0, $h, 0, $name.Length)
    Put-Ascii $h 100 '0000644'; Put-Ascii $h 108 '0000000'; Put-Ascii $h 116 '0000000'
    Put-Ascii $h 124 ([Convert]::ToString($size, 8).PadLeft(11, '0'))
    Put-Ascii $h 136 ([Convert]::ToString([long]1767268800, 8).PadLeft(11, '0'))  # 2026-01-01 12:00 UTC
    for ($i = 148; $i -lt 156; $i++) { $h[$i] = 32 }
    $h[156] = [byte]$type
    Put-Ascii $h 257 'ustar'; Put-Ascii $h 263 '00'
    $sum = 0; foreach ($b in $h) { $sum += $b }
    Put-Ascii $h 148 ([Convert]::ToString($sum, 8).PadLeft(6, '0')); $h[154] = 0; $h[155] = 32
    return , $h
}
function Build-Tar([object[]]$items, [byte[]]$dirName) {
    $parts = New-Object System.Collections.Generic.List[object]
    $parts.Add((New-TarHeader (Join-Bytes @($dirName, [byte[]]@(47))) 0 '5'))
    foreach ($it in $items) {
        $data = [byte[]]$it[1]
        $parts.Add((New-TarHeader (Join-Bytes @($dirName, [byte[]]@(47), $it[0])) $data.Length '0'))
        $parts.Add($data); $parts.Add((New-Object byte[] ((512 - $data.Length % 512) % 512)))
    }
    $parts.Add((New-Object byte[] 1024))
    return , (Join-Bytes $parts.ToArray())
}
# CAB: one folder, stored without compression (typeCompress 0), one data block without a checksum (0 = none);
# the attributes 0x20 (archive) without _A_NAME_IS_UTF (0x80)
function Build-Cab([object[]]$items, [byte[]]$dirName) {
    $files = New-Object System.Collections.Generic.List[object]
    $data = New-Object System.Collections.Generic.List[object]
    $off = 0
    foreach ($it in $items) {
        $d = [byte[]]$it[1]
        $f = New-Object byte[] 16
        Put-Le $f 0 $d.Length 4; Put-Le $f 4 $off 4; Put-Le $f 8 0 2
        Put-Le $f 10 ((46 -shl 9) -bor (1 -shl 5) -bor 1) 2; Put-Le $f 12 (12 -shl 11) 2; Put-Le $f 14 0x20 2
        $files.Add((Join-Bytes @($f, $dirName, [byte[]]@(92), $it[0], [byte[]]@(0))))
        $data.Add($d); $off += $d.Length
    }
    $fileBytes = Join-Bytes $files.ToArray(); $dataBytes = Join-Bytes $data.ToArray()
    $h = New-Object byte[] 36
    Put-Ascii $h 0 'MSCF'
    Put-Le $h 8 (44 + $fileBytes.Length + 8 + $dataBytes.Length) 4; Put-Le $h 16 44 4
    $h[24] = 3; $h[25] = 1; Put-Le $h 26 1 2; Put-Le $h 28 $items.Count 2
    $fo = New-Object byte[] 8
    Put-Le $fo 0 (44 + $fileBytes.Length) 4; Put-Le $fo 4 1 2; Put-Le $fo 6 0 2
    $db = New-Object byte[] 8
    Put-Le $db 4 $dataBytes.Length 2; Put-Le $db 6 $dataBytes.Length 2
    return , (Join-Bytes @($h, $fo, $fileBytes, $db, $dataBytes))
}
# ISO 9660 without Joliet or Rock Ridge: sectors 16 PVD, 17 terminator, 18 / 19 path tables (L / M),
# 20 root, 21 the folder, 22... one file each; the identifiers are the CP1250 bytes (+ ';1' for a file)
function New-IsoRecord([byte[]]$id, [int]$extent, [int]$size, [bool]$isDir) {
    $len = 33 + $id.Length; if ($len % 2) { $len++ }
    $r = New-Object byte[] $len
    $r[0] = [byte]$len
    Put-Both $r 2 $extent 4; Put-Both $r 10 $size 4
    $r[18] = 126; $r[19] = 1; $r[20] = 1; $r[21] = 12
    if ($isDir) { $r[25] = 2 }
    Put-Both $r 28 1 2
    $r[32] = [byte]$id.Length
    [Array]::Copy($id, 0, $r, 33, $id.Length)
    return , $r
}
function Build-Iso([object[]]$items, [byte[]]$dirName) {
    $S = 2048; $total = 22 + $items.Count
    $img = New-Object byte[] ($S * $total)
    $root = New-IsoRecord ([byte[]]@(0)) 20 $S $true
    # PVD
    $p = 16 * $S
    $img[$p] = 1; Put-Ascii $img ($p + 1) 'CD001'; $img[$p + 6] = 1
    for ($i = 8; $i -lt 72; $i++) { $img[$p + $i] = 32 }
    Put-Ascii $img ($p + 40) 'TC523_LEGACY'
    Put-Both $img ($p + 80) $total 4
    Put-Both $img ($p + 120) 1 2; Put-Both $img ($p + 124) 1 2; Put-Both $img ($p + 128) $S 2
    $ptSize = 10 + 8 + $dirName.Length + ($dirName.Length % 2)
    Put-Both $img ($p + 132) $ptSize 4
    Put-Le $img ($p + 140) 18 4; Put-Be $img ($p + 148) 19 4
    [Array]::Copy($root, 0, $img, $p + 156, $root.Length)
    for ($i = 190; $i -lt 813; $i++) { $img[$p + $i] = 32 }
    Put-Ascii $img ($p + 813) '2026010112000000'; Put-Ascii $img ($p + 830) '2026010112000000'
    Put-Ascii $img ($p + 847) '0000000000000000'; Put-Ascii $img ($p + 864) '0000000000000000'
    $img[$p + 881] = 1
    # terminator
    $p = 17 * $S; $img[$p] = 255; Put-Ascii $img ($p + 1) 'CD001'; $img[$p + 6] = 1
    # path tables: root (1), the folder (parent 1)
    foreach ($t in @(@(18, $true), @(19, $false))) {
        $p = $t[0] * $S
        $img[$p] = 1; if ($t[1]) { Put-Le $img ($p + 2) 20 4; Put-Le $img ($p + 6) 1 2 } else { Put-Be $img ($p + 2) 20 4; Put-Be $img ($p + 6) 1 2 }
        $p += 10
        $img[$p] = [byte]$dirName.Length; if ($t[1]) { Put-Le $img ($p + 2) 21 4; Put-Le $img ($p + 6) 1 2 } else { Put-Be $img ($p + 2) 21 4; Put-Be $img ($p + 6) 1 2 }
        [Array]::Copy($dirName, 0, $img, $p + 8, $dirName.Length)
    }
    # root and the folder
    $recs = @((New-IsoRecord ([byte[]]@(0)) 20 $S $true), (New-IsoRecord ([byte[]]@(1)) 20 $S $true), (New-IsoRecord $dirName 21 $S $true))
    [Array]::Copy((Join-Bytes $recs), 0, $img, 20 * $S, (Join-Bytes $recs).Length)
    $recs = New-Object System.Collections.Generic.List[object]
    $recs.Add((New-IsoRecord ([byte[]]@(0)) 21 $S $true)); $recs.Add((New-IsoRecord ([byte[]]@(1)) 20 $S $true))
    for ($i = 0; $i -lt $items.Count; $i++) {
        $d = [byte[]]$items[$i][1]
        $recs.Add((New-IsoRecord (Join-Bytes @($items[$i][0], [byte[]]@(59, 49))) (22 + $i) $d.Length $false))
        [Array]::Copy($d, 0, $img, (22 + $i) * $S, $d.Length)
    }
    $dir = Join-Bytes $recs.ToArray()
    [Array]::Copy($dir, 0, $img, 21 * $S, $dir.Length)
    return , $img
}
function Write-LegacyArchive([string]$arcRel, [string]$format, [object[]]$members, [string]$note) {
    Add-Dir 'z' 'zip' ''
    $enc = [System.Text.Encoding]::GetEncoding(1250)
    $dirName = [System.Text.Encoding]::ASCII.GetBytes('legacy')
    $items = New-Object System.Collections.Generic.List[object]
    $mrows = New-Object System.Collections.Generic.List[object]
    $mrows.Add([pscustomobject]@{ Id = 'ZD001'; Category = 'zipmember'; Kind = 'Dir'; RelHex = [Tc523.LP]::Hex('legacy'); RelEsc = 'legacy'; PathLen = 6; Utf8Bytes = 6; Size = ''; SHA256 = ''; Note = '' })
    $k = 0
    foreach ($m in $members) {
        $k++
        $nameBytes = $enc.GetBytes($m[0])
        if ($enc.GetString($nameBytes) -cne $m[0]) { throw "not a CP1250 name: $($m[0])" }
        $data = $Utf8NoBom.GetBytes("TCREGRESSION zip-member $arcRel #$k`r`nNEEDLE_ASCII_42`r`n")
        $items.Add(@($nameBytes, $data))
        $rel = 'legacy\' + $m[0]
        $mrows.Add([pscustomobject]@{ Id = ('Z{0:D4}' -f $k); Category = 'zipmember'; Kind = 'File'; RelHex = [Tc523.LP]::Hex($rel); RelEsc = [Tc523.LP]::Esc($rel); PathLen = $rel.Length; Utf8Bytes = (Wtf8Len $rel); Size = $data.Length; SHA256 = [Tc523.LP]::Sha256Bytes($data); Note = $m[1] })
    }
    $bytes = switch ($format) { 'tar' { Build-Tar $items.ToArray() $dirName } 'cab' { Build-Cab $items.ToArray() $dirName } 'iso' { Build-Iso $items.ToArray() $dirName } }
    Add-File $arcRel 'zip' $note ([byte[]]$bytes)
    $mcsv = [string[]]($mrows | ConvertTo-Csv -NoTypeInformation)
    Add-File ($arcRel + '.manifest.csv') 'zip' "manifest of $arcRel (for -Verify after extraction; PathLen = relative)" ($Utf8Bom.GetBytes((($mcsv -join "`r`n") + "`r`n")))
}
if (-not $NoZip) {
    Add-Type -AssemblyName System.IO.Compression
    $zm = New-Object System.Collections.Generic.List[object]
    foreach ($n in $uNames) { $zm.Add(@(('unicode/' + (U $n[1]) + '.txt'), $n[2])) }
    $zm.Add(@(('unicode/' + (U 'P\u0159\u00edli\u0161 \u017elu\u0165ou\u010dk\u00fd') + '/' + (U '\u65e5\u672c\u8a9e') + '/nested.txt'), 'nested Unicode folder'))
    $zm.Add(@(('unicode/' + (U 'caf\u00e9.txt')), 'NFC'))
    $zm.Add(@(('unicode/' + (U 'cafe\u0301.txt')), 'NFD'))
    Write-ZipAndManifest 'z\unicode.zip' $zm.ToArray() $null 'ZIP with UTF-8 names (flag bit 11)'
    $lz = New-Object System.Collections.Generic.List[object]
    $seg = Rep 'abcdefghij' 95
    $lz.Add(@(("long/$seg/$seg/$seg/" + 'f300.txt'), 'member with a relative path of ~300'))
    $lz.Add(@(("long/$seg/$seg/$seg/$seg/$seg/$seg/" + 'f600.txt'), 'member with a relative path of ~600'))
    $lz.Add(@(('long/' + (Rep (U '\u65e5\u672c\u8a9e') 90) + '/' + (Rep (U '\u017elu\u0165ou\u010dk\u00fd') 90) + '/' + (Rep (U '\u65e5\u672c\u8a9e') 90) + '.txt'), 'Unicode member ~280'))
    Write-ZipAndManifest 'z\longpath.zip' $lz.ToArray() $null 'ZIP with paths over 260'
    $enc852 = [System.Text.Encoding]::GetEncoding(852)
    $cz = New-Object System.Collections.Generic.List[object]
    $cz.Add(@(('legacy/' + (U '\u017elu\u0165ou\u010dk\u00fd k\u016f\u0148.txt')), 'name in CP852 without the UTF-8 flag'))
    $cz.Add(@(('legacy/' + (U '\u010d\u0159\u0161\u011b\u00fd\u00e1\u00ed\u00e9.txt')), 'name in CP852 without the UTF-8 flag'))
    Write-ZipAndManifest 'z\legacy_cp852.zip' $cz.ToArray() $enc852 'ZIP with OEM CP852 names (no UTF-8 flag)'
    # the other shipped archive plug-ins read a legacy name in the ANSI code page (review 2 of 523): a TAR,
    # a CAB and an ISO image whose names are CP1250 bytes without any Unicode marker, written byte for byte
    $lg = @(@((U '\u017elu\u0165ou\u010dk\u00fd k\u016f\u0148.txt'), 'name in CP1250, no Unicode marker'),
        @((U '\u010d\u0159\u0161\u011b\u00fd\u00e1\u00ed\u00e9.txt'), 'name in CP1250, no Unicode marker'))
    foreach ($f in 'tar', 'cab', 'iso') { Write-LegacyArchive "z\legacy_cp1250.$f" $f $lg "$($f.ToUpper()) with ANSI CP1250 names" }
}

# ---------------- manifest + info
$csv = [string[]]($script:Entries | ConvertTo-Csv -NoTypeInformation)
[System.IO.File]::WriteAllText((Join-Path $RootFull '_manifest.csv'), (($csv -join "`r`n") + "`r`n"), $Utf8Bom)
$lpe = '(not set)'
try { $lpe = (Get-ItemProperty -Path 'HKLM:\SYSTEM\CurrentControlSet\Control\FileSystem' -Name LongPathsEnabled -ErrorAction Stop).LongPathsEnabled } catch {}
$stats = $script:Entries | Group-Object Category | ForEach-Object { '  {0,-12} {1,5}' -f $_.Name, $_.Count }
$maxLen = ($script:Entries | Measure-Object -Property PathLen -Maximum).Maximum
$info = @"
$Marker
Script:           make_testdata.ps1 v$ScriptVersion
Created:          $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')
Root:             $RootFull  (length $($RootFull.Length))
Items:            $($script:Entries.Count)
Longest path:     $maxLen characters
ACP / OEMCP:      $([Tc523.Sys]::GetACP()) / $([Tc523.Sys]::GetOEMCP())
LongPathsEnabled: $lpe
Categories:
$($stats -join "`r`n")
"@
[System.IO.File]::WriteAllText((Join-Path $RootFull '_info.txt'), $info, $Utf8Bom)
Write-Host $info
