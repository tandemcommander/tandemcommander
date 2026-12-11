<#
Exploratory capture for GitHub issue #40 (not a test): starts the given exe with the given language
module on the hidden desktop, captures the main window, the panel context menu (CM_CONTEXTMENU),
the folder menu (CM_DIRMENU) and the first main-menu popup (CM_MENU + Down) as PNGs.
Registry backed up and restored. MUST run through tools\run_on_hidden_desktop.ps1.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$ShotDir,
    [string]$Lang = 'czech.slg',
    [string]$OutFile,
    [switch]$Twice,
    [string]$WaitFile
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
$others = @(Get-Process tandemcommander, tandemcommander_u8 -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: the program already runs'; exit 99 }
$repo = $(if ($env:TC40_REPO) { $env:TC40_REPO } else { 'D:\Projects\tandemcommander' })
. (Join-Path $repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $repo 'specs\124-regedt-key-text\probe\shotocr_lib.ps1')
$Root = $TempRoot + '\tc40x'
$StartDir = $Root + '\start'
$PopupClass = 'PopupMenuClass'
[void][IO.Directory]::CreateDirectory($ShotDir)

function Popups([int]$Id) { return @([Drv098f]::Top([uint32]$Id) | Where-Object { [Drv098f]::Cls($_) -eq $PopupClass -and [Drv098f]::IsWindowVisible($_) }) }
function Wait-Popups([int]$Id, [int]$N = 1, [double]$Seconds = 6) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { $p = Popups $Id; if ($p.Count -ge $N) { Start-Sleep -Milliseconds 700; return (Popups $Id) }; Start-Sleep -Milliseconds 100 }
    return @()
}
function Shot([IntPtr]$H, [string]$Name) {
    $f = Join-Path $ShotDir ($Name + '.png')
    $ok = [Shot124]::Capture($H, $f)
    Out ("shot {0}: {1} ok={2}" -f $Name, $f, $ok)
}
function Close-Popups([int]$Id) {
    for ($i = 0; $i -lt 4; $i++) {
        $p = Popups $Id; if (-not $p.Count) { return }
        [void][Drv098f]::PostMessageW($p[-1], 0x0100, [IntPtr]0x1B, [IntPtr]1); Start-Sleep -Milliseconds 400
    }
}

$backup = Join-Path $env:TEMP 'tc40x_backup.reg'
$existed = Backup-Reg $backup
$tag = [IO.Path]::GetFileNameWithoutExtension($Exe) + '_' + [IO.Path]::GetFileNameWithoutExtension($Lang)
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    WriteFile ($StartDir + '\a.txt') 'x'
    [IO.File]::WriteAllText($LP + $StartDir + '\' + [string][char]0x017D + 'lu' + [string][char]0x0165 + 'ou' + [string][char]0x010D + 'k' + [string][char]0x00FD + '.txt', 'x')
    Set-Config
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Language' /t REG_SZ /d $Lang /f | Out-Null
    Out ("explore40 {0} lang {1}; probe ACP {2}" -f $Exe, $Lang, [Drv098f]::GetACP())
    function Capture-All([int]$id, [string]$pre) {
        $main = Get-Main $id
        Out ("{0} main title: {1}" -f $pre, (Esc ([Drv098f]::Txt($main))))
        Shot $main ($pre + '_main')
        # panel context menu on a file (caret moved down from '..')
        Key $id 0x28
        Post-Cmd $main 858
        $p = Wait-Popups $id 1
        Out ("{0} context menu popups: {1}" -f $pre, $p.Count)
        if ($p.Count) { Shot $p[0] ($pre + '_ctx') }
        Close-Popups $id
        [void](Serve $id 5)
        # folder menu (shell menu of the current folder)
        Post-Cmd $main 924
        $p = Wait-Popups $id 1
        Out ("{0} dir menu popups: {1}" -f $pre, $p.Count)
        if ($p.Count) { Shot $p[0] ($pre + '_dirmenu') }
        Close-Popups $id
        [void](Serve $id 5)
        # main menu: enter the menu loop, open the first popup, then move right through all of them
        Post-Cmd $main 857
        Start-Sleep -Milliseconds 800
        [void][Drv098f]::PostMessageW($main, 0x0100, [IntPtr]0x28, [IntPtr]1)
        for ($m = 1; $m -le 8; $m++) {
            $p = Wait-Popups $id 1 4
            if (-not $p.Count) { Out ("{0} main menu {1}: no popup" -f $pre, $m); break }
            Shot $p[0] ($pre + '_menu' + $m)
            [void][Drv098f]::PostMessageW($p[0], 0x0100, [IntPtr]0x27, [IntPtr]1)   # Right
            Start-Sleep -Milliseconds 700
        }
        Close-Popups $id
        [void][Drv098f]::PostMessageW($main, 0x0100, [IntPtr]0x1B, [IntPtr]1)
        Start-Sleep -Milliseconds 500
    }
    $id = Start-Tc $StartDir
    [void](Serve $id 10)
    Capture-All $id ($tag + '_run1')
    if ($WaitFile) {
        Out ("waiting for {0}" -f $WaitFile)
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 600 -and -not (Test-Path -LiteralPath $WaitFile)) { Start-Sleep -Milliseconds 500 }
        Out ("signal seen: {0}" -f (Test-Path -LiteralPath $WaitFile))
        Capture-All $id ($tag + '_run1b')
    }
    if ($Twice) {
        Post-Cmd (Get-Main $id) 734   # CM_EXIT - saves the configuration
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 30 -and (Test-Alive $id)) { [void](Serve $id 2); Start-Sleep -Milliseconds 300 }
        Out ("run1 ended by CM_EXIT: {0}" -f (-not (Test-Alive $id)))
        $id = Start-Tc $StartDir
        [void](Serve $id 10)
        Capture-All $id ($tag + '_run2')
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($q in @($Started)) { if (Test-Alive $q) { Stop-Process -Id $q -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
