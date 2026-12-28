<#
.SYNOPSIS
    Feature 565: the user is told where the Tree view is not supported.
.DESCRIPTION
    A Debug build of the portable edition (settings of its own, lib550.ps1) on the hidden desktop; the panel's state and the
    text of the information line come from the probe seam of feature 454 (op 0). A ZIP archive and the Registry plug-in.
    Alt is really down for the program (AttachThreadInput + SetKeyboardState), the keys and the wheel are posted.
.EXAMPLE
    powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc565\log.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\565-tree-not-supported-note\probe\notree565_probe.ps1 -Exe %TEMP%\tc565\after_portable\tandemcommander.exe -OutDir %TEMP%\tc565\out_after -Data %TEMP%\tc565\data_after"
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir,
      [Parameter(Mandatory = $true)][string]$Data, [string]$Lang = 'english', [switch]$Times,
      [string]$BoxRx = '^The Tree view is not supported here\. It is available for folders on a disk\.$',
      [string]$NoteRx = '^The Tree view is not supported here, the Detailed view is shown\.$')
. (Join-Path $PSScriptRoot '..\..\550-dark-calmer-panel\probe\lib550.ps1')
$Data = [IO.Path]::GetFullPath($Data); $StartDir = "$Data\other"
if ($Lang -ne 'english') { # the texts as the language module was built from
    $slt = [IO.File]::ReadAllText((Join-Path $PSScriptRoot "..\..\..\translations\$Lang\salamand.slt"))
    $BoxRx = '^' + [regex]::Escape([regex]::Match($slt, '(?m)^13696,1,"(.*)"\r').Groups[1].Value) + '$'
    $NoteRx = '^' + [regex]::Escape([regex]::Match($slt, '(?m)^13697,1,"(.*)"\r').Groups[1].Value) + '$'
}
if (Test-Path -LiteralPath $Data) { Write-Output 'NOT RUN: -Data must be a new folder'; exit 3 }
if (-not ('P565' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class P565
{
    [StructLayout(LayoutKind.Sequential)] public struct GTI { public int cb, flags; public IntPtr active, focus, capture, menu, move, caret; public int l, t, r, b; }
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern uint RegisterWindowMessageW(string s);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, IntPtr p);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool on);
    [DllImport("user32.dll")] static extern bool GetKeyboardState(byte[] s);
    [DllImport("user32.dll")] static extern bool SetKeyboardState(byte[] s);
    [DllImport("user32.dll")] static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern bool GetGUIThreadInfo(uint t, ref GTI g);
    public static IntPtr Focus(IntPtr h) { var g = new GTI(); g.cb = Marshal.SizeOf(g); return GetGUIThreadInfo(GetWindowThreadProcessId(h, IntPtr.Zero), ref g) ? g.focus : IntPtr.Zero; }
    [DllImport("user32.dll")] static extern IntPtr SetFocus(IntPtr h);
    // Alt down in the program's own key state while 'messages' are posted and handled
    static void WithAlt(IntPtr h, int waitMs, Action post)
    {
        uint t = GetWindowThreadProcessId(h, IntPtr.Zero), me = GetCurrentThreadId();
        if (!AttachThreadInput(me, t, true)) throw new Exception("AttachThreadInput");
        try
        {
            var s = new byte[256]; GetKeyboardState(s);
            var d = (byte[])s.Clone(); d[0x12] = d[0xA4] = 0x80; SetKeyboardState(d);
            post();
            System.Threading.Thread.Sleep(waitMs);
            d[0x12] = d[0xA4] = 0; SetKeyboardState(d);
        }
        finally { AttachThreadInput(me, t, false); }
    }
    public static void AltKey(IntPtr h, int vk, int waitMs)
    {
        WithAlt(h, waitMs, delegate { PostMessageW(h, 0x0104, (IntPtr)vk, (IntPtr)0x20000001); PostMessageW(h, 0x0105, (IntPtr)vk, (IntPtr)unchecked((int)0xE0000001)); });
    }
    public static void AltWheel(IntPtr h, int delta, int x, int y, int waitMs)
    {
        WithAlt(h, waitMs, delegate { PostMessageW(h, 0x020A, (IntPtr)(delta << 16), (IntPtr)((y << 16) | x)); });
    }
    public static void FocusTo(IntPtr h)
    {
        uint t = GetWindowThreadProcessId(h, IntPtr.Zero), me = GetCurrentThreadId();
        AttachThreadInput(me, t, true); SetFocus(h); AttachThreadInput(me, t, false);
    }
}
'@
}
$Seam = [P565]::RegisterWindowMessageW('TandemCommander.TreeProbe454')
$DumpFile = "$Data\dump.txt"; $env:TC_PROBE_TREE_DUMP = $DumpFile
$Clock = [Diagnostics.Stopwatch]::StartNew(); $fails = 0; $passes = 0; $barrier = 0
function Check([string]$Name, [bool]$Ok, [string]$Facts) { if ($Ok) { $script:passes++ } else { $script:fails++ }; Out ('{0}  {1}: {2}' -f $(if ($Ok) { 'PASS' } else { 'FAIL' }), $Name, $Facts); if ($Times) { Out ('      {0:N0} s' -f $Clock.Elapsed.TotalSeconds) } }
function List([int]$Side) { return @([Drv098f]::Kids((Get-Main $Id)) | Where-Object { [Drv098f]::Cls($_) -eq 'SalamanderItemsBox' -and [Drv098f]::IsWindowVisible($_) })[$Side] }
function Panel([int]$Side) { return [Drv098f]::GetParent((List $Side)) }
function Op([int]$Side, [int]$W, [int]$L) { [void][Drv098f]::PostMessageW((Panel $Side), $Seam, [IntPtr]$W, [IntPtr]$L) }
# reads without locking the file: the program could not append to it meanwhile
function Read-Shared([string]$File) {
    try { $f = New-Object IO.FileStream($File, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]7) } catch { return '' }
    try { return (New-Object IO.StreamReader($f, $Utf8)).ReadToEnd() } finally { $f.Dispose() }
}
# the state after everything posted before it was handled
function State([int]$Side = 0) {
    Start-Sleep -Milliseconds 250
    Remove-Item -LiteralPath $DumpFile -ErrorAction SilentlyContinue
    $script:barrier++; Op $Side 11 (9000 + $barrier); Op $Side 0 0; Op $Side 11 $barrier
    $sw = [Diagnostics.Stopwatch]::StartNew(); $t = ''
    while ($sw.Elapsed.TotalSeconds -lt 20) { $t = Read-Shared $DumpFile; if ($t -match "(?m)^barrier $barrier\r") { break }; Start-Sleep -Milliseconds 50 }
    if ($t -notmatch '(?m)^== panel=\w path=(.*?) tmpl=(\d+) tree=(\d) wanted=(\d) focus=(-?\d+) sel=(\d+)') { throw ('no dump; windows: ' + (@(Get-Tops $Id | ForEach-Object { WinDesc $_ }) -join ' || ')) }
    $s = [pscustomobject]@{ Path = $Matches[1]; View = [int]$Matches[2]; Tree = [int]$Matches[3]; Wanted = [int]$Matches[4]; Focus = [int]$Matches[5]; Sel = [int]$Matches[6]; Info = ''; Rows = @() }
    if ($t -match '(?m)^   info=(.*?)\r') { $s.Info = $Matches[1] }
    $s.Rows = @([regex]::Matches($t, '(?m)^row (\d+) item=\d+ d=\d+ [DF] (.*?)(?: \[[^\]]+\])* pfx') | ForEach-Object { $_.Groups[2].Value })
    return $s
}
function Has-Note($S) { return $S.Info -match $NoteRx }
function Facts($S) { return ("tree={0} wanted={1} view={2} info='{3}'" -f $S.Tree, $S.Wanted, $S.View, $S.Info) }
function PostKey([int]$Vk, [int]$Side = 0) { $l = List $Side; [void][Drv098f]::PostMessageW($l, 0x0100, [IntPtr]$Vk, [IntPtr]1); [void][Drv098f]::PostMessageW($l, 0x0101, [IntPtr]$Vk, [IntPtr]([int]0xC0000001)); Start-Sleep -Milliseconds 250 }
function Boxes { return @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' }) }
function BoxText([IntPtr]$H) { return (@([Drv098f]::Kids($H) | Where-Object { [Drv098f]::Cls($_) -eq 'Static' -and [Drv098f]::Txt($_) } | ForEach-Object { [Drv098f]::Txt($_) }) -join ' ') -replace '\s+', ' ' }
# the boxes that come, closed one after the other
function Take-Boxes([double]$Wait = 1.5, [string]$Shot = '') {
    $texts = @(); $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Wait) {
        $b = Boxes
        if ($b.Count) {
            Start-Sleep -Milliseconds 300; $texts += (BoxText $b[0])
            if ($Shot) { Shoot $b[0] $Shot 'Window' }
            Click-Ok $b[0]; Start-Sleep -Milliseconds 300; $sw.Restart()
        }
        Start-Sleep -Milliseconds 100
    }
    return , $texts
}
function One-Box($Texts) { return ($Texts.Count -eq 1 -and $Texts[0] -match $BoxRx) }
function Focus-Name([string]$Name, [int]$Side = 0) { $s = State $Side; $i = [array]::IndexOf($s.Rows, $Name); if ($i -lt 0) { throw "no row $Name in $($s.Rows -join '|')" }; Op $Side 2 $i; Start-Sleep -Milliseconds 200 }
function Cmd([int]$C, [int]$Ms = 500) { Post-Cmd (Get-Main $Id) $C; Start-Sleep -Milliseconds $Ms }
function To-Disk { [void](Do-ChangeDir $Id "$Data\root"); Start-Sleep -Milliseconds 500 }
function Enter-Zip { To-Disk; Focus-Name 'a.zip'; PostKey 0x0D; Start-Sleep -Milliseconds 700 }
try {
    foreach ($d in 'root\folder\inner', 'other', 'zip\dir\sub') { [void][IO.Directory]::CreateDirectory("$Data\$d") }
    foreach ($f in 'root\file.txt', 'root\folder\inner\x.txt', 'zip\alpha.txt', 'zip\beta.txt', 'zip\gamma.dat', 'zip\dir\inner.txt', 'zip\dir\sub\deep.txt') { [IO.File]::WriteAllText("$Data\$f", $f) }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::CreateFromDirectory("$Data\zip", "$Data\root\a.zip")
    [IO.File]::WriteAllText("$Data\root\bad.zip", 'not an archive')
    Make-Master
    $cfg = @{}; if ($Lang -ne 'english') { $cfg = @{ 'Language' = ('"' + $Lang + '.slg"') } }
    $Id = Start-With $cfg "$Data\root"
    try {
        $alt1 = { param($side) [P565]::AltKey((List $side), 0x31, 500) }
        # ---- a disk
        & $alt1 0; $b = Take-Boxes; $s = State
        Check 'disk, Alt+1' ($s.Tree -eq 1 -and -not $b.Count -and -not (Has-Note $s)) ("{0}; boxes {1}" -f (Facts $s), $b.Count)
        # ---- the tree goes to an archive
        Enter-Zip; $b = Take-Boxes; $s = State
        Check 'tree -> archive (Enter)' ((Has-Note $s) -and $s.Tree -eq 0 -and $s.Wanted -eq 1 -and -not $b.Count) ("{0}; boxes {1}; path '{2}'" -f (Facts $s), $b.Count, (Split-Path -Leaf $s.Path))
        Shoot (Panel 0) 'note_archive'
        Cmd 724 900; $s = State; Check 'refresh keeps the note' (Has-Note $s) (Facts $s)
        Cmd 691; $s = State; Check 'another sort order keeps the note' (Has-Note $s) (Facts $s); Cmd 688
        PostKey 0x28; $s = State; Check 'focus moved: the usual content' (-not (Has-Note $s) -and $s.Info -ne '') (Facts $s)
        PostKey 0x26; $s = State; Check 'focus moved back: still usual' (-not (Has-Note $s)) (Facts $s)
        Cmd 724 900; $s = State; Check 'refresh after that: still usual' (-not (Has-Note $s)) (Facts $s)
        Enter-Zip; $s = State; Check 'archive again from the tree' (Has-Note $s) (Facts $s)
        Cmd 842; $s = State; Check 'selection: its size' (-not (Has-Note $s) -and $s.Sel -gt 1) ("sel={0} {1}" -f $s.Sel, (Facts $s))
        Cmd 844; $s = State; Check 'selection cancelled: still usual' (-not (Has-Note $s) -and $s.Sel -eq 0) (Facts $s)
        Enter-Zip; Focus-Name 'dir'; PostKey 0x0D; Start-Sleep -Milliseconds 500; $s = State
        Check 'deeper in the archive: no note' (-not (Has-Note $s) -and $s.Rows -contains 'sub') (Facts $s)
        [void](Do-ChangeDir $Id "$Data\root\a.zip"); Start-Sleep -Milliseconds 500; $s = State
        Check 'typed path in the same archive: no note' (-not (Has-Note $s)) (Facts $s)
        To-Disk; [void](Do-ChangeDir $Id "$Data\root\a.zip\dir"); Start-Sleep -Milliseconds 700; $s = State
        Check 'tree -> archive (typed path)' ((Has-Note $s)) (Facts $s)
        [void](Do-ChangeDir $Id "$Data\root\a.zip\dir\sub"); Start-Sleep -Milliseconds 700; $s = State
        Check 'typed deeper at once: no note' (-not (Has-Note $s) -and $s.Rows -contains 'deep.txt') (Facts $s)
        Enter-Zip; [P565]::AltKey((List 0), 0x32, 400); $s = State
        Check 'Alt+2: no note about Detailed' (-not (Has-Note $s) -and $s.View -eq 1) (Facts $s)
        To-Disk; & $alt1 0; $s = State; Check 'back on the disk, Alt+1' ($s.Tree -eq 1 -and -not (Has-Note $s)) (Facts $s)
        Enter-Zip; [void][Drv098f]::PostMessageW((List 0), 0x0102, [IntPtr][int][char]'b', [IntPtr]1); Start-Sleep -Milliseconds 500; $s1 = State; PostKey 0x1B; $s = State
        Check 'quick search ends the note' (-not (Has-Note $s1) -and -not (Has-Note $s)) ("searching: '{0}', after: '{1}'" -f $s1.Info, $s.Info)
        To-Disk; Focus-Name 'bad.zip'; PostKey 0x0D; $b = Take-Boxes 2; $s = State
        Check 'an archive that cannot be opened' ($b.Count -ge 1 -and @($b | Where-Object { $_ -match $BoxRx }).Count -eq 0 -and $s.Tree -eq 1 -and -not (Has-Note $s)) ("{0}; its box: {1}" -f (Facts $s), (($b -join ' || ') -replace [regex]::Escape($Data), '<data>'))
        Enter-Zip; Cmd 720 600; Cmd 720 600; $s = State; Check 'information line off and on' (Has-Note $s) (Facts $s)
        # ---- the choice
        $f0 = [P565]::Focus((List 0)); & $alt1 0; $b = Take-Boxes 1.5 'box'; $s = State; $f1 = [P565]::Focus((List 0))
        Check 'archive, Alt+1' ((One-Box $b) -and $s.Tree -eq 0 -and $s.Wanted -eq 1) ("boxes {0}: {1}; {2}" -f $b.Count, ($b -join ' || '), (Facts $s))
        Check 'focus stays where it was' ($f0 -eq $f1 -and $f0 -eq (List 0)) ("before {0}, after {1}, list {2}" -f $f0, $f1, (List 0))
        # Alt+Space is handled as ever: the character of Alt+1 was taken in the box's loop, the next one is not swallowed
        $known = Get-Tops $Id; [void][Drv098f]::PostMessageW((List 0), 0x0106, [IntPtr]0x20, [IntPtr]0x20390001); Start-Sleep -Milliseconds 600
        $menu = @(Get-Tops $Id | Where-Object { $known -notcontains $_ }); Check 'the next Alt character is not swallowed' ($menu.Count -eq 1) ("new windows: {0}" -f (($menu | ForEach-Object { [Drv098f]::Cls($_) }) -join ', '))
        [void][Drv098f]::PostMessageW((Get-Main $Id), 0x001F, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 400 # WM_CANCELMODE closes it
        & $alt1 0; $b = Take-Boxes; Check 'Alt+1 once more' (One-Box $b) ("boxes {0}" -f $b.Count)
        [P565]::AltKey((List 0), 0x33, 400); $b = Take-Boxes; $s = State; Check 'archive, Alt+3' (-not $b.Count -and $s.Wanted -eq 0 -and $s.View -eq 2) ("boxes {0}; {1}" -f $b.Count, (Facts $s))
        foreach ($c in @(@(2970, 'active'), @(2980, 'left'))) { Cmd 2972; Cmd $c[0]; $b = Take-Boxes; $s = State; Check ("archive, command of the {0} panel" -f $c[1]) ((One-Box $b) -and $s.Wanted -eq 1) ("boxes {0}; {1}" -f $b.Count, (Facts $s)) }
        $s0 = State 1; Cmd 2990; $b = Take-Boxes; $s = State 1
        Check 'right menu, right panel on a disk' (-not $b.Count -and $s.Tree -eq 1) ("boxes {0}; right {1}" -f $b.Count, (Facts $s)); Cmd 2992
        $edit = @([Drv098f]::Kids((Get-Main $Id)) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) })
        if ($edit.Count) {
            # the program disables the command line in an archive and in the Registry (its focus goes to the panel first), so a person can be
            # in it only on a plug-in with a command line (FTP, SFTP, portable devices); the key is posted to it here to run its handler
            Cmd 2972; Cmd 745; $e0 = [P565]::Focus($edit[0]); [P565]::AltKey($edit[0], 0x31, 500); $b = Take-Boxes; $s = State
            Check 'archive, Alt+1 given to the command line' ((One-Box $b) -and $s.Wanted -eq 1) ("boxes {0}; {1}; text in the line '{2}'" -f $b.Count, (Facts $s), [Drv098f]::GetText($edit[0], 3000))
            Check 'archive: the command line cannot have the focus' ($e0 -eq (List 0) -and [P565]::Focus($edit[0]) -eq (List 0)) ("focus {0}, list {1}, line {2}" -f $e0, (List 0), $edit[0])
            [P565]::FocusTo((List 0))
        }
        else { Check 'archive, Alt+1 in the command line' $false 'no command line found' }
        # ---- review 1: a move right behind a refresh, both posted at once
        Enter-Zip; $s0 = State; [void][Drv098f]::PostMessageW((Get-Main $Id), 0x0111, [IntPtr]724, [IntPtr]::Zero); PostKey 0x28; Start-Sleep -Milliseconds 700; $s = State
        Check 'a move right behind a refresh ends the note' ((Has-Note $s0) -and -not (Has-Note $s) -and $s.Focus -ne $s0.Focus) (Facts $s)
        # ---- review 1: a place without any item (Portable Devices, no device connected)
        To-Disk; & $alt1 0; [void](Do-ChangeDir $Id 'pd:\'); Start-Sleep -Milliseconds 900; $s1 = State
        if ($s1.Rows.Count -ne 0) { Out 'NOT DRIVEN  a place without any item: a portable device is connected' }
        else {
            Cmd 724 900; $s2 = State; [void](Do-ChangeDir $Id 'reg:\HKEY_CURRENT_USER\Environment'); Start-Sleep -Milliseconds 700; $s = State
            Check 'an empty place: the note, also after a refresh' ((Has-Note $s1) -and (Has-Note $s2)) ("{0}; refreshed: {1}" -f (Facts $s1), (Facts $s2))
            Check 'an empty place: the next place has no note' (-not (Has-Note $s) -and $s.Rows.Count -gt 0) (Facts $s)
            To-Disk; & $alt1 0; [void](Do-ChangeDir $Id 'pd:\'); Start-Sleep -Milliseconds 900; $s0 = State; [P565]::AltKey((List 0), 0x32, 500); $s1 = State; Cmd 724 900; $s2 = State; & $alt1 0; $b = Take-Boxes; $s = State
            Check 'an empty place, Alt+2: the note ends' ((Has-Note $s0) -and -not (Has-Note $s1) -and $s1.Info -ne '' -and -not (Has-Note $s2)) ("{0}; refreshed: {1}" -f (Facts $s1), (Facts $s2))
            Check 'an empty place, Alt+1: the box, no note' ((One-Box $b) -and -not (Has-Note $s)) (Facts $s)
        }
        # ---- Alt + wheel: Detailed -> Brief -> Tree -> Brief
        Cmd 2972; $r = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect((List 0), [ref]$r); $seen = @()
        foreach ($d in 120, 120, -120) { [P565]::AltWheel((List 0), $d, $r.Left + 40, $r.Top + 60, 400); $n = (Boxes).Count; $s = State; $seen += ("view {0} boxes {1}{2}" -f $s.View, $n, $(if (Has-Note $s) { ' NOTE' })); [void](Take-Boxes 0.3) }
        Check 'Alt + wheel stays silent' (($seen -join '; ') -eq 'view 1 boxes 0; view 0 boxes 0; view 1 boxes 0') ($seen -join '; ')
        # ---- the Registry plug-in
        To-Disk; & $alt1 0
        [void](Do-ChangeDir $Id 'reg:\HKEY_CURRENT_USER'); Start-Sleep -Milliseconds 800; $b = Take-Boxes; $s = State
        Check 'tree -> Registry' ((Has-Note $s) -and $s.Rows -contains 'Software' -and -not $b.Count) ("{0}; boxes {1}" -f (Facts $s), $b.Count)
        Cmd 724 900; $s = State; Check 'Registry, refresh keeps the note' (Has-Note $s) (Facts $s)
        $p = Get-Process -Id $Id; Start-Sleep -Milliseconds 1500; $c0 = $p.TotalProcessorTime.TotalSeconds; Cmd 724 4000; $p.Refresh(); $c1 = $p.TotalProcessorTime.TotalSeconds
        Check 'Registry, one refresh is one refresh' (($c1 - $c0) -lt 0.7) ("{0:N2} s of the processor in 4 s" -f ($c1 - $c0))
        for ($i = 0; $i -lt 5; $i++) { [void][Drv098f]::PostMessageW((Get-Main $Id), 0x0111, [IntPtr]724, [IntPtr]::Zero) }; Start-Sleep -Milliseconds 1500
        $s = State; Check 'Registry, more refreshes keep the note' (Has-Note $s) (Facts $s)
        # the change monitor still sees a real change: a key of the probe's own, made and removed by another program (this one)
        $own = 'tc565probe'; if (Test-Path "HKCU:\$own") { throw "HKCU\$own exists" }
        try { [void](New-Item "HKCU:\$own"); Start-Sleep -Milliseconds 2000; $s1 = State } finally { Remove-Item "HKCU:\$own" -ErrorAction SilentlyContinue }
        Start-Sleep -Milliseconds 2000; $s2 = State
        Check 'Registry, a change by another program is shown' ($s1.Rows -contains $own -and $s2.Rows.Count -gt 0 -and $s2.Rows -notcontains $own) ("there after it was made: {0}, after it was removed: {1}" -f ($s1.Rows -contains $own), ($s2.Rows -contains $own))
        Focus-Name 'Environment'; $s = State; Check 'Registry, focus moved' (-not (Has-Note $s)) (Facts $s)
        PostKey 0x0D; Start-Sleep -Milliseconds 500; $s = State; Check 'Registry, deeper: no note' (-not (Has-Note $s) -and $s.Rows -notcontains 'Software') (Facts $s)
        & $alt1 0; $b = Take-Boxes; $s = State; Check 'Registry, Alt+1' ((One-Box $b) -and $s.Tree -eq 0) ("boxes {0}; {1}" -f $b.Count, (Facts $s))
        # ---- review 2: the roots of the Registry, read by their predefined handles
        [void](Do-ChangeDir $Id 'reg:\HKEY_CURRENT_CONFIG'); Start-Sleep -Milliseconds 1500; $c0 = $p.TotalProcessorTime.TotalSeconds; Cmd 724 4000; $p.Refresh(); $c1 = $p.TotalProcessorTime.TotalSeconds; $s = State
        Check 'Registry, HKEY_CURRENT_CONFIG: one refresh is one refresh' (($c1 - $c0) -lt 0.5 -and $s.Rows -contains 'Software') ("{0:N2} s of the processor in 4 s" -f ($c1 - $c0))
        [void](Do-ChangeDir $Id 'reg:\HKEY_USERS'); Start-Sleep -Milliseconds 700; $s1 = State
        [void](Do-ChangeDir $Id 'reg:\HKEY_DYN_DATA'); $text = ''; $again = $false; $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 6 -and -not $again) {
            foreach ($w in (Boxes)) {
                if ((Find-Ctl $w 210) -eq [IntPtr]::Zero) { $text = BoxText $w; Click-Ok $w; Start-Sleep -Milliseconds 400; break }
                elseif ($text -and [Drv098f]::IsWindowVisible($w) -and [Drv098f]::IsWindowEnabled($w)) { $again = $true; Close-Win $w; Start-Sleep -Milliseconds 400; break }
            }
            Start-Sleep -Milliseconds 200
        }
        $s2 = State; Check 'Registry, a root that cannot be read: told, the panel stays' ($text -match '"HKEY_DYN_DATA"' -and $again -and $s2.Rows.Count -eq $s1.Rows.Count -and $s2.Rows[1] -eq $s1.Rows[1]) ("box '{0}', the dialog came back: {1}, rows {2} -> {3}" -f $text, $again, $s1.Rows.Count, $s2.Rows.Count)
        # ---- the right panel in the Registry, the left one active on a disk
        To-Disk; PostKey 0x09; [void](Do-ChangeDir $Id 'reg:\HKEY_CURRENT_USER'); PostKey 0x09 1; Start-Sleep -Milliseconds 500
        $sl = State 0; Cmd 2990; $b = Take-Boxes; $s = State 1; $sl2 = State 0
        Check 'Right menu, left panel active' ((One-Box $b) -and $s.Wanted -eq 1 -and $sl2.Tree -eq $sl.Tree -and $sl2.Path -eq $sl.Path) ("boxes {0}; right {1}; left tree {2} -> {3}" -f $b.Count, (Facts $s), $sl.Tree, $sl2.Tree)
        # ---- tabs of the left panel
        Cmd 2861 900; Enter-Zip; $s1 = State; Cmd 2870 900; $s2 = State; Cmd 2867 900; $b = Take-Boxes; $s3 = State
        Check 'tabs: into the archive in a new tab' (Has-Note $s1) (Facts $s1)
        Check 'tabs: the tab with the disk' ($s2.Tree -eq 1 -and -not (Has-Note $s2)) (Facts $s2)
        Check 'tabs: back to the tab with the archive' ($s3.Tree -eq 0 -and $s3.Wanted -eq 1 -and -not (Has-Note $s3) -and -not $b.Count -and $s3.Rows -contains 'alpha.txt') ("{0}; boxes {1}" -f (Facts $s3), $b.Count)
        Cmd 2870 900; Cmd 724 900; $s = State; Check 'tabs: the disk again, refreshed' ($s.Tree -eq 1 -and -not (Has-Note $s)) (Facts $s)
        # ---- both panels in the tree are stored for the next start
        Cmd 2982 300; Cmd 2980 300
    }
    finally { Stop-P $Id }
    $left = [regex]::Match([IO.File]::ReadAllText($Reg), '(?s)\\Settings\\Left Panel\](.*?)\r\n\[').Groups[1].Value
    Check 'stored: the left panel is a tree' ($left -match '"Tree"=dword:00000001') (([regex]::Matches($left, '(?m)^"(?:View Type|Tree)"=[^\r]*') | ForEach-Object { $_.Value }) -join ' ')
    # ---- the start: the panel is a tree and the command line names an archive
    foreach ($p in @(@("$Data\root\a.zip", 'an archive'), @("$Data\root", 'a disk'))) {
        $Id = Start-Tc $p[0]
        try { $b = Take-Boxes; $s = State; Check ("start with " + $p[1]) (-not $b.Count -and -not (Has-Note $s) -and ($s.Tree + $s.Wanted) -eq 1) ("{0}; boxes {1}" -f (Facts $s), $b.Count) }
        finally { Stop-P $Id }
    }
}
catch { $fails++; Out ('FAIL  ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally { foreach ($s in $Started) { if (Test-Alive $s) { Kill-Mine $s } } }
Out ("PASS {0}, FAIL {1}" -f $passes, $fails)
exit $fails
