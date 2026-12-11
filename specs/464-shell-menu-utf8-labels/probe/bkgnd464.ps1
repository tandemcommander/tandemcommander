# Review probe (round 2): the panel BACKGROUND context menu (right click below the items; the
# shell's "open"/"explore" items copied by ShellAction into the program's menu) - acceptance
# scenario 2 of spec 464, not driven by the feature's own probes. Captures the popup per exe.
param([string[]]$Exes, [string]$OutDir)
$ErrorActionPreference = 'Stop'
[void][IO.Directory]::CreateDirectory($OutDir)
$ProbeOut = (Resolve-Path -LiteralPath $OutDir).Path
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
. (Join-Path $repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $repo 'specs\124-regedt-key-text\probe\shotocr_lib.ps1')
$Root = $TempRoot + '\tc464bk'
$StartDir = $Root + '\start'
function Popups([int]$Id) { return @([Drv098f]::Top([uint32]$Id) | Where-Object { [Drv098f]::Cls($_) -eq 'PopupMenuClass' -and [Drv098f]::IsWindowVisible($_) }) }
$backup = Join-Path $env:TEMP 'tc464bk_backup.reg'
$existed = Backup-Reg $backup
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    WriteFile ($StartDir + '\a.txt') 'x'
    $n = 0
    foreach ($e in $Exes) {
        $n++
        $Exe = $e
        Set-Config
        & reg.exe add "$RegKey\Settings\Configuration" /v 'Language' /t REG_SZ /d 'czech.slg' /f | Out-Null
        $id = Start-Tc $StartDir
        [void](Serve $id 5)
        $list = Get-LeftList $id
        $r = New-Object Drv098f+RECT
        [void][Drv098f]::GetClientRect($list, [ref]$r)
        $x = 40; $y = $r.Bottom - 30
        $lp = [IntPtr](($y -shl 16) -bor $x)
        foreach ($round in 1..2) {
            [void][Drv098f]::PostMessageW($list, 0x0204, [IntPtr]2, $lp)
            Start-Sleep -Milliseconds 100
            [void][Drv098f]::PostMessageW($list, 0x0205, [IntPtr]0, $lp)
            $p = @()
            for ($t = 0; $t -lt 60 -and -not $p.Count; $t++) { Start-Sleep -Milliseconds 200; $p = Popups $id }
            Start-Sleep -Milliseconds 2500
            $p = Popups $id
            if ($p.Count) {
                $f = Join-Path $ProbeOut ('bk{0}_r{1}.png' -f $n, $round)
                [void][Shot124]::Capture($p[0], $f)
                Out ("exe {0} round {1}: popup captured {2}" -f $e, $round, $f)
                foreach ($k in 1..3) { $q = Popups $id; if ($q.Count) { [void][Drv098f]::PostMessageW($q[-1], 0x0100, [IntPtr]0x1B, [IntPtr]1); Start-Sleep -Milliseconds 400 } }
            }
            else { Out ("exe {0} round {1}: NO POPUP" -f $e, $round) }
            Start-Sleep -Milliseconds 800
        }
        Stop-Tc $id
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
    [IO.File]::WriteAllLines((Join-Path $ProbeOut 'result.txt'), [string[]]$script:Lines, (New-Object Text.UTF8Encoding $false))
}
