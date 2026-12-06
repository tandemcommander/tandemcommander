# Feature 454 test phase G4, A7: the tree's stored values fuzzed. Every case writes one hostile value
# (or a few) into the configuration, starts the Debug build rooted at the fixture, looks at the tree,
# exits, and checks what the exit stored:
#
#   S*  the left panel's "Tree State": wrong types (DWORD, binary, multi-string, expandable), empty,
#       "1" alone, an unknown version, embedded NULs, lone surrogates, '..' and absolute paths and other
#       drives inside, a junction and the rows behind it, a file named as expanded, duplicated and
#       truncated records, 12 records, the 1 MiB load limit (UTF-8 bytes) exactly and one byte over
#       (ASCII and 3-byte characters), the portable edition's $(PortableDir) and U+001F tokens, control
#       characters, an orphan deep entry, a root spelled otherwise
#   C*  the options: "Tree Indent Chars", "Tree Expand Limit", "Tree Indent Guides", "Tree Remember
#       Expansion", "Tree Show Excluded", "Tree Exclude Masks" - out of range, wrong types, at and over
#       their length limits, embedded NULs, invalid masks
#   V*  the panel's "Tree" / "View Type" pair: Tree 2, Tree as a string, View Type 0 / huge with Tree 1
#   T*  a tab's "Tree State" and "Tree" (tab 1 of the left panel): hostile state, a tab in Tree whose
#       location is an archive or does not exist
#
# Expected (spec FR-040..FR-042, review 3/12 rules in mainwnd2.cpp): the program starts, no crash or
# fatal window, no box (a wrong value TYPE gives the program's general "Error Loading Configuration"
# box - recorded, allowed only in the cases marked WrongType), sane defaults, the tree never expands a
# junction or anything outside the root at the start, every row matches the disk (tree454_lib oracle),
# and the exit writes clean values (Test-State / the ranges below).
# Negative controls: N1 the stored-value validator must reject each hostile input it is shown; N2 (-Neg)
# inverts the expectations of the positive control S00 (must FAIL).
#
# MUST run through tools\run_on_hidden_desktop.ps1. Registry backed up and restored + verified. ASCII.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$OutDir = '',
    [string]$Only = '',
    [switch]$Neg
)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$MyOut = $OutDir
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\454-panel-tree-view\probe\tree454_lib.ps1')
$OutDir = $MyOut
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'tc454g4c_out' }
if (-not [IO.Directory]::Exists($OutDir)) { [void][IO.Directory]::CreateDirectory($OutDir) }

