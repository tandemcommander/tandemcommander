<#
.SYNOPSIS
    Feature 518: Delete to the Recycle Bin - lengths counted as Windows counts them, nothing
    destroyed without the user's Yes, the items left named afterwards.

.DESCRIPTION
    Each row starts the program on its own fixture folder under %TEMP%\tc518, selects all (842) and
    deletes (729), or drives the Find window. An item ends "bin" (gone, and the Recycle Bin holds an
    entry with its original path), "kept" (still on the disk) or "destroyed" (gone, no entry).

    The Recycle Bin operations run out of the program's process, in the system's surrogate
    (dllhost.exe): it takes a path whose short (8.3) form has up to 259 characters, at any length of
    its own (reviews 8, 9 of 518). A "deep" path below has 36 separators in folders of 8 letters
    (names with no short name: the short form is the path, about 370 characters): refused both out of
    process and in it. The system's windows are served in the program's and in dllhost's processes.

      CYR            Use Recycle Bin = all; a file in a folder of 140 Cyrillic letters (about 180
                     characters, 320 bytes)                                       -> a.txt bin
      LONGOK         all; [a file of 300 characters, a folder holding a 600-character path of 8
                     separators] (deeper than a long-path-aware process recycles, within what Explorer
                     recycles: their short forms are short)        -> both bin, no question
      NOSHORT        all; the Find window finds [a file of 262 characters in folders "qqqqqqqq.qqq"
                     (no short names: the short form is as long), b c d.txt elsewhere on C:]; the
                     question answered No       -> the deep file kept and asked about, b c d bin
      SETASIDE-NO    all; [b = folder holding a deep path, c = folder, a.txt, z.txt]; the question
                     "cannot be moved to the Recycle Bin ... delete permanently?" answered
                     No                                                           -> b kept, c a z bin
      SETASIDE-YES   the same, answered Yes                                       -> b destroyed, c a z bin
      MASKS-DEEP     Use Recycle Bin for *.txt; [b holding a deep x.txt, m.txt]; error
                     boxes skipped                -> x.txt kept, m.txt bin, the box names the Recycle Bin
      MASKS-CYR      masks; a.txt in a folder of 140 Cyrillic letters               -> a.txt bin
      MASKS-LOCKED   masks; [a.txt, l.txt held open]; the program's error box answered Skip
                     -> l kept, a bin, one box about l.txt (the system's own box not shown as well)
      LOCKED-SKIP    all; [a.txt, l.txt held open by the probe, z.txt]; the system's "file in use"
                     answered Skip (Cancel when it offers no Skip)  -> l kept, a z bin, l named after
      LOCKED-CANCEL  the same, answered Cancel                     -> l kept, a bin, no error message
      LONGMANY       all; 30 files 35 separators deep; the question answered No -> all kept, under 45 s
      FIND           all; the Find window finds [b\...deep x.txt, s.txt], Delete, the
                     question answered No                   -> x kept, s bin, one item left in the list

    The program's own boxes are answered by button id (the row's list); the system's questions in
    its progress window (DirectUI) through UI Automation by the button's name (Czech or English).
    The probe's own Recycle Bin entries are removed at the end of each row (by their original path,
    under the fixture root only). Registry exported, restored and verified. MUST run through
    tools\run_on_hidden_desktop.ps1.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [ValidateSet('fixed', 'before')][string]$Expect = 'fixed',
    [string]$Only,
    [string]$OutFile
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
if (-not ('Drv518' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Drv518
{
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    public static long SendR(IntPtr h, uint msg, long w, long l) { IntPtr r; SendMessageTimeoutW(h, msg, (IntPtr)w, (IntPtr)l, 0, 10000, out r); return r.ToInt64(); }
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern uint GetShortPathNameW(string l, System.Text.StringBuilder s, uint n);
    public static int ShortLen(string p) { var sb = new System.Text.StringBuilder(33000); uint n = GetShortPathNameW(@"\\?\" + p, sb, 33000); return n == 0 ? -1 : (int)n - 4; }
}
'@
}
$Root = $TempRoot + '\tc518'
$StartDir = $Root + '\start'
$ConfKey = 'HKCU:\Software\Tandem Commander\Settings\Configuration'
$Cyr = [string][char]0x0436
$Sid = [System.Security.Principal.WindowsIdentity]::GetCurrent().User.Value
$BinDir = $Root.Substring(0, 2) + '\$Recycle.Bin\' + $Sid

function Want([string]$c) { return (-not $Only) -or (@($Only -split ',') -contains $c) }
function MkDir2([string]$p) { [void][IO.Directory]::CreateDirectory($LP + $p) }
function MkFile([string]$p) { MkDir2 ([IO.Path]::GetDirectoryName($p)); [IO.File]::WriteAllText($LP + $p, 'x', (New-Object Text.ASCIIEncoding)) }
# a file whose full path has exactly $Units UTF-16 units below $Dir (folders of 100 letters, then the name)
function DeepFile([string]$Dir, [int]$Units, [string]$Ext = '') {
    $d = $Dir
    while ($d.Length + 1 + 150 -lt $Units) { $d += '\' + ('q' * 100) }
    $n = $Units - $d.Length - 1 - $Ext.Length
    return ($d + '\' + ('f' * $n) + $Ext)
}
# a folder whose full path has exactly $Seps separators below $Dir's drive (folders of 8 letters: no
# short names, so the short form of the path is as long as the path)
function DeepSepDir([string]$Dir, [int]$Seps) {
    $d = $Dir
    while (([regex]::Matches($d, '\\')).Count -lt $Seps) { $d += '\' + ('q' * 8) }
    return $d
}
# a file whose full path has exactly $Seps separators (deeper than the Recycle Bin takes when > 30)
function DeepSepFile([string]$Dir, [int]$Seps, [string]$Ext = '') { return ((DeepSepDir $Dir ($Seps - 1)) + '\f' + $Ext) }
function Exists([string]$p) { return [IO.File]::Exists($LP + $p) -or [IO.Directory]::Exists($LP + $p) }
# the original paths of this user's Recycle Bin entries under the fixture root ($I files, format 2)
# the network form of a local path through the administrative share: \\localhost\C$\...
function Unc-Of([string]$p) { return '\\localhost\' + $p.Substring(0, 1) + '$' + $p.Substring(2) }
function Bin-Entries {
    $r = @()
    if (-not (Test-Path -LiteralPath $BinDir)) { return $r }
    foreach ($f in @(Get-ChildItem -LiteralPath $BinDir -Force -Filter '$I*' -ErrorAction SilentlyContinue)) {
        try { $b = [IO.File]::ReadAllBytes($f.FullName) } catch { continue }
        if ($b.Length -lt 28) { continue }
        if ([BitConverter]::ToInt64($b, 0) -eq 2) { $n = [BitConverter]::ToInt32($b, 24); $p = [Text.Encoding]::Unicode.GetString($b, 28, [Math]::Max(0, ($n - 1) * 2)) }
        else { $p = [Text.Encoding]::Unicode.GetString($b, 24, $b.Length - 24).TrimEnd([char]0) }
        if ($p.StartsWith('\\?\')) { $p = $p.Substring(4) }
        if ($p.StartsWith($Root + '\', [StringComparison]::OrdinalIgnoreCase) -or $p.StartsWith((Unc-Of $Root) + '\', [StringComparison]::OrdinalIgnoreCase)) { $r += [pscustomobject]@{ Path = $p; I = $f.FullName } }
    }
    return $r
}
function Bin-Purge {
    foreach ($e in @(Bin-Entries)) {
        $r = Join-Path $BinDir ('$R' + [IO.Path]::GetFileName($e.I).Substring(2))
        if ([IO.Directory]::Exists($LP + $r)) { [IO.Directory]::Delete($LP + $r, $true) } elseif ([IO.File]::Exists($LP + $r)) { [IO.File]::Delete($LP + $r) }
        Remove-Item -LiteralPath $e.I -Force
    }
}
function State([string]$p) {
    if (Exists $p) { return 'kept' }
    foreach ($e in @(Bin-Entries)) { if ($e.Path -ieq $p) { return 'bin' } }
    return 'destroyed'
}
# UI Automation: texts and buttons of a window of the system (its progress window)
function Uia-Of([IntPtr]$H) {
    $o = [pscustomobject]@{ Text = ''; Buttons = @() }
    try {
        $el = [Windows.Automation.AutomationElement]::FromHandle($H)
        $all = $el.FindAll([Windows.Automation.TreeScope]::Descendants, [Windows.Automation.Condition]::TrueCondition)
        $t = @()
        foreach ($e in $all) {
            $n = $e.Current.Name
            if ($e.Current.ControlType -eq [Windows.Automation.ControlType]::Button) { $o.Buttons += $e }
            elseif ($n) { $t += $n }
        }
        $o.Text = ($t -join ' | ') -replace '\s+', ' '
    }
    catch { $o.Text = '<uia: ' + $_.Exception.Message + '>' }
    return $o
}
# the visible windows of the system's surrogates (dllhost.exe) on this desktop: the Recycle Bin
# operations run there (review 8 of 518)
function Surrogate-Tops {
    $r = @()
    foreach ($p in @(Get-Process dllhost -ErrorAction SilentlyContinue)) { $r += @([Drv098f]::Top([uint32]$p.Id) | Where-Object { $SystemClasses -notcontains [Drv098f]::Cls($_) }) }
    return $r
}
# serves the instance until idle: the program's boxes by button id ($Want), the system's questions
# by button name ($ShellWant); records every text
function Serve2([int]$Id, [double]$Seconds, [int[]]$Want, [string[]]$ShellWant, [IntPtr[]]$Exclude = @()) {
    $r = [pscustomobject]@{ Messages = New-Object System.Collections.ArrayList; Fatal = $null; TimedOut = $false }
    $seen = @{}; $idleSince = $null
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        if ($sw.Elapsed.TotalSeconds -gt $Seconds) { $r.TimedOut = $true; break }
        if (-not (Test-Alive $Id)) { break }
        $wins = @(@(Get-Tops $Id) + @(Surrogate-Tops) | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and $Exclude -notcontains $_ })
        if (-not $wins.Count) {
            if ($null -eq $idleSince) { $idleSince = $sw.Elapsed.TotalSeconds }
            if ($sw.Elapsed.TotalSeconds - $idleSince -gt 2.0) { break }
            Start-Sleep -Milliseconds 100; continue
        }
        $idleSince = $null
        foreach ($h in $wins) {
            if (-not [Drv098f]::IsWindow($h)) { continue }
            $cls = [Drv098f]::Cls($h)
            $key = $h.ToInt64()
            if (-not $seen.ContainsKey($key)) { $seen[$key] = $sw.Elapsed.TotalSeconds; continue }
            if ($sw.Elapsed.TotalSeconds - [double]$seen[$key] -lt 0.8) { continue }
            if ($cls -eq 'OperationStatusWindow') {
                $u = Uia-Of $h
                $pick = $u.Buttons | Where-Object { $ShellWant -contains $_.Current.Name } | Select-Object -First 1
                $ask = $u.Buttons | Where-Object { @('Ano', 'Yes', 'Ne', 'No', 'Přeskočit', 'Skip', 'Opakovat', 'Try Again') -contains $_.Current.Name }
                if (-not $ask) { continue }   # progress only
                $seen.Remove($key)
                if (-not $pick) { $pick = $u.Buttons | Where-Object { @('Zrušit', 'Cancel') -contains $_.Current.Name } | Select-Object -First 1 }
                [void]$r.Messages.Add('system: ' + (Tail $u.Text 300) + ' -> ' + $(if ($pick) { $pick.Current.Name } else { 'none' }))
                if ($pick) { try { $pick.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern).Invoke() } catch { } }
                Start-Sleep -Milliseconds 600
                continue
            }
            $d = WinDesc $h
            if ($d -match $FatalRx) { $r.Fatal = $d; return $r }
            if (-not [Drv098f]::IsWindowEnabled($h)) { continue }
            $btn = Buttons $h
            $ids = @($btn | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) })
            if (($ids.Count -eq 1 -and $ids[0] -eq 2) -or ($ids.Count -eq 0)) { continue }   # progress
            if ($ids -contains 158) { continue }   # the delete's own progress window (Minimize, Pause, Cancel)
            $seen.Remove($key)
            $pick = $btn | Where-Object { $Want -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
            [void]$r.Messages.Add($d + ' -> ' + $(if ($pick) { [Drv098f]::GetDlgCtrlID($pick) } else { 'close' }))
            if ($pick) { Click $pick } else { Close-Win $h }
            Start-Sleep -Milliseconds 500
        }
        Start-Sleep -Milliseconds 150
    }
    return $r
}
function Set-Recycle([int]$Mode) {
    Set-ItemProperty -Path $ConfKey -Name 'Use Recycle Bin' -Value $Mode -Type DWord
    Set-ItemProperty -Path $ConfKey -Name 'Use Recycle Bin For' -Value '*.txt' -Type String
}
# starts the program on $Folder, selects all, F8; returns the served result
function Delete-All([string]$Case, [string]$Folder, [int[]]$Want, [string[]]$ShellWant, [ref]$IdOut) {
    $id = Start-Tc $Folder
    $IdOut.Value = $id
    Post-Cmd (Get-Main $id) 842        # select all
    Start-Sleep -Milliseconds 500
    Post-Cmd (Get-Main $id) 729        # Delete
    return (Serve2 $id 90 $Want $ShellWant)
}
function Facts($items) { return (($items.Keys | Sort-Object | ForEach-Object { '{0}={1}' -f $_, $items[$_] }) -join ', ') }

function Row-Cyr {
    if (-not (Want 'CYR')) { return }
    $before = Reports; $id = 0
    try {
        Set-Recycle 1
        $f = $Root + '\cyr\' + ($Cyr * 140)
        MkFile ($f + '\a.txt')
        $res = Delete-All 'CYR' $f @(6, 1) @('Ano', 'Yes') ([ref]$id)
        $s = State ($f + '\a.txt')
        Row 'CYR' 'RUN' (V ($s -eq 'bin')) ("folder {0} units / {1} bytes; a.txt {2}; windows: {3}" -f $f.Length, (U8Len $f), $s, (Tail (Msgs $res) 400))
        End-Row 'CYR' $id $res.Fatal $before; $id = 0
    }
    catch { Row 'CYR' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'CYR' $id $null $before }; Bin-Purge }
}
function Row-SetAside([string]$Case, [int]$Answer) {
    if (-not (Want $Case)) { return }
    $before = Reports; $id = 0
    try {
        Set-Recycle 1
        $d = $Root + '\' + $Case.ToLower()
        $deep = DeepSepFile ($d + '\b') 36
        MkFile $deep
        MkFile ($d + '\c\c.txt'); MkFile ($d + '\a.txt'); MkFile ($d + '\z.txt')
        $res = Delete-All $Case $d @($Answer, 1) @('Ano', 'Yes') ([ref]$id)
        $st = [ordered]@{ b = (State ($d + '\b')); deep = (State $deep); c = (State ($d + '\c')); a = (State ($d + '\a.txt')); z = (State ($d + '\z.txt')) }
        $m = Msgs $res
        $asked = $m -match 'Recycle Bin'
        if ($Answer -eq 7) { $ok = $st.b -eq 'kept' -and $st.deep -eq 'kept' }
        else { $ok = $st.b -eq 'destroyed' }
        $ok = $ok -and $st.c -eq 'bin' -and $st.a -eq 'bin' -and $st.z -eq 'bin' -and $asked
        Row $Case 'RUN' (V $ok) ("deep {0} units; {1}; the program asked: {2}; windows: {3}" -f $deep.Length, (Facts $st), $asked, (Tail $m 700))
        End-Row $Case $id $res.Fatal $before; $id = 0
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $null $before }; Bin-Purge }
}
function Row-LongMany {
    # review 1 of 518 (MUST-1): one shell operation per item the system will not recycle took ~2 s
    # each - 30 files too deep for the Recycle Bin must give one question quickly, not a minute of
    # operations (35 separators: out of process the limit is 30, review 8)
    if (-not (Want 'LONGMANY')) { return }
    $before = Reports; $id = 0
    try {
        Set-Recycle 1
        $d = DeepSepDir ($Root + '\longmany') 34
        $files = @()
        for ($i = 0; $i -lt 30; $i++) {
            $f = $d + '\' + ('{0:D2}' -f $i) + ('f' * 20) + '.txt'
            MkFile $f; $files += $f
        }
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $res = Delete-All 'LONGMANY' $d @(7, 1) @('Ne', 'No') ([ref]$id)
        $secs = [math]::Round($sw.Elapsed.TotalSeconds, 1)
        $kept = @($files | Where-Object { (State $_) -eq 'kept' }).Count
        $m = Msgs $res
        $questions = ([regex]::Matches($m, 'Recycle Bin')).Count
        $ok = $kept -eq 30 -and $questions -ge 1 -and $secs -lt 45 -and -not $res.TimedOut
        Row 'LONGMANY' 'RUN' (V $ok) ("30 files of 35 separators ({0} units): kept {1}; {2} s; windows: {3}" -f $files[0].Length, $kept, $secs, (Tail $m 400))
        End-Row 'LONGMANY' $id $res.Fatal $before; $id = 0
    }
    catch { Row 'LONGMANY' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'LONGMANY' $id $null $before }; Bin-Purge }
}
function Row-SubstMany {
    # review 2 of 518 (MUST-1): a SUBST drive reports as a fixed disk, but the shell has no Recycle Bin
    # for it - 200 short files took 71 s (one operation per file, re-adding the rest each time)
    if (-not (Want 'SUBSTMANY')) { return }
    $before = Reports; $id = 0; $drive = $null
    try {
        Set-Recycle 1
        $target = $Root + '\substtarget'
        $files = @()
        for ($i = 0; $i -lt 200; $i++) { $f = $target + '\many\s' + ('{0:D4}' -f $i) + '.txt'; MkFile $f; $files += $f }
        foreach ($l in @('Q', 'P', 'O', 'N', 'M')) { if (-not (Test-Path ($l + ':\'))) { $drive = $l; break } }
        if (-not $drive) { throw 'no free drive letter for SUBST' }
        cmd /c ('subst ' + $drive + ': "' + $target + '"') | Out-Null
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $res = Delete-All 'SUBSTMANY' ($drive + ':\many') @(7, 1) @('Ne', 'No') ([ref]$id)
        $secs = [math]::Round($sw.Elapsed.TotalSeconds, 1)
        $kept = @($files | Where-Object { (State $_) -eq 'kept' }).Count
        $m = Msgs $res
        $questions = ([regex]::Matches($m, 'Recycle Bin')).Count
        $ok = $kept -eq 200 -and $questions -ge 1 -and $secs -lt 30 -and -not $res.TimedOut
        Row 'SUBSTMANY' 'RUN' (V $ok) ("200 files on SUBST {0}: kept {1}; {2} s; windows: {3}" -f $drive, $kept, $secs, (Tail $m 300))
        End-Row 'SUBSTMANY' $id $res.Fatal $before; $id = 0
    }
    catch { Row 'SUBSTMANY' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'SUBSTMANY' $id $null $before }; if ($drive) { cmd /c ('subst ' + $drive + ': /D') | Out-Null }; Bin-Purge }
}
function Row-SubstBig {
    # review 6 of 518 (MUST-1): files of 1 MB and more on a SUBST drive - the volume rule (small items
    # only) never fired: two operations per file, 250 files 104 s
    if (-not (Want 'SUBSTBIG')) { return }
    $before = Reports; $id = 0; $drive = $null
    try {
        Set-Recycle 1
        $target = $Root + '\substbig'
        $files = @()
        $block = New-Object byte[] (1100 * 1024)
        for ($i = 0; $i -lt 150; $i++) {
            $f = $target + '\many\b' + ('{0:D3}' -f $i) + '.bin'
            MkDir2 ([IO.Path]::GetDirectoryName($f)); [IO.File]::WriteAllBytes($LP + $f, $block); $files += $f
        }
        foreach ($l in @('Q', 'P', 'O', 'N', 'M')) { if (-not (Test-Path ($l + ':\'))) { $drive = $l; break } }
        if (-not $drive) { throw 'no free drive letter for SUBST' }
        cmd /c ('subst ' + $drive + ': "' + $target + '"') | Out-Null
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $res = Delete-All 'SUBSTBIG' ($drive + ':\many') @(7, 1) @('Ne', 'No') ([ref]$id)
        $secs = [math]::Round($sw.Elapsed.TotalSeconds, 1)
        $kept = @($files | Where-Object { (State $_) -eq 'kept' }).Count
        $m = Msgs $res
        $questions = ([regex]::Matches($m, 'Recycle Bin')).Count
        $ok = $kept -eq 150 -and $questions -ge 1 -and $secs -lt 30 -and -not $res.TimedOut
        Row 'SUBSTBIG' 'RUN' (V $ok) ("150 files of 1.1 MB on SUBST {0}: kept {1}; {2} s; windows: {3}" -f $drive, $kept, $secs, (Tail $m 200))
        End-Row 'SUBSTBIG' $id $res.Fatal $before; $id = 0
    }
    catch { Row 'SUBSTBIG' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'SUBSTBIG' $id $null $before }; if ($drive) { cmd /c ('subst ' + $drive + ': /D') | Out-Null }; Bin-Purge }
}
function Row-DeepMany {
    # review 7 of 518 (MUST-1): many folders each holding a path the Recycle Bin cannot take cost
    # 2N-1 shell operations, the rest of the batch handed over again each time
    if (-not (Want 'DEEPMANY')) { return }
    $before = Reports; $id = 0
    try {
        Set-Recycle 1
        $d = $Root + '\deepmany'
        $deeps = @()
        for ($i = 0; $i -lt 40; $i++) {
            $f = $d + '\p' + ('{0:D2}' -f $i)
            for ($k = 0; $k -lt 20; $k++) { MkFile ($f + '\s' + $k + '.txt') }
            $deep = DeepSepFile ($f + '\x') 36 '.txt'
            MkFile $deep; $deeps += $deep
        }
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $res = Delete-All 'DEEPMANY' $d @(7, 1) @('Ne', 'No') ([ref]$id)
        $secs = [math]::Round($sw.Elapsed.TotalSeconds, 1)
        $kept = @($deeps | Where-Object { (State $_) -eq 'kept' }).Count
        $m = Msgs $res
        $questions = ([regex]::Matches($m, 'Recycle Bin')).Count
        $ok = $kept -eq 40 -and $questions -ge 1 -and $secs -lt 20 -and -not $res.TimedOut
        Row 'DEEPMANY' 'RUN' (V $ok) ("40 folders each with a path of 36 separators: kept {0}; {1} s; windows: {2}" -f $kept, $secs, (Tail $m 200))
        End-Row 'DEEPMANY' $id $res.Fatal $before; $id = 0
    }
    catch { Row 'DEEPMANY' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'DEEPMANY' $id $null $before }; Bin-Purge }
}
function Row-LockedSkipLong {
    # review 2 of 518 (SHOULD-1): after the user skipped a file in use, a file longer than the classic
    # limit was never tried - it was reported "not deleted" without the question
    if (-not (Want 'LOCKED-SKIPLONG')) { return }
    $before = Reports; $id = 0; $fs = $null
    try {
        Set-Recycle 1
        $d = $Root + '\lockedskiplong'
        MkFile ($d + '\a.txt'); MkFile ($d + '\l.txt')
        $deep = $d + '\' + ('f' * (300 - $d.Length - 1 - 4)) + '.txt'   # 300 units, in the folder itself
        MkFile $deep
        $fs = [IO.File]::Open($LP + $d + '\l.txt', 'Open', 'Read', 'None')
        $res = Delete-All 'LOCKED-SKIPLONG' $d @(7, 1) @('Přeskočit', 'Skip') ([ref]$id)
        $fs.Close(); $fs = $null
        $st = [ordered]@{ a = (State ($d + '\a.txt')); l = (State ($d + '\l.txt')); deep = (State $deep) }
        $m = Msgs $res
        $skipped = $m -match '-> (Přeskočit|Skip)$|-> (Přeskočit|Skip) \|\|'
        $asked = $m -match 'cannot move these items to the Recycle Bin'
        # tried: recycled (out of process the shell recycles it), or set aside and asked about (in the
        # program's own process 300 units is over what the shell recycles)
        $ok = $st.a -eq 'bin' -and $st.l -eq 'kept' -and ($st.deep -eq 'bin' -or ($st.deep -eq 'kept' -and $asked)) -and $skipped
        Row 'LOCKED-SKIPLONG' 'RUN' (V $ok) ("{0}; skipped {1}; asked about the long file {2}; windows: {3}" -f (Facts $st), $skipped, $asked, (Tail $m 600))
        End-Row 'LOCKED-SKIPLONG' $id $res.Fatal $before; $id = 0
    }
    catch { Row 'LOCKED-SKIPLONG' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($fs) { $fs.Close() }; if ($id) { End-Row 'LOCKED-SKIPLONG' $id $null $before }; Bin-Purge }
}
function Row-MasksDeep {
    if (-not (Want 'MASKS-DEEP')) { return }
    $before = Reports; $id = 0
    try {
        Set-Recycle 2
        $d = $Root + '\mk1'
        $deep = DeepSepFile ($d + '\b') 36 '.txt'
        MkFile $deep; MkFile ($d + '\m.txt')
        $res = Delete-All 'MASKS-DEEP' $d @(173, 6, 1) @('Ano', 'Yes') ([ref]$id)
        $st = [ordered]@{ deep = (State $deep); m = (State ($d + '\m.txt')) }
        $m = Msgs $res
        $ok = $st.deep -eq 'kept' -and $st.m -eq 'bin' -and $m -match 'cannot move this item to the Recycle Bin'
        Row 'MASKS-DEEP' 'RUN' (V $ok) ("deep {0} units; {1}; windows: {2}" -f $deep.Length, (Facts $st), (Tail $m 700))
        End-Row 'MASKS-DEEP' $id $res.Fatal $before; $id = 0
    }
    catch { Row 'MASKS-DEEP' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'MASKS-DEEP' $id $null $before }; Bin-Purge }
}
function Row-MasksCyr {
    if (-not (Want 'MASKS-CYR')) { return }
    $before = Reports; $id = 0
    try {
        Set-Recycle 2
        $f = $Root + '\mk2\' + ($Cyr * 140)
        MkFile ($f + '\a.txt')
        $res = Delete-All 'MASKS-CYR' $f @(6, 1, 173) @('Ano', 'Yes') ([ref]$id)
        $s = State ($f + '\a.txt')
        Row 'MASKS-CYR' 'RUN' (V ($s -eq 'bin')) ("folder {0} units / {1} bytes; a.txt {2}; windows: {3}" -f $f.Length, (U8Len $f), $s, (Tail (Msgs $res) 400))
        End-Row 'MASKS-CYR' $id $res.Fatal $before; $id = 0
    }
    catch { Row 'MASKS-CYR' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'MASKS-CYR' $id $null $before }; Bin-Purge }
}
function Row-Locked([string]$Case, [string[]]$ShellWant) {
    if (-not (Want $Case)) { return }
    $before = Reports; $id = 0; $fs = $null
    try {
        Set-Recycle 1
        $d = $Root + '\' + $Case.ToLower()
        MkFile ($d + '\a.txt'); MkFile ($d + '\l.txt'); MkFile ($d + '\z.txt')
        $fs = [IO.File]::Open($LP + $d + '\l.txt', 'Open', 'Read', 'None')
        $res = Delete-All $Case $d @(6, 1) $ShellWant ([ref]$id)
        $fs.Close(); $fs = $null
        $st = [ordered]@{ a = (State ($d + '\a.txt')); l = (State ($d + '\l.txt')); z = (State ($d + '\z.txt')) }
        $m = Msgs $res
        $skipped = $m -match '-> (Přeskočit|Skip)$|-> (Přeskočit|Skip) \|\|'
        $reported = $m -match 'not deleted' -and $m -match 'l\.txt'
        $anyError = $m -match 'not deleted'
        if ($Case -eq 'LOCKED-SKIP' -and $skipped) { $ok = $st.l -eq 'kept' -and $st.a -eq 'bin' -and $st.z -eq 'bin' -and $reported }
        elseif ($Case -eq 'LOCKED-SKIP') { $ok = $st.l -eq 'kept' -and $st.a -eq 'bin' -and -not $anyError }   # the system offered no Skip: a Cancel
        else { $ok = $st.l -eq 'kept' -and $st.a -eq 'bin' -and $st.z -ne 'destroyed' -and -not $anyError }
        Row $Case 'RUN' (V $ok) ("{0}; skipped {1}; reported {2}; windows: {3}" -f (Facts $st), $skipped, $reported, (Tail $m 700))
        End-Row $Case $id $res.Fatal $before; $id = 0
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($fs) { $fs.Close() }; if ($id) { End-Row $Case $id $null $before }; Bin-Purge }
}
function Row-LongOk {
    # review 8 of 518 (MUST-1): paths deeper than a long-path-aware process recycles (259 units) but
    # within what Explorer recycles were set aside and offered for a permanent delete
    if (-not (Want 'LONGOK')) { return }
    $before = Reports; $id = 0
    try {
        Set-Recycle 1
        $d = $Root + '\longok'
        $long = $d + '\' + ('f' * (300 - $d.Length - 1 - 4)) + '.txt'   # 300 units, 2 levels below the fixture root
        MkFile $long
        $deep = DeepFile ($d + '\w') 600 '.txt'                          # 600 units in folders of 100 letters
        MkFile $deep
        $res = Delete-All 'LONGOK' $d @(7, 1) @('Ne', 'No') ([ref]$id)
        $st = [ordered]@{ long = (State $long); w = (State ($d + '\w')) }   # the deep file goes with w
        $m = Msgs $res
        $asked = $m -match 'Recycle Bin'
        $ok = $st.long -eq 'bin' -and $st.w -eq 'bin' -and -not $asked -and -not $res.TimedOut
        Row 'LONGOK' 'RUN' (V $ok) ("file {0} units / {1} separators, deep path {2} units / {3} separators; {4}; asked {5}; windows: {6}" -f $long.Length, ([regex]::Matches($long, '\\')).Count, $deep.Length, ([regex]::Matches($deep, '\\')).Count, (Facts $st), $asked, (Tail $m 400))
        End-Row 'LONGOK' $id $res.Fatal $before; $id = 0
    }
    catch { Row 'LONGOK' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'LONGOK' $id $null $before }; Bin-Purge }
}
function Row-MasksLocked {
    # review 8 of 518 (SHOULD-2): in the masks mode a file in use got the system's Retry / Skip box and
    # then the program's own box about the same file
    if (-not (Want 'MASKS-LOCKED')) { return }
    $before = Reports; $id = 0; $fs = $null
    try {
        Set-Recycle 2
        $d = $Root + '\mklocked'
        MkFile ($d + '\a.txt'); MkFile ($d + '\l.txt')
        $fs = [IO.File]::Open($LP + $d + '\l.txt', 'Open', 'Read', 'None')
        $res = Delete-All 'MASKS-LOCKED' $d @(173, 6, 1) @('Přeskočit', 'Skip') ([ref]$id)
        $fs.Close(); $fs = $null
        $st = [ordered]@{ a = (State ($d + '\a.txt')); l = (State ($d + '\l.txt')) }
        $system = @($res.Messages | Where-Object { $_ -like 'system:*' }).Count
        # the program's error box (its name field is not read by the probe; l.txt is the only error)
        $own = @($res.Messages | Where-Object { $_ -notlike 'system:*' -and $_ -match "'Error Deleting File'" }).Count
        $m = Msgs $res
        $inUse = $m -match '\(32\)'   # ERROR_SHARING_VIOLATION, in any language of the system
        $ok = $st.a -eq 'bin' -and $st.l -eq 'kept' -and $system -eq 0 -and $own -eq 1 -and $inUse -and -not $res.TimedOut
        Row 'MASKS-LOCKED' 'RUN' (V $ok) ("{0}; system boxes {1}; program error boxes {2}; the box says the file is in use {3}; windows: {4}" -f (Facts $st), $system, $own, $inUse, (Tail $m 600))
        End-Row 'MASKS-LOCKED' $id $res.Fatal $before; $id = 0
    }
    catch { Row 'MASKS-LOCKED' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($fs) { $fs.Close() }; if ($id) { End-Row 'MASKS-LOCKED' $id $null $before }; Bin-Purge }
}
function Row-NoShort {
    # review 9 of 518 (MUST-1): a file refused alone at 262 characters with no short names (its short
    # form as long) but within "30 separators" made the whole drive "take nothing into the Recycle
    # Bin" - the other C: files were offered for a permanent delete
    if (-not (Want 'NOSHORT')) { return }
    $before = Reports; $id = 0
    try {
        Set-Recycle 1
        $n = $Root + '\nos'
        $o = $Root + '\nos2'
        # 262 units of 8.3 names only (no short names): folders 'qqqqqqqq.qqq', padding folders of at
        # most 8 letters, the file 'ffffffff.txt'
        $d = $n
        while ($d.Length + 13 -le 249 - 2) { $d += '\' + 'qqqqqqqq.qqq' }
        while ($d.Length -lt 249) {
            $rem = 249 - $d.Length
            $k = [Math]::Min(8, $rem - 1)
            if ($rem - ($k + 1) -eq 1) { $k-- }
            $d += '\' + ('p' * $k)
        }
        $deep = $d + '\ffffffff.txt'
        MkFile $deep
        $others = @(($o + '\b.txt'), ($o + '\c.txt'), ($o + '\d.txt'))
        foreach ($f in $others) { MkFile $f }
        $short = [Drv518]::ShortLen($deep)
        if ($short -le 259) { Row 'NOSHORT' 'RUN' 'NOT DRIVEN' ("the short form of the deep file has {0} units (names got short names)" -f $short); return }
        $id = Start-Tc $Root
        $find = Open-ByCmd $id 741 10
        if ($find -eq [IntPtr]::Zero) { throw 'Find (741) opened no window' }
        [void][Drv098f]::SetText((Find-Ctl $find 2505), '*.txt', 5000)
        [void][Drv098f]::SetText((Find-Ctl $find 2501), ($n + ';' + $o), 5000)
        $lv = @([Drv098f]::Kids($find) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2510 }) | Select-Object -First 1
        Post-Cmd $find 1   # Find Now
        $count = -1; $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 20) { Start-Sleep -Milliseconds 300; $count = [int][Drv518]::SendR($lv, 0x1004, 0, 0); if ($count -ge 4 -and $sw.Elapsed.TotalSeconds -gt 2) { break } }
        Post-Cmd $find 2231   # select all
        Start-Sleep -Milliseconds 400
        Post-Cmd $find 2282   # Delete
        $res = Serve2 $id 90 @(7, 1) @('Ne', 'No') @($find)
        $inBin = @($others | Where-Object { (State $_) -eq 'bin' }).Count
        $st = State $deep
        $m = Msgs $res
        $othersAsked = $m -match 'nos2'
        $ok = $count -eq 4 -and $inBin -eq 3 -and $st -eq 'kept' -and $m -match 'Recycle Bin' -and -not $othersAsked -and -not $res.TimedOut
        Row 'NOSHORT' 'RUN' (V $ok) ("deep file {0} units, short form {1}, {2} separators: {3}; others in the bin {4} of 3; others asked about {5}; windows: {6}" -f $deep.Length, $short, ([regex]::Matches($deep, '\\')).Count, $st, $inBin, $othersAsked, (Tail $m 300))
        Close-Win $find; Start-Sleep -Milliseconds 500
        End-Row 'NOSHORT' $id $res.Fatal $before; $id = 0
    }
    catch { Row 'NOSHORT' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'NOSHORT' $id $null $before }; Bin-Purge }
}
function Row-Find {
    if (-not (Want 'FIND')) { return }
    $before = Reports; $id = 0
    try {
        Set-Recycle 1
        $d = $Root + '\fd'
        $deep = DeepSepFile ($d + '\b') 36 '.txt'
        MkFile $deep; MkFile ($d + '\s.txt')
        $id = Start-Tc $d
        $find = Open-ByCmd $id 741 10
        if ($find -eq [IntPtr]::Zero) { throw 'Find (741) opened no window' }
        [void][Drv098f]::SetText((Find-Ctl $find 2505), '*.txt', 5000)
        [void][Drv098f]::SetText((Find-Ctl $find 2501), $d, 5000)
        $lv = @([Drv098f]::Kids($find) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2510 }) | Select-Object -First 1
        Post-Cmd $find 1   # Find Now
        $count = -1; $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 20) { Start-Sleep -Milliseconds 300; $count = [int][Drv518]::SendR($lv, 0x1004, 0, 0); if ($count -ge 2 -and $sw.Elapsed.TotalSeconds -gt 2) { break } }
        Post-Cmd $find 2231   # select all
        Start-Sleep -Milliseconds 400
        Post-Cmd $find 2282   # Delete
        $res = Serve2 $id 90 @(7, 1) @('Ne', 'No') @($find)
        Start-Sleep -Milliseconds 500
        $after = [int][Drv518]::SendR($lv, 0x1004, 0, 0)
        $st = [ordered]@{ deep = (State $deep); s = (State ($d + '\s.txt')) }
        $m = Msgs $res
        $ok = $count -eq 2 -and $st.deep -eq 'kept' -and $st.s -eq 'bin' -and $after -eq 1 -and $m -match 'Recycle Bin'
        Row 'FIND' 'RUN' (V $ok) ("found {0}, left in the list {1}; {2}; windows: {3}" -f $count, $after, (Facts $st), (Tail $m 700))
        Close-Win $find; Start-Sleep -Milliseconds 500
        End-Row 'FIND' $id $res.Fatal $before; $id = 0
    }
    catch { Row 'FIND' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'FIND' $id $null $before }; Bin-Purge }
}

function Row-MixedVol {
    # review 3 of 518 (MUST-1): in the Find window, 100 files of C: followed by one file of a SUBST
    # drive (no Recycle Bin) - the SUBST file made the shell refuse the first item of every batch:
    # one operation per item. Now a batch per volume: the C: files are recycled, the SUBST file is asked about.
    if (-not (Want 'MIXEDVOL')) { return }
    $before = Reports; $id = 0; $drive = $null
    try {
        Set-Recycle 1
        $c = $Root + '\mixedc'
        $q = $Root + '\mixedq'
        $files = @()
        for ($i = 0; $i -lt 100; $i++) { $f = $c + '\m' + ('{0:D3}' -f $i) + '.txt'; MkFile $f; $files += $f }
        MkFile ($q + '\mzone.txt')
        foreach ($l in @('Q', 'P', 'O', 'N', 'M')) { if (-not (Test-Path ($l + ':\'))) { $drive = $l; break } }
        if (-not $drive) { throw 'no free drive letter for SUBST' }
        cmd /c ('subst ' + $drive + ': "' + $q + '"') | Out-Null
        $id = Start-Tc $c
        $find = Open-ByCmd $id 741 10
        if ($find -eq [IntPtr]::Zero) { throw 'Find (741) opened no window' }
        [void][Drv098f]::SetText((Find-Ctl $find 2505), 'm*.txt', 5000)
        [void][Drv098f]::SetText((Find-Ctl $find 2501), ($c + ';' + $drive + ':\'), 5000)
        $lv = @([Drv098f]::Kids($find) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2510 }) | Select-Object -First 1
        Post-Cmd $find 1   # Find Now
        $count = -1; $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 30) { Start-Sleep -Milliseconds 300; $count = [int][Drv518]::SendR($lv, 0x1004, 0, 0); if ($count -ge 101 -and $sw.Elapsed.TotalSeconds -gt 2) { break } }
        Post-Cmd $find 2231   # select all
        Start-Sleep -Milliseconds 400
        $sw = [Diagnostics.Stopwatch]::StartNew()
        Post-Cmd $find 2282   # Delete
        $res = Serve2 $id 90 @(7, 1) @('Ne', 'No') @($find)
        $secs = [math]::Round($sw.Elapsed.TotalSeconds, 1)
        $inBin = @($files | Where-Object { (State $_) -eq 'bin' }).Count
        $zone = State ($q + '\mzone.txt')
        $m = Msgs $res
        $ok = $count -eq 101 -and $inBin -eq 100 -and $zone -eq 'kept' -and $m -match 'Recycle Bin' -and $secs -lt 30 -and -not $res.TimedOut
        Row 'MIXEDVOL' 'RUN' (V $ok) ("found {0}; C: files in the bin {1} of 100; SUBST file {2}; {3} s; windows: {4}" -f $count, $inBin, $zone, $secs, (Tail $m 300))
        Close-Win $find; Start-Sleep -Milliseconds 500
        End-Row 'MIXEDVOL' $id $res.Fatal $before; $id = 0
    }
    catch { Row 'MIXEDVOL' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'MIXEDVOL' $id $null $before }; if ($drive) { cmd /c ('subst ' + $drive + ': /D') | Out-Null }; Bin-Purge }
}

function Row-LinkNet {
    # review 4 of 518 (MUST-1): a link on C: to a network folder was set aside as "no Recycle Bin"
    # (the drive type of what it points to); Windows recycles the link itself
    if (-not (Want 'LINKNET')) { return }
    $before = Reports; $id = 0
    try {
        Set-Recycle 1
        $d = $Root + '\linknet'
        $tgt = $Root + '\linktgt'
        MkFile ($d + '\a.txt'); MkFile ($tgt + '\t.txt')
        $link = $d + '\netlink'
        $out = cmd /c ('mklink /D "' + $link + '" "' + (Unc-Of $tgt) + '"') 2>&1
        if (-not [IO.Directory]::Exists($LP + $link)) { Row 'LINKNET' 'RUN' 'NOT DRIVEN' ('mklink failed: ' + ($out -join ' ')); return }
        $res = Delete-All 'LINKNET' $d @(7, 1) @('Ne', 'No') ([ref]$id)
        $linkState = if ([IO.Directory]::Exists($LP + $link) -or [IO.File]::Exists($LP + $link)) { 'kept' } elseif (@(Bin-Entries | Where-Object { $_.Path -ieq $link }).Count -gt 0) { 'bin' } else { 'destroyed' }
        $st = [ordered]@{ a = (State ($d + '\a.txt')); link = $linkState; target = (State ($tgt + '\t.txt')) }
        $m = Msgs $res
        $asked = $m -match 'cannot move these items to the Recycle Bin'
        $ok = $st.a -eq 'bin' -and $st.link -eq 'bin' -and $st.target -eq 'kept' -and -not $asked
        Row 'LINKNET' 'RUN' (V $ok) ("{0}; asked {1}; windows: {2}" -f (Facts $st), $asked, (Tail $m 400))
        End-Row 'LINKNET' $id $res.Fatal $before; $id = 0
    }
    catch { Row 'LINKNET' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'LINKNET' $id $null $before }; Bin-Purge }
}
function Row-NetMany {
    # review 4 of 518 (SHOULD-1): network items are no longer set aside up front - the shell decides,
    # and after one refusal the rest of the share is set aside (no operation per item)
    if (-not (Want 'NETMANY')) { return }
    $before = Reports; $id = 0
    try {
        Set-Recycle 1
        $d = $Root + '\netmany'
        $files = @()
        for ($i = 0; $i -lt 30; $i++) { $f = $d + '\n' + ('{0:D2}' -f $i) + '.txt'; MkFile $f; $files += $f }
        if (-not (Test-Path -LiteralPath (Unc-Of $d))) { Row 'NETMANY' 'RUN' 'NOT DRIVEN' ('no access to ' + (Unc-Of $d)); return }
        $id = Start-Tc $Root
        $find = Open-ByCmd $id 741 10
        if ($find -eq [IntPtr]::Zero) { throw 'Find (741) opened no window' }
        [void][Drv098f]::SetText((Find-Ctl $find 2505), 'n*.txt', 5000)
        [void][Drv098f]::SetText((Find-Ctl $find 2501), (Unc-Of $d), 5000)
        $lv = @([Drv098f]::Kids($find) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2510 }) | Select-Object -First 1
        Post-Cmd $find 1   # Find Now
        $count = -1; $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 30) { Start-Sleep -Milliseconds 300; $count = [int][Drv518]::SendR($lv, 0x1004, 0, 0); if ($count -ge 30 -and $sw.Elapsed.TotalSeconds -gt 2) { break } }
        Post-Cmd $find 2231   # select all
        Start-Sleep -Milliseconds 400
        $sw = [Diagnostics.Stopwatch]::StartNew()
        Post-Cmd $find 2282   # Delete
        $res = Serve2 $id 90 @(7, 1) @('Ne', 'No') @($find)
        $secs = [math]::Round($sw.Elapsed.TotalSeconds, 1)
        $kept = @($files | Where-Object { Exists $_ }).Count
        $inBin = @(Bin-Entries | Where-Object { $_.Path -like ((Unc-Of $d) + '\*') }).Count
        $m = Msgs $res
        $asked = $m -match 'cannot move these items to the Recycle Bin'
        # either the system recycles them (a share with a Recycle Bin) or one question about all of them
        $ok = $count -eq 30 -and $secs -lt 30 -and -not $res.TimedOut -and (($kept -eq 30 -and $asked) -or ($kept -eq 0 -and $inBin -eq 30))
        Row 'NETMANY' 'RUN' (V $ok) ("found {0}; kept {1}; in the bin {2}; asked {3}; {4} s; windows: {5}" -f $count, $kept, $inBin, $asked, $secs, (Tail $m 300))
        Close-Win $find; Start-Sleep -Milliseconds 500
        End-Row 'NETMANY' $id $res.Fatal $before; $id = 0
    }
    catch { Row 'NETMANY' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'NETMANY' $id $null $before }; Bin-Purge }
}

