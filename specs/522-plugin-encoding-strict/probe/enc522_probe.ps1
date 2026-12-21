<#
.SYNOPSIS
    Feature 522 (backlog item plugin-encoding-scan-strict-in-build): the encoding defects of the shipped
    plug-ins that the plug-in scan reports - names with an unpaired surrogate inside ISO (HFS+, Joliet) and
    TAR images, the Renamer preview, DB Viewer's field length.

.DESCRIPTION
    Fixtures: mkimg522.sh (WSL xorriso) makes ISO images with ASCII placeholders, img522.py patches them to
    the lone surrogate and writes the TAR and the DBF (see their headers).
    Unpack rows (left panel = <row>\src holding the archive, Home, End, Alt+F9 (851), target field (210)
    = <row>\tgt, OK; windows are answered and recorded; PASS needs no window at all):
      (the HFS+ rows accept the box "Cannot read sector #00000020." that every xorriso hybrid gives at the
      open - recorded by feature 322, not this feature's subject)
      U-HFS0, U-JOLIET0  controls: the unpatched seeds (placeholder names) unpack as they are
      U-HFS     hfs.iso: a file named Lone<U+D800>.txt with content H1 is extracted (in the HFS part's
                folder); before: Lone<U+FFFD>.txt (the lenient conversion)
      U-JOLIET  jol.iso: a file named a<U+D800><U+010D>.txt with content J1; before: the name re-read in
                the code page (EnsureU8Name's strict probe)
      U-TAR     t.tar: a<U+D800><U+010D>.txt (T1), b<U+00E9>.txt (T2), cp + the code page's reading of
                byte E8 + .txt (T3) - exactly these three files; before: T1 under a code-page name
    R-RENAMER   a folder holding Lone<U+D800>.txt; select all, Ctrl+Shift+R (key state set, no real key),
                the preview list (control 104) read with LVM_GETITEMTEXTW as raw UTF-16 units: the old
                name column (0) is the name exactly; the new name column (1) is reported. Before: mojibake
    D-DBVIEW    f.dbf (FoxPro, LONGTXT = a character field of 1024 bytes); View (742, F3) opens DB Viewer, its
                Fields command (10002) the Columns dialog; the length cell of LONGTXT (row 0, column 2)
                must start with 1 <the locale's thousands separator> 024 and hold no U+00C2 / U+FFFD.
                Before (separator U+00A0): "1<U+00C2><U+00A0>024 ...". NOT DRIVEN when the user locale's
                separator is ASCII (the defect cannot show).
    Every row also ends with END: the program exits normally, no bug report, no stray window.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII. Built on specs\381-uncab-wtf8-name\probe\cab381_probe.ps1 and
    specs\104-plugin-unicode-names\probe\plugnames_probe.ps1 (Renamer, modifier keys).
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Lib,
    [string]$Py
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -eq $_ }).Count -gt 0) }

