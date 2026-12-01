<#
.SYNOPSIS
    Feature 440 probe: PictView's View Bitmap from Clipboard / Paste (CMD_PASTE) and the viewer's
    "could not open" message (OpenFile's text factored into ShowOpenError).

.DESCRIPTION
    The clipboard is the maintainer's: this probe NEVER writes, empties or replaces it. It only
    looks at what it holds (OpenClipboard(NULL), IsClipboardFormatAvailable, GetClipboardData +
    GetObject for the size of a bitmap, CloseClipboard) and records the format and size, never the
    content. Which paste row runs depends on that state:

      paste-bitmap   the clipboard holds a bitmap W x H: Paste (CMD_PASTE 105 posted to the viewer
                     that shows pic.png 40 x 30) must show it - the title names <Clipboard> and
                     W x H - with no message box; the clipboard's sequence number is unchanged.
                     Before 440: nothing happens (the title stays pic.png 40 x 30).
      paste-none     the clipboard holds no bitmap: Paste must show the message "Could not open
                     file <Clipboard>: ..." and the viewer must keep pic.png 40 x 30.
                     Before 440: no message at all (silent failure).
      paste-busy     the clipboard could not be opened by the probe either (another program holds
                     it, a locked workstation): Paste must show the message, keep pic.png.
      paste-loading  CMD_PASTE posted 3 x right after the viewer of a 9000 x 7000 PNG appears
                     (during its decode): postponed (review 1) - one message, no hang, no crash.
      bad-file       F3 on a damaged bad.png: the message "Could not open file <path>:" with the
                     engine's reason (the text OpenFile showed before 440 - both builds).
      key            Ctrl+Shift+B in a panel: NOT DRIVEN (no real keyboard on a hidden desktop);
                     the key only opens a viewer that posts the same CMD_PASTE.

    Fixtures under %TEMP%\tc440\p (made with System.Drawing; removed at the end, explicit root
    only). The configuration key HKCU\Software\Tandem Commander is exported before, restored and
    SHA-256-verified after. MUST run through tools\run_on_hidden_desktop.ps1. Refuses while another
    tandemcommander.exe runs. Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$OutFile,
    [string[]]$Only
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or ($Only -contains $n) -or (@($Only | Where-Object { $n -like $_ }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('REFUSED: tandemcommander.exe already runs: ' + (($others | ForEach-Object { '' + $_.Id + ' ' + $_.Path }) -join '; ')); exit 99 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
Add-Type -AssemblyName System.Drawing
if (-not ('Clip440' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Clip440
{
    [StructLayout(LayoutKind.Sequential)] struct BITMAP { public int bmType, bmWidth, bmHeight, bmWidthBytes; public ushort bmPlanes, bmBitsPixel; public IntPtr bmBits; }
    [DllImport("user32.dll", SetLastError = true)] static extern bool OpenClipboard(IntPtr h);
    [DllImport("user32.dll")] static extern bool CloseClipboard();
    [DllImport("user32.dll")] static extern IntPtr GetClipboardData(uint f);
    [DllImport("user32.dll")] public static extern bool IsClipboardFormatAvailable(uint f);
    [DllImport("user32.dll")] public static extern uint GetClipboardSequenceNumber();
    [DllImport("gdi32.dll")] static extern int GetObjectW(IntPtr h, int size, out BITMAP bm);
    // read only: "bitmap WxH", "none", or "busy <error>"
    // read only: can this desktop open the clipboard at all? ("ok" or the error) - measured: the
    // hidden desktop cannot (error 5), while IsClipboardFormatAvailable answers
    public static string CanOpen()
    {
        if (!OpenClipboard(IntPtr.Zero)) return "error " + Marshal.GetLastWin32Error();
        CloseClipboard(); return "ok";
    }
    public static string State()
    {
        if (!IsClipboardFormatAvailable(2)) return "none";
        bool opened = false; int err = 0;
        for (int i = 0; i < 5 && !opened; i++) { if (i > 0) System.Threading.Thread.Sleep(20); opened = OpenClipboard(IntPtr.Zero); if (!opened) err = Marshal.GetLastWin32Error(); }
        if (!opened) return "busy " + err;
        try
        {
            IntPtr h = GetClipboardData(2);
            if (h == IntPtr.Zero) return "none";
            BITMAP bm; if (GetObjectW(h, Marshal.SizeOf(typeof(BITMAP)), out bm) == 0) return "busy getobject";
            return "bitmap " + bm.bmWidth + "x" + Math.Abs(bm.bmHeight);
        }
        finally { CloseClipboard(); }
    }
}
'@
}

$Root = $TempRoot + '\tc440\p'
$StartDir = $Root + '\start'
$Dir = $Root + '\img'
function Sync([int]$Id) { [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 20000) }
function Focus-File([int]$Id, [string]$Full) { [void](Do-ChangeDir $Id $Full); [void](Serve $Id 8); Sync $Id }
function Open-Viewer([int]$Id, [double]$Seconds = 30) {
    $known = Get-Tops $Id
    Post-Cmd (Get-Main $Id) 742   # F3 (View)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        $w = @(Get-Tops $Id | Where-Object { $known -notcontains $_ -and [Drv098f]::Cls($_) -ne '#32770' }) | Select-Object -First 1
        if ($w) { Start-Sleep -Milliseconds 1500; return $w }
        Start-Sleep -Milliseconds 200
    }
    return [IntPtr]::Zero
}
function Wait-Box([int]$Id, $Known, [double]$Seconds = 8) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        $b = @(Get-Tops $Id | Where-Object { $Known -notcontains $_ -and [Drv098f]::Cls($_) -eq '#32770' }) | Select-Object -First 1
        if ($b) { Start-Sleep -Milliseconds 700; return $b }
        Start-Sleep -Milliseconds 150
    }
    return [IntPtr]::Zero
}
function Dims([string]$t) { if ($t -match '\((\d+) x (\d+) x ') { return ('{0}x{1}' -f $Matches[1], $Matches[2]) }; return '?' }
function Make-Png([string]$Full, [int]$W, [int]$H) {
    $b = New-Object System.Drawing.Bitmap $W, $H
    $g = [System.Drawing.Graphics]::FromImage($b); $g.Clear([System.Drawing.Color]::FromArgb(255, 30, 120, 200)); $g.Dispose()
    $b.Save($Full, [System.Drawing.Imaging.ImageFormat]::Png); $b.Dispose()
}
function Start-P([string]$Left) {
    $a = @('-t', 'T440', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $StartDir), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    Sync $p.Id
    Start-Sleep -Milliseconds 1500
    return $p.Id
}
function Close-Boxes([int]$Id) {
    foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' })) { Close-Win $h; Start-Sleep -Milliseconds 400 }
}
function End-P([string]$Case, [int]$Id, $Before) {
    foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }
    Start-Sleep -Milliseconds 800
    Close-Boxes $Id
    End-Row $Case $Id $null $Before
}

