# Feature 550: helpers of the probes (dot-sourced; needs $Exe and $OutDir). Windows PowerShell 5.1, pure ASCII.
# They drive the PORTABLE edition only (its settings are a file next to the program): the registry key of the
# installed edition and the maintainer's own running copy are never touched.
$ErrorActionPreference = 'Stop'
$Exe = [IO.Path]::GetFullPath($Exe)
if ($Exe -notmatch '_portable\\tandemcommander\.exe$') { Write-Output 'NOT RUN: only the portable edition'; exit 3 }
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object { $_.Path -ieq $Exe }).Count) { Write-Output 'NOT RUN: this copy already runs'; exit 3 }
$OutDir = [IO.Path]::GetFullPath($OutDir); $keepOut = $OutDir
. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
$OutDir = $keepOut # the library has one of its own
. (Join-Path $PSScriptRoot '..\..\..\tools\probe_capture.ps1')
if (-not ('P550' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
public static class P550
{
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int cx, int cy, uint f);
    [DllImport("user32.dll")] public static extern bool RedrawWindow(IntPtr h, IntPtr r, IntPtr g, uint f);
    [DllImport("user32.dll")] public static extern bool EnableWindow(IntPtr h, bool e);
    [DllImport("user32.dll")] public static extern int GetWindowLongW(IntPtr h, int i);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint ms, out IntPtr r);
    // the window comes to a monitor of another scaling (as feature 536 does: Windows hands the rectangle over itself)
    public static bool Dpi(IntPtr h, int dpi, int cx, int cy)
    {
        GCHandle g = GCHandle.Alloc(new int[] { 0, 0, cx, cy }, GCHandleType.Pinned);
        IntPtr r;
        try { return SendMessageTimeoutW(h, 0x02E0, (IntPtr)((dpi << 16) | dpi), g.AddrOfPinnedObject(), 2, 10000, out r) != IntPtr.Zero; }
        finally { g.Free(); }
    }
    // milliseconds of n whole repaints of a window (Windows waits for each: RDW_UPDATENOW)
    public static double Paint(IntPtr h, int n)
    {
        var w = Stopwatch.StartNew();
        for (int i = 0; i < n; i++) RedrawWindow(h, IntPtr.Zero, IntPtr.Zero, 0x0001 | 0x0100);
        return w.Elapsed.TotalMilliseconds / n;
    }
}
'@
}
$Reg = Join-Path (Split-Path -Parent $Exe) 'settings\tandemcommander.reg'
$UU = New-Object Text.UnicodeEncoding($false, $true)
[void][IO.Directory]::CreateDirectory($OutDir)
$script:Master = $null

function Write-Settings([string]$Text) {
    [void][IO.Directory]::CreateDirectory((Split-Path -Parent $Reg))
    [IO.File]::WriteAllText($Reg, $Text, $UU)
}
function Sync([int]$Id) { [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000) }
function Stop-P([int]$Id) {
    if (-not (Test-Alive $Id)) { return }
    [void][Drv098f]::PostMessageW((Get-Main $Id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 25 -and (Test-Alive $Id)) {
        foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' })) { $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1; if ($b) { Click $b } }
        Start-Sleep -Milliseconds 150
    }
    if (Test-Alive $Id) { Out 'did not exit in 25 s - ended by the probe'; Kill-Mine $Id }
}
# the first start: the program writes its whole configuration; every later start gets it with some values changed
function Make-Master {
    $k = 'HKEY_CURRENT_USER\Software\Tandem Commander\Settings'
    Write-Settings ("Windows Registry Editor Version 5.00`r`n`r`n[$k]`r`n`r`n[$k\Configuration]`r`n`"Language`"=`"english.slg`"`r`n`r`n[$k\Configuration\Confirmation]`r`n`"Close Salamander`"=dword:00000000`r`n`r`n[$k\Version]`r`n`"Configuration`"=dword:0000006a`r`n`r`n")
    $id = Start-Tc $StartDir
    [void](Serve $id 10)
    Stop-P $id
    $script:Master = [IO.File]::ReadAllText($Reg)
    [IO.File]::WriteAllText(($OutDir + '\master_' + (Split-Path -Leaf (Split-Path -Parent $Exe)) + '.reg'), $script:Master, $UU)
}
# replaces values of one key of a settings text: @{ 'name' = 'dword:00000001' }
function Edit-Key([string]$Text, [string]$KeyRx, [hashtable]$Values) {
    $parts = [regex]::Split($Text, '(?m)^(?=\[)')
    $n = 0
    for ($i = 0; $i -lt $parts.Count; $i++) {
        if ($parts[$i] -notmatch ('^\[[^\]\r\n]*' + $KeyRx + '\]')) { continue }
        $n++
        foreach ($v in $Values.Keys) {
            $line = '"' + $v + '"=' + $Values[$v]
            $rx = '(?m)^"' + [regex]::Escape($v) + '"=.*$'
            if ($parts[$i] -match $rx) { $parts[$i] = [regex]::Replace($parts[$i], '(?m)^"' + [regex]::Escape($v) + '"=[^\r\n]*', $line) }
            else { $parts[$i] = $parts[$i].TrimEnd() + "`r`n" + $line + "`r`n`r`n" }
        }
    }
    if ($n -ne 1) { throw "key $KeyRx found $n times" }
    return ($parts -join '')
}
function Start-With([hashtable]$Cfg, [string]$Left, [int]$Dpi = 0, [bool]$ExtColumn = $false) {
    $t = Edit-Key $script:Master '\\Settings\\Configuration' $Cfg
    if ($ExtColumn) { $t = Edit-Key $t '\\View Templates\\3' @{ 'Flags' = 'dword:00000075' } }
    # the highlighting of encrypted files (green) is asked to colour read-only ones: nothing is encrypted for the probe
    $t = [regex]::Replace($t, '(?m)^"(Attributes|Valid Attributes)"=dword:00004000', '"$1"=dword:00000001')
    Write-Settings $t
    $id = Start-Tc $Left
    [void](Serve $id 6)
    $m = Get-Main $id
    [void][P550]::SetWindowPos($m, [IntPtr]::Zero, 0, 0, 1500, 760, 0x0014)
    if ($Dpi) { if (-not [P550]::Dpi($m, $Dpi, 1500, 760)) { throw 'WM_DPICHANGED was not taken' }; Start-Sleep -Milliseconds 1500 }
    Sync $id; Start-Sleep -Milliseconds 700
    return $id
}
function Shoot([IntPtr]$H, [string]$Name, [string]$Mode = 'Client') {
    if (-not (Save-ProbeCapture -Hwnd $H -Path (Join-Path $OutDir ($Name + '.png')) -Mode $Mode)) { Out ("no picture {0}: {1}" -f $Name, [TcProbeCapture]::Refusal) }
}