$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
$Specs = Join-Path $PSScriptRoot '..\..'
if (-not $Lib) { $Lib = Join-Path $Specs '098-long-path-overruns\probe\fix_probe_lib.ps1' }
if (-not $Py) { $Py = Join-Path $Here 'img522.py' }
. $Lib
# review of 522: the probes share the product's registry key with the maintainer's own copy - a copy that
# shares the key (every one but the portable edition, tc512_foreign.ps1) refuses the start, is looked for
# before every row and before the restore; one that appears aborts the probe and leaves the key and the
# backup alone (restore by hand, or run again, when it has ended)
. (Join-Path $Specs '512-dark-program-wide\probe\tc512_foreign.ps1')
if (@(Get-Tc512KeyCopies).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$script:Foreign = $false
function Assert-NoForeign {
    foreach ($p in @(Get-Tc512KeyCopies)) {
        if (@($Started) -notcontains $p.Id) {
            $script:Foreign = $true
            throw ("FOREIGN: a tandemcommander.exe the probe did not start runs (pid {0})" -f $p.Id)
        }
    }
}
$Root = $TempRoot + '\tc522'
$StartDir = $Root + '\start'

if (-not ('Drv522' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Threading;
public static class Drv522
{
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool attach);
    [DllImport("user32.dll")] static extern bool GetKeyboardState(byte[] k);
    [DllImport("user32.dll")] static extern bool SetKeyboardState(byte[] k);
    [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr VirtualAllocEx(IntPtr p, IntPtr a, UIntPtr size, uint type, uint protect);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool VirtualFreeEx(IntPtr p, IntPtr a, UIntPtr size, uint type);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool WriteProcessMemory(IntPtr p, IntPtr a, byte[] b, int n, out IntPtr w);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool ReadProcessMemory(IntPtr p, IntPtr a, byte[] b, int n, out IntPtr r);
    public static long SendR(IntPtr h, uint msg, long w, long l)
    {
        IntPtr r; if (SendMessageTimeoutW(h, msg, (IntPtr)w, (IntPtr)l, 0, 5000, out r) == IntPtr.Zero) return -999; return r.ToInt64();
    }
    // a key with modifiers (bit 1 Ctrl, bit 2 Shift): the key-state table of the target thread is set,
    // no real key press (the method of features 100 / 102 / 104)
    public static string ModKey(IntPtr target, int vk, int mods)
    {
        uint pid; uint tid = GetWindowThreadProcessId(target, out pid);
        uint me = GetCurrentThreadId();
        if (!AttachThreadInput(me, tid, true)) return "AttachThreadInput failed " + Marshal.GetLastWin32Error();
        var saved = new byte[256]; GetKeyboardState(saved);
        try
        {
            var k = (byte[])saved.Clone();
            if ((mods & 2) != 0) { k[0x10] = k[0xA0] = 0x80; }
            if ((mods & 1) != 0) { k[0x11] = k[0xA2] = 0x80; }
            if (!SetKeyboardState(k)) return "SetKeyboardState failed";
            PostMessageW(target, 0x0100, (IntPtr)vk, (IntPtr)1);
            IntPtr r; SendMessageTimeoutW(target, 0, IntPtr.Zero, IntPtr.Zero, 0, 3000, out r);
            Thread.Sleep(300);
            return "ok";
        }
        finally
        {
            SetKeyboardState(saved);
            PostMessageW(target, 0x0101, (IntPtr)vk, unchecked((IntPtr)0xC0000001));
            AttachThreadInput(me, tid, false);
        }
    }
    // the text of a list view cell of another process as raw UTF-16 units (a lone surrogate stays as it
    // is - Encoding.Unicode would turn it into U+FFFD); LVM_GETITEMTEXTW, x64 LVITEMW layout
    public static string Cell(IntPtr lv, int item, int sub)
    {
        uint pid; GetWindowThreadProcessId(lv, out pid);
        IntPtr hp = OpenProcess(0x0008 | 0x0010 | 0x0020 | 0x0400, false, pid);
        if (hp == IntPtr.Zero) return null;
        try
        {
            const int lvSize = 128, cch = 4096;
            IntPtr mem = VirtualAllocEx(hp, IntPtr.Zero, (UIntPtr)(uint)(lvSize + cch * 2), 0x3000, 0x04);
            if (mem == IntPtr.Zero) return null;
            try
            {
                var lvi = new byte[lvSize];
                BitConverter.GetBytes(1).CopyTo(lvi, 0);
                BitConverter.GetBytes(item).CopyTo(lvi, 4);
                BitConverter.GetBytes(sub).CopyTo(lvi, 8);
                long textPtr = mem.ToInt64() + lvSize;
                BitConverter.GetBytes(textPtr).CopyTo(lvi, 24);
                BitConverter.GetBytes(cch).CopyTo(lvi, 32);
                IntPtr w;
                if (!WriteProcessMemory(hp, mem, lvi, lvSize, out w)) return null;
                IntPtr r;
                if (SendMessageTimeoutW(lv, 0x1073, (IntPtr)item, mem, 0, 5000, out r) == IntPtr.Zero) return null;
                var buf = new byte[cch * 2];
                IntPtr rd;
                if (!ReadProcessMemory(hp, (IntPtr)textPtr, buf, buf.Length, out rd)) return null;
                var chars = new char[cch];
                Buffer.BlockCopy(buf, 0, chars, 0, buf.Length);
                int n = Array.IndexOf(chars, '\0'); if (n < 0) n = cch;
                return new string(chars, 0, n);
            }
            finally { VirtualFreeEx(hp, mem, UIntPtr.Zero, 0x8000); }
        }
        finally { CloseHandle(hp); }
    }
}
'@
}

function WslPath([string]$p) { return ('/mnt/' + $p.Substring(0, 1).ToLower() + $p.Substring(2).Replace('\', '/')) }
function Tgt-Files([string]$Tgt) {
    if (-not [IO.Directory]::Exists($LP + $Tgt)) { return @() }
    $base = ($LP + $Tgt + '\')
    return @([IO.Directory]::GetFiles($LP + $Tgt, '*', [IO.SearchOption]::AllDirectories) | ForEach-Object { $_.Substring($base.Length).Replace('\', '/') } | Sort-Object)
}
function Content([string]$Tgt, [string]$Rel) { try { return [IO.File]::ReadAllText($LP + $Tgt + '\' + $Rel.Replace('/', '\'), (New-Object Text.ASCIIEncoding)) } catch { return '<none>' } }
function Base([string]$Rel) { $i = $Rel.LastIndexOf('/'); if ($i -ge 0) { return $Rel.Substring($i + 1) } else { return $Rel } }
function Set-Field([IntPtr]$Dlg, [int]$CtlId, [string]$Text) {
    $f = Find-Ctl $Dlg $CtlId
    if ($f -eq [IntPtr]::Zero) { throw "field $CtlId not found" }
    [void][Drv098f]::SetText($f, $Text, 5000)
    if ([Drv098f]::GetText($f, 5000) -cne $Text) { throw "field $CtlId did not take the text" }
}
function Sync([int]$Id) { [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000) }
function Kid([IntPtr]$Dlg, [int]$CtlId, [string]$Cls) { return @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId -and ((-not $Cls) -or [Drv098f]::Cls($_) -eq $Cls) }) | Select-Object -First 1 }

# $Want: base name -> content. Every wanted file must be present (by base name, ordinal, exact units)
# with its content; with $Exact the tree holds no other file. @(ok, facts)
function Check-Files([string]$Tgt, $Want, [switch]$Exact) {
    $files = @(Tgt-Files $Tgt)
    $f = ('files {0}: {1}' -f $files.Count, ((@($files | ForEach-Object { Esc $_ })) -join ', '))
    $missing = @()
    foreach ($k in $Want.Keys) {
        $hit = @($files | Where-Object { (Base $_) -ceq $k } | Where-Object { (Content $Tgt $_) -ceq $Want[$k] })
        if (-not $hit.Count) { $missing += $k }
    }
    $ok = ($missing.Count -eq 0) -and ((-not $Exact) -or $files.Count -eq $Want.Count)
    if ($missing.Count) { $f += ('; missing (name + content): ' + ((@($missing | ForEach-Object { Esc $_ })) -join ', ')) }
    return @($ok, $f)
}

function New-Row([string]$Case, [string]$Seed, [string]$Name) {
    $d = $Root + '\' + $Case; NewDir ($d + '\src'); NewDir ($d + '\tgt')
    $a = $d + '\src\' + $Name; [IO.File]::Copy($Seed, $LP + $a)
    if (-not $a.StartsWith($Root + '\')) { throw ('path outside the fixture: ' + $a) }
    return $d
}

function Unpack-Row([string]$Case, [string]$Seed, [string]$Name, $Want, [switch]$Exact, [string]$Allow) {
    if (-not (Want $Case)) { return }
    if (-not [IO.File]::Exists($Seed)) { Row $Case 'RUN' 'NOT DRIVEN' ('no fixture ' + $Seed); return }
    $id = 0; $fatal = $null; $before = Reports
    try {
        $d = New-Row $Case $Seed $Name; $tgt = $d + '\tgt'
        if (-not $tgt.StartsWith($Root + '\')) { throw ('path outside the fixture: ' + $tgt) }
        $id = Start-Tc ($d + '\src')
        Key $id 0x24; Key $id 0x23
        Start-Sleep -Milliseconds 500
        $dlg = Open-ByCmd $id 851 15
        if ($dlg -eq [IntPtr]::Zero) { throw 'Unpack (851) opened no window' }
        if ([Drv098f]::Txt($dlg) -ne 'Unpack') { throw ("851 opened '{0}', not the Unpack dialog" -f [Drv098f]::Txt($dlg)) }
        Start-Sleep -Milliseconds 400
        Set-Field $dlg 210 $tgt
        Click-Ok $dlg
        Start-Sleep -Milliseconds 800
        $r = Serve $id 60 @(1, 6)
        $msgs = Msgs $r
        $fatal = $r.Fatal; if (-not $fatal) { $fatal = Fatal-Win $id }
        End-Row $Case $id $fatal $before; $id = 0
        $c = Check-Files $tgt $Want -Exact:$Exact
        $all = @(($msgs -split ' \|\| ') | Where-Object { $_ -ne 'no window' } | Where-Object { (-not $Allow) -or ($_ -notmatch $Allow) })
        $ok = $c[0] -and (-not $fatal) -and ($all.Count -eq 0)
        Row $Case 'RUN' (V $ok) ('{0}; files ok: {1}; fatal: {2}; windows: {3}' -f $c[1], $c[0], (Tail ([string]$fatal) 300), (Tail $msgs 500))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

function Close-Plugin-Windows([int]$Id) {
    foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }
    Start-Sleep -Milliseconds 1000
    foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }
    Start-Sleep -Milliseconds 800
}

function Renamer-Row([string]$Case, [string]$Name) {
    if (-not (Want $Case)) { return }
    $id = 0; $fatal = $null; $before = Reports
    try {
        $d = $Root + '\' + $Case; NewDir $d
        [IO.File]::WriteAllText($LP + $d + '\' + $Name, 'R1', (New-Object Text.ASCIIEncoding))
        if (-not [IO.File]::Exists($LP + $d + '\' + $Name)) { throw 'the fixture file was not created' }
        $id = Start-Tc $d
        $known = Get-Tops $id
        Post-Cmd (Get-Main $id) 842   # select all
        Start-Sleep -Milliseconds 400; Sync $id
        $k = [Drv522]::ModKey((Get-LeftList $id), 0x52, 3)   # Ctrl+Shift+R
        $dlg = [IntPtr]::Zero
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 15) {
            $dlg = @(Get-Tops $id | Where-Object { $known -notcontains $_ -and [Drv098f]::Cls($_) -eq '#32770' -and (Kid $_ 104 $null) }) | Select-Object -First 1
            if ($dlg) { break }
            Start-Sleep -Milliseconds 200
        }
        if (-not $dlg) { throw ('the Renamer did not open (key: ' + $k + ')') }
        Start-Sleep -Milliseconds 2500   # the preview fills on idle
        $lv = Kid $dlg 104 $null
        $n = [Drv522]::SendR($lv, 0x1004, 0, 0)
        $old = [Drv522]::Cell($lv, 0, 0); $new = [Drv522]::Cell($lv, 0, 1)
        Close-Plugin-Windows $id
        $fatal = Fatal-Win $id
        End-Row $Case $id $fatal $before; $id = 0
        $ok = ($n -eq 1) -and ($old -ceq $Name) -and (-not $fatal)
        Row $Case 'RUN' (V $ok) ('items {0}; old name {1} (want {2}); new name {3}' -f $n, (Esc $old), (Esc $Name), (Esc $new))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

function DbView-Row([string]$Case, [string]$Seed) {
    if (-not (Want $Case)) { return }
    $sep = [Globalization.CultureInfo]::CurrentCulture.NumberFormat.NumberGroupSeparator
    if ($sep.Length -eq 1 -and [int][char]$sep -lt 0x80) { Row $Case 'RUN' 'NOT DRIVEN' ('the locale separator is ASCII (' + (Esc $sep) + '): the defect cannot show'); return }
    if (-not [IO.File]::Exists($Seed)) { Row $Case 'RUN' 'NOT DRIVEN' ('no fixture ' + $Seed); return }
    $id = 0; $fatal = $null; $before = Reports
    try {
        $d = New-Row $Case $Seed 'f.dbf'
        $id = Start-Tc ($d + '\src')
        Key $id 0x24; Key $id 0x23
        Start-Sleep -Milliseconds 500
        $viewer = Open-ByCmd $id 742 20   # View (F3)
        if ($viewer -eq [IntPtr]::Zero) { throw 'View (742) opened no viewer' }
        if ([Drv098f]::Cls($viewer) -eq '#32770') { throw ('View opened a message: ' + (WinDesc $viewer)) }
        Start-Sleep -Milliseconds 1500
        $known2 = Get-Tops $id
        [void][Drv522]::PostMessageW($viewer, 0x0111, [IntPtr]10002, [IntPtr]::Zero)   # CM_FIELDS
        $dlg = [IntPtr]::Zero
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 10) {
            $dlg = @(Get-Tops $id | Where-Object { $known2 -notcontains $_ -and [Drv098f]::Cls($_) -eq '#32770' }) | Select-Object -First 1
            if ($dlg) { break }
            Start-Sleep -Milliseconds 200
        }
        if (-not $dlg) { throw ('the Columns dialog did not open; viewer ' + (WinDesc $viewer)) }
        Start-Sleep -Milliseconds 800
        $lv = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'SysListView32' }) | Select-Object -First 1
        $name = [Drv522]::Cell($lv, 0, 0); $len = [Drv522]::Cell($lv, 0, 2); $len2 = [Drv522]::Cell($lv, 1, 2)
        Close-Win $dlg
        Start-Sleep -Milliseconds 500
        Close-Plugin-Windows $id
        $fatal = Fatal-Win $id
        End-Row $Case $id $fatal $before; $id = 0
        $want = '1' + $sep + '024'
        $ok = ($null -ne $len) -and $len.StartsWith($want, [StringComparison]::Ordinal) -and ($len.IndexOf([char]0x00C2) -lt 0) -and ($len.IndexOf([char]0xFFFD) -lt 0) -and (-not $fatal)
        Row $Case 'RUN' (V $ok) ('column {0}: length {1} (want it to start with {2}); SHORTTXT length {3}' -f (Esc $name), (Esc $len), (Esc $want), (Esc $len2))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

$backup = Join-Path $env:TEMP 'tc522_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    Out ("enc522_probe {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; ANSI code page {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, [Text.Encoding]::Default.CodePage)
    Out ''

    $s = $Root + '\seeds'; NewDir $s
    $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    $made = @()
    $made += & wsl -d Ubuntu -- sh (WslPath (Join-Path $Here 'mkimg522.sh')) (WslPath $s) 2>&1
    $made += & python -I $Py patch "$s\hfs0.iso" "$s\hfs.iso" hfs 2>&1
    $made += & python -I $Py patch "$s\jol0.iso" "$s\jol.iso" jol 2>&1
    $made += & python -I $Py tar "$s\t.tar" 2>&1
    $made += & python -I $Py dbf "$s\f.dbf" 2>&1
    $ErrorActionPreference = $old
    foreach ($m in $made) { Out ('fixture: ' + "$m") }
    Out ''

    $hi = [string][char]0xD800; $cc = [string][char]0x010D; $ea = [string][char]0x00E9
    # every xorriso ISO 9660 + HFS+ hybrid gives this box at the open (recorded by feature 322, unchanged here)
    $HybMsg = 'Cannot read sector #00000020\.'
    $cpE8 = [Text.Encoding]::Default.GetString([byte[]]@(0xE8))
    Assert-NoForeign; Unpack-Row 'U-HFS0' "$s\hfs0.iso" 'hfs0.iso' ([ordered]@{ 'LoneQ.txt' = 'H1' }) -Allow $HybMsg
    Assert-NoForeign; Unpack-Row 'U-HFS' "$s\hfs.iso" 'hfs.iso' ([ordered]@{ ('Lone' + $hi + '.txt') = 'H1' }) -Allow $HybMsg
    Assert-NoForeign; Unpack-Row 'U-JOLIET0' "$s\jol0.iso" 'jol0.iso' ([ordered]@{ 'aQQ.txt' = 'J1' }) -Exact
    Assert-NoForeign; Unpack-Row 'U-JOLIET' "$s\jol.iso" 'jol.iso' ([ordered]@{ ('a' + $hi + $cc + '.txt') = 'J1' }) -Exact
    Assert-NoForeign; Unpack-Row 'U-TAR' "$s\t.tar" 't.tar' ([ordered]@{ ('a' + $hi + $cc + '.txt') = 'T1'; ('b' + $ea + '.txt') = 'T2'; ('cp' + $cpE8 + '.txt') = 'T3' }) -Exact
    Assert-NoForeign; Renamer-Row 'R-RENAMER' ('Lone' + $hi + '.txt')
    Assert-NoForeign; DbView-Row 'D-DBVIEW' "$s\f.dbf"
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    try { Assert-NoForeign } catch { }
    if ($script:Foreign) {
        Out ("ABORTED: foreign instance - a tandemcommander.exe the probe did not start runs; the probe's own instances were ended, the registry key was NOT touched; backup kept at {0} (reg import it when that copy has ended)" -f $backup)
    }
    else {
        $restored = Restore-Reg $backup $existed
        if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count + [int]$script:Foreign
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
