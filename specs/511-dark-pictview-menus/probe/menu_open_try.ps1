# Feature 511: how a probe opens the core's menu-bar popups on the hidden desktop (a try, logged).
# MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$Repo)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Repo = [IO.Path]::GetFullPath($Repo); $Exe = [IO.Path]::GetFullPath($Exe)
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\416-fluent-icon-set\probe\capture416_lib.ps1')
$Root = $TempRoot + '\tc511try'; $StartDir = $Root + '\start'; $Left = $Root + '\left'
$CfgKey = "$RegKey\Settings\Configuration"
function Pops([int]$Id) { return @([Drv098f]::Top([uint32]$Id) | Where-Object { [Drv098f]::Cls($_) -eq 'PopupMenuClass' }) }
function KeyTo([IntPtr]$H, [int]$Vk) { [void][Drv098f]::PostMessageW($H, 0x0100, [IntPtr]$Vk, [IntPtr]1); [void][Drv098f]::PostMessageW($H, 0x0101, [IntPtr]$Vk, [IntPtr]0xC0000001); Start-Sleep -Milliseconds 700 }
function State([int]$Id, [string]$What) { $p = Pops $Id; Out ("  {0}: popups {1}; tops {2}" -f $What, $p.Count, ((Get-Tops $Id | ForEach-Object { [Drv098f]::Cls($_) }) -join ',')) }
$backup = Join-Path $env:TEMP 'tc511try_backup.reg'
$existed = Backup-Reg $backup
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir $Left
    $img = New-Object Drawing.Bitmap 200, 150; $g = [Drawing.Graphics]::FromImage($img); $g.Clear([Drawing.Color]::Olive); $g.Dispose()
    $img.Save((Join-Path $Left 'image.png'), [Drawing.Imaging.ImageFormat]::Png); $img.Dispose()
    Set-Config
    & reg.exe add $CfgKey /v 'Theme Mode' /t REG_DWORD /d 1 /f | Out-Null
    $id = Start-Tc $Left; [void](Serve $id 6)
    $main = Get-Main $id
    function Watch([int]$Id, [string]$What, [double]$Sec = 3) {
        $sw = [Diagnostics.Stopwatch]::StartNew(); $seq = @()
        while ($sw.Elapsed.TotalSeconds -lt $Sec) { $seq += (Pops $Id).Count; Start-Sleep -Milliseconds 100 }
        Out ("  {0}: popups every 100 ms: {1}" -f $What, ($seq -join ''))
    }
    [void](Do-ChangeDir $id (Join-Path $Left 'image.png')); [void](Serve $id 8)
    $known = Get-Tops $id; Post-Cmd $main 742
    $viewer = Wait-NewWin $id $known 30; Start-Sleep -Milliseconds 2500
    $rb = @(Get-Desc $viewer 'ReBarWindow32') | Select-Object -First 1
    $pbar = @(Get-Desc $rb 'WinLib Universal Window2') | Select-Object -First 1
    # 1: button down only (no move, no up)
    [void][Drv098f]::PostMessageW($pbar, 0x0201, [IntPtr]1, [IntPtr]((10 -shl 16) -bor 12)); Watch $id 'pv down only x12'
    $p = Pops $id; if ($p.Count) { KeyTo $p[0] 0x25; Watch $id 'pv Left in popup' 2 }
    $p = Pops $id; if ($p.Count) { KeyTo $p[0] 0x25; Watch $id 'pv Left again' 2 }
    foreach ($p in Pops $id) { KeyTo $p 0x1B }; Watch $id 'after Esc popups' 1
    # 2: the bar still in its keyboard loop? Left / Down to the viewer window
    KeyTo $viewer 0x28; Watch $id 'pv Down to viewer (bar loop?)' 2
    foreach ($p in Pops $id) { KeyTo $p 0x1B }; Watch $id 'after Esc popups' 1
    Out ("  viewer alive: {0}" -f [Drv098f]::IsWindow($viewer))
    # 3: down+up
    [void][Drv098f]::PostMessageW($pbar, 0x0201, [IntPtr]1, [IntPtr]((10 -shl 16) -bor 40)); [void][Drv098f]::PostMessageW($pbar, 0x0202, [IntPtr]0, [IntPtr]((10 -shl 16) -bor 40)); Watch $id 'pv down+up x40'
    foreach ($p in Pops $id) { KeyTo $p 0x1B }; Watch $id 'after Esc popups' 1
    # 4: the core bar, down only
    $mrb = @(Get-Desc $main 'ReBarWindow32') | Select-Object -First 1
    $mbar = @(Get-Desc $mrb 'WinLib Universal Window2') | Select-Object -First 1
    [void][Drv098f]::PostMessageW($mbar, 0x0201, [IntPtr]1, [IntPtr]((10 -shl 16) -bor 30)); Watch $id 'core down only x30'
    $p = Pops $id; if ($p.Count) { KeyTo $p[0] 0x25; Watch $id 'core Left in popup' 2 }
    foreach ($p in Pops $id) { KeyTo $p 0x1B }; Watch $id 'after Esc popups' 1
    Stop-Tc $id
}
catch { Out ('ERROR ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $r = Restore-Reg $backup $existed; if ($r) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { }
    Out ("registry restored+identical: {0}" -f $r)
}