function Run-Paste {
    $state = [Clip440]::State()
    $case = if ($state -like 'bitmap*') { 'paste-bitmap' } elseif ($state -eq 'none') { 'paste-none' } else { 'paste-busy' }
    if (-not (Want $case) -and -not (Want 'paste')) { return }
    $id = 0; $before = Reports
    try {
        $id = Start-P $Dir
        Focus-File $id ($Dir + '\pic.png')
        $w = Open-Viewer $id
        if ($w -eq [IntPtr]::Zero) { Row $case 'OPEN' 'FAIL' 'no viewer for pic.png'; return }
        $t0 = [Drv098f]::Txt($w)
        Row $case 'OPEN' (V ((Dims $t0) -eq '40x30')) ("viewer title before Paste: '{0}' ({1})" -f (Esc $t0), (Dims $t0))
        $state = [Clip440]::State(); $seq0 = [Clip440]::GetClipboardSequenceNumber()
        $case2 = if ($state -like 'bitmap*') { 'paste-bitmap' } elseif ($state -eq 'none') { 'paste-none' } else { 'paste-busy' }
        if ($case2 -ne $case) { Row $case 'STATE' 'NOT DRIVEN' ("the clipboard changed while the probe ran ({0} -> {1})" -f $case, $case2); return }
        $known = Get-Tops $id
        Post-Cmd $w 105   # CMD_PASTE
        $box = Wait-Box $id $known 6
        $boxText = if ($box -ne [IntPtr]::Zero) { WinDesc $box } else { '' }
        if ($box -ne [IntPtr]::Zero) { Close-Win $box; Start-Sleep -Milliseconds 600 }
        Start-Sleep -Milliseconds 800
        $t1 = [Drv098f]::Txt($w); $seq1 = [Clip440]::GetClipboardSequenceNumber()
        $facts = "clipboard: {0} (only its format and size were read; OpenClipboard from this desktop: {6}); after Paste title '{1}' ({2}); box: {3}; clipboard sequence {4} -> {5}" -f $state, (Esc $t1), (Dims $t1), $(if ($boxText) { $boxText } else { 'none' }), $seq0, $seq1, ([Clip440]::CanOpen())
        if ($case -eq 'paste-bitmap') {
            $want = ($state -split ' ')[1]
            $ok = (-not $boxText) -and ($t1 -match 'Clipboard') -and ((Dims $t1) -eq $want) -and ($seq0 -eq $seq1)
        }
        else {
            $ok = ($boxText -match 'Could not open file') -and ($boxText -match 'Clipboard') -and ((Dims $t1) -eq '40x30') -and ($t1 -match 'pic\.png') -and ($seq0 -eq $seq1)
        }
        Row $case 'PASTE' (V $ok) $facts
    }
    catch { Row $case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-P $case $id $before } }
}

