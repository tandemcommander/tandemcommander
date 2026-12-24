<#
.SYNOPSIS
    Feature 547 probe: Change Directory shows "Send path directly to plugin" only in a panel with a
    plug-in's file system; elsewhere the row is gone and the dialog is lower.

.DESCRIPTION
    For every language given (-Languages, default all shipped) and theme (-Themes) the program is started
    and the dialog (command 862) is opened by its real route in a panel with a disk path, in an archive and
    in the Registry Editor's file system. Rows (<LANG>-<theme>):
      DISK     the check box is not visible, the buttons start as far below the path field as they start
               below the check box in the plug-in's panel, the dialog is lower by exactly what the buttons
               moved, the margin under the buttons is the same, nothing overlaps
      ZIP      the same in an archive
      REG      the check box is visible and enabled, its text fits, nothing overlaps
      TAB      GetNextDlgTabItem from the path field: field, button, [check box,] OK, Cancel, Help
      KEYS     no access key is given twice among the visible controls
    English only (-Behaviour), in the plug-in's panel at HKCU\Software\TcProbe547\base, which has a subkey
    "C:\Windows":
      PLAIN    "C:\Windows" with the box clear: the panel goes to the disk
      SENT     the same with the box ticked: the panel goes to the subkey
      AGAIN    a path the plug-in refuses, sent: the dialog comes back with the box still ticked
      FOLDERS  the box is visible and enabled in that file system too (Undelete needs administrator rights)
      LEFTFS   the option belongs to the ACTIVE panel: left = plug-in, right (disk) active,
               Left > Change Directory: hidden; right > Change Directory with the left one active: shown
    -Sandbox (Windows Sandbox only; both change the system):
      LEAVES   the policy DisableRegistryTools is set while the dialog is open in the plug-in's panel with the box
               ticked: the plug-in refuses the path and the old one, the panel falls back to the disk and the
               dialog comes back - without the box; C:\Windows is then opened on the disk
      LIVE     the display scaling is changed while the dialog without the box is open: the layout is the one
               of a dialog opened at the new scaling (3 px), nothing cut
    -Shots <folder>: pictures by tools\probe_capture.ps1, the field holds "C:\Data" in them.
    MUST run through tools\run_on_hidden_desktop.ps1 (or in Windows Sandbox). Registry exported, restored
    and verified. Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string[]]$Languages = @('english', 'czech', 'german', 'french', 'dutch', 'hungarian', 'romanian', 'slovak', 'spanish'),
    [string[]]$Themes = @('default', 'dark'),
    [switch]$Behaviour,
    [switch]$Sandbox,
    [string]$Shots,
    [string]$OutFile,
    [string]$Repo,
    [int]$DrivePid,      # internal: a worker drives one running program
    [string]$DriveCase
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
$Languages = @($Languages | ForEach-Object { $_ -split ',' } | Where-Object { $_ })
$Themes = @($Themes | ForEach-Object { $_ -split ',' } | Where-Object { $_ })
if (-not $DrivePid -and @(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
if (-not $Repo) { $Repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..\..')).Path }
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'tools\probe_capture.ps1')
Add-Type -AssemblyName System.IO.Compression.FileSystem
if (-not ('Dlg547' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class Dlg547
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
    [StructLayout(LayoutKind.Sequential)] public struct SIZE { public int CX, CY; }
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr w, out RECT r);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr w, out RECT r);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr w, ref POINT p);
    [DllImport("user32.dll")] public static extern IntPtr GetNextDlgTabItem(IntPtr dlg, IntPtr ctl, bool previous);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr dlg, int id);
    [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr w);
    [DllImport("user32.dll")] public static extern IntPtr SetThreadDpiAwarenessContext(IntPtr c);
    [DllImport("gdi32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateFontW(int h, int w, int e, int o, int weight, uint i, uint u, uint s, uint cs, uint op, uint cp, uint q, uint pf, string face);
    [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleDC(IntPtr dc);
    [DllImport("gdi32.dll")] static extern bool DeleteDC(IntPtr dc);
    [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc, IntPtr o);
    [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr o);
    [DllImport("gdi32.dll", CharSet = CharSet.Unicode)] static extern bool GetTextExtentPoint32W(IntPtr dc, string s, int n, out SIZE z);
    // the window in the client coordinates of the dialog
    public static RECT Rel(IntPtr dlg, IntPtr w)
    {
        RECT r; GetWindowRect(w, out r); var p = new POINT(); ClientToScreen(dlg, ref p);
        r.L -= p.X; r.R -= p.X; r.T -= p.Y; r.B -= p.Y; return r;
    }
    public static RECT Client(IntPtr w) { RECT r; GetClientRect(w, out r); return r; }
    public static RECT Win(IntPtr w) { RECT r; GetWindowRect(w, out r); return r; }
    // the width of a text in the font of the dialogs (8 points)
    public static int TextWidth(string s, int dpi)
    {
        IntPtr dc = CreateCompatibleDC(IntPtr.Zero);
        IntPtr f = CreateFontW(-(int)Math.Round(8.0 * dpi / 72), 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 0, 0, "MS Shell Dlg"), o = SelectObject(dc, f);
        SIZE z; GetTextExtentPoint32W(dc, s, s.Length, out z);
        SelectObject(dc, o); DeleteObject(f); DeleteDC(dc); return z.CX;
    }
}
'@
}
if ($Sandbox -and -not ('Scale547' -as [type])) { # the scaling of the first display, as Windows Settings change it
    if ($env:USERNAME -ne 'WDAGUtilityAccount') { Write-Output 'REFUSED: -Sandbox changes the system, Windows Sandbox only'; exit 97 }
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Scale547
{
    [DllImport("user32.dll")] static extern int GetDisplayConfigBufferSizes(uint f, out uint p, out uint m);
    [DllImport("user32.dll")] static extern int QueryDisplayConfig(uint f, ref uint p, byte[] pa, ref uint m, byte[] ma, IntPtr t);
    [DllImport("user32.dll")] static extern int DisplayConfigGetDeviceInfo(byte[] h);
    [DllImport("user32.dll")] static extern int DisplayConfigSetDeviceInfo(byte[] h);
    static byte[] Packet(int type, int size) // adapter and id of the source of the first active path (72 bytes a path)
    {
        uint p, m; GetDisplayConfigBufferSizes(2, out p, out m); var pa = new byte[72 * p]; var ma = new byte[64 * m];
        QueryDisplayConfig(2, ref p, pa, ref m, ma, IntPtr.Zero);
        var b = new byte[size]; BitConverter.GetBytes(type).CopyTo(b, 0); BitConverter.GetBytes(size).CopyTo(b, 4); Array.Copy(pa, 0, b, 8, 12); return b;
    }
    public static int[] Get() { var b = Packet(-3, 32); int e = DisplayConfigGetDeviceInfo(b); return new int[] { BitConverter.ToInt32(b, 20), BitConverter.ToInt32(b, 24), BitConverter.ToInt32(b, 28), e }; }
    public static int Set(int rel) { var b = Packet(-4, 24); BitConverter.GetBytes(rel).CopyTo(b, 20); return DisplayConfigSetDeviceInfo(b); }
}
'@
}
[void][Dlg547]::SetThreadDpiAwarenessContext([IntPtr](-4)) # true pixels of the per-monitor windows
$Root = $TempRoot + '\tc547_fix'
$StartDir = $Root + '\start'
$FixKey = 'Software\TcProbe547'
$RegBase = 'reg:\HKEY_CURRENT_USER\' + $FixKey + '\base'
$Zip = $Root + '\a.zip'

function Open-Cd([int]$Id, [int]$Cmd = 862) {
    $d = Open-ByCmd $Id $Cmd
    if ($d -eq [IntPtr]::Zero) { throw "Change Directory ($Cmd) opened no window" }
    if ([Dlg547]::GetDlgItem($d, 210) -eq [IntPtr]::Zero) { throw ('not Change Directory: ' + (WinDesc $d)) }
    return $d
}
function Go([int]$Id, [string]$Path, [string]$At = $Path) {
    [void](Do-ChangeDir $Id $Path); Start-Sleep -Milliseconds 900
    $loc = Get-Loc $Id
    if ($loc.TrimEnd('\') -ine $At.TrimEnd('\')) { throw ("the panel is at {0}, not at {1}" -f (Tail $loc 80), (Tail $At 80)) }
}
# what the dialog looks like: rectangles in its client area
function Look([IntPtr]$D) {
    $o = [ordered]@{ Dpi = [int][Dlg547]::GetDpiForWindow($D); Client = [Dlg547]::Client($D); Win = [Dlg547]::Win($D); Ctl = @{}; Tab = ''; Keys = ''; Text = '' }
    foreach ($id in 1150, 210, 362, 456, 1, 2, 9) {
        $w = [Dlg547]::GetDlgItem($D, $id); if ($w -eq [IntPtr]::Zero) { continue }
        $o.Ctl[$id] = [pscustomobject]@{ R = [Dlg547]::Rel($D, $w); Visible = [Drv098f]::IsWindowVisible($w); Enabled = [Drv098f]::IsWindowEnabled($w); Text = [Drv098f]::Txt($w) }
    }
    $t = @(); $w = [Dlg547]::GetDlgItem($D, 210)
    for ($i = 0; $i -lt 10; $i++) { $t += [Drv098f]::GetDlgCtrlID($w); $w = [Dlg547]::GetNextDlgTabItem($D, $w, $false); if ([Drv098f]::GetDlgCtrlID($w) -eq 210) { break } }
    $o.Tab = $t -join ','
    $k = @(); foreach ($id in 1150, 456, 1, 2, 9) { $c = $o.Ctl[$id]; if ($c -and $c.Visible -and $c.Text -match '&([^&])') { $k += $Matches[1].ToUpperInvariant() } }
    $o.Keys = $k -join ''
    $o.Text = $o.Ctl[456].Text
    return [pscustomobject]$o
}
function Above($L) { return [Math]::Max($L.Ctl[210].R.B, $L.Ctl[362].R.B) }
function Geo($L) { return ('client {0}x{1}; field..{2}; box {3}..{4} {5}; buttons {6}..{7}' -f $L.Client.R, $L.Client.B, (Above $L), $L.Ctl[456].R.T, $L.Ctl[456].R.B, $(if (-not $L.Ctl[456].Visible) { 'hidden' } elseif ($L.Ctl[456].Enabled) { 'enabled' } else { 'disabled' }), $L.Ctl[1].R.T, $L.Ctl[1].R.B) }
function Check-Without([string]$Case, [string]$Step, $L, $Ref) {
    $gap = $L.Ctl[1].R.T - (Above $L); $gapRef = $Ref.Ctl[1].R.T - $Ref.Ctl[456].R.B
    $up = $Ref.Ctl[1].R.T - $L.Ctl[1].R.T
    $ok = -not $L.Ctl[456].Visible -and $gap -eq $gapRef -and $up -gt 0 -and
        ($Ref.Client.B - $L.Client.B) -eq $up -and (($Ref.Win.B - $Ref.Win.T) - ($L.Win.B - $L.Win.T)) -eq $up -and $L.Client.R -eq $Ref.Client.R
    foreach ($id in 1, 2, 9) { $a = $L.Ctl[$id].R; $b = $Ref.Ctl[$id].R; if ($a.L -ne $b.L -or $a.R -ne $b.R -or $a.T -ne $L.Ctl[1].R.T -or ($a.B - $a.T) -ne ($b.B - $b.T)) { $ok = $false } }
    foreach ($id in 1150, 210, 362) { $a = $L.Ctl[$id].R; $b = $Ref.Ctl[$id].R; if ($a.L -ne $b.L -or $a.T -ne $b.T -or $a.R -ne $b.R -or $a.B -ne $b.B) { $ok = $false } }
    Row $Case $Step (V $ok) ('dpi {0}; {1}; space above the buttons {2} (with the box {3}); moved up {4}' -f $L.Dpi, (Geo $L), $gap, $gapRef, $up)
}
function Check-With([string]$Case, [string]$Step, $L) {
    $c = $L.Ctl[456]; $need = [Dlg547]::TextWidth(($c.Text -replace '&', ''), $L.Dpi) + [int](17 * $L.Dpi / 96); $has = $c.R.R - $c.R.L
    $ok = $c.Visible -and $c.Enabled -and $need -le $has -and $c.R.T -ge (Above $L) -and $c.R.B -le $L.Ctl[1].R.T -and $L.Ctl[1].R.B -lt $L.Client.B
    Row $Case $Step (V $ok) ('dpi {0}; {1}; text needs {2} of {3} px' -f $L.Dpi, (Geo $L), $need, $has)
}
function Shot([IntPtr]$D, [string]$Name) {
    if (-not $Shots) { return }
    [void][Drv098f]::SetText((Find-Ctl $D 210), 'C:\Data', 5000); Start-Sleep -Milliseconds 300
    if (-not (Save-ProbeCapture -Hwnd $D -Path (Join-Path $Shots ($Label + '_' + $Name + '.png')))) { Out ('no picture ' + $Name + ': ' + [TcProbeCapture]::Refusal) }
}
function See([int]$Id, [string]$Name, [int]$Cmd = 862) { $d = Open-Cd $Id $Cmd; $l = Look $d; Shot $d $Name; Close-Win $d; Start-Sleep -Milliseconds 400; return $l }

function Run-Language([string]$Lang, [string]$Theme) {
    $case = $Lang.Substring(0, 3).ToUpperInvariant() + '-' + $Theme
    $id = $DrivePid; $before = Reports
    try {
        $disk = See $id ($case + '_disk')
        Go $id $Zip; $arc = See $id ($case + '_zip')
        Go $id $RegBase; $reg = See $id ($case + '_reg')
        Check-Without $case 'DISK' $disk $reg
        Check-Without $case 'ZIP' $arc $reg
        Check-With $case 'REG' $reg
        Row $case 'TAB' (V ($disk.Tab -eq '210,362,1,2,9' -and $arc.Tab -eq $disk.Tab -and $reg.Tab -eq '210,362,456,1,2,9')) ('disk {0}; archive {1}; plug-in {2}' -f $disk.Tab, $arc.Tab, $reg.Tab)
        $dup = { param($s) @($s.ToCharArray() | Group-Object | Where-Object { $_.Count -gt 1 }).Count }
        Row $case 'KEYS' (V ((& $dup $disk.Keys) -eq 0 -and (& $dup $reg.Keys) -eq 0 -and $disk.Keys.Length -eq 1 -and $reg.Keys.Length -eq 2)) ('disk {0}; plug-in {1}' -f (Esc $disk.Keys), (Esc $reg.Keys))
    }
    catch { Row $case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $case $id $null $before } }
}

# the Tab key in a panel's list (0 = left, 1 = right): the other panel becomes active
function Tab-Panel([int]$Id, [int]$From) {
    $l = @([Drv098f]::Kids((Get-Main $Id)) | Where-Object { [Drv098f]::Cls($_) -eq 'SalamanderItemsBox' -and [Drv098f]::IsWindowVisible($_) })[$From]
    [void][Drv098f]::Send($l, 0x0100, 9, 1, 30000); [void][Drv098f]::Send($l, 0x0101, 9, 0xC0000001, 30000); Start-Sleep -Milliseconds 500
}
# types a path, ticks or clears the box and presses OK; answers messages; returns what the dialog that comes back looks like
function Send-Path([int]$Id, [string]$Text, [bool]$Tick) {
    $d = Open-Cd $Id; $b = [Dlg547]::GetDlgItem($d, 456)
    [void][Drv098f]::SetText((Find-Ctl $d 210), $Text, 5000)
    if ($Tick) { Click $b; Start-Sleep -Milliseconds 300 }
    $r = [IntPtr]::Zero; [void][Drv098f]::SendMessageTimeoutW($b, 0x00F0, [IntPtr]::Zero, [IntPtr]::Zero, 0, 5000, [ref]$r)
    if (([int]$r -eq 1) -ne $Tick) { throw 'the box did not take the click' }
    Click-Ok $d; Start-Sleep -Milliseconds 900
    $o = [pscustomobject]@{ Msg = ''; Back = $false; Ticked = $false; Look = $null }
    for ($i = 0; $i -lt 6; $i++) {
        $w = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and [Drv098f]::IsWindowEnabled($_) }); if (-not $w.Count) { break }
        if ([Dlg547]::GetDlgItem($w[0], 210) -ne [IntPtr]::Zero) {
            [void][Drv098f]::SendMessageTimeoutW([Dlg547]::GetDlgItem($w[0], 456), 0x00F0, [IntPtr]::Zero, [IntPtr]::Zero, 0, 5000, [ref]$r)
            $o.Back = $true; $o.Ticked = [int]$r -eq 1; $o.Look = Look $w[0]; Close-Win $w[0]; Start-Sleep -Milliseconds 400; break
        }
        $o.Msg += (WinDesc $w[0]) + ' '; Click-Ok $w[0]; Start-Sleep -Milliseconds 700
    }
    return $o
}
# a path that cannot be opened: answers the messages, returns the dialog that comes back
function Fail-Again([int]$Id, [IntPtr]$D, [string]$Text) {
    [void][Drv098f]::SetText((Find-Ctl $D 210), $Text, 5000); Click-Ok $D; Start-Sleep -Milliseconds 900
    for ($i = 0; $i -lt 10; $i++) {
        $w = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and [Drv098f]::IsWindowEnabled($_) })
        if (-not $w.Count) { Start-Sleep -Milliseconds 300; continue }
        if ([Dlg547]::GetDlgItem($w[0], 210) -ne [IntPtr]::Zero) { return $w[0] }
        Click-Ok $w[0]; Start-Sleep -Milliseconds 700
    }
    throw 'the dialog did not come back'
}
function Run-Leaves([int]$Id) {
    Go $Id $RegBase
    $pol = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey('Software\Microsoft\Windows\CurrentVersion\Policies\System')
    $d = Open-Cd $Id; Click ([Dlg547]::GetDlgItem($d, 456)); Start-Sleep -Milliseconds 300
    try { $pol.SetValue('DisableRegistryTools', 1, 'DWord'); $a = Fail-Again $Id $d 'C:\Nothing\x' }
    finally { $pol.DeleteValue('DisableRegistryTools', $false); $pol.Close() }
    $l = Look $a; $on = [Drv098f]::GetText((Find-Ctl $a 210), 5000)
    [void][Drv098f]::SetText((Find-Ctl $a 210), 'C:\Windows', 5000); Click-Ok $a; Start-Sleep -Milliseconds 1500
    $m = @(foreach ($w in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { WinDesc $w; if ([Drv098f]::IsWindowEnabled($w)) { Close-Win $w; Start-Sleep -Milliseconds 400 } }) -join ' '
    foreach ($w in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { Close-Win $w; Start-Sleep -Milliseconds 400 }
    $loc = Get-Loc $Id
    Row 'BEH' 'LEAVES' (V (-not $l.Ctl[456].Visible -and -not $l.Ctl[456].Enabled -and -not $m -and $loc.TrimEnd('\') -ieq 'C:\Windows')) ('came back with "{0}": {1}; then C:\Windows: panel at {2} {3}' -f $on, (Geo $l), $loc, $m)
}
function Run-Live([int]$Id) {
    Go $Id 'C:\Windows'
    $was = [Scale547]::Get(); $d = Open-Cd $Id; $a = Look $d
    $to = $(if ($was[1] -gt $was[0]) { -1 } else { 1 })
    $e = [Scale547]::Set($was[1] + $to); Start-Sleep -Milliseconds 4000
    $b = Look $d; Shot $d 'live'; Close-Win $d; Start-Sleep -Milliseconds 600
    $c = See $Id 'live_new'
    [void][Scale547]::Set($was[1]); Start-Sleep -Milliseconds 3000
    if ($e -ne 0 -or $b.Dpi -eq $a.Dpi) { Row 'BEH' 'LIVE' 'NOT DRIVEN' ('scaling not changed: result {0}, steps {1}, dpi {2} -> {3}' -f $e, ($was -join ','), $a.Dpi, $b.Dpi); return }
    $worst = 0; foreach ($i in 1, 2, 9, 210, 362) { foreach ($f in 'L', 'T', 'R', 'B') { $worst = [Math]::Max($worst, [Math]::Abs($b.Ctl[$i].R.$f - $c.Ctl[$i].R.$f)) } }
    $worst = [Math]::Max($worst, [Math]::Abs($b.Client.B - $c.Client.B))
    Row 'BEH' 'LIVE' (V ($worst -le 3 -and -not $b.Ctl[456].Visible -and $b.Ctl[1].R.B -lt $b.Client.B)) ('dpi {0} -> {1}: {2}; after: {3}; opened there: {4}; worst difference {5} px' -f $a.Dpi, $b.Dpi, (Geo $a), (Geo $b), (Geo $c), $worst)
}
function Run-Behaviour {
    $id = $DrivePid; $before = Reports
    try {
        Go $id $RegBase
        $o = Send-Path $id 'C:\Windows' $false; $loc = Get-Loc $id
        Row 'BEH' 'PLAIN' (V ($loc.TrimEnd('\') -ieq 'C:\Windows')) ('box clear: ' + $loc + ' ' + $o.Msg)
        Go $id $RegBase
        $o = Send-Path $id 'C:\Windows' $true; $loc = Get-Loc $id
        Row 'BEH' 'SENT' (V ($loc -ieq ($RegBase + '\C:\Windows'))) ('box ticked: ' + $loc + ' ' + $o.Msg)
        Go $id $RegBase
        $o = Send-Path $id 'C:\Nothing' $true; $loc = Get-Loc $id
        Row 'BEH' 'AGAIN' (V ($o.Back -and $o.Ticked -and $o.Look.Ctl[456].Visible -and $o.Look.Ctl[456].Enabled -and $loc.TrimEnd('\') -ieq $RegBase)) ('dialog back {0}, ticked {1}; panel {2}; {3}' -f $o.Back, $o.Ticked, $loc, $o.Msg)
        # the left panel stays in the plug-in, the right one (disk) becomes active
        $reg = See $id 'x'
        Tab-Panel $id 0
        $act = See $id 'x'; $l = See $id 'x' 863
        Tab-Panel $id 1
        $r = See $id 'x' 864
        Row 'BEH' 'LEFTFS' (V (-not $act.Ctl[456].Visible -and -not $l.Ctl[456].Visible -and $r.Ctl[456].Visible -and $r.Ctl[456].Enabled)) ('right disk active: active {0}, left command {1}; left active: right command {2}' -f (Geo $act), (Geo $l), (Geo $r))
        foreach ($p in @(, @('FOLDERS', 'fld:\'))) {
            try {
                [void](Do-ChangeDir $id $p[1]); Start-Sleep -Milliseconds 2000
                foreach ($w in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { Out ('window: ' + (WinDesc $w)); Close-Win $w; Start-Sleep -Milliseconds 500 }
                $loc = Get-Loc $id
                if ($loc -notlike ($p[1].Substring(0, 4) + '*')) { Row 'BEH' $p[0] 'NOT DRIVEN' ('the panel is at ' + (Tail $loc 60)) } else { Check-With 'BEH' $p[0] (See $id ('beh_' + $p[0])) }
            }
            catch { Row 'BEH' $p[0] 'FAIL' $_.Exception.Message }
        }
        if ($Sandbox) { Run-Leaves $id; Run-Live $id }
    }
    catch { Row 'BEH' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'BEH' $id $null $before } }
}
if ($DrivePid) { # a worker
    $p = Get-Process -Id $DrivePid; [void]$p.Handle; $script:Procs[$DrivePid] = $p; [void]$Started.Add($DrivePid)
    if ($DriveCase -eq 'behaviour') { Run-Behaviour } else { $a = $DriveCase -split '-'; Run-Language $a[0] $a[1] }
    [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.UTF8Encoding($false)))
    exit 0
}
# starts the program once for every case (one after another: the language and the theme are read from the registry
# at the start), then drives all of them at the same time; nothing closes - and saves settings - before the last start
function Run-Wave([string[]]$Cases) {
    $run = @()
    foreach ($c in $Cases) {
        $a = $(if ($c -eq 'behaviour') { 'english', 'default' } else { $c -split '-' })
        & reg.exe add "$RegKey\Settings\Configuration" /v 'Language' /t REG_SZ /d ($a[0] + '.slg') /f | Out-Null
        & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d $(if ($a[1] -eq 'dark') { 1 } else { 0 }) /f | Out-Null
        $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'T547', '-l', ('"{0}"' -f $StartDir), '-r', ('"{0}"' -f $StartDir), '-p', '1') -PassThru
        [void]$Started.Add($p.Id)
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
        if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { Row $c 'START' 'FAIL' 'no main window'; continue }
        [void][Drv098f]::Send((Get-Main $p.Id), 0, 0, 0, 20000)
        $run += [pscustomobject]@{ Id = $p.Id; Case = $c; Out = (Join-Path $Root ('out_' + $c + '.txt')); W = $null }
    }
    foreach ($r in $run) {
        $cl = '-NoProfile -ExecutionPolicy Bypass -File "{0}" -Exe "{1}" -Repo "{2}" -Label "{3}" -DrivePid {4} -DriveCase {5} -OutFile "{6}"' -f $PSCommandPath, $Exe, $Repo, $Label, $r.Id, $r.Case, $r.Out
        if ($Sandbox) { $cl += ' -Sandbox' }
        if ($Shots) { $cl += ' -Shots "{0}"' -f $Shots }
        $r.W = Start-Process powershell.exe -PassThru -NoNewWindow -RedirectStandardOutput ($r.Out + '.log') -ArgumentList $cl
    }
    foreach ($r in $run) {
        if (-not $r.W.WaitForExit(180000)) { Stop-Process -Id $r.W.Id -Force; Row $r.Case 'WORKER' 'FAIL' 'no result in 180 s' }
        if (Test-Path -LiteralPath $r.Out) {
            foreach ($l in [IO.File]::ReadAllLines($r.Out)) { Out $l; if ($l -match '^(\S+)\s+(\S+)\s+(PASS|FAIL|NOT DRIVEN)\s') { [void]$script:Rows.Add([pscustomobject]@{ Case = $Matches[1]; Step = $Matches[2]; Verdict = $Matches[3] }) } }
        } else { Row $r.Case 'WORKER' 'FAIL' 'no output' }
    }
}

$backup = Join-Path $env:TEMP 'tc547_backup.reg'
if (Test-Path -LiteralPath $backup) { Write-Output "REFUSED: $backup exists - restore the registry from it first"; exit 98 }
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
$hk = [Microsoft.Win32.Registry]::CurrentUser
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir ($Root + '\z\sub'); WriteFile ($Root + '\z\sub\a.txt') 'x'
    [IO.Compression.ZipFile]::CreateFromDirectory($Root + '\z', $Zip)
    if ($Shots) { [void][IO.Directory]::CreateDirectory($Shots) }
    $hk.CreateSubKey($FixKey + '\base\C:\Windows').Close()
    Set-Config
    Out ('chdir547_probe {0}; {1}' -f $Label, (Get-Date -Format 'yyyy-MM-dd HH:mm'))
    $first = $true
    foreach ($t in $Themes) { Run-Wave (@($(if ($first -and $Behaviour) { 'behaviour' })) + @($Languages | ForEach-Object { $_ + '-' + $t }) | Where-Object { $_ }); $first = $false }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace); $nf = 1 }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    $hk.DeleteSubKeyTree($FixKey, $false)
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf += @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.UTF8Encoding($false))) }
}
exit $nf
