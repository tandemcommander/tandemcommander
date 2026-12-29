<#
.SYNOPSIS
    Feature 570: the running program in Segoe UI at several text sizes of Windows, both themes.
.DESCRIPTION
    The portable edition (settings of its own, lib550.ps1) on the hidden desktop. The text size comes from the seam TC_PROBE_TEXT_SIZE of a
    Debug build, the maintainer's Windows is not touched. For every run (theme : language : percent [: DPI]) the main window, a menu and
    several dialogs are pictured, and their sizes written; 225 % must give the sizes of 150 % and 100 % the smallest ones.
    The real setting of Windows and its change while the program runs: sbx570.ps1.
.EXAMPLE
    powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc570\run.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\570-segoe-ui-text-size\probe\run570.ps1 -Exe <...>_portable\tandemcommander.exe -OutDir %TEMP%\tc570\run -Data %TEMP%\tc570\data"
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir, [Parameter(Mandatory = $true)][string]$Data,
      [string]$Runs = 'Default:english:100,Default:english:150,Default:english:225,Dark:english:100,Dark:english:150,Dark:czech:150,Default:german:150:144', [switch]$NoChange)
. (Join-Path $PSScriptRoot '..\..\550-dark-calmer-panel\probe\lib550.ps1')
$Data = [IO.Path]::GetFullPath($Data); $StartDir = "$Data\other"
if (Test-Path -LiteralPath $Data) { Write-Output 'NOT RUN: -Data must be a new folder'; exit 3 }
$script:passes = 0; $script:fails = 0
function Check([string]$Name, [bool]$Ok, [string]$Facts) { if ($Ok) { $script:passes++ } else { $script:fails++ }; Out ('{0}  {1}: {2}' -f $(if ($Ok) { 'PASS' } else { 'FAIL' }), $Name, $Facts) }
function Size-Of([IntPtr]$H) { $r = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($H, [ref]$r); return @(($r.Right - $r.Left), ($r.Bottom - $r.Top)) }
# command, name: Configuration, Find, About, Create Directory, Change Attributes, Plugins Manager, Pack, Copy
$Dialogs = @(@(686, 'config'), @(741, 'find'), @(2216, 'about'), @(730, 'createdir'), @(748, 'attributes'), @(815, 'plugins'), @(850, 'pack'), @(727, 'copy'))
$sizes = @{}
try {
    [void][IO.Directory]::CreateDirectory("$Data\other")
    [void][IO.Directory]::CreateDirectory("$Data\left\Folder")
    foreach ($n in 'Letter.txt', 'Report.docx', 'Table.xlsx') { [IO.File]::WriteAllText("$Data\left\$n", 'text') }
    $env:TC_PROBE_TEXT_SIZE = ''
    Make-Master
    foreach ($run in $Runs.Split(',')) {
        $theme, $lang, $percent, $dpi = $run.Split(':'); $n = $run.Replace(':', '_')
        $env:TC_PROBE_TEXT_SIZE = $percent; $s = @{}
        $Id = Start-With @{ 'Theme Mode' = ('dword:0000000' + [int]($theme -eq 'Dark')); 'Language' = "`"$lang.slg`"" } "$Data\left" ([int]$dpi)
        try {
            $main = Get-Main $Id
            Key $Id 0x24; Key $Id 0x28; Key $Id 0x28; Sync $Id
            Shoot $main "${n}_main" 'Window'
            # the heights of the bars of the main window
            $bars = foreach ($c in 'ReBarWindow32', 'SalamanderItemsBox') { $h = @([Drv098f]::Kids($main) | Where-Object { [Drv098f]::Cls($_) -eq $c -and [Drv098f]::IsWindowVisible($_) })[0]; if ($h) { (Size-Of $h)[1] } }
            $s['main'] = $bars -join '/'
            # a menu of the program: it closes by itself soon on this desktop, so it is pictured at once
            $rebar = @([Drv098f]::Kids($main) | Where-Object { [Drv098f]::Cls($_) -eq 'ReBarWindow32' })[0]
            $bar = @([Drv098f]::Kids($rebar) | Sort-Object { $r = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($_, [ref]$r); $r.Top })[0]
            for ($try = 0; $try -lt 6 -and -not $s.ContainsKey('menu'); $try++) {
                $known = Get-Tops $Id; $y = [int]((Size-Of $bar)[1] / 2); $lp = [IntPtr](($y -shl 16) -bor 70)
                [void][Drv098f]::PostMessageW($bar, 0x0201, [IntPtr]1, $lp); [void][Drv098f]::PostMessageW($bar, 0x0202, [IntPtr]::Zero, $lp)
                $sw = [Diagnostics.Stopwatch]::StartNew()
                while ($sw.Elapsed.TotalSeconds -lt 1.5) {
                    $p = @(Get-Tops $Id | Where-Object { $known -notcontains $_ })
                    if ($p.Count) { $z = Size-Of $p[0]; if ($z[0] -gt 30 -and $z[1] -gt 60) { Start-Sleep -Milliseconds 60; Shoot $p[0] "${n}_menu" 'Window'; $s['menu'] = $z -join 'x'; break } }
                    Start-Sleep -Milliseconds 20
                }
                Start-Sleep -Milliseconds 700
            }
            if (-not $s.ContainsKey('menu')) { Check "$run, menu" $false 'did not open' }
            foreach ($d in $Dialogs) {
                $h = Open-ByCmd $Id $d[0] 12
                if ($h -eq [IntPtr]::Zero) { Check "$run, $($d[1])" $false 'did not open'; continue }
                Start-Sleep -Milliseconds 500; $s[$d[1]] = (Size-Of $h) -join 'x'
                Shoot $h "${n}_$($d[1])" 'Window'
                Close-Win $h; Start-Sleep -Milliseconds 300
            }
            $f = Fatal-Win $Id; Check "$run, the program lives" ((Test-Alive $Id) -and -not $f) ("$f" + (($s.Keys | Sort-Object | ForEach-Object { "$_ $($s[$_])" }) -join ', '))
        }
        finally { Stop-P $Id }
        $sizes[$run] = $s
    }
    # the size changes while the program runs; the main window gets the messages Windows sends (result_windows_text_size.txt)
    foreach ($theme in $(if ($NoChange) { @() } else { 'Default', 'Dark' })) {
        $ini = "$Data\size.ini"; [IO.File]::WriteAllText($ini, "[probe]`r`ntextsize=100`r`n"); $env:TC_PROBE_TEXT_SIZE = $ini
        $Id = Start-With @{ 'Theme Mode' = ('dword:0000000' + [int]($theme -eq 'Dark')); 'Language' = '"english.slg"' } "$Data\left"
        try {
            $main = Get-Main $Id; $seen = @()
            $rebar = @([Drv098f]::Kids($main) | Where-Object { [Drv098f]::Cls($_) -eq 'ReBarWindow32' })[0]
            foreach ($percent in 100, 150, 225, 100, 125, 100) {
                [IO.File]::WriteAllText($ini, "[probe]`r`ntextsize=$percent`r`n")
                foreach ($m in @(0x15, 0), @(0x1A, 0x2A), @(0x1A, 0), @(0x1A, 0x1023), @(0x1A, 0x2A), @(0x1A, 0x22)) { [void][Drv098f]::Send($main, $m[0], $m[1], 0, 30000) }
                Sync $Id; Start-Sleep -Milliseconds 900
                $rows = @([Drv098f]::Kids($rebar) | Where-Object { [Drv098f]::GetParent($_) -eq $rebar -and [Drv098f]::IsWindowVisible($_) } | ForEach-Object { $r = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($_, [ref]$r); $r.Top } | Sort-Object -Unique).Count
                $seen += "${percent}: rows $rows, height $((Size-Of $rebar)[1])"
                Shoot $main "change_${theme}_$($seen.Count)_$percent" 'Window'
            }
            $h = @($seen | ForEach-Object { $_ -replace '^.*height ', '' })
            Check "$theme, the size changes while running" (@($seen | Where-Object { $_ -notmatch 'rows 3' }).Count -eq 0 -and $h[1] -eq $h[2] -and $h[0] -eq $h[3] -and $h[0] -eq $h[5] -and [int]$h[4] -gt $h[0] -and [int]$h[1] -gt $h[4]) ($seen -join '; ')
        }
        finally { Stop-P $Id }
    }
    # Windows posts every window the size it had before the change (seen in the sandbox): no rebar may take it
    if (-not $NoChange) {
        $env:TC_PROBE_TEXT_SIZE = '150'
        Add-Type -AssemblyName System.Drawing
        $b = New-Object Drawing.Bitmap 40, 30; [void][IO.Directory]::CreateDirectory("$Data\Picture.bmp"); [void][IO.Directory]::CreateDirectory("$Data\Table.csv"); $b.Save("$Data\Picture.bmp\Picture.bmp", [Drawing.Imaging.ImageFormat]::Bmp); $b.Dispose()
        [IO.File]::WriteAllText("$Data\Table.csv\Table.csv", "a,b`r`n1,2`r`n")
        foreach ($f in '', 'Picture.bmp', 'Table.csv') {
            $Id = Start-With @{ 'Theme Mode' = 'dword:00000000'; 'Language' = '"english.slg"' } $(if ($f) { "$Data\$f" } else { "$Data\left" })
            try {
                $w = Get-Main $Id
                if ($f) { $known = Get-Tops $Id; Key $Id 0x23; Sync $Id; Post-Cmd $w 742; $w = Wait-NewWin $Id $known 15 }
                $rebar = @([Drv098f]::Kids($w) | Where-Object { [Drv098f]::Cls($_) -eq 'ReBarWindow32' })[0]
                if (-not $rebar) { Check "a posted old size, $f" $false "no rebar in '$([Drv098f]::Cls($w))'"; continue }
                $z = Size-Of $rebar; [void][P550]::SetWindowPos($rebar, [IntPtr]::Zero, 0, 0, $z[0], [int]($z[1] * 0.7), 0x413E); Start-Sleep -Milliseconds 700
                $n = Size-Of $rebar; Check "a posted old size, $([Drv098f]::Cls($w)) $f" ($z[1] -eq $n[1]) "height $($z[1]) -> $($n[1])"
            }
            finally { Stop-P $Id }
        }
    }
    function Area([string]$z) { $p = $z -split '[x/]'; return [long]$p[0] * [long]$p[-1] }
    foreach ($t in 'Default:english') {
        $a, $b, $c = $sizes["${t}:100"], $sizes["${t}:150"], $sizes["${t}:225"]
        if (-not ($a -and $b -and $c)) { continue }
        $same = @($b.Keys | Where-Object { $b[$_] -ne $c[$_] }); Check "$t, 225 % is 150 %" ($same.Count -eq 0) ("different: " + ($same -join ', '))
        $grow = @($a.Keys | Where-Object { $_ -ne 'main' -and (Area $b[$_]) -le 1.3 * (Area $a[$_]) }); Check "$t, 150 % is larger than 100 %" ($grow.Count -eq 0) ("not larger: " + ($grow -join ', '))
    }
}
catch { $script:fails++; Out ('FAIL  the probe itself: ' + $_ + ' ' + $_.ScriptStackTrace) }
finally { $env:TC_PROBE_TEXT_SIZE = ''; Remove-Item -LiteralPath $Data -Recurse -Force -ErrorAction SilentlyContinue }
Out ("== {0} PASS / {1} FAIL" -f $script:passes, $script:fails)
exit [int]($script:fails -gt 0)