function Row-LinkVol {
    # review 5 of 518 (MUST-1): in the Find window a file reached through a link on C: to a network
    # folder (found first) was refused, and the volume rule then set every C: item aside
    if (-not (Want 'LINKVOL')) { return }
    $before = Reports; $id = 0
    try {
        Set-Recycle 1
        $c = $Root + '\linkvol'
        $lv2 = $Root + '\lv2'
        $tgt = $Root + '\linkvoltgt'
        $files = @()
        for ($i = 0; $i -lt 20; $i++) { $f = $c + '\c' + ('{0:D2}' -f $i) + '.txt'; MkFile $f; $files += $f }
        MkFile ($tgt + '\t.txt'); MkDir2 $lv2
        $link = $lv2 + '\a_ln'
        $out = cmd /c ('mklink /D "' + $link + '" "' + (Unc-Of $tgt) + '"') 2>&1
        if (-not [IO.Directory]::Exists($LP + $link)) { Row 'LINKVOL' 'RUN' 'NOT DRIVEN' ('mklink failed: ' + ($out -join ' ')); return }
        $id = Start-Tc $c
        $find = Open-ByCmd $id 741 10
        if ($find -eq [IntPtr]::Zero) { throw 'Find (741) opened no window' }
        [void][Drv098f]::SetText((Find-Ctl $find 2505), '*.txt', 5000)
        [void][Drv098f]::SetText((Find-Ctl $find 2501), ($lv2 + ';' + $c), 5000)
        $lv = @([Drv098f]::Kids($find) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2510 }) | Select-Object -First 1
        Post-Cmd $find 1   # Find Now
        $count = -1; $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 30) { Start-Sleep -Milliseconds 300; $count = [int][Drv518]::SendR($lv, 0x1004, 0, 0); if ($count -ge 21 -and $sw.Elapsed.TotalSeconds -gt 2) { break } }
        Post-Cmd $find 2231   # select all
        Start-Sleep -Milliseconds 400
        Post-Cmd $find 2282   # Delete
        $res = Serve2 $id 90 @(7, 1) @('Ne', 'No') @($find)
        $inBin = @($files | Where-Object { (State $_) -eq 'bin' }).Count
        $t = if (Exists ($tgt + '\t.txt')) { 'kept' } else { 'gone' }
        $m = Msgs $res
        $cAsked = $m -match 'c\d\d\.txt'
        $ok = $count -eq 21 -and $inBin -eq 20 -and $t -eq 'kept' -and -not $cAsked -and -not $res.TimedOut
        Row 'LINKVOL' 'RUN' (V $ok) ("found {0}; C: files in the bin {1} of 20; t.txt {2}; C: files asked about {3}; windows: {4}" -f $count, $inBin, $t, $cAsked, (Tail $m 300))
        Close-Win $find; Start-Sleep -Milliseconds 500
        End-Row 'LINKVOL' $id $res.Fatal $before; $id = 0
    }
    catch { Row 'LINKVOL' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'LINKVOL' $id $null $before }; Bin-Purge }
}