$Base = $TempRoot + '\tc454g4c'
$Root = $Base + '\root'
$Root2 = $Base + '\root2'
$Outside = $Base + '\outside'
$StartDir = $Base + '\right'
$CfgKey = "$RegKey\Settings\Configuration"
$SubCfg = 'Software\Tandem Commander\Settings\Configuration'
$SubLeft = 'Software\Tandem Commander\Settings\Left Panel'
$CM_LEFTTREE = 2980; $CM_LEFT_NEXTTAB = 2867
$US = [string][char]0x1F
$Opts = New-Object T454+Opts
$Opts.Masks = [string[]]@()
$Opts.StrictUnreadable = $false
$Results = New-Object System.Collections.ArrayList
$swAll = [Diagnostics.Stopwatch]::StartNew()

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
            @('Tree Show Excluded', 0), @('Save History', 1), @('Tree Expand Limit', 5000), @('Tree Indent Chars', 4), @('Tree Indent Guides', 1),
            @('Save Configuration On Exit', 1))) { & reg.exe add "$CfgKey" /v $v[0] /t REG_DWORD /d $v[1] /f | Out-Null }
    & cmd.exe /c "reg add `"$CfgKey`" /v `"Tree Exclude Masks`" /t REG_SZ /d `"`" /f >nul 2>&1 <nul"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Left Panel`" /f >nul 2>&1"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Right Panel`" /f >nul 2>&1"
    # the left panel in Tree at the fixture root (the command line roots it there too)
    SetV $SubLeft 'Path' $Root 'String'
    SetV $SubLeft 'View Type' 2 'DWord'
    SetV $SubLeft 'Tree' 1 'DWord'
}
function SetV([string]$sub, [string]$name, $value, [string]$kind) {
    $k = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($sub)
    try { $k.SetValue($name, $value, [Microsoft.Win32.RegistryValueKind]$kind) } finally { $k.Close() }
}
function GetV([string]$sub, [string]$name) {
    $k = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($sub)
    if ($null -eq $k) { return $null }
    try {
        if (@($k.GetValueNames()) -notcontains $name) { return $null }
        return [pscustomobject]@{ Kind = [string]$k.GetValueKind($name); Value = $k.GetValue($name, $null, [Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames) }
    }
    finally { $k.Close() }
}
function Make-Fixture {
    if ([IO.Directory]::Exists($LP + $Base)) { Remove-Fixture }
    NewDir $StartDir
    foreach ($x in @('a', 'a\b', 'a\b\c', 'a2', 'a2\d')) { NewDir ($Root + '\' + $x) }
    foreach ($x in @('a\x.txt', 'a\b\c\f.txt', 'a2\y.txt', 'z.txt')) { WriteFile ($Root + '\' + $x) $x }
    foreach ($x in @('r2a', 'r2a\r2b')) { NewDir ($Root2 + '\' + $x) }
    NewDir ($Outside + '\secret'); WriteFile ($Outside + '\secret\s.txt') 's'
    & cmd.exe /c "mklink /J `"$Root\junc`" `"$Outside`" >nul 2>&1"
    WriteFile ($Base + '\arch.zip') 'not really a zip'
}
function Remove-Fixture {
    if ([IO.Directory]::Exists($LP + $Root + '\junc')) { [IO.Directory]::Delete($LP + $Root + '\junc') } # the junction itself, never its target's content
    if ([IO.Directory]::Exists($LP + $Base)) { [IO.Directory]::Delete($LP + $Base, $true) }
}

# ---- the stored-value validator (what the program writes must pass it) ------------------------------
function RelValid([string]$rel) {
    if ([string]::IsNullOrEmpty($rel) -or $rel[0] -eq '\' -or $rel[0] -eq '/') { return $false }
    foreach ($c in $rel.Split('\')) {
        if ($c.Length -eq 0 -or $c -eq '.' -or $c -eq '..') { return $false }
        if ($c.IndexOfAny([char[]]@(':', '/', [char]0x1F, '|')) -ge 0) { return $false }
    }
    return $true
}
function RootValid([string]$r) {
    $drive = $r -match '^[A-Za-z]:\\'
    $unc = $r.StartsWith('\\') -and $r.Length -ge 5
    if (-not ($drive -or $unc)) { return $false }
    foreach ($c in $r.Substring(3).Split('\')) { if ($c -eq '.' -or $c -eq '..') { return $false } }
    return $true
}
# problems of a stored "Tree State" ($null = absent: no problem)
function Test-State($v) {
    $p = New-Object System.Collections.ArrayList
    if ($null -eq $v) { return ,$p }
    if ($v.Kind -ne 'String') { [void]$p.Add('type ' + $v.Kind); return ,$p }
    $s = [string]$v.Value
    if ($s.IndexOf([char]0) -ge 0) { [void]$p.Add('embedded NUL') }
    if ($s.Length -eq 0 -or $s[0] -ne '1' -or ($s.Length -gt 1 -and $s[1] -ne '|')) { [void]$p.Add('version/format'); return ,$p }
    $bytes = $Utf8.GetByteCount($s)
    if ($bytes -gt 32768) { [void]$p.Add("over the cap: $bytes bytes") }
    $recs = @($s.Substring(1).Split('|') | Select-Object -Skip 1)
    if ($recs.Count -gt 10) { [void]$p.Add("$($recs.Count) records") }
    $seen = @{}
    foreach ($rec in $recs) {
        $f = $rec.Split([char]0x1F)
        if (-not (RootValid $f[0])) { [void]$p.Add('root ' + (Esc $f[0])) }
        $key = $f[0].TrimEnd('\').ToUpperInvariant()
        if ($seen.ContainsKey($key)) { [void]$p.Add('duplicate root ' + (Esc $f[0])) }
        $seen[$key] = 1
        if ($f.Count -lt 2) { [void]$p.Add('no focus field ' + (Esc $f[0])) ; continue }
        if ($f[1].Length -gt 0 -and -not (RelValid $f[1])) { [void]$p.Add('focus ' + (Esc $f[1])) }
        $ex = @{}
        for ($i = 2; $i -lt $f.Count; $i++) {
            if (-not (RelValid $f[$i])) { [void]$p.Add('entry ' + (Tail $f[$i] 40)) }
            if ($ex.ContainsKey($f[$i])) { [void]$p.Add('entry twice ' + (Tail $f[$i] 40)) }
            $ex[$f[$i]] = 1
            foreach ($ch in $f[$i].ToCharArray()) { if ([int]$ch -lt 32) { [void]$p.Add('control character in ' + (Esc $f[$i])); break } }
        }
    }
    return ,$p
}
# problems of the stored options and the panel's view values after an exit
function Test-Options {
    $p = New-Object System.Collections.ArrayList
    $want = @(@('Tree Indent Chars', 1, 12), @('Tree Expand Limit', 100, 100000), @('Tree Indent Guides', 0, 1), @('Tree Remember Expansion', 0, 1), @('Tree Show Excluded', 0, 1))
    foreach ($w in $want) {
        $v = GetV $SubCfg $w[0]
        if ($null -eq $v) { [void]$p.Add($w[0] + ' absent'); continue }
        if ($v.Kind -ne 'DWord') { [void]$p.Add($w[0] + ' type ' + $v.Kind); continue }
        $n = [int64]([uint32]$v.Value)
        if ($n -lt $w[1] -or $n -gt $w[2]) { [void]$p.Add($w[0] + ' = ' + $n) }
    }
    $m = GetV $SubCfg 'Tree Exclude Masks'
    if ($null -eq $m) { [void]$p.Add('Tree Exclude Masks absent') }
    elseif ($m.Kind -ne 'String') { [void]$p.Add('Tree Exclude Masks type ' + $m.Kind) }
    elseif (([string]$m.Value).IndexOf([char]0) -ge 0) { [void]$p.Add('Tree Exclude Masks holds a NUL') }
    elseif ($Utf8.GetByteCount([string]$m.Value) -ge 260) { [void]$p.Add('Tree Exclude Masks longer than the program reads') }
    $t = GetV $SubLeft 'Tree'; $vt = GetV $SubLeft 'View Type'
    if ($null -eq $t -or $t.Kind -ne 'DWord' -or @(0, 1) -notcontains [int]$t.Value) { [void]$p.Add('panel Tree ' + $(if ($t) { $t.Kind + ' ' + $t.Value } else { 'absent' })) }
    if ($null -eq $vt -or $vt.Kind -ne 'DWord' -or [int64]([uint32]$vt.Value) -eq 0 -or [int64]([uint32]$vt.Value) -gt 9) { [void]$p.Add('panel View Type ' + $(if ($vt) { $vt.Kind + ' ' + $vt.Value } else { 'absent' })) }
    $ps = Test-State (GetV $SubLeft 'Tree State'); foreach ($s in $ps) { [void]$p.Add('panel Tree State: ' + $s) }
    $tabs = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($SubLeft + '\Tabs')
    if ($tabs) {
        foreach ($n in @($tabs.GetSubKeyNames())) {
            $ts = Test-State (GetV ($SubLeft + '\Tabs\' + $n) 'Tree State'); foreach ($s in $ts) { [void]$p.Add("tab $n Tree State: " + $s) }
            $tt = GetV ($SubLeft + '\Tabs\' + $n) 'Tree'; $tv = GetV ($SubLeft + '\Tabs\' + $n) 'View Type'
            if ($tv -and [int64]([uint32]$tv.Value) -eq 0) { [void]$p.Add("tab $n View Type 0 on disk") }
            if ($tt -and ($tt.Kind -ne 'DWord' -or @(0, 1) -notcontains [int]$tt.Value)) { [void]$p.Add("tab $n Tree $($tt.Kind) $($tt.Value)") }
        }
        $tabs.Close()
    }
    return ,$p
}

# a start like Start-Tc that also answers (and records) boxes shown before the main window exists - a
# configuration error box is shown while the configuration loads
function Start-TcBox([string]$Left, [System.Collections.ArrayList]$Boxes) {
    $a = @('-t', 'T454G4', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $StartDir), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) {
        foreach ($h in @(Get-Tops $p.Id)) {
            if ([Drv098f]::Cls($h) -eq $MainClass -or -not [Drv098f]::IsWindowVisible($h)) { continue }
            $txt = WinDesc $h
            if ($txt -match '^\[#32770 ''''\]\s*$') { continue }
            Start-Sleep -Milliseconds 300
            [void]$Boxes.Add('before the main window: ' + $txt)
            $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
            if ($b) { Click $b } else { Close-Win $h }
            Start-Sleep -Milliseconds 400
        }
        Start-Sleep -Milliseconds 100
    }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    [void][Drv098f]::Send((Get-Main $p.Id), 0, 0, 0, 20000)
    Start-Sleep -Milliseconds 2000
    return $p.Id
}

# ---- one case ---------------------------------------------------------------------------------------
# $c: Name, Desc, Write (scriptblock), WrongType (a box allowed), Tree (expected tree active), E (the
# expected expanded set, $null = any subset of the valid ones), Focus ($null = any), Tab (switch to the
# next tab before the look), Mem (expected remembered roots, -1 = any)
function Run-Case($c) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    Reset-Reg
    $Opts.Masks = [string[]]@(); if ($c.Masks) { $Opts.Masks = [string[]]$c.Masks }
    if ($null -ne $c.State) { SetV $SubLeft 'Tree State' ([string]$c.State) 'String' }
    if ($c.Write) { & $c.Write }
    if ($c.TabArgs) { & $TabW $c.TabArgs[0] $c.TabArgs[1] $c.TabArgs[2] }
    $before = Reports
    $id = 0; $v = New-Object System.Collections.ArrayList; $boxes = @(); $d = $null; $stored = @(); $note = ''
    try {
        $early = New-Object System.Collections.ArrayList
        try { $id = Start-TcBox $Root $early } catch { [void]$v.Add('START: ' + $_.Exception.Message) }
        $boxes = @($early)
        if ($id) {
            Start-Sleep -Milliseconds 500
            $boxes += @(Tl-Boxes $id -Close)
            if ($boxes.Count) { Start-Sleep -Milliseconds 800; $boxes += @(Tl-Boxes $id -Close) }
            $null = Tl-Settle $id 3
            if ($c.Tab) { Tl-PostCmd $id $CM_LEFT_NEXTTAB; $null = Tl-Settle $id 3; Start-Sleep -Milliseconds 500; $boxes += @(Tl-Boxes $id -Close); $null = Tl-Settle $id 2 }
            $d = Tl-Dump $id
            if (-not $d.Complete) { [void]$v.Add('no dump') }
            else {
                $wantTree = if ($null -eq $c.Tree) { 1 } else { [int]$c.Tree }
                if ($wantTree -ge 0 -and $d.Tree -ne $wantTree) { [void]$v.Add("tree active $($d.Tree), want $wantTree (view $($d.Tmpl), wanted $($d.Wanted), path $(Esc $d.Path))") }
                foreach ($x in @([T454]::Check($d, $Opts) | Where-Object { $_ -notmatch '^(MEMCOUNT|ELISTFAIL)' })) { [void]$v.Add('INV: ' + $x) }
                foreach ($r in $d.Rows) { if ($r.Name -eq 'junc' -and $r.E) { [void]$v.Add('the junction is expanded at the start (FR-015)') }; if ($r.Name.StartsWith('junc\')) { [void]$v.Add('a row behind the junction: ' + (Esc $r.Name)) } }
                foreach ($k in $d.E) { if (-not (RelValid $k)) { [void]$v.Add('expanded key not a valid relative name: ' + (Esc $k)) } }
                if ($null -ne $c.E) {
                    $got = (@($d.E) | Sort-Object) -join ','; $want = (@($c.E) | Sort-Object) -join ','
                    if ($got -cne $want) { [void]$v.Add("expanded [$(Esc $got)], want [$(Esc $want)]") }
                }
                if ($null -ne $c.Focus -and -not (SEq $d.Focused $c.Focus)) { [void]$v.Add("focus $(Esc $d.Focused), want $(Esc $c.Focus)") }
                if ($null -ne $c.Mem -and $c.Mem -ge 0 -and $d.MemCount -ne $c.Mem) { [void]$v.Add("remembered roots $($d.MemCount), want $($c.Mem)") }
                foreach ($r in $d.Roots()) { if (-not (RootValid $r)) { [void]$v.Add('remembered root not absolute: ' + (Esc $r)) } }
                $note = "tree $($d.Tree) view $($d.Tmpl) rows $($d.Rows.Count) E[$(Esc ((@($d.E) | Sort-Object) -join ','))] focus $(Esc $d.Focused) mem $($d.MemCount)"
            }
            $fatal = Fatal-Win $id
            if ($fatal) { [void]$v.Add('FATAL: ' + $fatal) }
            Stop-Tc $id
            if (Test-Alive $id) { [void]$v.Add('did not exit') }
            else { $ec = ExitCodeOf $id; if ($ec -ne '0x00000000') { [void]$v.Add('exit code ' + $ec) } }
        }
        $rep = @(Take-Reports $before)
        if ($rep.Count) { [void]$v.Add('crash report: ' + ($rep -join ' ;; ')) }
        $fat = @($boxes | Where-Object { $_ -match $FatalRx })
        if ($fat.Count) { [void]$v.Add('FATAL box: ' + ($fat -join ' || ')) }
        $other = @($boxes | Where-Object { $_ -notmatch $FatalRx })
        if ($other.Count -and -not $c.WrongType) { [void]$v.Add('box: ' + ($other -join ' || ')) }
        $stored = Test-Options
        foreach ($s in $stored) { [void]$v.Add('STORED: ' + $s) }
        if ($c.After) { foreach ($s in @(& $c.After)) { [void]$v.Add($s) } }
    }
    catch { [void]$v.Add('PROBE ERROR: ' + $_.Exception.Message) }
    finally { if ($id -and (Test-Alive $id)) { Kill-Mine $id } }
    $verdict = if ($v.Count) { 'FAIL' } else { 'PASS' }
    if ($Neg -and $c.Name -eq 'S00') { $verdict = if ($v.Count) { 'PASS' } else { 'FAIL' } }
    $bx = if ($boxes.Count) { '; boxes: ' + ((@($boxes) -join ' || ') -replace '\s+', ' ') } else { '' }
    Rec $c.Name $verdict ("{0} | {1}{2}{3}" -f $c.Desc, $note, $bx, $(if ($v.Count) { ' | ' + ($v -join '; ') } else { '' })) $sw.Elapsed.TotalSeconds
}

function St([string[]]$recs) { return '1' + (($recs | ForEach-Object { '|' + $_ }) -join '') }
function Rc([string]$root, [string]$focus, [string[]]$exp) { return ($root + $US + $focus + $(if ($exp) { $US + ($exp -join $US) } else { '' })) }
# a value of exactly 'bytes' UTF-8 bytes: a valid record (a expanded) followed by an entry of filler
function Exact([int]$bytes, [string]$fill) {
    $head = '1|' + $Root + $US + $US + 'a' + $US
    $hb = $Utf8.GetByteCount($head)
    $fb = $Utf8.GetByteCount($fill)
    $n = [int][Math]::Floor(($bytes - $hb) / $fb)
    $s = $head + ($fill * $n)
    while ($Utf8.GetByteCount($s) -lt $bytes) { $s += 'x' }
    return $s
}

$Cases = New-Object System.Collections.ArrayList
function Add($h) { [void]$Cases.Add([pscustomobject]$h) }
$A = @('a', 'a\b')
# positive control: a clean value restores a, a\b and the focus
Add @{ Name = 'S00'; Desc = 'clean Tree State: a, a\b expanded, focus a\b\c'; State = (St @((Rc $Root 'a\b\c' $A))); E = $A; Focus = 'a\b\c' }
Add @{ Name = 'S01'; Desc = 'Tree State as REG_DWORD'; Write = { SetV $SubLeft 'Tree State' 5 'DWord' }; WrongType = $true; E = @() }
Add @{ Name = 'S02'; Desc = 'Tree State as REG_BINARY'; Write = { SetV $SubLeft 'Tree State' ([byte[]](0x31, 0x7C, 0x43, 0x3A, 0xFF, 0x00, 0x1F)) 'Binary' }; WrongType = $true; E = @() }
Add @{ Name = 'S03'; Desc = 'Tree State as REG_MULTI_SZ'; Write = { SetV $SubLeft 'Tree State' ([string[]]@((St @((Rc $Root '' $A))), 'x')) 'MultiString' }; WrongType = $true; E = @() }
Add @{ Name = 'S04'; Desc = 'Tree State as REG_EXPAND_SZ'; Write = { SetV $SubLeft 'Tree State' (St @((Rc $Root '' $A))) 'ExpandString' }; WrongType = $true; E = @() }
Add @{ Name = 'S05'; Desc = 'empty Tree State'; State = ''; E = @() }
Add @{ Name = 'S06'; Desc = 'Tree State "1"'; State = '1'; E = @() }
Add @{ Name = 'S07'; Desc = 'unknown version 2'; State = ('2' + (St @((Rc $Root '' $A))).Substring(1)); E = @() }
Add @{ Name = 'S08'; Desc = 'embedded NUL after a valid record'; State = ((St @((Rc $Root 'a' @('a')))) + [char]0 + '|' + (Rc $Root '' @('a2'))); E = @('a'); Focus = 'a' }
Add @{ Name = 'S09'; Desc = 'NUL inside an entry (the value ends at the NUL: a2 stays an entry)'; State = (St @((Rc $Root '' @('a', ('a2' + [char]0 + 'x'))))); E = @('a', 'a2') }
Add @{ Name = 'S10'; Desc = 'lone surrogates in entries and the focus'; State = (St @((Rc $Root ('a' + [char]0xD800) @('a', ('a2' + [char]0xDC00), ([string][char]0xDBFF))))); E = @('a') }
Add @{ Name = 'S11'; Desc = "'..' entries and a focus out of the root"; State = (St @((Rc $Root '..\outside\secret' @('..', '..\outside', 'a\..\..', '.\a', 'a\.', 'a')))); E = @('a') }
Add @{ Name = 'S12'; Desc = 'absolute paths, other drives and UNC as entries'; State = (St @((Rc $Root ($Outside + '\secret') @($Outside, 'C:\Windows', '\\?\C:\Windows', '\\localhost\C$', 'D:', '/a', 'a/b', 'a')))); E = @('a') }
Add @{ Name = 'S13'; Desc = 'the junction and the rows behind it as expanded, focus behind it'; State = (St @((Rc $Root 'junc\secret\s.txt' @('junc', 'junc\secret', 'a')))); E = @('a') }
Add @{ Name = 'S14'; Desc = 'a file named as expanded'; State = (St @((Rc $Root 'z.txt' @('z.txt', 'a\x.txt', 'a')))); E = @('a'); Focus = 'z.txt' }
Add @{ Name = 'S15'; Desc = 'two records of the root (first wins)'; State = (St @((Rc $Root '' @('a')), (Rc $Root '' @('a2')))); E = @('a') }
Add @{ Name = 'S16'; Desc = 'record spelled with a trailing backslash and in upper case'; State = (St @((Rc ($Root.ToUpperInvariant() + '\') '' @('a')))); E = $null }
Add @{ Name = 'S17'; Desc = 'truncated records: "1|", "1||||", "1|root", "1|<US><US>a"'; State = ('1|||||' + $Root + '|' + $US + $US + 'a|'); E = @() }
Add @{ Name = 'S18'; Desc = '12 records, the root last (only 10 read)'; State = (St (@(1..11 | ForEach-Object { Rc ("C:\nonexistent454\r$_") '' @('x') }) + @((Rc $Root '' @('a'))))); E = @(); Mem = 10 }
Add @{ Name = 'S19'; Desc = 'exactly the load limit (1,048,575 bytes + terminator), ASCII'; State = (Exact 1048575 'x'); E = @('a') }
Add @{ Name = 'S20'; Desc = 'one byte over the load limit, ASCII'; State = (Exact 1048576 'x'); E = @() }
Add @{ Name = 'S21'; Desc = 'exactly the load limit in 3-byte characters (UTF-16 a third of it)'; State = (Exact 1048575 ([string][char]0x20AC)); E = @('a') }
Add @{ Name = 'S22'; Desc = 'over the load limit in 3-byte characters'; State = (Exact 1048577 ([string][char]0x20AC)); E = @() }
Add @{ Name = 'S23'; Desc = '$(PortableDir) tokens in the installed edition'; State = (St @(('$(PortableDir)' + $US + $US + 'a'), (Rc $Root '' @('$(PortableDir)', 'a')))); E = @('a') }
Add @{ Name = 'S24'; Desc = 'control characters and a tab in entries'; State = (St @((Rc $Root ("a`tb") @(("a`tb"), ("a" + [char]1), 'a')))); E = @('a') }
Add @{ Name = 'S25'; Desc = 'an orphan deep entry (a\b\c without a, a\b)'; State = (St @((Rc $Root 'a\b\c\f.txt' @('a\b\c')))); E = $null }
Add @{ Name = 'S26'; Desc = '100,000 entries in one record (performance at start)'; State = (St @((Rc $Root '' (@('a') + @(1..100000 | ForEach-Object { "n$_" }))))); E = @('a') }
Add @{ Name = 'S27'; Desc = 'a separator-only root and roots "C:" and "C:x"'; State = (St @(($US + $US + 'a'), ('C:' + $US + $US + 'a'), ('C:x' + $US + $US + 'a'), (Rc $Root '' @('a')))); E = @('a') }
Add @{ Name = 'S28'; Desc = 'entry of 5,000 characters'; State = (St @((Rc $Root '' @('a', ('q' * 5000))))); E = @('a') }
# options
Add @{ Name = 'C01'; Desc = 'Tree Indent Chars 0'; Write = { SetV $SubCfg 'Tree Indent Chars' 0 'DWord' }; After = { $x = GetV $SubCfg 'Tree Indent Chars'; if ([int]$x.Value -ne 4) { 'indent stored ' + $x.Value + ', want the default 4' } } }
Add @{ Name = 'C02'; Desc = 'Tree Indent Chars 13'; Write = { SetV $SubCfg 'Tree Indent Chars' 13 'DWord' }; After = { $x = GetV $SubCfg 'Tree Indent Chars'; if ([int]$x.Value -ne 12) { 'indent stored ' + $x.Value + ', want 12' } } }
Add @{ Name = 'C03'; Desc = 'Tree Indent Chars 0xFFFFFFFF'; Write = { SetV $SubCfg 'Tree Indent Chars' ([int]-1) 'DWord' } }
Add @{ Name = 'C04'; Desc = 'Tree Indent Chars as a string'; Write = { SetV $SubCfg 'Tree Indent Chars' '8' 'String' }; WrongType = $true }
Add @{ Name = 'C05'; Desc = 'Tree Expand Limit 0'; Write = { SetV $SubCfg 'Tree Expand Limit' 0 'DWord' }; After = { $x = GetV $SubCfg 'Tree Expand Limit'; if ([int]$x.Value -ne 100) { 'limit stored ' + $x.Value + ', want 100' } } }
Add @{ Name = 'C06'; Desc = 'Tree Expand Limit 0x80000000'; Write = { SetV $SubCfg 'Tree Expand Limit' ([int]::MinValue) 'DWord' } }
Add @{ Name = 'C07'; Desc = 'Tree Expand Limit 100001'; Write = { SetV $SubCfg 'Tree Expand Limit' 100001 'DWord' }; After = { $x = GetV $SubCfg 'Tree Expand Limit'; if ([int]$x.Value -ne 100000) { 'limit stored ' + $x.Value + ', want 100000' } } }
Add @{ Name = 'C08'; Desc = 'Tree Expand Limit as REG_QWORD'; Write = { SetV $SubCfg 'Tree Expand Limit' ([long]5000) 'QWord' }; WrongType = $true }
Add @{ Name = 'C09'; Desc = 'Tree Indent Guides 7, Remember 0xFFFFFFFF, Show Excluded 2'; Write = { SetV $SubCfg 'Tree Indent Guides' 7 'DWord'; SetV $SubCfg 'Tree Remember Expansion' ([int]-1) 'DWord'; SetV $SubCfg 'Tree Show Excluded' 2 'DWord'; SetV $SubLeft 'Tree State' (St @((Rc $Root '' @('a')))) 'String' }; E = @('a') }
Add @{ Name = 'C10'; Desc = 'Tree Exclude Masks of 259 characters (fits: 260 bytes with the terminator)'; Masks = @('a2'); Write = { SetV $SubCfg 'Tree Exclude Masks' ('a2;' + ('q' * 256)) 'String' }; After = { $x = GetV $SubCfg 'Tree Exclude Masks'; if (-not ([string]$x.Value).StartsWith('a2;')) { 'masks stored ' + (Tail $x.Value 30) + ' - the value that fits was not kept' } } }
Add @{ Name = 'C11'; Desc = 'Tree Exclude Masks of 260 characters (one over: ignored, no box)'; Write = { SetV $SubCfg 'Tree Exclude Masks' ('a2;' + ('q' * 257)) 'String' } }
Add @{ Name = 'C12'; Desc = 'Tree Exclude Masks with an embedded NUL (read up to the NUL: a2 hidden)'; Masks = @('a2'); Write = { SetV $SubCfg 'Tree Exclude Masks' ('a2' + [char]0 + 'junk') 'String' } }
Add @{ Name = 'C13'; Desc = 'Tree Exclude Masks "|" and "||;"'; Write = { SetV $SubCfg 'Tree Exclude Masks' '||;' 'String' } }
Add @{ Name = 'C14'; Desc = 'Tree Exclude Masks as REG_DWORD'; Write = { SetV $SubCfg 'Tree Exclude Masks' 1 'DWord' }; WrongType = $true }
Add @{ Name = 'C15'; Desc = 'Tree Exclude Masks with 86 three-byte characters (258 bytes) - UTF-8 vs MAX_PATH'; Write = { SetV $SubCfg 'Tree Exclude Masks' (([string][char]0x20AC) * 86) 'String' } }
Add @{ Name = 'C16'; Desc = 'Tree Exclude Masks with 87 three-byte characters (261 bytes, ignored, no box)'; Write = { SetV $SubCfg 'Tree Exclude Masks' (([string][char]0x20AC) * 87) 'String' } }
# the panel's view pair
Add @{ Name = 'V01'; Desc = 'Tree 2 with View Type 2: Detailed'; Write = { SetV $SubLeft 'Tree' 2 'DWord' }; Tree = 0 }
Add @{ Name = 'V02'; Desc = 'Tree as a string'; Write = { SetV $SubLeft 'Tree' '1' 'String' }; WrongType = $true; Tree = 0 }
Add @{ Name = 'V03'; Desc = 'View Type 0 without Tree (never written)'; Write = { SetV $SubLeft 'View Type' 0 'DWord'; [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($SubLeft, $true).DeleteValue('Tree') }; Tree = -1 }
Add @{ Name = 'V04'; Desc = 'View Type 0xFFFFFFFF with Tree 1'; Write = { SetV $SubLeft 'View Type' ([int]-1) 'DWord' }; Tree = 0 }
Add @{ Name = 'V05'; Desc = 'View Type 3 with Tree 1 (an older build changed the view)'; Write = { SetV $SubLeft 'View Type' 3 'DWord' }; Tree = 0 }
# tabs
$TabW = {
    param([string]$path, $state, [string]$kind = 'String')
    SetV ($SubLeft + '\Tabs\0') 'Path' $Root 'String'; SetV ($SubLeft + '\Tabs\0') 'View Type' 2 'DWord'; SetV ($SubLeft + '\Tabs\0') 'Tree' 1 'DWord'
    SetV ($SubLeft + '\Tabs\1') 'Path' $path 'String'; SetV ($SubLeft + '\Tabs\1') 'View Type' 2 'DWord'; SetV ($SubLeft + '\Tabs\1') 'Tree' 1 'DWord'
    if ($null -ne $state) { SetV ($SubLeft + '\Tabs\1') 'Tree State' $state $kind }
    SetV $SubLeft 'Active Tab' 0 'DWord'
}
Add @{ Name = 'T01'; Desc = 'tab 1 in Tree at root2 with a clean state'; TabArgs = @($Root2, (St @((Rc $Root2 'r2a\r2b' @('r2a')))), 'String'); Tab = $true; E = @('r2a'); Focus = 'r2a\r2b' }
Add @{ Name = 'T02'; Desc = "tab 1: hostile state ('..', absolute, junction-like, NUL)"; TabArgs = @($Root2, (St @((Rc $Root2 '..\root\a' @('..', 'C:\Windows', ('r2a' + [char]0 + 'x'), 'r2a\..\..')))), 'String'); Tab = $true; E = @('r2a') }
Add @{ Name = 'T03'; Desc = 'tab 1: Tree State as REG_DWORD'; TabArgs = @($Root2, 7, 'DWord'); Tab = $true; WrongType = $true; E = @() }
Add @{ Name = 'T04'; Desc = 'tab 1: Tree State one byte over the load limit'; TabArgs = @($Root2, ((Exact 1048576 'x').Replace($Root, $Root2).Replace($US + 'a' + $US, $US + 'r2a' + $US)), 'String'); Tab = $true; E = @() }
Add @{ Name = 'T05'; Desc = 'tab 1 in Tree inside a (fake) archive: Detailed, Tree wanted, no box'; TabArgs = @(($Base + '\arch.zip'), $null, 'String'); Tab = $true; Tree = -1; WrongType = $true }
Add @{ Name = 'T06'; Desc = 'tab 1 in Tree at a folder that does not exist'; TabArgs = @(($Base + '\gone\deeper'), $null, 'String'); Tab = $true; Tree = -1; WrongType = $true }

# ---- N1: the validator rejects hostile values (negative control of Test-State) ----------------------
function Run-N1 {
    $bad = @(
        @{ K = 'String'; V = '' }, @{ K = 'String'; V = '2|C:\x' }, @{ K = 'DWord'; V = 1 },
        @{ K = 'String'; V = (St @((Rc $Root '..\x' @()))) }, @{ K = 'String'; V = (St @((Rc $Root '' @('a\..\..')))) },
        @{ K = 'String'; V = (St @((Rc $Root '' @('C:\Windows')))) }, @{ K = 'String'; V = (St @((Rc 'rel\root' '' @('a')))) },
        @{ K = 'String'; V = (St @((Rc $Root '' @('a')), (Rc $Root '' @('b')))) }, @{ K = 'String'; V = (Exact 40000 'x') },
        @{ K = 'String'; V = (St (@(1..11 | ForEach-Object { Rc "C:\r$_" '' @() }))) }, @{ K = 'String'; V = ('1|' + $Root + $US + $US + "a`tb") }
    )
    $missed = @()
    foreach ($b in $bad) { $p = Test-State ([pscustomobject]@{ Kind = $b.K; Value = $b.V }); if ($p.Count -eq 0) { $missed += (Tail ([string]$b.V) 40) } }
    $good = Test-State ([pscustomobject]@{ Kind = 'String'; Value = (St @((Rc $Root 'a\b' @('a', 'a\b')))) })
    $ok = $missed.Count -eq 0 -and $good.Count -eq 0
    Rec 'N1' (V $ok) ("validator: {0} hostile values, missed {1}{2}; a clean value: {3} problem(s)" -f $bad.Count, $missed.Count, $(if ($missed.Count) { ' [' + ($missed -join ' / ') + ']' } else { '' }), $good.Count)
}

$backup = Join-Path $env:TEMP 'tc454g4c_reg_backup.reg'
$existed = Backup-Reg $backup
Tl-Init
if ([IO.File]::Exists($TlRefuse)) { [IO.File]::Delete($TlRefuse) }
try {
    Out ("Feature 454 G4 A7 (configuration fuzz); exe {0}; {1}{2}" -f $Exe, (Get-Date -Format s), $(if ($Neg) { ' [-Neg]' } else { '' }))
    Make-Fixture
    if (-not $Only -or ($Only -split ',') -contains 'N1') { Run-N1 }
    foreach ($c in $Cases) {
        if ($Only -and ($Only -split ',') -notcontains $c.Name) { continue }
        Run-Case $c
    }
}
catch { [void]$Results.Add([pscustomobject]@{ Case = 'ERROR'; Verdict = 'FAIL'; Sec = -1 }); Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { try { if ($p -is [int] -and $p -gt 0 -and (Test-Alive $p)) { Stop-Process -Id $p -Force } } catch { } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { Remove-Fixture } catch { Out ('fixture: cannot remove: ' + $_.Exception.Message) }
    $pass = @($Results | Where-Object { $_.Verdict -eq 'PASS' }).Count; $fail = @($Results | Where-Object { $_.Verdict -ne 'PASS' }).Count
    Out ("SUMMARY: G4 A7 {0} PASS, {1} not PASS, {2:N1} min; registry restored+identical: {3}" -f $pass, $fail, $swAll.Elapsed.TotalMinutes, $restored)
    [IO.File]::WriteAllLines((Join-Path $OutDir 'out_g4cfg.txt'), [string[]]$script:Lines, (New-Object Text.UTF8Encoding($false)))
}