# review 1 (MUST 1): Paste while the viewer decodes must not open over the image being decoded -
# 440 postpones it (load canceled, paste after it). Here the clipboard cannot be opened (hidden
# desktop), so the paste ends in its message; the row proves the postponement neither hangs nor
# crashes, and records what the window shows afterwards.
function Run-PasteLoading {
    $case = 'paste-loading'
    if (-not (Want $case)) { return }
    $id = 0; $before = Reports
    try {
        $id = Start-P $Dir
        Focus-File $id ($Dir + '\big.png')
        $known = Get-Tops $id
        Post-Cmd (Get-Main $id) 742
        $w = [IntPtr]::Zero; $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 30 -and $w -eq [IntPtr]::Zero) {
            $w = @(Get-Tops $id | Where-Object { $known -notcontains $_ -and [Drv098f]::Cls($_) -ne '#32770' }) | Select-Object -First 1
            if (-not $w) { $w = [IntPtr]::Zero; Start-Sleep -Milliseconds 20 }
        }
        if ($w -eq [IntPtr]::Zero) { Row $case 'OPEN' 'FAIL' 'no viewer for big.png'; return }
        $tPost = $sw.Elapsed.TotalMilliseconds
        for ($i = 0; $i -lt 3; $i++) { Post-Cmd $w 105; Start-Sleep -Milliseconds 60 }   # like Ctrl+V pressed during the load
        $known2 = @($known) + @($w)
        $boxes = @(); $sw2 = [Diagnostics.Stopwatch]::StartNew()
        while ($sw2.Elapsed.TotalSeconds -lt 20) {
            $b = Wait-Box $id ($known2 + $boxes) 3
            if ($b -eq [IntPtr]::Zero) { break }
            $boxes += $b; $script:lastBox = WinDesc $b; Close-Win $b; Start-Sleep -Milliseconds 500
        }
        $alive = Test-Alive $id
        $resp = $alive -and [Drv098f]::Send($w, 0, 0, 0, 10000)
        $t = if ($alive) { [Drv098f]::Txt($w) } else { '<gone>' }
        $ok = $alive -and $resp -and ($boxes.Count -ge 1) -and ($script:lastBox -match 'Could not open file') -and ($script:lastBox -match 'Clipboard')
        Row $case 'PASTE' (V $ok) ("viewer seen after {0:N0} ms, 3 x CMD_PASTE posted; boxes {1} (last: {2}); alive {3}, responding {4}; title now '{5}' ({6})" -f $tPost, $boxes.Count, $script:lastBox, $alive, $resp, (Esc $t), (Dims $t))
    }
    catch { Row $case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-P $case $id $before } }
}

function Run-BadFile {
    $case = 'bad-file'
    if (-not (Want $case)) { return }
    $id = 0; $before = Reports
    try {
        $id = Start-P $Dir
        Focus-File $id ($Dir + '\bad.png')
        $known = Get-Tops $id
        $w = Open-Viewer $id
        $box = Wait-Box $id (@($known) + @($w)) 10
        $boxText = if ($box -ne [IntPtr]::Zero) { WinDesc $box } else { '' }
        if ($box -ne [IntPtr]::Zero) { Close-Win $box; Start-Sleep -Milliseconds 600 }
        $ok = ($boxText -match 'Could not open file') -and ($boxText -match 'bad\.png')
        Row $case 'MSG' (V $ok) ("box: {0}" -f $(if ($boxText) { $boxText } else { 'none' }))
    }
    catch { Row $case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-P $case $id $before } }
}

# ---- main ------------------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc440_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir $Dir
    Make-Png ($Dir + '\pic.png') 40 30
    Make-Png ($Dir + '\big.png') 9000 7000
    [IO.File]::WriteAllBytes($LP + $Dir + '\bad.png', [byte[]](0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10))
    Set-Config
    Out ("pv440_probe (feature 440)")
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; desktop '{1}'; registry key existed {2}; backup SHA-256 {3}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), [DeskLib098]::Name(), $existed, $(if ($existed) { (Get-FileHash -LiteralPath $backup).Hash } else { '-' }))
    Out ''
    Run-Paste
    Run-PasteLoading
    Run-BadFile
    if (Want 'key') { Row 'key' 'KEY' 'NOT DRIVEN' 'Ctrl+Shift+B needs a real keyboard (modifier state); it opens a viewer that posts the same CMD_PASTE - a person step' }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } }
    catch { Out ("Fixture: could not delete $Root : " + $_.Exception.Message) }
    $leftover = @($Started | Where-Object { Test-Alive $_ })
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, $leftover.Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf
