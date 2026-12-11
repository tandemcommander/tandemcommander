<#
Feature 464, review round 1 (MUST): are the main-menu popups painted completely? Opens the main menu
and walks its popups (Left, Files, Edit, ...) in several program starts, captures every popup and
checks that its last item row has ink (a damaged paint leaves the rows after the last submenu item
blank). With -Cdb the debugger (cdb) is attached to each start and logs every first-chance exception
with its stack (an exception inside a paint that a kernel callback swallows leaves exactly such a
popup). Run on the hidden desktop (tools\run_on_hidden_desktop.ps1). The registry key is backed up and
restored.
#>
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$OutDir,
    [int]$Rounds = 6,
    [string]$Lang = 'czech.slg',
    [switch]$Cdb
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
[void][IO.Directory]::CreateDirectory($OutDir)
$ProbeOut = (Resolve-Path -LiteralPath $OutDir).Path
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
. (Join-Path $repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $repo 'specs\124-regedt-key-text\probe\shotocr_lib.ps1')
Add-Type -AssemblyName System.Drawing
if (-not ('Ink464' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System; using System.Drawing; using System.Runtime.InteropServices;
public static class Ink464
{
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint t, out IntPtr r);
    public static bool Idle(IntPtr h) { IntPtr r; return SendMessageTimeoutW(h, 0, IntPtr.Zero, IntPtr.Zero, 2, 30000, out r) != IntPtr.Zero; }
    // dark pixels (text, arrows, separators) in the band of the last item row: from 26 to 4 px above the
    // bottom, between 20 px from the left and 8 px from the right
    public static int LastRowInk(string file)
    {
        using (var b = new Bitmap(file))
        {
            int n = 0;
            for (int y = Math.Max(0, b.Height - 26); y < b.Height - 4; y++)
                for (int x = 20; x < b.Width - 8; x++)
                {
                    Color c = b.GetPixel(x, y);
                    if (c.R + c.G + c.B < 300) n++;
                }
            return n;
        }
    }
}
'@
}
$Root = $TempRoot + '\tc464paint'
$StartDir = $Root + '\start'
$ShotDir = Join-Path $ProbeOut 'shots'
[void][IO.Directory]::CreateDirectory($ShotDir)
function Popups([int]$Id) { return @([Drv098f]::Top([uint32]$Id) | Where-Object { [Drv098f]::Cls($_) -eq 'PopupMenuClass' -and [Drv098f]::IsWindowVisible($_) }) }
function Wait-Popups([int]$Id, [double]$Seconds = 4) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { $p = Popups $Id; if ($p.Count) { Start-Sleep -Milliseconds 300; return (Popups $Id) }; Start-Sleep -Milliseconds 100 }
    return @()
}
$cdbExe = 'C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\cdb.exe'
$damaged = 0; $total = 0
$backup = Join-Path $env:TEMP 'tc464paint_backup.reg'
$existed = Backup-Reg $backup
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    WriteFile ($StartDir + '\a.txt') 'x'
    Set-Config
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Language' /t REG_SZ /d $Lang /f | Out-Null
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Theme Mode' /t REG_DWORD /d 0 /f | Out-Null
    Out ("paint464 exe {0} lang {1} rounds {2} cdb {3}" -f $Exe, $Lang, $Rounds, [bool]$Cdb)
    for ($r = 1; $r -le $Rounds; $r++) {
        $id = Start-Tc $StartDir
        $dbg = $null
        if ($Cdb) {
            $cmds = Join-Path $ProbeOut ('cdb_cmds.txt')
            # every first-chance exception: its record and stack, then go on
            [IO.File]::WriteAllText($cmds, "sxe -c `".echo FIRSTCHANCE;.exr -1;kb 40;gn`" *`r`nsxd ld`r`nsxd ud`r`nsxd ct`r`nsxd et`r`nsxd cpr`r`nsxd epr`r`ng`r`n")
            $dlog = Join-Path $ProbeOut ('cdb_round' + $r + '.log')
            $dbg = Start-Process -FilePath $cdbExe -ArgumentList @('-p', $id, '-cf', ('"' + $cmds + '"'), '-logo', ('"' + $dlog + '"')) -WindowStyle Hidden -PassThru
            Start-Sleep -Seconds 6
        }
        [void](Serve $id 5)
        $main = Get-Main $id
        Post-Cmd $main 857
        Start-Sleep -Milliseconds 800
        [void][Drv098f]::PostMessageW($main, 0x0100, [IntPtr]0x28, [IntPtr]1)
        for ($m = 1; $m -le 9; $m++) {
            $p = Wait-Popups $id
            if (-not $p.Count) { break }
            [void][Ink464]::Idle($p[0])
            Start-Sleep -Milliseconds 700
            [void][Ink464]::Idle($p[0])
            $f = Join-Path $ShotDir ('r{0}_menu{1}.png' -f $r, $m)
            [void][Shot124]::Capture($p[0], $f)
            $ink = [Ink464]::LastRowInk($f)
            $total++
            if ($ink -lt 15) { $damaged++; Out ("ROUND {0} menu{1} DAMAGED (last row ink {2})" -f $r, $m, $ink) }
            [void][Drv098f]::PostMessageW($p[0], 0x0100, [IntPtr]0x27, [IntPtr]1)
            Start-Sleep -Milliseconds 500
        }
        foreach ($k in 1..3) { $p = Popups $id; if ($p.Count) { [void][Drv098f]::PostMessageW($p[-1], 0x0100, [IntPtr]0x1B, [IntPtr]1); Start-Sleep -Milliseconds 300 } }
        Stop-Tc $id
        if ($dbg -ne $null) { try { $dbg.WaitForExit(15000) | Out-Null } catch { }; if (-not $dbg.HasExited) { Stop-Process -Id $dbg.Id -Force } }
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($q in @($Started)) { if (Test-Alive $q) { Stop-Process -Id $q -Force } }
    Start-Sleep -Milliseconds 800
    $restored = Restore-Reg $backup $existed
    Out ("registry restored: {0}" -f $restored)
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { }
    Out ("SUMMARY popups={0} damaged={1}" -f $total, $damaged)
    [IO.File]::WriteAllLines((Join-Path $ProbeOut 'result.txt'), [string[]]$script:Lines, (New-Object Text.UTF8Encoding $false))
}
