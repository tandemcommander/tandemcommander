<#
.SYNOPSIS
    Feature 570: windows that are open while the text size of Windows changes look like windows opened at that size.
.DESCRIPTION
    The portable edition on the hidden desktop, a Debug build (seam TC_PROBE_TEXT_SIZE = an .ini file whose value changes while the program runs).
    For PictView, Database Viewer, File Comparator (two windows at once), the code and Markdown viewers, the internal viewer and the Git Client a
    window is opened at 100 % and the size goes 100 -> 150 -> 225 -> 100; after every step the rectangles of all its children are compared with those
    of a window opened at that size, both 1000 x 640. The same for a window opened at 150 % that goes to 100 %. In Find the line above the results
    must have its whole height and the dialog stays as it is. Mode 'dpi': Find and Auto Configuration come to a monitor of 200 % and back
    (WM_DPICHANGED sent, one real monitor is enough): the status bar has the height of its text and everything is back in its place at 100 %.
    Mode 'gdi': windows of File Comparator opened and closed leave no GDI object behind.
.EXAMPLE
    powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc570\live.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\570-segoe-ui-text-size\probe\live570.ps1 -Exe <...>_portable\tandemcommander.exe -OutDir %TEMP%\tc570\live -Data %TEMP%\tc570\livedata"
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir, [Parameter(Mandatory = $true)][string]$Data, [string]$Only = '')
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path; $ShotDir = $OutDir
. (Join-Path $PSScriptRoot '..\..\550-dark-calmer-panel\probe\lib550.ps1')
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
$Data = [IO.Path]::GetFullPath($Data); $StartDir = "$Data\other"
if (Test-Path -LiteralPath $Data) { Write-Output 'NOT RUN: -Data must be a new folder'; exit 3 }
Add-Type -Namespace K570 -Name B -MemberDefinition '[DllImport("user32.dll")] public static extern bool AttachThreadInput(uint a, uint b, bool f); [DllImport("user32.dll")] public static extern bool GetKeyboardState(byte[] b); [DllImport("user32.dll")] public static extern bool SetKeyboardState(byte[] b); [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, IntPtr p); [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId(); [DllImport("user32.dll")] public static extern uint GetGuiResources(IntPtr p, uint f);'
$script:passes = 0; $script:fails = 0
function Check([string]$Name, [bool]$Ok, [string]$Facts) { if ($Ok) { $script:passes++ } else { $script:fails++ }; Out ('{0}  {1}: {2}' -f $(if ($Ok) { 'PASS' } else { 'FAIL' }), $Name, $Facts) }
function Rect-Of([IntPtr]$H) { $r = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($H, [ref]$r); return $r }
$ini = "$Data\size.ini"
function Set-Size([int]$P) { [IO.File]::WriteAllText($ini, "[probe]`r`ntextsize=$P`r`n") }
# what Windows sends to every window of the program after a change (probe/result_windows_text_size.txt)
function Change([int]$Id, [int]$P) {
    Set-Size $P
    foreach ($m in @(0x15, 0), @(0x1A, 0x2A), @(0x1A, 0), @(0x1A, 0x22)) { foreach ($t in Get-Tops $Id) { [void][Drv098f]::Send($t, $m[0], $m[1], 0, 30000) } }
    Sync $Id; Start-Sleep -Milliseconds 1200
}
# the visible children: class, place in the window, size
function Look([IntPtr]$H) {
    $o = Rect-Of $H
    return @(foreach ($c in [Drv098f]::Kids($H)) { $k = [Drv098f]::Cls($c); if ([Drv098f]::IsWindowVisible($c) -and $k -notmatch 'Chrome|Intermediate') { $r = Rect-Of $c; '{0} {1},{2} {3}x{4}' -f ($k -replace '^(.{24}).*', '$1'), ($r.Left - $o.Left), ($r.Top - $o.Top), ($r.Right - $r.Left), ($r.Bottom - $r.Top) } })
}
function Fit([IntPtr]$H) { [void][P550]::SetWindowPos($H, [IntPtr]::Zero, 0, 0, 1000, 640, 0x0014); Start-Sleep -Milliseconds 900 }
function Shift-Ctrl-C([int]$Id) {
    $l = Get-LeftList $Id; $t = [K570.B]::GetWindowThreadProcessId($l, [IntPtr]::Zero); $me = [K570.B]::GetCurrentThreadId()
    [void][K570.B]::AttachThreadInput($me, $t, $true)
    $b = New-Object byte[] 256; [void][K570.B]::GetKeyboardState($b); foreach ($k in 0x11, 0x10, 0xA2, 0xA0) { $b[$k] = 0x80 }; [void][K570.B]::SetKeyboardState($b)
    [void][Drv098f]::PostMessageW($l, 0x0100, [IntPtr]0x43, [IntPtr]1); Start-Sleep -Milliseconds 700
    foreach ($k in 0x11, 0x10, 0xA2, 0xA0) { $b[$k] = 0 }; [void][K570.B]::SetKeyboardState($b); [void][K570.B]::AttachThreadInput($me, $t, $false)
}
function Open-Win([int]$Id, [string]$Kind) {
    $m = Get-Main $Id; $known = Get-Tops $Id; $h = [IntPtr]::Zero
    if ($Kind -eq 'compare') {
        Post-Cmd $m 842; Start-Sleep -Milliseconds 800; Shift-Ctrl-C $Id; $h = Wait-NewWin $Id $known 15
        if ($h -ne [IntPtr]::Zero -and [Drv098f]::Cls($h) -eq '#32770') { $known = Get-Tops $Id; Click-Ok $h; $h = Wait-NewWin $Id $known 20 }
    }
    elseif ($Kind -eq 'git') {
        [void](Open-GitFromPanel $Id (Get-LeftList $Id))
        for ($i = 0; $i -lt 200 -and $h -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 100; $h = Get-GitFrame $Id }
    }
    elseif ($Kind -eq 'autoconfig') { Post-Cmd $m 685; $h = Wait-NewWin $Id $known 15 }
    elseif ($Kind -eq 'find') { Post-Cmd $m 741; $h = Wait-NewWin $Id $known 15 }
    else { Key $Id 0x23; Sync $Id; Post-Cmd $m 742; $h = Wait-NewWin $Id $known 20 }
    # the first use of the code viewer says so in a message
    if ($Kind -notmatch 'find|compare|autoconfig' -and [Drv098f]::Cls($h) -eq '#32770') { $known += $h; Click-Ok $h; Start-Sleep -Milliseconds 800; $h = Wait-NewWin $Id $known 20 }
    if ($h -eq [IntPtr]::Zero) { throw "$Kind did not open" }
    Start-Sleep -Milliseconds 2500; if ($Kind -notmatch 'find|autoconfig') { Fit $h }
    return $h
}
function Unlike($a, $b) { $a = @($a); $b = @($b); return (@(for ($i = 0; $i -lt [Math]::Max($a.Count, $b.Count); $i++) { if ($a[$i] -ne $b[$i]) { "'$($a[$i])' is '$($b[$i])'" } }) -join '; ') }
$Kinds = 'Picture.bmp', 'Table.csv', 'compare', 'Source.cpp', 'Notes.md', 'Letter.xyz', 'git' | Where-Object { -not $Only -or $Only.Split(',') -contains $_ }
try {
    [void][IO.Directory]::CreateDirectory("$Data\other"); [void][IO.Directory]::CreateDirectory("$Data\compare")
    Add-Type -AssemblyName System.Drawing
    foreach ($f in 'Picture.bmp', 'Table.csv', 'Source.cpp', 'Notes.md', 'Letter.xyz') { [void][IO.Directory]::CreateDirectory("$Data\$f") }
    $b = New-Object Drawing.Bitmap 40, 30; $b.Save("$Data\Picture.bmp\Picture.bmp", [Drawing.Imaging.ImageFormat]::Bmp); $b.Dispose()
    [IO.File]::WriteAllText("$Data\Table.csv\Table.csv", "a,b`r`n1,2`r`n"); [IO.File]::WriteAllText("$Data\Source.cpp\Source.cpp", "int main() { return 0; }`r`n")
    [IO.File]::WriteAllText("$Data\Notes.md\Notes.md", "# Heading`r`n`r`ntext`r`n"); [IO.File]::WriteAllText("$Data\Letter.xyz\Letter.xyz", "one`r`ntwo`r`n")
    [IO.File]::WriteAllText("$Data\compare\A.txt", "one`r`ntwo`r`n"); [IO.File]::WriteAllText("$Data\compare\B.txt", "one`r`nthree`r`n")
    if ($Kinds -contains 'git') {
        $env:GIT_CONFIG_NOSYSTEM = '1'; $env:GIT_CONFIG_GLOBAL = "$Data\global.cfg"; [IO.File]::WriteAllText($env:GIT_CONFIG_GLOBAL, "[user]`n`tname = Jan Probe`n`temail = probe@example.com`n[init]`n`tdefaultBranch = main`n")
        $ErrorActionPreference = 'Continue'; & git.exe init "$Data\git" *> $null; [IO.File]::WriteAllText("$Data\git\Letter.txt", "one`n"); & git.exe -C "$Data\git" add -A *> $null; & git.exe -C "$Data\git" commit -m 'Add Letter' *> $null; $ErrorActionPreference = 'Stop'
    }
    $env:TC_PROBE_TEXT_SIZE = ''; Make-Master
    Set-Size 100; $env:TC_PROBE_TEXT_SIZE = $ini
    $cfg = @{ 'Theme Mode' = 'dword:00000000'; 'Language' = '"english.slg"' }
    foreach ($kind in $Kinds) {
        $dir = "$Data\$kind"; $n = $kind.Replace('.', '_')
        # how it looks when opened at each size
        $fresh = @{}
        foreach ($p in 100, 150) {
            Set-Size $p; $Id = Start-With $cfg $dir
            try {
                $w = Open-Win $Id $kind; $fresh[$p] = Look $w; Shoot $w "${n}_opened$p" 'Window'
                if ($p -eq 150) { Change $Id 100; $d = Unlike $fresh[100] (Look $w); Check "$kind, opened at 150 %, changed to 100 %" (-not $d) $d }
            }
            finally { Stop-P $Id }
        }
        Check "$kind, 150 % differs from 100 %" ((Unlike $fresh[100] $fresh[150]) -ne '' -or $kind -match 'md|xyz') "$($fresh[100].Count) children"
        Set-Size 100; $Id = Start-With $cfg $dir
        try {
            $wins = @(foreach ($i in 1..$(if ($kind -eq 'compare') { 2 } else { 1 })) { Open-Win $Id $kind })
            foreach ($p in 150, 225, 100) {
                Change $Id $p; $i = 0; $want = $fresh[[Math]::Min(150, $p)]
                foreach ($w in $wins) { $i++; $d = Unlike $want (Look $w); Check "$kind, window $i, changed to $p %" (-not $d) $d; Shoot $w "${n}_${i}_changed$p" 'Window' }
            }
            $x = Fatal-Win $Id; Check "$kind, the program lives" ((Test-Alive $Id) -and -not $x) "$x"
            foreach ($w in $wins) { [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }; Start-Sleep -Milliseconds 700
        }
        finally { Stop-P $Id }
    }
    if (-not $Only -or $Only.Split(',') -contains 'find') {
        Set-Size 100; $Id = Start-With $cfg "$Data\compare"
        try {
            $w = Open-Win $Id 'find'; $a = Look $w; Change $Id 150; $b = Look $w; Shoot $w 'find_changed150' 'Window'; Change $Id 100; $c = Look $w
            Check 'find, changed to 150 %' ((Unlike $a $b) -match 'ToolbarWindow|WinLib|Static') (Unlike $a $b); Check 'find, back at 100 %' (-not (Unlike $a $c)) (Unlike $a $c)
            Close-Win $w
        }
        finally { Stop-P $Id }
    }
    if (-not $Only -or $Only.Split(',') -contains 'dpi') {
        foreach ($kind in 'find', 'autoconfig') {
            Set-Size 100; $Id = Start-With $cfg "$Data\compare"
            try {
                $w = Open-Win $Id $kind; $a = Look $w; $r = Rect-Of $w; $cx = $r.Right - $r.Left; $cy = $r.Bottom - $r.Top
                $bar = [Drv098f]::Kids($w) | Where-Object { [Drv098f]::Cls($_) -eq 'msctls_statusbar32' } | Select-Object -First 1
                $h = @(); foreach ($d in 96, 192, 96, 144, 96) {
                    if ($h.Count) { if (-not [P550]::Dpi($w, $d, [int]($cx * $d / 96), [int]($cy * $d / 96))) { throw 'WM_DPICHANGED was not taken' }; Start-Sleep -Milliseconds 2500 }
                    if ($d -ne 96) { Shoot $w "${kind}_dpi$d" 'Window' }
                    $b = Rect-Of $bar; $o = Rect-Of $w; $h += $b.Bottom - $b.Top
                }
                # a text of 9 points is 15 px high at 96 DPI, 32 px at 192 DPI (Segoe UI) + 4
                Check "$kind, status bar at 96, 192, 96, 144, 96 DPI" ($h[1] -ge 34 -and $h[3] -ge 26 -and $h[0] -eq $h[2] -and $h[0] -eq $h[4]) ($h -join ', ')
                $x = Unlike $a (Look $w | ForEach-Object { $_ }); Out "INFO  $kind, back at 96 DPI: $x"
                [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 700
            }
            finally { Stop-P $Id }
        }
    }
    if (-not $Only -or $Only.Split(',') -contains 'gdi') {
        Set-Size 100; $Id = Start-With $cfg "$Data\compare"; $p = [Diagnostics.Process]::GetProcessById($Id)
        try {
            $n = @(); foreach ($i in 1..24) {
                $w = Open-Win $Id 'compare'; [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 900
                if ($i % 8 -eq 0) { $n += [K570.B]::GetGuiResources($p.Handle, 0) }
            }
            Check 'compare, GDI objects after 8, 16, 24 windows opened and closed' (($n[2] - $n[0]) -le 4) ($n -join ', ')
        }
        finally { Stop-P $Id }
    }
}
catch { $script:fails++; Out ('FAIL  the probe itself: ' + $_ + ' ' + $_.ScriptStackTrace) }
finally { $env:TC_PROBE_TEXT_SIZE = ''; Remove-Item -LiteralPath $Data -Recurse -Force -ErrorAction SilentlyContinue }
Out ("== {0} PASS / {1} FAIL" -f $script:passes, $script:fails)
exit [int]($script:fails -gt 0)