$backup = Join-Path $env:TEMP 'tc518_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    MkDir2 $StartDir
    Set-Config
    Out ("rb518_probe (feature 518), expect: {0}" -f $Expect)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; Recycle Bin entries of the fixture before: {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, @(Bin-Entries).Count)
    Out ''
    Row-Cyr
    Row-LongOk
    Row-SetAside 'SETASIDE-NO' 7
    Row-SetAside 'SETASIDE-YES' 6
    Row-LongMany
    Row-DeepMany
    Row-SubstMany
    Row-SubstBig
    Row-MasksDeep
    Row-MasksCyr
    Row-MasksLocked
    Row-Locked 'LOCKED-SKIP' @('Přeskočit', 'Skip')
    Row-Locked 'LOCKED-CANCEL' @('Zrušit', 'Cancel')
    Row-LockedSkipLong
    Row-Find
    Row-NoShort
    Row-MixedVol
    Row-LinkNet
    Row-NetMany
    Row-LinkVol
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { Bin-Purge } catch { Out ('Recycle Bin: ' + $_.Exception.Message) }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; Recycle Bin entries of the fixture left: {5}; registry restored+identical: {6}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), @(Bin-Entries).Count, $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.UTF8Encoding($true))) }
}
if ($Expect -eq 'before') { exit 0 }
exit $nf
